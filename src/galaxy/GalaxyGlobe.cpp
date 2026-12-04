#include "GalaxyGlobe.h"
#include "GalaxyCanvas.h"
#include "GalaxyDoc.h"
#include "GalaxyModels.h"
#include "GalaxyOrganic.h"
#include "GalaxyStructures.h"
#include "GalaxyWidgets.h"

#include <QApplication>
#include <QPainter>
#include <QPointer>
#include <QRadialGradient>
#include <QThreadPool>

#include <algorithm>
#include <array>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace galaxy {

namespace {
constexpr int DET_W = 4096, DET_H = 2048, TERR_N = 512;
Body lite(const Body& b)
{
    Body c;
    c.body = b.body; c.type = b.type; c.look = b.look;
    if (b.star) c.star = std::make_unique<Star>(*b.star);
    return c;
}
inline int u8(double v) { return v <= 0 ? 0 : v >= 255 ? 255 : int(v); }
// Ruído do grão fino: barato e igual ao do Lab.
inline double h1(double x, double y, double z)
{
    const auto fr = [](double v) { return v - std::floor(v); };
    x = fr(x * 0.3183 + 0.1) * 17; y = fr(y * 0.3183 + 0.1) * 17; z = fr(z * 0.3183 + 0.1) * 17;
    return fr(x * y * z * (x + y + z));
}
double ns(double x, double y, double z)
{
    const double ix = std::floor(x), iy = std::floor(y), iz = std::floor(z);
    double fx = x - ix, fy = y - iy, fz = z - iz;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); fz = fz * fz * (3 - 2 * fz);
    const auto L = [](double a, double b, double t) { return a + (b - a) * t; };
    return L(L(L(h1(ix, iy, iz), h1(ix + 1, iy, iz), fx), L(h1(ix, iy + 1, iz), h1(ix + 1, iy + 1, iz), fx), fy),
             L(L(h1(ix, iy, iz + 1), h1(ix + 1, iy, iz + 1), fx), L(h1(ix, iy + 1, iz + 1), h1(ix + 1, iy + 1, iz + 1), fx), fy), fz);
}
const double RAL[10] = { .12, .38, .55, .62, .5, .1, .44, .52, .36, .14 };
// As luzes que só dependem do ângulo com o sol (dl) ou da borda (z), em tabela.
struct DlRow { float lit, day, night, dusk, dk, specK, hazeHk; };
const std::vector<DlRow>& dlTable()
{
    static const std::vector<DlRow> t = [] {
        std::vector<DlRow> v(1025);
        for (int i = 0; i <= 1024; i++) {
            const double dl = i / 512.0 - 1;
            DlRow& r = v[size_t(i)];
            r.lit = float(.02 + .98 * std::pow(smooth(-.3, 1., dl), 1.15));
            r.day = float(smooth(-.3, .35, dl));
            r.night = float((1 - smooth(-.3, .15, dl)) * 1.15);
            r.dusk = float(smooth(-.16, -.02, dl) * (1 - smooth(-.02, .12, dl)) * .05);
            r.dk = float(smooth(-.2, .4, dl));
            r.specK = float(smooth(0, .25, dl) * .09);
            r.hazeHk = float(.45 + .55 * std::max(0., dl));
        }
        return v;
    }();
    return t;
}
struct ZRow { float haze, rim; };
const std::vector<ZRow>& zTable()
{
    static const std::vector<ZRow> t = [] {
        std::vector<ZRow> v(1025);
        for (int i = 0; i <= 1024; i++) { const double k = 1 - i / 1024.0; v[size_t(i)] = { float(std::pow(k, 2.2) * .55), float(std::pow(k, 6) * .27) }; }
        return v;
    }();
    return t;
}
} // namespace

Frame globeFrame(const Body& b)
{
    return b.frame.ax[0] != 0 || b.frame.ax[1] != 0 || b.frame.ax[2] != 0 ? b.frame : frameOf(0, 0);
}
V3 globePoint(const Frame& fr, double pitch, double lat, double lon)
{
    const double c = std::cos(lat), a = c * std::cos(lon), b = c * std::sin(lon), z = std::sin(lat);
    V3 w;
    for (size_t i = 0; i < 3; i++) w[i] = fr.e1[i] * a + fr.e2[i] * b + fr.ax[i] * z;
    const double s = std::sin(pitch), k = std::cos(pitch);
    return { w[0], w[1] * s + w[2] * k, -w[1] * k + w[2] * s };
}
bool globePick(const Frame& fr, double pitch, double x, double y, double& lat, double& lon)
{
    const double d = x * x + y * y;
    if (d > .97) return false;
    const double z = std::sqrt(1 - d), s = std::sin(pitch), k = std::cos(pitch);
    const V3 w { x, y * s - z * k, y * k + z * s };
    const auto dot = [&](const V3& b) { return w[0] * b[0] + w[1] * b[1] + w[2] * b[2]; };
    lat = std::asin(clamp(dot(fr.ax), -1, 1));
    lon = std::atan2(dot(fr.e2), dot(fr.e1));
    return true;
}

struct Globes::Shell {
    int w = 0, h = 0;
    double ox = 0, oy = 0, R = 0, pitch = -9;
    Frame fr {};
    V3 light { 9, 9, 9 };
    const Atm* atm = nullptr;
    // o que não muda enquanto o mundo só gira: de onde vem a cor, e o que a luz faz com ela
    std::vector<float> u, v, lit;            // u: longitude sem o giro
    std::vector<uint16_t> add, dl, spec;     // add: 4 por ponto, a neblina somada (x64) e o quanto passa por ela
    std::vector<uint8_t> a;
    std::vector<QRgb> halo;
    std::vector<std::pair<int, int>> span;   // por linha, onde está o disco
    QImage img;
    // o ritmo
    double cx = 0, cy = 0, rr = 0, pt = -9;  // como foi pedido da última vez, na tela
    qint64 movedAt = -100000;
    double quality = 0;
};

