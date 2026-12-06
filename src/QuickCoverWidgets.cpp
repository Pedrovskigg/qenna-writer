#include "QuickCoverWidgets.h"

#include "ColorPopover.h"
#include "Theme.h"
#include "TimelineTracksTypes.h"

#include <QEnterEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>

using namespace Tracks;

namespace {

constexpr int kCoverW = 240;
constexpr int kCoverH = 360;

// Ícones em SVG com "currentColor", pintados na cor pedida.
QIcon svgIcon(const QString& svg, const QColor& c, int px)
{
    QString s = svg;
    s.replace(QStringLiteral("currentColor"), c.name());
    QSvgRenderer r(s.toUtf8());
    QPixmap pm(QSize(px, px) * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    r.render(&p, QRectF(0, 0, px, px));
    return QIcon(pm);
}

// pincel com faísca: o que aparece na capa com o mouse em cima
const char* kIconBrush = R"(<svg viewBox="0 0 32 32" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 5.5l4 4-10.2 10.2-4-4z"/><path d="M12.3 15.7c-2.6-.3-4.6 1.4-4.9 3.9-.2 1.6-.8 3-2.4 3.9 3.3 1.5 7.6.9 9.3-1.4 1-1.4 1.1-3.3-.1-4.5z" fill="currentColor" fill-opacity=".25"/><path d="M25 17.5v3M23.5 19h3M8 5v3.4M6.3 6.7h3.4"/></svg>)";
// quadro com a seta subindo: uma capa pronta que vem do computador
const char* kIconLoadCover = R"(<svg viewBox="0 0 32 32" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M17 26H8.5A2.5 2.5 0 016 23.5v-15A2.5 2.5 0 018.5 6h15A2.5 2.5 0 0126 8.5V17"/><circle cx="12" cy="12.5" r="2" fill="currentColor" fill-opacity=".25"/><path d="M6 21l6-6 5 5"/><path d="M24 29v-8M20.5 24.5L24 21l3.5 3.5"/></svg>)";

// O corte do hover: da esquerda a 60% da altura até a direita a 40%.
constexpr qreal kSplitLeft = 0.60;
constexpr qreal kSplitRight = 0.40;


} // namespace

// ── bolinha de cor ───────────────────────────────────────────────────────────

ColorWheelButton::ColorWheelButton(QWidget* parent)
    : QAbstractButton(parent), m_color(Qt::white)
{
    setCursor(Qt::PointingHandCursor);
    setFixedSize(28, 28);
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QAbstractButton::clicked, this, [this]() {
        const QColor c = ColorPopover::getColor(m_color, this, m_title);
        if (!c.isValid()) return;
        setColor(c);
        emit colorPicked(c);
    });
}

void ColorWheelButton::setColor(const QColor& c) { m_color = c; update(); }
void ColorWheelButton::setMarked(bool on) { m_marked = on; update(); }

void ColorWheelButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
    const Palette pal = Palette::onPage();
    if (m_marked) {
        p.setPen(QPen(pal.bright, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(rect()).adjusted(0.8, 0.8, -0.8, -0.8));
    }
    QConicalGradient g(r.center(), 90);
    const QColor stops[] = { QColor("#ff4d4d"), QColor("#ff4dc4"), QColor("#b45bff"), QColor("#5b7dff"),
                             QColor("#4dd8e6"), QColor("#5ee06a"), QColor("#f5f04d"), QColor("#ffb84d") };
    for (int i = 0; i < 8; ++i) g.setColorAt(i / 8.0, stops[i]);
    g.setColorAt(1.0, stops[0]);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(r);
    // o miolo com a cor atual, com um aro da cor da página em volta
    const QRectF inner = r.adjusted(5, 5, -5, -5);
    p.setBrush(pal.page);
    p.drawEllipse(inner.adjusted(-2, -2, 2, 2));
    p.setBrush(m_color);
    p.setPen(QPen(QColor(0, 0, 0, 60), 1));
    p.drawEllipse(inner);
    if (underMouse()) {
        p.setPen(QPen(QColor(255, 255, 255, 90), 1));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(r);
    }
}

// ── a capa ───────────────────────────────────────────────────────────────────

QuickCoverCanvas::QuickCoverCanvas(QuickCover::Spec* spec, QWidget* parent)
    : QWidget(parent), m_spec(spec)
{
    setFixedSize(kCoverW, kCoverH);
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
}

void QuickCoverCanvas::setTexts(const QString& title, const QString& author)
{
    m_title = title;
    m_author = author;
    update();
}

