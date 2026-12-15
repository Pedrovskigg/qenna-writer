#include "EarthRender.h"

#include <QCoreApplication>
#include <QHash>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QThreadPool>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

namespace earth {
namespace {

constexpr float kPi = 3.14159265358979f;
constexpr int kTilesX = 8, kTilesY = 4, kTile = 1024;   // a de 8192 em pedaços
constexpr int kMaxTiles = 16;                           // pedaços na memória de uma vez (16 × 4 MB)

// um andar de textura
template <typename T> struct Lvl { int w = 0, h = 0; std::vector<T> px; };

struct Tex {
    std::vector<Lvl<quint32>> earth;    // [0] = 4096 (andar 1 da Terra), [1] = 2048...
    std::vector<Lvl<uint8_t>> rel;      // [0] = 4096
    std::vector<Lvl<uint8_t>> cloud;    // [0] = 2048
    std::vector<Lvl<uint16_t>> light;   // [0] = 4096; baixo = luz das cidades, alto = água
    bool tried = false, ok = false;
};
Tex& tex() { static Tex t; return t; }

// os pedaços nítidos
struct Tiles {
    QMutex mu;
    std::array<std::shared_ptr<const QImage>, kTilesX * kTilesY> img;
    std::array<qint64, kTilesX * kTilesY> used {};
    std::array<bool, kTilesX * kTilesY> loading {};
    qint64 clock = 0;
    std::vector<std::function<void()>> listeners;
};
Tiles& tiles() { static Tiles t; return t; }

template <typename T, typename F>
Lvl<T> half(const Lvl<T>& a, F combine)
{
    Lvl<T> b;
    b.w = std::max(1, a.w / 2);
    b.h = std::max(1, a.h / 2);
    b.px.resize(size_t(b.w) * b.h);
    for (int y = 0; y < b.h; ++y) {
        const T* r0 = &a.px[size_t(std::min(a.h - 1, 2 * y)) * a.w];
        const T* r1 = &a.px[size_t(std::min(a.h - 1, 2 * y + 1)) * a.w];
        T* o = &b.px[size_t(y) * b.w];
        for (int x = 0; x < b.w; ++x) {
            const int x0 = std::min(a.w - 1, 2 * x), x1 = std::min(a.w - 1, 2 * x + 1);
            o[x] = combine(r0[x0], r0[x1], r1[x0], r1[x1]);
        }
    }
    return b;
}

template <typename T, typename F>
void pyramid(std::vector<Lvl<T>>& v, int minW, F combine)
{
    while (v.back().w > minW) v.push_back(half(v.back(), combine));
}

quint32 avgRgb(quint32 a, quint32 b, quint32 c, quint32 d)
{
    // média por canal sem sair do byte: (a+b+c+d+2)/4
    const quint32 rb = ((a & 0xff00ffu) + (b & 0xff00ffu) + (c & 0xff00ffu) + (d & 0xff00ffu) + 0x20002u) >> 2;
    const quint32 g = ((a & 0xff00u) + (b & 0xff00u) + (c & 0xff00u) + (d & 0xff00u) + 0x200u) >> 2;
    return 0xff000000u | (rb & 0xff00ffu) | (g & 0xff00u);
}
uint8_t avg8(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { return uint8_t((a + b + c + d + 2) >> 2); }
uint16_t lightCombine(uint16_t a, uint16_t b, uint16_t c, uint16_t d)
{
    // luz: o máximo (de longe a vila pequena não some entre um pixel e outro); água: a média
    const int l = std::max(std::max(a & 0xff, b & 0xff), std::max(c & 0xff, d & 0xff));
    const int w = ((a >> 8) + (b >> 8) + (c >> 8) + (d >> 8) + 2) >> 2;
    return uint16_t(l | (w << 8));
}

bool load()
{
    Tex& t = tex();
    if (t.tried) return t.ok;
    t.tried = true;
    QImage e(QStringLiteral(":/geo/earth.jpg"));
    QImage r(QStringLiteral(":/geo/relief.png"));
    QImage c(QStringLiteral(":/geo/clouds.jpg"));
    QImage l(QStringLiteral(":/geo/lights.png"));
    if (e.isNull() || r.isNull() || c.isNull() || l.isNull()) return false;
    e = e.convertToFormat(QImage::Format_RGB32);
    r = r.convertToFormat(QImage::Format_Grayscale8);
    c = c.convertToFormat(QImage::Format_Grayscale8);
    l = l.convertToFormat(QImage::Format_RGB32);

    Lvl<quint32> e0; e0.w = e.width(); e0.h = e.height(); e0.px.resize(size_t(e0.w) * e0.h);
    for (int y = 0; y < e0.h; ++y) std::copy_n(reinterpret_cast<const quint32*>(e.constScanLine(y)), e0.w, &e0.px[size_t(y) * e0.w]);
    t.earth.push_back(std::move(e0));
    pyramid(t.earth, 64, avgRgb);

    auto gray = [](const QImage& g) {
        Lvl<uint8_t> v; v.w = g.width(); v.h = g.height(); v.px.resize(size_t(v.w) * v.h);
        for (int y = 0; y < v.h; ++y) std::copy_n(g.constScanLine(y), v.w, &v.px[size_t(y) * v.w]);
        return v;
    };
    // o relevo: o mar "gravado" como cinza neutro (a água vem do G das luzes)
    Lvl<uint8_t> r0 = gray(r);
    {
        const int LW = l.width(), LH = l.height();
        for (int y = 0; y < r0.h; ++y) {
            const QRgb* ll = reinterpret_cast<const QRgb*>(l.constScanLine(std::min(LH - 1, y * LH / r0.h)));
            uint8_t* o = &r0.px[size_t(y) * r0.w];
            for (int x = 0; x < r0.w; ++x)
                if (qGreen(ll[std::min(LW - 1, x * LW / r0.w)]) > 127) o[x] = 128;
        }
    }
    t.rel.push_back(std::move(r0));
    pyramid(t.rel, 64, avg8);
    t.cloud.push_back(gray(c));
    pyramid(t.cloud, 64, avg8);

    Lvl<uint16_t> l0; l0.w = l.width(); l0.h = l.height(); l0.px.resize(size_t(l0.w) * l0.h);
    for (int y = 0; y < l0.h; ++y) {
        const QRgb* s = reinterpret_cast<const QRgb*>(l.constScanLine(y));
        uint16_t* o = &l0.px[size_t(y) * l0.w];
        for (int x = 0; x < l0.w; ++x) o[x] = uint16_t(qRed(s[x]) | (qGreen(s[x]) << 8));
    }
    t.light.push_back(std::move(l0));
    pyramid(t.light, 64, lightCombine);
    t.ok = true;
    return true;
}

// ---- amostragem

inline float sm(float a, float b, float x)
{
    float t = (x - a) / (b - a);
    t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
    return t * t * (3.f - 2.f * t);
}
inline float ovl(float c, float s) { return c < .5f ? 2.f * c * s : 1.f - 2.f * (1.f - c) * (1.f - s); }
struct Coord { int x0, x1, y0, y1; float tx, ty; };
inline Coord coord(int w, int h, float u, float v)
{
    const float fx = u * w - .5f, fy = v * h - .5f;
    const float flx = std::floor(fx), fly = std::floor(fy);
    Coord c;
    int ix = int(flx), iy = int(fly);
    c.tx = fx - flx; c.ty = fy - fly;
    ix %= w; if (ix < 0) ix += w;
    c.x0 = ix; c.x1 = ix + 1 == w ? 0 : ix + 1;
    c.y0 = std::clamp(iy, 0, h - 1); c.y1 = std::clamp(iy + 1, 0, h - 1);
    return c;
}

struct Rgb { float r, g, b; };
inline Rgb mixRgb(quint32 a, quint32 b, quint32 c, quint32 d, float tx, float ty)
{
    const float w00 = (1.f - tx) * (1.f - ty), w10 = tx * (1.f - ty), w01 = (1.f - tx) * ty, w11 = tx * ty;
    auto ch = [&](int s) {
        return (((a >> s) & 255) * w00 + ((b >> s) & 255) * w10 + ((c >> s) & 255) * w01 + ((d >> s) & 255) * w11) * (1.f / 255.f);
    };
    return { ch(16), ch(8), ch(0) };
}
inline Rgb bilEarth(const Lvl<quint32>& L, float u, float v)
{
    const Coord c = coord(L.w, L.h, u, v);
    const quint32* r0 = &L.px[size_t(c.y0) * L.w];
    const quint32* r1 = &L.px[size_t(c.y1) * L.w];
    return mixRgb(r0[c.x0], r0[c.x1], r1[c.x0], r1[c.x1], c.tx, c.ty);
}
// o andar 0 (8192) pelos pedaços; false = falta um pedaço
inline bool bilTiles(const QImage* const* T, float u, float v, Rgb& out, uint32_t& want, uint32_t& used)
{
    const Coord c = coord(kTilesX * kTile, kTilesY * kTile, u, v);
    auto px = [&](int x, int y, quint32& o) {
        const int ti = (y / kTile) * kTilesX + x / kTile;
        const QImage* im = T[ti];
        if (!im) { want |= 1u << ti; return false; }
        used |= 1u << ti;
        o = reinterpret_cast<const quint32*>(im->constScanLine(y % kTile))[x % kTile];
        return true;
    };
    quint32 a, b, cc, d;
    const bool ok = px(c.x0, c.y0, a) & px(c.x1, c.y0, b) & px(c.x0, c.y1, cc) & px(c.x1, c.y1, d);
    if (!ok) return false;
    out = mixRgb(a, b, cc, d, c.tx, c.ty);
    return true;
}
inline float bil8(const Lvl<uint8_t>& L, float u, float v)
{
    const Coord c = coord(L.w, L.h, u, v);
    const uint8_t* r0 = &L.px[size_t(c.y0) * L.w];
    const uint8_t* r1 = &L.px[size_t(c.y1) * L.w];
    const float t = r0[c.x0] + (r0[c.x1] - r0[c.x0]) * c.tx;
    const float b = r1[c.x0] + (r1[c.x1] - r1[c.x0]) * c.tx;
    return (t + (b - t) * c.ty) * (1.f / 255.f);
}
inline float tri8(const std::vector<Lvl<uint8_t>>& V, float lod, float u, float v)
{
    if (lod <= 0.f) return bil8(V[0], u, v);
    const int top = int(V.size()) - 1;
    const int l0 = std::min(int(lod), top);
    if (l0 >= top) return bil8(V[top], u, v);
    const float t = lod - float(l0);
    const float a = bil8(V[l0], u, v);
    return t < .02f ? a : a + (bil8(V[l0 + 1], u, v) - a) * t;
}
inline void bilLight(const Lvl<uint16_t>& L, float u, float v, float& light, float& water)
{
    const Coord c = coord(L.w, L.h, u, v);
    const uint16_t* r0 = &L.px[size_t(c.y0) * L.w];
    const uint16_t* r1 = &L.px[size_t(c.y1) * L.w];
    const float w00 = (1.f - c.tx) * (1.f - c.ty), w10 = c.tx * (1.f - c.ty), w01 = (1.f - c.tx) * c.ty, w11 = c.tx * c.ty;
    light = ((r0[c.x0] & 255) * w00 + (r0[c.x1] & 255) * w10 + (r1[c.x0] & 255) * w01 + (r1[c.x1] & 255) * w11) * (1.f / 255.f);
    water = ((r0[c.x0] >> 8) * w00 + (r0[c.x1] >> 8) * w10 + (r1[c.x0] >> 8) * w01 + (r1[c.x1] >> 8) * w11) * (1.f / 255.f);
}

// A cor da Terra num ponto. lod: em texels do andar 0 (8192) por pixel da tela, em log2.
inline Rgb earthAt(const Tex& t, const QImage* const* T, float lod, float u, float v, uint32_t& want, uint32_t& used)
{
    if (lod < 1.f) {
        Rgb a;
        if (bilTiles(T, u, v, a, want, used)) {
            if (lod <= 0.f) return a;
            const Rgb b = bilEarth(t.earth[0], u, v);
            return { a.r + (b.r - a.r) * lod, a.g + (b.g - a.g) * lod, a.b + (b.b - a.b) * lod };
        }
        return bilEarth(t.earth[0], u, v);
    }
    const float l = lod - 1.f;
    const int top = int(t.earth.size()) - 1;
    const int l0 = std::min(int(l), top);
    const Rgb a = bilEarth(t.earth[l0], u, v);
    if (l0 >= top) return a;
    const float f = l - float(l0);
    if (f < .02f) return a;
    const Rgb b = bilEarth(t.earth[l0 + 1], u, v);
    return { a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f };
}

// a tabela do globo: onde cada pixel cai na esfera, pra um centro de latitude, raio e tamanho.
// Girar de lado (a longitude) só soma: a tabela vale enquanto a latitude e o zoom não mudam.
struct Table {
    int W = 0, H = 0;
    float R = 0, lat0 = 1e9f;
    std::vector<float> lat, dlon, cosc;   // por pixel (cosc < 0 = fora do disco)
};

template <typename F>
void parallelRows(int H, F fn)
{
    const int n = std::clamp(int(std::thread::hardware_concurrency()), 1, 16);
    if (n == 1 || H < 64) { fn(0, H); return; }
    const int chunk = (H + n * 4 - 1) / (n * 4);   // fatias pequenas: núcleo que acaba cedo pega outra
    std::atomic<int> next { 0 };
    auto work = [&]() {
        for (;;) {
            const int y0 = next.fetch_add(chunk);
            if (y0 >= H) return;
            fn(y0, std::min(H, y0 + chunk));
        }
    };
    std::vector<std::thread> pool;
    pool.reserve(n - 1);
    for (int i = 1; i < n; ++i) pool.emplace_back(work);
    work();
    for (auto& th : pool) th.join();
}

const Table& tableFor(int W, int H, float R, float lat0)
{
    static Table T;
    if (T.W == W && T.H == H && T.R == R && T.lat0 == lat0) return T;
    T.W = W; T.H = H; T.R = R; T.lat0 = lat0;
    const size_t n = size_t(W) * H;
    T.lat.resize(n); T.dlon.resize(n); T.cosc.resize(n);
    const float s0 = std::sin(lat0), c0 = std::cos(lat0);
    const float cx = W * .5f, cy = H * .5f;
    parallelRows(H, [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y) {
            const float qy = cy - (y + .5f);
            for (int x = 0; x < W; ++x) {
                const size_t i = size_t(y) * W + x;
                const float qx = (x + .5f) - cx;
                const float rho = std::sqrt(qx * qx + qy * qy);
                if (rho > R + 1.f) { T.cosc[i] = -1.f; continue; }
                const float sinc = std::min(rho / R, 1.f), cosc = std::sqrt(std::max(0.f, 1.f - sinc * sinc));
                const float sl = cosc * s0 + (rho > 1e-6f ? qy * sinc * c0 / rho : 0.f);
                T.lat[i] = std::asin(std::clamp(sl, -1.f, 1.f));
                T.dlon[i] = std::atan2(qx * sinc, rho * c0 * cosc - qy * s0 * sinc);
                T.cosc[i] = cosc;
            }
        }
    });
    return T;
}

void requestTiles(uint32_t want)
{
    Tiles& tl = tiles();
    QMutexLocker lock(&tl.mu);
    for (int i = 0; i < kTilesX * kTilesY; ++i) {
        if (!(want & (1u << i)) || tl.img[i] || tl.loading[i]) continue;
        tl.loading[i] = true;
        QThreadPool::globalInstance()->start([i]() {
            const QString path = QStringLiteral(":/geo/earth8k/%1_%2.jpg").arg(i % kTilesX).arg(i / kTilesX);
            auto im = std::make_shared<QImage>(QImage(path).convertToFormat(QImage::Format_RGB32));
            Tiles& t = tiles();
            {
                QMutexLocker l(&t.mu);
                t.loading[i] = false;
                if (im->width() != kTile || im->height() != kTile) return;   // pedaço faltando: fica a 4096
                t.img[i] = im;
                t.used[i] = ++t.clock;
                // passou do teto: sai o pedaço usado há mais tempo
                int count = 0;
                for (const auto& p : t.img) count += p ? 1 : 0;
                while (count > kMaxTiles) {
                    int old = -1;
                    for (int k = 0; k < kTilesX * kTilesY; ++k)
                        if (t.img[k] && k != i && (old < 0 || t.used[k] < t.used[old])) old = k;
                    if (old < 0) break;
                    t.img[old].reset();
                    --count;
                }
            }
            QMetaObject::invokeMethod(QCoreApplication::instance(), []() {
                std::vector<std::function<void()>> ls;
                { QMutexLocker l(&tiles().mu); ls = tiles().listeners; }
                for (const auto& fn : ls) fn();
            }, Qt::QueuedConnection);
        });
    }
}

} // namespace

bool available() { return load(); }

void onDetailLoaded(std::function<void()> fn)
{
    QMutexLocker l(&tiles().mu);
    tiles().listeners.push_back(std::move(fn));
}

void releaseDetail()
{
    Tiles& t = tiles();
    QMutexLocker l(&t.mu);
    for (auto& p : t.img) p.reset();
}

QImage render(const View& v)
{
    if (v.W <= 0 || v.H <= 0 || !load()) return {};
    const Tex& t = tex();
    QImage out(v.W, v.H, QImage::Format_ARGB32_Premultiplied);

    // o retrato dos pedaços nítidos deste quadro (os que chegarem depois entram no próximo)
    std::array<std::shared_ptr<const QImage>, kTilesX * kTilesY> keep;
    std::array<const QImage*, kTilesX * kTilesY> T {};
    {
        Tiles& tl = tiles();
        QMutexLocker l(&tl.mu);
        keep = tl.img;
        for (int i = 0; i < kTilesX * kTilesY; ++i) T[i] = keep[i].get();
    }
    std::atomic<uint32_t> wantAll { 0 }, usedAll { 0 };

    // texels do andar 0 por radiano (a de 8192: 8192 / 2π na longitude, 4096 / π na latitude)
    constexpr float kTexPerRad = 8192.f / (2.f * kPi);
    const float lodR = 1.f, lodC = 2.f;   // a 4096 do relevo e a 2048 das nuvens, em andares da 8192
    const float str = float(v.strength), atmo = float(v.atmo), cloud = float(v.cloud);
    const float sx = float(v.sx), sy = float(v.sy), sz = float(v.sz);
    const bool sun = v.sun && atmo > .01f;
    // reflexo: a direção do meio entre o sol e quem olha
    float hx = sx, hy = sy, hz = sz + 1.f;
    { const float l = std::sqrt(hx * hx + hy * hy + hz * hz); if (l > 1e-6f) { hx /= l; hy /= l; hz /= l; } }
    const int lightTop = int(t.light.size()) - 1;

    auto shade = [&](float lat, float lon, float lod, float nx, float ny, float nz, bool lit, uint32_t& want, uint32_t& used) {
        float u = lon * (1.f / (2.f * kPi)) + .5f;
        u -= std::floor(u);
        const float vv = std::clamp(.5f - lat * (1.f / kPi), 0.f, 1.f);
        Rgb col = earthAt(t, T.data(), lod, u, vv, want, used);
        const float rl = tri8(t.rel, std::max(0.f, lod - lodR), u, vv);
        const float ov = .5f + (rl - .5f) * str;
        col = { ovl(col.r, ov), ovl(col.g, ov), ovl(col.b, ov) };
        if (cloud > .01f) {
            const float ca = tri8(t.cloud, std::max(0.f, lod - lodC), u, vv) * cloud;
            col = { col.r + (1.01f - col.r) * ca, col.g + (1.01f - col.g) * ca, col.b + (1.02f - col.b) * ca };
        }
        if (lit) {
            const float dl = nx * sx + ny * sy + nz * sz;
            const float lt = .16f + .84f * std::pow(sm(-.3f, 1.f, dl), 1.15f);
            const float k = 1.f + (lt - 1.f) * atmo;
            col = { col.r * k, col.g * k, col.b * k };
            float cityL, water;
            bilLight(t.light[std::clamp(int(lod - 1.f + .5f), 0, lightTop)], u, vv, cityL, water);
            if (water > 0.f && dl > 0.f) {   // reflexo do sol na água
                const float nh = std::max(0.f, nx * hx + ny * hy + nz * hz);
                const float sp = std::pow(nh, 18.f) * .07f * water * sm(0.f, .25f, dl) * atmo;
                col = { col.r + sp, col.g + sp * .97f, col.b + sp * .9f };
            }
            const float dusk = sm(-.16f, -.02f, dl) * (1.f - sm(-.02f, .12f, dl)) * .95f * 13.f / 255.f * atmo;   // pôr do sol
            col = { col.r + dusk, col.g + dusk * .45f, col.b + dusk * .18f };
            if (cityL > 0.f) {   // luz das cidades: só do lado da noite
                const float k2 = std::min(1.f, cityL * 1.45f) * (1.f - sm(-.3f, .15f, dl)) * 1.15f * atmo;
                col = { col.r + k2, col.g + k2 * (.64f + .28f * cityL), col.b + k2 * (.28f + .36f * cityL) };
            }
            const float r1 = 1.f - nz;
            const float lim = std::pow(r1, 2.2f), dayK = sm(-.2f, .4f, dl);
            const float haze = lim * .95f * .55f * dayK * atmo;   // névoa azul na borda
            const float hb = .45f + .55f * std::max(0.f, dl);
            col = { col.r + (.45f * hb - col.r) * haze, col.g + (.65f * hb - col.g) * haze, col.b + (1.f * hb - col.b) * haze };
            const float r3 = r1 * r1 * r1, rim = r3 * r3 * .95f * dayK * 70.f / 255.f * atmo;
            col = { col.r + .45f * rim, col.g + .65f * rim, col.b + rim };
        }
        return col;
    };
    auto pack = [](const Rgb& c, float a) {
        const int r = int(std::clamp(c.r, 0.f, 1.f) * a * 255.f + .5f);
        const int g = int(std::clamp(c.g, 0.f, 1.f) * a * 255.f + .5f);
        const int b = int(std::clamp(c.b, 0.f, 1.f) * a * 255.f + .5f);
        return quint32((int(a * 255.f + .5f) << 24) | (r << 16) | (g << 8) | b);
    };

    if (v.globe) {
        const float R = float(v.R), lon0 = float(v.lon0) * kPi / 180.f;
        const Table& tb = tableFor(v.W, v.H, R, float(v.lat0) * kPi / 180.f);
        const float cx = v.W * .5f, cy = v.H * .5f;
        // texels por pixel no centro do disco; perto da borda e dos polos a textura aperta (como o mipmap da placa)
        const float base = kTexPerRad / R;
        parallelRows(v.H, [&](int y0, int y1) {
            uint32_t want = 0, used = 0;
            for (int y = y0; y < y1; ++y) {
                quint32* o = reinterpret_cast<quint32*>(out.scanLine(y));
                const float qy = cy - (y + .5f);
                for (int x = 0; x < v.W; ++x) {
                    const size_t i = size_t(y) * v.W + x;
                    const float cosc = tb.cosc[i];
                    if (cosc < 0.f) { o[x] = 0; continue; }
                    const float qx = (x + .5f) - cx;
                    const float a = std::clamp(R - std::sqrt(qx * qx + qy * qy) + .5f, 0.f, 1.f);
                    if (a <= 0.f) { o[x] = 0; continue; }
                    const float lat = tb.lat[i];
                    const float squeeze = 1.f / std::max(.02f, std::min(cosc, std::cos(lat)));
                    const float lod = std::log2(base * squeeze);
                    const Rgb c = shade(lat, lon0 + tb.dlon[i], lod, qx / R, qy / R, cosc, sun, want, used);
                    o[x] = pack(c, a);
                }
            }
            if (want) wantAll.fetch_or(want);
            if (used) usedAll.fetch_or(used);
        });
    } else {
        // plano: a Terra esticada no retângulo; fora dela, o mar fundo
        const float sc = float(v.scale), ox = float(v.offX), oy = float(v.offY);
        const float lod = std::log2((8192.f / 360.f) / std::max(1e-6f, sc));
        const quint32 deep = 0xff0b1a33u;
        parallelRows(v.H, [&](int y0, int y1) {
            uint32_t want = 0, used = 0;
            for (int y = y0; y < y1; ++y) {
                quint32* o = reinterpret_cast<quint32*>(out.scanLine(y));
                const float latDeg = (oy - (y + .5f)) / sc;
                if (latDeg > 90.f || latDeg < -90.f) { std::fill_n(o, v.W, deep); continue; }
                const float lat = latDeg * kPi / 180.f;
                for (int x = 0; x < v.W; ++x) {
                    const float lonDeg = ((x + .5f) - ox) / sc;
                    if (lonDeg < -180.f || lonDeg > 180.f) { o[x] = deep; continue; }
                    o[x] = pack(shade(lat, lonDeg * kPi / 180.f, lod, 0, 0, 1, false, want, used), 1.f);
                }
            }
            if (want) wantAll.fetch_or(want);
            if (used) usedAll.fetch_or(used);
        });
    }
    // os pedaços que este quadro usou ficam "novos"; os que faltaram são pedidos
    {
        Tiles& tl = tiles();
        QMutexLocker l(&tl.mu);
        ++tl.clock;
        const uint32_t u = usedAll.load();
        for (int i = 0; i < kTilesX * kTilesY; ++i) if (u & (1u << i)) tl.used[i] = tl.clock;
    }
    if (const uint32_t w = wantAll.load()) requestTiles(w);
    return out;
}

} // namespace earth