Globes::Globes(QObject* parent) : QObject(parent) { m_clock.start(); }
void Globes::clear() { m_tex.clear(); m_shells.clear(); m_icons.clear(); m_planes.clear(); m_rings.clear(); m_galKey = 0; m_terrRev = 0xffffffffu; }
namespace {
const double QSTEPS[] = { 1, .82, .66, .52, .4 };
// O maior degrau que cabe no tempo. Esticar a pintura menor também custa (up): se nada cabe, vale o mais barato.
double stepFor(double msFull, double up, double budget, double top)
{
    double best = top, bestMs = 1e9;
    for (const double q : QSTEPS) {
        if (q > top + 1e-9) continue;
        const double ms = msFull * q * q + (q < 1 ? up : 0);
        if (ms <= budget) return q;
        if (ms < bestMs) { bestMs = ms; best = q; }
    }
    return best;
}
} // namespace
void Globes::setLevel(int level)
{
    m_level = std::clamp(level, 0, 3);
    m_rest = restTop();
    m_shells.clear();
    emit ready();
}
double Globes::restTop() const { return m_level == 0 ? .52 : m_level == 1 ? .82 : 1; }
// Um mundo grande: parado sai na melhor qualidade que o computador aguenta; com a mão nele, na que acompanha a mão.
double Globes::qualityFor(Shell& S, double cx, double cy, double R, double pitch, double mpx)
{
    const qint64 now = m_clock.elapsed();
    const bool first = S.rr == 0;
    if (std::fabs(S.cx - cx) > .3 || std::fabs(S.cy - cy) > .3 || std::fabs(S.rr - R) > .3 || std::fabs(S.pt - pitch) > 1e-4) {
        if (!first) S.movedAt = now;
        S.cx = cx; S.cy = cy; S.rr = R; S.pt = pitch;
    }
    const double top = restTop();
    if (m_level < 3 && m_spinMs > 0 && now - m_restAt > 1500) {
        // a folga entre descer (30 ms) e subir (16 ms) é o que impede de ficar indo e voltando
        const double full = m_spinMs * mpx;
        double q = m_rest;
        if (full * q * q > 30) q = stepFor(full, m_upMs * mpx, 24, top);
        else for (int i = 4; i >= 0; i--) if (QSTEPS[i] > m_rest + 1e-9 && QSTEPS[i] <= top + 1e-9 && full * QSTEPS[i] * QSTEPS[i] < 16) q = QSTEPS[i];
        if (q != m_rest) { m_rest = q; m_restAt = now; }
    }
    m_rest = std::min(m_rest, top);
    if (first || now - S.movedAt > 170) return m_rest;
    const double q = m_geoMs > 0 ? stepFor(m_geoMs * mpx, m_upMs * mpx, 13, m_rest) : m_rest;
    return std::max(q, m_level == 3 ? .66 : .4);
}
QString Globes::texKey(const Body& b) { return QStringLiteral("%1:%2:%3:%4").arg(int(b.body)).arg(int(b.type)).arg(b.look.seed).arg(b.texRev); }
// A textura pronta pra leitura: um ponto por palavra, com o brilho próprio no quarto byte.
Globes::Skin Globes::skinOf(const Body& b, int w)
{
    auto t = std::make_shared<Texture>(bodyTexture(b, w, w / 2));
    auto px = std::make_shared<std::vector<uint32_t>>(size_t(t->w) * size_t(t->h));
    Skin k;
    for (size_t i = 0; i < px->size(); i++) {
        const uint8_t e = t->emi.empty() ? 0 : t->emi[i];
        k.glows |= e > 0;
        (*px)[i] = uint32_t(t->rgb[i * 3]) | uint32_t(t->rgb[i * 3 + 1]) << 8 | uint32_t(t->rgb[i * 3 + 2]) << 16 | uint32_t(e) << 24;
    }
    if (w > 256) { t->rgb = {}; t->emi = {}; }   // a pequena ainda serve os ícones
    k.tex = t;
    k.px = px;
    return k;
}
const Globes::Skin& Globes::textureOf(const Body& b, int w)
{
    const QString k = texKey(b);
    Tex& e = m_tex[k];
    if (!e.best.tex) { e.best = skinOf(b, 128); e.w = 128; e.small = e.best.tex; }
    if (w > e.w && w > e.pend && m_running < 2) {
        e.pend = w;
        m_running++;
        auto l = std::make_shared<Body>(lite(b));
        QPointer<Globes> self(this);
        QThreadPool::globalInstance()->start([self, l, k, w]() {
            const Skin skin = skinOf(*l, w);
            QMetaObject::invokeMethod(qApp, [self, skin, k, w]() {
                if (!self) return;
                self->m_running--;
                auto it = self->m_tex.find(k);
                if (it != self->m_tex.end()) { if (w > it->w) { it->best = skin; it->w = w; } if (w <= 256) it->small = skin.tex; it->pend = 0; }
                emit self->ready();
            }, Qt::QueuedConnection);
        });
    }
    return e.best;
}
// A dos ícones fica numa gaveta à parte: a de perto, grande, não guarda o que eles leem.
const Texture& Globes::iconTex(const Body& b, int w)
{
    textureOf(b, w);
    Tex& e = m_tex[texKey(b)];
    if (w > 128 && e.small->w < w && e.w > w && e.pend == 0 && m_running < 2) {   // pulou direto pra grande
        e.pend = e.w;
        m_running++;
        const QString k = texKey(b);
        auto l = std::make_shared<Body>(lite(b));
        QPointer<Globes> self(this);
        QThreadPool::globalInstance()->start([self, l, k, w]() {
            const Skin skin = skinOf(*l, w);
            QMetaObject::invokeMethod(qApp, [self, skin, k]() {
                if (!self) return;
                self->m_running--;
                auto it = self->m_tex.find(k);
                if (it != self->m_tex.end()) { it->small = skin.tex; it->pend = 0; }
                emit self->ready();
            }, Qt::QueuedConnection);
        });
    }
    return *e.small;
}
// O grão fino é um só pra todos os mundos, feito uma vez em segundo plano.
void Globes::ensureDetail()
{
    if (m_detail || m_detailAsked) return;
    m_detailAsked = true;
    QPointer<Globes> self(this);
    QThreadPool::globalInstance()->start([self]() {
        auto d = std::make_shared<std::vector<uint8_t>>(size_t(DET_W) * DET_H);
        inRows(DET_H, [&](int j0, int j1) {
            for (int j = j0; j < j1; j++) {
                const double lat = (.5 - (j + .5) / DET_H) * PI_D, cl = std::cos(lat), z = std::sin(lat);
                for (int i = 0; i < DET_W; i++) {
                    const double lon = ((i + .5) / DET_W - .5) * TAU, x = cl * std::cos(lon), y = cl * std::sin(lon);
                    const double n = ns(x * 46, y * 46, z * 46) * .5 + ns(x * 110, y * 110, z * 110) * .32 + ns(x * 240, y * 240, z * 240) * .18;
                    (*d)[size_t(j) * DET_W + size_t(i)] = uint8_t(u8(n * 255));
                }
            }
        });
        QMetaObject::invokeMethod(qApp, [self, d]() { if (!self) return; self->m_detail = d; emit self->ready(); }, Qt::QueuedConnection);
    });
}