int QuickCoverCanvas::zoneAt(const QPointF& p) const
{
    const qreal cut = height() * (kSplitLeft + (kSplitRight - kSplitLeft) * p.x() / width());
    return p.y() < cut ? 0 : 1;
}

void QuickCoverCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const qreal dpr = devicePixelRatioF();
    QImage img;
    const QSize px(qRound(kCoverW * dpr), qRound(kCoverH * dpr));
    if (!m_static.isNull()) {
        // capa de fora: cortada no formato, sem nada por cima
        img = m_static.scaled(px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation).toImage();
        img = img.copy((img.width() - px.width()) / 2, (img.height() - px.height()) / 2, px.width(), px.height());
    } else {
        img = QuickCover::render(*m_spec, px, true, m_title, m_author);
    }
    img.setDevicePixelRatio(dpr);
    // livro: cantos de capa (lombada à esquerda) e a sombra da lombada
    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect()), 5, 5);
    p.setClipPath(clip);
    p.drawImage(QPointF(0, 0), img);
    QLinearGradient spine(0, 0, 7, 0);
    spine.setColorAt(0, QColor(0, 0, 0, 90));
    spine.setColorAt(0.5, QColor(255, 255, 255, 14));
    spine.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(QRectF(0, 0, 7, height()), spine);

    if (!(m_hover || hasFocus())) return;
    // véu cortado na diagonal: em cima o pincel da capa rápida, embaixo
    // carregar uma capa pronta. A metade sob o mouse clareia, a outra recua.
    const qreal w = width(), h = height();
    const QPointF cutL(0, h * kSplitLeft), cutR(w, h * kSplitRight);
    QPainterPath top;
    top.moveTo(0, 0);
    top.lineTo(w, 0);
    top.lineTo(cutR);
    top.lineTo(cutL);
    top.closeSubpath();
    QPainterPath bottom;
    bottom.moveTo(cutL);
    bottom.lineTo(cutR);
    bottom.lineTo(w, h);
    bottom.lineTo(0, h);
    bottom.closeSubpath();
    const int zone = m_hover ? m_zone : 0;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 8, 6, zone == 0 ? 118 : 172));
    p.drawPath(top);
    p.setBrush(QColor(10, 8, 6, zone == 1 ? 118 : 172));
    p.drawPath(bottom);
    // o fio do corte, um pouco mais vivo no meio
    QLinearGradient seam(cutL, cutR);
    seam.setColorAt(0, QColor(255, 255, 255, 30));
    seam.setColorAt(0.5, QColor(255, 255, 255, 170));
    seam.setColorAt(1, QColor(255, 255, 255, 30));
    p.setPen(QPen(QBrush(seam), 1.2));
    p.drawLine(cutL, cutR);

    QFont f = uiFont(10.5, QFont::DemiBold);
    f.setLetterSpacing(QFont::PercentageSpacing, 118);
    p.setFont(f);
    const auto option = [&](const QPointF& c, const char* icon, const QString& label, bool on) {
        p.setOpacity(on ? 1.0 : 0.55);
        p.setPen(QPen(QColor(255, 255, 255, on ? 200 : 150), 1.5));
        p.setBrush(QColor(255, 255, 255, on ? 52 : 22));
        p.drawEllipse(c, 27, 27);
        svgIcon(QString::fromUtf8(icon), Qt::white, 26).paint(&p, QRect(int(c.x()) - 13, int(c.y()) - 13, 26, 26));
        p.setPen(Qt::white);
        p.drawText(QRectF(0, c.y() + 34, w, 20), Qt::AlignHCenter | Qt::AlignTop, label);
    };
    option(QPointF(w / 2.0, h * 0.24), kIconBrush, tr("CAPA RÁPIDA"), zone == 0);
    option(QPointF(w / 2.0, h * 0.70), kIconLoadCover, tr("CARREGAR CAPA"), zone == 1);
    p.setOpacity(1.0);
}

void QuickCoverCanvas::mousePressEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    if (zoneAt(e->position()) == 0) emit editRequested();
    else emit loadRequested();
}

void QuickCoverCanvas::mouseMoveEvent(QMouseEvent* e)
{
    const int zone = zoneAt(e->position());
    if (zone != m_zone) { m_zone = zone; update(); }
}

void QuickCoverCanvas::enterEvent(QEnterEvent* e)
{
    QWidget::enterEvent(e);
    m_hover = true;
    m_zone = zoneAt(e->position());
    update();
}
void QuickCoverCanvas::leaveEvent(QEvent* e) { QWidget::leaveEvent(e); m_hover = false; update(); }

void QuickCoverCanvas::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) {
        emit editRequested();
        return;
    }
    QWidget::keyPressEvent(e);
}
