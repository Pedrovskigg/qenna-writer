// Criador de Mundos — as ferramentas do ver de perto que se desenham na faixa: a barra da esquerda, a Ficha técnica em
// volta do mundo, arrastar órbitas e alfinetes, e pôr uma coisa nova. Porte do Lab "Casa da galáxia" (app.js: TOOLS,
// orbAt, pinAt, stripOpt, galSideL/R; draw.js: leaders), aprovado em 03/12. O painel de cada uma é o NearTools.

#include "CriadorGalaxy.h"
#include "CriadorStrip.h"
#include "CriadorStripArt.h"
#include "galaxy/GalaxyGlobe.h"
#include "galaxy/GalaxyModels.h"
#include "galaxy/GalaxyStructures.h"

#include <QLineEdit>
#include <QPainter>

using namespace galaxy;
using namespace strip;
using GK = GalaxyWorld::Kind;

namespace {
const char* const I_TYPE = "M12 3a9 9 0 1 0 0 18c1.700 0 2-1 2-2 0-1.200-.600-1.600-.600-2.400 0-.900.700-1.600 1.800-1.600H17a4 4 0 0 0 4-4c0-4.500-4-8-9-8zM7.500 11.500h.010M10 7.500h.010M15 7.500h.010";
const char* const I_MOON = "M20 14.500A8 8 0 1 1 9.500 4a6.500 6.500 0 0 0 10.500 10.500z";
const char* const I_BUILD = "M4 12h4l2-3h4l2 3h4M8 12l2 3h4l2-3M12 9V5M12 15v4";
const char* const I_PLACE = "M12 21s-7-6.200-7-12a7 7 0 0 1 14 0c0 5.800-7 12-7 12zM12 11.500a2.500 2.500 0 1 0 0-5 2.500 2.500 0 0 0 0 5z";
const char* const I_STAR = "M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zM12 2v3M12 19v3M2 12h3M19 12h3M5 5l2 2M17 17l2 2M19 5l-2 2M5 19l2-2";
const char* const I_WORLDS = "M12 17a5 5 0 1 0 0-10 5 5 0 0 0 0 10zM3 15.500c3 1.600 15-3.400 18-7";
const char* const I_PLATE = "M4 5h6M4 12h4M4 19h6M14 12a3 3 0 1 0 6 0 3 3 0 0 0-6 0M10 5l5 5M8 12h6M10 19l5-5";
const QColor PANEL(30, 30, 29, 224), LINE(236, 233, 225, 46), MUTED(0xac, 0xa6, 0x9a);
}

// ---------------------------------------------------------------- estado

QString StripView::sysShown() const { return mainWorld().isEmpty() ? m_world->sysOf(m_key) : QString(); }
std::vector<StripView::ToolDef> StripView::toolList() const
{
    const QString w = mainWorld();
    if (w.isEmpty()) return { { "estrela", tr("Estrela"), I_STAR }, { "mundos", tr("Planetas"), I_WORLDS } };
    if (m_world->kindOf(w) == GK::Moon) return { { "tipo", tr("Aparência"), I_TYPE }, { "lugares", tr("Lugares"), I_PLACE } };   // lua não tem lua nem construção em volta
    return { { "tipo", tr("Aparência"), I_TYPE }, { "luas", tr("Luas"), I_MOON }, { "obras", tr("Construções"), I_BUILD }, { "lugares", tr("Lugares"), I_PLACE } };
}
void StripView::checkTool()
{
    if (mainWorld().isEmpty()) m_plate = false;
    if (m_tool.isEmpty()) return;
    for (const ToolDef& d : toolList()) if (m_tool == QLatin1String(d.id)) return;
    m_tool.clear();
    emit toolChanged();
}
void StripView::setTool(const QString& t)
{
    m_place.clear();
    if (!t.isEmpty() && m_plate) { m_plate = false; m_zoom = 1; }
    m_tool = t;
    emit toolChanged();
    wake();
}
void StripView::setPlace(const QString& what)
{
    m_place = what;
    emit toolChanged();
    wake();
}
QPixmap StripView::pixmapOf(const QString& key, int px) const
{
    const double dpr = devicePixelRatioF();
    switch (m_world->kindOf(key)) {
    case GK::System: return QPixmap::fromImage(m_globes->starBall(m_world->starColor(key), px, dpr));
    case GK::Planet: case GK::Moon: if (const Body* b = m_world->bodyOf(key)) return QPixmap::fromImage(m_globes->ball(*b, px, dpr)); break;
    case GK::Build: if (const Build* b = m_world->buildOf(key)) return QPixmap::fromImage(m_globes->model(b->type, b->seed, px, dpr)); break;
    default: break;
    }
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(MUTED, 2));
    p.drawEllipse(QPointF(px / 2., px / 2.), 4, 4);
    return pm;
}

