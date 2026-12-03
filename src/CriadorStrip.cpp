#include "CriadorStrip.h"
#include "CriadorGalaxy.h"
#include "CriadorStripArt.h"
#include "galaxy/GalaxyCanvas.h"
#include "galaxy/GalaxyModels.h"
#include "galaxy/GalaxyStructures.h"

#include <QEasingCurve>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QTextDocument>
#include <QTimer>
#include <QToolTip>

#include <algorithm>

using namespace galaxy;
using namespace strip;

double strip::sizeOf(Type t)
{
    switch (t) {
    case Type::Gigante: return 2; case Type::Quente: return 1.8; case Type::GeloG: return 1.55; case Type::Subnetuno: return 1.3; case Type::Oceano: return 1.05;
    case Type::Temperado: return 1; case Type::Ecumeno: return 1.05; case Type::Toxico: return .95; case Type::Deserto: return .8; case Type::Arido: return .72;
    case Type::Lava: return .62; case Type::Gelado: return .85; case Type::Anao: return .45; case Type::Forja: return .95;
    default: return .6;
    }
}
namespace {
V3 nearLight(double K) { return { mix(-.8, -.42, K), mix(.25, .6, K), mix(.55, .66, K) }; }
void sunLeak(QPainter& p, double W, double H, const QColor& c, double K)
{
    if (K <= 0) return;
    QRadialGradient g(0, 0, std::max(W, H) * .55);
    g.setColorAt(0, al(c, .24 * K)); g.setColorAt(1, al(c, 0));
    p.fillRect(QRectF(0, 0, W, H), g);
}
constexpr double GRIP = 9, COIN = 128;
} // namespace

