#include "MesaDesk.h"

#include "CardItem.h"
#include "Theme.h"

#include <QContextMenuEvent>
#include <QCursor>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>

// ═════════════════════════════ O tampo ══════════════════════════════════════

namespace {

bool themeIsLight() { return QColor(Theme::appBackground()).lightness() > 150; }

QColor mixed(const QColor& a, const QColor& b, qreal t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t),
                            float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t));
}

quint32 hash2(int x, int y, quint32 seed)
{
    quint32 h = seed ^ (quint32(x) * 374761393u) ^ (quint32(y) * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// Ruído suave que se repete sem emenda a cada (px, py) células.
struct Noise {
    quint32 seed;
    float at(float x, float y, int px, int py) const
    {
        const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        const float fx = x - x0, fy = y - y0;
        const float u = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
        const float v = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
        auto g = [&](int cx, int cy, float dx, float dy) {
            const int wx = ((cx % px) + px) % px, wy = ((cy % py) + py) % py;
            const quint32 h = hash2(wx, wy, seed);
            const float a = float(h & 0xffff) / 65536.f * 6.2831853f;
            return std::cos(a) * dx + std::sin(a) * dy;
        };
        const float a = g(x0, y0, fx, fy), b = g(x0 + 1, y0, fx - 1, fy);
        const float c = g(x0, y0 + 1, fx, fy - 1), d = g(x0 + 1, y0 + 1, fx - 1, fy - 1);
        return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
    }
};

// O tampo foi desenhado no mockup com o ruído do SVG, que mistura a luz em
// espaço linear: a conta aqui é a mesma, pra sair a mesma cor.
int toSrgb(float v)
{
    v = qBound(0.f, v, 1.f);
    const float s = v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.f / 2.4f) - 0.055f;
    return qBound(0, int(s * 255.f + 0.5f), 255);
}

// Veio da madeira: 900 × 560, emenda nos dois sentidos.
const QImage& woodGrain(bool light)
{
    static std::array<QImage, 2> cache;
    QImage& img = cache[light ? 1 : 0];
    if (!img.isNull()) return img;
    constexpr int W = 900, H = 560;
    img = QImage(W, H, QImage::Format_RGB32);
    std::array<int, 1024> lut;
    for (int i = 0; i < 1024; ++i) lut[i] = toSrgb(i / 1023.f);
    auto s = [&lut](float v) { return lut[qBound(0, int(v * 1023.f), 1023)]; };
    const Noise n1{ 7u }, n2{ 7919u };
    for (int y = 0; y < H; ++y) {
        auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < W; ++x) {
            float a = 0, b = 0, amp = 1.f;
            int cx = 5, cy = 90;
            for (int o = 0; o < 4; ++o) {
                const float sx = float(x) / W * cx, sy = float(y) / H * cy;
                a += n1.at(sx, sy, cx, cy) * amp;
                if (o < 2) b += n2.at(sx, sy, cx, cy) * amp;
                amp *= 0.5f; cx *= 2; cy *= 2;
            }
            const float r = a * 0.5f + 0.5f, g = b * 0.5f + 0.5f;
            line[x] = light ? qRgb(s(0.50f * r + 0.10f * g + 0.44f), s(0.42f * r + 0.10f * g + 0.28f), s(0.34f * r + 0.08f * g + 0.13f))
                            : qRgb(s(0.42f * r + 0.10f * g + 0.12f), s(0.26f * r + 0.07f * g + 0.06f), s(0.16f * r + 0.05f * g + 0.03f));
        }
    }
    return img;
}

