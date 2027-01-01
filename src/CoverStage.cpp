#include "CoverStage.h"

#include "TimelineTracksTypes.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>
#include <cmath>

using namespace Tracks;
using QuickCover::kW;
using QuickCover::kH;

namespace {

QPointF rotateAround(const QPointF& pt, const QPointF& pivot, qreal deg)
{
    if (!deg) return pt;
    const qreal a = qDegreesToRadians(deg);
    const qreal dx = pt.x() - pivot.x(), dy = pt.y() - pivot.y();
    return QPointF(pivot.x() + dx * std::cos(a) - dy * std::sin(a), pivot.y() + dx * std::sin(a) + dy * std::cos(a));
}

} // namespace

CoverStage::CoverStage(QuickCover::Spec* spec, QWidget* parent)
    : QWidget(parent), m_spec(spec)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    setMinimumSize(320, 420);
}

void CoverStage::setTexts(const QString& title, const QString& author)
{
    m_title = title;
    m_author = author;
    refresh();
}

void CoverStage::setSelected(const QString& id)
{
    if (m_sel == id) return;
    m_sel = id;
    update();
    emit moved();
}

void CoverStage::refresh()
{
    m_dirty = true;
    update();
    emit moved();
}

QRectF CoverStage::coverRect() const
{
    const qreal mx = 48, my = 40;
    const qreal aw = qMax(10.0, width() - 2 * mx), ah = qMax(10.0, height() - 2 * my);
    qreal w = aw, h = aw * kH / kW;
    if (h > ah) { h = ah; w = ah * kW / kH; }
    return QRectF((width() - w) / 2, (height() - h) / 2, w, h);
}

qreal CoverStage::scale() const { return coverRect().width() / kW; }

QPointF CoverStage::toCover(const QPointF& w) const
{
    const QRectF r = coverRect();
    return QPointF((w.x() - r.left()) / r.width() * kW, (w.y() - r.top()) / r.height() * kH);
}

QPointF CoverStage::toWidget(const QPointF& c) const
{
    const QRectF r = coverRect();
    return QPointF(r.left() + c.x() / kW * r.width(), r.top() + c.y() / kH * r.height());
}

QuickCover::Layer* CoverStage::current() { return m_sel.isEmpty() ? nullptr : m_spec->find(m_sel); }
const QuickCover::Layer* CoverStage::current() const { return m_sel.isEmpty() ? nullptr : m_spec->find(m_sel); }

CoverStage::Handles CoverStage::handles(const QuickCover::Layer& l) const
{
    Handles h;
    const qreal k = scale();
    const qreal pad = 6 / k;
    h.box = QuickCover::layerBox(l, m_title, m_author).adjusted(-pad, -pad, pad, pad);
    // no anel a bolinha de girar fica por dentro: em cima dele mora a barra
    h.rot = QPointF(h.box.center().x(), h.box.top() + (l.isRing() ? 26 : -22) / k);
    h.size = h.box.bottomRight();
    h.shape = l.isShape() && l.shape != QLatin1String("line");
    h.sizeX = QPointF(h.box.right(), h.box.center().y());
    h.sizeY = QPointF(h.box.center().x(), h.box.bottom());
    return h;
}

QPolygonF CoverStage::selectionPolygon() const
{
    const QuickCover::Layer* l = current();
    if (!l || l->hidden) return {};
    const Handles h = handles(*l);
    const QPointF p = QuickCover::pivot(*l);
    QPolygonF poly;
    for (const QPointF& c : { h.box.topLeft(), h.box.topRight(), h.box.bottomRight(), h.box.bottomLeft() })
        poly << toWidget(rotateAround(c, p, l->angle));
    return poly;
}

