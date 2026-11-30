#include "WorldViews.h"

#include "Theme.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QLineF>
#include <cmath>
#include <climits>
#include <algorithm>
#include <functional>

using K = WorldStore::Kind;

namespace {
const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }
constexpr qreal CW = 184, CH = 62, GAP = 18, UG = 32, RH = 112, M = 26;
}

FamilyView::FamilyView(WorldCatalog* catalog, QWidget* parent) : QWidget(parent), m_cat(catalog)
{
    setMouseTracking(true);
}

void FamilyView::setRoot(const QString& itemId, int year)
{
    m_root = itemId;
    m_year = year;
    layoutTree();
    update();
}

void FamilyView::layoutTree()
{
    m_ids.clear();
    m_pos.clear();
    m_couples.clear();
    m_branches.clear();
    m_uncertain.clear();
    if (m_root.isEmpty()) { setFixedSize(10, 10); return; }

    const auto links = m_cat->parentLinks();
    QHash<QString, QStringList> parentsOf, kidsOf;
    for (const auto& k : links) {
        if (!m_cat->entry(K::Character, k.parent) || !m_cat->entry(K::Character, k.child)) continue;
        if (!parentsOf[k.child].contains(k.parent)) parentsOf[k.child] << k.parent;
        if (!kidsOf[k.parent].contains(k.child)) kidsOf[k.parent] << k.child;
        if (k.uncertain) m_uncertain.insert(k.child + QLatin1Char('|') + k.parent, k.bondId);
    }
    // família ligada à raiz (pais, filhos e cônjuges, de pulo em pulo)
    QSet<QString> comp;
    QStringList stack{m_root};
    while (!stack.isEmpty()) {
        const QString id = stack.takeLast();
        if (comp.contains(id) || !m_cat->entry(K::Character, id)) continue;
        comp.insert(id);
        stack << parentsOf.value(id) << kidsOf.value(id) << m_cat->spousesOf(id);
    }
    const auto parentsIn = [&](const QString& id) {
        QStringList out;
        for (const auto& p : parentsOf.value(id)) if (comp.contains(p)) out << p;
        return out;
    };
    QHash<QString, int> gen;
    QSet<QString> visiting;
    std::function<int(const QString&)> g = [&](const QString& id) -> int {
        if (gen.contains(id)) return gen.value(id);
        if (visiting.contains(id)) return 0;
        visiting.insert(id);
        int v = 0;
        for (const auto& p : parentsIn(id)) v = qMax(v, g(p) + 1);
        gen.insert(id, v);
        return v;
    };
    for (const auto& id : comp) g(id);
    for (const auto& id : comp) {
        if (!parentsIn(id).isEmpty()) continue;
        for (const auto& s : m_cat->spousesOf(id)) if (comp.contains(s)) { gen[id] = gen.value(s); break; }
    }
    int maxGen = 0;
    QList<QStringList> rows;
    QStringList sorted = comp.values();
    std::sort(sorted.begin(), sorted.end());
    for (const auto& id : sorted) {
        const int r = gen.value(id);
        while (rows.size() <= r) rows.append(QStringList());
        rows[r] << id;
        maxGen = qMax(maxGen, r);
    }
    QHash<QString, qreal> cx;   // centro x
    for (int r = 0; r < rows.size(); ++r) {
        QSet<QString> used;
        struct Unit { QStringList ids; qreal want = -1; int order = 0; };
        QList<Unit> units;
        for (const auto& id : rows[r]) {
            if (used.contains(id)) continue;
            used.insert(id);
            Unit u;
            u.ids << id;
            for (const auto& s : m_cat->spousesOf(id))
                if (rows[r].contains(s) && !used.contains(s)) {
                    used.insert(s);
                    if (!parentsIn(s).isEmpty() && parentsIn(id).isEmpty()) u.ids.prepend(s); else u.ids << s;
                    m_couples.append({u.ids[0], u.ids[1]});
                    break;
                }
            units.append(u);
        }
        for (int i = 0; i < units.size(); ++i) {
            qreal sum = 0; int n = 0;
            for (const auto& p : parentsIn(units[i].ids[0])) if (cx.contains(p)) { sum += cx.value(p); ++n; }
            units[i].want = n ? sum / n : -1;
            units[i].order = i;
        }
        std::stable_sort(units.begin(), units.end(), [](const Unit& a, const Unit& b) {
            const qreal wa = a.want < 0 ? a.order * 1e4 : a.want, wb = b.want < 0 ? b.order * 1e4 : b.want;
            return wa < wb;
        });
        bool first = true;
        qreal cursor = 0;
        for (const auto& u : units) {
            const qreal w = u.ids.size() * CW + (u.ids.size() - 1) * GAP;
            qreal left = u.want >= 0 ? u.want - CW / 2 : (first ? 0 : cursor + UG);
            if (!first && left < cursor + UG) left = cursor + UG;
            for (int k = 0; k < u.ids.size(); ++k) cx.insert(u.ids[k], left + k * (CW + GAP) + CW / 2);
            cursor = left + w;
            first = false;
        }
    }
    qreal minX = 1e9, maxX = -1e9;
    for (auto it = cx.cbegin(); it != cx.cend(); ++it) { minX = qMin(minX, it.value() - CW / 2); maxX = qMax(maxX, it.value() + CW / 2); }
    for (auto it = cx.cbegin(); it != cx.cend(); ++it)
        m_pos.insert(it.key(), QPointF(it.value() - CW / 2 - minX + M, M + gen.value(it.key()) * RH));
    m_ids = sorted;
    // galhos: filhos agrupados pelo mesmo par de pais
    QHash<QString, Branch> byParents;
    for (const auto& id : sorted) {
        QStringList ps = parentsIn(id);
        if (ps.isEmpty()) continue;
        std::sort(ps.begin(), ps.end());
        const QString key = ps.join(QLatin1Char('+'));
        byParents[key].parents = ps;
        byParents[key].kids << id;
    }
    m_branches = byParents.values();
    setFixedSize(int(maxX - minX + 2 * M), int((maxGen + 1) * RH - (RH - CH) + 2 * M));
}