// Grão do couro: pontinhos irregulares, quase invisíveis.
const QPixmap& leatherGrain()
{
    static QPixmap pm;
    if (!pm.isNull()) return pm;
    constexpr int S = 256;
    QImage img(S, S, QImage::Format_ARGB32_Premultiplied);
    const Noise n{ 41u };
    for (int y = 0; y < S; ++y) {
        auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < S; ++x) {
            const float v = n.at(x / 256.f * 72, y / 256.f * 72, 72, 72)
                          + 0.6f * n.at(x / 256.f * 128, y / 256.f * 128, 128, 128);
            const int a = qBound(0, int(std::fabs(v) * 74.f), 40);
            line[x] = v > 0 ? qPremultiply(qRgba(0, 0, 0, a)) : qPremultiply(qRgba(255, 255, 235, a / 3));
        }
    }
    pm = QPixmap::fromImage(img);
    return pm;
}

void paintWood(QPainter* p, const QRectF& r, bool light, qreal k)
{
    p->save();
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    QBrush b(woodGrain(light));
    if (!qFuzzyCompare(k, 1.0)) b.setTransform(QTransform::fromScale(k, k));
    p->fillRect(r, b);
    // tábuas
    const qreal step = 141.0 * k;
    for (qreal y = r.top() + step; y < r.bottom(); y += step) {
        p->fillRect(QRectF(r.left(), y - 2 * k, r.width(), 2 * k), light ? QColor(70, 35, 5, 92) : QColor(0, 0, 0, 107));
        p->fillRect(QRectF(r.left(), y, r.width(), k), light ? QColor(255, 240, 210, 77) : QColor(255, 220, 180, 18));
    }
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    if (light) { g.setColorAt(0, QColor(255, 240, 215, 87)); g.setColorAt(1, QColor(90, 50, 10, 26)); }
    else       { g.setColorAt(0, QColor(255, 220, 170, 26)); g.setColorAt(1, QColor(0, 0, 0, 72)); }
    p->fillRect(r, g);
    p->restore();
}

void paintLeather(QPainter* p, const QRectF& r, bool light, qreal k)
{
    p->save();
    p->fillRect(r, light ? QColor(0x42, 0x69, 0x5a) : QColor(0x20, 0x34, 0x2b));
    QBrush b(leatherGrain());
    if (k < 1.0) b.setTransform(QTransform::fromScale(k, k));
    p->fillRect(r, b);
    QRadialGradient g(QPointF(r.left() + r.width() * 0.4, r.top() + r.height() * 0.1), r.width() * 0.65);
    g.setColorAt(0, QColor(255, 255, 235, 26));
    g.setColorAt(1, QColor(255, 255, 235, 0));
    p->fillRect(r, g);
    p->restore();
}

void paintThemed(QPainter* p, const QRectF& r, qreal k)
{
    const QColor app(Theme::appBackground());
    const bool light = themeIsLight();
    const QColor base = light ? mixed(app, QColor(Qt::black), 0.06) : mixed(app, QColor(Qt::white), 0.045);
    p->save();
    p->fillRect(r, base);
    // trama fininha na diagonal
    p->setClipRect(r);
    p->setRenderHint(QPainter::Antialiasing);
    QPen pen(light ? QColor(0, 0, 0, 13) : QColor(255, 255, 255, 10), qMax(0.6, k));
    p->setPen(pen);
    const qreal step = 9.9 * qMax(0.5, k);
    for (qreal x = r.left() - r.height(); x < r.right(); x += step)
        p->drawLine(QPointF(x, r.bottom()), QPointF(x + r.height(), r.top()));
    QColor ac(Theme::accentDefault());
    QRadialGradient g(QPointF(r.left() + r.width() * 0.35, r.top()), r.width() * 0.63);
    ac.setAlpha(18);
    g.setColorAt(0, ac);
    ac.setAlpha(0);
    g.setColorAt(1, ac);
    p->fillRect(r, g);
    p->restore();
}

QFont deskFont(qreal px, int weight = QFont::Normal)
{
    QFont f(QStringLiteral("Segoe UI"));
    f.setPixelSize(qMax(1, qRound(px)));
    f.setWeight(QFont::Weight(weight));
    f.setStyleStrategy(QFont::StyleStrategy(QFont::PreferAntialias | QFont::NoSubpixelAntialias));
    return f;
}

} // namespace