// ---------------------------------------------------------------- a barra

void StripView::drawToolbar(QPainter& p)
{
    const std::vector<ToolDef> tl = toolList();
    const bool plate = !mainWorld().isEmpty();
    const int n = int(tl.size()) + (plate ? 1 : 0);
    const QFont f = px(12, 500);
    const QFontMetricsF fm(f);
    const double dpr = devicePixelRatioF(), top = 180, room = height() - top - 66 - 12;
    const double full = 8 + 22 + 2 + fm.height() + 8, bh = std::clamp((room - (n - 1) * 4) / n, 34.0, full);
    const bool names = bh > 46;
    const QRectF box(18, top, 90, n * bh + (n - 1) * 4 + 12);
    p.setPen(QPen(LINE, 1));
    p.setBrush(PANEL);
    p.drawRoundedRect(box, 14, 14);
    double y = box.top() + 6;
    const auto put = [&](const QString& id, const QString& name, const char* icon, bool on) {
        const QRectF r(box.left() + 6, y, 78, bh);
        y += bh + 4;
        const bool hov = m_hoverUi == id;
        if (on || hov) { p.setPen(Qt::NoPen); p.setBrush(on ? al(ACC, .17) : QColor(0x36, 0x35, 0x31)); p.drawRoundedRect(r, 10, 10); }
        const QColor ink = on ? ACC : hov ? INK : MUTED;
        const double cap = names ? fm.height() + 2 : 0, iy = r.center().y() - (22 + cap) / 2;
        p.drawImage(QRectF(r.center().x() - 11, iy, 22, 22), svgStroke(icon, 22, ink, dpr));
        if (names) { p.setFont(f); p.setPen(ink); p.drawText(QRectF(r.left() - 4, iy + 24, r.width() + 8, fm.height()), Qt::AlignCenter, fm.elidedText(name, Qt::ElideRight, r.width() + 6)); }
        m_ui.push_back({ r, id });
    };
    for (const ToolDef& d : tl) put(QStringLiteral("tool:") + QLatin1String(d.id), d.name, d.icon, m_tool == QLatin1String(d.id));
    if (plate) put(QStringLiteral("plate"), tr("Ficha técnica"), I_PLATE, m_plate);
}

// ---------------------------------------------------------------- a Ficha técnica em volta do mundo

