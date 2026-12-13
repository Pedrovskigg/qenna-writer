#include "MesaPanel.h"

#include "CardItem.h"
#include "ColorPopover.h"
#include "IconUtils.h"
#include "ImageViewerDialog.h"
#include "LousaActionBar.h"
#include "LousaCardIO.h"
#include "LousaExtras.h"
#include "LousaNoteStyle.h"
#include "LousaStickers.h"
#include "MesaDesk.h"
#include "MesaRecentes.h"
#include "PanelMotion.h"
#include "Theme.h"
#include "TopToolbar.h"

#include <QAbstractButton>
#include <QApplication>
#include <QFontDatabase>
#include <QBuffer>
#include <QClipboard>
#include <QCursor>
#include <QDateTime>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsScene>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QSettings>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QUuid>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace {

// A física é a do mockup aprovado (peso médio).
constexpr qreal kFollow    = 0.30;    // quanto a barra alcança o mouse por quadro de 60 Hz
constexpr qreal kStiffness = 250.0;
constexpr qreal kDamping   = 27.0;
constexpr qreal kTug       = 42.0;    // puxão além do fim que solta a trava
constexpr int   kSpare     = 60;      // sobra de tampo embaixo da barra e da borracha
constexpr int   kOver      = 14;      // quanto o tampo entra por baixo da barra
constexpr int   kRecW      = 282;
constexpr int   kRecGap    = 16;
constexpr int   kLip       = 9;       // borda da mesa quando ela desce sem a barra

const char* const kPaper[5] = { "#f5cd6a", "#f39a95", "#6dd3ac", "#b49cf3", "#8fc1ec" };

QColor paper(int i) { return QColor(QLatin1String(kPaper[i])); }

// A cor de cada bloquinho: a pronta ou a que a pessoa escolheu.
QColor padPaper(int i)
{
    const QColor c(QSettings().value(QStringLiteral("mesa/pad%1").arg(i)).toString());
    return c.isValid() ? c : paper(i);
}

QColor barFill()
{
    QColor c = Theme::toColor(Theme::panelBackgroundFor(Theme::PanelKey::TopToolbar));
    if (!c.isValid()) c = Theme::toColor(Theme::panelBackground());
    c.setAlpha(255);
    return c;
}

QColor barLine()
{
    const QColor c = Theme::toColor(Theme::panelBorderColorFor(Theme::PanelKey::TopToolbar));
    return c.isValid() ? c : Theme::toColor(Theme::panelBorder());
}

bool isImageFile(const QString& path)
{
    static const QStringList ext = { QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
        QStringLiteral("bmp"), QStringLiteral("gif"), QStringLiteral("webp") };
    return ext.contains(QFileInfo(path).suffix().toLower());
}

QStringList imageFiles(const QMimeData* md)
{
    QStringList out;
    if (md)
        for (const QUrl& u : md->urls())
            if (u.isLocalFile() && isImageFile(u.toLocalFile())) out << u.toLocalFile();
    return out;
}

// ── Bloquinho de folhas ──────────────────────────────────────────────────────
class PaperPad : public QWidget
{
public:
    PaperPad(const QColor& c, QWidget* parent) : QWidget(parent), color(c)
    {
        setFixedSize(58, 62);
        setCursor(Qt::OpenHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
    }
    QColor color;
    std::function<void()> clicked, recolor;
    std::function<void(const QPoint&, const QPointF&)> dragBegan;
    std::function<void(const QPoint&)> dragMoved, dragEnded;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool up = underMouse() || hasFocus();
        const QRectF r(6, up ? 4 : 6, 46, 42);
        p.setPen(Qt::NoPen);
        for (int i = 6; i >= 1; --i) {   // sombra no tampo
            p.setBrush(QColor(0, 0, 0, 13));
            p.drawRoundedRect(r.adjusted(-i * 0.7, 5, i * 0.7, 5 + i * 1.5), 3, 3);
        }
        static const int shade[5] = { 138, 110, 134, 109, 142 };
        for (int i = 4; i >= 0; --i) {   // as folhas empilhadas
            p.setBrush(i % 2 ? color.darker(shade[1]) : color.darker(shade[i]));
            p.drawRect(r.translated(0, i + 1));
        }
        p.setBrush(color);
        p.drawRect(r);
        if (up) {                        // a ponta levanta
            QPainterPath f;
            f.moveTo(r.right() - 13, r.bottom());
            f.lineTo(r.right(), r.bottom() - 13);
            f.lineTo(r.right(), r.bottom());
            f.closeSubpath();
            p.setBrush(color.darker(150));
            p.drawPath(f);
            QPainterPath t;
            t.moveTo(r.right() - 13, r.bottom());
            t.lineTo(r.right(), r.bottom() - 13);
            t.lineTo(r.right() - 13, r.bottom() - 13);
            t.closeSubpath();
            p.setBrush(color.darker(122));
            p.drawPath(t);
        }
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Theme::toColor(Theme::accentDefault()), 2));
            p.drawRect(r.adjusted(-3, -3, 3, 8));
        }
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_down = true; m_drag = false; m_press = e->position().toPoint();
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (!m_down) return;
        const QPoint g = e->globalPosition().toPoint();
        if (!m_drag && (e->position().toPoint() - m_press).manhattanLength() >= 5) {
            m_drag = true;
            setCursor(Qt::ClosedHandCursor);
            if (dragBegan) dragBegan(g, QPointF(80, 30));
        }
        if (m_drag && dragMoved) dragMoved(g);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (!m_down) return;
        m_down = false;
        setCursor(Qt::OpenHandCursor);
        if (m_drag) { if (dragEnded) dragEnded(e->globalPosition().toPoint()); }
        else if (rect().contains(e->position().toPoint()) && clicked) clicked();
    }
    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) { if (clicked) clicked(); }
        else QWidget::keyPressEvent(e);
    }
    void contextMenuEvent(QContextMenuEvent* e) override { e->accept(); if (recolor) recolor(); }
private:
    bool m_down = false, m_drag = false;
    QPoint m_press;
};

// ── Botão discreto em cima do tampo ──────────────────────────────────────────
class DeskButton : public QAbstractButton
{
public:
    DeskButton(const QString& icon, const QSize& s, bool dashed, QWidget* parent)
        : QAbstractButton(parent), m_icon(icon), m_dashed(dashed)
    {
        setFixedSize(s);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
    }
    void setLightDesk(bool on) { m_light = on; update(); }
    void setLabel(const QString& t)      // vira um botão com nome do lado do ícone
    {
        m_label = t;
        QFont f = font();
        f.setPixelSize(13);
        f.setWeight(QFont::DemiBold);
        setFont(f);
        setFixedWidth(qCeil(QFontMetricsF(f).horizontalAdvance(t)) + 48);
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool hot = underMouse() || hasFocus() || isDown();
        p.setOpacity(hot ? 1.0 : 0.8);
        const QColor ink = m_light ? QColor(0x2a, 0x26, 0x22) : QColor(Qt::white);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        QColor line = ink;
        line.setAlpha(m_dashed ? 120 : 0);
        QPen pen(line, 1.5);
        if (m_dashed) pen.setDashPattern({ 3.0, 2.2 });
        if (hasFocus()) pen = QPen(Theme::toColor(Theme::accentDefault()), 2);
        p.setPen(line.alpha() || hasFocus() ? pen : QPen(Qt::NoPen));
        p.setBrush(m_light ? QColor(255, 255, 255, hot ? 150 : 90) : QColor(0, 0, 0, hot ? 95 : 62));
        p.drawRoundedRect(r, m_dashed ? 4 : 7, m_dashed ? 4 : 7);
        const qreal d = m_dashed ? 20 : 17;
        const qreal dpr = devicePixelRatioF();
        QPixmap pm(QSize(qRound(d * dpr), qRound(d * dpr)));
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter ip(&pm);
        QSvgRenderer(QStringLiteral(":/icons/mesa/%1.svg").arg(m_icon)).render(&ip, QRectF(0, 0, d, d));
        ip.setCompositionMode(QPainter::CompositionMode_SourceIn);
        ip.fillRect(QRectF(0, 0, d, d), ink);
        ip.end();
        if (m_label.isEmpty()) {
            p.drawPixmap(QPointF((width() - d) / 2.0, (height() - d) / 2.0), pm);
        } else {
            p.drawPixmap(QPointF(12, (height() - d) / 2.0), pm);
            p.setPen(ink);
            p.setFont(font());
            p.drawText(QRectF(36, 0, width() - 40, height()), Qt::AlignLeft | Qt::AlignVCenter, m_label);
        }
    }
private:
    QString m_icon, m_label;
    bool m_dashed, m_light = false;
};

// "Solta a imagem aqui"
class DropVeil : public QWidget
{
public:
    explicit DropVeil(QWidget* parent) : QWidget(parent) { setAttribute(Qt::WA_TransparentForMouseEvents); hide(); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Theme::toColor(Theme::accentDefault()), 2, Qt::DashLine));
        p.setBrush(QColor(0, 0, 0, 115));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);
        QFont f = font();
        f.setPixelSize(20);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(rect(), Qt::AlignCenter, MesaPanel::tr("Solta a imagem aqui"));
    }
};

// A beirada do móvel: a espessura do tampo, vista de frente. Na mesa que desce
// sozinha ela é mais alta e tem a cor da barra, porque é onde fica o puxador.
class DeskLip : public QWidget
{
public:
    explicit DeskLip(QWidget* parent) : QWidget(parent) { setAttribute(Qt::WA_TransparentForMouseEvents); }
    bool solid = false;
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        if (solid) p.fillRect(rect(), barFill());
        else p.fillRect(rect(), QColor(0, 0, 0, 88));
        p.fillRect(QRect(0, 0, width(), 1), solid ? QColor(0, 0, 0, 90) : QColor(255, 255, 255, 46));
        p.fillRect(QRect(0, height() - 1, width(), 1), solid ? barLine() : QColor(0, 0, 0, 120));
    }
};

// Sombra da barra em cima da folha, quando ela está descida.
class BarShade : public QWidget
{
public:
    explicit BarShade(QWidget* parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }
    qreal strength = 0;
    bool  edge = false;
    QRect desk;      // pedaço do tampo que sobra dos lados da barra (a sombra dele nasce mais alto)
    QRect bar;       // os dois em coordenadas daqui
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        auto under = [&](const QRect& r, qreal h) {
            if (r.isEmpty()) return;
            const int w = r.width(), fade = edge ? 0 : qMin(40, w / 8);
            auto band = [&](const QRectF& b, qreal k0, qreal k1) {
                const int n = qFuzzyCompare(k0, k1) ? 1 : 9;   // degraus bastam: a sombra é curta e clara
                for (int i = 0; i < n; ++i) {
                    const qreal k = (k0 + (k1 - k0) * (i + 0.5) / n) * strength;
                    QLinearGradient g(0, b.top(), 0, b.bottom());
                    g.setColorAt(0, QColor(0, 0, 0, int(105 * k)));
                    g.setColorAt(0.45, QColor(0, 0, 0, int(36 * k)));
                    g.setColorAt(1, QColor(0, 0, 0, 0));
                    p.fillRect(QRectF(b.left() + b.width() * i / n, b.top(), b.width() / n, h), g);
                }
            };
            const qreal y = r.bottom() + 1;
            if (fade) {
                band(QRectF(r.left(), y, fade, h), 0, 1);
                band(QRectF(r.right() + 1 - fade, y, fade, h), 1, 0);
            }
            band(QRectF(r.left() + fade, y, w - fade * 2, h), 1, 1);
        };
        under(desk, 22);
        under(bar, 26);
    }
};

} // namespace