namespace MesaSurface {

bool isOwn(const QString& style)
{
    return style == QStringLiteral("wood") || style == QStringLiteral("theme") || style == QStringLiteral("leather");
}

bool isLight(const QString& style, const QColor& color)
{
    if (style == QStringLiteral("wood") || style == QStringLiteral("leather")) return false;
    if (style == QStringLiteral("cork")) return false;
    if (style == QStringLiteral("whiteboard")) return true;
    if (style == QStringLiteral("theme") || !color.isValid()) return themeIsLight();
    return color.lightness() > 150;
}

QPixmap render(const QString& style, const QSize& size, qreal dpr)
{
    QPixmap pm(QSize(qRound(size.width() * dpr), qRound(size.height() * dpr)));
    pm.setDevicePixelRatio(dpr);
    const QRectF r(QPointF(0, 0), QSizeF(size));
    QPainter p(&pm);
    if (style == QStringLiteral("leather")) {
        paintLeather(&p, r, themeIsLight(), 1.0);
        // filete dourado duplo, como numa pasta de escritório
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::NoBrush);
        const QRectF f(12.5, -20.5, r.width() - 25, r.height() - 60 + 20 - 10 + 0.0);
        p.setPen(QPen(QColor(212, 176, 106, 128), 1));
        p.drawRoundedRect(f, 3, 3);
        p.setPen(QPen(QColor(212, 176, 106, 56), 1));
        p.drawRoundedRect(f.adjusted(4, 4, -4, -4), 2, 2);
    } else if (style == QStringLiteral("theme")) {
        paintThemed(&p, r, 1.0);
    } else {
        paintWood(&p, r, themeIsLight(), 1.0);
        // marca de caneca: a mesa já foi usada
        const qreal cx = r.width() * 0.42 + 56, cy = (r.height() - 60) * 0.47 + 56;
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(cx, cy);
        p.scale(1.12, 1.12);
        p.setBrush(Qt::NoBrush);
        const QColor stain(0x1d, 0x0f, 0x05);
        auto ink = [&stain](int a) { QColor c = stain; c.setAlpha(a); return c; };
        p.setPen(QPen(ink(51), 4));
        p.drawEllipse(QPointF(0, 0), 40, 40);
        p.setPen(QPen(ink(51), 1.5));
        p.drawEllipse(QPointF(1, 1), 37, 37);
        p.setPen(QPen(ink(33), 7, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(QRectF(-38, -38, 76, 76), 90 * 16, 80 * 16);
    }
    p.end();
    return pm;
}

QPixmap preview(const QString& style, const QSize& size, qreal dpr)
{
    QPixmap pm(QSize(qRound(size.width() * dpr), qRound(size.height() * dpr)));
    pm.setDevicePixelRatio(dpr);
    const QRectF r(QPointF(0, 0), QSizeF(size));
    QPainter p(&pm);
    if (style == QStringLiteral("leather")) {
        paintLeather(&p, r, themeIsLight(), 0.8);
        p.setPen(QPen(QColor(212, 176, 106, 150), 0.8));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r.adjusted(4, 4, -4, -4));
    } else if (style == QStringLiteral("theme")) {
        paintThemed(&p, r, 0.7);
    } else {
        paintWood(&p, r, themeIsLight(), 0.14);
    }
    return pm;
}

} // namespace MesaSurface

MesaScene::MesaScene(QObject* parent)
    : LousaScene(parent)
{
    setDeskMode(true);
    setSceneRect(0, 0, 1000, 600);
}

void MesaScene::setSurface(const QString& style, const QColor& color)
{
    m_surface = style;
    m_color = color;
    if (!MesaSurface::isOwn(style)) {
        setBoardStyle(style);
        setCanvasColor(color);
    }
    invalidateSurface();
}