QStringList CoverStage::hits(const QPointF& pt) const
{
    // Tudo que está sob o ponto, do menor pro maior: um fio fino em cima ou
    // embaixo de um título ganha do título, cuja caixa cobre muito mais área
    // (pedido do Pe, 06/12: os fios vermelhos da capa só se pegavam pelas
    // Camadas). Empate de tamanho: o de cima primeiro.
    struct C { QString id; qreal area; int z; };
    QVector<C> found;
    for (int i = m_spec->layers.size() - 1; i >= 0; --i) {
        const QuickCover::Layer& l = m_spec->layers.at(i);
        if (l.hidden) continue;
        const QRectF b = QuickCover::layerBox(l, m_title, m_author);
        const QPointF local = rotateAround(pt, QuickCover::pivot(l), -l.angle);
        const qreal pad = qMax(10.0, 8 / scale());
        // o anel é redondo: nos cantos da caixa dele se clica no que está atrás
        if (l.isRing() && std::hypot(local.x() - b.center().x(), local.y() - b.center().y()) > b.width() / 2 * 1.08 + pad) continue;
        if (b.adjusted(-pad, -pad, pad, pad).contains(local))
            found.push_back({ l.id, qMax<qreal>(1.0, b.width()) * qMax<qreal>(1.0, b.height()), i });
    }
    std::stable_sort(found.begin(), found.end(), [](const C& a, const C& b) {
        if (qAbs(a.area - b.area) > 0.5) return a.area < b.area;
        return a.z > b.z;
    });
    QStringList out;
    for (const C& c : found) out << c.id;
    return out;
}

QString CoverStage::hit(const QPointF& pt) const
{
    const QStringList all = hits(pt);
    return all.isEmpty() ? QString() : all.first();
}

CoverStage::Mode CoverStage::handleAt(const QPointF& pt) const
{
    const QuickCover::Layer* l = current();
    if (!l || l->hidden || l->locked) return None;
    const Handles h = handles(*l);
    const QPointF local = rotateAround(pt, QuickCover::pivot(*l), -l->angle);
    const qreal r = 9 / scale();
    auto near = [&](const QPointF& c) { return std::hypot(local.x() - c.x(), local.y() - c.y()) <= r; };
    if (near(h.rot)) return Rotate;
    if (near(h.size)) return Size;
    if (h.shape && near(h.sizeX)) return SizeX;
    if (h.shape && near(h.sizeY)) return SizeY;
    return None;
}

void CoverStage::resizeEvent(QResizeEvent*)
{
    m_dirty = true;
    emit moved();
}

void CoverStage::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF cr = coverRect();
    const qreal dpr = devicePixelRatioF();
    const QSize px(qRound(cr.width() * dpr), qRound(cr.height() * dpr));
    if (m_dirty || m_img.size() != px) {
        m_img = QuickCover::render(*m_spec, px, true, m_title, m_author);
        m_img.setDevicePixelRatio(dpr);
        m_dirty = false;
    }
    // sombra da capa na mesa
    for (int i = 6; i >= 1; --i) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 14));
        p.drawRoundedRect(cr.adjusted(-i, -i + 4, i, i + 4), 4 + i, 4 + i);
    }
    p.drawImage(cr.topLeft(), m_img);

    const Palette pal = Palette::current();
    const QColor acc = pal.accent;
    if (m_guideX || m_guideY) {
        QPen pen(acc, 1, Qt::DashLine);
        pen.setDashPattern({ 4, 4 });
        p.setPen(pen);
        if (m_guideX) p.drawLine(QPointF(cr.center().x(), cr.top()), QPointF(cr.center().x(), cr.bottom()));
        if (m_guideY) p.drawLine(QPointF(cr.left(), cr.center().y()), QPointF(cr.right(), cr.center().y()));
    }

    const QuickCover::Layer* l = current();
    if (!l || l->hidden) return;
    const Handles h = handles(*l);
    const QPointF piv = QuickCover::pivot(*l);
    p.save();
    const QPointF pw = toWidget(piv);
    p.translate(pw);
    p.rotate(l->angle);
    p.translate(-pw);
    const QColor col = l->locked ? QColor(QStringLiteral("#8a857e")) : acc;
    const QRectF box(toWidget(h.box.topLeft()), toWidget(h.box.bottomRight()));
    QPen dash(col, 1.3);
    dash.setDashPattern(l->locked ? QVector<qreal>{ 3, 3 } : QVector<qreal>{ 5, 3 });
    p.setPen(dash);
    p.setBrush(Qt::NoBrush);
    p.drawRect(box);
    if (!l->locked) {
        const QColor ring = mix(pal.app, Qt::black, 0.6);
        const QPointF top(box.center().x(), box.top());
        const QPointF knob(box.center().x(), box.top() + (l->isRing() ? 26 : -22));
        p.setPen(QPen(col, 1.2));
        p.drawLine(top, knob);
        p.setPen(QPen(col, 2));
        p.setBrush(ring);
        p.drawEllipse(knob, 6.5, 6.5);
        p.setPen(QPen(ring, 1));
        p.setBrush(col);
        p.drawRoundedRect(QRectF(box.right() - 6, box.bottom() - 6, 12, 12), 2, 2);
        if (h.shape) {
            p.drawRoundedRect(QRectF(box.center().x() - 6, box.bottom() - 4, 12, 8), 2, 2);
            p.drawRoundedRect(QRectF(box.right() - 4, box.center().y() - 6, 8, 12), 2, 2);
        }
    }
    p.restore();
}