StripView::StripView(GalaxyWorld* world, Globes* globes, QWidget* parent, Mode mode) : QWidget(parent), m_world(world), m_globes(globes), m_mode(mode)
{
    setObjectName(QStringLiteral("crStrip"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
    m_timer = new QTimer(this);
    m_timer->setInterval(33);
    connect(m_timer, &QTimer::timeout, this, &StripView::tick);
    connect(m_globes, &Globes::ready, this, &StripView::wake);
    m_clock.start();
}
StripView::~StripView() = default;
void StripView::setKey(const QString& key)
{
    if (key == m_key) return;
    endName(true);
    const QString was = mainWorld();
    m_key = key;
    if (!m_focus.isEmpty() && !m_world->pathOf(key).contains(m_focus)) m_focus.clear();
    if (mainWorld() != was) { m_sw = m_near ? 1 : 0; m_zoom = m_plate ? .62 : 1; }   // outro mundo: ele entra deslizando
    m_place.clear();
    if (m_near && !nearAble()) setNear(false);
    checkTool();
    if (!m_inSys.isEmpty() && m_world->sysOf(key) != m_inSys) m_inSys.clear();
    wake();
}
void StripView::setEventMark(bool on)
{
    if (on == m_event) return;
    m_event = on;
    wake();
}
void StripView::setHome(const QRect& home, const QRect& full)
{
    m_home = home;
    m_full = full;
    applyGeometry();
    wake();
}
void StripView::applyGeometry()
{
    if (m_mode == Mode::Map) return;
    QEasingCurve c(QEasingCurve::BezierSpline);
    c.addCubicBezierSegment({ .5, 0 }, { .2, 1 }, { 1, 1 });
    const double k = m_k <= 0 ? 0 : m_k >= 1 ? 1 : c.valueForProgress(m_k);
    const auto L = [&](int a, int b) { return int(std::lround(mix(a, b, k))); };
    setGeometry(QRect(QPoint(L(m_home.left(), m_full.left()), L(m_home.top(), m_full.top())), QPoint(L(m_home.right(), m_full.right()), L(m_home.bottom(), m_full.bottom()))));
}
void StripView::worldChanged()
{
    m_coinKey.clear();
    wake();
}
void StripView::wake()
{
    m_alive = true;
    if (isVisible() && !m_timer->isActive()) m_timer->start();
    update();
}
void StripView::showEvent(QShowEvent*) { wake(); }
void StripView::hideEvent(QHideEvent*)
{
    m_timer->stop();
    m_globes->dropSlots();
    QToolTip::hideText();
}
bool StripView::moving() const { return m_k != (m_near ? 1 : 0) || std::fabs(m_zoom - m_z) > .002 || m_sw > 0 || std::fabs(m_left - (m_near && !m_tool.isEmpty() ? 150 : 0)) > .5 || (m_drag.on && !m_drag.key.isEmpty()); }
// Só anda quando tem o que andar: galáxia parada não gasta nada.
void StripView::tick()
{
    const double now = double(m_clock.elapsed()), dt = std::clamp(now - m_tickAt, 1.0, 60.0);
    m_tickAt = now;
    const double goal = m_near ? 1 : 0;
    if (m_k != goal) {
        const double step = dt / 720;
        m_k = std::fabs(goal - m_k) <= step ? goal : m_k + (goal > m_k ? step : -step);
        m_alive = true;
        applyGeometry();
        if (m_k == 1) emit nearReady();
    }
    if (!m_alive) { m_timer->stop(); return; }
    const int want = moving() ? 16 : !window()->isActiveWindow() ? 120 : m_quiet ? 66 : 33;
    if (m_timer->interval() != want) m_timer->setInterval(want);
    update();
}
// O mundo do meio: o planeta em que a ficha está, ou a lua que se pediu pra ver de perto.
QString StripView::mainWorld() const { return !m_focus.isEmpty() ? m_focus : m_world->worldOf(m_key); }

QString StripView::find(const QPointF& at) const
{
    for (const bool pass : { false, true })
        for (size_t i = m_hits.size(); i-- > 0;) {
            const Hit& h = m_hits[i];
            if (h.back == pass && std::hypot(h.x - at.x(), h.y - at.y()) <= h.r) return h.key;
        }
    return QString();
}
// O nome com contorno escuro sai de uma figura guardada: desenhar letra contornada a cada quadro é caro.
void StripView::text(QPainter& p, const QString& s, double x, double y, const Txt& o)
{
    if (s.isEmpty() || o.c.alpha() == 0) return;
    const double dpr = devicePixelRatioF(), size = std::round(o.s * 2) / 2;
    QColor solid = o.c;
    solid.setAlpha(255);
    const QString k = QStringLiteral("%1|%2|%3|%4|%5|%6").arg(s).arg(size).arg(o.w).arg(o.serif).arg(solid.rgb()).arg(dpr);
    auto it = m_labels.find(k);
    if (it == m_labels.end()) {
        if (m_labels.size() > 240) m_labels.clear();
        QFont f = o.serif ? QFont(serifFamily()) : font();
        f.setPointSizeF(size * 72.0 / logicalDpiY());
        f.setWeight(QFont::Weight(o.w));
        QPainterPath path;
        path.addText(0, 0, f, s);
        const QRectF b = path.boundingRect().adjusted(-size * .3, -size * .3, size * .3, size * .3);
        Label l;
        l.base = b.topLeft();
        l.w = QFontMetricsF(f).horizontalAdvance(s);
        l.img = QImage((QSizeF(b.width() + 2, b.height() + 2) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        l.img.setDevicePixelRatio(dpr);
        l.img.fill(Qt::transparent);
        QPainter g(&l.img);
        g.setRenderHint(QPainter::Antialiasing);
        g.translate(-b.topLeft());
        g.setPen(QPen(QColor(5, 6, 11, 209), size * .28, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawPath(path);
        g.setPen(Qt::NoPen);
        g.setBrush(solid);
        g.drawPath(path);
        g.end();
        it = m_labels.insert(k, l);
    }
    const double w = it->w, ax = o.align == 0 ? x - w / 2 : o.align > 0 ? x - w : x, a0 = p.opacity();
    // meio pixel fora e a letra borra: cai no pixel
    const QPointF at(std::round((ax + it->base.x()) * dpr) / dpr, std::round((y + it->base.y()) * dpr) / dpr);
    p.setOpacity(a0 * double(o.c.alphaF()));
    p.drawImage(at, it->img);
    p.setOpacity(a0);
}

// As estrelas do fundo ficam sempre no mesmo lugar, pra não pularem quando a faixa cresce.
void StripView::starsBg(QPainter& p, uint32_t seed)
{
    p.fillRect(rect(), QColor(5, 6, 11));
    Rng r(seed ? seed : 7);
    for (int i = 0; i < 1600; i++) {
        const double a = r(), c0 = r(), c1 = r(), c2 = r(), x = r() * 2600, y = r() * 1600;
        if (x > width() || y > height()) continue;
        const double s = a > .94 ? 2 : 1;
        p.fillRect(QRectF(std::floor(x), std::floor(y), s, s), al(QColor(int(200 + c0 * 55), int(205 + c1 * 40), int(215 + c2 * 40)), .12 + a * a * .65));
    }
}
double StripView::sysAng(const QString& sysKey, int i, double t, const QString& key) const
{
    if (held(key)) return m_drag.a;
    const double w = .00003 / (1 + i * .6);
    const Casa c = m_world->casaOf(key);
    if (c.orb) return c.a + t * w;
    return i * 2.4 + hashOf(sysKey) % 100 / 30.0 + (i == 1 ? .5 : 0) + t * w;
}

// ---------------------------------------------------------------- um mundo com luas, construções e lugares

// aside: o mundo que não está aberto. Tudo o que é dele aparece, sem nome, sem lugares e sem mexer no giro da pessoa.
void StripView::drawWorld(QPainter& p, const QString& key, double cx, double cy, double R, double t, double fs, bool hi, const V3& light, const GlobeLook* aside)
{
    const Body* body = m_world->bodyOf(key);
    if (!body) return;
    const double dpr = devicePixelRatioF(), W = width() - m_page, H = height();
    if (!aside && !m_spin.contains(key)) m_spin[key] = .6;
    const double op = p.opacity(), pitch = aside ? aside->pitch : m_pitch.value(key, .3), k = std::max(.16, std::sin(std::fabs(pitch)));
    struct Sp { QString key; double rr, x, y, s; bool f, b; const Body* moon; const Build* build; };
    std::vector<Sp> sp;
    const Build* ring = nullptr;
    QString ringKey;
    QStringList elevators;
    const QStringList kids = m_world->children(key);
    int moons = 0;
    for (const QString& c : kids) if (m_world->kindOf(c) == GalaxyWorld::Kind::Moon) moons++;
    const double step = moons > 5 ? 1.5 / moons : .3;   // muita lua: as órbitas apertam
    const double minB = aside ? std::clamp(R * .28, 3.0, 9.0) : 9, minM = aside ? std::clamp(R * .22, 2.0, 7.0) : 7;   // longe, a peça encolhe junto com o mundo
    int mi = 0, bi = 0;
    for (const QString& c : kids) {
        const bool b = m_world->kindOf(c) == GalaxyWorld::Kind::Build;
        if (!b && m_world->kindOf(c) != GalaxyWorld::Kind::Moon) continue;
        const Build* bd = b ? m_world->buildOf(c) : nullptr;
        const Body* mn = b ? nullptr : m_world->bodyOf(c);
        if (b ? !bd : !mn) continue;
        if (b && bd->type == "anelOrbital" && !ring) { ring = bd; ringKey = c; continue; }
        if (b && bd->type == "elevador") { elevators << c; continue; }
        const Casa own = m_world->casaOf(c);
        const double size = b ? std::clamp(bd->scale, .3, 4.0) : own.s;
        const double r = own.orb && own.r > 0 ? own.r : b ? 1.2 + bi * .12 : 1.55 + mi * step, w = b ? .00008 : .00005 / (mi + 1), rr = R * r;
        const double a = held(c) ? m_drag.a : (own.orb ? own.a : b ? bi * 2.4 + 2.4 : mn->look.seed % 628 / 100.0) + t * w;
        (b ? bi : mi)++;
        sp.push_back({ c, rr, cx + std::cos(a) * rr, cy + std::sin(a) * rr * k, (b ? std::min(90.0, std::max(minB, R * .12)) : std::max(minM, R * .14)) * size, std::sin(a) > 0, b, mn, bd });
    }
    p.setBrush(Qt::NoBrush);
    for (const Sp& s : sp) {
        QPen pen(s.key == m_key ? al(ACC, .75) : cream(aside ? .1 : .17), 1);
        pen.setCapStyle(Qt::FlatCap);
        pen.setDashPattern({ 3, 4 });
        p.setPen(pen);
        p.drawEllipse(QPointF(cx, cy), s.rr, s.rr * k);
    }
    const auto label = [&](const Sp& s, bool on) {
        if (aside || !(hi || on) || !(s.f || std::fabs(s.x - cx) > R + fs)) return;
        const QString n = m_world->label(s.key);
        double x = s.f ? s.x : s.x + (s.x > cx ? 1 : -1) * fs * 1.5, y = s.y + s.s * 1.3 + fs;
        if (hi) {
            const double half = n.size() * fs * .26;
            x = std::max((m_tool.isEmpty() ? 8 : 410) + half, std::min(W - 8 - half, s.x));
            if (y > H - 92) y = s.y - s.s * 1.3 - fs * .4;
        }
        text(p, n, x, y, { fs, on ? 700 : 500, false, hi || s.f ? 0 : s.x > cx ? -1 : 1, on ? HOT : soft() });
    };
    const auto put = [&](const Sp& s) {
        if (s.b) {
            const double rot = t * (s.s > 26 ? .00008 : .0002);   // de perto gira devagar: cada pose nova é um desenho 3D inteiro
            drawModel(p, s.build->type, s.build->seed, s.x, s.y, s.s * 1.15, rot, 1.1, -.7, -.7, op, dpr, QStringLiteral("orb") + s.key);
            drawAnimated(p, s.build->type, s.build->seed, s.x, s.y, s.s * 1.15, rot, 1.1, t / 1000, op);
        } else {
            const double d = s.s * 2.2;
            p.drawImage(QRectF(s.x - d / 2, s.y - d / 2, d, d), m_globes->ball(*s.moon, d > 44 ? 96 : 44, dpr));
        }
        const bool on = s.key == m_key;
        if (on) { p.setPen(QPen(ACC, 2)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(s.x, s.y), s.s * 1.4, s.s * 1.4); }
        if (s.f) label(s, on);
        hit(s.x, s.y, std::max(s.s * 1.4, aside ? 8.0 : 12.0), s.key);
    };
    for (const Sp& s : sp) if (!s.f) put(s);
    const double rp = aside ? .6 : pitch;
    if (body->rings) m_globes->rings(p, *body, cx, cy, R, rp, false);
    const double RP = 1.15, rr = R * 1.45 * (ring ? (1.28 + .34 * std::clamp(ring->scale, .3, 4.0)) / 1.62 : 1);   // a mesma régua do Mapa
    if (ring) drawOrbitalRing(p, cx, cy, rr, RP, ring->seed, t / 1000, 'b', op, dpr, R, 2.4);
    GlobeLook look;
    if (aside) look = *aside;
    else {
        look.spin = m_spin[key]; look.pitch = pitch; look.light = unit(light[0], light[1], light[2]);
        look.detail = R > 200 ? std::min(1.0, (R - 200) / 250) : 0;
    }
    m_globes->sphere(p, QRectF(rect()), (aside ? QStringLiteral("s:") : QStringLiteral("w:")) + key, *body, cx, cy, R, look, dpr);
    if (body->rings) m_globes->rings(p, *body, cx, cy, R, rp, true);
    if (ring) {
        drawOrbitalRing(p, cx, cy, rr, RP, ring->seed, t / 1000, 's', op, dpr, R, 2.4);
        drawOrbitalRing(p, cx, cy, rr, RP, ring->seed, t / 1000, 'f', op, dpr, R, 2.4);
        const bool on = ringKey == m_key;
        if (!aside && (hi || on)) text(p, m_world->label(ringKey), cx, cy + R * 1.02 + fs * 1.5, { fs, on ? 700 : 500, false, 0, on ? HOT : soft() });
        for (int i = 0; i < 16; i++) { const double a = i / 16.0 * TAU; hit(cx + std::cos(a) * rr, cy + std::sin(a) * rr * .42, std::max(4.0, R * .13), ringKey); }
    }
    for (const QString& ek : elevators) {
        const Build* b = m_world->buildOf(ek);
        const double ang = b->a0 + t / 1000 * .02, hh = R * .9 * std::clamp(b->scale, .3, 4.0), cT = std::cos(std::max(.2, std::min(1.35, .5 + pitch * .8)));
        drawElevator(p, cx, cy, R, ang, hh, cT, t / 1000, op, dpr, QStringLiteral("strip-elev:") + ek);
        const double ex = cx + std::cos(ang) * (R + hh), ey = cy + std::sin(ang) * (R * .97 + hh * cT);
        if (ek == m_key) { p.setPen(QPen(ACC, 2)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(ex, ey), 9, 9); }
        if (!aside && (hi || ek == m_key)) text(p, m_world->label(ek), ex, ey + 12 + fs, { fs, ek == m_key ? 700 : 500, false, 0, ek == m_key ? HOT : soft() });
        hit(ex, ey, std::max(aside ? 8.0 : 12.0, R * .1), ek);
    }
    for (const Sp& s : sp) if (!s.f) label(s, s.key == m_key);
    for (const Sp& s : sp) if (s.f) put(s);
    if (aside) return;
    // os lugares: um alfinete que gira com o mundo
    const Frame fr = globeFrame(*body);
    m_at = { true, key, cx, cy, R, k, pitch };
    const auto spot = [this](const QString& c, double& lat, double& lon) {
        const Casa own = m_world->casaOf(c);
        if (own.pin) { lat = own.lat; lon = own.lon; return; }
        const uint32_t h = hashOf(c);
        lat = (h % 100 / 100.0 - .5) * 1.4;
        lon = (h / 100) % 628 / 100.0;
    };
    for (const QString& c : kids) {
        if (m_world->kindOf(c) != GalaxyWorld::Kind::Place) continue;
        double lat, lon;
        spot(c, lat, lon);
        const V3 v = globePoint(fr, pitch, lat, lon - m_spin[key]);
        if (v[2] < .05) continue;
        const double x = cx + v[0] * R, y = cy - v[1] * R, ln = std::max(14.0, R * .14);
        if (x < 0 || x > W || y < 0 || y > H) continue;
        m_pins[c] = QPointF(x, y);
        const bool on = c == m_key;
        p.save();
        p.setOpacity(p.opacity() * std::min(1.0, (v[2] - .05) * 6));
        p.setPen(QPen(on ? ACC : QColor(244, 239, 226, 230), 1.4));
        p.drawLine(QPointF(x, y), QPointF(x + ln * .5, y - ln));
        p.setPen(Qt::NoPen);
        p.setBrush(on ? ACC : QColor(0xf4, 0xef, 0xe2));
        p.drawEllipse(QPointF(x, y), on ? 4 : 3, on ? 4 : 3);
        text(p, m_world->label(c), x + ln * .5 + 3, y - ln + fs * .2, { fs, on ? 700 : 600, false, -1, on ? HOT : QColor(0xf4, 0xef, 0xe2) });
        p.restore();
        hit(x, y, 12, c);
        hit(x + ln * .5 + 30, y - ln, 22, c);
    }
    hit(cx, cy, R, key, true);
    // gira sozinho; com um lugar aberto, gira até ele aparecer
    if (m_drag.on && m_drag.ui.isEmpty()) return;
    if (m_world->kindOf(m_key) == GalaxyWorld::Kind::Place && m_world->parentOf(m_key) == key) {
        double lat, lon, best = 0, bz = -2;
        spot(m_key, lat, lon);
        for (int i = 0; i < 48; i++) {
            const V3 v = globePoint(fr, pitch, lat, lon - i / 48.0 * TAU);
            if (v[2] > bz) { bz = v[2]; best = i / 48.0 * TAU; }
        }
        const double d = std::fmod(std::fmod(best - m_spin[key] + PI_D, TAU) + TAU, TAU) - PI_D;
        m_spin[key] += d * (1 - std::exp(-m_dt / 533));
    } else m_spin[key] += m_dt * .00009;
}

// ---------------------------------------------------------------- a galáxia inclinada

void StripView::galTarget(double& x, double& y, double& span) const
{
    x = y = 0; span = 2.15;
    Doc* d = m_world->doc();
    const auto k = m_world->kindOf(m_key);
    if (!d || k == GalaxyWorld::Kind::None || k == GalaxyWorld::Kind::Galaxy) return;
    if (k == GalaxyWorld::Kind::Region) {
        const Region* r = d->resolve(m_key).region;
        if (!r) return;
        double x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        const auto eat = [&](double px, double py, double pr) { x0 = std::min(x0, px - pr); x1 = std::max(x1, px + pr); y0 = std::min(y0, py - pr); y1 = std::max(y1, py + pr); };
        for (const auto& s : r->stamps) eat(s[0], s[1], s[2]);
        if (r->stamps.empty()) for (int id : r->systems) if (id >= 0 && id < int(d->gal->systems.size())) { const System& s = *d->gal->systems[size_t(id)]; eat(s.x, s.y, .12); }
        if (x1 > x0) { x = (x0 + x1) / 2; y = (y0 + y1) / 2; span = std::clamp(std::max(x1 - x0, y1 - y0) * 1.25, .2, 2.4); }
        return;
    }
    if (m_world->position(m_key, x, y)) span = .5;
}
void StripView::drawGal(QPainter& p, const QRectF& area, bool coin)
{
    const bool map = m_mode == Mode::Map;
    const double fs = map ? 13.5 : 13;
    Doc* d = m_world->doc();
    const double W = area.width(), H = area.height(), dpr = devicePixelRatioF();
    Globes::Cam cam;
    if (coin) { cam.span = 2.1; cam.tilt = 0; }
    else {
        double tx, ty, ts;
        if (map) {   // a aba Galáxia: vai até quem está aberto, e daí em diante é da pessoa
            if (!m_tgtSet || m_tgtKey != m_key) { galTarget(m_tx, m_ty, m_ts); m_tgtSet = true; m_tgtKey = m_key; }
            tx = m_tx; ty = m_ty; ts = m_ts;
        } else {
            galTarget(tx, ty, ts);
            ts *= m_world->kindOf(m_key) == GalaxyWorld::Kind::Region ? .78 : .72;
        }
        if (!m_camSet) { m_cam.x = tx; m_cam.y = ty; m_cam.span = ts; m_camSet = true; }
        const double ez = 1 - std::exp(-m_dt / 350);
        m_cam.x += (tx - m_cam.x) * ez; m_cam.y += (ty - m_cam.y) * ez; m_cam.span *= std::pow(ts / m_cam.span, ez);
        m_cam.tilt = m_tilt; m_cam.rot = m_rot;
        if (std::fabs(tx - m_cam.x) < 2e-4 && std::fabs(ty - m_cam.y) < 2e-4 && std::fabs(ts / m_cam.span - 1) < 1e-3) { m_cam.x = tx; m_cam.y = ty; m_cam.span = ts; m_alive = false; }
        cam = m_cam;
    }
    const QString reg = m_world->kindOf(m_key) == GalaxyWorld::Kind::Region ? m_key : m_world->regionOf(m_key);
    m_globes->plane(p, area, cam, *d, reg, reg.isEmpty() ? 0 : .55, dpr, coin ? QStringLiteral("coin") : map ? QStringLiteral("map") : QStringLiteral("strip"));
    const auto P = [&](double x, double y, QPointF& o, double& k) { return Globes::project(cam, W, H, x, y, o, k); };
    p.save();
    p.translate(area.topLeft());
    if (!coin) {
        for (const QString& r : m_world->regions()) {
            double x, y, k;
            QPointF s;
            if (!m_world->position(r, x, y) || !P(x, y, s, k)) continue;
            const double f = std::max(10.0, std::min(22.0, H / cam.span * .055));
            if (cam.span > .42) text(p, m_world->label(r).toUpper(), s.x(), s.y() + f * 1.7, { f, 700, true, 0, r == reg ? QColor(Qt::white) : al(QColor(244, 239, 226), .82) });
            const Region* R = d->resolve(r).region;
            if (R && !R->stamps.empty()) hit(s.x(), s.y(), R->stamps[0][2] * H / cam.span * 1.1, r, true);
        }
    }
    // os sistemas e os mundos soltos, de trás pra frente, cada um na haste dele
    const QString sys = m_world->sysOf(m_key), me = sys.isEmpty() ? mainWorld() : sys;
    struct St { QString key; QPointF b; double k; bool world, hand; };
    std::vector<St> list;
    const bool few = d->opts.free || d->gal->systems.size() <= 60;   // galáxia gerada: só o que o autor tocou ganha haste e nome
    const auto add = [&](const QString& key, double x, double y, bool world) {
        QPointF s;
        double k;
        if (P(x, y, s, k)) list.push_back({ key, s, k, world, few || key == me || d->touched(key) });
    };
    for (const auto& s : d->gal->systems) {
        if (s->isCore) continue;
        if (d->isSolo(*s)) { for (Body* b : planetsOf(*s)) add(keyP(*s, *b), s->x, s->y, true); }
        else if (!s->gone) add(keyS(*s), s->x, s->y, false);
    }
    std::sort(list.begin(), list.end(), [](const St& a, const St& b) { return a.b.y() < b.b.y(); });
    const double dot = coin ? 2 : map ? 6 : 5;
    struct Name { QString key; double x, y, r; bool on; };
    std::vector<Name> names;
    for (const St& s : list) {
        if (s.b.x() < -40 || s.b.x() > W + 40 || s.b.y() < -40 || s.b.y() > H + 90) continue;
        const bool on = s.key == me;
        if (!s.hand) {
            p.fillRect(QRectF(s.b.x() - .75, s.b.y() - .75, 1.5, 1.5), al(m_world->starColor(s.key), .8));
            if (!coin) hit(s.b.x(), s.b.y(), 5, s.key);
            continue;
        }
        const double h = (.02 + hashOf(s.key) % 100 / 100.0 * .055) * H / cam.span * std::sin(cam.tilt) * s.k, x = s.b.x(), y = s.b.y() - h;
        if (h > 3) {
            p.setPen(QPen(on ? al(ACC, .85) : cream(.28), 1));
            p.setBrush(Qt::NoBrush);
            p.drawLine(s.b, QPointF(x, y));
            p.drawEllipse(s.b, 5, 5 * std::cos(cam.tilt) + 1);
        }
        const double R0 = dot * (on ? 1.25 : 1);
        if (s.world) { if (const Body* b = m_world->bodyOf(s.key)) p.drawImage(QRectF(x - R0 * 1.5, y - R0 * 1.5, R0 * 3, R0 * 3), m_globes->ball(*b, 40, dpr)); }
        else Globes::starGlow(p, x, y, R0 * 2.2, m_world->starColor(s.key));
        if (on) { p.setPen(QPen(ACC, 2)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(x, y), R0 * 2.1, R0 * 2.1); }
        if (!coin) {
            names.push_back({ s.key, x, y, R0, on });
            hit(x, y, std::max(12.0, R0 * 2.2), s.key);
        }
    }
    // o nome vai à direita; se bater em outro, à esquerda; se não couber em lado nenhum, espera chegar mais perto
    std::stable_sort(names.begin(), names.end(), [](const Name& a, const Name& b) { return a.on != b.on ? a.on : a.y > b.y; });
    std::vector<QRectF> taken;
    QFont nf = font();
    nf.setPointSizeF(fs * 72.0 / logicalDpiY());
    const QFontMetricsF fm(nf);
    for (const Name& n : names) {
        const QString s = m_world->label(n.key);
        const double tw = fm.horizontalAdvance(s) * 1.06;
        for (const int side : { -1, 1 }) {
            const double tx = side < 0 ? n.x + n.r * 2.5 : n.x - n.r * 2.5;
            const QRectF box(side < 0 ? tx : tx - tw, n.y - 8, tw, 16);
            bool clash = false;
            for (const QRectF& q : taken) clash |= q.intersects(box);
            for (const Name& o : names) clash |= o.key != n.key && box.intersects(QRectF(o.x - o.r * 1.4, o.y - o.r * 1.4, o.r * 2.8, o.r * 2.8));
            if (clash && !(n.on && side > 0)) continue;
            taken.push_back(box);
            text(p, s, tx, n.y + fs * .35, { fs, n.on ? 700 : 500, false, side, n.on ? HOT : soft() });
            break;
        }
    }
    if (m_event && !coin && !m_key.isEmpty()) {
        double x, y, k;
        QPointF s;
        if (m_world->position(m_key, x, y) && P(x, y, s, k)) {
            p.save();
            p.translate(s.x(), s.y() - 18);
            p.rotate(45);
            p.fillRect(QRectF(-6, -6, 12, 12), ACC);
            p.restore();
        }
    }
    p.restore();
}

// ---------------------------------------------------------------- a faixa

void StripView::drawStrip(QPainter& p, double t)
{
    const double W = width(), H = height(), dpr = devicePixelRatioF();
    const QString sys = m_world->sysOf(m_key), w = mainWorld();
    const double K = ease(m_k);
    m_z += (m_zoom - m_z) * (1 - std::exp(-m_dt / 95));
    m_alive = true;
    if (sys.isEmpty() && w.isEmpty()) { drawGal(p, QRectF(0, 0, W, H), false); return; }
    m_camSet = false;
    m_at.on = m_sysAt.on = false;
    m_pins.clear();
    starsBg(p, hashOf(sys.isEmpty() ? w : sys));
    if (!w.isEmpty() && m_wid != w) { if (!m_near) m_sw = 0; m_wid = w; }
    const double dk = std::exp(-m_dt / 110);
    m_sw *= dk;
    if (m_sw < .002) m_sw = 0;
    m_left += ((m_near && !m_tool.isEmpty() ? 150 : 0) - m_left) * (1 - dk);
    const double free = W - m_page * K, ncx = free / 2 + m_left + m_sw * W * .4 * K;
    const QColor c = m_world->starColor(sys.isEmpty() ? w : sys);
    const auto nearCy = [&](double z) { return H * (.5 + .13 * cl01((z - .55) / .45)); };
    if (sys.isEmpty() || (!w.isEmpty() && w == m_focus)) {
        const double z = m_z, R = mix(H * .29, H * .5 * z, K), cy = mix(H * .5, nearCy(z), K);
        if (K < .5 && sys.isEmpty()) text(p, tr("Mundo solto, ainda sem sistema"), 22, H - 18, { 12.5, 500, false, -1, cream(.6 * (1 - K * 2)) });
        sunLeak(p, W, H, c, K);
        drawWorld(p, w, mix(W * .45, ncx, K), cy, R, t, mix(12.5, 14, K), K > .2, nearLight(K));
        return;
    }
    QStringList bs;
    std::vector<const Body*> body;
    for (const QString& k : m_world->children(sys)) {
        if (m_world->kindOf(k) != GalaxyWorld::Kind::Planet) continue;
        bs << k;
        body.push_back(m_world->bodyOf(k));
    }
    const int nb = int(bs.size());
    const double cy = H * .47, sx0 = -std::min(H, 520.0) * .32, sR0 = std::min(H, 520.0) * .62;
    const bool toSys = w.isEmpty();   // de perto numa estrela = sistema em órbitas
    const double ox = ncx, oy = H * .47, ok = .5, wide = std::min(free * .42, H * .31 / ok);
    // com o painel aberto, a órbita de fora (e o mundo nela) fica inteira à direita dele
    const double Rm = (wide + (std::min(wide, std::max(120.0, std::min(free / 2 - 24 - m_left, free / 2 + m_left - 400) - 60)) - wide) * (m_left / 150)) * m_z;
    const double sx = toSys ? mix(sx0, ox, K) : mix(sx0, sx0 - W * .35, K), sy = toSys ? mix(cy, oy, K) : cy, sR = toSys ? mix(sR0, std::max(18.0, Rm * .12), K) : sR0;
    const double alpha = toSys ? 1 : 1 - std::min(1.0, K * 1.6);
    if (toSys) m_sysAt = { true, sys, ox, oy, Rm };
    if (K < 1 || toSys) {
        QLinearGradient gl(sx, 0, sx + W * .75, 0);
        gl.setColorAt(0, al(c, .34 * (1 - K))); gl.setColorAt(.25, al(c, .12 * (1 - K))); gl.setColorAt(1, al(c, 0));
        p.fillRect(QRectF(0, 0, W, H), gl);
    }
    if (toSys && K > 0) {
        QRadialGradient gl(sx, sy, std::max(Rm, 10.0));
        gl.setColorAt(0, al(c, .3 * K)); gl.setColorAt(1, al(c, 0));
        p.fillRect(QRectF(0, 0, W, H), gl);
    }
    const auto star = [&] {
        if (alpha <= 0) return;
        p.setOpacity(alpha);
        QRadialGradient sg(sx, sy, sR);
        // o degradê do Lab começa em 20% do raio
        const auto st = [](double f) { return .2 + f * .8; };
        sg.setColorAt(0, QColor(0xff, 0xfd, 0xf2)); sg.setColorAt(.2, QColor(0xff, 0xfd, 0xf2));
        sg.setColorAt(st(mix(.72, .45, toSys ? K : 0)), QColor(255, 246, 214));
        sg.setColorAt(st(mix(.93, .7, toSys ? K : 0)), al(c, toSys ? mix(1, .8, K) : 1));
        sg.setColorAt(1, al(c, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(sg);
        p.drawEllipse(QPointF(sx, sy), sR, sR);
        p.setOpacity(1);
        hit(sx, sy, sR, sys, true);
    };
    const double x0 = sx0 + sR0 + 30, x1 = W - (W > 520 ? 170 : 40);
    const auto rad0 = [&](int i) { return bs[i] == w ? std::min(H * .28, 150.0) : std::min(H * .1, 34.0) * std::pow(sizeOf(body[size_t(i)]->type), .8); };
    const auto wk = [&](int i) { return bs[i] == w ? 1.75 : body[size_t(i)]->rings ? 1.9 : 1.15; };
    double sum = 1, tot = 0;
    for (int i = 0; i < nb; i++) sum += rad0(i) * wk(i) * 2;
    const double fit = std::min(1.0, (x1 - x0) * .94 / sum);
    for (int i = 0; i < nb; i++) tot += rad0(i) * fit * wk(i) * 2;
    const double gap = std::max(6.0, (x1 - x0 - tot) / std::max(1, nb));
    double x = x0 + gap / 2;
    const double e = m_k > 0 ? 1 : 1 - std::exp(-m_dt / 219);
    for (int i = 0; i < nb; i++) {
        const double r = rad0(i) * fit, wd = r * wk(i);
        x += wd;
        Orb& u = m_orb[bs[i]];
        if (!u.ready) { u.x = x; u.R = r; u.ready = true; }
        u.x += (x - u.x) * e; u.R += (r - u.R) * e;
        x += wd + gap;
        const double slot = .3 + .7 * (nb < 2 ? .5 : double(i) / (nb - 1));
        u.f = u.f < 0 ? slot : u.f + (slot - u.f) * (1 - dk);   // trocou de órbita: desliza até ela
        u.rr = Rm * u.f;
        const double a = sysAng(sys, i, t, bs[i]);
        u.ox = ox + std::cos(a) * u.rr; u.oy = oy + std::sin(a) * u.rr * ok; u.front = std::sin(a) > 0;
        u.oR = std::max(6.0, std::min(Rm * .085, 44.0) * std::sqrt(sizeOf(body[size_t(i)]->type)));
        p.setBrush(Qt::NoBrush);
        if (K < 1) {
            const bool on = bs[i] == w;
            p.setPen(QPen(on ? al(ACC, .55 * (1 - K)) : cream(.13 * (1 - K)), on ? 1.5 : 1));
            const double rr = std::max(1.0, u.x - sx0);
            p.drawArc(QRectF(sx0 - rr, cy - rr, rr * 2, rr * 2), int(-.9 * 180 / PI_D * 16), int(1.8 * 180 / PI_D * 16));
        }
        if (toSys && K > 0) { p.setPen(QPen(cream(.22 * K), 1)); p.drawEllipse(QPointF(ox, oy), u.rr, u.rr * ok); }
    }
    struct Lab { QString s; double x, y; Txt o; };
    std::vector<Lab> lab;
    const auto globe = [&](const QString& key, double X, double Y, double R, double sp, const V3& l) {
        GlobeLook look;
        look.spin = .6 + t * .00005; look.pitch = sp; look.light = unit(l[0], l[1], l[2]);
        drawWorld(p, key, X, Y, R, t, 12, false, l, &look);
    };
    const auto put = [&](int i) {
        const QString& key = bs[i];
        const Body& b = *body[size_t(i)];
        const Orb u = m_orb.value(key);
        const bool ghost = m_world->isGhost(key);
        if (toSys) {
            const double X = mix(u.x, u.ox, K), Y = mix(cy, u.oy, K), R = mix(u.R, u.oR, K), n = std::max(1.0, std::hypot(sx - X, sy - Y));
            globe(key, X, Y, R, mix(b.rings ? .6 : .28, .5, K), K < .05 ? V3 { -.83, .2, .52 } : V3 { (sx - X) / n * .8, -(sy - Y) / n * .8, .55 });
            lab.push_back({ m_world->label(key), X, Y + R + 20, { 13, 600, false, 0, ghost ? cream(.62) : cream(1) } });
            hit(X, Y, R + 10, key, true);
            return;
        }
        if (alpha <= 0) return;
        const double wx = m_orb.value(w).x, X = u.x + (u.x - wx) * K * 3.2 + (u.x > wx ? 1 : -1) * K * W * .25;
        p.setOpacity(alpha);
        globe(key, X, cy, u.R, b.rings ? .6 : .28, { -.83, .2, .52 });
        text(p, m_world->label(key), X, cy + std::max(u.R, 26.0) + 22, { 12.5, 700, false, 0, cream(ghost ? .5 : .9) });
        p.setOpacity(1);
        hit(X, cy, u.R + 14, key, true);
    };
    if (toSys) {
        for (int i = 0; i < nb; i++) if (!m_orb.value(bs[i]).front) put(i);
        star();
        for (int i = 0; i < nb; i++) if (m_orb.value(bs[i]).front) put(i);
        for (const Lab& l : lab) text(p, l.s, l.x, l.y, l.o);
    } else {
        star();
        for (int i = 0; i < nb; i++) if (bs[i] != w) put(i);
        sunLeak(p, W, H, c, K);
        const Orb u = m_orb.value(w);
        const double z = m_z, R = mix(u.R, H * .5 * z, K), Y = mix(cy, nearCy(z), K);
        drawWorld(p, w, mix(u.x, ncx, K), Y, R, t, mix(12, 14, K), K > .2, nearLight(K));
        if (K < .6) text(p, m_world->label(w), u.x, H - 14, { 16, 700, true, 0, al(Qt::white, 1 - K / .6) });
    }
    if (K < .5) {
        p.setOpacity(1 - K * 2);
        text(p, m_world->label(sys), 16, H - 34, { 15, 700, true, -1, m_key == sys ? HOT : QColor(Qt::white) });
        text(p, m_world->starName(sys), 16, H - 16, { 12, 500, false, -1, QColor(0xf4, 0xef, 0xe2) });
        p.setOpacity(1);
    }
}

// ---------------------------------------------------------------- o que fica por cima da faixa: onde estou, a moeda, o botão e a alça

void StripView::drawFar(QPainter& p, double opacity)
{
    m_ui.clear();
    if (opacity <= 0) return;
    const double W = width(), H = height(), dpr = devicePixelRatioF();
    p.save();
    p.setOpacity(opacity);
    // a moeda da galáxia: sai pronta numa figura redonda, e só muda com o que está aberto
    const double cs = std::min(COIN, std::max(64.0, H - 100));
    const QRectF coin(W - 16 - cs, 16, cs, cs);
    const QString ck = QStringLiteral("%1|%2|%3|%4").arg(m_key).arg(cs).arg(dpr).arg(m_world->doc()->rev);
    if (ck != m_coinKey) {
        m_coinKey = ck;
        QImage raw((QSizeF(cs, cs) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        raw.setDevicePixelRatio(dpr);
        raw.fill(Qt::transparent);
        {
            QPainter g(&raw);
            g.setRenderHint(QPainter::Antialiasing);
            g.setRenderHint(QPainter::SmoothPixmapTransform);
            drawGal(g, QRectF(0, 0, cs, cs), true);
        }
        m_coin = QImage(raw.size(), QImage::Format_ARGB32_Premultiplied);
        m_coin.setDevicePixelRatio(dpr);
        m_coin.fill(Qt::transparent);
        QPainter g(&m_coin);
        g.setRenderHint(QPainter::Antialiasing);
        QBrush br(raw);
        br.setTransform(QTransform::fromScale(1 / dpr, 1 / dpr));
        raw.setDevicePixelRatio(1);
        br.setTextureImage(raw);
        g.setPen(Qt::NoPen);
        g.setBrush(br);
        g.drawEllipse(QRectF(.5, .5, cs - 1, cs - 1));
    }
    p.drawImage(coin.topLeft(), m_coin);
    p.setPen(QPen(m_hoverUi == QLatin1String("coin") ? ACC : cream(.35), 1.5));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(coin.adjusted(.5, .5, -.5, -.5));
    m_ui.push_back({ coin, QStringLiteral("coin") });
    drawCrumbs(p, 10, 8, coin.left() - 30);
    const QString go = nearAble() ? tr("Ver de perto") : tr("Ver a galáxia");
    const double bw = buttonWidth(go, true);
    button(p, QRectF(W - 16 - bw, H - 18 - 40, bw, 40), nearAble() ? QStringLiteral("near") : QStringLiteral("galaxy"), go, int(Glyph::Open));
    // a alça
    const bool gr = m_hoverUi == QLatin1String("grip") || m_drag.ui == QLatin1String("grip");
    p.setPen(Qt::NoPen);
    p.setBrush(gr ? ACC : cream(.35));
    p.drawRoundedRect(QRectF(W / 2 - 28, H - 6, 56, 3), 1.5, 1.5);
    m_ui.push_back({ QRectF(0, H - GRIP, W, GRIP), QStringLiteral("grip") });
    p.restore();
}

void StripView::paintEvent(QPaintEvent*)
{
    const double now = double(m_clock.elapsed());
    m_dt = std::clamp(now - m_t, 1.0, 120.0);
    m_t = now;
    QElapsedTimer cost;
    cost.start();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    m_hits.clear();
    m_ui.clear();
    if (!m_world->loaded()) {
        starsBg(p, 7);
        text(p, tr("Abrindo a galáxia..."), width() / 2.0, height() / 2.0, { 14, 500, false, 0, soft() });
        m_alive = false;
        return;
    }
    beginFrame(4);
    if (m_mode == Mode::Map) drawMap(p, now);
    else {
        drawStrip(p, now);
        drawGhost(p, now);
        drawFar(p, 1 - cl01(ease(m_k) * 2.4));
        drawNear(p, cl01((ease(m_k) - .55) / .45));
    }
    m_globes->setBudget(double(cost.nsecsElapsed()) / 1e6);
}