void MesaScene::setDeskSize(const QSize& size, qreal dpr)
{
    if (size == m_size && qFuzzyCompare(dpr, m_dpr)) return;
    m_size = size;
    m_dpr = dpr;
    // O tampo não tem borda: a cena é grande e a vista mostra o pedaço de agora.
    setSceneRect(QRectF(-200000, -200000, 400000, 400000));
    invalidateSurface();
}

void MesaScene::setOrigin(const QPointF& origin)
{
    if (origin == m_origin) return;
    m_origin = origin;
    update();
}

void MesaScene::setPanelShadow(const QRectF& panel)
{
    if (panel == m_panel) return;
    m_panel = panel;
    update();
}

void MesaScene::invalidateSurface()
{
    m_tile = QPixmap();
    update();
}

void MesaScene::drawBackground(QPainter* painter, const QRectF& rect)
{
    if (MesaSurface::isOwn(m_surface)) {
        if (m_tile.isNull() && !m_size.isEmpty()) m_tile = MesaSurface::render(m_surface, m_size, m_dpr);
        if (!m_tile.isNull())
            painter->drawPixmap(rect, m_tile, QRectF((rect.topLeft() - m_origin) * m_dpr, rect.size() * m_dpr));
    } else {
        LousaScene::drawBackground(painter, rect);
    }
    // Daqui pra baixo, tudo preso à janela e não ao tampo.
    painter->save();
    painter->translate(m_origin);
    const QRectF rect0 = rect.translated(-m_origin);
    // A sombra da parede de cima, onde a mesa entra por baixo da moldura da janela.
    if (rect0.top() < 22) {
        QLinearGradient g(0, 0, 0, 22);
        g.setColorAt(0, QColor(0, 0, 0, 80));
        g.setColorAt(1, QColor(0, 0, 0, 0));
        painter->fillRect(QRectF(rect0.left(), 0, rect0.width(), 22), g);
    }
    if (!m_panel.isEmpty() && rect0.intersects(m_panel.adjusted(-24, -18, 24, 30))) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        for (int i = 10; i >= 1; --i) {
            painter->setBrush(QColor(0, 0, 0, 7));
            const qreal d = i * 1.8;
            painter->drawRoundedRect(m_panel.adjusted(-d, -d, d, d).translated(0, 6), 8 + d, 8 + d);
        }
        painter->restore();
    }
    painter->restore();
}

// ═════════════════════════════ Pino e etiqueta ══════════════════════════════

MesaGoldPin::MesaGoldPin(CardItem* card)
    : QGraphicsItem(card)
{
    setAcceptedMouseButtons(Qt::NoButton);
    setZValue(50);
    follow();
}

void MesaGoldPin::follow()
{
    if (auto* card = static_cast<CardItem*>(parentItem()))
        setPos(card->cardData().width - 25.0, -6.0);
}

void MesaGoldPin::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0, 0, 0, 70));
    p->drawEllipse(QPointF(8.5, 10.5), 7.5, 7.0);
    QRadialGradient g(QPointF(5.4, 4.6), 11.0);
    g.setColorAt(0.0, QColor(0xff, 0xf6, 0xd2));
    g.setColorAt(0.28, QColor(0xe3, 0xbf, 0x4e));
    g.setColorAt(0.75, QColor(0xc9, 0xa2, 0x27));
    g.setColorAt(1.0, QColor(0x7d, 0x60, 0x10));
    p->setBrush(g);
    p->drawEllipse(QPointF(7.5, 7.5), 7.5, 7.5);
    p->setBrush(QColor(255, 255, 255, 190));
    p->drawEllipse(QPointF(5.2, 4.6), 1.9, 1.5);
}

MesaOriginTag::MesaOriginTag(const QString& label, CardItem* card)
    : QGraphicsObject(card), m_card(card), m_label(label)
{
    setAcceptHoverEvents(true);
    setCursor(Qt::PointingHandCursor);
    setZValue(-1);   // sai de baixo do papel
    follow();
}