void CoverStage::mousePressEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    setFocus();
    const QPointF pt = toCover(e->position());
    m_changed = false;
    const Mode hd = handleAt(pt);
    if (hd != None) {
        QuickCover::Layer* l = current();
        m_mode = hd;
        m_orig = *l;
        m_start = pt;
        const QPointF p = QuickCover::pivot(*l);
        m_a0 = qRadiansToDegrees(std::atan2(pt.y() - p.y(), pt.x() - p.x()));
        m_d0 = qMax(1.0, std::hypot(pt.x() - p.x(), pt.y() - p.y()));
        return;
    }
    const QStringList under = hits(pt);
    if (under.isEmpty()) {
        if (!m_sel.isEmpty()) { m_sel.clear(); update(); emit selectionChanged(); }
        return;
    }
    // Clicou de novo em cima do escolhido: segura ele (pra arrastar). Se
    // soltar sem arrastar e houver outro elemento ali, passa pro próximo
    // da pilha (ver mouseReleaseEvent).
    m_cycle.clear();
    if (under.contains(m_sel)) {
        if (under.size() > 1) m_cycle = under;
    } else {
        m_sel = under.first();
        update();
        emit selectionChanged();
    }
    QuickCover::Layer* l = current();
    if (!l || l->locked) return;
    m_mode = Move;
    m_orig = *l;
    m_start = pt;
    setCursor(Qt::ClosedHandCursor);
}

