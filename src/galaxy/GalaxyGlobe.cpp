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
    std::vector<float> u, v;
    std::vector<int16_t> nx, ny, nz;
    std::vector<uint8_t> a;
    std::vector<QRgb> halo;   // só muda com a luz
    V3 hl { 9, 9, 9 };
    const Atm* hatm = nullptr;
    QImage img;
};

Globes::Globes(QObject* parent) : QObject(parent) {}
void Globes::clear() { m_tex.clear(); m_shells.clear(); m_icons.clear(); m_planes.clear(); m_galKey = 0; m_terrRev = 0xffffffffu; }
void Globes::setBudget(double ms)
{
    if (ms > 34) m_quality = std::max(.4, m_quality * .94);
    else if (ms < 18) m_quality = std::min(1.0, m_quality * 1.01);
}
QString Globes::texKey(const Body& b) { return QStringLiteral("%1:%2:%3:%4").arg(int(b.body)).arg(int(b.type)).arg(b.look.seed).arg(b.texRev); }
const Texture& Globes::textureOf(const Body& b, int w)
{
    const QString k = texKey(b);
    Tex& e = m_tex[k];
    if (!e.best) { e.best = std::make_shared<Texture>(bodyTexture(b, 128, 64)); e.w = 128; }
    if (w > e.w && w > e.pend && m_running < 2) {
        e.pend = w;
        m_running++;
        auto l = std::make_shared<Body>(lite(b));
        QPointer<Globes> self(this);
        QThreadPool::globalInstance()->start([self, l, k, w]() {
            auto tex = std::make_shared<Texture>(bodyTexture(*l, w, w / 2));
            QMetaObject::invokeMethod(qApp, [self, tex, k, w]() {
                if (!self) return;
                self->m_running--;
                auto it = self->m_tex.find(k);
                if (it != self->m_tex.end()) { if (w > it->w) { it->best = tex; it->w = w; } it->pend = 0; }
                emit self->ready();
            }, Qt::QueuedConnection);
        });
    }
    return *e.best;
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

void Globes::sphere(QPainter& p, const QRectF& view, const QString& slot, const Body& b, double cx, double cy, double R, const GlobeLook& look, double dpr)
{
    if (R < 1) return;
    const double pad = R * 1.16;
    const QRectF box = QRectF(cx - pad, cy - pad, pad * 2, pad * 2).intersected(view);
    if (box.width() < 1 || box.height() < 1) return;
    const double s = dpr * (R > 120 ? m_quality : 1);
    const int x0 = int(std::floor(box.left() * s)), y0 = int(std::floor(box.top() * s));
    const int w = int(std::ceil(box.right() * s)) - x0, h = int(std::ceil(box.bottom() * s)) - y0;
    if (w < 1 || h < 1) return;
    const double RR = R * s, ox = cx * s - x0, oy = cy * s - y0;
    const Frame fr = globeFrame(b);
    auto& sh = m_shells[slot];
    if (!sh) sh = std::make_shared<Shell>();
    Shell& S = *sh;
    const Atm* atm = atmOf(b);
    const size_t n = size_t(w) * size_t(h);
    const bool geo = S.w != w || S.h != h || std::fabs(S.ox - ox) > .02 || std::fabs(S.oy - oy) > .02 || std::fabs(S.R - RR) > .02 || S.pitch != look.pitch || S.fr.ax != fr.ax || S.fr.e1 != fr.e1;
    if (geo) {
        S.w = w; S.h = h; S.ox = ox; S.oy = oy; S.R = RR; S.pitch = look.pitch; S.fr = fr;
        S.u.resize(n); S.v.resize(n); S.nx.resize(n); S.ny.resize(n); S.nz.resize(n); S.a.resize(n); S.halo.resize(n);
        const double sp = std::sin(look.pitch), cp = std::cos(look.pitch);
        inRows(h, [&](int j0, int j1) {
            for (int j = j0; j < j1; j++) {
                const double qy = -(j + .5 - oy) / RR;
                size_t k = size_t(j) * size_t(w);
                for (int i = 0; i < w; i++, k++) {
                    const double qx = (i + .5 - ox) / RR, d2 = qx * qx + qy * qy;
                    const double a = d2 < 1.21 ? clamp((1 - std::sqrt(d2)) * RR + .5, 0, 1) : 0;
                    S.a[k] = uint8_t(a * 255 + .5);
                    if (a <= 0) continue;
                    const double z = std::sqrt(std::max(0., 1 - d2));
                    const double wy = qy * sp - z * cp, wz = qy * cp + z * sp;
                    const double b0 = qx * fr.e1[0] + wy * fr.e1[1] + wz * fr.e1[2], b1 = qx * fr.e2[0] + wy * fr.e2[1] + wz * fr.e2[2], b2 = qx * fr.ax[0] + wy * fr.ax[1] + wz * fr.ax[2];
                    S.u[k] = float(std::atan2(b1, b0) / TAU + .5);
                    S.v[k] = float(.5 - std::asin(clamp(b2, -1, 1)) / PI_D);
                    S.nx[k] = int16_t(clamp(qx, -1, 1) * 32767); S.ny[k] = int16_t(clamp(qy, -1, 1) * 32767); S.nz[k] = int16_t(z * 32767);
                }
            }
        });
        S.img = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
        S.hl = { 9, 9, 9 };
    }
    if (S.hl != look.light || S.hatm != atm) {
        S.hl = look.light; S.hatm = atm;
        const V3 L = look.light;
        inRows(h, [&](int j0, int j1) {
            for (int j = j0; j < j1; j++) {
                const double qy = -(j + .5 - oy) / RR;
                QRgb* o = S.halo.data() + size_t(j) * size_t(w);
                for (int i = 0; i < w; i++) {
                    o[i] = 0;
                    if (!atm) continue;
                    const double qx = (i + .5 - ox) / RR, d = std::sqrt(qx * qx + qy * qy);
                    if (d <= .97 || d > 1.2) continue;
                    const double m = std::sqrt(d * d + .0225), dd = (qx * L[0] + qy * L[1] + .15 * L[2]) / m;
                    const double g = std::exp(-(d - 1) * 26) * smooth(-.55, .75, dd) * atm->k * .75 * smooth(.97, 1.005, d);
                    const double r = atm->c[0] * g * 255, gg = atm->c[1] * g * 255, bb = atm->c[2] * g * 255;
                    o[i] = qRgba(u8(r), u8(gg), u8(bb), u8(std::max({ g * .55 * 255, r, gg, bb })));
                }
            }
        });
    }
    const Texture& tex = textureOf(b, R > 420 ? 2048 : R > 150 ? 1024 : R > 60 ? 512 : 256);
    if (look.detail > 0) ensureDetail();
    const std::shared_ptr<std::vector<uint8_t>> det = look.detail > 0 ? m_detail : nullptr;
    const V3 L = look.light;
    double hx = L[0], hy = L[1], hz = L[2] + 1;
    { const double m = std::sqrt(hx * hx + hy * hy + hz * hz); if (m > 0) { hx /= m; hy /= m; hz /= m; } }
    const auto& DT = dlTable();
    const auto& ZT = zTable();
    const int tw = tex.w, th = tex.h;
    const uint8_t* rgb = tex.rgb.data();
    const bool hasSpec = !tex.spec.empty(), hasCity = !tex.city.empty();
    const double du0 = look.spin / TAU;
    const float ac0 = atm ? float(atm->c[0] * 255) : 0, ac1 = atm ? float(atm->c[1] * 255) : 0, ac2 = atm ? float(atm->c[2] * 255) : 0, ak = atm ? float(atm->k) : 0;
    const float detK = float(look.detail) * .26f / 255.f;
    uchar* bits = S.img.bits();
    const qsizetype bpl = S.img.bytesPerLine();
    constexpr float i16 = 1.f / 32767.f;
    inRows(h, [&](int jA, int jB) {
        for (int j = jA; j < jB; j++) {
            QRgb* out = reinterpret_cast<QRgb*>(bits + bpl * j);
            size_t k = size_t(j) * size_t(w);
            for (int i = 0; i < w; i++, k++) {
                const int a = S.a[k];
                if (!a) { out[i] = S.halo[k]; continue; }
                double u = double(S.u[k]) + du0;
                u -= std::floor(u);
                const float v = S.v[k];
                const float fu = float(u) * tw - .5f, fv = std::min(std::max(v * th - .5f, 0.f), th - 1.001f);
                const int i0 = int(std::floor(fu)), j0 = int(fv);
                const float dx = fu - i0, dy = fv - j0;
                const int ia = i0 < 0 ? tw - 1 : i0 >= tw ? 0 : i0, ib = ia + 1 >= tw ? 0 : ia + 1;
                const uint8_t* A = rgb + size_t(j0 * tw + ia) * 3; const uint8_t* B = rgb + size_t(j0 * tw + ib) * 3;
                const uint8_t* C = rgb + size_t((j0 + 1) * tw + ia) * 3; const uint8_t* D = rgb + size_t((j0 + 1) * tw + ib) * 3;
                const float w00 = (1 - dx) * (1 - dy), w10 = dx * (1 - dy), w01 = (1 - dx) * dy, w11 = dx * dy;
                float r = A[0] * w00 + B[0] * w10 + C[0] * w01 + D[0] * w11;
                float g = A[1] * w00 + B[1] * w10 + C[1] * w01 + D[1] * w11;
                float bl = A[2] * w00 + B[2] * w10 + C[2] * w01 + D[2] * w11;
                const size_t idx = size_t((dy < .5f ? j0 : j0 + 1) * tw + (dx < .5f ? ia : ib));
                if (det) {
                    const int di = std::min(DET_W - 1, int(u * DET_W)), dj = std::min(DET_H - 1, std::max(0, int(v * DET_H)));
                    const float m = 1.f + (float((*det)[size_t(dj) * DET_W + size_t(di)]) - 127.5f) * detK;
                    r *= m; g *= m; bl *= m;
                }
                const float nx = S.nx[k] * i16, ny = S.ny[k] * i16, nz = S.nz[k] * i16;
                const float dl = float(nx * L[0] + ny * L[1] + nz * L[2]);
                const DlRow& q = DT[size_t(std::min(1024, std::max(0, int((dl + 1) * 512 + .5f))))];
                const float em = (tex.emi[idx] / 255.f) * (1 - q.day * .65f) * 1.3f;
                r *= q.lit + em; g *= q.lit + em * .8f; bl *= q.lit + em * .6f;
                if (hasSpec && q.specK > 0) {
                    const float sm = tex.spec[idx] / 255.f, nh = std::max(0.f, float(nx * hx + ny * hy + nz * hz));
                    if (sm > 0) { const float n2 = nh * nh, n4 = n2 * n2, n8 = n4 * n4, sp = n8 * n8 * n2 * q.specK * sm * 255.f; r += sp; g += sp * .97f; bl += sp * .9f; }
                }
                if (atm) { const float du = q.dusk * ak * 255.f; r += du; g += du * .45f; bl += du * .18f; }
                if (hasCity && q.night > 0) {
                    const int cw = tex.cw, ch = tex.ch;
                    const float cu = float(u) * cw - .5f, cv = std::min(std::max(v * ch - .5f, 0.f), ch - 1.001f);
                    const int a0 = int(std::floor(cu)), b0 = int(cv);
                    const float ex = cu - a0, ey = cv - b0;
                    const int ca = a0 < 0 ? cw - 1 : a0 >= cw ? 0 : a0, cb = ca + 1 >= cw ? 0 : ca + 1;
                    const uint8_t* cm = tex.city.data();
                    const float c = ((cm[b0 * cw + ca] * (1 - ex) + cm[b0 * cw + cb] * ex) * (1 - ey) + (cm[(b0 + 1) * cw + ca] * (1 - ex) + cm[(b0 + 1) * cw + cb] * ex) * ey) / 255.f;
                    if (c > 0) { const float kk = std::min(1.f, c * 1.45f) * q.night * 255.f; r += kk; g += kk * (.64f + .28f * c); bl += kk * (.28f + .36f * c); }
                }
                if (atm) {
                    const ZRow& zr = ZT[size_t(std::min(1024, std::max(0, int(nz * 1024))))];
                    const float haze = zr.haze * ak * q.dk;
                    r += (ac0 * q.hazeHk - r) * haze; g += (ac1 * q.hazeHk - g) * haze; bl += (ac2 * q.hazeHk - bl) * haze;
                    const float e = zr.rim * ak * q.dk;
                    r += ac0 * e; g += ac1 * e; bl += ac2 * e;
                }
                const int R8 = r > 255 ? 255 : int(r), G8 = g > 255 ? 255 : int(g), B8 = bl > 255 ? 255 : int(bl);
                if (a == 255) { out[i] = qRgb(R8, G8, B8); continue; }
                const QRgb H = S.halo[k];
                const int na = 255 - a;
                out[i] = qRgba((R8 * a + qRed(H) * na) / 255, (G8 * a + qGreen(H) * na) / 255, (B8 * a + qBlue(H) * na) / 255, std::min(255, a + qAlpha(H) * na / 255));
            }
        }
    });
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(QRectF(x0 / s, y0 / s, w / s, h / s), S.img);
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
    const double lo2 = (in * .9) * (in * .9);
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
                if ((A[2] * c + B[2] * d >= 0) != front) continue;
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
    const Texture& tex = textureOf(b, px > 24 ? 256 : 128);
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
    inRows(TERR_N, [&](int j0, int j1) {
        for (int j = j0; j < j1; j++) for (int i = 0; i < TERR_N; i++) {
            const double x = (i + .5) / TERR_N * 2.3 - 1.15, y = 1.15 - (j + .5) / TERR_N * 2.3;
            double best = 1e9;
            size_t bi = 0;
            for (size_t q = 0; q < F.size(); q++) { const double dd = terrDist(F[q], x, y); if (dd < best) { best = dd; bi = q; } }
            const size_t k = size_t(j) * TERR_N + size_t(i);
            m_terrI[k] = uint8_t(bi);
            m_terrV[k] = uint8_t(u8((.5 - best / .16) * 255));
        }
    });
}
void Globes::plane(QPainter& p, const QRectF& rect, const Cam& c, Doc& d, const QString& hiRegion, double veil, double dpr, const QString& slot)
{
    const double q = dpr * (rect.width() > 500 ? m_quality : 1);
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
        uchar* bits = out.img.bits();
        const qsizetype bpl = out.img.bytesPerLine();
        const double cell = std::max(1., 2 * q);
        inRows(H, [&](int j0, int j1) {
            for (int j = j0; j < j1; j++) {
                QRgb* o = reinterpret_cast<QRgb*>(bits + bpl * j);
                const double sy = -((j + .5) - H / 2.) / Z, den = ct - sy * st / dist;
                for (int i = 0; i < W; i++) {
                    double r = 3, g = 4, b = 7.6;
                    {   // o chuvisco de estrelas do fundo
                        const double h0 = std::sin(std::floor(i / cell) * 12.9898 + std::floor(j / cell) * 78.233) * 43758.5453, f = h0 - std::floor(h0);
                        if (f > .9965) { const double k = (f - .9965) * 180 * 255; r += .5 * k; g += .55 * k; b += .65 * k; }
                    }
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
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(rect, out.img);
    p.restore();
}

} // namespace galaxy