void MesaOriginTag::follow()
{
    const CanvasCard d = m_card->cardData();
    prepareGeometryChange();
    const QFontMetricsF fm(deskFont(11.5, QFont::DemiBold));
    m_w = qMin(qMax(64.0, d.width - 20.0), fm.horizontalAdvance(m_label) + 30.0);
    const bool centered = d.shape == QStringLiteral("round") || d.shape == QStringLiteral("dymo");
    setPos(centered ? (d.width - m_w) / 2.0 : 10.0, d.height - 3.0);
    update();
}

QRectF MesaOriginTag::boundingRect() const { return QRectF(-2, 0, m_w + 4, 27); }

void MesaOriginTag::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    p->setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.moveTo(0, 0);
    path.lineTo(m_w, 0);
    path.lineTo(m_w, 18);
    path.quadTo(m_w, 23, m_w - 5, 23);
    path.lineTo(5, 23);
    path.quadTo(0, 23, 0, 18);
    path.closeSubpath();
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0, 0, 0, 60));
    p->drawPath(path.translated(0, 2));
    const QColor paper = m_card->cardData().color;
    const QColor bg = mixed(paper, QColor(0x18, 0x14, 0x10), m_hover ? 0.52 : 0.62);
    p->setBrush(bg);
    p->drawPath(path);
    // sombra do papel em cima da etiqueta
    QLinearGradient g(0, 3, 0, 9);
    g.setColorAt(0, QColor(0, 0, 0, 90));
    g.setColorAt(1, QColor(0, 0, 0, 0));
    p->fillRect(QRectF(0, 3, m_w, 6), g);
    const QColor ink(255, 255, 255, 235);
    p->setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawLine(QPointF(9, 17), QPointF(16, 10));
    p->drawPolyline(QPolygonF() << QPointF(10.5, 10) << QPointF(16, 10) << QPointF(16, 15.5));
    const QFont f = deskFont(11.5, QFont::DemiBold);
    p->setFont(f);
    p->drawText(QRectF(21, 4, m_w - 27, 18), Qt::AlignVCenter | Qt::AlignLeft,
                QFontMetricsF(f).elidedText(m_label, Qt::ElideRight, m_w - 27));
}

void MesaOriginTag::mousePressEvent(QGraphicsSceneMouseEvent* e) { e->accept(); }

void MesaOriginTag::mouseReleaseEvent(QGraphicsSceneMouseEvent* e)
{
    if (boundingRect().contains(e->pos())) emit clicked();
    e->accept();
}

void MesaOriginTag::hoverEnterEvent(QGraphicsSceneHoverEvent*) { m_hover = true; update(); }
void MesaOriginTag::hoverLeaveEvent(QGraphicsSceneHoverEvent*) { m_hover = false; update(); }

// ═════════════════════════════ A vista ══════════════════════════════════════

MesaView::MesaView(MesaScene* scene, QWidget* parent)
    : QGraphicsView(scene, parent), m_scene(scene)
{
    setObjectName(QStringLiteral("mesaView"));
    setFrameShape(QFrame::NoFrame);
    setStyleSheet(QStringLiteral("QGraphicsView#mesaView { border: none; background: transparent; }"));
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(false);   // quem recebe imagem arrastada é o MesaPanel
}

CardItem* MesaView::cardAt(const QPoint& viewPos) const
{
    for (QGraphicsItem* it = itemAt(viewPos); it; it = it->parentItem())
        if (auto* card = dynamic_cast<CardItem*>(it)) return card;
    return nullptr;
}

bool MesaView::isTyping() const
{
    for (CardItem* c : m_scene->cardItems())
        if (c->isTyping()) return true;
    return false;
}

void MesaView::raiseCard(CardItem* card)
{
    if (!card) return;
    for (CardItem* c : m_scene->cardItems()) m_topZ = qMax(m_topZ, c->zValue());
    if (card->zValue() < m_topZ || m_scene->cardItems().size() > 1) {
        m_topZ += 0.001;
        // O adesivo guarda a camada nos dados (e volta pra ela quando muda): grava junto.
        if (card->isSticker()) card->setStickerZ(m_topZ);
        else card->setZValue(m_topZ);
    }
}