namespace {
// arco-tangente barato (erro de 1e-5), que é o que monta a esfera ponto a ponto
inline float atan2Fast(float y, float x)
{
    const float ax = std::fabs(x), ay = std::fabs(y), hi = std::max(ax, ay);
    if (hi == 0) return 0;
    const float q = std::min(ax, ay) / hi, s = q * q;
    float r = q * (0.99997726f + s * (-0.33262347f + s * (0.19354346f + s * (-0.11643287f + s * (0.05265332f + s * -0.01191911f)))));
    if (ay > ax) r = 1.57079633f - r;
    if (x < 0) r = 3.14159265f - r;
    return y < 0 ? -r : r;
}
// quatro números de uma vez: a cor e o brilho de um ponto
#if defined(__SSE2__) || defined(_M_X64)
struct F4 { __m128 v; };
inline F4 loadPx(uint32_t p) { const __m128i z = _mm_setzero_si128(); return { _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(int(p)), z), z)) }; }
inline F4 loadU16(const uint16_t* p) { return { _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p)), _mm_setzero_si128())) }; }
inline F4 all(float f) { return { _mm_set1_ps(f) }; }
inline F4 f4(float a, float b, float c, float d) { return { _mm_setr_ps(a, b, c, d) }; }
inline F4 operator+(F4 a, F4 b) { return { _mm_add_ps(a.v, b.v) }; }
inline F4 operator*(F4 a, F4 b) { return { _mm_mul_ps(a.v, b.v) }; }
inline float lane3(F4 a) { return _mm_cvtss_f32(_mm_shuffle_ps(a.v, a.v, 0xff)); }
inline QRgb pack(F4 a)
{
    const __m128i i = _mm_cvttps_epi32(_mm_shuffle_ps(a.v, a.v, _MM_SHUFFLE(3, 0, 1, 2)));
    const __m128i w = _mm_packs_epi32(i, i);
    return QRgb(_mm_cvtsi128_si32(_mm_packus_epi16(w, w))) | 0xff000000u;
}
#else
struct F4 { float v[4]; };
inline F4 loadPx(uint32_t p) { return { { float(p & 255), float((p >> 8) & 255), float((p >> 16) & 255), float(p >> 24) } }; }
inline F4 loadU16(const uint16_t* p) { return { { float(p[0]), float(p[1]), float(p[2]), float(p[3]) } }; }
inline F4 all(float f) { return { { f, f, f, f } }; }
inline F4 f4(float a, float b, float c, float d) { return { { a, b, c, d } }; }
inline F4 operator+(F4 a, F4 b) { return { { a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2], a.v[3] + b.v[3] } }; }
inline F4 operator*(F4 a, F4 b) { return { { a.v[0] * b.v[0], a.v[1] * b.v[1], a.v[2] * b.v[2], a.v[3] * b.v[3] } }; }
inline float lane3(F4 a) { return a.v[3]; }
inline QRgb pack(F4 a) { const auto c = [](float f) { return f <= 0 ? 0 : f >= 255 ? 255 : int(f); }; return qRgb(c(a.v[0]), c(a.v[1]), c(a.v[2])); }
#endif
inline uint16_t u16(double v) { return uint16_t(v <= 0 ? 0 : v >= 65535 ? 65535 : v + .5); }
} // namespace
void Globes::sphere(QPainter& p, const QRectF& view, const QString& slot, const Body& b, double cx, double cy, double R, const GlobeLook& look, double dpr)
{
    if (R < 1) return;
    const double pad = R * 1.16;
    const QRectF box = QRectF(cx - pad, cy - pad, pad * 2, pad * 2).intersected(view);
    if (box.width() < 1 || box.height() < 1) return;
    auto& sh = m_shells[slot];
    if (!sh) sh = std::make_shared<Shell>();
    Shell& S = *sh;
    const bool big = R > 120;
    if (big) m_quality = qualityFor(S, cx, cy, R, look.pitch, box.width() * box.height() * dpr * dpr / 1e6);
    QElapsedTimer cost;
    cost.start();
    const double s = dpr * (big ? m_quality : 1);
    const int x0 = int(std::floor(box.left() * s)), y0 = int(std::floor(box.top() * s));
    const int w = int(std::ceil(box.right() * s)) - x0, h = int(std::ceil(box.bottom() * s)) - y0;
    if (w < 1 || h < 1) return;
    const double RR = R * s, ox = cx * s - x0, oy = cy * s - y0;
    const Frame fr = globeFrame(b);
    const Atm* atm = atmOf(b);
    const size_t n = size_t(w) * size_t(h);
    const V3 L = look.light;
    const bool geo = S.w != w || S.h != h || std::fabs(S.ox - ox) > .02 || std::fabs(S.oy - oy) > .02 || std::fabs(S.R - RR) > .02 || S.pitch != look.pitch || S.fr.ax != fr.ax || S.fr.e1 != fr.e1
                     || S.light != L || S.atm != atm;
    if (geo) {
        if (S.w != w || S.h != h) {
            S.u.resize(n); S.v.resize(n); S.lit.resize(n); S.add.resize(n * 4); S.dl.resize(n); S.spec.resize(n); S.a.resize(n); S.halo.resize(n); S.span.resize(size_t(h));
            S.img = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
        }
        S.w = w; S.h = h; S.ox = ox; S.oy = oy; S.R = RR; S.pitch = look.pitch; S.fr = fr; S.light = L; S.atm = atm;
        const float sp = float(std::sin(look.pitch)), cp = float(std::cos(look.pitch));
        const auto& DT = dlTable();
        const auto& ZT = zTable();
        double hx = L[0], hy = L[1], hz = L[2] + 1;
        { const double m = std::sqrt(hx * hx + hy * hy + hz * hz); if (m > 0) { hx /= m; hy /= m; hz /= m; } }
        const float ac0 = atm ? float(atm->c[0] * 255) : 0, ac1 = atm ? float(atm->c[1] * 255) : 0, ac2 = atm ? float(atm->c[2] * 255) : 0, ak = atm ? float(atm->k) : 0;
        const float E1[3] = { float(fr.e1[0]), float(fr.e1[1]), float(fr.e1[2]) }, E2[3] = { float(fr.e2[0]), float(fr.e2[1]), float(fr.e2[2]) }, AX[3] = { float(fr.ax[0]), float(fr.ax[1]), float(fr.ax[2]) };
        uchar* bits = S.img.bits();
        const qsizetype bpl = S.img.bytesPerLine();
        inRows(h, [&](int jA, int jB) {
            for (int j = jA; j < jB; j++) {
                const double qyd = -(j + .5 - oy) / RR;
                const float qy = float(qyd);
                QRgb* out = reinterpret_cast<QRgb*>(bits + bpl * j);
                size_t k = size_t(j) * size_t(w);
                int first = w, last = 0;
                for (int i = 0; i < w; i++, k++) {
                    const double qxd = (i + .5 - ox) / RR, d2d = qxd * qxd + qyd * qyd;
                    const float qx = float(qxd), d2 = float(d2d);
                    QRgb halo = 0;
                    if (atm && d2 > .94f && d2 < 1.44f) {
                        const double d = std::sqrt(d2d), m = std::sqrt(d2d + .0225), dd = (qxd * L[0] + qyd * L[1] + .15 * L[2]) / m;
                        const double g = std::exp(-(d - 1) * 26) * smooth(-.55, .75, dd) * atm->k * .75 * smooth(.97, 1.005, d);
                        const double r = atm->c[0] * g * 255, gg = atm->c[1] * g * 255, bb = atm->c[2] * g * 255;
                        halo = d <= .97 || d > 1.2 ? 0 : qRgba(u8(r), u8(gg), u8(bb), u8(std::max({ g * .55 * 255, r, gg, bb })));
                    }
                    S.halo[k] = halo;
                    const double a = d2d < 1.21 ? clamp((1 - std::sqrt(d2d)) * RR + .5, 0, 1) : 0;
                    S.a[k] = uint8_t(a * 255 + .5);
                    if (!S.a[k]) { out[i] = halo; continue; }
                    if (first > i) first = i;
                    last = i + 1;
                    const float z = std::sqrt(std::max(0.f, 1 - d2));
                    const float wy = qy * sp - z * cp, wz = qy * cp + z * sp;
                    const float b0 = qx * E1[0] + wy * E1[1] + wz * E1[2], b1 = qx * E2[0] + wy * E2[1] + wz * E2[2], b2 = qx * AX[0] + wy * AX[1] + wz * AX[2];
                    S.u[k] = atan2Fast(b1, b0) * float(1 / TAU) + .5f;
                    S.v[k] = .5f - atan2Fast(b2, std::sqrt(b0 * b0 + b1 * b1)) * float(1 / PI_D);
                    const float nx = std::min(1.f, std::max(-1.f, qx)), ny = std::min(1.f, std::max(-1.f, qy));
                    const float dl = float(nx * L[0] + ny * L[1] + z * L[2]);
                    const int di = std::min(1024, std::max(0, int((dl + 1) * 512 + .5f)));
                    const DlRow& q = DT[size_t(di)];
                    S.dl[k] = uint16_t(di);
                    const float nh = std::max(0.f, float(nx * hx + ny * hy + z * hz)), n2 = nh * nh, n4 = n2 * n2, n8 = n4 * n4;
                    S.spec[k] = u16(n8 * n8 * n2 * q.specK * 65535);
                    float inv = 1, c0 = 0, c1 = 0, c2 = 0;
                    if (atm) {
                        const ZRow& zr = ZT[size_t(std::min(1024, std::max(0, int(z * 1024))))];
                        const float haze = zr.haze * ak * q.dk, e = zr.rim * ak * q.dk, k2 = q.hazeHk * haze + e, du = q.dusk * ak * 255.f;
                        inv = 1 - haze;
                        c0 = du * inv + ac0 * k2; c1 = du * .45f * inv + ac1 * k2; c2 = du * .18f * inv + ac2 * k2;
                    }
                    S.lit[k] = q.lit * inv;
                    uint16_t* ad = S.add.data() + k * 4;
                    ad[0] = u16(c0 * 64); ad[1] = u16(c1 * 64); ad[2] = u16(c2 * 64); ad[3] = u16(std::max(0.f, inv) * 65535);
                }
                S.span[size_t(j)] = { first, last };
            }
        });
    }
    const Skin& skin = textureOf(b, R > 700 && m_level == 3 ? 4096 : R > 420 && m_level > 0 ? 2048 : R > 150 ? 1024 : R > 60 ? 512 : 256);
    const Texture& tex = *skin.tex;
    const bool wantDet = look.detail > 0 && m_level > 0;
    if (wantDet) ensureDetail();
    const std::shared_ptr<std::vector<uint8_t>> det = wantDet ? m_detail : nullptr;
    const auto& DT = dlTable();
    const int tw = tex.w, th = tex.h;
    const uint32_t* rgb = skin.px->data();
    const bool glows = skin.glows, hasSpec = !tex.spec.empty(), hasCity = !tex.city.empty();
    double turn = look.spin / TAU;
    turn -= std::floor(turn);
    const float du0 = float(turn), detK = float(look.detail) * .26f / 255.f;
    uchar* bits = S.img.bits();
    const qsizetype bpl = S.img.bytesPerLine();
    inRows(h, [&](int jA, int jB) {
        for (int j = jA; j < jB; j++) {
            QRgb* out = reinterpret_cast<QRgb*>(bits + bpl * j);
            const auto [i0, i1] = S.span[size_t(j)];
            size_t k = size_t(j) * size_t(w) + size_t(i0);
            for (int i = i0; i < i1; i++, k++) {
                const int a = S.a[k];
                if (!a) continue;
                float u = S.u[k] + du0;
                if (u >= 1) u -= 1;
                const float v = S.v[k];
                const float fu = u * tw - .5f, fv = std::min(std::max(v * th - .5f, 0.f), th - 1.001f);
                const int x = fu < 0 ? -1 : int(fu), y = int(fv);
                const float dx = fu - x, dy = fv - y;
                const int ia = x < 0 ? tw - 1 : x >= tw ? 0 : x, ib = ia + 1 >= tw ? 0 : ia + 1;
                const uint32_t *T0 = rgb + size_t(y) * size_t(tw), *T1 = T0 + tw;
                F4 c = loadPx(T0[ia]) * all((1 - dx) * (1 - dy)) + loadPx(T0[ib]) * all(dx * (1 - dy)) + loadPx(T1[ia]) * all((1 - dx) * dy) + loadPx(T1[ib]) * all(dx * dy);
                float lit = S.lit[k];
                if (det) {
                    const int di = std::min(DET_W - 1, int(u * DET_W)), dj = std::min(DET_H - 1, std::max(0, int(v * DET_H)));
                    lit *= 1.f + (float((*det)[size_t(dj) * DET_W + size_t(di)]) - 127.5f) * detK;
                }
                const uint16_t* ad = S.add.data() + k * 4;
                F4 o = loadU16(ad) * all(1 / 64.f);
                if (glows) {
                    const float em = lane3(c) * (1.3f / 255.f / 65535.f) * (1 - DT[S.dl[k]].day * .65f) * ad[3];
                    o = o + c * f4(lit + em, lit + em * .8f, lit + em * .6f, 0);
                } else o = o + c * all(lit);
                if (hasSpec && S.spec[k]) {
                    const uint8_t sm = tex.spec[size_t((dy < .5f ? y : y + 1) * tw + (dx < .5f ? ia : ib))];
                    if (sm) { const float q = S.spec[k] * (1 / 65535.f) * sm * ad[3] * (1 / 65535.f); o = o + f4(q, q * .97f, q * .9f, 0); }
                }
                if (hasCity) {
                    const float night = DT[S.dl[k]].night;
                    if (night > 0) {
                        const int cw = tex.cw, ch = tex.ch;
                        const float cu = u * cw - .5f, cv = std::min(std::max(v * ch - .5f, 0.f), ch - 1.001f);
                        const int a0 = cu < 0 ? -1 : int(cu), bb = int(cv);
                        const float ex = cu - a0, ey = cv - bb;
                        const int ca = a0 < 0 ? cw - 1 : a0 >= cw ? 0 : a0, cb = ca + 1 >= cw ? 0 : ca + 1;
                        const uint8_t* cm = tex.city.data();
                        const float q = ((cm[bb * cw + ca] * (1 - ex) + cm[bb * cw + cb] * ex) * (1 - ey) + (cm[(bb + 1) * cw + ca] * (1 - ex) + cm[(bb + 1) * cw + cb] * ex) * ey) / 255.f;
                        if (q > 0) { const float kk = std::min(1.f, q * 1.45f) * night * 255.f * ad[3] * (1 / 65535.f); o = o + f4(kk, kk * (.64f + .28f * q), kk * (.28f + .36f * q), 0); }
                    }
                }
                const QRgb rgb8 = pack(o);
                if (a == 255) { out[i] = rgb8; continue; }
                const QRgb H = S.halo[k];
                const int na = 255 - a;
                out[i] = qRgba((qRed(rgb8) * a + qRed(H) * na) / 255, (qGreen(rgb8) * a + qGreen(H) * na) / 255, (qBlue(rgb8) * a + qBlue(H) * na) / 255, std::min(255, a + qAlpha(H) * na / 255));
            }
        }
    });
    if (big) {   // quanto custou, por milhão de pontos
        const double ms = cost.nsecsElapsed() / 1e6 / std::max(.02, double(n) / 1e6);
        double& e = geo ? m_geoMs : m_spinMs;
        e = e <= 0 ? ms : e + (std::min(ms, e * 2) - e) * .12;
    }
    p.save();
    const bool stretch = std::fabs(s - dpr) > 1e-6;
    p.setRenderHint(QPainter::SmoothPixmapTransform, stretch);
    cost.restart();
    p.drawImage(QRectF(x0 / s, y0 / s, w / s, h / s), S.img);
    if (stretch && big) {
        const double ms = cost.nsecsElapsed() / 1e6 / std::max(.02, box.width() * box.height() * dpr * dpr / 1e6);
        m_upMs += (std::min(ms, m_upMs * 2) - m_upMs) * .12;
    }
    p.restore();
}