void FamilyView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor line = [] { QColor c = tc(th().textMuted); c.setAlphaF(.55); return c; }();
    p.setPen(QPen(line, 2));
    for (const auto& c : m_couples) {
        const QPointF a = m_pos.value(c.first), b = m_pos.value(c.second);
        const qreal y = a.y() + CH / 2;
        p.drawLine(QPointF(qMin(a.x(), b.x()) + CW, y), QPointF(qMax(a.x(), b.x()), y));
    }
    m_flipRects.clear();
    for (const auto& br : m_branches) {
        qreal mid = 0;
        for (const auto& par : br.parents) mid += m_pos.value(par).x() + CW / 2;
        mid /= br.parents.size();
        const bool couple = br.parents.size() == 2;
        const qreal top0 = m_pos.value(br.parents.first()).y();
        const qreal sy = couple ? top0 + CH / 2 : top0 + CH;
        const qreal kidTop = m_pos.value(br.kids.first()).y();
        const qreal cy = kidTop - 22;
        qreal lo = mid, hi = mid;
        for (const auto& k : br.kids) { const qreal x = m_pos.value(k).x() + CW / 2; lo = qMin(lo, x); hi = qMax(hi, x); }
        p.setPen(QPen(line, 2));
        p.drawLine(QPointF(mid, sy), QPointF(mid, cy));
        p.drawLine(QPointF(lo, cy), QPointF(hi, cy));
        for (const auto& k : br.kids) {
            const qreal x = m_pos.value(k).x() + CW / 2;
            p.drawLine(QPointF(x, cy), QPointF(x, kidTop));
            for (const auto& par : br.parents) {
                const QString bond = m_uncertain.value(k + QLatin1Char('|') + par);
                if (bond.isEmpty()) continue;
                const QRectF r(x - 9, cy + 2, 18, 18);
                p.setPen(Qt::NoPen);
                p.setBrush(tc(th().accentDefault));
                p.drawEllipse(r);
                p.setPen(QColor(28, 27, 25));
                QFont f = font(); f.setBold(true); f.setPixelSize(12); p.setFont(f);
                p.drawText(r, Qt::AlignCenter, QStringLiteral("?"));
                m_flipRects.insert(bond, r);
                break;
            }
        }
    }
    const qreal dpr = devicePixelRatioF();
    for (const auto& id : m_ids) {
        const auto e = m_cat->entry(K::Character, id);
        if (!e) continue;
        const QRectF r(m_pos.value(id), QSizeF(CW, CH));
        const auto life = m_cat->lifeAt(id, m_year);
        p.save();
        p.setOpacity(life == WorldCatalog::Life::Dead ? .5 : life == WorldCatalog::Life::Unborn ? .38 : 1.0);
        QPainterPath card;
        card.addRoundedRect(r, 10, 10);
        p.fillPath(card, tc(th().panelBackground));
        QPen border(tc(th().subtleBorder), 1);
        if (life == WorldCatalog::Life::Unborn) border.setStyle(Qt::DashLine);
        if (id == m_root) border = QPen(tc(th().accentDefault), 2);
        p.setPen(border);
        p.setBrush(Qt::NoBrush);
        p.drawPath(card);
        p.save();
        p.setClipPath(card);
        p.fillRect(QRectF(r.left(), r.top(), CW, 4), m_cat->colorOf(K::Character, id, m_year));
        p.restore();
        p.drawPixmap(QPointF(r.left() + 9, r.top() + 12), m_cat->portrait(*e, 40, dpr, m_year));
        QFont nf(QStringLiteral("Georgia")); nf.setBold(true); nf.setPixelSize(15);
        p.setFont(nf);
        p.setPen(tc(th().textPrimary));
        const QRectF tr(r.left() + 58, r.top() + 10, CW - 66, 22);
        p.drawText(tr, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(nf).elidedText(e->name, Qt::ElideRight, int(tr.width())));
        const QJsonValue b = m_cat->sources().world ? m_cat->sources().world->field(e->key(), QStringLiteral("birth")) : QJsonValue();
        const QJsonValue d = m_cat->sources().world ? m_cat->sources().world->field(e->key(), QStringLiteral("death")) : QJsonValue();
        QString years = (b.isDouble() ? QString::number(b.toInt()) : QStringLiteral("?")) + QStringLiteral(" – ")
                        + (d.isDouble() ? QString::number(d.toInt()) + QStringLiteral(" †") : QString());
        QFont sf = font(); sf.setPixelSize(12);
        p.setFont(sf);
        p.setPen(tc(th().textMuted));
        p.drawText(QRectF(r.left() + 58, r.top() + 32, CW - 66, 18), Qt::AlignLeft | Qt::AlignVCenter, years);
        p.restore();
    }
}