void MesaView::mousePressEvent(QMouseEvent* e)
{
    // Botão do meio anda pelo tampo em qualquer ponto, até em cima de nota.
    if (e->button() == Qt::MiddleButton && !m_held) {
        m_panning = true;
        m_panMoved = false;
        m_panLast = e->position().toPoint();
        viewport()->setCursor(Qt::ClosedHandCursor);
        e->accept();
        return;
    }
    if (e->button() != Qt::LeftButton) { e->accept(); return; }
    m_native = false;
    QGraphicsItem* hit = itemAt(e->position().toPoint());
    if (dynamic_cast<MesaOriginTag*>(hit)) { QGraphicsView::mousePressEvent(e); return; }
    CardItem* card = cardAt(e->position().toPoint());
    const bool multi = e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier);
    if (!card) {
        if (!multi) {
            m_scene->clearCardSelection();
            m_scene->setFocusItem(nullptr);
        }
        // Vazio: segurou e arrastou, anda pelo tampo.
        m_panning = true;
        m_panMoved = false;
        m_panLast = e->position().toPoint();
        setFocus(Qt::MouseFocusReason);
        e->accept();
        return;
    }
    const QPointF local = card->mapFromScene(mapToScene(e->position().toPoint()));
    // Shift ou Ctrl: só marca e desmarca, pra levar várias de uma vez (13/12).
    if (multi && !card->onSpinKnob(local)) {
        m_scene->setFocusItem(nullptr);
        m_scene->toggleCardSelection(card);
        setFocus(Qt::MouseFocusReason);
        e->accept();
        return;
    }
    raiseCard(card);
    // Adesivo e texto solto são da Lousa: as alças (girar, tamanho) e o arrasto
    // são do próprio card, que também leva junto as outras escolhidas.
    // A bolinha de girar da foto também é dela.
    const QString ty = card->cardData().type;
    if (card->isSticker() || ty == QStringLiteral("text") || ty == QStringLiteral("symbol") || card->onSpinKnob(local)) {
        if (QGraphicsItem* fi = m_scene->focusItem())
            if (fi->topLevelItem() != card) m_scene->setFocusItem(nullptr);
        m_native = true;
        QGraphicsView::mousePressEvent(e);
        return;
    }
    // Alça de tamanho, ou o cursor de quem já está escrevendo: é do próprio card.
    const QGraphicsItem* pen = m_scene->focusItem();
    const bool typingHere = pen && pen->parentItem() == card
        && pen->contains(pen->mapFromScene(mapToScene(e->position().toPoint())));
    if (card->onResizeZone(local) || typingHere) { m_native = true; QGraphicsView::mousePressEvent(e); return; }
    if (QGraphicsItem* fi = m_scene->focusItem())
        if (fi->topLevelItem() != card) m_scene->setFocusItem(nullptr);
    // Clicou numa das escolhidas: o grupo fica, pra andar junto.
    if (!(card->isCardSelected() && m_scene->selectedCardItems().size() > 1))
        m_scene->selectOnlyCard(card);
    m_held = card;
    m_moving = false;
    m_pressPos = e->position().toPoint();
    m_pressOrigin = card->pos();
    m_group.clear();
    for (CardItem* c : m_scene->selectedCardItems())
        if (c != card) m_group.append({ QPointer<CardItem>(c), c->pos() });
    setFocus(Qt::MouseFocusReason);
    e->accept();
}