// Metade de trás ou da frente do anel, pixel a pixel: cada ponto da tela volta pro plano do anel, e o raio diz a faixa.
// A faixa vem da soma acumulada, então a borda sai lisa em qualquer tamanho.
void Globes::rings(QPainter& p, const Body& b, double cx, double cy, double R, double pitch, bool front)
{
    if (!b.rings) return;
    const Frame fr = globeFrame(b);
    const double in = b.rings->inner, out = b.rings->outer, span = (out - in) * R;
    if (span < .2) return;
    const V3 A = globePoint(fr, pitch, 0, 0), B = globePoint(fr, pitch, 0, PI_D / 2);
    double det = A[0] * B[1] - A[1] * B[0];
    if (std::fabs(det) < 1e-3) det = det < 0 ? -1e-3 : 1e-3;   // de perfil: um fio
    const double dpr = p.device() ? p.device()->devicePixelRatioF() : 1, s = dpr * (R > 120 ? m_quality : 1);
    const double hx = std::hypot(A[0], B[0]) * out * R + 2, hy = std::hypot(A[1], B[1]) * out * R + 2;
    const QRectF seen = p.worldTransform().inverted().mapRect(QRectF(p.window()));
    const QRectF box = QRectF(cx - hx, cy - hy, hx * 2, hy * 2).intersected(seen);
    if (box.width() < 1 || box.height() < 1) return;
    const int x0 = int(std::floor(box.left() * s)), y0 = int(std::floor(box.top() * s));
    const int w = int(std::ceil(box.right() * s)) - x0, h = int(std::ceil(box.bottom() * s)) - y0;
    if (w < 1 || h < 1) return;
    const QString rk = texKey(b) + QLatin1Char(front ? 'f' : 'b') + QLatin1Char(R > 120 ? 'B' : 's');
    const std::array<double, 10> sig { A[0], A[1], A[2], B[0], B[1], B[2], cx * s - x0, cy * s - y0, R * s, s };
    RingImg& kept = m_rings[rk];
    if (kept.sig == sig && kept.img.width() == w && kept.img.height() == h) {
        p.save();
        p.setRenderHint(QPainter::SmoothPixmapTransform, std::fabs(s - dpr) > 1e-6);
        p.drawImage(QRectF(x0 / s, y0 / s, w / s, h / s), kept.img);
        p.restore();
        return;
    }
    const int N = std::max(8, std::min(72, int(span / 3 + .5)));
    struct Acc { float a, r, g, b; };
    std::vector<Acc> acc(size_t(N) + 1, Acc { 0, 0, 0, 0 });
    for (int k = 0; k < N; k++) {
        const double f = (k + .5) / N * 10 - .5;
        const int f0 = std::max(0, int(std::floor(f))), f1 = std::min(9, f0 + 1);
        const double al = RAL[f0] + (RAL[f1] - RAL[f0]) * std::max(0., f - f0), nn = std::sin(k * 12.9898 + out * 7) * 43758.5453, q = .8 + .35 * (nn - std::floor(nn));
        const double a = std::min(.8, al * q), sh = double(k) / N * 30;
        const Acc& o = acc[size_t(k)];
        acc[size_t(k) + 1] = { float(o.a + a * 255), float(o.r + a * (224 - sh)), float(o.g + a * (204 - sh)), float(o.b + a * (172 - sh * .7)) };
    }
    const double RR = R * s, ox = cx * s - x0, oy = cy * s - y0, ii = 1 / det / RR;
    const double c0 = B[1] * ii, c1 = -B[0] * ii, s0 = -A[1] * ii, s1 = A[0] * ii, kN = N / (out - in);
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    uchar* bits = img.bits();
    const qsizetype bpl = img.bytesPerLine();
    const double lo2 = (in * .9) * (in * .9), far = std::sqrt(c0 * c0 + c1 * c1 + s0 * s0 + s1 * s1),   // nenhum ponto cobre mais anel que isto
                 hi2 = (out + far) * (out + far), low2 = in > far ? (in - far) * (in - far) : 0;
    inRows(h, [&](int j0, int j1) {
        const auto at = [&](double t) {
            t = t < 0 ? 0 : t > N ? N : t;
            const int i = std::min(N - 1, int(t));
            const float f = float(t - i);
            const Acc &a = acc[size_t(i)], &c = acc[size_t(i) + 1];
            return Acc { a.a + (c.a - a.a) * f, a.r + (c.r - a.r) * f, a.g + (c.g - a.g) * f, a.b + (c.b - a.b) * f };
        };
        for (int j = j0; j < j1; j++) {
            QRgb* o = reinterpret_cast<QRgb*>(bits + bpl * j);
            const double qy = -(j + .5 - oy);
            for (int i = 0; i < w; i++) {
                o[i] = 0;
                const double qx = i + .5 - ox, c = qx * c0 + qy * c1, d = qx * s0 + qy * s1, r2 = c * c + d * d;
                if ((A[2] * c + B[2] * d >= 0) != front || r2 > hi2 || r2 < low2) continue;
                const double r = std::sqrt(r2);
                if (r <= 0) continue;
                // quanto do anel cabe neste pixel
                const double gx = (c * c0 + d * s0) / r, gy = (c * c1 + d * s1) / r, fw = std::max(1e-6, std::sqrt(gx * gx + gy * gy));
                if (r + fw < in || r - fw > out || (r2 < lo2 && fw < in * .1)) continue;
                const double t = (r - in) * kN, hw = fw * kN * .5;
                const Acc u = at(t - hw), v = at(t + hw);
                const float k = float(1 / (2 * hw));
                const int al = u8((v.a - u.a) * k);
                if (al <= 0) continue;
                o[i] = qRgba(std::min(al, u8((v.r - u.r) * k)), std::min(al, u8((v.g - u.g) * k)), std::min(al, u8((v.b - u.b) * k)), al);
            }
        }
    });
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(QRectF(x0 / s, y0 / s, w / s, h / s), img);
    p.restore();
    if (R > 120) { kept.sig = sig; kept.img = img; }
}