void CoverStage::mouseMoveEvent(QMouseEvent* e)
{
    const QPointF pt = toCover(e->position());
    if (m_mode == None) {
        const Mode hd = handleAt(pt);
        if (hd == Rotate) setCursor(Qt::CrossCursor);
        else if (hd == Size) setCursor(Qt::SizeFDiagCursor);
        else if (hd == SizeX) setCursor(Qt::SizeHorCursor);
        else if (hd == SizeY) setCursor(Qt::SizeVerCursor);
        else {
            const QString id = hit(pt);
            const QuickCover::Layer* l = id.isEmpty() ? nullptr : m_spec->find(id);
            setCursor(l && !l->locked ? Qt::OpenHandCursor : Qt::ArrowCursor);
        }
        return;
    }
    QuickCover::Layer* l = current();
    if (!l) { m_mode = None; return; }
    const QuickCover::Layer& o = m_orig;
    m_guideX = m_guideY = false;
    if (m_mode == Move) {
        qreal nx = o.x + (pt.x() - m_start.x()) / kW, ny = o.y + (pt.y() - m_start.y()) / kH;
        QuickCover::Layer probe = *l;
        probe.x = nx;
        probe.y = ny;
        const QRectF b = QuickCover::layerBox(probe, m_title, m_author);
        const qreal cx = b.center().x() / kW, cy = b.center().y() / kH;
        if (!(e->modifiers() & Qt::AltModifier)) {
            if (qAbs(cx - 0.5) < 0.012) { nx += 0.5 - cx; m_guideX = true; }
            if (qAbs(cy - 0.5) < 0.012) { ny += 0.5 - cy; m_guideY = true; }
        }
        l->x = qBound(-0.2, nx, 1.2);
        l->y = qBound(-0.2, ny, 1.2);
        if (l->isText()) { l->x = qBound(0.0, l->x, 1.0); l->y = qBound(0.0, l->y, 1.0); }
    } else if (m_mode == Rotate) {
        const QPointF p = QuickCover::pivot(*l);
        qreal a = qRadiansToDegrees(std::atan2(pt.y() - p.y(), pt.x() - p.x())) - m_a0 + o.angle;
        a = std::fmod(a + 540.0, 360.0) - 180.0;
        if (e->modifiers() & Qt::ShiftModifier) a = qRound(a / 15.0) * 15.0;
        else for (qreal s : { -180.0, -90.0, 0.0, 90.0, 180.0 }) if (qAbs(a - s) < 4) a = s;
        l->angle = qRound(a);
    } else {
        const QPointF p = QuickCover::pivot(*l);
        const qreal f = qMax(0.1, std::hypot(pt.x() - p.x(), pt.y() - p.y()) / m_d0);
        if (l->isText()) {
            l->fontSize = qBound(8, qRound(o.fontSize * f), 400);
        } else if (l->isImage()) {
            l->width = qBound(0.04, o.width * f, 1.5);
        } else if (l->isRing()) {
            l->width = qBound(0.1, o.width * f, 1.6);
        } else {
            const QPointF local = rotateAround(pt, p, -l->angle) - p;
            const qreal lx = qAbs(local.x()), ly = qAbs(local.y());
            if (m_mode != SizeY) l->width = qBound(0.02, lx * 2 / kW, 1.2);
            if (m_mode != SizeX && l->shape != QLatin1String("line")) l->height = qBound(0.002, ly * 2 / kH, 1.2);
            if (m_mode == Size && (e->modifiers() & Qt::ShiftModifier) && o.width > 0)
                l->height = o.height * (l->width / o.width);
        }
    }
    m_changed = true;
    refresh();
    emit edited();
}

void CoverStage::mouseReleaseEvent(QMouseEvent*)
{
    if (!m_changed && m_cycle.size() > 1) {
        // um clique sem arrastar no escolhido, com mais coisas embaixo: o próximo
        const int i = m_cycle.indexOf(m_sel);
        m_sel = m_cycle.at((i + 1) % m_cycle.size());
        m_cycle.clear();
        m_mode = None;
        m_guideX = m_guideY = false;
        update();
        emit selectionChanged();
        return;
    }
    m_cycle.clear();
    if (m_mode == None) return;
    m_mode = None;
    m_guideX = m_guideY = false;
    setCursor(Qt::OpenHandCursor);
    update();
    if (m_changed) emit committed();
    m_changed = false;
}

void CoverStage::mouseDoubleClickEvent(QMouseEvent* e)
{
    // dois cliques escrevem: vale o texto sob o ponto, mesmo com um fio em cima
    QString id;
    for (const QString& c : hits(toCover(e->position())))
        if (const QuickCover::Layer* t = m_spec->find(c); t && t->isText()) { id = c; break; }
    m_cycle.clear();
    const QuickCover::Layer* l = id.isEmpty() ? nullptr : m_spec->find(id);
    if (l && l->isText()) {
        if (id != m_sel) { m_sel = id; update(); emit selectionChanged(); }
        emit textEditRequested();
    }
}