// ═════════════════════════════ O puxador ════════════════════════════════════

// A curva embaixo da barra: a linha da borda desce e volta, com um risco no
// meio. Só aparece com o mouse na barra (escolha do Pe, depois de dez modelos).
class MesaGrip : public QWidget
{
public:
    static constexpr int W = 132, H = 13;
    explicit MesaGrip(QWidget* parent) : QWidget(parent)
    {
        setFixedSize(W, H);
        setCursor(Qt::OpenHandCursor);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_Hover);
        setToolTip(MesaPanel::tr("Puxar a mesa (F10)"));
        setAccessibleName(MesaPanel::tr("Puxar a mesa"));
        hide();
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(160);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_alpha = v.toReal(); update(); });
        connect(m_anim, &QVariantAnimation::finished, this, [this]() { if (!m_shown) hide(); });
    }
    std::function<void(const QPoint&)> pressed;
    std::function<void()> hoverChanged;
    void setShown(bool on)
    {
        if (on == m_shown) return;
        m_shown = on;
        m_anim->stop();
        if (on) { show(); raise(); }
        if (!PanelMotion::enabled()) { m_alpha = on; setVisible(on); update(); return; }
        m_anim->setStartValue(m_alpha);
        m_anim->setEndValue(on ? 1.0 : 0.0);
        m_anim->start();
    }
    bool shown() const { return m_shown; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setOpacity(m_alpha);
        QPainterPath f;
        f.moveTo(0, 0);
        f.cubicTo(28, 0, 30, 9.5, 50, 9.5);
        f.lineTo(82, 9.5);
        f.cubicTo(102, 9.5, 104, 0, 132, 0);
        f.closeSubpath();
        p.fillPath(f, barFill());
        QPainterPath l;
        l.moveTo(0, 0.5);
        l.cubicTo(28, 0.5, 30, 9.5, 50, 9.5);
        l.lineTo(82, 9.5);
        l.cubicTo(102, 9.5, 104, 0.5, 132, 0.5);
        p.setPen(QPen(barLine(), 1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(l);
        const bool hot = underMouse();
        QColor c = hot ? Theme::toColor(Theme::accentDefault())
                       : Theme::toColor(Theme::hasIconColor() ? Theme::iconColor() : Theme::textMuted());
        p.setPen(QPen(c, hot ? 2.2 : 1.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(55, 4.6), QPointF(77, 4.6));
    }
    void enterEvent(QEnterEvent*) override { update(); if (hoverChanged) hoverChanged(); }
    void leaveEvent(QEvent*) override { update(); if (hoverChanged) hoverChanged(); }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && pressed) pressed(e->globalPosition().toPoint());
        e->accept();
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override { e->accept(); }
private:
    QVariantAnimation* m_anim;
    qreal m_alpha = 0;
    bool  m_shown = false;
};

// ═════════════════════════════ Montagem ═════════════════════════════════════

MesaPanel::MesaPanel(QWidget* window, RecentesFeed* feed)
    : QWidget(window), m_win(window), m_feed(feed)
{
    setObjectName(QStringLiteral("mesaPanel"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);
    hide();

    QSettings st;
    m_style = st.value(QStringLiteral("mesa/surface"), QStringLiteral("wood")).toString();
    m_color = QColor(st.value(QStringLiteral("mesa/color")).toString());

    buildUi();

    m_shade = new BarShade(window);
    m_grip = new MesaGrip(window);
    m_grip->pressed = [this](const QPoint& g) { pullPressed(g, true); };
    m_grip->hoverChanged = [this]() { QTimer::singleShot(140, this, [this]() { updateGrip(); }); };
    m_say = new QLabel(window);
    m_say->setObjectName(QStringLiteral("mesaSay"));
    m_say->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_say->setAlignment(Qt::AlignCenter);
    m_say->hide();

    m_timer = new QTimer(this);
    m_timer->setTimerType(Qt::PreciseTimer);
    m_timer->setInterval(8);
    connect(m_timer, &QTimer::timeout, this, &MesaPanel::tick);

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(450);
    connect(m_saveTimer, &QTimer::timeout, this, &MesaPanel::commit);

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &MesaPanel::applyTheme);
    qApp->installEventFilter(this);
    applyTheme();
}

MesaPanel::~MesaPanel()
{
    commit();
    qApp->removeEventFilter(this);
}

void MesaPanel::setBar(QWidget* holder, TopToolbar* bar)
{
    m_holder = holder;
    m_bar = bar;
    if (m_holder) m_holder->setAcceptDrops(true);   // imagem arrastada pra cima da barra abre a mesa
}

void MesaPanel::buildUi()
{
    m_live = new QWidget(this);
    m_live->hide();   // só aparece com a mesa parada
    m_scene = new MesaScene(this);
    m_view = new MesaView(m_scene, m_live);
    m_view->setAccessibleName(tr("Mesa"));
    m_scene->setSurface(m_style, m_color);
    setFocusProxy(nullptr);

    connect(m_scene, &LousaScene::cardDataChanged, this, &MesaPanel::contentChanged);
    connect(m_scene, &LousaScene::selectionChanged, this, &MesaPanel::refreshActionBar);
    connect(m_scene, &LousaScene::gestureFinished, this, [this]() { contentChanged(); refreshActionBar(); });
    connect(m_scene, &LousaScene::cardDataChanged, this, &MesaPanel::positionActionBar);
    connect(m_view, &MesaView::createRequested, this, [this](const QPointF& at) { createText(at); });
    connect(m_view, &MesaView::dragStarted, this, [this]() { m_dragging = true; m_actions->hide(); });
    connect(m_view, &MesaView::cardDropped, this, [this](CardItem* c) {
        m_dragging = false;
        if (c) keepClearOfRecentes(c);
        contentChanged();
        refreshActionBar();
    });
    connect(m_view, &MesaView::photoOpenRequested, this, [this](CardItem* c) {
        if (c) onAction(QStringLiteral("big"), QCursor::pos());
    });
    connect(m_view, &MesaView::menuRequested, this, &MesaPanel::showCardMenu);
    connect(m_view, &MesaView::pasteRequested, this, &MesaPanel::paste);
    connect(m_view, &MesaView::deleteRequested, this, &MesaPanel::trashSelected);
    connect(m_view, &MesaView::undoRequested, this, &MesaPanel::undo);
    connect(m_view, &MesaView::redoRequested, this, &MesaPanel::redo);
    connect(m_view, &MesaView::escapePressed, this, [this]() {
        if (selectedCard()) m_scene->clearCardSelection();
        else setOpen(false);
    });

    auto* photo = new DeskButton(QStringLiteral("image"), QSize(46, 42), true, m_live);
    photo->setToolTip(tr("Pôr uma imagem na mesa"));
    connect(photo, &QAbstractButton::clicked, this, &MesaPanel::choosePhotos);
    m_photoBtn = photo;
    for (int i = 0; i < 4; ++i) {
        auto* pad = new PaperPad(padPaper(i), m_live);
        pad->setToolTip(tr("Nota nova: clique, ou arraste uma folha. Botão direito troca a cor do bloquinho"));
        pad->recolor = [this, pad, i]() { recolorPad(pad, i); };
        pad->setAccessibleName(tr("Nota nova"));
        pad->clicked = [this, i]() {
            const QSizeF a = area();
            const QPointF at = toDesk(QPointF(120 + QRandomGenerator::global()->bounded(qMax(1, int(a.width() * 0.4))),
                                              a.height() * 0.30 + QRandomGenerator::global()->bounded(70)));
            if (CardItem* n = createNote(padPaper(i), at)) n->beginTitleEdit();
        };
        pad->dragBegan = [this, i](const QPoint& g, const QPointF& grab) { ghostStart(newNote(padPaper(i)), g, grab); };
        pad->dragMoved = [this](const QPoint& g) { ghostMove(g); };
        pad->dragEnded = [this, i](const QPoint& g) {
            QPointF at;
            if (ghostDrop(g, &at))
                if (CardItem* n = createNote(padPaper(i), at)) n->beginTitleEdit();
        };
        m_pads << pad;
    }

    auto* surface = new DeskButton(QStringLiteral("surface"), QSize(30, 30), false, m_live);
    surface->setToolTip(tr("Tampo da mesa"));
    connect(surface, &QAbstractButton::clicked, this, &MesaPanel::showSurfacePicker);
    m_surfaceBtn = surface;
    auto* tips = new DeskButton(QStringLiteral("help"), QSize(30, 30), false, m_live);
    tips->setToolTip(tr("Como usar a Mesa, passo a passo"));
    connect(tips, &QAbstractButton::clicked, this, [this]() { if (tipsRequested) tipsRequested(); });
    m_tipsBtn = tips;
    auto* trash = new DeskButton(QStringLiteral("trash"), QSize(30, 30), false, m_live);
    connect(trash, &QAbstractButton::clicked, this, &MesaPanel::showTrash);
    m_trashBtn = trash;
    // Só aparece com a vista longe do começo do tampo.
    auto* home = new DeskButton(QStringLiteral("home"), QSize(30, 32), false, m_live);
    home->setLabel(tr("Voltar ao começo"));
    home->setToolTip(tr("Volta a vista pro começo da mesa"));
    home->hide();
    connect(home, &QAbstractButton::clicked, this, [this]() { setPan(QPointF(), true); });
    m_homeBtn = home;
    connect(m_view, &MesaView::panRequested, this, &MesaPanel::panBy);

    m_rec = new MesaRecentes(m_feed, m_live);
    m_recOpen = false;   // a mesa chega com a lista recolhida (13/12)
    m_rec->setVisible(m_recOpen);
    connect(m_rec, &MesaRecentes::closeRequested, this, [this]() { setRecentesOpen(false); });
    auto* recBtn = new DeskButton(QStringLiteral("recents"), QSize(90, 32), false, m_live);
    recBtn->setLabel(tr("Recentes"));
    recBtn->setToolTip(tr("Abrir os Recentes"));
    recBtn->setVisible(!m_recOpen);
    connect(recBtn, &QAbstractButton::clicked, this, [this]() { setRecentesOpen(true); });
    m_recBtn = recBtn;
    connect(m_rec, &MesaRecentes::openRequested, this, [this](const RecentItem& it) {
        setOpen(false);
        if (openItem) openItem(it);
    });
    connect(m_rec, &MesaRecentes::dragBegan, this, [this](const RecentItem& it, const QPoint& g) {
        m_ghostItem = it;
        CanvasCard c = newNote(colorForKind(it.kind));
        c.title = MesaRecentes::kindLabel(it.kind);
        c.content = it.text;
        ghostStart(c, g, QPointF(80, 30));
    });
    connect(m_rec, &MesaRecentes::dragMoved, this, &MesaPanel::ghostMove);
    connect(m_rec, &MesaRecentes::dragEnded, this, [this](const QPoint& g) {
        QPointF at;
        if (!ghostDrop(g, &at)) return;
        MesaOrigin o;
        o.kind = m_ghostItem.kind; o.id = m_ghostItem.id; o.docKey = m_ghostItem.docKey;
        o.text = m_ghostItem.text; o.where = m_ghostItem.where;
        createNote(colorForKind(m_ghostItem.kind), at, o, MesaRecentes::kindLabel(m_ghostItem.kind), m_ghostItem.text);
    });

    m_actions = new LousaActionBar(m_live);
    connect(m_actions, &LousaActionBar::triggered, this, &MesaPanel::onAction);

    m_toast = new QWidget(m_live);
    m_toast->setObjectName(QStringLiteral("mesaToast"));
    m_toast->setAttribute(Qt::WA_StyledBackground);
    auto* tl = new QHBoxLayout(m_toast);
    tl->setContentsMargins(14, 8, 14, 8);
    tl->setSpacing(14);
    m_toastText = new QLabel(m_toast);
    m_toastBtn = new QToolButton(m_toast);
    m_toastBtn->setText(tr("Desfazer"));
    m_toastBtn->setCursor(Qt::PointingHandCursor);
    tl->addWidget(m_toastText);
    tl->addWidget(m_toastBtn);
    m_toast->hide();
    connect(m_toastBtn, &QToolButton::clicked, this, [this]() {
        m_toast->hide();
        const auto f = m_toastUndo;
        m_toastUndo = {};
        if (f) f();
    });
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);

    m_ghost = new QLabel(m_live);
    m_ghost->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_ghost->hide();
    m_drop = new DropVeil(m_live);
    m_lip = new DeskLip(this);
    refreshTools();
}