void FamilyView::mousePressEvent(QMouseEvent* e)
{
    for (auto it = m_flipRects.cbegin(); it != m_flipRects.cend(); ++it)
        if (it.value().contains(e->position())) {
            m_cat->flipBond(it.key());   // o WorldStore avisa e a janela redesenha
            return;
        }
    for (const auto& id : m_ids)
        if (QRectF(m_pos.value(id), QSizeF(CW, CH)).contains(e->position())) {
            if (onOpen) onOpen(WorldStore::ownerKey(K::Character, id));
            return;
        }
}

void FamilyView::mouseMoveEvent(QMouseEvent* e)
{
    for (auto it = m_flipRects.cbegin(); it != m_flipRects.cend(); ++it)
        if (it.value().contains(e->position())) {
            setCursor(Qt::PointingHandCursor);
            setToolTip(QCoreApplication::translate("FamilyView", "A direção deste vínculo foi um palpite (faltam as datas de nascimento). Clique pra inverter quem é o pai ou a mãe."));
            return;
        }
    for (const auto& id : m_ids)
        if (QRectF(m_pos.value(id), QSizeF(CW, CH)).contains(e->position())) {
            setCursor(Qt::PointingHandCursor);
            setToolTip(QString());
            return;
        }
    unsetCursor();
    setToolTip(QString());
}

// ================================================================ teia de facções