void StripView::drawPlate(QPainter& p)
{
    const double free = width() - m_page;
    if (!m_at.on || free < 700) return;
    const double top = 176, bottom = height() - 96, colW = 150, R = m_at.R, cx = m_at.cx, cy = m_at.cy;
    const QHash<QString, QPointF> A { { "lit", { cx - R * .55, cy - R * .5 } }, { "core", { cx - R * .12, cy + R * .02 } }, { "mid", { cx - R * .75, cy + R * .15 } }, { "mid2", { cx - R * .5, cy + R * .6 } },
                                      { "eq", { cx - R * .92, cy + R * .32 } }, { "pole", { cx + R * .06, cy - R * .95 } }, { "edge", { cx + R * .98, cy + R * .18 } } };
    const QFont fl = px(12.5, 600), fv = px(14.5, 500);
    const QFontMetricsF ml(fl), mv(fv);
    for (const bool right : { false, true }) {
        const QList<GalaxyWorld::Call> calls = m_world->plate(m_at.key, right);
        if (calls.isEmpty()) continue;
        const double x0 = right ? free - 22 - colW : 124;
        struct Row { QString v; double h; };
        std::vector<Row> rows;
        double used = 0;
        for (const auto& c : calls) {
            QString v = c.value;
            if (c.key == QLatin1String("pop") && !m_pop.isEmpty()) v = m_pop;
            const QRectF br = mv.boundingRect(QRectF(0, 0, colW, 400), Qt::TextWordWrap, v.isEmpty() ? tr("Escrever…") : v);
            rows.push_back({ v, ml.height() + br.height() });
            used += rows.back().h;
        }
        const double gap = std::max(4.0, (bottom - top - used) / double(calls.size()));
        double y = top + gap / 2;
        for (int i = 0; i < calls.size(); i++) {
            const auto& c = calls[i];
            const Row& r = rows[size_t(i)];
            const QRectF lab(x0, y, colW, ml.height()), val(x0, y + ml.height(), colW, r.h - ml.height());
            const int align = int(right ? Qt::AlignLeft : Qt::AlignRight) | int(Qt::AlignTop) | int(Qt::TextWordWrap);
            const bool pop = c.key == QLatin1String("pop"), link = !c.key.isEmpty() && !pop;
            const QString shown = r.v.isEmpty() ? tr("Escrever…") : r.v;
            // a linha até o ponto do mundo, por baixo do texto
            QPointF to;
            bool ok = false;
            if (c.anchor.startsWith(QLatin1Char('!'))) { const auto it = m_pins.constFind(c.anchor.mid(1)); if (it != m_pins.constEnd()) { to = it.value(); ok = true; } }
            else if (A.contains(c.anchor)) { to = A.value(c.anchor); ok = true; }
            if (ok && to.x() > 0 && to.y() > 0 && to.x() < free && to.y() < height()) {
                const double d = right ? -1 : 1, lx = right ? x0 : x0 + colW, ly = y + r.h / 2;
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(cream(.4), 1));
                p.drawPolyline(QPolygonF({ QPointF(lx + 6 * d, ly), QPointF(lx + 26 * d, ly), to }));
                p.setPen(Qt::NoPen);
                p.setBrush(ACC);
                p.drawEllipse(to, 3, 3);
            }
            const auto put = [&](const QRectF& q, const QFont& f, const QString& s, const QColor& col) {
                p.setFont(f);
                p.setPen(QColor(0, 0, 0, 120));   // contorno escuro: a legenda passa por cima de anéis e de mundos claros
                for (int i = 0; i < 8; i++) p.drawText(q.translated(1.3 * std::cos(i * M_PI / 4), 1.3 * std::sin(i * M_PI / 4) + .4), align, s);
                p.setPen(col);
                p.drawText(q, align, s);
            };
            put(lab, fl, c.label, ACC);
            if (!pop || !m_popEdit) put(val, fv, shown, r.v.isEmpty() ? MUTED : (link && m_hoverUi == QStringLiteral("go:") + c.key) || (pop && m_hoverUi == QLatin1String("pop")) ? HOT : INK);
            const double tw = std::min(colW, mv.boundingRect(QRectF(0, 0, colW, 400), Qt::TextWordWrap, shown).width() + 6);
            const QRectF area(right ? x0 - 3 : x0 + colW - tw, val.top(), tw + 3, val.height());
            if (link) m_ui.push_back({ area, QStringLiteral("go:") + c.key });
            if (pop) { m_ui.push_back({ area, QStringLiteral("pop") }); m_popBox = val; }
            y += r.h + gap;
        }
    }
}
void StripView::editPopulation()
{
    if (m_popEdit || m_popBox.isEmpty()) return;
    m_popEdit = new QLineEdit(m_pop, this);
    m_popEdit->setObjectName(QStringLiteral("crNearName"));
    m_popEdit->setFont(px(14.5, 500));
    m_popEdit->setAlignment(Qt::AlignRight);
    m_popEdit->setStyleSheet(QStringLiteral("QLineEdit#crNearName{background:rgba(10,11,16,220);border:1px solid #d97757;border-radius:6px;color:#ffffff;padding:0 4px;"
                                            "selection-background-color:rgba(217,119,87,115);selection-color:#ffffff;}"));
    m_popEdit->setGeometry(m_popBox.adjusted(-2, -3, 4, 5).toRect());
    m_popEdit->installEventFilter(this);
    m_popEdit->show();
    m_popEdit->setFocus();
    m_popEdit->selectAll();
}

// ---------------------------------------------------------------- arrastar e pôr