void MesaPanel::applyTheme()
{
    m_scene->invalidateSurface();
    if (!MesaSurface::isOwn(m_style)) m_scene->refreshBoardLook();
    m_rec->applyTheme();
    m_actions->applyTheme();
    const bool light = MesaSurface::isLight(m_style, m_color);
    for (QWidget* w : { m_photoBtn, m_surfaceBtn, m_tipsBtn, m_trashBtn, m_recBtn, m_homeBtn }) static_cast<DeskButton*>(w)->setLightDesk(light);
    m_toast->setStyleSheet(Theme::qss(QStringLiteral(
        "QWidget#mesaToast { background: %1; border: 1px solid %2; border-radius: @radius-panel; }"
        "QLabel { background: transparent; color: %3; font-size: 13px; }"
        "QToolButton { background: transparent; border: none; color: %4; font-size: 13px; font-weight: 600; padding: 2px; }"
        "QToolButton:hover { color: %3; }"
    ).arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textBright(), Theme::accentDefault())));
    updateSay();
    if (m_grip) m_grip->update();
    if (m_moving && m_y > 0.5) { m_moving = false; beginMotion(); }
    update();
}

// ═════════════════════════════ O movimento ══════════════════════════════════

QRect MesaPanel::gripRect() const { return m_grip ? m_grip->geometry() : QRect(); }

bool MesaPanel::soloNow() const
{
    return !m_holder || !m_bar || m_bar->isVertical() || !m_holder->isVisible();
}

QRect MesaPanel::barRect() const
{
    if (!m_bar) return QRect();
    return QRect(m_bar->mapTo(m_win, QPoint(0, 0)), m_bar->size());
}

qreal MesaPanel::halfLine() const { return qMin(m_win->height() / 2.0, m_mh * 0.75); }

int MesaPanel::barOffset() const { return m_solo ? 0 : qRound(m_y); }

void MesaPanel::pullPressed(const QPoint& globalPos, bool fromGrip)
{
    if (m_pull.on) return;
    if (!isOut() && canOpen && !canOpen()) return;
    if (QApplication::activePopupWidget()) return;
    const qreal my = m_win->mapFromGlobal(globalPos).y();
    if (!isOut()) m_solo = soloNow();
    m_pull = Pull();
    m_pull.on = true;
    m_pull.grab = my - m_y;
    m_pull.y0 = m_y;
    m_pull.wasLocked = m_locked && m_y >= m_mh - 2;
    m_pull.grip = fromGrip;
    m_raw = m_y;
}

void MesaPanel::pullMoved(const QPoint& globalPos)
{
    const qreal d = m_win->mapFromGlobal(globalPos).y() - m_pull.grab;
    if (!m_pull.moved) {
        if (qAbs(d - m_pull.y0) < 4) return;
        m_pull.moved = true;
        QApplication::setOverrideCursor(Qt::ClosedHandCursor);
        beginMotion();
    }
    const bool trip = m_pull.wasLocked && d > m_mh + kTug;
    m_pull.trip = trip;
    m_raw = qMax(0.0, d > m_mh ? m_mh + qMin(30.0, (d - m_mh) * 0.3) + (trip ? 8 : 0) : d);
    run();
}

void MesaPanel::pullEnded()
{
    const Pull p = m_pull;
    m_pull = Pull();
    if (p.moved) QApplication::restoreOverrideCursor();
    if (p.trip) {
        m_v = 260;              // "clec": cede um dedo e sobe
        setOpen(false);
    } else if (p.moved) {
        setOpen(m_y > halfLine() || m_raw > halfLine());
    } else if (p.grip) {
        toggle();
    }
    updateSay();
    updateGrip();
}

void MesaPanel::barDoubleClicked()
{
    m_pull = Pull();
    toggle();
}

void MesaPanel::barHover(bool on)
{
    m_barHover = on;
    if (on) updateGrip();
    else QTimer::singleShot(140, this, [this]() { updateGrip(); });
}

void MesaPanel::setOpen(bool open)
{
    if (open && !m_locked) {
        if (canOpen && !canOpen()) { if (isOut()) open = false; else return; }
        if (!isOut()) m_solo = soloNow();
    }
    if (open == m_locked && !m_moving && qAbs(m_y - (open ? m_mh : 0)) < 0.5) return;
    const bool changed = open != m_locked;
    m_locked = open;
    beginMotion();
    if (!open) { m_scene->setFocusItem(nullptr); m_scene->clearCardSelection(); commit(); }
    m_target = open ? m_mh : 0;
    if (changed && openChanged) openChanged(open);
    if (!PanelMotion::enabled()) { m_y = m_target; m_v = 0; }
    run();
}

void MesaPanel::snapClosed()
{
    if (m_pull.on) { if (m_pull.moved) QApplication::restoreOverrideCursor(); m_pull = Pull(); }
    const bool was = m_locked;
    m_locked = false;
    m_timer->stop();
    m_scene->setFocusItem(nullptr);
    m_scene->clearCardSelection();
    commit();
    m_y = m_v = m_target = m_raw = 0;
    settle();
    if (was && openChanged) openChanged(false);
}

void MesaPanel::run()
{
    if (m_timer->isActive()) return;
    m_clock.start();
    m_last = 0;
    m_timer->start();
}

void MesaPanel::tick()
{
    const qint64 now = m_clock.nsecsElapsed();
    qreal dt = qMin(0.032, (now - m_last) / 1e9);
    m_last = now;
    if (dt <= 0) return;
    if (m_pull.on && m_pull.moved) {
        const qreal before = m_y;
        m_y += (m_raw - m_y) * (PanelMotion::enabled() ? 1.0 - std::pow(1.0 - kFollow, dt * 60.0) : 1.0);
        m_v = (m_y - before) / dt;
        updateSay();
    } else {
        // Passos curtos: num PC engasgado o quadro é longo e a mola explodiria.
        for (qreal left = dt; left > 0; left -= 0.008) {
            const qreal h = qMin(left, 0.008);
            m_v += (-kStiffness * (m_y - m_target) - kDamping * m_v) * h;
            m_y += m_v * h;
        }
        if (m_y < 0) { m_y = 0; m_v = 0; }
        if (qAbs(m_y - m_target) < 0.4 && qAbs(m_v) < 6) {
            m_y = m_target;
            m_v = 0;
            m_timer->stop();
            settle();
            return;
        }
    }
    place();
}

void MesaPanel::beginMotion()
{
    if (m_moving) return;
    if (m_recAnim && m_recAnim->state() == QAbstractAnimation::Running) { m_recAnim->stop(); placeRecentes(); }
    if (!isOut() || !m_locked || !m_live->isVisible()) {   // vinha fechada: monta o tampo no tamanho de agora
        // 13/12, pedido do Pe: a lista "come muito espaço". A mesa sempre chega com
        // os Recentes recolhidos no botão do canto; abrir é um clique.
        if (!isOut()) m_recOpen = false;
        QWidget* f = QApplication::focusWidget();
        if (f && f->window() == m_win && !isAncestorOf(f)) m_focusBack = f;
        syncGeometry();
        layoutDesk();
        m_rec->refresh();
    }
    m_moving = true;
    m_actions->hide();
    const qreal dpr = devicePixelRatioF();
    m_shotDesk = QPixmap(QSize(qRound(m_live->width() * dpr), qRound(m_live->height() * dpr)));
    m_shotDesk.setDevicePixelRatio(dpr);
    QPainter p(&m_shotDesk);
    p.drawPixmap(m_view->pos(), m_view->grab());
    QList<QWidget*> parts = m_pads;
    parts << m_photoBtn << m_surfaceBtn << m_trashBtn << m_recBtn << m_homeBtn;
    // render() sem o fundo da janela: com grab() cada bloquinho saía numa caixa branca.
    for (QWidget* w : std::as_const(parts))
        if (!w->isHidden()) w->render(&p, w->pos(), QRegion(), QWidget::DrawChildren);
    p.end();
    m_shotRec = QPixmap();
    if (m_recOpen) {
        m_shotRec = QPixmap(QSize(qRound(m_rec->width() * dpr), qRound(m_rec->height() * dpr)));
        m_shotRec.setDevicePixelRatio(dpr);
        m_shotRec.fill(Qt::transparent);
        m_rec->render(&m_shotRec, QPoint(), QRegion(), QWidget::DrawChildren);
    }
    QWidget* f = QApplication::focusWidget();
    if (f && m_live->isAncestorOf(f)) setFocus();
    // Esconder quem já está escondido manda um aviso a mais pra cena, e ela
    // passa a achar que a janela está inativa (o título digitado não entrava).
    if (!m_live->isHidden()) m_live->hide();
}

void MesaPanel::settle()
{
    m_moving = false;
    place();
    if (m_y <= 0.5) {
        if (!m_live->isHidden()) m_live->hide();   // antes do painel, pra cena receber um aviso só
        hide();
        m_shotDesk = QPixmap();
        m_shotRec = QPixmap();
        if (m_holder) m_holder->setAttribute(Qt::WA_StyledBackground, true);
        QWidget* f = QApplication::focusWidget();
        if (m_focusBack && (!f || f == this || isAncestorOf(f))) m_focusBack->setFocus();
        m_focusBack = nullptr;
        m_solo = false;
    } else {
        m_live->show();
        m_shotDesk = QPixmap();
        m_shotRec = QPixmap();
        QWidget* f = QApplication::focusWidget();
        if (!f || f == this || f == m_focusBack) m_view->setFocus();
        refreshActionBar();
    }
    updateGrip();
    update();
}