QColor FactionWeb::kindColor(const QString& kind)
{
    if (kind == QStringLiteral("war")) return QColor("#e0604f");
    if (kind == QStringLiteral("alliance")) return QColor("#6fb88a");
    if (kind == QStringLiteral("vassal")) return QColor("#6e9bd1");
    if (kind == QStringLiteral("hostility")) return QColor("#d9a24f");
    if (kind == QStringLiteral("truce")) return QColor("#8fb3c9");
    return QColor("#aca69a");
}

FactionWeb::FactionWeb(WorldCatalog* catalog, QWidget* parent) : QWidget(parent), m_cat(catalog)
{
    setMouseTracking(true);
    setMinimumSize(420, 340);
}

QHash<QString, QPointF> FactionWeb::positions(qreal* scale, QPointF* offset) const
{
    QHash<QString, QPointF> out;
    const auto facs = m_cat->entries(K::Faction);
    const qreal VW = 560, VH = 440;
    *scale = qMin(width() / VW, height() / VH);
    *offset = QPointF((width() - VW * *scale) / 2, (height() - VH * *scale) / 2);
    const int n = facs.size();
    for (int i = 0; i < n; ++i) {
        const qreal a = -M_PI / 2 + i * 2 * M_PI / qMax(1, n);
        const QPointF p(280 + (n == 1 ? 0 : 160 * std::cos(a)), 205 + (n == 1 ? 0 : 150 * std::sin(a)));
        out.insert(facs[i].id, *offset + p * *scale);
    }
    return out;
}

void FactionWeb::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    qreal s; QPointF off;
    const auto pos = positions(&s, &off);
    const qreal R = 34 * s;
    const WorldStore* w = m_cat->sources().world;
    if (!w) return;
    QFont small = font(); small.setPixelSize(qMax(10, int(12 * s)));
    for (const auto& r : w->relations()) {
        if (!WorldSchema::activeAt(r.from, r.to, m_year) || !pos.contains(r.a) || !pos.contains(r.b)) continue;
        const QPointF a = pos.value(r.a), b = pos.value(r.b);
        const QPointF d = b - a;
        const qreal len = std::hypot(d.x(), d.y());
        if (len < 1) continue;
        const QPointF u = d / len;
        const bool arrow = r.kind == QStringLiteral("vassal");
        const QPointF pa = a + u * (R + 4), pb = b - u * (R + (arrow ? 10 : 4));
        QPen pen(kindColor(r.kind), (r.kind == QStringLiteral("war") ? 4 : r.kind == QStringLiteral("alliance") ? 3 : 2.5) * s, Qt::SolidLine, Qt::RoundCap);
        if (r.kind == QStringLiteral("hostility")) pen.setStyle(Qt::DashLine);
        if (r.kind == QStringLiteral("truce")) pen.setStyle(Qt::DotLine);
        p.setPen(pen);
        p.drawLine(pa, pb);
        if (arrow) {
            const QPointF n(-u.y(), u.x());
            QPolygonF tri{pb + u * 9 * s, pb - n * 5 * s, pb + n * 5 * s};
            p.setPen(Qt::NoPen);
            p.setBrush(kindColor(r.kind));
            p.drawPolygon(tri);
        }
        if (!r.name.isEmpty()) {
            const QPointF mid = (pa + pb) / 2;
            QPointF dir = mid - (off + QPointF(280, 205) * s);
            const qreal dl = std::hypot(dir.x(), dir.y());
            dir = dl < 20 ? QPointF(-u.y(), u.x()) : dir / dl * (dl < 90 * s ? -1 : 1);
            const QPointF at = mid + dir * 16 * s;
            p.setFont(small);
            const QRectF tr(at.x() - 90, at.y() - 9, 180, 18);
            p.setPen(QPen(tc(th().appBackground), 4));
            QPainterPath path;
            path.addText(tr.center() - QPointF(QFontMetricsF(small).horizontalAdvance(r.name) / 2, -QFontMetricsF(small).ascent() / 2 + 2), small, r.name);
            p.strokePath(path, QPen(tc(th().appBackground), 4));
            p.setPen(tc(th().textMuted));
            p.drawText(tr, Qt::AlignCenter, r.name);
        }
    }
    const qreal dpr = devicePixelRatioF();
    QFont nf = font(); nf.setPixelSize(qMax(11, int(13.5 * s))); nf.setBold(true);
    for (const auto& f : m_cat->entries(K::Faction)) {
        const QPointF c = pos.value(f.id);
        const QColor col = m_cat->colorOf(K::Faction, f.id, m_year);
        QPainterPath circle;
        circle.addEllipse(c, R, R);
        p.save();
        p.setClipPath(circle);
        p.drawPixmap(QRectF(c.x() - R, c.y() - R, 2 * R, 2 * R), m_cat->portrait(f, int(2 * R), dpr, m_year), QRectF());
        p.restore();
        p.setPen(QPen(col, 3));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, R, R);
        p.setFont(nf);
        {
            // contorno da cor do fundo: o nome fica legível por cima das linhas
            const QFontMetricsF fm(nf);
            QPainterPath t;
            t.addText(QPointF(c.x() - fm.horizontalAdvance(f.name) / 2, c.y() + R + 4 + fm.ascent()), nf, f.name);
            p.strokePath(t, QPen(tc(th().appBackground), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.fillPath(t, tc(th().textPrimary));
        }
        const auto lead = WorldSchema::currentAt(WorldSchema::readReign(w->field(f.key(), QStringLiteral("leaders"))), m_year);
        if (lead) {
            p.setFont(small);
            p.setPen(tc(th().textMuted));
            p.drawText(QRectF(c.x() - 110, c.y() + R + 22, 220, 16), Qt::AlignHCenter | Qt::AlignTop,
                       QCoreApplication::translate("FactionWeb", "líder: %1").arg(m_cat->name(K::Character, lead->id)));
        }
    }
}