void MesaView::mouseMoveEvent(QMouseEvent* e)
{
    if (m_panning) {
        const QPoint p = e->position().toPoint();
        if (!m_panMoved) {
            if ((p - m_panLast).manhattanLength() < 4) { e->accept(); return; }
            m_panMoved = true;
            viewport()->setCursor(Qt::ClosedHandCursor);
        }
        emit panRequested(QPointF(m_panLast - p));
        m_panLast = p;
        e->accept();
        return;
    }
    if (!m_held) { QGraphicsView::mouseMoveEvent(e); return; }
    const QPoint d = e->position().toPoint() - m_pressPos;
    if (!m_moving) {
        if (d.manhattanLength() < 5) return;
        m_moving = true;
        m_scene->setFocusItem(nullptr);
        m_held->setScale(1.03);   // a nota sai do tampo enquanto está na mão
        viewport()->setCursor(Qt::ClosedHandCursor);
        emit dragStarted();
    }
    m_held->setPos(m_pressOrigin + QPointF(d));
    for (const auto& g : std::as_const(m_group))
        if (g.first) g.first->setPos(g.second + QPointF(d));
    e->accept();
}

void MesaView::mouseReleaseEvent(QMouseEvent* e)
{
    if (m_panning) {
        if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton) {
            m_panning = false;
            viewport()->unsetCursor();
        }
        e->accept();
        return;
    }
    if (!m_held) { QGraphicsView::mouseReleaseEvent(e); return; }
    QPointer<CardItem> card = m_held;
    m_held = nullptr;
    const bool group = !m_group.isEmpty();
    m_group.clear();
    if (m_moving) {
        m_moving = false;
        card->setScale(1.0);
        viewport()->unsetCursor();
        emit cardDropped(card);
        return;
    }
    if (group) m_scene->selectOnlyCard(card);   // clique sem arrastar: fica só esta
    const QPointF local = card->mapFromScene(mapToScene(e->position().toPoint()));
    if (card->isPrint()) {
        if (local.y() >= card->cardData().height - CardItem::kCaptionH) card->beginCaptionEdit();
    } else if (card->bodyRect().contains(local)) {
        card->focusBody(&local);
    } else {
        card->beginTitleEdit();
    }
    e->accept();
}

void MesaView::mouseDoubleClickEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    CardItem* card = cardAt(e->position().toPoint());
    if (!card) { emit createRequested(mapToScene(e->position().toPoint())); e->accept(); return; }
    const QPointF local = card->mapFromScene(mapToScene(e->position().toPoint()));
    if (card->isPrint() && !card->isTyping() && !card->onSpinKnob(local)) { emit photoOpenRequested(card); e->accept(); return; }
    QGraphicsView::mouseDoubleClickEvent(e);   // seleciona a palavra; texto solto começa a escrever
}

void MesaView::contextMenuEvent(QContextMenuEvent* e)
{
    CardItem* card = cardAt(e->pos());
    if (!card) { e->accept(); return; }
    m_scene->selectOnlyCard(card);
    emit menuRequested(card, e->globalPos());
    e->accept();
}

void MesaView::wheelEvent(QWheelEvent* e)
{
    if (CardItem* card = cardAt(e->position().toPoint())) {
        card->wheelScroll(e->angleDelta().y());
    } else {
        // Fora das notas a rodinha anda pelo tampo: pra baixo e pra cima, e com
        // Shift (ou o touchpad de lado) pros lados.
        QPointF d = !e->pixelDelta().isNull() ? QPointF(e->pixelDelta()) : QPointF(e->angleDelta()) * (60.0 / 120.0);
        if ((e->modifiers() & Qt::ShiftModifier) && qFuzzyIsNull(d.x())) d = QPointF(d.y(), 0);
        if (!d.isNull()) emit panRequested(-d);
    }
    e->accept();   // sobra de rolagem não vaza pra folha que está embaixo
}

bool MesaView::event(QEvent* e)
{
    // A Mesa mora dentro da janela principal: sem isto, o Ctrl+Z ou o Ctrl+B
    // apertado aqui ia pro texto do livro, que está embaixo.
    if (e->type() == QEvent::ShortcutOverride) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Escape || k->key() == Qt::Key_Delete || k->matches(QKeySequence::Undo)
            || k->matches(QKeySequence::Redo) || k->matches(QKeySequence::Paste)
            || k->matches(QKeySequence::Copy) || k->matches(QKeySequence::Cut)
            || k->matches(QKeySequence::SelectAll) || k->matches(QKeySequence::Bold)
            || k->matches(QKeySequence::Italic) || k->matches(QKeySequence::Underline)) {
            e->accept();
            return true;
        }
    }
    return QGraphicsView::event(e);
}