void MesaPanel::syncGeometry()
{
    if (!m_win) return;
    const int H = m_win->height(), W = m_win->width();
    const QRect bar = m_bar ? barRect() : QRect();
    const bool solo = isOut() ? m_solo : soloNow();
    int mh = qRound(H * 0.7075);
    if (solo) {
        mh = qBound(220, mh, qMax(220, H - 70));
        m_deskW = qMin(W, qMax(qMin(W - 60, 1180), 0));
        m_deskX = (W - m_deskW) / 2;
    } else {
        mh = qBound(220, mh, qMax(220, H - bar.height() - 60));
        if (m_bar->barEdgeToEdge()) {
            m_deskW = W;
            m_deskX = 0;
        } else {
            // Barra curta demais pros Recentes e as notas: a mesa é mais larga que ela.
            m_deskW = qMin(W - 24, qMax(bar.width() - 12, 1080));
            m_deskX = qBound(0, bar.center().x() - m_deskW / 2, W - m_deskW);
        }
    }
    if (m_saveTimer->isActive()) commit();   // nota recém-arrastada: grava no tamanho antigo
    const bool resized = mh != m_mh || m_live->size() != QSize(m_deskW, mh + kSpare);
    m_mh = mh;
    if (!isOut()) { updateGrip(); return; }
    if (m_locked && !m_pull.on) {
        m_target = m_mh;
        if (!m_timer->isActive()) m_y = m_mh;
    }
    if (resized && !m_moving) layoutDesk();
    place();
}

void MesaPanel::place()
{
    const int off = qRound(m_y);
    const bool out = m_y > 0.5;
    int visible = off;
    if (!m_solo && m_holder && m_bar) {
        // O fundo do holder é a cor da mesa do app: com a barra descida ele
        // apareceria como uma moldura em cima da folha.
        m_holder->setAttribute(Qt::WA_StyledBackground, !out);
        if (m_holder->y() != off) m_holder->move(m_holder->x(), off);
        visible = off + qMin(kOver, barRect().height() / 2);
    }
    if (out) {
        setGeometry(m_deskX, 0, m_deskW, qMin(visible, m_mh + kSpare));
        m_live->move(0, 0);
        auto* lip = static_cast<DeskLip*>(m_lip);
        lip->solid = m_solo;
        lip->setVisible(m_solo || !m_bar || !m_bar->barEdgeToEdge());
        const int lh = m_solo ? kLip : 5;
        lip->setGeometry(0, height() - lh, width(), lh);
        lip->raise();
        if (!isVisible()) show();
        raise();
    }
    const QRect bar = m_solo ? QRect(m_deskX, off - 1, m_deskW, 1) : barRect();
    auto* shade = static_cast<BarShade*>(m_shade);
    if (out) {
        shade->strength = qMin(1.0, m_y / 90.0);
        shade->edge = m_solo ? false : m_bar && m_bar->barEdgeToEdge();
        QRect b = shade->edge ? bar : bar.adjusted(8, 0, -8, 0);
        QRect d = m_solo || shade->edge ? QRect() : geometry().adjusted(4, 0, -4, 0);
        if (d.width() <= b.width() + 40) d = QRect();
        const int top = (d.isNull() ? b.bottom() : qMin(b.bottom(), d.bottom())) + 1;
        const QRect all(qMin(b.left(), d.isNull() ? b.left() : d.left()), top, qMax(b.width(), d.width()), b.bottom() + 27 - top);
        shade->setGeometry(all);
        shade->bar = QRect(b.left() - all.left(), b.bottom() - top, b.width(), 1);
        shade->desk = d.isNull() ? QRect() : QRect(d.left() - all.left(), d.bottom() - top, d.width(), 1);
        shade->show();
        shade->raise();
        shade->update();
        if (!m_solo && m_holder) m_holder->raise();
    } else {
        shade->hide();
    }
    m_grip->move(bar.center().x() - MesaGrip::W / 2, bar.bottom());
    m_grip->raise();
    if (m_say->isVisible()) {
        m_say->move(bar.center().x() - m_say->width() / 2, bar.bottom() + 25);
        m_say->raise();
    }
    if (m_moving) update();
}

void MesaPanel::updateGrip()
{
    if (!m_win || !m_grip) return;
    bool want = isOut();
    if (!want && !soloNow() && (!canOpen || canOpen())) {
        const QPoint p = m_win->mapFromGlobal(QCursor::pos());
        const QRect bar = barRect();
        want = m_barHover && (bar.contains(p) || m_grip->geometry().contains(p) || !m_win->isActiveWindow());
        if (m_grip->shown() && m_grip->geometry().contains(p)) want = true;
        if (QApplication::activePopupWidget() && !m_grip->shown()) want = false;
        m_grip->move(bar.center().x() - MesaGrip::W / 2, bar.bottom());
    }
    m_grip->setShown(want);
    if (want) m_grip->raise();
}

void MesaPanel::updateSay()
{
    if (!m_say) return;
    if (!m_pull.on || !m_pull.moved) { m_say->hide(); return; }
    const bool pass = m_y > halfLine();
    const QString t = m_pull.trip ? tr("Clec! Solta e ela fecha")
                    : m_locked ? (pass ? tr("Solta e ela continua aberta") : tr("Solta e ela fecha"))
                               : (pass ? tr("Solta e ela fica") : tr("Solta e ela sobe"));
    const bool strong = m_pull.trip || (pass && !m_locked);
    if (m_say->text() == t && m_say->isVisible() && m_say->property("strong").toBool() == strong) return;
    m_say->setText(t);
    m_say->setProperty("strong", strong);
    const QColor ac = Theme::toColor(Theme::accentDefault());
    m_say->setStyleSheet(QStringLiteral(
        "QLabel#mesaSay { background: %1; color: %2; border: 1px solid %3; border-radius: 14px; padding: 5px 13px;"
        " font-size: 13px; font-weight: %4; }")
        .arg(strong ? Theme::accentDefault() : Theme::panelBackground(),
             strong ? Theme::readableTextOn(ac).name() : Theme::textPrimary(),
             strong ? Theme::accentDefault() : Theme::panelBorder(), strong ? QStringLiteral("600") : QStringLiteral("500")));
    m_say->adjustSize();
    m_say->show();
    place();
}

void MesaPanel::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    if (m_moving && !m_shotDesk.isNull()) {
        const int off = qMin(0, qRound(m_y) - m_mh);      // desce junto com a barra
        p.drawPixmap(0, off, m_shotDesk);
        if (!m_shotRec.isNull()) p.drawPixmap(m_rec->pos(), m_shotRec);   // os Recentes ficam onde estão
    } else {
        p.fillRect(rect(), Theme::toColor(Theme::appBackground()));
    }
}

bool MesaPanel::eventFilter(QObject* o, QEvent* e)
{
    const QEvent::Type t = e->type();
    if (m_pull.on && o->isWidgetType()) {
        if (t == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(e);
            if (!(me->buttons() & Qt::LeftButton)) { pullEnded(); return false; }
            pullMoved(me->globalPosition().toPoint());
            return m_pull.moved;
        }
        if (t == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(e)->button() == Qt::LeftButton) {
            const bool moved = m_pull.moved;
            pullEnded();
            return moved;
        }
        if (t == QEvent::WindowDeactivate && o == m_win) pullEnded();
    }
    if (m_locked && !m_moving && (t == QEvent::KeyPress || t == QEvent::ShortcutOverride)) {
        // Esc com o cursor na folha também fecha a mesa.
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Escape && k->modifiers() == Qt::NoModifier && editorWidget
            && o == editorWidget() && !QApplication::activePopupWidget()) {
            if (t == QEvent::ShortcutOverride) { e->accept(); return true; }
            setOpen(false);
            return true;
        }
    }
    if (o == m_holder) {
        if (t == QEvent::DragEnter || t == QEvent::DragMove) {
            auto* de = static_cast<QDragMoveEvent*>(e);
            if (!imageFiles(de->mimeData()).isEmpty() && (!canOpen || canOpen())) {
                de->acceptProposedAction();
                if (!m_locked) setOpen(true);
                return true;
            }
        } else if (t == QEvent::Drop) {
            // Soltou na própria barra, com a mesa descendo: a foto fica na mesa.
            auto* de = static_cast<QDropEvent*>(e);
            const QStringList files = imageFiles(de->mimeData());
            if (!files.isEmpty()) {
                for (const QString& f : files) addPhoto(QImage(f));
                de->acceptProposedAction();
                return true;
            }
        } else if (t == QEvent::Hide && isOut() && !m_solo) {
            snapClosed();      // a barra sumiu (modo focado): a mesa não fica pendurada no nada
        }
    }
    return QWidget::eventFilter(o, e);
}

void MesaPanel::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape && m_locked) { setOpen(false); e->accept(); return; }
    QWidget::keyPressEvent(e);
}

// ═════════════════════════════ O tampo ══════════════════════════════════════

QSizeF MesaPanel::baseArea() const { return QSizeF(qMax(200, m_deskW - kRecW - kRecGap * 2), m_mh); }

QSizeF MesaPanel::area() const
{
    return m_recOpen ? baseArea() : QSizeF(qMax(200, m_deskW - 12), m_mh);
}

// Recolher a lista só abre espaço: as notas não saem do lugar. Reabrir empurra
// pro lado o que ficou debaixo dela, e recolher de novo devolve cada uma.
void MesaPanel::setRecentesOpen(bool open)
{
    if (open == m_recOpen) return;
    commit();
    m_recOpen = open;
    if (open) m_rec->refresh();
    if (!PanelMotion::enabled() || m_moving || !m_live->isVisible()) { placeRecentes(); layoutCards(); return; }
    if (!m_recAnim) {
        m_recAnim = new QVariantAnimation(this);
        m_recAnim->setDuration(200);
        m_recAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_recAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_rec->move(v.toInt(), m_rec->y()); });
        connect(m_recAnim, &QVariantAnimation::finished, this, &MesaPanel::placeRecentes);
    }
    const int in = m_deskW - kRecW - kRecGap;
    m_recAnim->stop();
    m_recAnim->setStartValue(m_rec->isHidden() ? m_deskW : m_rec->x());
    m_recAnim->setEndValue(open ? in : m_deskW);
    if (m_rec->isHidden()) m_rec->move(m_deskW, m_rec->y());
    m_scene->setPanelShadow(QRectF());
    m_recBtn->hide();
    m_rec->show();
    m_rec->raise();
    layoutCards();
    m_recAnim->start();
}

void MesaPanel::placeRecentes()
{
    const QRect rec(m_deskW - kRecW - kRecGap, kRecGap - 2, kRecW, m_mh - kRecGap - 4);
    m_rec->setGeometry(rec);
    m_rec->setVisible(m_recOpen);
    m_recBtn->setVisible(!m_recOpen);
    m_recBtn->move(m_deskW - m_recBtn->width() - 14, 14);
    m_recBtn->raise();
    m_homeBtn->move((m_deskW - (m_recOpen ? kRecW + kRecGap : 0) - m_homeBtn->width()) / 2, 14);
    m_homeBtn->raise();
    m_scene->setPanelShadow(m_recOpen ? QRectF(rec) : QRectF());
}