void FactionWeb::mousePressEvent(QMouseEvent* e)
{
    qreal s; QPointF off;
    const auto pos = positions(&s, &off);
    for (auto it = pos.cbegin(); it != pos.cend(); ++it)
        if (QLineF(it.value(), e->position()).length() <= 36 * s) { if (onOpen) onOpen(WorldStore::ownerKey(K::Faction, it.key())); return; }
}

void FactionWeb::mouseMoveEvent(QMouseEvent* e)
{
    qreal s; QPointF off;
    const auto pos = positions(&s, &off);
    for (auto it = pos.cbegin(); it != pos.cend(); ++it)
        if (QLineF(it.value(), e->position()).length() <= 36 * s) { setCursor(Qt::PointingHandCursor); return; }
    unsetCursor();
}

// ================================================================ população

Sparkline::Sparkline(std::function<std::optional<qint64>(int)> fn, int lo, int hi, int year, QWidget* parent)
    : QWidget(parent), m_fn(std::move(fn)), m_lo(lo), m_hi(qMax(lo + 1, hi)), m_year(year)
{
    setFixedSize(200, 30);
}

void Sparkline::paintEvent(QPaintEvent*)
{
    QList<QPointF> pts;
    qint64 mn = LLONG_MAX, mx = LLONG_MIN;
    QList<qint64> vals;
    for (int y = m_lo; y <= m_hi; ++y) { const qint64 v = m_fn(y).value_or(0); vals << v; mn = qMin(mn, v); mx = qMax(mx, v); }
    const auto sx = [&](int y) { return (y - m_lo) / qreal(m_hi - m_lo) * width(); };
    const auto sy = [&](qint64 v) { return height() - 4 - (mx == mn ? .5 : double(v - mn) / double(mx - mn)) * (height() - 8); };
    QPainterPath path;
    for (int i = 0; i < vals.size(); ++i) { const QPointF p(sx(m_lo + i), sy(vals[i])); if (i) path.lineTo(p); else path.moveTo(p); }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor acc = tc(th().accentDefault); acc.setAlphaF(.85);
    p.setPen(QPen(acc, 1.6));
    p.drawPath(path);
    QColor mark = tc(th().textPrimary); mark.setAlphaF(.35);
    p.setPen(QPen(mark, 1));
    p.drawLine(QPointF(sx(m_year), 0), QPointF(sx(m_year), height()));
    p.setPen(QPen(tc(th().appBackground), 1.5));
    p.setBrush(tc(th().accentDefault));
    p.drawEllipse(QPointF(sx(m_year), sy(m_fn(m_year).value_or(0))), 3.2, 3.2);
}

