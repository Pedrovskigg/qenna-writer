#include "CriadorStrip.h"
#include "CriadorGalaxy.h"
#include "CriadorStripArt.h"
#include "galaxy/GalaxyCanvas.h"
#include "galaxy/GalaxyModels.h"
#include "galaxy/GalaxyStructures.h"

#include <QDateTime>
#include <QEasingCurve>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QTextDocument>
#include <QEvent>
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
    const double r = std::max(W, H) * .55;
    const QRectF box(0, 0, std::min(W, r), std::min(H, r));   // daí pra fora é transparente
    const auto fill = [&](QPainter& q) {
        QRadialGradient g(0, 0, r);
        g.setColorAt(0, al(c, .24 * K)); g.setColorAt(1, al(c, 0));
        q.fillRect(box, g);
    };
    if (K < 1) { fill(p); return; }
    // parado, é sempre o mesmo clarão: degradê redondo em tela cheia custa caro por quadro
    static QImage kept;
    static QString keptKey;
    const double dpr = p.device()->devicePixelRatioF();
    const QString k = QStringLiteral("%1|%2|%3|%4").arg(W).arg(H).arg(c.rgb()).arg(dpr);
    if (k != keptKey) {
        keptKey = k;
        kept = QImage((box.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        kept.setDevicePixelRatio(dpr);
        kept.fill(Qt::transparent);
        QPainter q(&kept);
        fill(q);
    }
    p.drawImage(QPointF(0, 0), kept);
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
    m_wokeAt = m_clock.elapsed();
    if (isVisible() && !m_timer->isActive()) { m_tickAt = double(m_wokeAt); m_timer->start(); }
    update();
}
bool StripView::event(QEvent* e)
{
    switch (e->type()) {
    case QEvent::WindowActivate: wake(); break;
    case QEvent::MouseMove: case QEvent::MouseButtonPress: case QEvent::Wheel: case QEvent::KeyPress:
        m_wokeAt = m_clock.elapsed();
        if (m_alive && isVisible() && !m_timer->isActive()) { m_tickAt = double(m_wokeAt); m_timer->start(); }
        break;
    default: break;
    }
    return QWidget::event(e);
}
void StripView::showEvent(QShowEvent*) { wake(); }
void StripView::hideEvent(QHideEvent*)
{
    m_timer->stop();
    m_globes->dropSlots();
    clearRings();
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
    // Com outra janela na frente, para (volta sozinha quando esta volta). Sem ninguém mexendo, vai descansando.
    const double still = now - double(m_wokeAt);
    if (!window()->isActiveWindow() && !moving() && still > 2500) { m_timer->stop(); return; }
    const int want = moving() ? 16 : m_quiet || still > 20000 ? 66 : 33;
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
// Desfoque de mundo que está só no mapa: três passadas de média móvel, nas duas direções
static void soften(QImage& im, int r)
{
    if (r < 1 || im.isNull()) return;
    im = im.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = im.width(), h = im.height();
    std::vector<QRgb> line(size_t(std::max(w, h)));
    const auto pass = [&](QRgb* px, int n, int step) {
        for (int i = 0; i < n; i++) line[size_t(i)] = px[i * step];
        int s[4] = { 0, 0, 0, 0 };
        const auto sum = [&](int i, int k) { if (i < 0 || i >= n) return; const QRgb c = line[size_t(i)]; s[0] += k * qRed(c); s[1] += k * qGreen(c); s[2] += k * qBlue(c); s[3] += k * qAlpha(c); };
        for (int i = 0; i <= r; i++) sum(i, 1);
        const int d = r * 2 + 1;
        for (int i = 0; i < n; i++) {
            px[i * step] = qRgba(s[0] / d, s[1] / d, s[2] / d, s[3] / d);
            sum(i + r + 1, 1); sum(i - r, -1);
        }
    };
    for (int k = 0; k < 3; k++) {
        for (int y = 0; y < h; y++) pass(reinterpret_cast<QRgb*>(im.scanLine(y)), w, 1);
        for (int x = 0; x < w; x++) pass(reinterpret_cast<QRgb*>(im.bits()) + x, h, im.bytesPerLine() / 4);
    }
}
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
            const bool lit = !m_world->nav() || s.key == m_key || m_world->isMine(s.key) || (m_mouseIn && std::hypot(s.x - m_mouse.x(), s.y - m_mouse.y()) < s.s * 1.4);
            QImage im = m_globes->ball(*s.moon, d > 44 ? 96 : 44, dpr);
            if (!lit) {   // lua que está só no mapa
                if (m_soft.size() > 120) m_soft.clear();
                QImage& soft = m_soft[s.key + QLatin1Char('|') + QString::number(im.width()) + QString::number(im.cacheKey())];
                if (soft.isNull()) { soft = im; soften(soft, std::max(1, im.width() / 28)); }
                im = soft;
                p.setOpacity(op * .62);
            }
            p.drawImage(QRectF(s.x - d / 2, s.y - d / 2, d, d), im);
            p.setOpacity(op);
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
    const QString rk = (aside ? QStringLiteral("s:") : QStringLiteral("w:")) + ringKey;
    if (ring) drawOrbitalRingLive(p, rk, QRectF(rect()), cx, cy, rr, RP, ring->seed, t / 1000, false, op, dpr, R, 2.4);
    GlobeLook look;
    if (aside) look = *aside;
    else {
        look.spin = m_spin[key]; look.pitch = pitch; look.light = unit(light[0], light[1], light[2]);
        look.detail = R > 200 ? std::min(1.0, (R - 200) / 250) : 0;
    }
    m_globes->sphere(p, QRectF(rect()), (aside ? QStringLiteral("s:") : QStringLiteral("w:")) + key, *body, cx, cy, R, look, dpr);
    if (body->rings) m_globes->rings(p, *body, cx, cy, R, rp, true);
    if (ring) {
        drawOrbitalRingLive(p, rk, QRectF(rect()), cx, cy, rr, RP, ring->seed, t / 1000, true, op, dpr, R, 2.4);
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
        for (const auto& s : r->stamps) if (s[2] > 0) eat(s[0], s[1], s[2]);
        if (r->stamps.empty()) for (int id : r->systems) if (id >= 0 && id < int(d->gal->systems.size())) { const System& s = *d->gal->systems[size_t(id)]; eat(s.x, s.y, .12); }
        if (x1 > x0) { x = (x0 + x1) / 2; y = (y0 + y1) / 2; span = std::clamp(std::max(x1 - x0, y1 - y0) * 1.25, .2, 2.4); }
        return;
    }
    if (m_world->position(m_key, x, y)) span = .5;
}
void StripView::homeTarget(double& x, double& y, double& span) const
{
    galTarget(x, y, span);
    if (m_mode == Mode::Strip) span *= m_world->kindOf(m_key) == GalaxyWorld::Kind::Region ? .78 : .72;
}
bool StripView::galShown() const { return m_mode == Mode::Map ? m_inSys.isEmpty() : m_world->loaded() && m_world->sysOf(m_key).isEmpty() && mainWorld().isEmpty(); }
// A rodinha vai pra onde o mouse está. Na faixa, afastar até o fim devolve o enquadramento de sempre.
void StripView::zoomGal(const QPointF& at, double up)
{
    if (!m_tgtSet || m_tgtKey != m_key) return;
    const bool strip = m_mode == Mode::Strip;
    double hx, hy, hs;
    homeTarget(hx, hy, hs);
    const double s0 = m_ts, top = strip ? hs : 2.6, s1 = std::clamp(s0 * std::pow(1.0014, -up), std::min(.14, top), top);
    if (strip && s1 >= top - 1e-9) {
        m_tgtOwn = false;
        wake();
        return;
    }
    // o ponto do plano debaixo do mouse (a conta inversa de Globes::project), em alturas de tela
    const double H = std::max(1, height()), sx = (at.x() - width() / 2.) / H, sy = (H / 2. - at.y()) / H, st = std::sin(m_tilt), den = std::cos(m_tilt) - sy * st / 1.7;
    if (den > .12 && up > 0) {
        const double v = sy / den, u = sx * (1 + v * st / 1.7), cr = std::cos(m_rot), sr = std::sin(m_rot), k = s0 - s1;
        m_tx += (u * cr + v * sr) * k;
        m_ty += (-u * sr + v * cr) * k;
    } else if (up < 0 && strip && s0 < hs) {
        const double f = 1 - std::log(hs / s1) / std::log(hs / s0);
        m_tx += (hx - m_tx) * f;
        m_ty += (hy - m_ty) * f;
    }
    m_tx = std::clamp(m_tx, -1.2, 1.2);
    m_ty = std::clamp(m_ty, -1.2, 1.2);
    m_ts = s1;
    m_tgtOwn = true;
    wake();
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
        // vai até quem está aberto, e daí em diante é da pessoa
        if (!m_tgtSet || m_tgtKey != m_key) { m_tgtSet = true; m_tgtKey = m_key; m_tgtOwn = false; homeTarget(m_tx, m_ty, m_ts); }
        else if (!map && !m_tgtOwn) homeTarget(m_tx, m_ty, m_ts);
        const double tx = m_tx, ty = m_ty, ts = m_ts;
        if (!m_camSet) { m_cam.x = tx; m_cam.y = ty; m_cam.span = ts; m_camSet = true; }
        const double ez = 1 - std::exp(-m_dt / 350);
        m_cam.x += (tx - m_cam.x) * ez; m_cam.y += (ty - m_cam.y) * ez; m_cam.span *= std::pow(ts / m_cam.span, ez);
        m_cam.tilt = m_tilt; m_cam.rot = m_rot;
        if (std::fabs(tx - m_cam.x) < 2e-4 && std::fabs(ty - m_cam.y) < 2e-4 && std::fabs(ts / m_cam.span - 1) < 1e-3) { m_cam.x = tx; m_cam.y = ty; m_cam.span = ts; m_alive = false; }
        cam = m_cam;
    }
    const QString reg = m_world->kindOf(m_key) == GalaxyWorld::Kind::Region ? m_key : m_world->regionOf(m_key);
    m_globes->plane(p, area, cam, *d, reg, reg.isEmpty() ? 0 : .55, dpr, coin ? QStringLiteral("coin") : map ? QStringLiteral("map") : QStringLiteral("strip"));
    if (!coin && m_globes->planeSoft()) m_alive = true;
    const auto P = [&](double x, double y, QPointF& o, double& k) { return Globes::project(cam, W, H, x, y, o, k); };
    p.save();
    p.translate(area.topLeft());
    std::vector<QRectF> taken;   // nome de território já ocupa o lugar dele
    if (!coin) {
        for (const QString& r : m_world->regions()) {
            double x, y, k;
            QPointF s;
            if (!m_world->position(r, x, y) || !P(x, y, s, k)) continue;
            const double f = std::clamp(H / cam.span * (map ? .055 : .036), 10.0, map ? 22.0 : 16.0);
            if (cam.span > .42) { const double tw = m_world->label(r).size() * f * .74; taken.push_back(QRectF(s.x() - tw / 2, s.y() + f * .7, tw, f * 1.3)); }
            if (cam.span > .42) text(p, m_world->label(r).toUpper(), s.x(), s.y() + f * 1.7, { f, 700, true, 0, r == reg ? QColor(Qt::white) : al(QColor(244, 239, 226), .82) });
            const Region* R = d->resolve(r).region;
            if (R && !R->stamps.empty()) hit(s.x(), s.y(), std::max(.06, R->stamps[0][2]) * H / cam.span * 1.1, r, true);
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
        if (P(x, y, s, k)) list.push_back({ key, s, k, world, few || key == me || (d->opts.free ? d->touched(key) : world ? m_world->isMine(key) : !m_world->storyOf(key).isEmpty() || m_world->isMine(key)) });
    };
    for (const auto& s : d->gal->systems) {
        if (s->isCore) continue;
        if (d->isSolo(*s)) { for (Body* b : planetsOf(*s)) add(keyP(*s, *b), s->x, s->y, true); }
        else if (!s->gone) add(keyS(*s), s->x, s->y, false);
    }
    std::sort(list.begin(), list.end(), [](const St& a, const St& b) { return a.b.y() < b.b.y(); });
    // o tamanho acompanha o zoom: de longe é um ponto, de perto é um astro
    const double Z = H / cam.span, dot = coin ? 2 : std::clamp(Z * .0105, 1.7, 6.0), far = std::clamp(Z * .0042, .75, 4.5);
    const double called = coin ? 0 : std::clamp((Z - 430) / 170, 0., 1.);   // as da galáxia gerada só ganham nome de perto
    struct Name { QString key; double x, y, r; bool on, hand; };
    std::vector<Name> names;
    for (const St& s : list) {
        if (s.b.x() < -40 || s.b.x() > W + 40 || s.b.y() < -40 || s.b.y() > H + 90) continue;
        const bool on = s.key == me;
        if (!s.hand) {
            if (far < 1.3) p.fillRect(QRectF(s.b.x() - far, s.b.y() - far, far * 2, far * 2), al(m_world->starColor(s.key), .8));
            else {
                const double g = far * 2.2;
                p.drawImage(QRectF(s.b.x() - g, s.b.y() - g, g * 2, g * 2), m_globes->starBall(m_world->starColor(s.key), 24, dpr));
            }
            if (!coin) hit(s.b.x(), s.b.y(), std::max(5., far * 2.4), s.key);
            if (called > 0) names.push_back({ s.key, s.b.x(), s.b.y(), far, false, false });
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
        if (s.world) { if (const Body* b = m_world->bodyOf(s.key)) p.drawImage(QRectF(x - R0 * 1.5, y - R0 * 1.5, R0 * 3, R0 * 3), m_globes->ball(*b, R0 * 3 < 12 ? 16 : 40, dpr)); }
        else Globes::starGlow(p, x, y, R0 * 2.2, m_world->starColor(s.key));
        if (on) { p.setPen(QPen(ACC, 2)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(x, y), R0 * 2.1, R0 * 2.1); }
        if (!coin) {
            names.push_back({ s.key, x, y, R0, on, true });
            hit(x, y, std::max(12.0, R0 * 2.2), s.key);
        }
    }
    // o nome vai à direita; se bater em outro, à esquerda; se não couber em lado nenhum, espera chegar mais perto
    std::stable_sort(names.begin(), names.end(), [](const Name& a, const Name& b) { return a.on != b.on ? a.on : a.hand != b.hand ? a.hand : a.y > b.y; });
    QFont nf = font();
    nf.setPointSizeF(fs * 72.0 / logicalDpiY());
    const QFontMetricsF fm(nf);
    if (names.size() > 260) names.resize(260);
    for (const Name& n : names) {
        QString who = n.key;   // sistema de um mundo só: o nome é o do mundo, como no mapa
        if (m_world->nav() && n.hand) { const QStringList w = m_world->storyOf(n.key); if (w.size() == 1 && m_world->flatSys(w[0]) == n.key) who = w[0]; }
        const QString s = m_world->label(who);
        const double tw = fm.horizontalAdvance(s) * 1.06;
        for (const int side : { -1, 1 }) {
            const double tx = side < 0 ? n.x + n.r * 2.5 : n.x - n.r * 2.5;
            const QRectF box(side < 0 ? tx : tx - tw, n.y - 8, tw, 16);
            bool clash = false;
            for (const QRectF& q : taken) clash |= q.intersects(box);
            for (const Name& o : names) clash |= o.key != n.key && box.intersects(QRectF(o.x - o.r * 1.4, o.y - o.r * 1.4, o.r * 2.8, o.r * 2.8));
            if (clash && !(n.on && side > 0)) continue;
            taken.push_back(box);
            text(p, s, tx, n.y + fs * .35, { fs, n.on ? 700 : 500, false, side, n.on ? HOT : n.hand ? soft() : al(soft(), .85 * called) });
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
        if (!m_world->nav() || m_world->isMine(key)) { drawWorld(p, key, X, Y, R, t, 12, false, l, &look); return; }
        // só no mapa: fora de foco, e quase nítido com o mouse em cima
        const bool near = key == m_key || (m_mouseIn && std::hypot(X - m_mouse.x(), Y - m_mouse.y()) < R + 12);
        if (m_blur.size() > 40) m_blur.clear();
        Blur& u = m_blur[key];
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const bool moved = std::fabs(u.R - R) > R * .02 && now - u.at > 60;
        if (u.im.isNull() || u.close != near || moved || now - u.at > 200 + qint64(hashOf(key) % 80)) {
            u.M = R * 2.5 + 8;
            u.R = R; u.close = near; u.at = now;
            // meia resolução: o desfoque esconde, e custa um quarto
            const double s = near || R < 12 ? dpr : dpr * .5;
            u.im = QImage(QSize(int(std::ceil(u.M * 2 * s)), int(std::ceil(u.M * 2 * s))), QImage::Format_ARGB32_Premultiplied);
            u.im.fill(Qt::transparent);
            const size_t h0 = m_hits.size();
            {
                QPainter q(&u.im);
                q.setRenderHints(p.renderHints());
                q.setFont(p.font());
                q.scale(u.im.width() / (u.M * 2), u.im.height() / (u.M * 2));
                q.translate(u.M - X, u.M - Y);
                drawWorld(q, key, X, Y, R, t, 12, false, l, &look);
            }
            u.hits.assign(m_hits.begin() + std::ptrdiff_t(h0), m_hits.end());
            m_hits.resize(h0);
            for (Hit& h : u.hits) { h.x = (h.x - X) / R; h.y = (h.y - Y) / R; h.r /= R; }
            soften(u.im, std::max(1, int(std::lround((near ? .7 : std::clamp(R * .06, 1.2, 2.4)) * s))));
        }
        const double op = p.opacity(), M = u.M * R / u.R;
        p.setOpacity(op * (near ? .85 : .62));
        p.drawImage(QRectF(X - M, Y - M, M * 2, M * 2), u.im);
        p.setOpacity(op);
        for (const Hit& h : u.hits) m_hits.push_back({ X + h.x * R, Y + h.y * R, h.r * R, h.key, h.back });
    };
    const auto put = [&](int i) {
        const QString& key = bs[i];
        const Body& b = *body[size_t(i)];
        const Orb u = m_orb.value(key);
        const bool ghost = m_world->isGhost(key);
        if (toSys) {
            const double X = mix(u.x, u.ox, K), Y = mix(cy, u.oy, K), R = mix(u.R, u.oR, K), n = std::max(1.0, std::hypot(sx - X, sy - Y));
            globe(key, X, Y, R, mix(b.rings ? .6 : .28, .5, K), K < .05 ? V3 { -.83, .2, .52 } : V3 { (sx - X) / n * .8, -(sy - Y) / n * .8, .55 });
            lab.push_back({ m_world->label(key), X, Y + R + 20, { 13, 600, false, 0, cream(m_world->nav() && !m_world->isMine(key) ? .5 : ghost ? .62 : 1) } });
            hit(X, Y, R + 10, key, true);
            return;
        }
        if (alpha <= 0) return;
        const double wx = m_orb.value(w).x, X = u.x + (u.x - wx) * K * 3.2 + (u.x > wx ? 1 : -1) * K * W * .25;
        p.setOpacity(alpha);
        globe(key, X, cy, u.R, b.rings ? .6 : .28, { -.83, .2, .52 });
        text(p, m_world->label(key), X, cy + std::max(u.R, 26.0) + 22, { 12.5, 700, false, 0, cream(ghost || (m_world->nav() && !m_world->isMine(key)) ? .5 : .9) });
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
    if (m_paintable && galShown() && !m_event) {
        const bool realm = m_world->kindOf(m_key) == GalaxyWorld::Kind::Region;
        const QString brush = realm ? tr("Pintar território") : tr("Novo território");
        const double pw = buttonWidth(brush, true);
        button(p, QRectF(W - 16 - bw - 10 - pw, H - 18 - 40, pw, 40), QStringLiteral("paint"), brush, int(Glyph::Brush));
    }
    if (galShown() && !m_tgtOwn && m_mouseIn && W > 900) text(p, tr("Arraste pra girar e inclinar, rodinha aproxima, Shift + arraste anda."), 16, H - 18, { 13.5, 400, false, -1, QColor(0xac, 0xa6, 0x9a) });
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
    // o tempo do desenho só anda enquanto ele anda: parou e voltou, ninguém salta de órbita
    const double real = double(m_clock.elapsed());
    m_dt = std::clamp(real - m_paintAt, 1.0, 120.0);
    m_paintAt = real;
    const double now = m_t += m_dt;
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
    static const double RES[] = { .55, .8, 1, 1.3 }, STEP[] = { 3, 1.6, 1, 1 };
    beginFrame(4, this, RES[m_globes->level()], STEP[m_globes->level()] * (m_drag.on || moving() ? 2 : 1), m_timer->isActive());
    if (m_mode == Mode::Map) drawMap(p, now);
    else {
        drawStrip(p, now);
        drawGhost(p, now);
        drawFar(p, 1 - cl01(ease(m_k) * 2.4));
        drawNear(p, cl01((ease(m_k) - .55) / .45));
    }
}