void MesaView::keyPressEvent(QKeyEvent* e)
{
    const bool typing = isTyping();
    if (e->key() == Qt::Key_Escape) {
        if (typing) { m_scene->setFocusItem(nullptr); m_scene->clearCardSelection(); }
        else emit escapePressed();
        e->accept();
        return;
    }
    if (!typing) {
        if (e->key() == Qt::Key_Delete) { emit deleteRequested(); e->accept(); return; }
        if (e->matches(QKeySequence::Undo))  { emit undoRequested();  e->accept(); return; }
        if (e->matches(QKeySequence::Redo))  { emit redoRequested();  e->accept(); return; }
        if (e->matches(QKeySequence::Paste)) { emit pasteRequested(); e->accept(); return; }
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
            const int f = a11yFocus();
            if (f >= 0) { a11yActivate(f); e->accept(); return; }
        }
        const bool next = e->key() == Qt::Key_Right || e->key() == Qt::Key_Down;
        const bool prev = e->key() == Qt::Key_Left || e->key() == Qt::Key_Up;
        if (next || prev) {
            const QList<CardItem*> cards = ordered();
            if (!cards.isEmpty()) {
                const int n = int(cards.size()), f = a11yFocus();
                const int i = f < 0 ? 0 : (f + (next ? 1 : n - 1)) % n;
                m_scene->selectOnlyCard(cards[i]);
                A11y::itemFocused(this, i);
            }
            e->accept();
            return;
        }
        e->ignore();   // Ctrl+S e companhia seguem pra janela
        return;
    }
    QGraphicsView::keyPressEvent(e);
}

// ── Leitor de tela ───────────────────────────────────────────────────────────

QList<CardItem*> MesaView::ordered() const
{
    QList<CardItem*> cards = m_scene->cardItems();
    std::sort(cards.begin(), cards.end(), [](const CardItem* a, const CardItem* b) {
        const int ra = int(a->pos().y() / 90), rb = int(b->pos().y() / 90);
        return ra != rb ? ra < rb : a->pos().x() < b->pos().x();
    });
    return cards;
}

int MesaView::a11yCount() const { return int(m_scene->cardItems().size()); }

QString MesaView::a11yName(int i) const
{
    const auto cards = ordered();
    if (i < 0 || i >= cards.size()) return {};
    const CanvasCard d = cards[i]->cardData();
    if (cards[i]->isPrint())
        return d.description.trimmed().isEmpty() ? tr("Foto sem legenda") : tr("Foto: %1").arg(d.description.trimmed());
    const QString t = (d.title.trimmed() + QLatin1Char(' ') + d.content.trimmed()).simplified();
    return t.isEmpty() ? tr("Nota em branco") : tr("Nota: %1").arg(t.left(200));
}

QRect MesaView::a11yRect(int i) const
{
    const auto cards = ordered();
    if (i < 0 || i >= cards.size()) return {};
    return mapFromScene(cards[i]->sceneBoundingRect()).boundingRect();
}

bool MesaView::a11ySelected(int i) const
{
    const auto cards = ordered();
    return i >= 0 && i < cards.size() && cards[i]->isCardSelected();
}

int MesaView::a11yFocus() const
{
    const auto cards = ordered();
    for (int i = 0; i < cards.size(); ++i)
        if (cards[i]->isCardSelected()) return i;
    return -1;
}

void MesaView::a11yActivate(int i)
{
    const auto cards = ordered();
    if (i < 0 || i >= cards.size()) return;
    m_scene->selectOnlyCard(cards[i]);
    if (cards[i]->isPrint()) emit photoOpenRequested(cards[i]);
    else cards[i]->focusBody();
}
