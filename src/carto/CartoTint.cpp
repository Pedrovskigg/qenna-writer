#include "CartoTint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <thread>

namespace carto {

namespace {

template <typename Fn>
void bands(int rows, size_t work, Fn fn)
{
    const int hw = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
    const int n = work < 60000 ? 1 : std::clamp(hw - 1, 1, 12);
    if (n == 1 || rows < n * 4) { fn(0, rows); return; }
    std::vector<std::thread> th;
    for (int k = 1; k < n; k++) th.emplace_back([=]() { fn(rows * k / n, rows * (k + 1) / n); });
    fn(0, rows / n);
    for (std::thread& t : th) t.join();
}

} // namespace

TintMask tintMask(const World& w, const Info& info, const Geom& g, const Aux& aux, int aw, int ah, int x0, int y0, int sub)
{
    TintMask m;
    m.sub = std::max(1, sub);
    m.W = (aw + m.sub - 1) / m.sub;
    m.H = (ah + m.sub - 1) / m.sub;
    if (m.W < 1 || m.H < 1 || aux.depth.size() < static_cast<size_t>(aw) * ah) return TintMask();
    m.id.assign(static_cast<size_t>(m.W) * m.H, 0);
    const double ca = std::cos(g.ang), sa = std::sin(g.ang), cx = w.W / 2.0, cy = w.H / 2.0;
    const int gw = info.gw, gh = info.gh;
    const size_t cells = static_cast<size_t>(gw) * gh;
    const bool grid = info.owner.size() >= cells && gw > 1 && gh > 1;
    bands(m.H, m.id.size() * 3, [&](int ya, int yb) {
        for (int y = ya; y < yb; y++) {
            const int v = std::min(ah - 1, y * m.sub + m.sub / 2);
            for (int x = 0; x < m.W; x++) {
                const int u = std::min(aw - 1, x * m.sub + m.sub / 2);
                const int d = aux.depth[static_cast<size_t>(v) * aw + u];
                if (d < 0) continue;
                const double px = (x0 + u - g.cu) * g.step, py = (d - g.cv) * g.step;
                const double qx = ca * px + sa * py + cx, qy = -sa * px + ca * py + cy;
                if (qx < 0 || qy < 0 || qx >= w.W || qy >= w.H) continue;
                int id = -1;
                if (grid) {
                    const double gx = std::clamp((qx - 2) / info.step, 0.0, gw - 1.001), gy = std::clamp((qy - 2) / info.step, 0.0, gh - 1.001);
                    const size_t j = static_cast<size_t>(gy) * gw + static_cast<size_t>(gx);
                    // os quatro cantos do mesmo dono: nem precisa medir (é quase o mapa todo)
                    const int o = info.owner[j];
                    if (o >= 0 && info.owner[j + 1] == o && info.owner[j + gw] == o && info.owner[j + gw + 1] == o) id = o;
                }
                if (id < 0) id = info.realmAt(qx, qy).id;
                if (id >= 0) m.id[static_cast<size_t>(y) * m.W + x] = static_cast<uint16_t>(id + 1);
            }
        }
    });
    // distância até a beira (3 = um pixel reto, 4 = na diagonal), em duas passadas
    m.edge.assign(m.id.size(), 255);
    const int W = m.W, H = m.H;
    auto at = [&](int x, int y) { return static_cast<size_t>(y) * W + x; };
    auto relax = [&](size_t i, size_t j, int c) {
        const int d = m.id[i] != m.id[j] ? c / 2 : m.edge[j] + c;
        if (d < m.edge[i]) m.edge[i] = static_cast<uint8_t>(std::min(255, d));
    };
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const size_t i = at(x, y);
        if (x) relax(i, i - 1, 3);
        if (y) { relax(i, i - W, 3); if (x) relax(i, i - W - 1, 4); if (x + 1 < W) relax(i, i - W + 1, 4); }
    }
    for (int y = H - 1; y >= 0; y--) for (int x = W - 1; x >= 0; x--) {
        const size_t i = at(x, y);
        if (x + 1 < W) relax(i, i + 1, 3);
        if (y + 1 < H) { relax(i, i + W, 3); if (x) relax(i, i + W - 1, 4); if (x + 1 < W) relax(i, i + W + 1, 4); }
    }
    return m;
}

QImage tintImage(const TintMask& m, const Tint& t, double line, double soft, double stripe)
{
    if (m.id.empty()) return QImage();
    QImage out(m.W, m.H, QImage::Format_ARGB32_Premultiplied);
    // a força pela distância da beira: 0,95 no traço, 0,75 logo depois e 0,46 no miolo (os números do Lab)
    std::array<double, 256> a{};
    auto step = [](double e, double x) { return std::clamp(x - e + 0.5, 0.0, 1.0); };
    for (int i = 0; i < 256; i++) {
        const double d = i / 3.0;
        a[i] = 0.95 + (0.75 - 0.95) * step(line, d) + (0.46 - 0.75) * step(line + soft, d);
    }
    struct Ink { std::vector<std::array<double, 3>> c; double k = 1; bool dim = false; };
    std::vector<Ink> inks(t.realms.size() + 1);
    for (size_t r = 0; r < t.realms.size(); r++) {
        Ink& k = inks[r + 1];
        k.k = t.realms[r].k;
        for (const QColor& c : t.realms[r].colors) k.c.push_back({ double(c.red()), double(c.green()), double(c.blue()) });
        if (k.c.empty() && t.dimRest) { k.dim = true; k.c.push_back({ 58, 56, 52 }); }
    }
    const double sw = std::max(2.0, stripe);
    bands(m.H, m.id.size(), [&](int ya, int yb) {
        for (int y = ya; y < yb; y++) {
            QRgb* row = reinterpret_cast<QRgb*>(out.scanLine(y));
            const size_t base = static_cast<size_t>(y) * m.W;
            for (int x = 0; x < m.W; x++) {
                const int id = m.id[base + x];
                if (!id || id >= static_cast<int>(inks.size()) || inks[id].c.empty()) { row[x] = 0; continue; }
                const Ink& k = inks[id];
                std::array<double, 3> c = k.c[0];
                const size_t n = k.c.size();
                if (n > 1) {
                    // listras na diagonal, com a virada suavizada em um pixel
                    const double s = (x + y) / (sw * 1.4142), f = s - std::floor(s);
                    const size_t i = static_cast<size_t>(std::floor(s)) % n;
                    const double mix = std::clamp((f - 1) * sw + 1, 0.0, 1.0);
                    const auto& p = k.c[i];
                    const auto& q = k.c[(i + 1) % n];
                    for (int z = 0; z < 3; z++) c[z] = p[z] + (q[z] - p[z]) * mix;
                }
                const double al = (k.dim ? 0.5 : a[m.edge[base + x]]) * k.k;
                row[x] = qRgba(int(c[0] * al + 0.5), int(c[1] * al + 0.5), int(c[2] * al + 0.5), int(255 * al + 0.5));
            }
        }
    });
    return out;
}

} // namespace carto
