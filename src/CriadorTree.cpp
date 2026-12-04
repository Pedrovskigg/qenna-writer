#include "CriadorTree.h"
#include "CriadorGalaxy.h"
#include "carto/CartoIcons.h"
#include "galaxy/GalaxyGlobe.h"

#include <QContextMenuEvent>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <QScrollBar>
#include <QToolTip>

namespace {
constexpr int RH = 32, STEP = 15, TW = 20, LEFT = 6, BRUSH = 30;
}

AstroTree::AstroTree(GalaxyWorld* world, galaxy::Globes* globes, QWidget* parent) : QAbstractScrollArea(parent), m_world(world), m_globes(globes)
{
    setObjectName(QStringLiteral("crTree"));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewport()->setMouseTracking(true);
    viewport()->setAutoFillBackground(false);
    setFocusPolicy(Qt::StrongFocus);
    connect(m_globes, &galaxy::Globes::ready, viewport(), qOverload<>(&QWidget::update));
}
void AstroTree::setOthers(const QList<QPair<QString, QString>>& others) { m_others = others; }
void AstroTree::setPaintable(bool on)
{
    if (on == m_paintable) return;
    m_paintable = on;
    rebuild();
}
bool AstroTree::brushOn(const Row& r) const { return m_paintable && !isSection(r.key) && m_world->exists(r.key) && m_world->kindOf(r.key) == GalaxyWorld::Kind::Region; }
void AstroTree::setFilter(const QString& f)
{
    if (f == m_filter) return;
    m_filter = f;
    rebuild();
    verticalScrollBar()->setValue(0);
}
void AstroTree::add(const QString& key, int depth)
{
    const QStringList kids = m_world->storyKids(key);
    const bool realm = m_world->nav() && m_world->kindOf(key) == GalaxyWorld::Kind::Region;
    const QString sys = m_world->flatSys(key);
    m_rows.append({ key, m_world->label(key), depth, realm || !kids.isEmpty(), sys.isEmpty() ? QString() : m_world->label(sys) });
    if (!m_open.contains(key)) return;
    for (const QString& k : kids) add(k, depth + 1);
    if (!realm) return;
    const int n = m_world->sysCount(key);
    m_rows.append({ chooseRow(key), n == 0 ? tr("Vazio. Pinte na galáxia") : tr("Escolher mundos (%1)").arg(n), depth + 1, false });
}
bool AstroTree::isSection(const QString& k) { return k == GalaxyWorld::openSpace() || k == othersRow(); }
void AstroTree::rebuild()
{
    m_rows.clear();
    if (m_world->loaded()) {
        if (!m_filter.isEmpty()) {
            for (const QString& k : m_world->search(m_filter)) m_rows.append({ k, m_world->label(k), 0, false });
            for (const auto& o : m_others) if (o.second.contains(m_filter, Qt::CaseInsensitive)) m_rows.append({ placeRow(o.first), o.second, 0, false });
        } else {
            for (const QString& k : m_world->regions()) add(k, 0);
            const QStringList top = m_world->children(QStringLiteral("GAL"));
            for (const QString& k : top) if (m_world->kindOf(k) == GalaxyWorld::Kind::Place) add(k, 0);
            // no Navegador, o resto da galáxia está no mapa: aqui só entra o que é da história
            if (!m_world->nav() || !m_world->looseMine().isEmpty()) add(GalaxyWorld::openSpace(), 0);
            if (m_paintable) m_rows.append({ newRow(), tr("Novo território"), 0, false });
            if (!m_others.isEmpty()) {
                m_rows.append({ othersRow(), tr("Fora da galáxia"), 0, true });
                if (m_open.contains(othersRow())) for (const auto& o : m_others) m_rows.append({ placeRow(o.first), o.second, 1, false });
            }
        }
    }
    syncBar();
    viewport()->update();
}
void AstroTree::syncBar()
{
    const int total = int(m_rows.size()) * RH + 12;
    verticalScrollBar()->setRange(0, qMax(0, total - viewport()->height()));
    verticalScrollBar()->setPageStep(viewport()->height());
    verticalScrollBar()->setSingleStep(RH);
}
void AstroTree::resizeEvent(QResizeEvent*) { syncBar(); }
void AstroTree::setCurrent(const QString& row, bool reveal)
{
    m_current = row;
    if (reveal && !row.isEmpty() && m_filter.isEmpty()) {
        const QSet<QString> was = m_open;
        if (row.startsWith(QLatin1String("place:"))) m_open.insert(othersRow());
        else if (m_world->exists(row)) {
            bool region = false;
            for (QString c = m_world->parentOf(row); !c.isEmpty(); c = m_world->parentOf(c)) { m_open.insert(c); region |= m_world->kindOf(c) == GalaxyWorld::Kind::Region; }
            if (!region && m_world->kindOf(row) != GalaxyWorld::Kind::Region) m_open.insert(GalaxyWorld::openSpace());
        }
        bool there = false;
        for (const Row& r : m_rows) if (r.key == row) there = true;
        if (was != m_open) { rebuild(); emit openChanged(); }
        else if (!there) rebuild();
        for (int i = 0; i < m_rows.size(); i++) {
            if (m_rows[i].key != row) continue;
            const int y = i * RH, v = verticalScrollBar()->value(), h = viewport()->height();
            if (y < v || y + RH > v + h) verticalScrollBar()->setValue(y - h / 2);
            break;
        }
    }
    viewport()->update();
}
void AstroTree::toggle(const QString& key)
{
    if (m_open.contains(key)) m_open.remove(key);
    else m_open.insert(key);
    rebuild();
    emit openChanged();
}
int AstroTree::rowAt(const QPoint& p) const
{
    const int i = (p.y() + verticalScrollBar()->value()) / RH;
    return p.y() >= 0 && i >= 0 && i < m_rows.size() ? i : -1;
}