// Cor própria pro bloquinho (botão direito nele). "Restaurar padrão" devolve a pronta.
void MesaPanel::recolorPad(QWidget* w, int i)
{
    auto* pad = static_cast<PaperPad*>(w);
    ColorPopover::Options opt;
    opt.title = tr("Cor do bloquinho");
    opt.resetAvailable = true;
    auto* pop = new ColorPopover(ColorPick::Choice{ padPaper(i), QString() }, opt, this);
    connect(pop, &ColorPopover::previewed, pad, [pad](const ColorPick::Choice& c) { pad->color = c.color; pad->update(); });
    connect(pop, &ColorPopover::finished, pad, [this, pad, i](const ColorPick::Choice& c, ColorPopover::Result res) {
        const QString key = QStringLiteral("mesa/pad%1").arg(i);
        if (res == ColorPopover::Reset) QSettings().remove(key);
        else if (res == ColorPopover::Accepted && c.color.isValid()) QSettings().setValue(key, c.color.name());
        pad->color = padPaper(i);
        pad->update();
        refreshActionBar();
    });
    pop->popupAt(pad->mapToGlobal(QPoint(pad->width(), pad->height() / 2)));
}

// O tampo não tem borda (13/12, pedido do Pe: "libera o canvas"). Só um limite
// bem longe, pra nota nenhuma ir parar onde ninguém acha.
QPointF MesaPanel::clampPos(const QPointF& p, const QSizeF&) const
{
    const QSizeF a = baseArea();
    const qreal fx = qMax(4000.0, a.width() * 8), fy = qMax(3000.0, a.height() * 8);
    return QPointF(qBound(-fx, p.x(), fx), qBound(-fy, p.y(), fy));
}

// Nota solta em cima da lista de Recentes some embaixo dela: chega pro lado.
void MesaPanel::keepClearOfRecentes(CardItem* c)
{
    if (!c || !m_recOpen || !m_rec) return;
    const CanvasCard d = c->cardData();
    const QRectF r = m_view->mapFromScene(QRectF(c->pos(), QSizeF(d.width, d.height))).boundingRect();
    const QRectF rec = QRectF(m_rec->geometry());
    const qreal over = r.right() - rec.left();
    if (over <= 0 || r.bottom() < rec.top() || r.top() > rec.bottom()) return;
    if (over < r.width() * 0.25) return;   // só a pontinha: deixa
    c->setPos(c->pos() - QPointF(over + 10, 0));
}

void MesaPanel::panBy(const QPointF& delta)
{
    if (m_panAnim) m_panAnim->stop();
    setPan(m_pan + delta);
}

void MesaPanel::setPan(const QPointF& pan, bool animated)
{
    const QSizeF a = baseArea();
    const qreal fx = qMax(4000.0, a.width() * 8), fy = qMax(3000.0, a.height() * 8);
    const QPointF to(qBound(-fx, pan.x(), fx), qBound(-fy, pan.y(), fy));
    if (animated && PanelMotion::enabled() && m_live->isVisible() && QLineF(to, m_pan).length() > 2) {
        if (!m_panAnim) {
            m_panAnim = new QVariantAnimation(this);
            m_panAnim->setDuration(320);
            m_panAnim->setEasingCurve(QEasingCurve::OutCubic);
            connect(m_panAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
                m_pan = v.toPointF();
                applyPan();
            });
        }
        m_panAnim->stop();
        m_panAnim->setStartValue(m_pan);
        m_panAnim->setEndValue(to);
        m_panAnim->start();
        return;
    }
    if (m_panAnim) m_panAnim->stop();
    if (to == m_pan) return;
    m_pan = to;
    applyPan();
}

void MesaPanel::applyPan()
{
    if (!m_view) return;
    m_view->setSceneRect(QRectF(m_pan, QSizeF(m_view->size())));
    m_scene->setOrigin(m_pan);
    if (m_homeBtn) {
        const bool away = QLineF(m_pan, QPointF()).length() > 40;
        if (away != m_homeBtn->isVisible()) m_homeBtn->setVisible(away);
    }
    positionActionBar();
}

void MesaPanel::layoutDesk()
{
    const int h = m_mh + kSpare;
    m_live->setGeometry(0, 0, m_deskW, h);
    m_view->setGeometry(0, 0, m_deskW, h);
    m_scene->setDeskSize(QSize(m_deskW, h), devicePixelRatioF());
    if (m_recAnim) m_recAnim->stop();
    placeRecentes();
    // coluna de baixo pra cima: quatro bloquinhos e o botão de imagem
    int y = m_mh - 20;
    for (int i = int(m_pads.size()) - 1; i >= 0; --i) {
        y -= 48;
        m_pads[i]->move(16, y - 6);
        y -= 8;
    }
    m_photoBtn->move(22, y - 44);
    m_surfaceBtn->move(14, 14);
    m_tipsBtn->move(50, 14);
    m_trashBtn->move(86, 14);
    m_drop->setGeometry(10, 10, m_deskW - 20, m_mh - 20);
    applyPan();
    layoutCards();
    for (QWidget* w : std::as_const(m_pads)) w->raise();
    m_rec->raise();
    if (m_toast->isVisible()) m_toast->move((m_deskW - m_toast->width()) / 2, m_mh - m_toast->height() - 16);
}

void MesaPanel::layoutCards()
{
    const QSizeF a = baseArea();
    for (CardItem* c : m_scene->cardItems()) {
        const CanvasCard d = c->cardData();
        auto it = m_meta.find(d.id);
        if (it == m_meta.end()) continue;
        it->laid = clampPos(QPointF(it->fx * a.width(), it->fy * a.height()), QSizeF(d.width, d.height));
        c->setPos(it->laid);
    }
    positionActionBar();
}

CanvasCard MesaPanel::newNote(const QColor& color) const
{
    QSettings st;
    CanvasCard c;
    c.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    c.type = QStringLiteral("note");
    c.shape = st.value(QStringLiteral("mesa/noteShape")).toString();
    c.fastener = st.value(QStringLiteral("mesa/noteFastener")).toString();
    if (c.fastener.isEmpty()) c.fastener = QStringLiteral("none");   // deitada na mesa, sem pin
    c.frame = st.value(QStringLiteral("mesa/noteFrame")).toString();
    const QSizeF s = CardItem::defaultNoteSize(c.shape, c.type);
    c.width = s.width();
    c.height = s.height();
    const QColor saved(st.value(QStringLiteral("mesa/noteColor")).toString());
    c.color = color.isValid() ? color : saved.isValid() ? saved : paper(0);
    return c;
}

CardItem* MesaPanel::createNote(const QColor& color, const QPointF& topLeft, const MesaOrigin& origin,
                                const QString& title, const QString& text)
{
    commit();   // cada gesto é um passo do desfazer
    MesaItem m;
    m.card = newNote(color);
    m.card.title = title;
    m.card.content = text;
    if (origin.isValid() && CardItem::defaultNoteSize(m.card.shape, m.card.type).height() < 100) {
        // Trecho não cabe em tira nem em fita: vai no quadrado.
        m.card.shape.clear();
        const QSizeF s = CardItem::defaultNoteSize(QString(), m.card.type);
        m.card.width = s.width();
        m.card.height = s.height();
    }
    m.origin = origin;
    const QPointF p = clampPos(topLeft, QSizeF(m.card.width, m.card.height));
    const QSizeF a = baseArea();
    m.fx = p.x() / a.width();
    m.fy = p.y() / a.height();
    CardItem* c = addItem(m);
    m_view->raiseCard(c);
    m_scene->selectOnlyCard(c);
    m_view->setFocus();
    contentChanged();
    refreshActionBar();
    return c;
}

namespace {
QImage trimTransparent(const QImage& src)
{
    const QImage a = src.convertToFormat(QImage::Format_ARGB32);
    int x0 = a.width(), y0 = a.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < a.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(a.constScanLine(y));
        for (int x = 0; x < a.width(); ++x) {
            if (qAlpha(line[x]) <= 8) continue;
            x0 = qMin(x0, x); x1 = qMax(x1, x);
            y0 = qMin(y0, y); y1 = qMax(y1, y);
        }
    }
    if (x1 < 0) return a;
    return a.copy(QRect(QPoint(x0, y0), QPoint(x1, y1)).adjusted(-2, -2, 2, 2).intersected(a.rect()));
}
}

MesaItem MesaPanel::printItem(const QImage& image) const
{
    QSize px;
    MesaItem m;
    m.card.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m.card.type = QStringLiteral("image");
    m.card.frame = QStringLiteral("print");
    m.card.fastener = QStringLiteral("tape");
    m.card.content = LousaCardIO::encodePhoto(image, &px);
    m.card.width = px.height() > px.width() * 1.2 ? 166 : 226;
    m.card.height = (m.card.width - CardItem::kPrintEdge * 2) * px.height() / qMax(1, px.width())
                  + CardItem::kPrintEdge + CardItem::kCaptionH;
    return m;
}