PopBar::PopBar(QList<Part> parts, std::optional<qint64> total, QWidget* parent) : QWidget(parent), m_parts(std::move(parts)), m_total(total)
{
    setFixedHeight(10);
    setMaximumWidth(440);
}

void PopBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    qint64 sum = 0;
    for (const auto& part : m_parts) sum += part.value;
    const qint64 base = qMax(m_total.value_or(0), sum);
    if (base <= 0) return;
    const QRectF r(0, 1, width(), 8);
    QPainterPath clip;
    clip.addRoundedRect(r, 4, 4);
    p.fillPath(clip, tc(th().inputBackground));
    p.setClipPath(clip);
    qreal x = 0;
    for (const auto& part : m_parts) {
        const qreal w = part.value / double(base) * width();
        p.fillRect(QRectF(x, 1, w, 8), part.color);
        x += w;
    }
    if (m_total && *m_total > sum) {
        QColor hatch = tc(th().textMuted); hatch.setAlphaF(.25);
        p.fillRect(QRectF(x, 1, width() - x, 8), QBrush(hatch, Qt::BDiagPattern));
    }
    if (m_total && sum > *m_total) {
        p.setClipping(false);
        p.setPen(QPen(QColor(224, 96, 79, 200), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(.5, .5, -.5, -.5), 4, 4);
    }
}

// ================================================================ dia do calendário

DayCell::DayCell(int day, QList<MoonMark> moons, QStringList events, bool selected, QWidget* parent)
    : QWidget(parent), m_day(day), m_moons(std::move(moons)), m_events(std::move(events)), m_selected(selected)
{
    setMinimumHeight(74);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setToolTip(m_events.join(QLatin1Char('\n')));
}

void DayCell::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    QColor fill = tc(th().panelBackground);
    if (m_hover) fill = fill.lighter(112);
    QPen border(tc(th().subtleBorder), 1);
    if (!m_events.isEmpty()) { QColor a = tc(th().accentDefault); a.setAlphaF(.55); border = QPen(a, 1); }
    if (m_selected || hasFocus()) border = QPen(tc(th().accentDefault), 2);
    p.setPen(border);
    p.setBrush(fill);
    p.drawRoundedRect(r, 8, 8);
    QFont f = font(); f.setPixelSize(12);
    p.setFont(f);
    p.setPen(tc(th().textMuted));
    p.drawText(r.adjusted(7, 5, -6, 0), Qt::AlignLeft | Qt::AlignTop, QString::number(m_day));
    qreal mx = r.right() - 8;
    for (const auto& mo : m_moons) {
        p.setPen(QPen(mo.color, 1.3));
        p.setBrush(mo.full ? mo.color : Qt::transparent);
        p.drawEllipse(QPointF(mx - 4, r.top() + 11), 4.2, 4.2);
        mx -= 12;
    }
    QFont ef = font(); ef.setPixelSize(11); ef.setBold(true);
    p.setFont(ef);
    qreal y = r.top() + 24;
    QColor tag = tc(th().accentDefault); tag.setAlphaF(.18);
    for (int i = 0; i < m_events.size() && i < 2; ++i) {
        const QRectF er(r.left() + 5, y, r.width() - 10, 18);
        p.setPen(Qt::NoPen);
        p.setBrush(tag);
        p.drawRoundedRect(er, 5, 5);
        p.setPen(tc(th().textPrimary));
        p.drawText(er.adjusted(5, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, QFontMetrics(ef).elidedText(m_events[i], Qt::ElideRight, int(er.width()) - 9));
        y += 21;
    }
    if (m_events.size() > 2) {
        p.setPen(tc(th().textMuted));
        p.drawText(QRectF(r.left() + 6, y - 2, r.width(), 14), Qt::AlignLeft, QStringLiteral("+%1").arg(m_events.size() - 2));
    }
}

void DayCell::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()) && onClick) onClick();
}

void DayCell::keyPressEvent(QKeyEvent* e)
{
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) && onClick) { onClick(); return; }
    QWidget::keyPressEvent(e);
}