void AstroTree::drawIcon(QPainter& p, const Row& r, const QPointF& c)
{
    const double dpr = devicePixelRatioF();
    const auto img = [&](const QImage& i) { p.drawImage(QRectF(c.x() - 12, c.y() - 12, 24, 24), i); };
    p.setBrush(Qt::NoBrush);
    if (isAction(r.key)) {
        const QPen pen(m_c.muted, 1.6, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(c - QPointF(4.5, 0), c + QPointF(4.5, 0));
        p.drawLine(c - QPointF(0, 4.5), c + QPointF(0, 4.5));
        return;
    }
    if (r.key == GalaxyWorld::openSpace()) {
        p.setPen(QPen(m_c.faint, 1, Qt::DashLine));
        p.drawRoundedRect(QRectF(c.x() - 6, c.y() - 6, 12, 12), 4, 4);
        return;
    }
    if (r.key == othersRow()) {
        p.setPen(QPen(m_c.faint, 1));
        p.drawRoundedRect(QRectF(c.x() - 6, c.y() - 6, 12, 12), 4, 4);
        return;
    }
    switch (m_world->kindOf(r.key)) {
    case GalaxyWorld::Kind::Region: {
        const galaxy::Ref o = m_world->doc()->resolve(r.key);
        p.setPen(Qt::NoPen);
        p.setBrush(o.region ? QColor(o.region->color) : m_c.faint);
        p.drawRoundedRect(QRectF(c.x() - 6, c.y() - 6, 12, 12), 4, 4);
        return;
    }
    case GalaxyWorld::Kind::System: img(m_globes->starBall(m_world->starColor(r.key), 24, dpr)); return;
    case GalaxyWorld::Kind::Planet: case GalaxyWorld::Kind::Moon: if (const galaxy::Body* b = m_world->bodyOf(r.key)) img(m_globes->ball(*b, 24, dpr)); return;
    case GalaxyWorld::Kind::Build: if (const galaxy::Build* b = m_world->buildOf(r.key)) img(m_globes->model(b->type, b->seed, 24, dpr)); return;
    default:
        p.setPen(QPen(m_c.muted, 2));
        p.drawEllipse(c, 4, 4);
    }
}
void AstroTree::paintEvent(QPaintEvent*)
{
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QFont f = font();
    f.setPointSizeF(14.5 * 72.0 / logicalDpiY());
    f.setWeight(QFont::Medium);
    p.setFont(f);
    const QFontMetricsF fm(f);
    QFont small = f;
    small.setPointSizeF(13 * 72.0 / logicalDpiY());
    small.setWeight(QFont::Normal);
    const int v = verticalScrollBar()->value(), W = viewport()->width();
    for (int i = v / RH; i < m_rows.size() && i * RH - v < viewport()->height(); i++) {
        const Row& r = m_rows[i];
        const double y = i * RH - v, x = LEFT + (m_filter.isEmpty() ? r.depth * STEP : -TW + 4);
        const QRectF box(LEFT, y + 1, W - LEFT - 6, RH - 2);
        if (r.key == m_current || i == m_hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(r.key == m_current ? m_c.select : m_c.hover);
            p.drawRoundedRect(box, 8, 8);
        }
        if (r.kids && m_filter.isEmpty()) {
            const double cx = x + TW / 2.0, cy = y + RH / 2.0;
            const bool op = m_open.contains(r.key);
            QPolygonF t;
            if (op) t << QPointF(cx - 4, cy - 2) << QPointF(cx + 4, cy - 2) << QPointF(cx, cy + 3);
            else t << QPointF(cx - 2, cy - 4) << QPointF(cx + 3, cy) << QPointF(cx - 2, cy + 4);
            p.setPen(Qt::NoPen);
            p.setBrush(m_c.faint);
            p.drawPolygon(t);
        }
        drawIcon(p, r, QPointF(x + TW + 12, y + RH / 2.0));
        const bool dim = isSection(r.key) || isAction(r.key) || m_world->isGhost(r.key);
        p.setPen(dim ? m_c.muted : m_c.ink);
        const bool brush = brushOn(r);
        const double tx = x + TW + 32, te = box.right() - 6 - (brush ? BRUSH : 0);
        p.setFont(isAction(r.key) ? small : f);
        if (r.note.isEmpty()) p.drawText(QRectF(tx, y, te - tx, RH), Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(r.label, Qt::ElideRight, int(te - tx)));
        else {   // o sistema do mundo, apagadinho à direita
            const QFontMetricsF sm(small);
            const double nw = std::min(sm.horizontalAdvance(r.note), std::max(0.0, te - tx - fm.horizontalAdvance(r.label) - 10));
            const double lw = nw > 34 ? te - tx - nw - 10 : te - tx;
            p.drawText(QRectF(tx, y, lw, RH), Qt::AlignVCenter | Qt::AlignLeft, fm.elidedText(r.label, Qt::ElideRight, lw));
            if (nw > 34) {
                p.setFont(small);
                p.setPen(m_c.faint);
                p.drawText(QRectF(te - nw, y, nw, RH), Qt::AlignVCenter | Qt::AlignRight, sm.elidedText(r.note, Qt::ElideRight, nw + 1));
            }
        }
        if (brush) {
            const QColor c = i == m_hover && m_overBrush ? m_c.ink : i == m_hover || r.key == m_current ? m_c.muted : m_c.faint;
            carto::icon(QStringLiteral("brush"), c, c, 17).paint(&p, QRect(int(box.right()) - BRUSH + 6, int(y) + (RH - 17) / 2, 17, 17));
        }
    }
    if (m_rows.isEmpty() && !m_filter.isEmpty()) {
        p.setPen(m_c.muted);
        p.drawText(QRectF(14, 8, W - 28, 40), Qt::AlignLeft | Qt::TextWordWrap, tr("Nada com esse nome."));
    }
}

void AstroTree::mousePressEvent(QMouseEvent* e)
{
    const int i = rowAt(e->position().toPoint());
    if (i < 0 || e->button() != Qt::LeftButton) return;
    const Row r = m_rows[i];
    if (r.key == newRow()) { emit paintAsked(QString()); return; }
    if (isAction(r.key)) { emit chooseAsked(r.key.mid(1)); return; }
    const bool section = isSection(r.key);
    const double x = LEFT + r.depth * STEP;
    if (r.kids && m_filter.isEmpty() && (section || (e->position().x() >= x - 2 && e->position().x() < x + TW))) { toggle(r.key); return; }
    if (brushOn(r) && e->position().x() >= viewport()->width() - 6 - BRUSH) { emit paintAsked(r.key); return; }
    if (!section) emit picked(r.key);
}
void AstroTree::mouseDoubleClickEvent(QMouseEvent* e)
{
    const int i = rowAt(e->position().toPoint());
    if (i < 0 || e->button() != Qt::LeftButton) return;
    const Row r = m_rows[i];
    if (!r.kids || !m_filter.isEmpty()) return;
    const bool section = isSection(r.key);
    const double x = LEFT + r.depth * STEP;
    if (section || (e->position().x() >= x - 2 && e->position().x() < x + TW) || r.key == m_current) toggle(r.key);
}
void AstroTree::mouseMoveEvent(QMouseEvent* e)
{
    const int i = rowAt(e->position().toPoint());
    viewport()->setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    const bool b = i >= 0 && brushOn(m_rows[i]) && e->position().x() >= viewport()->width() - 6 - BRUSH;
    if (i != m_hover || b != m_overBrush) { m_hover = i; m_overBrush = b; viewport()->update(); }
}
void AstroTree::leaveEvent(QEvent* e)
{
    QAbstractScrollArea::leaveEvent(e);
    m_hover = -1;
    viewport()->update();
}
void AstroTree::contextMenuEvent(QContextMenuEvent* e)
{
    const int i = rowAt(viewport()->mapFromGlobal(e->globalPos()));
    emit menuRequested(i >= 0 ? m_rows[i].key : QString(), e->globalPos());
}
bool AstroTree::viewportEvent(QEvent* e)
{
    if (e->type() == QEvent::ToolTip) {
        const auto* h = static_cast<QHelpEvent*>(e);
        const int i = rowAt(h->pos());
        if (i >= 0 && brushOn(m_rows[i]) && h->pos().x() >= viewport()->width() - 6 - BRUSH) QToolTip::showText(h->globalPos(), tr("Pintar território"), viewport());
        else if (i >= 0 && m_world->exists(m_rows[i].key)) {
            QString sub = m_world->subtitle(m_rows[i].key);
            if (!m_rows[i].note.isEmpty()) sub += (sub.isEmpty() ? QString() : QStringLiteral(" · ")) + tr("sistema %1").arg(m_rows[i].note);
            QToolTip::showText(h->globalPos(), m_rows[i].label + QStringLiteral(" · ") + m_world->kindName(m_rows[i].key) + (sub.isEmpty() ? QString() : QStringLiteral(" · ") + sub), viewport());
        } else if (i >= 0) QToolTip::showText(h->globalPos(), m_rows[i].key == othersRow() ? tr("Lugares do projeto que não estão em nenhum astro da galáxia") : m_rows[i].label, viewport());
        else QToolTip::hideText();
        return true;
    }
    return QAbstractScrollArea::viewportEvent(e);
}
void AstroTree::keyPressEvent(QKeyEvent* e)
{
    int at = -1;
    for (int i = 0; i < m_rows.size(); i++) if (m_rows[i].key == m_current) at = i;
    const auto section = [&](int i) { return isSection(m_rows[i].key) || isAction(m_rows[i].key); };
    switch (e->key()) {
    case Qt::Key_Down: for (int i = at + 1; i < m_rows.size(); i++) if (!section(i)) { emit picked(m_rows[i].key); break; } return;
    case Qt::Key_Up: for (int i = at - 1; i >= 0; i--) if (!section(i)) { emit picked(m_rows[i].key); break; } return;
    case Qt::Key_Right: if (at >= 0 && m_rows[at].kids && !m_open.contains(m_current)) toggle(m_current); return;
    case Qt::Key_Left:
        if (at < 0) return;
        if (m_open.contains(m_current) && m_rows[at].kids) toggle(m_current);
        else for (int i = at - 1; i >= 0; i--) if (m_rows[i].depth < m_rows[at].depth) { if (!section(i)) emit picked(m_rows[i].key); break; }
        return;
    default: QAbstractScrollArea::keyPressEvent(e);
    }
}