// O mesmo adesivo da Lousa: PNG solto, sem papel, com recorte branco.
MesaItem MesaPanel::stickerItem(const QImage& src) const
{
    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    if (qMax(img.width(), img.height()) > 1000)
        img = img.scaled(1000, 1000, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img = trimTransparent(img);
    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    MesaItem m;
    m.card.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m.card.type = QStringLiteral("sticker");
    const qreal L = qMin(220.0, qreal(qMax(img.width(), img.height())));
    const qreal sc = L / qMax(1, qMax(img.width(), img.height()));
    m.card.width = qMax(8.0, img.width() * sc);
    m.card.height = qMax(8.0, img.height() * sc);
    m.card.baseWidth = m.card.width;
    m.card.content = QString::fromLatin1(ba.toBase64());
    return m;
}

CardItem* MesaPanel::placeImage(MesaItem m, const QPointF* center)
{
    commit();
    const QSizeF a = baseArea();
    const int n = int(m_scene->cardItems().size()) % 5;
    const QPointF ctr = center ? *center : toDesk(QPointF(a.width() * 0.42 + n * 34, a.height() * 0.38 + n * 22));
    const QPointF p = clampPos(ctr - QPointF(m.card.width / 2, m.card.height / 2), QSizeF(m.card.width, m.card.height));
    m.fx = p.x() / a.width();
    m.fy = p.y() / a.height();
    CardItem* c = addItem(m);
    m_view->raiseCard(c);
    m_scene->selectOnlyCard(c);
    contentChanged();
    refreshActionBar();
    return c;
}

CardItem* MesaPanel::addPhoto(const QImage& image, const QPointF* center)
{
    if (image.isNull()) { toast(tr("Não consegui abrir essa imagem")); return nullptr; }
    if (LousaStickers::hasTransparency(image)) return addSticker(image, center);
    return placeImage(printItem(image), center);
}

CardItem* MesaPanel::addSticker(const QImage& image, const QPointF* center)
{
    if (image.isNull()) { toast(tr("Não consegui abrir essa imagem")); return nullptr; }
    return placeImage(stickerItem(image), center);
}

// Foto revelada <-> adesivo, no mesmo lugar, com o mesmo giro.
void MesaPanel::swapImageKind(CardItem* card, bool toSticker)
{
    if (!card) return;
    const MesaItem old = itemOf(card);
    const QImage img = QImage::fromData(QByteArray::fromBase64(old.card.content.toLatin1()));
    if (img.isNull()) return;
    MesaItem m = toSticker ? stickerItem(img) : printItem(img);
    m.card.rotation = old.card.rotation;
    m.everywhere = old.everywhere;
    m.origin = old.origin;
    if (!toSticker) m.card.description = old.card.description;
    const QPointF ctr = card->mapToScene(QPointF(old.card.width / 2.0, old.card.height / 2.0));
    CardItem* c = placeImage(m, &ctr);   // grava o antes: um só passo de Ctrl+Z
    m_meta.remove(old.card.id);
    m_scene->removeCard(old.card.id);
    if (c) m_scene->selectOnlyCard(c);
    contentChanged();
    refreshActionBar();
}

QColor MesaPanel::deskInk() const
{
    return MesaSurface::isLight(m_style, m_color) ? QColor(0x2a, 0x26, 0x22) : QColor(0xf4, 0xef, 0xe6);
}

CardItem* MesaPanel::createText(const QPointF& at)
{
    commit();
    MesaItem m;
    m.card.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m.card.type = QStringLiteral("text");
    m.card.width = 300;
    m.card.height = 40;
    m.card.fontSize = 22;
    m.card.color = deskInk();
    const QSizeF a = baseArea();
    const QPointF p = clampPos(at - QPointF(4, 16), QSizeF(m.card.width, m.card.height));
    m.fx = p.x() / a.width();
    m.fy = p.y() / a.height();
    CardItem* c = addItem(m);
    m_view->raiseCard(c);
    m_scene->selectOnlyCard(c);
    m_view->setFocus();
    c->beginTextEdit(true);
    refreshActionBar();
    return c;
}

void MesaPanel::trashSelected()
{
    const QList<CardItem*> sel = m_scene->selectedCardItems();
    if (sel.isEmpty()) return;
    if (sel.size() == 1) { trashCard(sel.first()); return; }
    commit();
    QVector<MesaItem> gone;
    for (CardItem* c : sel) {
        MesaItem m = itemOf(c);
        const bool empty = (m.card.type == QStringLiteral("note") || m.card.type == QStringLiteral("text"))
                        && m.card.title.trimmed().isEmpty() && m.card.content.trimmed().isEmpty();
        m_meta.remove(m.card.id);
        m_scene->removeCard(m.card.id);
        if (empty) continue;
        m.trashedAt = QDateTime::currentMSecsSinceEpoch();
        m_trash.prepend(m);
        gone.append(m);
    }
    refreshTools();
    refreshActionBar();
    contentChanged();
    toast(tr("%n itens foram pra lixeira da mesa", "", int(sel.size())), [this, gone]() {
        for (const MesaItem& m : gone) putBack(m);
    });
}

CardItem* MesaPanel::addItem(const MesaItem& m)
{
    CardItem* c = m_scene->addCard(m.card);
    Meta meta;
    meta.origin = m.origin;
    meta.everywhere = m.everywhere;
    meta.fx = m.fx;
    meta.fy = m.fy;
    const QSizeF a = baseArea();
    meta.laid = clampPos(QPointF(m.fx * a.width(), m.fy * a.height()), QSizeF(m.card.width, m.card.height));
    c->setPos(meta.laid);
    m_meta.insert(m.card.id, meta);
    decorate(m.card.id);
    if (m.card.type == QStringLiteral("text")) {
        // A cena apaga o texto que terminou vazio (na fila): a Mesa esquece dele junto.
        const QString id = m.card.id;
        connect(c, &CardItem::emptyTextFinished, this, [this, id]() {
            QTimer::singleShot(0, this, [this, id]() {
                if (m_scene->findCard(id)) return;
                m_meta.remove(id);
                refreshActionBar();
                contentChanged();
            });
        });
    }
    return c;
}

// Pino dourado e etiqueta de origem acompanham o card (são filhos dele).
void MesaPanel::decorate(const QString& id)
{
    CardItem* c = m_scene->findCard(id);
    auto it = m_meta.find(id);
    if (!c || it == m_meta.end()) return;
    if (it->everywhere && !it->pin) it->pin = new MesaGoldPin(c);
    else if (!it->everywhere && it->pin) { delete it->pin; it->pin = nullptr; }
    if (it->origin.isValid() && !it->tag) {
        const QString label = it->origin.where.isEmpty() ? MesaRecentes::kindLabel(it->origin.kind) : it->origin.where;
        it->tag = new MesaOriginTag(label, c);
        connect(it->tag, &MesaOriginTag::clicked, this, [this, id]() { openOrigin(id); }, Qt::QueuedConnection);
    }
}

void MesaPanel::syncDecor()
{
    for (auto it = m_meta.begin(); it != m_meta.end(); ++it) {
        if (it->pin) it->pin->follow();
        if (it->tag) it->tag->follow();
    }
}

MesaItem MesaPanel::itemOf(CardItem* c) const
{
    MesaItem m;
    m.card = c->cardData();
    const Meta meta = m_meta.value(m.card.id);
    m.origin = meta.origin;
    m.everywhere = meta.everywhere;
    m.fx = meta.fx;
    m.fy = meta.fy;
    // Só muda a fração de quem foi arrastado: redimensionar a janela não pode
    // ir empurrando as notas.
    if (QLineF(c->pos(), meta.laid).length() > 0.5) {
        const QSizeF a = baseArea();
        m.fx = c->pos().x() / a.width();
        m.fy = c->pos().y() / a.height();
    }
    return m;
}

MesaState MesaPanel::buildState() const
{
    MesaState st;
    QList<CardItem*> cards = m_scene->cardItems();
    std::stable_sort(cards.begin(), cards.end(), [](CardItem* a, CardItem* b) { return a->zValue() < b->zValue(); });
    for (CardItem* c : std::as_const(cards)) {
        const CanvasCard& d = c->cardData();
        if (d.type == QStringLiteral("text") && d.content.trimmed().isEmpty()) continue;   // texto que ainda nem nasceu
        st.items.append(itemOf(c));
    }
    st.trash = m_trash;
    return st;
}

void MesaPanel::applyState(const MesaState& st)
{
    m_loading = true;
    m_actions->hide();
    m_scene->setFocusItem(nullptr);
    m_scene->clearCards();
    m_meta.clear();
    for (const MesaItem& m : st.items) m_view->raiseCard(addItem(m));
    m_trash = st.trash;
    m_loading = false;
    refreshTools();
}

void MesaPanel::setProjectRoot(const QString& root)
{
    flush();
    if (isOut()) snapClosed();
    m_store.setProjectRoot(root);
    setPan(QPointF());   // mesa de outro projeto começa do começo
    m_undo.clear();
    m_redo.clear();
    m_saved = root.isEmpty() ? MesaState() : m_store.load();
    applyState(m_saved);
    m_saved = buildState();
}

void MesaPanel::contentChanged()
{
    if (m_loading) return;
    syncDecor();
    if (!m_picking) m_saveTimer->start();   // cor sendo escolhida: só a final conta
}

// Grava e, se algo mudou de fato, vira um passo do desfazer.
void MesaPanel::commit()
{
    m_saveTimer->stop();
    if (m_loading || m_store.projectRoot().isEmpty()) return;
    const MesaState now = buildState();
    if (now.sameAs(m_saved)) return;
    m_undo.append(m_saved);
    if (m_undo.size() > 40) m_undo.removeFirst();
    m_redo.clear();
    m_saved = now;
    for (const MesaItem& m : now.items) {   // a posição arrastada vira a nova base
        auto it = m_meta.find(m.card.id);
        if (it == m_meta.end()) continue;
        if (!qFuzzyCompare(it->fx, m.fx) || !qFuzzyCompare(it->fy, m.fy)) {
            it->fx = m.fx;
            it->fy = m.fy;
            if (CardItem* c = m_scene->findCard(m.card.id)) it->laid = c->pos();
        }
    }
    m_store.save(now);
}

void MesaPanel::flush()
{
    m_scene->setFocusItem(nullptr);   // título sendo escrito entra junto
    commit();
}

void MesaPanel::undo()
{
    commit();
    m_toast->hide();
    if (m_undo.isEmpty()) return;
    m_redo.append(m_saved);
    const MesaState st = m_undo.takeLast();
    applyState(st);
    m_saved = buildState();
    m_store.save(m_saved);
}

void MesaPanel::redo()
{
    commit();
    m_toast->hide();
    if (m_redo.isEmpty()) return;
    m_undo.append(m_saved);
    const MesaState st = m_redo.takeLast();
    applyState(st);
    m_saved = buildState();
    m_store.save(m_saved);
}

// ═════════════════════════════ A nota ═══════════════════════════════════════

CardItem* MesaPanel::selectedCard() const
{
    const QList<CardItem*> sel = m_scene->selectedCardItems();
    return sel.size() == 1 ? sel.first() : nullptr;
}

void MesaPanel::refreshActionBar()
{
    CardItem* c = selectedCard();
    if (!c || m_moving || m_dragging || !m_live->isVisible()) { m_actions->hide(); return; }
    const CanvasCard d = c->cardData();
    const Meta meta = m_meta.value(d.id);
    QVector<LousaActionBar::Btn> b;
    auto add = [&b](const QString& id, const QString& icon, const QString& tip, bool sep = false) {
        LousaActionBar::Btn x;
        x.id = id; x.icon = icon; x.tip = tip; x.separatorBefore = sep;
        b.append(x);
        return int(b.size()) - 1;
    };
    if (c->isPrint()) {
        const int i = add(QStringLiteral("big"), QStringLiteral("search"), tr("Ver grande"));
        b[i].text = tr("Ver grande");
        add(QStringLiteral("fasten"), QStringLiteral("clip"), tr("Como ela está presa"), true);
        add(QStringLiteral("to-sticker"), QStringLiteral("sticker"), tr("Virar adesivo: sem papel, por cima de tudo"));
    } else if (c->isSticker()) {
        const int fx = add(QStringLiteral("stk-flipx"), QStringLiteral("flip-h"), tr("Espelhar"));
        b[fx].checkable = true;
        b[fx].checked = d.flipX;
        const int ol = add(QStringLiteral("stk-outline"), QStringLiteral("outline"), tr("Contorno"), true);
        b[ol].text = d.outline == QStringLiteral("none")   ? tr("Sem contorno")
                   : d.outline == QStringLiteral("shadow") ? tr("Só sombra")
                                                           : tr("Recorte branco");
        add(QStringLiteral("to-print"), QStringLiteral("image"), tr("Virar foto revelada"));
    } else if (d.type == QStringLiteral("text")) {
        LousaActionBar::Btn col;
        col.id = QStringLiteral("custom");
        col.swatch = d.color;
        col.tip = tr("Cor do texto");
        b.append(col);
        QString fam = d.fontFamily.isEmpty() ? QStringLiteral("Segoe UI") : d.fontFamily;
        if (fam.size() > 16) fam = fam.left(15) + QStringLiteral("…");
        const int f = add(QStringLiteral("font"), QStringLiteral("font"), tr("Fonte"), true);
        b[f].text = fam;
        const int bo = add(QStringLiteral("bold"), QStringLiteral("bold"), tr("Negrito"));
        b[bo].checkable = true;
        b[bo].checked = d.bold;
        const int it = add(QStringLiteral("italic"), QStringLiteral("italic"), tr("Itálico"));
        b[it].checkable = true;
        b[it].checked = d.italic;
    } else {
        bool ready = false;
        for (int i = 0; i < 5; ++i) {
            LousaActionBar::Btn x;
            x.id = QStringLiteral("c%1").arg(i);
            const QColor pc = i < 4 ? padPaper(i) : paper(i);
            x.swatch = pc;
            x.tip = tr("Cor da nota");
            x.checkable = true;
            x.checked = d.color.name() == pc.name();
            ready |= x.checked;
            b.append(x);
        }
        if (!ready) {   // cor própria: a bolinha dela aparece marcada no fim da fila
            LousaActionBar::Btn x;
            x.id = QStringLiteral("custom");
            x.swatch = d.color;
            x.tip = tr("Cor própria");
            x.checkable = x.checked = true;
            b.append(x);
        }
        add(QStringLiteral("custom"), QStringLiteral("palette"), tr("Escolher outra cor"));
        add(QStringLiteral("style"), QStringLiteral("style"), tr("Formato, presilha, borda e cor"), true);
    }
    const int pin = add(QStringLiteral("everywhere"), QStringLiteral("everywhere"),
                        meta.everywhere ? tr("Deixar só neste projeto") : tr("Mostrar em todos os projetos"));
    b[pin].checkable = true;
    b[pin].checked = meta.everywhere;
    if (!c->isPrint() && !c->isSticker()) add(QStringLiteral("pensario"), QStringLiteral("pensario"), tr("Guardar no Pensário"));
    add(QStringLiteral("lousa"), QStringLiteral("to-board"), tr("Levar pra Lousa"));
    const int t = add(QStringLiteral("trash"), QStringLiteral("trash"), tr("Jogar na lixeira da mesa (Del)"));
    b[t].danger = true;
    m_actions->setButtons(b);
    positionActionBar();
    m_actions->show();
    m_actions->raise();
}

void MesaPanel::positionActionBar()
{
    CardItem* c = selectedCard();
    if (!c || !m_actions) return;
    const CanvasCard d = c->cardData();
    const QRectF r(c->pos() - m_pan, QSizeF(d.width, d.height));
    const bool above = r.top() > m_actions->height() + 24;
    const bool tag = m_meta.value(d.id).tag;
    int y = above ? qRound(r.top()) - m_actions->height() - 18 : qRound(r.bottom()) + (tag ? 32 : 14);
    y = qBound(6, y, m_mh - m_actions->height() - 6);
    const int x = qBound(8, qRound(r.center().x()) - m_actions->width() / 2, m_deskW - m_actions->width() - 8);
    m_actions->move(x, y);
}

void MesaPanel::onAction(const QString& id, const QPoint& globalPos)
{
    CardItem* c = selectedCard();
    if (!c) return;
    if (id.size() == 2 && id[0] == QLatin1Char('c')) {
        const int i = id[1].digitValue();
        c->setCardColor(i < 4 ? padPaper(i) : paper(i));
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    } else if (id == QStringLiteral("custom")) {
        pickNoteColor(c, globalPos);
    } else if (id == QStringLiteral("style")) {
        LousaNoteStyle::popup(this, c, globalPos, QStringLiteral("mesa"), false);
        c->setPos(clampPos(c->pos(), QSizeF(c->cardData().width, c->cardData().height)));
        contentChanged();
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    } else if (id == QStringLiteral("fasten")) {
        photoStyleMenu(c, globalPos);
    } else if (id == QStringLiteral("to-sticker") || id == QStringLiteral("to-print")) {
        QPointer<CardItem> keep(c);
        const bool toSticker = id == QStringLiteral("to-sticker");
        QTimer::singleShot(0, this, [this, keep, toSticker]() { if (keep) swapImageKind(keep, toSticker); });
    } else if (id == QStringLiteral("stk-flipx")) {
        c->setStickerFlip(!c->cardData().flipX, c->cardData().flipY);
        contentChanged();
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    } else if (id == QStringLiteral("stk-outline")) {
        QMenu menu(this);
        const QString now = c->cardData().outline;
        const QList<QPair<QString, QString>> opts = {
            { QString(), tr("Recorte branco") }, { QStringLiteral("none"), tr("Nenhum") },
            { QStringLiteral("shadow"), tr("Só sombra") } };
        for (const auto& o : opts) {
            QAction* a = menu.addAction(o.second);
            a->setCheckable(true);
            a->setChecked(now == o.first);
            a->setData(o.first);
        }
        if (QAction* chosen = menu.exec(globalPos)) {
            c->setStickerOutline(chosen->data().toString());
            contentChanged();
        }
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    } else if (id == QStringLiteral("font")) {
        static const QStringList kFamilies = {
            QStringLiteral("Segoe UI"), QStringLiteral("Georgia"), QStringLiteral("Garamond"),
            QStringLiteral("Palatino Linotype"), QStringLiteral("Book Antiqua"), QStringLiteral("Cambria"),
            QStringLiteral("Constantia"), QStringLiteral("Times New Roman"), QStringLiteral("Alegreya"),
            QStringLiteral("Courier New"), QStringLiteral("Consolas"), QStringLiteral("Segoe Print"),
            QStringLiteral("Segoe Script"), QStringLiteral("Ink Free"), QStringLiteral("Gabriola"),
            QStringLiteral("Comic Sans MS"), QStringLiteral("Impact") };
        const QStringList installed = QFontDatabase::families();
        const CanvasCard d = c->cardData();
        const QString cur = d.fontFamily.isEmpty() ? QStringLiteral("Segoe UI") : d.fontFamily;
        QMenu menu(this);
        for (const QString& f : kFamilies) {
            if (!installed.contains(f)) continue;
            QAction* a = menu.addAction(f);
            QFont af(f);
            af.setPixelSize(14);
            a->setFont(af);
            a->setCheckable(true);
            a->setChecked(f == cur);
        }
        if (QAction* chosen = menu.exec(globalPos)) {
            c->setTextStyle(chosen->text() == QStringLiteral("Segoe UI") ? QString() : chosen->text(), d.bold, d.italic);
            contentChanged();
        }
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    } else if (id == QStringLiteral("bold") || id == QStringLiteral("italic")) {
        const CanvasCard d = c->cardData();
        c->setTextStyle(d.fontFamily, id == QStringLiteral("bold") ? !d.bold : d.bold, id == QStringLiteral("italic") ? !d.italic : d.italic);
        contentChanged();
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    } else if (id == QStringLiteral("big")) {
        const CanvasCard d = c->cardData();
        ImageViewerDialog::show(QImage::fromData(QByteArray::fromBase64(d.content.toLatin1())), m_win,
                                d.description.trimmed().isEmpty() ? tr("Foto da mesa") : d.description.trimmed());
    } else if (id == QStringLiteral("everywhere")) {
        setEverywhere(c, !m_meta.value(c->cardData().id).everywhere);
    } else if (id == QStringLiteral("pensario") || id == QStringLiteral("lousa")) {
        QPointer<CardItem> keep(c);
        QTimer::singleShot(0, this, [this, keep, id]() { if (keep) moveOut(keep, id == QStringLiteral("lousa")); });
    } else if (id == QStringLiteral("trash")) {
        QPointer<CardItem> keep(c);
        QTimer::singleShot(0, this, [this, keep]() { if (keep) trashCard(keep); });
    }
}

// Cor livre, vista ao vivo na própria nota enquanto escolhe.
void MesaPanel::pickNoteColor(CardItem* card, const QPoint& globalPos)
{
    commit();
    const QColor was = card->cardData().color;
    m_picking = true;
    ColorPopover::Options opt;
    opt.title = tr("Cor da nota");
    auto* pop = new ColorPopover(ColorPick::Choice{ was, QString() }, opt, this);
    QPointer<CardItem> keep(card);
    connect(pop, &ColorPopover::previewed, this, [keep](const ColorPick::Choice& c) {
        if (keep && c.color.isValid()) keep->setCardColor(c.color);
    });
    connect(pop, &ColorPopover::finished, this, [this, keep, was](const ColorPick::Choice& c, ColorPopover::Result res) {
        m_picking = false;
        if (!keep) return;
        QColor n = res == ColorPopover::Accepted && c.color.isValid() ? c.color : was;
        n.setAlpha(255);
        keep->setCardColor(n);
        contentChanged();
        QTimer::singleShot(0, this, &MesaPanel::refreshActionBar);
    });
    pop->popupAt(globalPos);
}

void MesaPanel::photoStyleMenu(CardItem* card, const QPoint& globalPos)
{
    QMenu menu(this);
    const QString now = card->cardData().fastener;
    const QList<QPair<QString, QString>> opts = { { QStringLiteral("none"), tr("Solta") },
        { QStringLiteral("tape"), tr("Fita adesiva") }, { QStringLiteral("clip"), tr("Clipe") } };
    for (const auto& o : opts) {
        QAction* a = menu.addAction(o.second);
        a->setCheckable(true);
        a->setChecked(o.first == now);
        a->setData(o.first);
    }
    PanelMotion::animateMenu(&menu);
    if (QAction* a = menu.exec(globalPos)) card->setPrintFastener(a->data().toString());
    refreshActionBar();
}

void MesaPanel::showCardMenu(CardItem* card, const QPoint& globalPos)
{
    if (!card) return;
    QPointer<CardItem> keep(card);
    const QString id = card->cardData().id;
    const Meta meta = m_meta.value(id);
    QMenu menu(this);
    auto act = [&](const QString& text, const std::function<void()>& f) {
        connect(menu.addAction(text), &QAction::triggered, this, [this, keep, f]() {
            QTimer::singleShot(0, this, [keep, f]() { if (keep) f(); });
        });
    };
    if (card->isPrint()) {
        act(tr("Ver grande"), [this, globalPos]() { onAction(QStringLiteral("big"), globalPos); });
        act(tr("Escrever a legenda"), [keep]() { keep->beginCaptionEdit(); });
    } else {
        act(tr("Editar o título"), [keep]() { keep->beginTitleEdit(); });
        act(tr("Formato e presilha…"), [this, globalPos]() { onAction(QStringLiteral("style"), globalPos); });
    }
    if (meta.origin.isValid()) act(tr("Ir pra origem"), [this, id]() { openOrigin(id); });
    menu.addSeparator();
    act(meta.everywhere ? tr("Deixar só neste projeto") : tr("Mostrar em todos os projetos"),
        [this, keep, meta]() { setEverywhere(keep, !meta.everywhere); });
    if (!card->isPrint()) act(tr("Guardar no Pensário"), [this, keep]() { moveOut(keep, false); });
    act(tr("Levar pra Lousa"), [this, keep]() { moveOut(keep, true); });
    menu.addSeparator();
    act(tr("Jogar na lixeira da mesa"), [this, keep]() { trashCard(keep); });
    PanelMotion::animateMenu(&menu);
    menu.exec(globalPos);
}

void MesaPanel::setEverywhere(CardItem* card, bool on)
{
    if (!card) return;
    commit();
    const QString id = card->cardData().id;
    m_meta[id].everywhere = on;
    decorate(id);
    contentChanged();
    refreshActionBar();
    toast(on ? tr("Agora ela aparece na mesa de todos os projetos") : tr("Agora ela fica só neste projeto"));
}

void MesaPanel::trashCard(CardItem* card)
{
    if (!card) return;
    commit();
    MesaItem m = itemOf(card);
    const bool empty = (m.card.type == QStringLiteral("note") || m.card.type == QStringLiteral("text"))
                    && m.card.title.trimmed().isEmpty() && m.card.content.trimmed().isEmpty();
    m_meta.remove(m.card.id);
    m_scene->removeCard(m.card.id);
    if (!empty) {   // folha em branco não tem o que guardar
        m.trashedAt = QDateTime::currentMSecsSinceEpoch();
        m_trash.prepend(m);
    }
    refreshTools();
    refreshActionBar();
    contentChanged();
    toast(empty ? tr("Folha em branco jogada fora") : tr("Foi pra lixeira da mesa"), [this, m]() { putBack(m); });
}

void MesaPanel::putBack(const MesaItem& in)
{
    commit();
    MesaItem m = in;
    m.trashedAt = 0;
    m_trash.erase(std::remove_if(m_trash.begin(), m_trash.end(),
                                 [&](const MesaItem& x) { return x.card.id == m.card.id; }), m_trash.end());
    if (m_scene->findCard(m.card.id)) return;
    CardItem* c = addItem(m);
    m_view->raiseCard(c);
    m_scene->selectOnlyCard(c);
    refreshTools();
    contentChanged();
    refreshActionBar();
}

void MesaPanel::moveOut(CardItem* card, bool toLousa)
{
    if (!card) return;
    commit();
    const MesaItem m = itemOf(card);
    QString newId;
    if (toLousa) {
        if (sendToLousa) newId = sendToLousa(m.card);
    } else if (sendToPensario) {
        if (m.card.title.trimmed().isEmpty() && m.card.content.trimmed().isEmpty()) {
            toast(tr("A nota está vazia"));
            return;
        }
        const QColor pc = m.card.type == QStringLiteral("text") ? padPaper(0) : m.card.color;
        newId = sendToPensario(pc.name(), m.card.title.trimmed(), m.card.content);
    }
    if (newId.isEmpty()) { toast(tr("Não deu pra mandar a nota agora")); return; }
    m_meta.remove(m.card.id);
    m_scene->removeCard(m.card.id);
    refreshActionBar();
    contentChanged();
    toast(toLousa ? tr("Foi pra Lousa") : tr("Guardada no Pensário"), [this, m, newId, toLousa]() {
        if (toLousa) { if (takeFromLousa) takeFromLousa(newId); }
        else if (takeFromPensario) takeFromPensario(newId);
        putBack(m);
    });
}

void MesaPanel::openOrigin(const QString& cardId)
{
    const MesaOrigin o = m_meta.value(cardId).origin;
    if (!o.isValid()) return;
    RecentItem r;
    r.kind = o.kind; r.id = o.id; r.docKey = o.docKey; r.text = o.text; r.where = o.where;
    setOpen(false);
    if (openItem) openItem(r);
}

// ═════════════════════════════ Ferramentas ══════════════════════════════════

void MesaPanel::refreshTools()
{
    const int n = int(m_trash.size());
    m_trashBtn->setVisible(n > 0);
    m_trashBtn->setToolTip(n == 1 ? tr("Lixeira da mesa: 1 nota") : tr("Lixeira da mesa: %1 notas").arg(n));
}

void MesaPanel::showTrash()
{
    QMenu menu(this);
    QAction* head = menu.addAction(tr("Clique pra devolver à mesa"));
    head->setEnabled(false);
    menu.addSeparator();
    const QVector<MesaItem> items = m_trash;
    const int shown = qMin(14, int(items.size()));
    for (int i = 0; i < shown; ++i) {
        const CanvasCard& d = items[i].card;
        const bool photo = d.type == QStringLiteral("image");
        QString t = photo ? d.description : (d.title.trimmed().isEmpty() ? d.content : d.title);
        t = t.simplified();
        if (t.isEmpty()) t = photo ? tr("Foto sem legenda") : tr("Nota em branco");
        if (t.size() > 46) t = t.left(45).trimmed() + QChar(0x2026);
        t.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction* a = menu.addAction(QIcon(CardItem::renderPreview(d, QSize(22, 22), devicePixelRatioF())), t);
        a->setData(i);
    }
    if (items.size() > shown) menu.addAction(tr("e mais %1").arg(items.size() - shown))->setEnabled(false);
    menu.addSeparator();
    QAction* all = menu.addAction(tr("Devolver tudo"));
    QAction* wipe = menu.addAction(tr("Esvaziar a lixeira…"));
    PanelMotion::animateMenu(&menu);
    QAction* a = menu.exec(m_trashBtn->mapToGlobal(QPoint(0, m_trashBtn->height() + 4)));
    if (!a) return;
    if (a == all) {
        for (const MesaItem& m : items) putBack(m);
    } else if (a == wipe) {
        const auto r = QMessageBox::question(m_win, tr("Esvaziar a lixeira da mesa"),
            tr("As notas da lixeira somem de vez. Esvaziar mesmo assim?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes) return;
        m_trash.clear();
        refreshTools();
        contentChanged();
    } else if (a->data().isValid()) {
        putBack(items[a->data().toInt()]);
    }
}

void MesaPanel::setSurface(const QString& style, const QColor& color)
{
    const QColor oldInk = deskInk();
    m_style = style;
    m_color = color;
    const QColor ink = deskInk();
    if (ink != oldInk)   // texto solto que estava na tinta de antes acompanha o tampo novo
        for (CardItem* c : m_scene->cardItems())
            if (c->cardData().type == QStringLiteral("text") && c->cardData().color == oldInk) c->setCardColor(ink);
    m_scene->setSurface(style, color);
    const bool light = MesaSurface::isLight(style, color);
    for (QWidget* w : { m_photoBtn, m_surfaceBtn, m_tipsBtn, m_trashBtn, m_recBtn, m_homeBtn }) static_cast<DeskButton*>(w)->setLightDesk(light);
    QSettings st;
    st.setValue(QStringLiteral("mesa/surface"), style);
    st.setValue(QStringLiteral("mesa/color"), color.isValid() ? color.name() : QString());
}

void MesaPanel::showSurfacePicker()
{
    LousaBoardLook::Choice cur;
    cur.style = m_style;
    cur.color = m_color;
    LousaBoardLook::popupDesk(this, m_surfaceBtn->mapToGlobal(QPoint(m_surfaceBtn->width() / 2, m_surfaceBtn->height() + 6)),
                              cur, [this](const LousaBoardLook::Choice& c) { setSurface(c.style, c.color); });
    m_view->setFocus();
}

void MesaPanel::choosePhotos()
{
    const QStringList files = QFileDialog::getOpenFileNames(m_win, tr("Escolher imagem"), QString(),
                                                            tr("Imagens (*.png *.jpg *.jpeg *.bmp *.gif *.webp)"));
    for (const QString& f : files) addPhoto(QImage(f));
}

void MesaPanel::paste()
{
    const QMimeData* md = QApplication::clipboard()->mimeData();
    if (!md) return;
    const QStringList files = imageFiles(md);
    if (!files.isEmpty()) { for (const QString& f : files) addPhoto(QImage(f)); return; }
    if (md->hasImage()) { addPhoto(qvariant_cast<QImage>(md->imageData())); return; }
    const QString text = md->text().trimmed();
    if (text.isEmpty()) return;
    const QSizeF a = area();
    createNote(QColor(), toDesk(QPointF(a.width() * 0.36, a.height() * 0.30)), MesaOrigin(), QString(), text);
}

void MesaPanel::toast(const QString& text, const std::function<void()>& undoAction)
{
    m_toastText->setText(text);
    m_toastUndo = undoAction;
    m_toastBtn->setVisible(bool(undoAction));
    m_toast->layout()->activate();
    m_toast->adjustSize();
    m_toast->move((m_deskW - m_toast->width()) / 2, m_mh - m_toast->height() - 16);
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start(undoAction ? 6000 : 2600);
}

QColor MesaPanel::colorForKind(const QString& kind)
{
    if (kind == QStringLiteral("marker"))   return paper(0);
    if (kind == QStringLiteral("gancho"))   return paper(1);
    if (kind == QStringLiteral("comment"))  return paper(2);
    if (kind == QStringLiteral("dialogue")) return paper(3);
    return paper(4);
}

// ── A folha na mão ───────────────────────────────────────────────────────────

void MesaPanel::ghostStart(const CanvasCard& card, const QPoint& globalPos, const QPointF& grab)
{
    m_scene->setFocusItem(nullptr);
    m_scene->clearCardSelection();
    const qreal dpr = devicePixelRatioF();
    QGraphicsScene sc;
    auto* it = new CardItem(card);
    sc.addItem(it);
    it->setPos(0, 0);
    const QRectF src = it->sceneBoundingRect();
    QPixmap pm(QSize(qCeil(src.width() * dpr), qCeil(src.height() * dpr)));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    sc.render(&p, QRectF(QPointF(0, 0), src.size()), src);
    p.end();
    m_ghost->setPixmap(pm);
    m_ghost->resize(QSize(qCeil(src.width()), qCeil(src.height())));
    m_ghostGrab = grab;
    m_ghostPad = -src.topLeft();
    m_ghost->show();
    m_ghost->raise();
    ghostMove(globalPos);
}

void MesaPanel::ghostMove(const QPoint& globalPos)
{
    const QPointF p = QPointF(m_live->mapFromGlobal(globalPos)) - m_ghostGrab - m_ghostPad;
    m_ghost->move(p.toPoint());
}

bool MesaPanel::ghostDrop(const QPoint& globalPos, QPointF* topLeft)
{
    m_ghost->hide();
    const QPoint p = m_live->mapFromGlobal(globalPos);
    // De volta em cima da lista, ou fora da mesa: desistiu.
    if (!QRect(0, 0, m_deskW, m_mh).contains(p) || (m_recOpen && m_rec->geometry().contains(p))) return false;
    *topLeft = toDesk(QPointF(p) - m_ghostGrab);
    return true;
}

// ── Imagem arrastada de fora ─────────────────────────────────────────────────

void MesaPanel::dragEnterEvent(QDragEnterEvent* e)
{
    if (imageFiles(e->mimeData()).isEmpty()) return;
    e->acceptProposedAction();
    m_drop->show();
    m_drop->raise();
}

void MesaPanel::dragMoveEvent(QDragMoveEvent* e) { e->acceptProposedAction(); }
void MesaPanel::dragLeaveEvent(QDragLeaveEvent*) { m_drop->hide(); }

void MesaPanel::dropEvent(QDropEvent* e)
{
    m_drop->hide();
    int i = 0;
    for (const QString& f : imageFiles(e->mimeData())) {
        const QPointF at = toDesk(e->position() + QPointF(i * 46, i * 28));
        addPhoto(QImage(f), &at);
        ++i;
    }
    e->acceptProposedAction();
}