bool StripView::orbAt(const QPointF& at, double& r, double& a) const
{
    if (!m_at.on) return false;
    const double dx = (at.x() - m_at.cx) / m_at.R, dy = (at.y() - m_at.cy) / m_at.R / m_at.k;
    r = std::clamp(std::hypot(dx, dy), 1.12, 3.4);
    a = std::atan2(dy, dx);
    return true;
}
bool StripView::pinAt(const QPointF& at, double& lat, double& lon) const
{
    const Body* b = m_at.on ? m_world->bodyOf(m_at.key) : nullptr;
    if (!b || !globePick(globeFrame(*b), m_at.pitch, (at.x() - m_at.cx) / m_at.R, (m_at.cy - at.y()) / m_at.R, lat, lon)) return false;
    lon += m_spin.value(m_at.key, .6);
    return true;
}
bool StripView::grabbable(const QString& key) const
{
    if (m_mode != Mode::Strip || !m_near || m_k < 1 || key.isEmpty()) return false;
    const QString w = mainWorld();
    switch (m_world->kindOf(key)) {
    case GK::Place: return m_pins.contains(key);
    case GK::Moon: return key != w && m_world->parentOf(key) == w;
    case GK::Build: {
        const Build* b = m_world->buildOf(key);
        return b && b->type != "anelOrbital" && b->type != "elevador" && m_world->parentOf(key) == w;
    }
    case GK::Planet: return w.isEmpty() && m_sysAt.on;
    default: return false;
    }
}
void StripView::dragTo(const QPointF& at)
{
    const QString key = m_drag.key;
    m_world->beginLiveOnce(key);
    if (m_world->kindOf(key) == GK::Place) {
        double lat, lon;
        if (pinAt(at, lat, lon)) m_world->livePin(key, lat, lon);
    } else if (m_at.on) {
        double r;
        if (orbAt(at, r, m_drag.a)) m_world->liveOrbit(key, r, m_drag.a);
    } else if (m_sysAt.on) {
        const double dx = at.x() - m_sysAt.x, dy = (at.y() - m_sysAt.y) / .5, r = std::hypot(dx, dy);
        m_drag.a = std::atan2(dy, dx);
        m_world->liveOrbit(key, 0, m_drag.a);
        QStringList ps;
        for (const QString& k : m_world->children(m_sysAt.key)) if (m_world->kindOf(k) == GK::Planet) ps << k;
        const int i = int(ps.indexOf(key)), n = int(ps.size());
        const auto rr = [&](int q) { return m_sysAt.Rm * (.3 + .7 * (n < 2 ? .5 : double(q) / (n - 1))); };
        for (int q = 0; q < n; q++)
            if (q != i && std::fabs(rr(q) - r) < std::fabs(rr(i) - r) * .55) { m_world->liveSlot(key, q); break; }
    }
    wake();
}
// Soltou: continua girando do ponto em que está.
void StripView::dropHeld(const QString& key, double a)
{
    const Casa c = m_world->casaOf(key);
    const GK k = m_world->kindOf(key);
    if (k != GK::Place && c.orb) {
        int n = 0;
        for (const QString& x : m_world->children(m_world->parentOf(key))) {
            if (x == key) break;
            if (m_world->kindOf(x) == k) n++;
        }
        const double w = k == GK::Build ? .00008 : k == GK::Moon ? .00005 / (n + 1) : .00003 / (1 + n * .6);
        m_world->liveOrbit(key, c.r, a - m_t * w);
    }
    m_world->commit();
    wake();
}
// o que está na mão, antes do clique
void StripView::drawGhost(QPainter& p, double t)
{
    if (m_place.isEmpty() || !m_near || !m_at.on || !m_mouseIn) return;
    if (m_place == QLatin1String("lugar")) {
        p.setPen(QPen(ACC, 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(m_mouse, 7, 7);
        return;
    }
    double r, a;
    if (!orbAt(m_mouse, r, a)) return;
    if (m_place == QLatin1String("anelOrbital")) { text(p, tr("Clique pra pôr o anel em volta"), m_mouse.x(), m_mouse.y() - 20, { 13, 600, false, 0, INK }); return; }
    QPen pen(al(ACC, .8), 1.4);
    pen.setCapStyle(Qt::FlatCap);
    pen.setDashPattern({ 4 / 1.4, 5 / 1.4 });
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(m_at.cx, m_at.cy), r * m_at.R, r * m_at.R * m_at.k);
    drawModel(p, m_place.toStdString(), 91, m_mouse.x(), m_mouse.y(), std::min(90.0, m_at.R * .14), t * .00008, 1.1, -.7, -.7, 1, devicePixelRatioF(), QStringLiteral("stripGhost"));
}