void Globes::starGlow(QPainter& p, double x, double y, double r, const QColor& c)
{
    QRadialGradient q(x, y, r);
    QColor a = c, z = c;
    a.setAlphaF(.85f); z.setAlphaF(0);
    q.setColorAt(0, Qt::white); q.setColorAt(.22, QColor(255, 250, 235)); q.setColorAt(.4, a); q.setColorAt(1, z);
    p.setPen(Qt::NoPen);
    p.setBrush(q);
    p.drawEllipse(QPointF(x, y), r, r);
}
QImage Globes::starBall(const QColor& c, int px, double dpr)
{
    const QString k = QStringLiteral("*%1|%2|%3").arg(c.rgb()).arg(px).arg(dpr);
    auto it = m_icons.constFind(k);
    if (it != m_icons.constEnd()) return it.value();
    QImage img(QSize(px, px) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    { QPainter p(&img); p.setRenderHint(QPainter::Antialiasing); starGlow(p, px / 2., px / 2., px * .475, c); }
    m_icons.insert(k, img);
    return img;
}
QImage Globes::ball(const Body& b, int px, double dpr, bool withRings)
{
    const bool rg = withRings && b.rings;
    const Texture& tex = iconTex(b, px > 24 ? 256 : 128);
    const QString k = QStringLiteral("%1|%2|%3|%4|%5").arg(texKey(b)).arg(px).arg(dpr).arg(rg).arg(tex.w);
    auto it = m_icons.constFind(k);
    if (it != m_icons.constEnd()) return it.value();
    const int D = std::max(4, int(px * dpr * .9 * (rg ? .72 : 1)));
    const SphereTable tab = sphereTable(D, 0, .28, globeFrame(b));
    QImage raw(D, D, QImage::Format_RGBA8888);
    raw.fill(Qt::transparent);
    static const V3 L = [] { const double x = -.62, y = .4, z = .66, m = std::sqrt(x * x + y * y + z * z); return V3 { x / m, y / m, z / m }; }();
    shadeSphere(raw.bits(), tab, tex, .6, &L, atmOf(b));
    QImage img(QSize(px, px) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        const double m = img.width() / 2.;
        p.drawImage(QRectF(m - D / 2., m - D / 2., D, D), raw);
        if (rg) {
            p.translate(m, m);
            p.rotate(-17);
            p.setPen(QPen(QColor(225, 205, 170, 191), img.width() * .055));
            p.setBrush(Qt::NoBrush);
            const double a = img.width() * .46, c = img.width() * .11;
            p.drawArc(QRectF(-a, -c, a * 2, c * 2), 186 * 16, 168 * 16);
        }
    }
    img.setDevicePixelRatio(dpr);
    m_icons.insert(k, img);
    return img;
}
QImage Globes::model(const std::string& type, uint32_t seed, int px, double dpr)
{
    const QString k = QStringLiteral("m%1|%2|%3|%4").arg(QString::fromStdString(type)).arg(seed).arg(px).arg(dpr);
    auto it = m_icons.constFind(k);
    if (it != m_icons.constEnd()) return it.value();
    QImage img(QSize(px, px) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        beginFrame(60);
        paintModelArt(p, type, seed, img.width(), 9, .6, .95, QStringLiteral("gl:") + k);
    }
    img.setDevicePixelRatio(dpr);
    m_icons.insert(k, img);
    return img;
}

// ── a galáxia inclinada ──
bool Globes::project(const Cam& c, double W, double H, double x, double y, QPointF& out, double& k)
{
    const double Z = H / c.span, dist = c.span * 1.7, cr = std::cos(c.rot), sr = std::sin(c.rot), dx = x - c.x, dy = y - c.y;
    const double u = dx * cr - dy * sr, v = dx * sr + dy * cr, w = 1 + v * std::sin(c.tilt) / dist;
    if (w < .05) return false;
    out = QPointF(W / 2 + u / w * Z, H / 2 - v * std::cos(c.tilt) / w * Z);
    k = 1 / w;
    return true;
}
// Os territórios num quadro só: de quem é cada ponto e quão fundo ele está (metade = a fronteira).
void Globes::buildTerr(Doc& d)
{
    if (m_terrRev == d.rev) return;
    m_terrRev = d.rev;
    m_terrV.assign(size_t(TERR_N) * TERR_N, 0);
    m_terrI.assign(size_t(TERR_N) * TERR_N, 0);
    m_terrC.clear(); m_terrK.clear();
    std::vector<TerrField> F;
    for (const auto& r : d.regions) {
        TerrField f = terrField(d, *r);
        if (terrEmpty(f) || F.size() > 250) continue;
        F.push_back(std::move(f));
        m_terrC.push_back(QColor(r->color)); m_terrK.push_back(r->key);
    }
    if (F.empty()) return;
    // A forma pintada pode ter centenas de pinceladas: cada uma só faz conta em volta dela, e o resto da peça (as bolhas)
    // entra depois. A torção da borda é sempre a mesma, fica guardada.
    const auto wx = [](int i) { return (i + .5) / TERR_N * 2.3 - 1.15; };
    const auto wy = [](int j) { return 1.15 - (j + .5) / TERR_N * 2.3; };
    std::vector<std::vector<float>> drawn(F.size());
    static std::vector<float> bend;
    for (size_t q = 0; q < F.size(); q++) {
        if (!F[q].hard) continue;
        if (bend.empty()) {
            bend.resize(size_t(TERR_N) * TERR_N * 2);
            inRows(TERR_N, [&](int j0, int j1) {
                for (int j = j0; j < j1; j++) for (int i = 0; i < TERR_N; i++) {
                    double x = wx(i), y = wy(j);
                    terrWarp(x, y);
                    const size_t k = (size_t(j) * TERR_N + size_t(i)) * 2;
                    bend[k] = float(x); bend[k + 1] = float(y);
                }
            });
        }
        drawn[q].assign(size_t(TERR_N) * TERR_N, 1e9f);
        std::vector<float>& g = drawn[q];
        for (const auto& s : F[q].stamps) {
            const float sx = float(s[0]), sy = float(s[1]), sr = float(std::fabs(s[2]));
            const double R = double(sr) + .09 + TERR_WARP;
            const int i0 = std::max(0, int((s[0] - R + 1.15) / 2.3 * TERR_N)), i1 = std::min(TERR_N - 1, int((s[0] + R + 1.15) / 2.3 * TERR_N) + 1);
            const int j0 = std::max(0, int((1.15 - s[1] - R) / 2.3 * TERR_N)), j1 = std::min(TERR_N - 1, int((1.15 - s[1] + R) / 2.3 * TERR_N) + 1);
            for (int j = j0; j <= j1; j++) {
                float* line = g.data() + size_t(j) * TERR_N;
                const float* b = bend.data() + size_t(j) * TERR_N * 2;
                for (int i = i0; i <= i1; i++) {
                    const float u = b[i * 2] - sx, v = b[i * 2 + 1] - sy, d = std::sqrt(u * u + v * v) - sr;
                    line[i] = s[2] > 0 ? std::min(line[i], d) : std::max(line[i], -d);
                }
            }
        }
        F[q].stamps.clear();
    }
    inRows(TERR_N, [&](int j0, int j1) {
        for (int j = j0; j < j1; j++) for (int i = 0; i < TERR_N; i++) {
            const double x = (i + .5) / TERR_N * 2.3 - 1.15, y = 1.15 - (j + .5) / TERR_N * 2.3;
            double best = 1e9;
            size_t bi = 0;
            for (size_t q = 0; q < F.size(); q++) {
                if (F[q].hard) {
                    double dd = double(drawn[q][size_t(j) * TERR_N + size_t(i)]);
                    if (!F[q].pts.empty()) dd = std::min(dd, terrDist(F[q], x, y));
                    if (dd < best) { best = dd; bi = q; }
                    continue;
                }
                const double dd = terrDist(F[q], x, y); if (dd < best) { best = dd; bi = q; }
            }
            const size_t k = size_t(j) * TERR_N + size_t(i);
            m_terrI[k] = uint8_t(bi);
            m_terrV[k] = uint8_t(u8((.5 - best / .16) * 255));
        }
    });
}
void Globes::plane(QPainter& p, const QRectF& rect, const Cam& c, Doc& d, const QString& hiRegion, double veil, double dpr, const QString& slot)
{
    // andando, sai com menos pontos se o computador não acompanha; parou, sai inteira
    const bool large = rect.width() > 500;
    const qint64 now = m_clock.elapsed();
    if (large) {
        const QString pose = QStringLiteral("%1|%2|%3|%4|%5").arg(c.x, 0, 'f', 5).arg(c.y, 0, 'f', 5).arg(c.span, 0, 'f', 5).arg(c.tilt, 0, 'f', 4).arg(c.rot, 0, 'f', 4);
        if (pose != m_planePose) { m_planePose = pose; m_planeMovedAt = now; }
        const double full = m_planeMs * rect.width() * rect.height() * dpr * dpr / 1e6;
        m_planeQ = now - m_planeMovedAt < 170 && m_planeMs > 0 ? std::max(.52, stepFor(full, m_upMs * rect.width() * rect.height() * dpr * dpr / 1e6, 18, 1)) : 1;
    }
    const double q = dpr * (large ? m_planeQ : 1);
    const int W = std::max(1, int(rect.width() * q)), H = std::max(1, int(rect.height() * q));
    if (m_galKey != d.galImg.cacheKey()) {
        m_galKey = d.galImg.cacheKey();
        m_gal.clear();
        m_planes.clear();
        m_terrRev = 0xffffffffu;
        uint8_t lut[256];
        for (int i = 0; i < 256; i++) { double g = std::pow(i / 255., 1.05) * 1.35; g = g / (1 + g * .42); lut[i] = uint8_t(u8(g * 255)); }
        QImage img = d.galImg.convertToFormat(QImage::Format_RGB32);
        for (int y = 0; y < img.height(); y++) { QRgb* r = reinterpret_cast<QRgb*>(img.scanLine(y)); for (int x = 0; x < img.width(); x++) r[x] = qRgb(lut[qRed(r[x])], lut[qGreen(r[x])], lut[qBlue(r[x])]); }
        while (img.width() > 60) { m_gal.push_back(img); img = img.scaled(img.width() / 2, img.height() / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation); }
    }
    buildTerr(d);
    if (m_gal.empty()) return;
    PlaneImg& out = m_planes[slot];
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9").arg(W).arg(H).arg(c.x, 0, 'f', 5).arg(c.y, 0, 'f', 5).arg(c.span, 0, 'f', 5).arg(c.tilt, 0, 'f', 4).arg(c.rot, 0, 'f', 4).arg(hiRegion).arg(d.rev) + QString::number(veil, 'f', 3);
    if (out.key != key) {
        out.key = key;
        if (out.img.width() != W || out.img.height() != H) out.img = QImage(W, H, QImage::Format_RGB32);
        // o tamanho da foto pelo tamanho dela na tela
        size_t lv = 0;
        while (lv + 1 < m_gal.size() && m_gal[lv].width() / 2.3 * c.span > H * 1.6) lv++;
        const QImage& G = m_gal[lv];
        const int GW = G.width(), GH = G.height();
        const uchar* gb0 = G.constBits();
        const qsizetype gbl = G.bytesPerLine();
        const double Z = H / c.span, ct = std::cos(c.tilt), st = std::sin(c.tilt), dist = c.span * 1.7, cr = std::cos(c.rot), sr = std::sin(c.rot);
        // a fronteira tem a mesma espessura na tela em qualquer zoom
        const double aa = clamp(1.3 * q / (Z * .16), 1e-3, .09);
        int hi = -1;
        for (size_t i = 0; i < m_terrK.size(); i++) if (m_terrK[i] == hiRegion) hi = int(i);
        const bool terr = !m_terrK.empty();
        QElapsedTimer cost;
        cost.start();
        uchar* bits = out.img.bits();
        const qsizetype bpl = out.img.bytesPerLine();
        const double cell = std::max(1., 2 * q);
        inRows(H, [&](int j0, int j1) {
            for (int j = j0; j < j1; j++) {
                QRgb* o = reinterpret_cast<QRgb*>(bits + bpl * j);
                const double sy = -((j + .5) - H / 2.) / Z, den = ct - sy * st / dist;
                int lastC = -1;
                double star = 0;
                for (int i = 0; i < W; i++) {
                    double r = 3, g = 4, b = 7.6;
                    if (const int ci = int(i / cell); ci != lastC) {   // o chuvisco de estrelas do fundo
                        lastC = ci;
                        const double h0 = std::sin(ci * 12.9898 + std::floor(j / cell) * 78.233) * 43758.5453, f = h0 - std::floor(h0);
                        star = f > .9965 ? (f - .9965) * 180 * 255 : 0;
                    }
                    if (star > 0) { r += .5 * star; g += .55 * star; b += .65 * star; }
                    if (den > .02) {
                        const double sx = (i + .5 - W / 2.) / Z, v = sy / den, w = 1 + v * st / dist, uu = sx * w;
                        const double x = uu * cr + v * sr + c.x, y = -uu * sr + v * cr + c.y, U = (x + 1.15) / 2.3, V = (1.15 - y) / 2.3;
                        if (U > 0 && U < 1 && V > 0 && V < 1) {
                            const double ib = smooth(0, .06, U) * smooth(0, .06, 1 - U) * smooth(0, .06, V) * smooth(0, .06, 1 - V);
                            const double fx = clamp(U * GW - .5, 0, GW - 1.001), fy = clamp(V * GH - .5, 0, GH - 1.001);
                            const int ix = int(fx), iy = int(fy);
                            const double ax = fx - ix, ay = fy - iy;
                            const QRgb* A = reinterpret_cast<const QRgb*>(gb0 + gbl * iy) + ix;
                            const QRgb* B = reinterpret_cast<const QRgb*>(gb0 + gbl * (iy + 1)) + ix;
                            const double w00 = (1 - ax) * (1 - ay), w10 = ax * (1 - ay), w01 = (1 - ax) * ay, w11 = ax * ay;
                            const double gr = qRed(A[0]) * w00 + qRed(A[1]) * w10 + qRed(B[0]) * w01 + qRed(B[1]) * w11;
                            const double gg = qGreen(A[0]) * w00 + qGreen(A[1]) * w10 + qGreen(B[0]) * w01 + qGreen(B[1]) * w11;
                            const double gb = qBlue(A[0]) * w00 + qBlue(A[1]) * w10 + qBlue(B[0]) * w01 + qBlue(B[1]) * w11;
                            double al = 0, inside = 0;
                            int who = -1;
                            if (terr) {
                                const double tx = clamp(U * TERR_N - .5, 0, TERR_N - 1.001), ty = clamp(V * TERR_N - .5, 0, TERR_N - 1.001);
                                const int tix = int(tx), tiy = int(ty);
                                const double bx = tx - tix, by = ty - tiy;
                                const uint8_t* T = m_terrV.data() + size_t(tiy) * TERR_N + size_t(tix);
                                const double val = ((T[0] * (1 - bx) + T[1] * bx) * (1 - by) + (T[TERR_N] * (1 - bx) + T[TERR_N + 1] * bx) * by) / 255;
                                if (val > .3) {
                                    who = m_terrI[size_t(by < .5 ? tiy : tiy + 1) * TERR_N + size_t(bx < .5 ? tix : tix + 1)];
                                    const double h = who == hi ? 1 : 0, in = smooth(.5 - aa, .5 + aa, val);
                                    const double edge = 1 - smooth(aa * .35, aa * 1.25 + .004, std::fabs(val - .5)), glow = in * (1 - smooth(.5, .78, val));
                                    al = clamp(in * .05 + glow * .20 * (.5 + .6 * h) + edge * (.55 + .4 * h), 0, .95) * ib;
                                    inside = in * h;
                                }
                            }
                            const double dim = veil * (1 - inside), gk = ib * 1.12 * (1 - dim * .55);
                            r += gr * gk; g += gg * gk; b += gb * gk;
                            if (al > 0) {
                                const QColor& tc = m_terrC[size_t(who)];
                                al *= 1 - dim * .25;
                                r += (tc.red() - r) * al; g += (tc.green() - g) * al; b += (tc.blue() - b) * al;
                            }
                        }
                    }
                    o[i] = qRgb(u8(r), u8(g), u8(b));
                }
            }
        });
        if (large) {
            const double ms = cost.nsecsElapsed() / 1e6 / std::max(.02, double(W) * H / 1e6);
            m_planeMs = m_planeMs <= 0 ? ms : m_planeMs + (std::min(ms, m_planeMs * 2) - m_planeMs) * .12;
        }
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(rect, out.img);
    p.restore();
}

} // namespace galaxy
