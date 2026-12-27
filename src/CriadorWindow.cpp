#include "CriadorWindow.h"

#include "ConstrutorStore.h"
#include "SystemKit.h"
#include "CriadorGalaxy.h"
#include "CriadorMap.h"
#include "RealPanel.h"
#include "RealWorld.h"
#include "CriadorStrip.h"
#include "CriadorTree.h"

#include "ArticlePane.h"
#include "WorldViews.h"
#include "ColorPopover.h"
#include "ImageCropDialog.h"
#include <QStackedWidget>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QKeyEvent>
#include <QSplitter>

#include "FlowLayout.h"
#include "BondTypes.h"
#include "ProjectModel.h"
#include "TerritorioStore.h"
#include "Theme.h"
#include "carto/CartoStore.h"

#include <QApplication>
#include <QBuffer>
#include <QFileDialog>
#include <QImageReader>
#include <QStandardPaths>
#include <QComboBox>
#include <QEvent>
#include <QEnterEvent>
#include <QResizeEvent>
#include <QGraphicsOpacityEffect>
#include <QLocale>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QCompleter>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <algorithm>
#include <functional>

using K = WorldStore::Kind;
using namespace WorldSchema;

namespace {

const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }

constexpr int kRailOpen = 190, kRailShut = 58, kListOpen = 250, kListShut = 62;

QString fmtNumber(qint64 n) { return QLocale().toString(n); }

// ---------------------------------------------------------------- régua do ano

} // namespace

// a alça do canto do minimapa (Pe, 01/12: "coloca um resize no canto dele"): arrasta largura e altura juntas
class MapGrip : public QWidget {
public:
    std::function<void()> onPress, onRelease, onReset;
    std::function<void(QPoint)> onDrag;
    bool up = false;   // o minimapa em cima: a alça mora embaixo, à direita; embaixo: em cima, à direita
    explicit MapGrip(QWidget* parent) : QWidget(parent)
    {
        setFixedSize(18, 18);
        setToolTip(QCoreApplication::translate("CriadorWindow", "Arraste pra mudar o tamanho do minimapa (dois cliques: volta ao padrão)"));
    }
    void setUp(bool u) { up = u; setCursor(u ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor); update(); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // um cantinho escuro e três riscos claros na diagonal do canto
        QPainterPath bg;
        if (up) { bg.moveTo(width(), 0); bg.lineTo(width(), height()); bg.lineTo(0, height()); }
        else { bg.moveTo(0, 0); bg.lineTo(width(), 0); bg.lineTo(width(), height()); }
        bg.closeSubpath();
        p.fillPath(bg, QColor(10, 12, 14, m_hover || m_drag ? 170 : 120));
        p.setPen(QPen(QColor(240, 236, 226, m_hover || m_drag ? 235 : 170), 1.3, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 3; i++) {
            const double o = 5 + i * 4.0;
            if (up) p.drawLine(QPointF(width() - 2, height() - o), QPointF(width() - o, height() - 2));
            else p.drawLine(QPointF(width() - o, 2), QPointF(width() - 2, o));
        }
    }
    void enterEvent(QEnterEvent*) override { m_hover = true; update(); }
    void leaveEvent(QEvent*) override { m_hover = false; update(); }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_drag = true; m_from = e->globalPosition().toPoint();
        if (onPress) onPress();
    }
    void mouseMoveEvent(QMouseEvent* e) override { if (m_drag && onDrag) onDrag(e->globalPosition().toPoint() - m_from); }
    void mouseReleaseEvent(QMouseEvent*) override { if (m_drag) { m_drag = false; update(); if (onRelease) onRelease(); } }
    void mouseDoubleClickEvent(QMouseEvent*) override { if (onReset) onReset(); }
private:
    bool m_hover = false, m_drag = false;
    QPoint m_from;
};

class YearRuler : public QWidget {
public:
    std::function<void(int)> onChange;
    explicit YearRuler(QWidget* parent) : QWidget(parent)
    {
        setMinimumHeight(36);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setToolTip(QCoreApplication::translate("CriadorWindow", "Arraste pra mudar o ano do mundo"));
    }
    void setRange(int lo, int hi) { m_lo = lo; m_hi = qMax(lo + 1, hi); update(); }
    void setValue(int v) { m_v = qBound(m_lo, v, m_hi); update(); }
    void setMarks(const QList<int>& ticks, const QList<QPair<int, int>>& bands) { m_ticks = ticks; m_bands = bands; update(); }
    int value() const { return m_v; }

protected:
    qreal xOf(int y) const { const qreal pad = 9; return pad + (width() - 2 * pad) * (y - m_lo) / qreal(m_hi - m_lo); }
    int yearAt(qreal x) const { const qreal pad = 9; return qBound(m_lo, int(qRound(m_lo + (x - pad) / (width() - 2 * pad) * (m_hi - m_lo))), m_hi); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal cy = height() / 2.0 - 2;
        QColor line = tc(th().textMuted); line.setAlphaF(.35);
        p.setPen(Qt::NoPen);
        p.setBrush(line);
        p.drawRoundedRect(QRectF(xOf(m_lo), cy - 2, xOf(m_hi) - xOf(m_lo), 4), 2, 2);
        for (const auto& b : m_bands) {
            QColor war(224, 96, 79, 160);
            p.setBrush(war);
            p.drawRoundedRect(QRectF(xOf(b.first), cy - 2, qMax(2.0, xOf(b.second) - xOf(b.first)), 4), 2, 2);
        }
        QColor tick = tc(th().textMuted); tick.setAlphaF(.7);
        p.setBrush(tick);
        for (int t : m_ticks) if (t >= m_lo && t <= m_hi) p.drawRoundedRect(QRectF(xOf(t) - 1, cy + 7, 2, 7), 1, 1);
        const QColor acc = tc(th().accentDefault);
        p.setBrush(acc);
        p.setPen(QPen(tc(th().panelBackground), 3));
        p.drawEllipse(QPointF(xOf(m_v), cy), 8.5, 8.5);
    }
    void mousePressEvent(QMouseEvent* e) override { drag(e->position().x()); }
    void mouseMoveEvent(QMouseEvent* e) override { if (e->buttons() & Qt::LeftButton) drag(e->position().x()); }
    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right) {
            const int step = (e->modifiers() & Qt::ShiftModifier) ? 10 : 1;
            change(m_v + (e->key() == Qt::Key_Left ? -step : step));
            return;
        }
        QWidget::keyPressEvent(e);
    }
    void wheelEvent(QWheelEvent* e) override { change(m_v + (e->angleDelta().y() > 0 ? 1 : -1)); }

private:
    void drag(qreal x) { change(yearAt(x)); }
    void change(int v)
    {
        v = qBound(m_lo, v, m_hi);
        if (v == m_v) return;
        m_v = v;
        update();
        if (onChange) onChange(v);
    }
    int m_lo = 0, m_hi = 100, m_v = 50;
    QList<int> m_ticks;
    QList<QPair<int, int>> m_bands;
};

namespace {

// ---------------------------------------------------------------- faixa do topo

class Banner : public QWidget {
public:
    // Casa nova (01/12): a faixa volta a ser só da imagem; o mapa mora no minimapa.
    Banner(const QImage& img, QWidget* parent) : QWidget(parent), m_img(img)
    {
        setMinimumHeight(m_img.isNull() ? 0 : 250);
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        if (m_img.isNull()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QRect src;
        const QImage s = scaledArt(&src);
        p.drawImage(rect(), s, src);
        const QColor bg = tc(th().appBackground);
        QLinearGradient g(0, 0, 0, height());
        QColor c0 = bg; c0.setAlphaF(0);
        QColor c1 = bg; c1.setAlphaF(.3);
        QColor c2 = bg; c2.setAlphaF(.88);
        g.setColorAt(0, c0);
        g.setColorAt(.42, c1);
        g.setColorAt(.8, c2);
        g.setColorAt(1, bg);
        p.fillRect(rect(), g);
    }
private:
    // a arte cobrindo a faixa (o recorte fica um terço pra cima do meio, como sempre)
    QImage scaledArt(QRect* src) const
    {
        const QSize target = size() * devicePixelRatioF();
        if (m_scaled.isNull() || m_scaledFor != target) {
            m_scaled = m_img.scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            m_scaledFor = target;
        }
        *src = QRect((m_scaled.width() - target.width()) / 2, (m_scaled.height() - target.height()) / 3, target.width(), target.height());
        return m_scaled;
    }
    QImage m_img;
    mutable QImage m_scaled;
    mutable QSize m_scaledFor;
};

// ---------------------------------------------------------------- barra de reinado

class ReignBar : public QWidget {
public:
    struct Seg { int from; int to; QColor color; QString text; bool on; QString key; };
    std::function<void(const QString&)> onClick;
    ReignBar(QList<Seg> segs, int lo, int hi, int year, QWidget* parent)
        : QWidget(parent), m_segs(std::move(segs)), m_lo(lo), m_hi(qMax(lo + 1, hi)), m_year(year)
    {
        setFixedHeight(46);
        setMinimumWidth(220);
        setMaximumWidth(460);
        setMouseTracking(true);
    }
protected:
    qreal x(int y) const { return width() * qBound(0.0, (y - m_lo) / qreal(m_hi - m_lo), 1.0); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF bar(0, 0, width(), 28);
        QPainterPath clip;
        clip.addRoundedRect(bar, 6, 6);
        p.fillPath(clip, tc(th().inputBackground));
        p.save();
        p.setClipPath(clip);
        QFont f = font(); f.setPixelSize(11); f.setBold(true); p.setFont(f);
        for (const auto& s : m_segs) {
            const QRectF r(x(s.from), 3, qMax(3.0, x(s.to) - x(s.from)), 22);
            QColor c = s.color; c.setAlphaF(s.on ? 1.0 : .5);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawRoundedRect(r, 4, 4);
            p.setPen(QColor(28, 27, 25));
            p.drawText(r.adjusted(5, 0, -3, 0), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(s.text, Qt::ElideRight, int(r.width()) - 6));
        }
        p.setPen(QPen(tc(th().textPrimary), 2));
        p.drawLine(QPointF(x(m_year), 0), QPointF(x(m_year), 28));
        p.restore();
        QFont a = font(); a.setPixelSize(11); p.setFont(a);
        QColor muted = tc(th().textMuted); muted.setAlphaF(.8);
        p.setPen(muted);
        const int step = qMax(1, (m_hi - m_lo) / 4 / 10 * 10);
        for (int y = (m_lo / step + 1) * step; y < m_hi; y += step)
            p.drawText(QRectF(x(y) - 20, 30, 40, 14), Qt::AlignCenter, QString::number(y));
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        for (const auto& s : m_segs)
            if (e->position().x() >= x(s.from) && e->position().x() <= x(s.to) && e->position().y() < 28) {
                if (onClick) onClick(s.key);
                return;
            }
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        for (const auto& s : m_segs)
            if (e->position().x() >= x(s.from) && e->position().x() <= x(s.to) && e->position().y() < 28) {
                setCursor(Qt::PointingHandCursor);
                setToolTip(s.text);
                return;
            }
        unsetCursor();
    }
private:
    QList<Seg> m_segs;
    int m_lo, m_hi, m_year;
};

// ---------------------------------------------------------------- pontinho de cor

class Dot : public QWidget {
public:
    Dot(const QColor& c, QWidget* parent) : QWidget(parent), m_c(c) { setFixedSize(8, 8); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(m_c);
        p.drawEllipse(rect());
    }
private:
    QColor m_c;
};

// Linha da ficha que mostra × e + só com o mouse em cima (pedido do Pe: "muita pílula").
class HoverRow : public QWidget {
public:
    using QWidget::QWidget;
    QList<QPointer<QWidget>> hoverOnly;
protected:
    void enterEvent(QEnterEvent*) override { for (auto& w : hoverOnly) if (w) w->setVisible(true); }
    void leaveEvent(QEvent*) override { for (auto& w : hoverOnly) if (w && !w->hasFocus()) w->setVisible(false); }
};

QFont serif(int px, bool bold = true)
{
    QFont f(QStringLiteral("Georgia"));
    f.setPixelSize(px);
    f.setBold(bold);
    return f;
}

} // namespace

// Uma linha da lista, pintada (retrato, nome e subtítulo). Antes cada linha era um punhado de widgets: com 300
// fichas a lista travava. O retrato só é feito quando a linha aparece.
namespace {
enum RowRole { RowName = Qt::UserRole + 1, RowSub, RowDim, RowFace, RowHead };   // RowHead: 1 = título do grupo, 2 = "Nenhum ainda."
class RowPainter : public QStyledItemDelegate {
public:
    RowPainter(QObject* parent, std::function<QPixmap(const QString&)> face, std::function<bool()> wide) : QStyledItemDelegate(parent), m_face(std::move(face)), m_wide(std::move(wide)) {}
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (const int head = index.data(RowHead).toInt()) {
            // os grupos da lista (Mundo real: "Do mundo real" / "Inventados")
            if (!m_wide()) return;
            QFont f = option.font;
            f.setPixelSize(head == 1 ? 11 : 12);
            f.setWeight(head == 1 ? QFont::DemiBold : QFont::Normal);
            f.setItalic(head == 2);
            p->save();
            p->setFont(f);
            p->setPen(tc(th().textMuted));
            const QRect r = option.rect.adjusted(12, 0, -8, head == 1 ? -3 : 0);
            p->drawText(r, (head == 1 ? Qt::AlignBottom : Qt::AlignVCenter) | Qt::AlignLeft | Qt::TextSingleLine, index.data(RowName).toString());
            p->restore();
            return;
        }
        QStyledItemDelegate::paint(p, option, index);   // o fundo (seleção e mouse em cima) é do tema
        QPixmap face = index.data(RowFace).value<QPixmap>();
        if (face.isNull()) {
            face = m_face(index.data(Qt::UserRole).toString());
            const QSignalBlocker quiet(const_cast<QAbstractItemModel*>(index.model()));
            const_cast<QAbstractItemModel*>(index.model())->setData(index, face, RowFace);
        }
        const QRect r = option.rect;
        p->save();
        if (index.data(RowDim).toBool()) p->setOpacity(p->opacity() * .5);
        p->drawPixmap(r.left() + 8, r.top() + (r.height() - 32) / 2, face);
        if (m_wide()) {
            QFont fn = option.font, fs = option.font;
            fn.setPixelSize(14);
            fn.setWeight(QFont::DemiBold);
            fs.setPixelSize(12);
            const QFontMetrics mn(fn), ms(fs);
            const QString name = index.data(RowName).toString(), sub = index.data(RowSub).toString();
            const int x = r.left() + 50, w = r.right() - 8 - x + 1;
            const double free = (34 - mn.height() - ms.height()) / 2.0;
            const QRectF nr(x, r.top() + 6, w, mn.height() + free), sr(x, nr.bottom(), w, ms.height() + free);
            p->setFont(fn);
            p->setPen(tc(th().textPrimary));
            p->drawText(sub.isEmpty() ? QRectF(x, r.top() + 6, w, 34) : nr, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, mn.elidedText(name, Qt::ElideRight, w));
            if (!sub.isEmpty()) {
                p->setFont(fs);
                p->setPen(tc(th().textMuted));
                p->drawText(sr, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, ms.elidedText(sub, Qt::ElideRight, w));
            }
        }
        p->restore();
    }

private:
    std::function<QPixmap(const QString&)> m_face;
    std::function<bool()> m_wide;
};
} // namespace

// ================================================================ janela

CriadorWindow::CriadorWindow(const WorldCatalog::Sources& sources, QWidget* parent)
    : QWidget(parent, Qt::Window), m_catalog(sources)
{
    setObjectName(QStringLiteral("crWindow"));
    setWindowTitle(tr("Criador de Mundos"));
    setMinimumSize(980, 600);
    resize(1360, 860);
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(0);
    connect(m_refreshTimer, &QTimer::timeout, this, &CriadorWindow::refreshAll);
    m_collapseTimer = new QTimer(this);
    m_collapseTimer->setSingleShot(true);
    connect(m_collapseTimer, &QTimer::timeout, this, [this]() { setCollapsed(m_pendingCollapse); });
    buildUi();
    setupGalaxy();
    applyTheme();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, [this]() { applyTheme(); refreshAll(); });
    setSources(sources);
}

void CriadorWindow::setSources(const WorldCatalog::Sources& sources)
{
    if (m_article) { m_article->flush(); m_article->setOwner(QString()); }
    flushGalaxy();
    closeLive(sources.root);
    m_catalog.setSources(sources);
    if (m_map) m_map->setProject(sources.root, sources.places);
    m_book.invalidateNames();
    connectSources();
    m_selected.clear();
    m_yearTouched = false;
    m_year = m_catalog.defaultYear();
    m_treeRow.clear();
    m_galaxy->setProject(sources.root, sources.places, sources.world);
    syncGalaxyMode();
    refreshAll();
}

void CriadorWindow::connectSources()
{
    for (const auto& c : m_sourceConnections) disconnect(c);
    m_sourceConnections.clear();
    const auto& s = m_catalog.sources();
    if (s.world) m_sourceConnections << connect(s.world, &WorldStore::changed, this, &CriadorWindow::scheduleRefresh);
    if (s.places) m_sourceConnections << connect(s.places, &TerritorioStore::changed, this, &CriadorWindow::scheduleRefresh);
    if (s.systems) m_sourceConnections << connect(s.systems, &ConstrutorStore::changed, this, &CriadorWindow::scheduleRefresh);
    if (s.project) {
        m_sourceConnections << connect(s.project, &ProjectModel::drawersChanged, this, &CriadorWindow::scheduleRefresh);
        m_sourceConnections << connect(s.project, &ProjectModel::characterBondsChanged, this, &CriadorWindow::scheduleRefresh);
    }
}

void CriadorWindow::scheduleRefresh()
{
    if (isVisible()) m_refreshTimer->start();
}

void CriadorWindow::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    // a galáxia é dos dois: quem sai de foco grava, quem entra lê de novo
    if (event->type() == QEvent::ActivationChange && m_galaxy) {
        if (!isActiveWindow()) m_galaxy->flush();
        else QTimer::singleShot(0, this, [this]() { m_galaxy->refresh(); syncGalaxyMode(); });   // o Qt avisa quem entra antes de quem sai
    }
    // voltou pro Criador (o Mapa grande pode ter gravado): o mapa da faixa lê de novo se mudou
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && m_map) {
        const bool before = m_map->available();
        m_map->reloadIfChanged();
        if (m_map->available() != before) QTimer::singleShot(0, this, &CriadorWindow::rebuildPage);
    }
}

void CriadorWindow::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_galaxy) { m_galaxy->refresh(); syncGalaxyMode(); }
    if (m_map) {
        // o Mapa pode ter gravado enquanto o Criador estava fechado
        const bool before = m_map->available();
        m_map->reloadIfChanged();
        if (m_map->available() != before) QTimer::singleShot(0, this, &CriadorWindow::rebuildPage);
    }
    if (!m_leftInit) {
        m_leftInit = true;
        QTimer::singleShot(0, this, &CriadorWindow::applyLeftSizes);   // a altura gravada do minimapa
    }
    if (!m_splitInit) {
        m_splitInit = true;
        // Sem posição salva: o texto ganha um pouco mais que a ficha.
        if (QSettings().value(QStringLiteral("criador/split")).toByteArray().isEmpty()) {
            const int total = qMax(800, m_split->width());
            m_split->setSizes({total * 45 / 100, total - total * 45 / 100});
        }
    }
    refreshAll();
}

void CriadorWindow::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- barra do alto: nome do mundo + régua do ano
    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("crBar"));
    auto* bl = new QHBoxLayout(bar);
    bl->setContentsMargins(18, 10, 18, 10);
    bl->setSpacing(18);
    m_worldName = new QLabel(bar);
    m_worldName->setObjectName(QStringLiteral("crWorldName"));
    m_worldName->setFont(serif(20));
    m_worldName->hide();
    // O nome do mundo abre o painel do mundo (nome, ano de referência, população total).
    m_worldBtn = new QToolButton(bar);
    m_worldBtn->setObjectName(QStringLiteral("crWorldBtn"));
    m_worldBtn->setFont(serif(20));
    m_worldBtn->setCursor(Qt::PointingHandCursor);
    m_worldBtn->setToolTip(tr("Dados do mundo"));
    connect(m_worldBtn, &QToolButton::clicked, this, &CriadorWindow::openWorldPanel);
    bl->addWidget(m_worldBtn);
    m_yearLabel = new QLabel(bar);
    m_yearLabel->setObjectName(QStringLiteral("crYear"));
    m_yearLabel->setFont(serif(23));
    m_yearLabel->setMinimumWidth(120);
    m_ruler = new YearRuler(bar);
    m_ruler->onChange = [this](int v) { m_yearTouched = true; setYear(v); };
    bl->addWidget(m_worldName);
    bl->addWidget(m_yearLabel);
    bl->addWidget(m_ruler, 1);
    // "Segredos à vista" / "Como o leitor vê": mostra o mundo como sai na bíblia exportada.
    m_readerBtn = new QToolButton(bar);
    m_readerBtn->setObjectName(QStringLiteral("crReader"));
    m_readerBtn->setCheckable(true);
    m_readerBtn->setCursor(Qt::PointingHandCursor);
    m_readerBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_readerBtn, &QToolButton::toggled, this, &CriadorWindow::setReaderMode);
    bl->addWidget(m_readerBtn);
    root->addWidget(bar);

    auto* body = new QWidget(this);
    m_body = body;
    auto* hl = new QHBoxLayout(body);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(0);

    // ---- coluna da esquerda: [barra dos tipos + lista] e o minimapa (casa nova, 01/12),
    //      um em cima do outro numa divisória que arrasta
    m_leftSplit = new QSplitter(Qt::Vertical, body);
    m_leftSplit->setObjectName(QStringLiteral("crLeftSplit"));
    m_leftSplit->setChildrenCollapsible(false);
    m_leftSplit->setHandleWidth(7);
    m_nav = new QWidget(m_leftSplit);
    m_nav->setObjectName(QStringLiteral("crNav"));
    m_nav->setMinimumHeight(200);
    auto* navl = new QHBoxLayout(m_nav);
    navl->setContentsMargins(0, 0, 0, 0);
    navl->setSpacing(0);

    // ---- barra dos tipos
    m_rail = new QWidget(m_nav);
    m_rail->setObjectName(QStringLiteral("crRail"));
    m_rail->setFixedWidth(kRailOpen);
    m_railLayout = new QVBoxLayout(m_rail);
    m_railLayout->setContentsMargins(8, 10, 8, 10);
    m_railLayout->setSpacing(2);
    navl->addWidget(m_rail);

    // ---- lista
    m_listPane = new QWidget(m_nav);
    m_listPane->setObjectName(QStringLiteral("crList"));
    m_listPane->setFixedWidth(kListOpen);
    auto* ll = new QVBoxLayout(m_listPane);
    ll->setContentsMargins(0, 0, 0, 0);
    ll->setSpacing(0);
    m_listHead = new QWidget(m_listPane);
    auto* lh = new QHBoxLayout(m_listHead);
    lh->setContentsMargins(10, 10, 10, 10);
    lh->setSpacing(8);
    m_search = new QLineEdit(m_listHead);
    m_search->setObjectName(QStringLiteral("crSearch"));
    m_search->setPlaceholderText(tr("Buscar"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& t) { m_filter = t; rebuildList(); });
    m_newBtn = new QToolButton(m_listHead);
    m_newBtn->setObjectName(QStringLiteral("crNew"));
    m_newBtn->setText(tr("+ Novo"));
    m_newBtn->setCursor(Qt::PointingHandCursor);
    connect(m_newBtn, &QToolButton::clicked, this, &CriadorWindow::createNew);
    lh->addWidget(m_search, 1);
    lh->addWidget(m_newBtn);
    ll->addWidget(m_listHead);
    m_list = new QListWidget(m_listPane);
    m_list->setObjectName(QStringLiteral("crListView"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSpacing(1);
    m_list->setUniformItemSizes(true);
    m_list->setItemDelegate(new RowPainter(m_list, [this](const QString& id) {
        if (m_kind == K::Place && realMode()) if (const real::Item* it = realItem(id)) return realSwatch(*it, 32);
        const auto e = m_catalog.entry(m_kind, id);
        return e ? m_catalog.portrait(*e, 32, devicePixelRatioF(), m_year) : QPixmap();
    }, [this]() { return !m_collapsed; }));
    // Ctrl/Shift+clique escolhem várias (pra mandar pra lixeira de uma vez); o clique simples abre a ficha
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        if (it->data(RowHead).toInt()) return;
        if (QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) return;
        m_selected = it->data(Qt::UserRole).toString();
        rebuildList();
        rebuildPage();
        if (m_view != QStringLiteral("ficha")) rebuildView();
    });
    ll->addWidget(m_list, 1);
    m_trashBtn = new QToolButton(m_listPane);
    m_trashBtn->setObjectName(QStringLiteral("crTrash"));
    m_trashBtn->setCursor(Qt::PointingHandCursor);
    m_trashBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_trashBtn, &QToolButton::clicked, this, &CriadorWindow::showTrashMenu);
    ll->addWidget(m_trashBtn);
    // botão direito numa ficha: renomear, tirar do mapa (mundo real) e mandar pra lixeira (nada se apaga de vez).
    // Com várias escolhidas (Ctrl/Shift+clique), o menu vale pra todas.
    const auto chosen = [this]() {
        QStringList ids;
        for (QListWidgetItem* x : m_list->selectedItems())
            if (!x->data(RowHead).toInt() && !x->data(Qt::UserRole).toString().isEmpty()) ids << x->data(Qt::UserRole).toString();
        return ids;
    };
    const auto trashable = [](K kind) {
        return WorldStore::isOwnKind(kind) || kind == K::System || kind == K::Place || kind == K::Character || kind == K::Item;
    };
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QListWidget::customContextMenuRequested, this, [this, chosen, trashable](const QPoint& pos) {
        QListWidgetItem* it = m_list->itemAt(pos);
        if (!it) return;
        const QString id = it->data(Qt::UserRole).toString();
        if (id.isEmpty() || it->data(RowHead).toInt()) return;   // título de grupo
        const K kind = m_kind;
        QStringList ids = chosen();
        if (!ids.contains(id)) {   // botão direito fora da seleção: vale só ela
            m_list->clearSelection();
            it->setSelected(true);
            ids = QStringList{ id };
        }
        if (!WorldCatalog::canRename(kind) && !trashable(kind)) return;
        QMenu menu(m_list);
        if (ids.size() == 1 && WorldCatalog::canRename(kind))
            menu.addAction(tr("Renomear"), this, [this, id]() { m_selected = id; refreshAll(); focusName(); });
        if (kind == K::Place && realMode()) {
            QStringList onMap;
            for (const QString& x : ids) if (realItem(x)) onMap << x;
            if (!onMap.isEmpty())
                menu.addAction(onMap.size() == 1 ? tr("Tirar do mapa") : tr("Tirar %n do mapa", nullptr, int(onMap.size())), this, [this, onMap]() {
                    if (auto* rp = m_map ? m_map->realPanel() : nullptr) for (const QString& x : onMap) rp->removePlace(x);
                });
        }
        if (trashable(kind)) {
            menu.addSeparator();
            menu.addAction(ids.size() == 1 ? tr("Mandar pra lixeira") : tr("Mandar %n pra lixeira", nullptr, int(ids.size())),
                           this, [this, ids, kind]() { trashEntries(kind, ids); });
        }
        menu.exec(m_list->viewport()->mapToGlobal(pos));
    });
    // Delete com a lista em foco: o mesmo "Mandar pra lixeira"
    auto* del = new QShortcut(QKeySequence::Delete, m_list);
    del->setContext(Qt::WidgetShortcut);
    connect(del, &QShortcut::activated, this, [this, chosen, trashable]() {
        const QStringList ids = chosen();
        if (!ids.isEmpty() && trashable(m_kind)) trashEntries(m_kind, ids);
    });
    m_noMap = new QWidget(m_listPane);
    m_noMap->setObjectName(QStringLiteral("crNoMap"));
    m_noMap->setAttribute(Qt::WA_StyledBackground);
    {
        auto* nv = new QVBoxLayout(m_noMap);
        nv->setContentsMargins(14, 12, 14, 14);
        nv->setSpacing(8);
        auto* nt = new QLabel(tr("Este mundo ainda não tem mapa."), m_noMap);
        nt->setObjectName(QStringLiteral("crMuted"));
        nt->setWordWrap(true);
        auto* nb = new QToolButton(m_noMap);
        nb->setObjectName(QStringLiteral("crNew"));
        nb->setText(tr("Criar mapa"));
        nb->setCursor(Qt::PointingHandCursor);
        nb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(nb, &QToolButton::clicked, this, &CriadorWindow::newMapWindow);
        nv->addWidget(nt);
        nv->addWidget(nb);
    }
    m_noMap->hide();
    ll->insertWidget(ll->indexOf(m_trashBtn), m_noMap);
    navl->addWidget(m_listPane);
    m_leftSplit->addWidget(m_nav);
    buildMapDock(m_leftSplit);
    m_leftSplit->addWidget(m_mapDock);
    m_leftSplit->setStretchFactor(0, 1);
    m_leftSplit->setStretchFactor(1, 0);
    connect(m_leftSplit, &QSplitter::splitterMoved, this, [this]() {
        if (m_mapDock->isVisible()) QSettings().setValue(QStringLiteral("criador/minimapH"), m_mapDock->height());
    });
    // dois cliques: o minimapa volta ao tamanho padrão (as duas alças: a ordem troca com "em cima")
    m_leftSplit->handle(0)->installEventFilter(this);
    m_leftSplit->handle(1)->installEventFilter(this);
    m_mapUp = QSettings().value(QStringLiteral("criador/minimapUp"), false).toBool();
    setMapUp(m_mapUp);
    hl->addWidget(m_leftSplit);

    // ---- conteúdo
    m_main = new QWidget(body);
    m_main->setObjectName(QStringLiteral("crMain"));
    auto* ml = new QVBoxLayout(m_main);
    ml->setContentsMargins(0, 0, 0, 0);
    ml->setSpacing(0);
    // abas no alto do conteúdo, como no Lab
    m_tabs = new QWidget(m_main);
    m_tabs->setObjectName(QStringLiteral("crTabs"));
    m_tabs->setLayout(new QHBoxLayout);
    m_tabs->layout()->setContentsMargins(14, 8, 14, 0);
    m_tabs->layout()->setSpacing(2);
    ml->addWidget(m_tabs);
    m_stack = new QStackedWidget(m_main);
    ml->addWidget(m_stack, 1);
    m_fichaPage = new QWidget(m_stack);
    auto* fl = new QVBoxLayout(m_fichaPage);
    fl->setContentsMargins(0, 0, 0, 0);
    fl->setSpacing(0);
    m_stack->addWidget(m_fichaPage);
    auto* headerHost = new QWidget(m_fichaPage);
    m_headerLayout = new QVBoxLayout(headerHost);
    m_headerLayout->setContentsMargins(0, 0, 0, 0);
    fl->addWidget(headerHost);
    // Ficha à esquerda, artigo à direita, divisória arrastável no meio (pedido do Pe).
    m_split = new QSplitter(Qt::Horizontal, m_fichaPage);
    m_split->setObjectName(QStringLiteral("crSplit"));
    m_split->setChildrenCollapsible(false);
    m_split->setHandleWidth(9);
    m_scroll = new QScrollArea(m_split);
    m_scroll->setObjectName(QStringLiteral("crScroll"));
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setMinimumWidth(320);
    m_article = new ArticlePane(&m_catalog, &m_book, m_split);
    m_article->setMinimumWidth(360);
    connect(m_article, &ArticlePane::navigateRequested, this, [this](const QString& key, const QString& art) {
        navigate(key);
        if (!art.isEmpty()) m_article->openArticle(art);
    });
    m_split->addWidget(m_scroll);
    m_split->addWidget(m_article);
    m_split->setStretchFactor(0, 1);
    m_split->setStretchFactor(1, 1);
    const QByteArray state = QSettings().value(QStringLiteral("criador/split")).toByteArray();
    if (!state.isEmpty()) m_split->restoreState(state);
    connect(m_split, &QSplitter::splitterMoved, this, [this]() {
        if (!m_inCarto) QSettings().setValue(QStringLiteral("criador/split"), m_split->saveState());   // o dossiê (em pé) não grava por cima
    });
    m_split->handle(1)->installEventFilter(this);   // dois cliques voltam ao meio a meio
    fl->addWidget(m_split, 1);

    // ---- aba Família
    m_famPage = new QWidget(m_stack);
    auto* fam = new QVBoxLayout(m_famPage);
    fam->setContentsMargins(24, 18, 24, 14);
    fam->setSpacing(6);
    auto* famHead = new QWidget(m_famPage);
    auto* fh = new QHBoxLayout(famHead);
    fh->setContentsMargins(0, 0, 0, 0);
    m_famTitle = new QLabel(tr("Árvore da família"), famHead);
    m_famTitle->setObjectName(QStringLiteral("crViewTitle"));
    m_famTitle->setFont(serif(24));
    m_famSub = new QLabel(famHead);
    m_famSub->setObjectName(QStringLiteral("crSub"));
    m_famSub->setTextFormat(Qt::RichText);
    connect(m_famSub, &QLabel::linkActivated, this, [this](const QString& href) { if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3)); });
    fh->addWidget(m_famTitle);
    fh->addStretch(1);
    fh->addWidget(m_famSub);
    fam->addWidget(famHead);
    m_famEmpty = new QLabel(m_famPage);
    m_famEmpty->setObjectName(QStringLiteral("crEmpty"));
    m_famEmpty->setWordWrap(true);
    fam->addWidget(m_famEmpty);
    m_famScroll = new QScrollArea(m_famPage);
    m_famScroll->setObjectName(QStringLiteral("crFamScroll"));
    m_famScroll->setFrameShape(QFrame::NoFrame);
    m_famScroll->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_family = new FamilyView(&m_catalog, m_famScroll);
    m_family->onOpen = [this](const QString& key) { navigate(key); };
    m_famScroll->setWidget(m_family);
    fam->addWidget(m_famScroll, 1);
    auto* famHint = new QLabel(tr("Apagado: já morreu no ano escolhido. Tracejado: ainda não nasceu. \"?\" na linha: falta a data de nascimento pra saber quem é o pai ou a mãe; um clique inverte."), m_famPage);
    famHint->setObjectName(QStringLiteral("crMuted"));
    famHint->setWordWrap(true);
    fam->addWidget(famHint);
    m_stack->addWidget(m_famPage);

    // ---- aba Facções
    m_facPage = new QWidget(m_stack);
    auto* fv = new QVBoxLayout(m_facPage);
    fv->setContentsMargins(24, 18, 24, 14);
    fv->setSpacing(8);
    auto* facHead = new QWidget(m_facPage);
    auto* fhl = new QHBoxLayout(facHead);
    fhl->setContentsMargins(0, 0, 0, 0);
    m_facTitle = new QLabel(facHead);
    m_facTitle->setObjectName(QStringLiteral("crViewTitle"));
    m_facTitle->setFont(serif(24));
    m_facSub = new QLabel(facHead);
    m_facSub->setObjectName(QStringLiteral("crSub"));
    fhl->addWidget(m_facTitle);
    fhl->addStretch(1);
    fhl->addWidget(m_facSub);
    fv->addWidget(facHead);
    auto* facBody = new QWidget(m_facPage);
    auto* fbl = new QHBoxLayout(facBody);
    fbl->setContentsMargins(0, 0, 0, 0);
    fbl->setSpacing(16);
    m_web = new FactionWeb(&m_catalog, facBody);
    m_web->onOpen = [this](const QString& key) { navigate(key); };
    fbl->addWidget(m_web, 3);
    m_facList = new QScrollArea(facBody);
    m_facList->setObjectName(QStringLiteral("crScroll"));
    m_facList->setFrameShape(QFrame::NoFrame);
    m_facList->setWidgetResizable(true);
    m_facList->setMinimumWidth(300);
    fbl->addWidget(m_facList, 2);
    fv->addWidget(facBody, 1);
    m_stack->addWidget(m_facPage);

    // ---- aba Calendário
    m_calPage = new QWidget(m_stack);
    auto* cal = new QVBoxLayout(m_calPage);
    cal->setContentsMargins(0, 0, 0, 0);
    m_calScroll = new QScrollArea(m_calPage);
    m_calScroll->setObjectName(QStringLiteral("crScroll"));
    m_calScroll->setFrameShape(QFrame::NoFrame);
    m_calScroll->setWidgetResizable(true);
    cal->addWidget(m_calScroll);
    m_stack->addWidget(m_calPage);

    // ---- aba Coerência
    m_coerPage = new QWidget(m_stack);
    auto* cl = new QVBoxLayout(m_coerPage);
    cl->setContentsMargins(0, 0, 0, 0);
    m_coerScroll = new QScrollArea(m_coerPage);
    m_coerScroll->setObjectName(QStringLiteral("crScroll"));
    m_coerScroll->setFrameShape(QFrame::NoFrame);
    m_coerScroll->setWidgetResizable(true);
    cl->addWidget(m_coerScroll);
    m_stack->addWidget(m_coerPage);

    // ---- Sistemas: aba Perfil do mundo e a vista "Novo sistema"
    for (auto [page, scroll] : {std::pair<QWidget**, QScrollArea**>{&m_perfPage, &m_perfScroll}, {&m_novoPage, &m_novoScroll}}) {
        *page = new QWidget(m_stack);
        auto* pv = new QVBoxLayout(*page);
        pv->setContentsMargins(0, 0, 0, 0);
        *scroll = new QScrollArea(*page);
        (*scroll)->setObjectName(QStringLiteral("crScroll"));
        (*scroll)->setFrameShape(QFrame::NoFrame);
        (*scroll)->setWidgetResizable(true);
        (*scroll)->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        pv->addWidget(*scroll);
        m_stack->addWidget(*page);
    }
    hl->addWidget(m_main, 1);
    root->addWidget(body, 1);

    // Recuo das barras (pedido do Pe): cursor parado no conteúdo recolhe,
    // voltar pra esquerda abre. A pausa evita abre-e-fecha ao cruzar a tela.
    m_main->setAttribute(Qt::WA_Hover);
    m_main->installEventFilter(this);
    m_rail->installEventFilter(this);
    m_listPane->installEventFilter(this);
}

void CriadorWindow::hideEvent(QHideEvent* event)
{
    if (m_article) m_article->flush();
    if (m_galaxy) m_galaxy->flush();
    QWidget::hideEvent(event);
}

bool CriadorWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (m_split && watched == m_split->handle(1) && event->type() == QEvent::MouseButtonDblClick) {
        if (m_inCarto) { m_split->setSizes({ 1, 1 }); return true; }
        const int total = m_split->width();
        m_split->setSizes({total / 2, total - total / 2});
        QSettings().setValue(QStringLiteral("criador/split"), m_split->saveState());
        return true;
    }
    if (m_leftSplit && (watched == m_leftSplit->handle(0) || watched == m_leftSplit->handle(1)) && event->type() == QEvent::MouseButtonDblClick) {
        QSettings().remove(QStringLiteral("criador/minimapH"));
        applyLeftSizes();
        return true;
    }
    if (m_strip && (watched == m_body || watched == m_stripSlot) && (event->type() == QEvent::Resize || event->type() == QEvent::Move || event->type() == QEvent::Show || event->type() == QEvent::Hide)) {
        if (watched == m_body) placeStrip();
        QTimer::singleShot(0, this, &CriadorWindow::placeStrip);   // depois que o layout se acomoda
    }
    if (watched == m_cartoMapHost && event->type() == QEvent::Resize) layoutCarto();
    if ((watched == m_mapDock || watched == m_mapBody) && (event->type() == QEvent::Resize || event->type() == QEvent::Move || event->type() == QEvent::Show)) placeMapGrip();
    if (event->type() == QEvent::Enter && (fixedLeft() || m_inCarto)) return QWidget::eventFilter(watched, event);   // nada recolhe
    if (event->type() == QEvent::Enter) {
        if (watched == m_main) { m_pendingCollapse = true; m_collapseTimer->start(260); }
        else if (watched == m_rail || watched == m_listPane) { m_pendingCollapse = false; m_collapseTimer->start(110); }
    }
    return QWidget::eventFilter(watched, event);
}

void CriadorWindow::setCollapsed(bool collapsed)
{
    if (fixedLeft() || m_inCarto) collapsed = false;   // com minimapa a coluna fica como no Lab
    if (m_collapsed == collapsed) return;
    m_collapsed = collapsed;
    const auto animate = [this](QPropertyAnimation*&, QWidget* w, int to) {
        auto* a = new QVariantAnimation(this);
        a->setDuration(320);
        a->setEasingCurve(QEasingCurve::OutCubic);
        a->setStartValue(w->width());
        a->setEndValue(to);
        connect(a, &QVariantAnimation::valueChanged, w, [w](const QVariant& v) { w->setFixedWidth(v.toInt()); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    };
    animate(m_railAnim, m_rail, collapsed ? kRailShut : kRailOpen);
    animate(m_listAnim, m_listPane, collapsed ? kListShut : kListOpen);
    m_listHead->setVisible(!collapsed);
    refreshTrashButton();
    for (auto* b : m_rail->findChildren<QToolButton*>(QStringLiteral("crKind")))
        b->setToolButtonStyle(collapsed ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    m_list->viewport()->update();   // recolhida, só os retratos
    if (auto* h = m_rail->findChild<QLabel*>(QStringLiteral("crRailTitle"))) h->setVisible(!collapsed);
}

void CriadorWindow::applyTheme()
{
    if (m_article) m_article->applyTheme();
    applyGalaxyTheme();
    const Theme::MiraTheme& t = th();
    if (m_map) m_map->setFrameColors(tc(t.appBackground), tc(t.textPrimary), tc(t.textMuted));
    setStyleSheet(QStringLiteral(
        "#crWindow{background:%1;}"
        "#crBar{background:%2;border-bottom:1px solid %5;}"
        "#crWorldName,#crYear{color:%3;}"
        "#crRail,#crList{background:%1;border-right:1px solid %5;}"
        "#crRailTitle{color:%4;font-size:12px;font-weight:600;padding:2px 10px 6px;}"
        "QToolButton#crKind{color:%4;background:transparent;border:0;border-radius:8px;padding:8px 10px;font-size:14px;text-align:left;}"
        "QToolButton#crKind:hover{background:%7;color:%3;}"
        "QToolButton#crKind:checked{background:%8;color:%3;}"
        "QLineEdit#crSearch{background:%9;border:1px solid %6;border-radius:8px;color:%3;padding:5px 9px;font-size:14px;}"
        "QLineEdit#crSearch:focus{border-color:%10;}"
        "QToolButton#crNew{background:%7;color:%3;border:0;border-radius:8px;padding:6px 10px;font-weight:600;}"
        "QLabel#crMapWait{background:%1;color:%4;font-size:13px;}"
        "QListWidget#crListView{background:transparent;border:0;outline:0;}"
        "QListWidget#crListView::item{border-radius:9px;margin:0 6px;}"
        "QListWidget#crListView::item:hover{background:%7;}"
        "QListWidget#crListView::item:selected{background:%8;}"
        "#crMain,#crScroll,#crPage,#crFamScroll{background:%1;}"
        "#crTabs{background:%1;border-bottom:1px solid %5;}"
        "QToolButton#crTab{background:transparent;border:0;color:%4;font-weight:600;font-size:13.5px;padding:8px 13px 9px;border-top-left-radius:8px;border-top-right-radius:8px;}"
        "QToolButton#crTab:hover{color:%3;} QToolButton#crTab:checked{color:%3;background:%2;}"
        "QToolButton#crMapBtn{background:transparent;border:1px solid %5;border-radius:8px;color:%4;font-weight:600;font-size:13px;padding:5px 11px;}"
        "QToolButton#crMapBtn:hover{border-color:%10;color:%3;}"
        "QWidget#crNoMap{border-top:1px solid %5;}"
        "QLabel#crViewTitle{color:%3;}"
        "#crFamScroll QWidget{background:transparent;}"
        "#crForm{background:%2;border:1px solid %5;border-radius:10px;}"
        "QToolButton#crWorldBtn{background:transparent;border:0;color:%3;border-radius:8px;padding:2px 8px;}"
        "QToolButton#crWorldBtn:hover{background:%7;}"
        "QToolButton#crReader{background:%2;border:1px solid %5;border-radius:8px;color:%4;font-size:13px;font-weight:600;padding:5px 10px;}"
        "QToolButton#crReader:hover{color:%3;}"
        "QToolButton#crReader:checked{color:#f0c3cf;border-color:rgba(217,143,165,0.5);background:rgba(217,143,165,0.12);}"
        "QToolButton#crLock{background:transparent;border:0;padding:4px 0 0 0;}"
        "QToolButton#crTrash{background:transparent;border:0;border-top:1px solid %5;color:%4;font-size:12.5px;padding:8px 12px;text-align:left;}"
        "QToolButton#crTrash:hover{color:%3;}"
        "QLabel#crToast{background:%2;color:%3;border:1px solid %10;border-radius:10px;padding:10px 14px;font-size:13.5px;}"
        "#crWorldPanel{background:%2;border:1px solid %6;border-radius:12px;}"
        "#crAlert{background:%2;border:1px solid %5;border-radius:12px;}"
        "#crWarn{background:rgba(224,96,79,0.12);border:1px solid rgba(224,96,79,0.35);border-radius:10px;}"
        "QLabel#crAlertTag{color:#e0604f;background:rgba(224,96,79,0.13);border-radius:6px;padding:2px 7px;font-size:11.5px;font-weight:700;}"
        "QLabel#crAlertText{color:%3;font-size:14px;}"
        "QLabel#crAllOk{color:%3;background:rgba(79,138,99,0.14);border:1px solid rgba(79,138,99,0.4);border-radius:12px;padding:14px 16px;}"
        "QLabel#crRules{color:%4;font-size:13px;border-top:1px solid %5;padding-top:12px;}"
        "QLabel#crChronYear{color:%4;font-size:12.5px;} QLabel#crChronText{color:%3;font-size:14px;}"
        "QLabel#crChronNow{color:%10;font-size:12.5px;font-weight:700;}"
        "QLabel#crName{color:%3;}"
        "QLineEdit#crNameEdit{color:%3;background:transparent;border:1px solid transparent;border-radius:6px;padding:0 4px;}"
        "QLineEdit#crNameEdit:hover{border-color:%6;} QLineEdit#crNameEdit:focus{border-color:%10;background:%9;}"
        "QLabel#crSub{color:%4;font-size:13px;}"
        "QLabel#crStatus{color:%3;font-size:14px;}"
        "QLabel#crSecTitle{color:%10;font-size:12px;font-weight:600;padding-top:6px;}"
        "#crSection{border-top:1px solid %5;}"
        "QLabel#crFieldLabel{color:%4;font-size:13px;padding-top:5px;}"
        "QLabel#crValue{color:%3;font-size:15px;padding:3px 0;}"
        "QLabel#crMuted,QLabel#crNote{color:%4;font-size:12.5px;}"
        "QLineEdit#crText{background:transparent;border:1px solid transparent;border-radius:6px;color:%3;padding:3px 6px;font-size:15px;}"
        "QLineEdit#crText:hover{border-color:%6;} QLineEdit#crText:focus{border-color:%10;background:%9;}"
        "QToolButton#crChip{background:transparent;border:0;color:%3;font-size:15px;padding:2px 0;}"
        "QToolButton#crChip:hover{color:%10;}"
        "QToolButton#crChipX{background:transparent;border:0;color:%4;font-size:14px;padding:0 3px;}"
        "QToolButton#crChipX:hover{color:#e0604f;}"
        "QLabel#crPeriod{color:%4;font-size:12px;}"
        "QLabel#crNow{color:%10;font-size:11px;font-weight:700;}"
        "QToolButton#crAdd{background:transparent;border:0;color:%10;font-weight:600;font-size:13.5px;padding:2px 0;}"
        "QToolButton#crAdd:hover{text-decoration:underline;}"
        // minimapa e Mesa do cartógrafo (casa nova, 01/12)
        "#crMapDock,#crMapHead,#crMapBody{background:%1;}"
        "QLabel#crMapTitle{color:%4;font-size:12.5px;font-weight:600;}"
        "QToolButton#crMapBtn2{background:transparent;border:1px solid %6;border-radius:6px;color:%4;font-size:12.5px;padding:2px 6px;}"
        "QToolButton#crMapBtn2:hover{color:%3;border-color:%10;}"
        "QToolButton#crMapBtn2[on=\"true\"]{border-color:%10;background:%8;}"
        "QSplitter#crLeftSplit::handle{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %1,stop:0.42 %1,stop:0.43 %5,stop:0.57 %5,stop:0.58 %1,stop:1 %1);}"
        "QSplitter#crLeftSplit::handle:hover{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %1,stop:0.36 %1,stop:0.37 %10,stop:0.63 %10,stop:0.64 %1,stop:1 %1);}"
        "#crNav[floating=\"true\"]{background:%1;border:1px solid %6;border-radius:12px;}"
        "#crCartoHost{background:#1d1c1a;}"
        "#crCartoBar{background:rgba(20,20,19,.82);border-radius:10px;}"
        "#crCartoBar QToolButton{background:transparent;border:0;border-radius:7px;color:rgba(236,233,225,.7);font-size:13px;padding:6px 10px;}"
        "#crCartoBar QToolButton:hover{color:#ece9e1;background:rgba(64,62,58,.9);}"
        "#crCartoBar QToolButton:checked{color:%10;background:%8;}"
        "QToolButton#crCartoBtn{background:rgba(20,20,19,.82);border:1px solid rgba(236,233,225,.18);border-radius:8px;color:#ece9e1;font-size:13px;padding:5px 10px;}"
        "QToolButton#crCartoBtn:hover{border-color:%10;}"
        "QToolButton#crCartoBtn[on=\"true\"]{color:%10;border-color:%10;}"
        // Pintar: a legenda no mapa e a caixinha do "+ ligar sistema"
        "#crPaintLegend{background:rgba(20,20,19,.88);border:1px solid rgba(236,233,225,.14);border-radius:10px;}"
        "QLabel#crPaintTitle{color:#ece9e1;font-size:13px;font-weight:700;background:transparent;}"
        "QLabel#crPaintNone{color:#aca69a;font-size:12.5px;padding:4px 8px;background:transparent;}"
        "QToolButton#crPaintX{background:transparent;border:0;color:#aca69a;font-size:15px;padding:2px 8px;}"
        "QToolButton#crPaintX:hover{color:#ece9e1;}"
        "#crPaintScroll,#crPaintScroll>QWidget,#crPaintScroll>QWidget>QWidget{background:transparent;}"
        "#crSysPick{background:%2;border:1px solid %6;border-radius:10px;}"
        // a casa da galáxia
        "#crTree{background:transparent;border:0;}"
        "QToolButton#crAstro{background:%2;border:1px solid %5;border-radius:9px;color:%3;font-size:14px;padding:3px 10px 3px 5px;}"
        "QToolButton#crAstro:hover{border-color:%10;}"
        "QToolButton#crAstro[out=\"true\"]{background:transparent;border-style:dashed;color:%4;}"
        "QToolButton#crAstroAdd{background:transparent;border:1px dashed %6;border-radius:9px;color:%4;font-size:14px;padding:6px 10px;}"
        "QToolButton#crAstroAdd:hover{border-color:%10;color:%3;}"
        "QToolButton#crProclaim{background:%10;border:1px solid %10;border-radius:9px;color:#1c1b19;font-size:14px;font-weight:600;padding:7px 16px;}"
        "#crNearPage{background:%1;border-left:1px solid %6;}"
        "#crNearTabs{background:%2;border-bottom:1px solid %5;}"
        "QToolButton#crNearTab{background:transparent;border:0;border-radius:8px;color:%4;font-size:14px;padding:7px 14px;}"
        "QToolButton#crNearTab:hover{color:%3;} QToolButton#crNearTab:checked{color:%3;background:%7;border-bottom:2px solid %10;}"
        "QToolButton#crSwText{background:transparent;border:1px solid %6;border-radius:9px;color:%3;font-size:13px;padding:0 10px;}"
        "QToolButton#crSwText:hover{background:%7;} QToolButton#crSwText:checked{border-color:%10;background:%8;}"
        "QToolButton#crTech{background:transparent;border:0;color:%10;font-weight:600;font-size:12px;padding:6px 0 0 0;}"
        "QComboBox#crCombo,QSpinBox#crSpin{background:%9;color:%3;border:1px solid %6;border-radius:6px;padding:2px 6px;}"
        "QLabel#crEmpty{color:%4;font-size:14px;padding:30px;}"
        "QSplitter#crSplit::handle{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 transparent,stop:0.44 transparent,stop:0.45 %5,stop:0.55 %5,stop:0.56 transparent,stop:1 transparent);}"
        "QSplitter#crSplit::handle:hover{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 transparent,stop:0.39 transparent,stop:0.4 %10,stop:0.6 %10,stop:0.61 transparent,stop:1 transparent);}")
        .arg(t.appBackground, t.panelBackground, t.textPrimary, t.textMuted, t.subtleBorder,
             t.borderStrong.isEmpty() ? t.subtleBorder : t.borderStrong, t.hoverOverlay)
        .arg([&t]() { QColor c = tc(t.accentDefault); return QStringLiteral("rgba(%1,%2,%3,0.18)").arg(c.red()).arg(c.green()).arg(c.blue()); }(), t.inputBackground.isEmpty() ? t.panelBackground : t.inputBackground,
             t.accentDefault));
}

void CriadorWindow::flash(const QString& msg, const QString& action, std::function<void()> onAction)
{
    if (!m_toast) {
        m_toastTimer = new QTimer(this);
        m_toastTimer->setSingleShot(true);
        m_toast = new QLabel(this);
        m_toast->setObjectName(QStringLiteral("crToast"));
        m_toast->setWordWrap(true);
        m_toast->setMaximumWidth(420);
        connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);
        connect(m_toast, &QLabel::linkActivated, this, [this]() {
            m_toast->hide();
            const auto fn = m_toastAction;
            m_toastAction = {};
            if (fn) fn();
        });
    }
    m_toastAction = onAction;
    m_toast->setTextFormat(action.isEmpty() ? Qt::AutoText : Qt::RichText);
    m_toast->setText(action.isEmpty() ? msg : QStringLiteral("%1 <a href=\"x\" style=\"color:%2;font-weight:600;text-decoration:none;\">%3</a>").arg(msg.toHtmlEscaped(), th().accentDefault, action.toHtmlEscaped()));
    m_toast->setMinimumWidth(0);
    {   // o Qt quebra cedo demais: usa a largura até 420
        m_toast->ensurePolished();
        m_toast->setMinimumWidth(qMin(420, QFontMetrics(m_toast->font()).horizontalAdvance(msg + QLatin1Char(' ') + action) + 48));
    }
    m_toast->adjustSize();
    // de perto, no alto e no meio do que está à vista: o canto é da Página
    const bool near = m_strip && m_strip->isVisible() && m_strip->isNear();
    if (near) m_toast->move(m_body->mapTo(this, QPoint((m_body->width() - (m_pageIn ? m_pageW : 0) - m_toast->width()) / 2, 18)));
    else m_toast->move(width() - m_toast->width() - 20, 62);
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start(action.isEmpty() ? 4500 : 7000);
}

void CriadorWindow::setReaderMode(bool on)
{
    m_hideSecrets = on;
    m_readerBtn->setText(on ? tr("Como o leitor vê") : tr("Segredos à vista"));
    m_readerBtn->setIcon(QIcon(WorldCatalog::icon(QStringLiteral("lock"), on ? QColor("#f0c3cf") : tc(th().textMuted), 14, devicePixelRatioF())));
    m_readerBtn->setToolTip(on ? tr("Mostrando o mundo como o leitor vê, sem os segredos. Clique pra voltar.")
                               : tr("Ver o mundo como o leitor vê, sem os segredos (é assim que ele sai na bíblia exportada)."));
    if (m_article) m_article->setReaderMode(on);
    const int keep = m_scroll->verticalScrollBar()->value();
    rebuildPage();
    m_scroll->verticalScrollBar()->setValue(keep);
    if (m_view != QStringLiteral("ficha")) rebuildView();
}

void CriadorWindow::rebuildTabs()
{
    QLayout* l = m_tabs->layout();
    while (QLayoutItem* it = l->takeAt(0)) {
        if (it->widget()) { it->widget()->hide(); it->widget()->deleteLater(); }
        delete it;
    }
    int open = 0;
    for (const auto& a : m_catalog.alerts()) if (!m_catalog.isIgnored(a)) ++open;
    QList<QPair<QString, QString>> tabs{{QStringLiteral("ficha"), tr("Ficha")}, {QStringLiteral("fam"), tr("Família")},
                                        {QStringLiteral("fac"), tr("Facções")}, {QStringLiteral("perf"), tr("Perfil do mundo")},
                                        {QStringLiteral("cal"), tr("Calendário")},
                                        {QStringLiteral("coer"), tr("Coerência")}};
    if (m_galaxyOn) tabs.append({ QStringLiteral("gal"), tr("Galáxia") });
    if (m_minimapOn) tabs.append({ QStringLiteral("mapa"), tr("Mapa") });   // = Expandir: a Mesa do cartógrafo
    for (const auto& t : tabs) {
        auto* b = new QToolButton(m_tabs);
        b->setObjectName(QStringLiteral("crTab"));
        b->setText(t.first == QStringLiteral("coer") ? QStringLiteral("%1  %2").arg(t.second, open ? QStringLiteral("●%1").arg(open) : QStringLiteral("✓")) : t.second);
        if (t.first == QStringLiteral("coer"))
            b->setStyleSheet(open ? QStringLiteral("QToolButton{color:#f08a7c;}") : QString());
        b->setCheckable(true);
        b->setChecked(t.first == m_view);
        b->setCursor(Qt::PointingHandCursor);
        const QString id = t.first;
        connect(b, &QToolButton::clicked, this, [this, id]() { setView(id); });
        l->addWidget(b);
    }
    static_cast<QHBoxLayout*>(l)->addStretch(1);
    // os mapas do projeto: o nome do que está aberto, e criar outro sem sair daqui
    const QString root = m_catalog.sources().root;
    carto::Store st;
    if (!root.isEmpty()) st.setProjectRoot(root);
    const int at = st.indexOf(st.activeId());
    m_noMap->setVisible(!root.isEmpty() && st.maps().isEmpty() && !m_collapsed);
    if (root.isEmpty()) { addTipsButton(); return; }
    auto* mb = new QToolButton(m_tabs);
    mb->setObjectName(QStringLiteral("crMapBtn"));
    mb->setCursor(Qt::PointingHandCursor);
    mb->setToolTip(at >= 0 ? tr("Trocar de mapa ou criar outro") : tr("Criar o mapa deste mundo"));
    mb->setText(at >= 0 ? mb->fontMetrics().elidedText(st.maps()[at].name, Qt::ElideRight, 190) + QStringLiteral("  ▾") : tr("Criar mapa"));
    connect(mb, &QToolButton::clicked, this, [this, mb, has = at >= 0]() {
        if (!has) { newMapWindow(); return; }
        QMenu menu(mb);
        fillMapMenu(&menu);
        menu.exec(mb->mapToGlobal(QPoint(0, mb->height())));
    });
    l->addWidget(mb);
    addTipsButton();
}

void CriadorWindow::addTipsButton()
{
    // O "?" no fim da fileira das abas: o passo a passo do Criador (10/12/2026).
    auto* b = new QToolButton(m_tabs);
    b->setObjectName(QStringLiteral("crTab"));
    b->setText(QStringLiteral("?"));
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(tr("Passo a passo do Criador de Mundos"));
    connect(b, &QToolButton::clicked, this, &CriadorWindow::tipsRequested);
    m_tabs->layout()->addWidget(b);
}

void CriadorWindow::setView(const QString& view)
{
    if (m_article && view != QStringLiteral("ficha")) m_article->flush();
    m_view = view;
    rebuildTabs();
    rebuildView();
}

void CriadorWindow::rebuildView()
{
    if (m_view == QStringLiteral("mapa")) {
        if (m_minimapOn) { enterCarto(); return; }
        m_view = QStringLiteral("ficha");
    }
    leaveCarto();
    if (m_view == QStringLiteral("gal") && !m_galaxyOn) m_view = QStringLiteral("ficha");
    if (m_view != QStringLiteral("ficha") && m_strip) { m_strip->setNear(false, true); m_strip->hide(); }
    if (m_view != QStringLiteral("gal")) leaveLive();
    if (m_esc) m_esc->setEnabled((m_view == QStringLiteral("gal") && !liveMode()) || m_strip->isNear());   // no Navegador, o Esc é do mapa
    // a galáxia do Astrônomo fica com a largura toda; a do Navegador tem o explorador do lado (é ali que os territórios aparecem)
    if (m_galaxyOn) m_leftSplit->setVisible(m_view != QStringLiteral("gal") || liveMode());
    if (m_view != QStringLiteral("gal")) m_paintKey.clear();
    if (m_view == QStringLiteral("gal")) {
        m_stack->setCurrentWidget(m_galPage);
        enterLive();
        return;
    }
    if (m_view == QStringLiteral("coer")) {
        m_stack->setCurrentWidget(m_coerPage);
        rebuildCoherence();
        return;
    }
    if (m_view == QStringLiteral("perf")) {
        m_stack->setCurrentWidget(m_perfPage);
        const int keep = m_perfScroll->verticalScrollBar()->value();
        rebuildPerfil();
        m_perfScroll->verticalScrollBar()->setValue(keep);
        return;
    }
    if (m_view == QStringLiteral("novo")) {
        if (!m_catalog.sources().systems) { m_view = QStringLiteral("ficha"); }
        else {
            m_stack->setCurrentWidget(m_novoPage);
            rebuildNovo();
            return;
        }
    }
    if (m_view == QStringLiteral("fac")) {
        m_stack->setCurrentWidget(m_facPage);
        rebuildFactions();
        return;
    }
    if (m_view == QStringLiteral("cal")) {
        m_stack->setCurrentWidget(m_calPage);
        const int keep = m_calScroll->verticalScrollBar()->value();
        rebuildCalendar();
        m_calScroll->verticalScrollBar()->setValue(keep);
        return;
    }
    if (m_view == QStringLiteral("fam")) {
        m_stack->setCurrentWidget(m_famPage);
        QString root = m_kind == K::Character ? m_selected : QString();
        if (root.isEmpty()) {
            for (const auto& k : m_catalog.parentLinks()) { root = k.child; break; }
        }
        m_family->setRoot(root, m_year);
        const bool has = m_family->memberCount() >= 2;
        m_famScroll->setVisible(has);
        m_famEmpty->setVisible(!has);
        const QString name = root.isEmpty() ? QString() : m_catalog.name(K::Character, root);
        m_famEmpty->setText(root.isEmpty() ? tr("Ainda não há família ligada. Abra um personagem e use \"+ vínculo de família\" (pai, mãe, filho, cônjuge): a árvore se monta sozinha.")
                                           : tr("%1 ainda não tem família ligada. Use \"+ vínculo de família\" na ficha e a árvore se monta sozinha.").arg(name));
        m_famSub->setText(root.isEmpty() ? QString()
                                         : tr("A partir de <a href=\"go:%1\" style=\"color:%2;font-weight:600;\">%3</a>. Montada pelos vínculos de família.")
                                               .arg(WorldStore::ownerKey(K::Character, root), th().textPrimary, name.toHtmlEscaped()));
        return;
    }
    m_stack->setCurrentWidget(m_fichaPage);
    placeStrip();
}

QWidget* CriadorWindow::buildAlertCard(const WorldCatalog::Alert& a, bool compact)
{
    auto* card = new QWidget;
    card->setObjectName(compact ? QStringLiteral("crWarn") : QStringLiteral("crAlert"));
    card->setAttribute(Qt::WA_StyledBackground);
    auto* l = new QHBoxLayout(card);
    l->setContentsMargins(12, 9, 12, 9);
    l->setSpacing(10);
    auto* tag = new QLabel(a.kind, card);
    tag->setObjectName(QStringLiteral("crAlertTag"));
    l->addWidget(tag, 0, Qt::AlignTop);
    auto* texts = new QWidget(card);
    auto* tl = new QVBoxLayout(texts);
    tl->setContentsMargins(0, 0, 0, 0);
    tl->setSpacing(3);
    auto* t = new QLabel(QStringLiteral("<b>%1.</b> %2").arg(a.title.toHtmlEscaped(), a.detail.toHtmlEscaped()), texts);
    t->setObjectName(QStringLiteral("crAlertText"));
    t->setWordWrap(true);
    tl->addWidget(t);
    auto* row = new QWidget(texts);
    auto* rl = new QHBoxLayout(row);
    rl->setContentsMargins(0, 2, 0, 0);
    rl->setSpacing(10);
    if (!compact) {
        for (const auto& k : a.keys) {
            if (!m_catalog.entryByKey(k)) continue;
            auto* b = new QToolButton(row);
            b->setObjectName(QStringLiteral("crNew"));
            b->setText(tr("Abrir %1").arg(m_catalog.nameByKey(k)));
            b->setCursor(Qt::PointingHandCursor);
            connect(b, &QToolButton::clicked, this, [this, k]() { navigate(k); });
            rl->addWidget(b);
        }
    } else {
        auto* go = new QToolButton(row);
        go->setObjectName(QStringLiteral("crAdd"));
        go->setText(tr("abrir Coerência"));
        go->setCursor(Qt::PointingHandCursor);
        connect(go, &QToolButton::clicked, this, [this]() { setView(QStringLiteral("coer")); });
        rl->addWidget(go);
    }
    auto* ign = new QToolButton(row);
    ign->setObjectName(QStringLiteral("crAdd"));
    ign->setText(tr("É de propósito, ignorar"));
    ign->setCursor(Qt::PointingHandCursor);
    connect(ign, &QToolButton::clicked, this, [this, a]() { m_catalog.setIgnored(a, true); });
    rl->addWidget(ign);
    rl->addStretch(1);
    tl->addWidget(row);
    l->addWidget(texts, 1);
    return card;
}

void CriadorWindow::rebuildFactions()
{
    m_facTitle->setText(tr("Facções em %1").arg(m_year));
    m_web->setYear(m_year);
    const WorldStore* w = m_catalog.sources().world;
    QHash<QString, int> counts;
    QList<WorldStore::Relation> rels = w ? w->relations() : QList<WorldStore::Relation>{};
    std::stable_sort(rels.begin(), rels.end(), [](const auto& a, const auto& b) { return a.from.value_or(INT_MIN) < b.from.value_or(INT_MIN); });
    for (const auto& r : rels) if (activeAt(r.from, r.to, m_year)) counts[WorldCatalog::relationLabel(r.kind).toLower()]++;
    QStringList parts;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) parts << QStringLiteral("%1 %2").arg(it.value()).arg(it.key());
    m_facSub->setText(parts.isEmpty() ? tr("Nenhuma relação em vigor neste ano. Arraste o ano e a teia muda.")
                                      : tr("%1. Arraste o ano e a teia muda.").arg(parts.join(QStringLiteral(", "))));
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("crPage"));
    auto* vl = new QVBoxLayout(page);
    vl->setContentsMargins(0, 0, 8, 0);
    vl->setSpacing(2);
    auto* title = new QLabel(tr("Todas as relações"), page);
    title->setObjectName(QStringLiteral("crSecTitle"));
    vl->addWidget(title);
    if (rels.isEmpty()) {
        auto* l = new QLabel(m_catalog.entries(K::Faction).size() < 2 ? tr("Crie pelo menos duas facções e ligue uma à outra na seção Diplomacia da ficha.")
                                                                      : tr("Nenhuma relação ainda. Abra uma facção e use a seção Diplomacia."), page);
        l->setObjectName(QStringLiteral("crMuted"));
        l->setWordWrap(true);
        vl->addWidget(l);
    }
    const QString css = QStringLiteral("<style>a{color:%1;font-weight:600;}</style>").arg(th().textPrimary);
    for (const auto& r : rels) {
        if (!m_catalog.entry(K::Faction, r.a) || !m_catalog.entry(K::Faction, r.b)) continue;
        const bool on = activeAt(r.from, r.to, m_year);
        auto* row = new QWidget(page);
        row->setObjectName(QStringLiteral("crSection"));
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 7, 0, 7);
        rl->setSpacing(10);
        rl->addWidget(new Dot(FactionWeb::kindColor(r.kind), row), 0, Qt::AlignTop);
        const QString status = on ? tr("em vigor") : (r.from && *r.from > m_year ? tr("ainda não começou") : tr("já acabou"));
        auto* t = new QLabel(css + QStringLiteral("<a href=\"go:%1\">%2</a> · <a href=\"go:%3\">%4</a><br><span style='color:%5;font-size:12px;'>%6%7 · %8</span>")
                                       .arg(WorldStore::ownerKey(K::Faction, r.a), m_catalog.name(K::Faction, r.a).toHtmlEscaped(),
                                            WorldStore::ownerKey(K::Faction, r.b), m_catalog.name(K::Faction, r.b).toHtmlEscaped(), th().textMuted,
                                            WorldCatalog::relationLabel(r.kind), r.name.isEmpty() ? QString() : QStringLiteral(": ") + r.name.toHtmlEscaped(), status), row);
        t->setObjectName(QStringLiteral("crChronText"));
        t->setTextFormat(Qt::RichText);
        t->setWordWrap(true);
        connect(t, &QLabel::linkActivated, this, [this](const QString& href) { if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3)); });
        rl->addWidget(t, 1);
        auto* per = new QLabel(tr("%1 a %2").arg(r.from ? QString::number(*r.from) : QStringLiteral("?"), r.to ? QString::number(*r.to) : tr("hoje")), row);
        per->setObjectName(QStringLiteral("crPeriod"));
        rl->addWidget(per, 0, Qt::AlignTop);
        if (!on) { auto* fx = new QGraphicsOpacityEffect(row); fx->setOpacity(.5); row->setGraphicsEffect(fx); }
        vl->addWidget(row);
    }
    vl->addStretch(1);
    QWidget* old = m_facList->takeWidget();
    m_facList->setWidget(page);
    if (old) old->deleteLater();
}

QWidget* CriadorWindow::buildDiplomacy(const WorldCatalog::Entry& e)
{
    WorldStore* w = m_catalog.sources().world;
    if (!w) return nullptr;
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crSection"));
    auto* vl = new QVBoxLayout(sec);
    vl->setContentsMargins(0, 10, 0, 6);
    vl->setSpacing(4);
    auto* title = new QLabel(tr("Diplomacia"), sec);
    title->setObjectName(QStringLiteral("crSecTitle"));
    vl->addWidget(title);
    QList<WorldStore::Relation> rels = w->relationsOf(e.id);
    std::stable_sort(rels.begin(), rels.end(), [](const auto& a, const auto& b) { return a.from.value_or(INT_MIN) < b.from.value_or(INT_MIN); });
    for (const auto& r : rels) {
        const QString other = r.a == e.id ? r.b : r.a;
        if (!m_catalog.entry(K::Faction, other)) continue;
        auto* row = new HoverRow(sec);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 2, 0, 2);
        rl->setSpacing(8);
        rl->addWidget(new Dot(FactionWeb::kindColor(r.kind), row), 0, Qt::AlignVCenter);
        const QString kindText = r.kind == QStringLiteral("vassal") ? (r.a == e.id ? tr("Vassala de") : tr("Suserana de"))
                                                                     : tr("%1 com").arg(WorldCatalog::relationLabel(r.kind));
        auto* kind = new QLabel(kindText, row);
        kind->setObjectName(QStringLiteral("crValue"));
        rl->addWidget(kind);
        rl->addWidget(chip(WorldStore::ownerKey(K::Faction, other), tr("%1 a %2").arg(r.from ? QString::number(*r.from) : QStringLiteral("?"), r.to ? QString::number(*r.to) : tr("hoje")), {}));
        if (!r.name.isEmpty()) { auto* n = new QLabel(QStringLiteral("· ") + r.name, row); n->setObjectName(QStringLiteral("crMuted")); rl->addWidget(n); }
        if (activeAt(r.from, r.to, m_year)) { auto* now = new QLabel(tr("em vigor"), row); now->setObjectName(QStringLiteral("crNow")); rl->addWidget(now); }
        rl->addStretch(1);
        auto* edit = new QToolButton(row);
        edit->setObjectName(QStringLiteral("crAdd"));
        edit->setText(tr("editar"));
        edit->setVisible(false);
        const QString rid = r.id;
        connect(edit, &QToolButton::clicked, this, [this, rid]() { m_relEditing = rid; m_relFormOpen = true; rebuildPage(); });
        auto* x = new QToolButton(row);
        x->setObjectName(QStringLiteral("crChipX"));
        x->setText(QStringLiteral("×"));
        x->setToolTip(tr("Desfazer a relação"));
        x->setVisible(false);
        connect(x, &QToolButton::clicked, this, [w, rid]() { w->removeRelation(rid); });
        rl->addWidget(edit);
        rl->addWidget(x);
        row->hoverOnly << edit << x;
        vl->addWidget(row);
    }
    if (!m_relFormOpen) {
        auto* add = new QToolButton(sec);
        add->setObjectName(QStringLiteral("crAdd"));
        add->setText(tr("+ nova relação"));
        add->setCursor(Qt::PointingHandCursor);
        connect(add, &QToolButton::clicked, this, [this]() { m_relEditing.clear(); m_relFormOpen = true; rebuildPage(); });
        vl->addWidget(add, 0, Qt::AlignLeft);
        return sec;
    }
    // formulário: com quem, que tipo, nome, de quando até quando
    WorldStore::Relation cur;
    for (const auto& r : rels) if (r.id == m_relEditing) cur = r;
    auto* form = new QWidget(sec);
    form->setObjectName(QStringLiteral("crForm"));
    form->setAttribute(Qt::WA_StyledBackground);
    auto* g = new QGridLayout(form);
    g->setContentsMargins(12, 10, 12, 10);
    g->setHorizontalSpacing(8);
    g->setVerticalSpacing(6);
    auto* with = new QComboBox(form);
    with->setObjectName(QStringLiteral("crCombo"));
    for (const auto& f : m_catalog.entries(K::Faction)) if (f.id != e.id) with->addItem(f.name, f.id);
    const QString curOther = cur.a == e.id ? cur.b : cur.a;
    if (!cur.id.isEmpty()) with->setCurrentIndex(qMax(0, with->findData(curOther)));
    auto* kind = new QComboBox(form);
    kind->setObjectName(QStringLiteral("crCombo"));
    for (const QString& k : {QStringLiteral("war"), QStringLiteral("alliance"), QStringLiteral("vassal"), QStringLiteral("trade"), QStringLiteral("hostility"), QStringLiteral("truce")})
        kind->addItem(WorldCatalog::relationLabel(k), k);
    if (!cur.id.isEmpty()) kind->setCurrentIndex(qMax(0, kind->findData(cur.kind)));
    auto* name = new QLineEdit(cur.name, form);
    name->setObjectName(QStringLiteral("crSearch"));
    name->setPlaceholderText(tr("Nome (opcional), ex.: Guerra das Cinzas"));
    auto* from = new QLineEdit(cur.from ? QString::number(*cur.from) : QString::number(m_year), form);
    from->setObjectName(QStringLiteral("crSearch"));
    from->setValidator(new QIntValidator(-1000000, 1000000, from));
    from->setFixedWidth(90);
    auto* to = new QLineEdit(cur.to ? QString::number(*cur.to) : QString(), form);
    to->setObjectName(QStringLiteral("crSearch"));
    to->setValidator(new QIntValidator(-1000000, 1000000, to));
    to->setPlaceholderText(tr("hoje"));
    to->setFixedWidth(90);
    const auto lab = [form](const QString& t) { auto* l = new QLabel(t, form); l->setObjectName(QStringLiteral("crFieldLabel")); return l; };
    g->addWidget(lab(tr("Com")), 0, 0);
    g->addWidget(with, 0, 1);
    g->addWidget(lab(tr("Tipo")), 0, 2);
    g->addWidget(kind, 0, 3);
    g->addWidget(lab(tr("Nome")), 1, 0);
    g->addWidget(name, 1, 1, 1, 3);
    g->addWidget(lab(tr("De")), 2, 0);
    auto* years = new QWidget(form);
    auto* yl = new QHBoxLayout(years);
    yl->setContentsMargins(0, 0, 0, 0);
    yl->setSpacing(8);
    yl->addWidget(from);
    yl->addWidget(lab(tr("até")));
    yl->addWidget(to);
    yl->addStretch(1);
    g->addWidget(years, 2, 1, 1, 3);
    auto* buttons = new QWidget(form);
    auto* bl = new QHBoxLayout(buttons);
    bl->setContentsMargins(0, 4, 0, 0);
    bl->addStretch(1);
    auto* cancel = new QToolButton(buttons);
    cancel->setObjectName(QStringLiteral("crAdd"));
    cancel->setText(tr("Cancelar"));
    connect(cancel, &QToolButton::clicked, this, [this]() { m_relFormOpen = false; m_relEditing.clear(); rebuildPage(); });
    auto* save = new QToolButton(buttons);
    save->setObjectName(QStringLiteral("crNew"));
    save->setText(cur.id.isEmpty() ? tr("Criar") : tr("Salvar"));
    save->setEnabled(with->count() > 0);
    const QString eid = e.id, editing = cur.id;
    connect(save, &QToolButton::clicked, this, [this, w, eid, editing, with, kind, name, from, to]() {
        WorldStore::Relation r;
        r.id = editing;
        r.a = eid;
        r.b = with->currentData().toString();
        r.kind = kind->currentData().toString();
        r.name = name->text().trimmed();
        if (!from->text().trimmed().isEmpty()) r.from = from->text().toInt();
        if (!to->text().trimmed().isEmpty()) r.to = to->text().toInt();
        m_relFormOpen = false;
        m_relEditing.clear();
        if (editing.isEmpty()) w->addRelation(r); else w->updateRelation(r);
    });
    bl->addWidget(cancel);
    bl->addWidget(save);
    g->addWidget(buttons, 3, 0, 1, 4);
    if (with->count() == 0) {
        auto* l = new QLabel(tr("Crie outra facção primeiro: relação é sempre entre duas."), form);
        l->setObjectName(QStringLiteral("crMuted"));
        g->addWidget(l, 4, 0, 1, 4);
    }
    vl->addWidget(form);
    return sec;
}

QWidget* CriadorWindow::buildBreakdown(std::optional<qint64> total, const QStringList& kids)
{
    QList<PopBar::Part> parts;
    QStringList labels;
    qint64 sum = 0;
    const QString css = QStringLiteral("<style>a{color:%1;}</style>").arg(th().textPrimary);
    for (const auto& kid : kids) {
        const auto v = m_catalog.populationAt(kid, m_year);
        if (!v) continue;
        sum += *v;
        parts.append({m_catalog.colorOf(K::Place, kid, m_year), *v});
        QString share;
        if (total && *total > 0) share = QStringLiteral(" <span style='color:%1;font-size:11.5px;'>%2%</span>").arg(th().textMuted).arg(QLocale().toString(100.0 * *v / *total, 'f', *v * 100 < *total ? 1 : 0));
        labels << QStringLiteral("<a href=\"go:%1\">%2</a> %3%4").arg(WorldStore::ownerKey(K::Place, kid), m_catalog.name(K::Place, kid).toHtmlEscaped(), fmtNumber(*v), share);
    }
    if (parts.isEmpty()) return nullptr;
    auto* box = new QWidget;
    auto* vl = new QVBoxLayout(box);
    vl->setContentsMargins(0, 6, 0, 0);
    vl->setSpacing(4);
    vl->addWidget(new PopBar(parts, total, box));
    if (total) {
        if (sum > *total) labels << QStringLiteral("<span style='color:#f08a7c;font-weight:600;'>%1</span>").arg(tr("Passou %1 do total").arg(fmtNumber(sum - *total)));
        else labels << QStringLiteral("<span style='color:%1;'>%2</span>").arg(th().textMuted, tr("Fora desses lugares: %1").arg(fmtNumber(*total - sum)));
    }
    auto* l = new QLabel(css + labels.join(QStringLiteral(" &nbsp;·&nbsp; ")), box);
    l->setObjectName(QStringLiteral("crNote"));
    l->setTextFormat(Qt::RichText);
    l->setWordWrap(true);
    connect(l, &QLabel::linkActivated, this, [this](const QString& href) { if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3)); });
    vl->addWidget(l);
    return box;
}

QWidget* CriadorWindow::buildPopulation(const QString& placeId)
{
    auto* box = new QWidget;
    auto* vl = new QVBoxLayout(box);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(2);
    auto* top = new QWidget(box);
    auto* tl = new QHBoxLayout(top);
    tl->setContentsMargins(0, 0, 0, 0);
    tl->setSpacing(8);
    const auto base = m_catalog.basePopulation(placeId);
    auto* ed = new QLineEdit(base ? fmtNumber(*base) : QString(), top);
    ed->setObjectName(QStringLiteral("crText"));
    ed->setPlaceholderText(QStringLiteral("—"));
    ed->setFixedWidth(140);
    const int ref = m_catalog.defaultYear();
    ed->setToolTip(tr("População em %1, o ano de referência. Fica guardada na ficha do território.").arg(ref));
    connect(ed, &QLineEdit::editingFinished, this, [this, ed, placeId]() {
        QString digits;
        for (QChar ch : ed->text()) if (ch.isDigit()) digits += ch;
        m_catalog.setBasePopulation(placeId, digits.isEmpty() ? std::nullopt : std::optional<qint64>(digits.toLongLong()));
    });
    tl->addWidget(ed);
    const auto now = m_catalog.populationAt(placeId, m_year);
    if (now) {
        QString note;
        if (m_year == ref) note = tr("em %1, ano de referência").arg(m_year);
        else {
            note = tr("em %1: <b>%2</b>").arg(m_year).arg(fmtNumber(*now));
            const auto prev = m_catalog.populationAt(placeId, m_year - 1);
            if (prev && *prev > 0) {
                const double ch = 100.0 * (*now - *prev) / *prev;
                if (qAbs(ch) >= .05)
                    note += QStringLiteral(" <span style='color:%1;font-weight:600;font-size:12px;'>%2 %3%</span>")
                                .arg(ch > 0 ? QStringLiteral("#8fbf9f") : QStringLiteral("#e3a07a"), ch > 0 ? QStringLiteral("▲") : QStringLiteral("▼"),
                                     QLocale().toString(qAbs(ch), 'f', 1));
            }
        }
        auto* n = new QLabel(note, top);
        n->setObjectName(QStringLiteral("crNote"));
        n->setTextFormat(Qt::RichText);
        tl->addWidget(n);
    }
    tl->addStretch(1);
    vl->addWidget(top);
    if (base) {
        auto* row = new QWidget(box);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 2, 0, 0);
        rl->setSpacing(8);
        const auto range = m_catalog.yearRange();
        rl->addWidget(new Sparkline([this, placeId](int y) { return m_catalog.populationAt(placeId, y); }, range.min, range.max, m_year, row));
        const QString parent = m_catalog.sources().world ? m_catalog.sources().world->field(WorldStore::ownerKey(K::Place, placeId), QStringLiteral("parent")).toString() : QString();
        const bool hasParent = !parent.isEmpty() && m_catalog.entry(K::Place, parent);
        const auto parentTotal = hasParent ? m_catalog.populationAt(parent, m_year) : m_catalog.worldPopulationAt(m_year);
        if (now && parentTotal && *parentTotal > 0) {
            const double pct = 100.0 * *now / *parentTotal;
            const QString who = hasParent ? QStringLiteral("<a href=\"go:%1\" style=\"color:%2;\">%3</a>").arg(WorldStore::ownerKey(K::Place, parent), th().textPrimary, m_catalog.name(K::Place, parent).toHtmlEscaped())
                                          : QStringLiteral("<a href=\"world\" style=\"color:%1;\">%2</a>").arg(th().textPrimary, m_worldBtn->text().toHtmlEscaped());
            auto* share = new QLabel(tr("%1% de %2").arg(QLocale().toString(pct, 'f', pct < 1 ? 1 : 0), who), row);
            share->setObjectName(QStringLiteral("crNote"));
            share->setTextFormat(Qt::RichText);
            connect(share, &QLabel::linkActivated, this, [this](const QString& href) {
                if (href == QStringLiteral("world")) openWorldPanel(); else if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3));
            });
            rl->addWidget(share);
        }
        rl->addStretch(1);
        vl->addWidget(row);
    }
    if (QWidget* bd = buildBreakdown(now, m_catalog.childPlaces(placeId))) vl->addWidget(bd);
    return box;
}

void CriadorWindow::openWorldPanel()
{
    WorldStore* w = m_catalog.sources().world;
    if (!w) return;
    auto* pop = new QFrame(this, Qt::Popup);
    pop->setObjectName(QStringLiteral("crWorldPanel"));
    pop->setAttribute(Qt::WA_DeleteOnClose);
    pop->setStyleSheet(styleSheet());
    auto* vl = new QVBoxLayout(pop);
    vl->setContentsMargins(16, 14, 16, 14);
    vl->setSpacing(6);
    const auto lab = [pop](const QString& t) { auto* l = new QLabel(t, pop); l->setObjectName(QStringLiteral("crFieldLabel")); return l; };
    vl->addWidget(lab(tr("Nome do mundo")));
    auto* name = new QLineEdit(w->world().name, pop);
    name->setObjectName(QStringLiteral("crSearch"));
    name->setPlaceholderText(tr("Seu mundo"));
    connect(name, &QLineEdit::editingFinished, this, [w, name]() { w->setWorldName(name->text().trimmed()); });
    vl->addWidget(name);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->addWidget(lab(tr("Ano de referência")), 0, 0);
    grid->addWidget(lab(tr("População total nesse ano")), 0, 1);
    auto* ref = new QLineEdit(QString::number(w->world().refYear), pop);
    ref->setObjectName(QStringLiteral("crSearch"));
    ref->setValidator(new QIntValidator(-1000000, 1000000, ref));
    ref->setToolTip(tr("O ano em que os números digitados valem. A régua abre nele."));
    connect(ref, &QLineEdit::editingFinished, this, [w, ref]() { w->setRefYear(ref->text().toInt()); });
    auto* total = new QLineEdit(w->world().population ? fmtNumber(*w->world().population) : QString(), pop);
    total->setObjectName(QStringLiteral("crSearch"));
    total->setPlaceholderText(QStringLiteral("—"));
    connect(total, &QLineEdit::editingFinished, this, [w, total]() {
        QString digits;
        for (QChar ch : total->text()) if (ch.isDigit()) digits += ch;
        w->setWorldPopulation(digits.isEmpty() ? std::nullopt : std::optional<qint64>(digits.toLongLong()));
    });
    grid->addWidget(ref, 1, 0);
    grid->addWidget(total, 1, 1);
    vl->addLayout(grid);
    if (const auto now = m_catalog.worldPopulationAt(m_year)) {
        auto* row = new QWidget(pop);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 4, 0, 0);
        auto* n = new QLabel(m_year == w->world().refYear ? tr("em %1, ano de referência").arg(m_year) : tr("em %1: <b>%2</b>").arg(m_year).arg(fmtNumber(*now)), row);
        n->setObjectName(QStringLiteral("crNote"));
        n->setTextFormat(Qt::RichText);
        const auto range = m_catalog.yearRange();
        rl->addWidget(new Sparkline([this](int y) { return m_catalog.worldPopulationAt(y); }, range.min, range.max, m_year, row));
        rl->addWidget(n);
        rl->addStretch(1);
        vl->addWidget(row);
    }
    if (QWidget* bd = buildBreakdown(m_catalog.worldPopulationAt(m_year), m_catalog.childPlaces(QString()))) vl->addWidget(bd);
    auto* hint = new QLabel(tr("Os números digitados valem pro ano de referência. Nos outros anos eles oscilam sozinhos, um pouco pra cima e pra baixo, e as guerras pesam onde acontecem. Territórios sem \"Fica em\" contam direto no mundo."), pop);
    hint->setObjectName(QStringLiteral("crMuted"));
    hint->setWordWrap(true);
    vl->addWidget(hint);
    pop->setFixedWidth(440);
    pop->adjustSize();
    pop->move(m_worldBtn->mapToGlobal(QPoint(0, m_worldBtn->height() + 6)));
    pop->show();
    name->setFocus();
}

QWidget* CriadorWindow::buildDayPanel(int month, int day)
{
    WorldStore* w = m_catalog.sources().world;
    const auto& cal = w->world().calendar;
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crForm"));
    sec->setAttribute(Qt::WA_StyledBackground);
    auto* vl = new QVBoxLayout(sec);
    vl->setContentsMargins(14, 12, 14, 12);
    vl->setSpacing(4);
    auto* head = new QWidget(sec);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    auto* title = new QLabel(tr("%1 de %2 de %3 %4").arg(day).arg(m_catalog.monthName(month)).arg(m_year).arg(m_catalog.eraAbbr(m_year)), head);
    title->setObjectName(QStringLiteral("crViewTitle"));
    title->setFont(serif(17));
    auto* close = new QToolButton(head);
    close->setObjectName(QStringLiteral("crChipX"));
    close->setText(QStringLiteral("×"));
    close->setToolTip(tr("Fechar o dia"));
    connect(close, &QToolButton::clicked, this, [this]() { m_calDay = 0; rebuildCalendar(); });
    hl->addWidget(title, 1);
    hl->addWidget(close);
    vl->addWidget(head);
    const qint64 abs = m_catalog.absoluteDay(m_year, month, day);
    if (!cal.weekdays.isEmpty()) {
        auto* wd = new QLabel(cal.weekdays[int(((abs % cal.weekdays.size()) + cal.weekdays.size()) % cal.weekdays.size())], sec);
        wd->setObjectName(QStringLiteral("crSub"));
        vl->addWidget(wd);
    }
    for (const auto& mo : cal.moons) {
        const int ph = WorldCatalog::moonPhase(mo, abs), half = mo.period / 2;
        const QString st = ph == 0 ? tr("cheia") : ph == half ? tr("nova") : ph < half ? tr("minguante") : tr("crescente");
        auto* l = new QLabel(QStringLiteral("<span style='color:%1'>●</span> <b>%2</b> %3%4").arg(QColor::isValidColorName(mo.color) ? mo.color : QStringLiteral("#dfe6ee"),
                                                                                                mo.name.toHtmlEscaped(), st,
                                                                                                (ph == 0 || ph == half) ? QString() : QStringLiteral(" <span style='opacity:.6'>%1</span>").arg(tr("(dia %1 de %2)").arg(ph + 1).arg(mo.period))), sec);
        l->setObjectName(QStringLiteral("crChronText"));
        l->setTextFormat(Qt::RichText);
        vl->addWidget(l);
    }
    const QString css = QStringLiteral("<style>a{color:%1;font-weight:600;}</style>").arg(th().textPrimary);
    const auto evRow = [&](const WorldCatalog::Entry& ev, const QString& extra) {
        QStringList who;
        for (const auto& p : w->field(ev.key(), QStringLiteral("participants")).toArray())
            if (m_catalog.entry(K::Character, p.toString())) who << QStringLiteral("<a href=\"go:%1\">%2</a>").arg(WorldStore::ownerKey(K::Character, p.toString()), m_catalog.name(K::Character, p.toString()).toHtmlEscaped());
        const QString where = m_catalog.eventPlace(ev.id);
        QString sub;
        if (!where.isEmpty() && m_catalog.entry(K::Place, where))
            sub = tr("em %1").arg(QStringLiteral("<a href=\"go:%1\">%2</a>").arg(WorldStore::ownerKey(K::Place, where), m_catalog.name(K::Place, where).toHtmlEscaped()));
        if (!who.isEmpty()) sub += (sub.isEmpty() ? QString() : QStringLiteral(" · ")) + who.join(QStringLiteral(", "));
        auto* l = new QLabel(css + QStringLiteral("<a href=\"go:%1\">%2</a>%3%4").arg(ev.key(), ev.name.toHtmlEscaped(), extra,
                             sub.isEmpty() ? QString() : QStringLiteral("<br><span style='font-size:12px;color:%1'>%2</span>").arg(th().textMuted, sub)), sec);
        l->setObjectName(QStringLiteral("crChronText"));
        l->setTextFormat(Qt::RichText);
        l->setWordWrap(true);
        connect(l, &QLabel::linkActivated, this, [this](const QString& href) { if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3)); });
        return l;
    };
    auto* t1 = new QLabel(tr("Neste dia"), sec);
    t1->setObjectName(QStringLiteral("crFieldLabel"));
    vl->addWidget(t1);
    int n = 0;
    QList<WorldCatalog::Entry> ongoing;
    for (const auto& ev : m_catalog.entries(K::Event)) {
        const QJsonValue y = w->field(ev.key(), QStringLiteral("year")), end = w->field(ev.key(), QStringLiteral("endYear"));
        const QJsonObject d = w->field(ev.key(), QStringLiteral("date")).toObject();
        if (y.isDouble() && y.toInt() == m_year && d.value("month").toInt(-1) == month && d.value("day").toInt() == day) { vl->addWidget(evRow(ev, QString())); ++n; }
        else if (y.isDouble() && end.isDouble() && y.toInt() <= m_year && m_year <= end.toInt()) ongoing.append(ev);
    }
    if (!n) { auto* l = new QLabel(tr("Nenhum evento marcado neste dia."), sec); l->setObjectName(QStringLiteral("crMuted")); vl->addWidget(l); }
    if (!ongoing.isEmpty()) {
        auto* t2 = new QLabel(tr("Em curso"), sec);
        t2->setObjectName(QStringLiteral("crFieldLabel"));
        vl->addWidget(t2);
        for (const auto& ev : ongoing)
            vl->addWidget(evRow(ev, QStringLiteral(" <span style='opacity:.6'>%1</span>").arg(tr("%1 a %2").arg(w->field(ev.key(), QStringLiteral("year")).toInt()).arg(w->field(ev.key(), QStringLiteral("endYear")).toInt()))));
    }
    if (m_catalog.sources().createEvent) {
        auto* add = new QToolButton(sec);
        add->setObjectName(QStringLiteral("crAdd"));
        add->setText(tr("+ novo evento neste dia"));
        add->setCursor(Qt::PointingHandCursor);
        connect(add, &QToolButton::clicked, this, [this, w, month, day]() {
            const QString marker = tr("%1 de %2 de %3 %4").arg(day).arg(m_catalog.monthName(month)).arg(m_year).arg(m_catalog.eraAbbr(m_year)).trimmed();
            const QString id = m_catalog.sources().createEvent(marker);   // a Timeline abre a janela de novo evento
            if (id.isEmpty()) return;
            const QString key = WorldStore::ownerKey(K::Event, id);
            w->setField(key, QStringLiteral("year"), m_year);
            w->setField(key, QStringLiteral("date"), QJsonObject{{"month", month}, {"day", day}});
            navigate(key);
        });
        vl->addWidget(add, 0, Qt::AlignLeft);
    }
    return sec;
}

QWidget* CriadorWindow::buildCalendarEditor()
{
    WorldStore* w = m_catalog.sources().world;
    auto* box = new QWidget;
    auto* vl = new QVBoxLayout(box);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(6);
    const auto section = [&](const QString& title, const QString& count = QString()) {
        auto* t = new QLabel(count.isEmpty() ? title : QStringLiteral("%1   <span style='color:%2;font-weight:400'>%3</span>").arg(title, th().textMuted, count), box);
        t->setObjectName(QStringLiteral("crSecTitle"));
        t->setTextFormat(Qt::RichText);
        vl->addSpacing(6);
        vl->addWidget(t);
    };
    const auto commit = [w](std::function<void(WorldStore::Calendar&)> fn) { WorldStore::Calendar c = w->world().calendar; fn(c); w->setCalendar(c); };
    const auto lineEdit = [box](const QString& text, int width = 0) {
        auto* e = new QLineEdit(text, box);
        e->setObjectName(QStringLiteral("crText"));
        if (width) e->setFixedWidth(width);
        return e;
    };
    const auto spin = [box](int value, int lo, int hi) {
        auto* s = new QSpinBox(box);
        s->setObjectName(QStringLiteral("crSpin"));
        s->setRange(lo, hi);
        s->setValue(value);
        s->setFixedWidth(70);
        return s;
    };
    const auto rowButtons = [this, w, commit](QHBoxLayout* rl, QWidget* parent, std::function<void(WorldStore::Calendar&, int)> move, std::function<void(WorldStore::Calendar&)> del) {
        for (const auto& [text, d] : QList<QPair<QString, int>>{{QStringLiteral("↑"), -1}, {QStringLiteral("↓"), 1}}) {
            auto* b = new QToolButton(parent);
            b->setObjectName(QStringLiteral("crChipX"));
            b->setText(text);
            const int dir = d;
            connect(b, &QToolButton::clicked, this, [commit, move, dir]() { commit([&](WorldStore::Calendar& c) { move(c, dir); }); });
            rl->addWidget(b);
        }
        auto* x = new QToolButton(parent);
        x->setObjectName(QStringLiteral("crChipX"));
        x->setText(QStringLiteral("×"));
        connect(x, &QToolButton::clicked, this, [this, w, commit, del]() {
            const WorldStore::Calendar before = w->world().calendar;
            pushUndo(tr("Linha do calendário tirada."), [w, before]() { w->setCalendar(before); });
            commit(del);
        });
        rl->addWidget(x);
    };
    const auto& cal = w->world().calendar;

    section(tr("Começar de um modelo"));
    auto* pre = new QWidget(box);
    auto* pl = new QHBoxLayout(pre);
    pl->setContentsMargins(0, 0, 0, 0);
    for (const auto& [id, name] : QList<QPair<QString, QString>>{{QStringLiteral("real"), tr("Como o nosso")}, {QStringLiteral("simples"), tr("Simples")}}) {
        auto* b = new QToolButton(pre);
        b->setObjectName(QStringLiteral("crNew"));
        b->setText(name);
        const QString pid = id;
        connect(b, &QToolButton::clicked, this, [this, w, pid]() { w->setCalendar(WorldCatalog::calendarPreset(pid)); m_calMonth = 0; m_calDay = 0; });
        pl->addWidget(b);
    }
    pl->addStretch(1);
    vl->addWidget(pre);
    auto* preHint = new QLabel(tr("Troca o calendário inteiro. As datas dos eventos ficam como estão."), box);
    preHint->setObjectName(QStringLiteral("crMuted"));
    vl->addWidget(preHint);

    section(tr("Meses"), tr("Ano de %1 dias").arg(m_catalog.yearLength()));
    for (int i = 0; i < cal.months.size(); ++i) {
        auto* row = new QWidget(box);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(6);
        auto* num = new QLabel(QString::number(i + 1), row);
        num->setObjectName(QStringLiteral("crChronYear"));
        num->setFixedWidth(18);
        auto* name = lineEdit(cal.months[i].name);
        auto* days = spin(cal.months[i].days, 1, 99);
        connect(name, &QLineEdit::editingFinished, this, [commit, name, i]() { if (!name->text().trimmed().isEmpty()) commit([&](WorldStore::Calendar& c) { if (i < c.months.size()) c.months[i].name = name->text().trimmed(); }); });
        connect(days, &QSpinBox::editingFinished, this, [commit, days, i]() { commit([&](WorldStore::Calendar& c) { if (i < c.months.size()) c.months[i].days = days->value(); }); });
        rl->addWidget(num);
        rl->addWidget(name, 1);
        rl->addWidget(days);
        auto* unit = new QLabel(tr("dias"), row);
        unit->setObjectName(QStringLiteral("crMuted"));
        rl->addWidget(unit);
        rowButtons(rl, row, [i](WorldStore::Calendar& c, int d) { const int j = i + d; if (j >= 0 && j < c.months.size()) c.months.swapItemsAt(i, j); },
                   [i](WorldStore::Calendar& c) { if (c.months.size() > 1 && i < c.months.size()) c.months.removeAt(i); });
        vl->addWidget(row);
    }
    auto* addMonth = new QToolButton(box);
    addMonth->setObjectName(QStringLiteral("crAdd"));
    addMonth->setText(tr("+ mês"));
    connect(addMonth, &QToolButton::clicked, this, [this, commit]() { commit([this](WorldStore::Calendar& c) { c.months.append({tr("Mês %1").arg(c.months.size() + 1), 30}); }); });
    vl->addWidget(addMonth, 0, Qt::AlignLeft);

    section(tr("Dias fora dos meses"));
    auto* extra = new QWidget(box);
    auto* el = new QHBoxLayout(extra);
    el->setContentsMargins(0, 0, 0, 0);
    auto* extraName = lineEdit(cal.extraName);
    extraName->setPlaceholderText(tr("Nome (ex.: Dias de festa)"));
    auto* extraDays = spin(cal.extraDays, 0, 99);
    connect(extraName, &QLineEdit::editingFinished, this, [commit, extraName]() { commit([&](WorldStore::Calendar& c) { c.extraName = extraName->text().trimmed(); }); });
    connect(extraDays, &QSpinBox::editingFinished, this, [commit, extraDays]() { commit([&](WorldStore::Calendar& c) { c.extraDays = extraDays->value(); }); });
    el->addWidget(extraName, 1);
    el->addWidget(extraDays);
    auto* eu = new QLabel(tr("dias, no fim do ano"), extra);
    eu->setObjectName(QStringLiteral("crMuted"));
    el->addWidget(eu);
    vl->addWidget(extra);

    section(tr("Semana"), tr("%1 dias").arg(cal.weekdays.size()));
    auto* week = new QWidget(box);
    auto* wl = new FlowLayout(week, 6);
    for (int i = 0; i < cal.weekdays.size(); ++i) {
        auto* cell = new QWidget(week);
        auto* cl = new QHBoxLayout(cell);
        cl->setContentsMargins(0, 0, 0, 0);
        cl->setSpacing(0);
        auto* e = lineEdit(cal.weekdays[i], 92);
        connect(e, &QLineEdit::editingFinished, this, [commit, e, i]() { if (!e->text().trimmed().isEmpty()) commit([&](WorldStore::Calendar& c) { if (i < c.weekdays.size()) c.weekdays[i] = e->text().trimmed(); }); });
        auto* x = new QToolButton(cell);
        x->setObjectName(QStringLiteral("crChipX"));
        x->setText(QStringLiteral("×"));
        connect(x, &QToolButton::clicked, this, [this, w, commit, i]() {
            const WorldStore::Calendar before = w->world().calendar;
            pushUndo(tr("Dia da semana tirado."), [w, before]() { w->setCalendar(before); });
            commit([&](WorldStore::Calendar& c) { if (c.weekdays.size() > 1 && i < c.weekdays.size()) c.weekdays.removeAt(i); });
        });
        cl->addWidget(e);
        cl->addWidget(x);
        wl->addWidget(cell);
    }
    auto* addDay = new QToolButton(week);
    addDay->setObjectName(QStringLiteral("crAdd"));
    addDay->setText(tr("+ dia"));
    connect(addDay, &QToolButton::clicked, this, [this, commit]() { commit([this](WorldStore::Calendar& c) { c.weekdays << tr("Dia %1").arg(c.weekdays.size() + 1); }); });
    wl->addWidget(addDay);
    vl->addWidget(week);

    section(tr("Luas"));
    for (int i = 0; i < cal.moons.size(); ++i) {
        const auto& mo = cal.moons[i];
        auto* row = new QWidget(box);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(6);
        auto* color = new QToolButton(row);
        const QString cc = QColor::isValidColorName(mo.color) ? mo.color : QStringLiteral("#dfe6ee");
        color->setStyleSheet(QStringLiteral("QToolButton{background:%1;border:1px solid %2;border-radius:6px;min-width:20px;min-height:20px;}").arg(cc, th().subtleBorder));
        color->setToolTip(tr("Cor da lua"));
        connect(color, &QToolButton::clicked, this, [this, commit, cc, i]() {
            const QColor picked = ColorPopover::getColor(QColor(cc), this, tr("Cor da lua"));
            if (picked.isValid()) commit([&](WorldStore::Calendar& c) { if (i < c.moons.size()) c.moons[i].color = picked.name(); });
        });
        auto* name = lineEdit(mo.name);
        auto* period = spin(mo.period, 2, 999);
        auto* full = spin(mo.offset, 1, 99999);
        connect(name, &QLineEdit::editingFinished, this, [commit, name, i]() { if (!name->text().trimmed().isEmpty()) commit([&](WorldStore::Calendar& c) { if (i < c.moons.size()) c.moons[i].name = name->text().trimmed(); }); });
        connect(period, &QSpinBox::editingFinished, this, [commit, period, i]() { commit([&](WorldStore::Calendar& c) { if (i < c.moons.size()) c.moons[i].period = period->value(); }); });
        connect(full, &QSpinBox::editingFinished, this, [commit, full, i]() { commit([&](WorldStore::Calendar& c) { if (i < c.moons.size()) c.moons[i].offset = full->value(); }); });
        rl->addWidget(color);
        rl->addWidget(name, 1);
        for (auto [text, wdg] : QList<QPair<QString, QWidget*>>{{tr("ciclo"), period}, {tr("dias · cheia no dia"), full}}) {
            auto* l = new QLabel(text, row);
            l->setObjectName(QStringLiteral("crMuted"));
            rl->addWidget(l);
            rl->addWidget(wdg);
        }
        rowButtons(rl, row, [i](WorldStore::Calendar& c, int d) { const int j = i + d; if (j >= 0 && j < c.moons.size()) c.moons.swapItemsAt(i, j); },
                   [i](WorldStore::Calendar& c) { if (i < c.moons.size()) c.moons.removeAt(i); });
        vl->addWidget(row);
    }
    if (cal.moons.isEmpty()) { auto* l = new QLabel(tr("Nenhuma lua. Um mundo sem lua também vale."), box); l->setObjectName(QStringLiteral("crMuted")); vl->addWidget(l); }
    auto* addMoon = new QToolButton(box);
    addMoon->setObjectName(QStringLiteral("crAdd"));
    addMoon->setText(tr("+ lua"));
    connect(addMoon, &QToolButton::clicked, this, [this, commit]() { commit([this](WorldStore::Calendar& c) { c.moons.append({tr("Lua nova"), 30, 1, QStringLiteral("#c7d3e0")}); }); });
    vl->addWidget(addMoon, 0, Qt::AlignLeft);
    auto* moonHint = new QLabel(tr("\"Cheia no dia\" é o dia da primeira lua cheia, contado desde o começo do ano zero."), box);
    moonHint->setObjectName(QStringLiteral("crMuted"));
    moonHint->setWordWrap(true);
    vl->addWidget(moonHint);

    section(tr("Eras"));
    for (int i = 0; i < cal.eras.size(); ++i) {
        auto* row = new QWidget(box);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(6);
        auto* name = lineEdit(cal.eras[i].name);
        name->setPlaceholderText(tr("Nome"));
        auto* abbr = lineEdit(cal.eras[i].abbr, 70);
        abbr->setPlaceholderText(tr("Sigla"));
        auto* start = new QLineEdit(QString::number(cal.eras[i].startYear), row);
        start->setObjectName(QStringLiteral("crText"));
        start->setValidator(new QIntValidator(-1000000, 1000000, start));
        start->setFixedWidth(80);
        connect(name, &QLineEdit::editingFinished, this, [commit, name, i]() { if (!name->text().trimmed().isEmpty()) commit([&](WorldStore::Calendar& c) { if (i < c.eras.size()) c.eras[i].name = name->text().trimmed(); }); });
        connect(abbr, &QLineEdit::editingFinished, this, [commit, abbr, i]() { commit([&](WorldStore::Calendar& c) { if (i < c.eras.size()) c.eras[i].abbr = abbr->text().trimmed(); }); });
        connect(start, &QLineEdit::editingFinished, this, [commit, start, i]() { commit([&](WorldStore::Calendar& c) { if (i < c.eras.size()) c.eras[i].startYear = start->text().toInt(); }); });
        rl->addWidget(name, 1);
        rl->addWidget(abbr);
        auto* l = new QLabel(tr("a partir do ano"), row);
        l->setObjectName(QStringLiteral("crMuted"));
        rl->addWidget(l);
        rl->addWidget(start);
        rowButtons(rl, row, [i](WorldStore::Calendar& c, int d) { const int j = i + d; if (j >= 0 && j < c.eras.size()) c.eras.swapItemsAt(i, j); },
                   [i](WorldStore::Calendar& c) { if (i < c.eras.size()) c.eras.removeAt(i); });
        vl->addWidget(row);
    }
    auto* addEra = new QToolButton(box);
    addEra->setObjectName(QStringLiteral("crAdd"));
    addEra->setText(tr("+ era"));
    const int y = m_year;
    connect(addEra, &QToolButton::clicked, this, [this, commit, y]() { commit([this, y](WorldStore::Calendar& c) { c.eras.append({tr("Nova era"), tr("NE"), y}); }); });
    vl->addWidget(addEra, 0, Qt::AlignLeft);
    auto* eraHint = new QLabel(tr("A contagem dos anos segue reta; a era muda a sigla que aparece ao lado do ano."), box);
    eraHint->setObjectName(QStringLiteral("crMuted"));
    eraHint->setWordWrap(true);
    vl->addWidget(eraHint);
    return box;
}

void CriadorWindow::rebuildCalendar()
{
    WorldStore* w = m_catalog.sources().world;
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("crPage"));
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(24, 16, 24, 20);
    root->setSpacing(10);
    if (!w) { m_calScroll->setWidget(page); return; }
    const auto& cal = w->world().calendar;
    if (cal.isEmpty() && !m_calEdit) {
        auto* t = new QLabel(tr("Seu mundo ainda não tem calendário"), page);
        t->setObjectName(QStringLiteral("crViewTitle"));
        t->setFont(serif(24));
        root->addWidget(t);
        auto* s = new QLabel(tr("Meses com nomes e tamanhos próprios, a semana do seu mundo, luas e eras. Comece de um modelo e mude o que quiser."), page);
        s->setObjectName(QStringLiteral("crSub"));
        s->setWordWrap(true);
        root->addWidget(s);
        auto* row = new QWidget(page);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 6, 0, 0);
        for (const auto& [id, name] : QList<QPair<QString, QString>>{{QStringLiteral("real"), tr("Como o nosso")}, {QStringLiteral("simples"), tr("Simples")}}) {
            auto* b = new QToolButton(row);
            b->setObjectName(QStringLiteral("crNew"));
            b->setText(name);
            const QString pid = id;
            connect(b, &QToolButton::clicked, this, [this, w, pid]() { m_calEdit = true; w->setCalendar(WorldCatalog::calendarPreset(pid)); });
            rl->addWidget(b);
        }
        rl->addStretch(1);
        root->addWidget(row);
        root->addStretch(1);
        QWidget* old = m_calScroll->takeWidget();
        m_calScroll->setWidget(page);
        if (old) old->deleteLater();
        return;
    }
    const int mc = qMax(1, m_catalog.monthCount());
    m_calMonth = qBound(0, m_calMonth, mc - 1);
    if (m_calDay > m_catalog.monthDays(m_calMonth)) m_calDay = 0;

    // cabeçalho: ‹ mês de ano › | era · eventos longos | Editar calendário
    auto* head = new QWidget(page);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(10);
    const auto nav = [this, mc](int dir) {
        int m = m_calMonth + dir;
        int y = m_year;
        if (m < 0) { m = mc - 1; --y; }
        if (m >= mc) { m = 0; ++y; }
        m_calMonth = m;
        m_calDay = 0;
        if (y != m_year) { m_yearTouched = true; m_ruler->setValue(y); setYear(m_ruler->value()); }
        rebuildCalendar();
    };
    for (int dir : {-1, 1}) {
        auto* b = new QToolButton(head);
        b->setObjectName(QStringLiteral("crNew"));
        b->setText(dir < 0 ? QStringLiteral("‹") : QStringLiteral("›"));
        b->setToolTip(dir < 0 ? tr("Mês anterior") : tr("Próximo mês"));
        connect(b, &QToolButton::clicked, this, [nav, dir]() { nav(dir); });
        if (dir < 0) hl->addWidget(b);
        else {
            auto* t = new QLabel(QStringLiteral("%1 <span style='font-size:12px;font-family:sans-serif;color:%2'>%3</span>")
                                     .arg(tr("%1 de %2", "calendário: mês e ano").arg(m_catalog.monthName(m_calMonth).toHtmlEscaped()).arg(m_year),
                                          th().accentDefault, m_catalog.eraAbbr(m_year).toHtmlEscaped()), head);
            t->setObjectName(QStringLiteral("crViewTitle"));
            t->setFont(serif(24));
            hl->addWidget(t);
            hl->addWidget(b);
        }
    }
    hl->addStretch(1);
    QStringList ongoing;
    for (const auto& ev : m_catalog.entries(K::Event)) {
        const QJsonValue y = w->field(ev.key(), QStringLiteral("year")), end = w->field(ev.key(), QStringLiteral("endYear"));
        if (y.isDouble() && end.isDouble() && y.toInt() <= m_year && m_year <= end.toInt()) ongoing << ev.name;
    }
    QString info;
    if (const auto* era = m_catalog.eraAt(m_year)) info = era->name;
    if (!ongoing.isEmpty()) info += (info.isEmpty() ? QString() : QStringLiteral(" · ")) + tr("%1 em curso").arg(ongoing.join(QStringLiteral(", ")));
    auto* infoL = new QLabel(info, head);
    infoL->setObjectName(QStringLiteral("crSub"));
    hl->addWidget(infoL);
    auto* edit = new QToolButton(head);
    edit->setObjectName(QStringLiteral("crNew"));
    edit->setText(m_calEdit ? tr("Pronto") : tr("Editar calendário"));
    if (m_calEdit) edit->setStyleSheet(QStringLiteral("QToolButton{background:%1;color:#1c1b19;}").arg(th().accentDefault));
    connect(edit, &QToolButton::clicked, this, [this]() { m_calEdit = !m_calEdit; rebuildCalendar(); });
    hl->addWidget(edit);
    root->addWidget(head);

    auto* body = new QWidget(page);
    auto* bl = new QHBoxLayout(body);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(18);
    // grade
    auto* left = new QWidget(body);
    auto* ll = new QVBoxLayout(left);
    ll->setContentsMargins(0, 0, 0, 0);
    ll->setSpacing(6);
    auto* gridBox = new QWidget(left);
    auto* grid = new QGridLayout(gridBox);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(4);
    const int wl = qMax(1, cal.weekdays.size());
    for (int i = 0; i < cal.weekdays.size(); ++i) {
        auto* l = new QLabel(cal.weekdays[i], gridBox);
        l->setObjectName(QStringLiteral("crMuted"));
        l->setAlignment(Qt::AlignCenter);
        grid->addWidget(l, 0, i);
        grid->setColumnStretch(i, 1);
    }
    const qint64 start = m_catalog.absoluteDay(m_year, m_calMonth, 1);
    const int lead = int(((start % wl) + wl) % wl);
    QHash<int, QStringList> dayEvents;
    for (const auto& ev : m_catalog.entries(K::Event)) {
        const QJsonValue y = w->field(ev.key(), QStringLiteral("year"));
        const QJsonObject d = w->field(ev.key(), QStringLiteral("date")).toObject();
        if (y.isDouble() && y.toInt() == m_year && d.value("month").toInt(-1) == m_calMonth) dayEvents[d.value("day").toInt()] << ev.name;
    }
    for (int d = 1; d <= m_catalog.monthDays(m_calMonth); ++d) {
        const qint64 abs = start + d - 1;
        QList<DayCell::MoonMark> moons;
        for (const auto& mo : cal.moons) {
            const int ph = WorldCatalog::moonPhase(mo, abs);
            const QColor mc2 = QColor::isValidColorName(mo.color) ? QColor(mo.color) : QColor("#dfe6ee");
            if (ph == 0) moons.append({mc2, true});
            else if (ph == mo.period / 2) moons.append({mc2, false});
        }
        auto* cell = new DayCell(d, moons, dayEvents.value(d), d == m_calDay, gridBox);
        cell->onClick = [this, d]() { m_calDay = m_calDay == d ? 0 : d; m_calEdit = false; QTimer::singleShot(0, this, [this]() { rebuildCalendar(); }); };
        const int pos = lead + d - 1;
        grid->addWidget(cell, 1 + pos / wl, pos % wl);
    }
    ll->addWidget(gridBox);
    if (!cal.moons.isEmpty()) {
        QStringList parts;
        for (const auto& mo : cal.moons) {
            const QString cc = QColor::isValidColorName(mo.color) ? mo.color : QStringLiteral("#dfe6ee");
            parts << tr("<span style='color:%1'>●</span> %2 cheia &nbsp; <span style='color:%1'>○</span> %2 nova").arg(cc, mo.name.toHtmlEscaped());
        }
        auto* legend = new QLabel(parts.join(QStringLiteral(" &nbsp;&nbsp; ")), left);
        legend->setObjectName(QStringLiteral("crNote"));
        legend->setTextFormat(Qt::RichText);
        ll->addWidget(legend);
    }
    if (m_calEdit) { auto* l = new QLabel(tr("Prévia ao vivo: a grade muda enquanto você edita."), left); l->setObjectName(QStringLiteral("crMuted")); ll->addWidget(l); }
    ll->addStretch(1);
    bl->addWidget(left, 3);
    // lado: dia aberto, meses, ano, resumo — ou o editor
    auto* side = new QWidget(body);
    side->setMinimumWidth(320);
    side->setMaximumWidth(460);
    auto* sl = new QVBoxLayout(side);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(8);
    if (m_calEdit) {
        sl->addWidget(buildCalendarEditor());
    } else {
        if (m_calDay > 0) sl->addWidget(buildDayPanel(m_calMonth, m_calDay));
        auto* mt = new QLabel(tr("Meses de %1").arg(m_year), side);
        mt->setObjectName(QStringLiteral("crSecTitle"));
        sl->addWidget(mt);
        auto* months = new QWidget(side);
        auto* mg = new QGridLayout(months);
        mg->setContentsMargins(0, 0, 0, 0);
        mg->setSpacing(4);
        QSet<int> withEvents;
        QList<QPair<QPair<int, int>, WorldCatalog::Entry>> yearEvents;
        for (const auto& ev : m_catalog.entries(K::Event)) {
            const QJsonValue y = w->field(ev.key(), QStringLiteral("year"));
            const QJsonObject d = w->field(ev.key(), QStringLiteral("date")).toObject();
            if (!y.isDouble() || y.toInt() != m_year || !d.contains("month")) continue;
            withEvents.insert(d.value("month").toInt());
            yearEvents.append({{d.value("month").toInt(), d.value("day").toInt()}, ev});
        }
        for (int i = 0; i < mc; ++i) {
            auto* b = new QToolButton(months);
            b->setObjectName(QStringLiteral("crTab"));
            b->setCheckable(true);
            b->setChecked(i == m_calMonth);
            b->setText(m_catalog.monthName(i) + (withEvents.contains(i) ? QStringLiteral(" •") : QString()));
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            connect(b, &QToolButton::clicked, this, [this, i]() { m_calMonth = i; m_calDay = 0; QTimer::singleShot(0, this, [this]() { rebuildCalendar(); }); });
            mg->addWidget(b, i / 3, i % 3);
        }
        sl->addWidget(months);
        auto* yt = new QLabel(tr("Neste ano"), side);
        yt->setObjectName(QStringLiteral("crSecTitle"));
        sl->addWidget(yt);
        std::sort(yearEvents.begin(), yearEvents.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (yearEvents.isEmpty()) { auto* l = new QLabel(tr("Nenhum evento com data em %1.").arg(m_year), side); l->setObjectName(QStringLiteral("crMuted")); sl->addWidget(l); }
        const QString css = QStringLiteral("<style>a{color:%1;font-weight:600;}</style>").arg(th().textPrimary);
        for (const auto& ye : yearEvents) {
            auto* l = new QLabel(css + QStringLiteral("<span style='color:%1;font-size:12px'>%2</span> &nbsp; <a href=\"go:%3\">%4</a>")
                                           .arg(th().textMuted, tr("%1 de %2", "calendário: dia e mês").arg(ye.first.second).arg(m_catalog.monthName(ye.first.first).toHtmlEscaped()),
                                                ye.second.key(), ye.second.name.toHtmlEscaped()), side);
            l->setObjectName(QStringLiteral("crChronText"));
            l->setTextFormat(Qt::RichText);
            connect(l, &QLabel::linkActivated, this, [this](const QString& href) { if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3)); });
            sl->addWidget(l);
        }
        auto* st = new QLabel(tr("Calendário do mundo"), side);
        st->setObjectName(QStringLiteral("crSecTitle"));
        sl->addWidget(st);
        int mn = 9999, mx = 0;
        for (const auto& mo : cal.months) { mn = qMin(mn, mo.days); mx = qMax(mx, mo.days); }
        QStringList lines;
        lines << tr("Ano de %1 dias: %2 meses de %3%4").arg(m_catalog.yearLength()).arg(cal.months.size())
                     .arg(mn == mx ? tr("%1 dias").arg(mn) : tr("%1 a %2 dias").arg(mn).arg(mx))
                     .arg(cal.extraDays > 0 ? tr(" e %1 %2 no fim").arg(cal.extraDays).arg(cal.extraName.toHtmlEscaped()) : QString());
        lines << tr("Semana de %1 dias: %2").arg(cal.weekdays.size()).arg(cal.weekdays.join(QStringLiteral(", ")).toHtmlEscaped());
        QStringList moonNames;
        for (const auto& mo : cal.moons) moonNames << tr("%1 (%2 dias)").arg(mo.name.toHtmlEscaped()).arg(mo.period);
        lines << (moonNames.isEmpty() ? tr("Sem luas") : tr("Luas: %1").arg(moonNames.join(tr(" e "))));
        for (const auto& e : cal.eras) lines << tr("%1 (%2) a partir do ano %3").arg(e.name.toHtmlEscaped(), e.abbr.toHtmlEscaped()).arg(e.startYear);
        auto* summary = new QLabel(QStringLiteral("• ") + lines.join(QStringLiteral("<br>• ")), side);
        summary->setObjectName(QStringLiteral("crNote"));
        summary->setTextFormat(Qt::RichText);
        summary->setWordWrap(true);
        sl->addWidget(summary);
    }
    sl->addStretch(1);
    bl->addWidget(side, 2);
    root->addWidget(body, 1);
    QWidget* old = m_calScroll->takeWidget();
    m_calScroll->setWidget(page);
    if (old) old->deleteLater();
}

void CriadorWindow::rebuildCoherence()
{
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("crPage"));
    auto* vl = new QVBoxLayout(page);
    vl->setContentsMargins(26, 18, 26, 24);
    vl->setSpacing(10);
    const auto all = m_catalog.alerts();
    QList<WorldCatalog::Alert> open;
    int ignored = 0;
    for (const auto& a : all) { if (m_catalog.isIgnored(a)) ++ignored; else open.append(a); }
    auto* head = new QWidget(page);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    auto* title = new QLabel(open.isEmpty() ? tr("Tudo bate") : (open.size() == 1 ? tr("1 coisa não bate") : tr("%1 coisas não batem").arg(open.size())), head);
    title->setObjectName(QStringLiteral("crViewTitle"));
    title->setFont(serif(24));
    auto* sub = new QLabel(tr("O Qenna cruza fichas, família, eventos e o manuscrito. Ele avisa, não trava nada."), head);
    sub->setObjectName(QStringLiteral("crSub"));
    hl->addWidget(title);
    hl->addStretch(1);
    hl->addWidget(sub);
    vl->addWidget(head);
    if (open.isEmpty()) {
        auto* ok = new QLabel(tr("Nenhuma contradição entre datas, reinados, família e eventos."), page);
        ok->setObjectName(QStringLiteral("crAllOk"));
        vl->addWidget(ok);
    }
    for (const auto& a : open) vl->addWidget(buildAlertCard(a, false));
    if (ignored) {
        auto* row = new QWidget(page);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        auto* l = new QLabel(ignored == 1 ? tr("1 aviso ignorado.") : tr("%1 avisos ignorados.").arg(ignored), row);
        l->setObjectName(QStringLiteral("crMuted"));
        auto* again = new QToolButton(row);
        again->setObjectName(QStringLiteral("crAdd"));
        again->setText(tr("mostrar de novo"));
        connect(again, &QToolButton::clicked, this, [this]() { m_catalog.clearIgnored(); });
        rl->addWidget(l);
        rl->addWidget(again);
        rl->addStretch(1);
        vl->addWidget(row);
    }
    auto* rules = new QLabel(tr("<b>O que é conferido</b><br>• Reinado, liderança ou posse fora da vida da pessoa<br>• Pai ou mãe jovem demais, ou filho que nasce depois da morte do pai ou da mãe<br>• Participante de evento que ainda não tinha nascido ou já tinha morrido<br>• Lugares de dentro somando mais gente que o lugar (ou o mundo)<br>• Personagem que aparece num capítulo que se passa antes de nascer ou depois de morrer (pelo “quando se passa” do capítulo)<br>• Quem usa um sistema sem ser de um povo que pode usar, ou que morreu antes de o sistema existir"), page);
    rules->setObjectName(QStringLiteral("crRules"));
    rules->setWordWrap(true);
    vl->addSpacing(8);
    vl->addWidget(rules);
    vl->addStretch(1);
    QWidget* old = m_coerScroll->takeWidget();
    m_coerScroll->setWidget(page);
    if (old) old->deleteLater();
}

QWidget* CriadorWindow::buildChronology(const WorldCatalog::Entry& e)
{
    const auto items = m_catalog.chronology(e);
    if (items.size() < 2) return nullptr;
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crSection"));
    auto* vl = new QVBoxLayout(sec);
    vl->setContentsMargins(0, 10, 0, 6);
    vl->setSpacing(2);
    auto* title = new QLabel(tr("Cronologia"), sec);
    title->setObjectName(QStringLiteral("crSecTitle"));
    vl->addWidget(title);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(3);
    grid->setColumnMinimumWidth(0, 44);
    grid->setColumnStretch(2, 1);
    const QString linkCss = QStringLiteral("<style>a{color:%1;font-weight:600;}</style>").arg(th().textPrimary);
    int row = 0;
    bool nowDone = false;
    const auto addRow = [&](int year, const QString& html, bool now, bool future) {
        auto* y = new QLabel(QString::number(year), sec);
        y->setObjectName(now ? QStringLiteral("crChronNow") : QStringLiteral("crChronYear"));
        y->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        auto* dot = new Dot(now ? tc(th().accentDefault) : tc(th().textMuted), sec);
        auto* t = new QLabel(now ? tr("ano escolhido") : linkCss + html, sec);
        t->setObjectName(now ? QStringLiteral("crChronNow") : QStringLiteral("crChronText"));
        t->setTextFormat(Qt::RichText);
        t->setWordWrap(true);
        connect(t, &QLabel::linkActivated, this, [this](const QString& href) { if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3)); });
        if (future) for (QWidget* w : {static_cast<QWidget*>(y), static_cast<QWidget*>(t)}) {
            auto* fx = new QGraphicsOpacityEffect(w);
            fx->setOpacity(.45);
            w->setGraphicsEffect(fx);
        }
        grid->addWidget(y, row, 0);
        grid->addWidget(dot, row, 1, Qt::AlignCenter);
        grid->addWidget(t, row, 2);
        ++row;
    };
    for (const auto& it : items) {
        if (it.secret && m_hideSecrets) continue;
        if (!nowDone && it.year > m_year) { addRow(m_year, {}, true, false); nowDone = true; }
        QString html = it.html;
        if (!it.tag.isEmpty()) html += QStringLiteral(" <span style='color:%1;font-size:11px;'>%2</span>").arg(th().textMuted, it.tag.toHtmlEscaped());
        addRow(it.year, html, false, it.year > m_year);
    }
    if (!nowDone) addRow(m_year, {}, true, false);
    vl->addLayout(grid);
    auto* hint = new QLabel(tr("Montada sozinha com datas, reinados, família e eventos. Arraste o ano e o marcador anda."), sec);
    hint->setObjectName(QStringLiteral("crMuted"));
    hint->setWordWrap(true);
    vl->addWidget(hint);
    return sec;
}

void CriadorWindow::refreshAll()
{
    const auto& w = m_catalog.sources().world;
    m_worldName->setText(w && !w->world().name.isEmpty() ? w->world().name : tr("Seu mundo"));
    m_worldBtn->setText(m_worldName->text());
    const auto range = m_catalog.yearRange();
    if (!m_yearTouched) m_year = m_catalog.defaultYear();
    m_year = qBound(range.min, m_year, range.max);
    m_ruler->setRange(range.min, range.max);
    m_ruler->setValue(m_year);
    QList<int> ticks;
    QList<QPair<int, int>> bands;
    if (w) {
        for (const auto& ev : m_catalog.entries(K::Event)) {
            const QJsonValue y = w->field(ev.key(), QStringLiteral("year"));
            if (y.isDouble()) ticks << y.toInt();
        }
        for (const auto& r : w->relations())
            if (r.kind == QStringLiteral("war") && r.from) bands << qMakePair(*r.from, r.to.value_or(range.max));
    }
    m_ruler->setMarks(ticks, bands);
    setYear(m_year);
    if (m_readerBtn->text().isEmpty()) setReaderMode(false);
    rebuildRail();
    rebuildList();
    rebuildPage();
    rebuildTabs();
    rebuildView();
}

void CriadorWindow::setYear(int year)
{
    const bool changed = year != m_year;
    m_year = year;
    const auto& w = m_catalog.sources().world;
    const QString era = m_catalog.eraAbbr(year);
    m_yearLabel->setText(era.isEmpty() ? tr("Ano %1").arg(year)
                                       : tr("Ano %1 <span style='font-size:12px;font-family:sans-serif;color:%3'>%2</span>")
                                             .arg(year).arg(era.toHtmlEscaped(), th().accentDefault));
    if (changed) {
        rebuildList();
        const int keep = m_scroll->verticalScrollBar()->value();
        rebuildPage();
        m_scroll->verticalScrollBar()->setValue(keep);
        if (m_view != QStringLiteral("ficha")) rebuildView();
    }
}

void CriadorWindow::rebuildRail()
{
    while (QLayoutItem* it = m_railLayout->takeAt(0)) {
        // Esconde já: o botão clicado pode ser o próprio remetente, então só some de vez depois.
        if (it->widget()) { it->widget()->hide(); it->widget()->deleteLater(); }
        delete it;
    }
    auto* title = new QLabel(tr("Seu mundo"), m_rail);
    title->setObjectName(QStringLiteral("crRailTitle"));
    title->setVisible(!railIcons());
    m_railLayout->addWidget(title);
    const qreal dpr = devicePixelRatioF();
    for (K k : WorldCatalog::railKinds()) {
        auto* b = new QToolButton(m_rail);
        b->setObjectName(QStringLiteral("crKind"));
        b->setCheckable(true);
        b->setChecked(k == m_kind);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolButtonStyle(railIcons() ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        const QColor ic = k == m_kind ? tc(th().accentDefault) : tc(th().textMuted);
        b->setIcon(QIcon(WorldCatalog::kindIcon(k, ic, 18, dpr)));
        b->setIconSize(QSize(18, 18));
        const QString plural = m_galaxyOn && k == K::Place ? tr("Astros") : WorldCatalog::kindPlural(k);
        b->setText(QStringLiteral("%1   %2").arg(plural).arg(m_catalog.entries(k).size()));
        b->setToolTip(plural);
        connect(b, &QToolButton::clicked, this, [this, k]() { selectKind(k); });
        m_railLayout->addWidget(b);
    }
    m_railLayout->addStretch(1);
}

void CriadorWindow::selectKind(K kind)
{
    if (m_kind != kind) {
        m_kind = kind;
        m_selected.clear();
        m_search->clear();
    }
    rebuildRail();
    rebuildList();
    rebuildPage();
}

void CriadorWindow::refreshTrashButton()
{
    int trashed = 0;
    if (auto* w = m_catalog.sources().world)
        for (const auto& t : w->trashedEntities()) if (t.kind == m_kind) ++trashed;
    if (m_kind == K::System && m_catalog.sources().systems) trashed = m_catalog.sources().systems->trashedSystems().size();
    if (m_kind == K::Place && m_catalog.sources().places) trashed = m_catalog.sources().places->trashed().size();
    if ((m_kind == K::Character || m_kind == K::Item) && m_catalog.sources().project) {
        const QString type = m_kind == K::Character ? QStringLiteral("character") : QStringLiteral("object");
        for (const auto& t : m_catalog.sources().project->trashedDrawerItems()) if (t.elementType == type) ++trashed;
    }
    m_trashBtn->setVisible(trashed > 0 && !m_collapsed);
    m_trashBtn->setText(tr("Lixeira (%1)").arg(trashed));
    m_trashBtn->setToolTip(tr("Fichas mandadas pra lixeira. Clique pra restaurar."));
}

void CriadorWindow::showTrashMenu()
{
    if (m_kind == K::System) {
        ConstrutorStore* st = m_catalog.sources().systems;
        if (!st || st->trashedSystems().isEmpty()) return;
        QMenu menu(m_trashBtn);
        for (const auto& sy : st->trashedSystems()) {
            const QString id = sy.id;
            menu.addAction(tr("Restaurar “%1”").arg(sy.name), this, [this, st, id]() { m_selected = id; st->restoreSystem(id); });
        }
        menu.exec(m_trashBtn->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
        return;
    }
    if ((m_kind == K::Character || m_kind == K::Item) && m_catalog.sources().project) {
        const QString type = m_kind == K::Character ? QStringLiteral("character") : QStringLiteral("object");
        QMenu menu(m_trashBtn);
        for (const auto& t : m_catalog.sources().project->trashedDrawerItems()) {
            if (t.elementType != type) continue;
            const QString id = t.id;
            menu.addAction(tr("Restaurar “%1”").arg(t.title), this, [this, id]() {
                if (m_catalog.restoreDrawerEntry(id)) { m_selected = id; refreshAll(); }
            });
        }
        if (menu.isEmpty()) return;
        menu.exec(m_trashBtn->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
        return;
    }
    if (m_kind == K::Place) {
        TerritorioStore* ps = m_catalog.sources().places;
        if (!ps || ps->trashed().isEmpty()) return;
        QMenu menu(m_trashBtn);
        for (const auto& tr_ : ps->trashed()) {
            const QString id = tr_.t.id;
            menu.addAction(tr("Restaurar “%1”").arg(tr_.t.name), this, [this, ps, id]() { m_selected = id; ps->restoreTerritorio(id); });
        }
        menu.exec(m_trashBtn->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
        return;
    }
    WorldStore* w = m_catalog.sources().world;
    if (!w) return;
    QMenu menu(m_trashBtn);
    int n = 0;
    for (const auto& e : w->trashedEntities()) {
        if (e.kind != m_kind) continue;
        ++n;
        const QString id = e.id;
        menu.addAction(tr("Restaurar “%1”").arg(e.name), this, [this, w, id]() { w->restoreEntity(id); m_selected = id; });
    }
    if (!n) return;
    menu.exec(m_trashBtn->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
}

void CriadorWindow::changeImage(const WorldCatalog::Entry& e)
{
    const QString start = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString file = QFileDialog::getOpenFileName(this, tr("Escolher imagem"), start, tr("Imagens (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (file.isEmpty()) return;
    QImageReader reader(file);
    reader.setAutoTransform(true);
    const QImage src = reader.read();
    if (src.isNull()) { flash(tr("Não consegui abrir essa imagem.")); return; }
    // recorte livre: a mesma imagem serve de faixa larga e de medalhão (o centro)
    QImage img = ImageCropDialog::cropRegion(src, this, tr("Recortar imagem"));
    if (img.isNull()) return;
    if (img.width() > 1800) img = img.scaledToWidth(1800, Qt::SmoothTransformation);
    QByteArray jpg;
    QBuffer buf(&jpg);
    buf.open(QIODevice::WriteOnly);
    img.convertToFormat(QImage::Format_RGB32).save(&buf, "JPG", 86);
    if (WorldStore::isOwnKind(e.kind)) {
        if (auto* w = m_catalog.sources().world) w->setEntityImage(e.id, jpg);
    } else if (e.kind == K::System) {
        if (auto* w = m_catalog.sources().world) w->setOwnerImage(e.key(), jpg);
    } else if (e.kind == K::Place) {
        if (auto* p = m_catalog.sources().places) p->updateTerritorioAvatar(e.id, QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(jpg.toBase64()));
    }
}

void CriadorWindow::rebuildList()
{
    m_newBtn->setVisible(WorldCatalog::canCreate(m_kind));
    refreshTrashButton();
    m_newBtn->setToolTip(tr("Nova ficha: %1").arg(WorldCatalog::kindSingular(m_kind).toLower()));
    m_tree->setVisible(treeShown());
    m_list->setVisible(!treeShown());
    if (treeShown()) {
        m_newBtn->setToolTip(tr("Criar um território, sistema, mundo..."));
        if (m_selected.isEmpty()) m_selected = m_galaxy->placeOf(QStringLiteral("GAL"));   // nada aberto = a galáxia
        rebuildTree();
        return;
    }
    auto all = m_catalog.entries(m_kind);
    if (m_selected.isEmpty() && !all.isEmpty()) m_selected = all.first().id;
    const int keep = m_list->verticalScrollBar()->value();
    m_list->clear();
    const QString f = m_filter.trimmed();
    // Mundo real (Lab): os lugares em dois grupos, os que vieram da Terra e os que a história inventou
    const bool grouped = m_kind == K::Place && realMode();
    m_list->setUniformItemSizes(!grouped);
    int split = -1;
    if (grouped) {
        std::stable_partition(all.begin(), all.end(), [this](const WorldCatalog::Entry& e) { const real::Item* it = realItem(e.id); return it && it->isReal(); });
        split = 0;
        for (const auto& e : all) { const real::Item* it = realItem(e.id); if (it && it->isReal()) ++split; }
    }
    const auto groupRow = [&](const QString& text, int kind) {
        auto* h = new QListWidgetItem(m_list);
        h->setFlags(Qt::NoItemFlags);
        h->setData(RowHead, kind);
        h->setData(RowName, text);
        h->setSizeHint(QSize(0, kind == 1 ? 28 : 24));
    };
    int shown = 0;
    for (int n = 0; n < all.size(); ++n) {
        const auto& e = all[n];
        if (grouped && (n == 0 || n == split)) {
            if (n == 0) {
                groupRow(tr("Do mundo real"), 1);
                if (split == 0 && f.isEmpty()) groupRow(tr("Nenhum ainda."), 2);
            }
            if (n == split) groupRow(tr("Inventados"), 1);
        }
        if (!f.isEmpty() && !e.name.contains(f, Qt::CaseInsensitive)) continue;
        ++shown;
        auto* item = new QListWidgetItem(m_list);
        item->setData(Qt::UserRole, e.id);
        item->setToolTip(e.name);
        QString subText = e.subtitle;
        bool dim = false;
        if (e.kind == K::Character) {
            const auto life = m_catalog.lifeAt(e.id, m_year);
            const auto w = m_catalog.sources().world;
            const QString owner = e.key();
            if (life == WorldCatalog::Life::Dead) { subText = tr("† %1 · %2").arg(w->field(owner, "death").toInt()).arg(e.subtitle); dim = true; }
            if (life == WorldCatalog::Life::Unborn) { subText = tr("nasce em %1 · %2").arg(w->field(owner, "birth").toInt()).arg(e.subtitle); dim = true; }
        }
        if (e.kind == K::System && m_catalog.systemGone(e.id, m_year)) {
            const auto since = m_catalog.systemSince(e.id);
            subText = (since && m_year < *since ? tr("surge em %1 · %2").arg(*since) : tr("até %1 · %2").arg(m_catalog.systemUntil(e.id).value_or(0))).arg(e.subtitle);
            dim = true;
        }
        if (grouped) if (const real::Item* rit = realItem(e.id)) subText = real::Facts::kindLine(*rit);
        item->setData(RowName, e.name);
        item->setData(RowSub, subText);
        item->setData(RowDim, dim);
        item->setSizeHint(QSize(0, 46));
        if (e.id == m_selected) item->setSelected(true);
    }
    if (grouped && all.isEmpty()) {   // mundo vazio: os dois grupos, vazios
        groupRow(tr("Do mundo real"), 1);
        groupRow(tr("Nenhum ainda."), 2);
    }
    if (grouped && split == all.size()) {   // nada inventado ainda
        groupRow(tr("Inventados"), 1);
        if (f.isEmpty()) groupRow(tr("Nenhum ainda."), 2);
    }
    Q_UNUSED(shown);
    m_list->verticalScrollBar()->setValue(keep);
}

void CriadorWindow::rebuildPage()
{
    const int keep = m_scroll->verticalScrollBar()->value();
    // quem estava digitando termina antes: o campo vai embora e levaria o texto junto (e o foco cairia no nome da ficha nova)
    if (QWidget* was = QApplication::focusWidget(); treeShown() && was && m_scroll->widget() && m_scroll->widget()->isAncestorOf(was)) was->clearFocus();
    const auto e = m_catalog.entry(m_kind, m_selected);
    QWidget* page = nullptr;
    if (e) {
        page = buildFicha(*e);
    } else if (treeShown()) {
        page = new QWidget;   // a galáxia ainda está abrindo
    } else {
        page = new QWidget;
        auto* l = new QVBoxLayout(page);
        auto* msg = new QLabel(m_kind == K::Place && realMode()
                                   ? tr("Mundo vazio. Clique em \"+ Novo\" pra trazer um lugar real do mapa, desenhar um território ou marcar um lugar inventado.")
                               : m_kind == K::Event
                                   ? tr("Nenhum evento ainda. Clique em \"+ Novo\" pra criar: ele entra na Timeline também.")
                               : (m_kind == K::Character || m_kind == K::Item)
                                   ? tr("Nada aqui ainda. Clique em \"+ Novo\" pra criar: a ficha aparece na gaveta também.")
                                   : tr("Nada aqui ainda. Clique em \"+ Novo\" pra criar."),
                               page);
        msg->setObjectName(QStringLiteral("crEmpty"));
        msg->setWordWrap(true);
        l->addWidget(msg);
        l->addStretch(1);
    }
    page->setObjectName(QStringLiteral("crPage"));
    QWidget* old = m_scroll->takeWidget();
    m_scroll->setWidget(page);
    if (old) old->deleteLater();
    m_scroll->verticalScrollBar()->setValue(keep);
    updateMinimap(e);   // antes da faixa: ela olha se o minimapa está à vista
    if (m_header) { m_header->hide(); m_header->deleteLater(); m_header = nullptr; }
    if (e && !m_galaxyOn) { m_header = buildHeader(*e); m_headerLayout->addWidget(m_header); }   // na galáxia, o título mora na ficha
    updateStrip(e);
    const QString owner = e ? e->key() : QString();
    m_article->setYear(m_year);
    if (m_pageIn) syncPage();
    else m_article->setVisible(e && !isMapOnly(*e));
    if (owner != m_article->owner()) m_article->setOwner(owner);
    else m_article->externalChanged();
}

void CriadorWindow::navigate(const QString& ownerKey)
{
    K kind;
    QString id;
    if (!WorldStore::splitOwnerKey(ownerKey, &kind, &id) || !m_catalog.entryByKey(ownerKey)) return;
    m_kind = kind;
    m_selected = id;
    m_search->clear();
    if (m_view != QStringLiteral("mapa")) m_view = QStringLiteral("ficha");   // na Mesa do cartógrafo, o dossiê troca e o mapa fica
    m_relFormOpen = false;
    rebuildRail();
    rebuildList();
    rebuildPage();
    rebuildTabs();
    rebuildView();
    m_scroll->verticalScrollBar()->setValue(0);
}

void CriadorWindow::openEntry(K kind, const QString& id)
{
    navigate(WorldStore::ownerKey(kind, id));
}

void CriadorWindow::openPlaceArticle(const QString& placeId, const QString& nodeId)
{
    navigate(WorldStore::ownerKey(K::Place, placeId));
    if (!nodeId.isEmpty() && m_article) m_article->openArticle(QStringLiteral("p:") + nodeId);
}

void CriadorWindow::openSystem(const QString& systemId, const QString& nodeId)
{
    navigate(WorldStore::ownerKey(K::System, systemId));
    if (m_article && m_selected == systemId && m_kind == K::System) m_article->showRules(nodeId);
}

void CriadorWindow::createNew()
{
    if (treeShown()) { if (m_galaxy->loaded()) astroNewMenu(); return; }
    if (m_kind == K::System) {   // escolhe a área antes: o espectro e o modelo vêm dela
        if (m_view == QStringLiteral("novo")) setView(QStringLiteral("ficha"));
        else openNovo(m_newCat);
        return;
    }
    if (m_kind == K::Place && realMode()) { realNewMenu(); return; }   // com a Terra de verdade: como o lugar entra
    createPlain();
}

void CriadorWindow::createPlain()
{
    QString base = m_kind == K::Character ? tr("Novo personagem")
                 : m_kind == K::Item ? tr("Novo objeto")
                 : tr("Nova ficha");
    // nada de dois "Novo personagem" iguais na lista
    if (!m_catalog.nameTaken(m_kind, base, QString()).isEmpty()) {
        int n = 2;
        while (!m_catalog.nameTaken(m_kind, QStringLiteral("%1 %2").arg(base).arg(n), QString()).isEmpty()) ++n;
        base = QStringLiteral("%1 %2").arg(base).arg(n);
    }
    const QString id = m_catalog.create(m_kind, base);   // evento: abre a janela da Timeline
    if (id.isEmpty()) return;
    m_selected = id;
    refreshAll();
    focusName();
}

void CriadorWindow::trashEntries(K kind, const QStringList& ids)
{
    QStringList done, names;
    for (const QString& id : ids) {
        const QString name = m_catalog.name(kind, id);
        bool ok = false;
        if (kind == K::System) { if (auto* st = m_catalog.sources().systems) ok = st->removeSystem(id); }
        else if (kind == K::Place) { if (auto* ps = m_catalog.sources().places) ok = ps->trashTerritorio(id); }
        else if (kind == K::Character || kind == K::Item) ok = m_catalog.trashDrawerEntry(id);
        else if (auto* w = m_catalog.sources().world) { w->trashEntity(id); ok = true; }
        if (!ok) continue;
        done << id;
        names << name;
        if (m_selected == id) m_selected.clear();
    }
    if (done.isEmpty()) return;
    const QString msg = done.size() == 1 ? tr("“%1” foi pra lixeira.").arg(names.first())
                                         : tr("%n fichas foram pra lixeira.", nullptr, int(done.size()));
    pushUndo(msg, [this, kind, done]() {
        for (const QString& id : done) {
            if (kind == K::System) { if (auto* st = m_catalog.sources().systems) st->restoreSystem(id); }
            else if (kind == K::Place) { if (auto* ps = m_catalog.sources().places) ps->restoreTerritorio(id); }
            else if (kind == K::Character || kind == K::Item) m_catalog.restoreDrawerEntry(id);
            else if (auto* w = m_catalog.sources().world) w->restoreEntity(id);
        }
        if (done.size() == 1) m_selected = done.first();
        refreshAll();
    });
    refreshAll();
}

void CriadorWindow::pushUndo(const QString& msg, std::function<void()> undo)
{
    m_fichaUndo.append({ msg, std::move(undo) });
    if (m_fichaUndo.size() > 50) m_fichaUndo.removeFirst();
    flash(msg, tr("Desfazer"), [this]() { undoFicha(); });
}

bool CriadorWindow::undoFicha()
{
    if (m_fichaUndo.isEmpty()) return false;
    const UndoStep st = m_fichaUndo.takeLast();
    if (st.fn) st.fn();
    flash(tr("Desfeito."));
    return true;
}

void CriadorWindow::keyPressEvent(QKeyEvent* event)
{
    // chega aqui quando ninguém de dentro quis a tecla (as caixas de texto desfazem o próprio texto)
    if (event->matches(QKeySequence::Undo) && undoFicha()) { event->accept(); return; }
    if (event->key() == Qt::Key_Escape && m_inCarto && !m_paint.isEmpty()) { setPaint(QString()); event->accept(); return; }
    QWidget::keyPressEvent(event);
}

// ================================================================ ficha

QWidget* CriadorWindow::chip(const QString& ownerKey, const QString& extra, std::function<void()> onRemove, bool secret,
                             const QString& label, std::function<void()> onClick)
{
    auto* w = new HoverRow;
    w->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(7);
    K kind;
    QString id;
    WorldStore::splitOwnerKey(ownerKey, &kind, &id);
    l->addWidget(new Dot(m_catalog.colorOf(kind, id, m_year), w), 0, Qt::AlignVCenter);
    auto* b = new QToolButton(w);
    b->setObjectName(QStringLiteral("crChip"));
    b->setText(label.isEmpty() ? m_catalog.nameByKey(ownerKey) : label);
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QToolButton::clicked, this, [this, ownerKey, onClick]() { if (onClick) onClick(); else navigate(ownerKey); });
    l->addWidget(b);
    if (!extra.isEmpty()) {
        auto* p = new QLabel(extra, w);
        p->setObjectName(QStringLiteral("crPeriod"));
        l->addWidget(p);
    }
    if (secret) {
        auto* lock = new QLabel(w);
        lock->setPixmap(WorldCatalog::icon(QStringLiteral("lock"), QColor("#d98fa5"), 12, devicePixelRatioF()));
        lock->setToolTip(tr("Segredo: fica fora das exportações"));
        l->addWidget(lock);
    }
    if (onRemove) {
        auto* x = new QToolButton(w);
        x->setObjectName(QStringLiteral("crChipX"));
        x->setText(QStringLiteral("×"));
        x->setToolTip(tr("Desligar"));
        x->setCursor(Qt::PointingHandCursor);
        x->setVisible(false);
        connect(x, &QToolButton::clicked, this, [onRemove]() { onRemove(); });
        l->addWidget(x);
        w->hoverOnly << x;
    }
    return w;
}

QWidget* CriadorWindow::addButton(const QString& text, K target, std::function<void(const QString&)> onPick)
{
    auto* b = new QToolButton;
    b->setObjectName(QStringLiteral("crAdd"));
    b->setText(text);
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QToolButton::clicked, this, [this, b, target, onPick]() {
        QMenu menu(b);
        const auto options = m_catalog.entries(target);
        if (options.isEmpty() && !(target == K::Place && m_galaxyOn)) {
            menu.addAction(tr("Nenhum %1 ainda").arg(WorldCatalog::kindSingular(target).toLower()))->setEnabled(false);
        }
        const qreal dpr = devicePixelRatioF();
        for (const auto& o : options) {
            if (o.kind == m_kind && o.id == m_selected) continue;
            auto* a = menu.addAction(QIcon(m_catalog.portrait(o, 18, dpr, m_year)), o.name);
            const QString id = o.id;
            connect(a, &QAction::triggered, this, [onPick, id]() { onPick(id); });
        }
        if (target == K::Place) addAstroOptions(&menu, onPick);
        menu.exec(b->mapToGlobal(QPoint(0, b->height())));
    });
    return b;
}

QWidget* CriadorWindow::buildField(const WorldCatalog::Entry& e, const FieldDef& def)
{
    WorldStore* w = m_catalog.sources().world;
    const QString owner = e.key();
    const QJsonValue v = w ? w->field(owner, def.key) : QJsonValue();
    const bool secret = w && w->isSecret(owner, def.key);

    switch (def.type) {
    case FieldType::Text: {
        auto* ed = new QLineEdit(v.toString());
        ed->setObjectName(QStringLiteral("crText"));
        ed->setPlaceholderText(QStringLiteral("—"));
        connect(ed, &QLineEdit::editingFinished, this, [w, owner, def, ed]() {
            if (w) w->setField(owner, def.key, ed->text().trimmed());
        });
        return ed;
    }
    case FieldType::Year: {
        auto* box = new QWidget;
        auto* l = new QHBoxLayout(box);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(6);
        auto* ed = new QLineEdit(v.isDouble() ? QString::number(v.toInt()) : QString());
        ed->setObjectName(QStringLiteral("crText"));
        ed->setPlaceholderText(QStringLiteral("—"));
        ed->setValidator(new QIntValidator(-1000000, 1000000, ed));
        ed->setFixedWidth(96);
        connect(ed, &QLineEdit::editingFinished, this, [w, owner, def, ed]() {
            if (!w) return;
            const QString t = ed->text().trimmed();
            w->setField(owner, def.key, t.isEmpty() ? QJsonValue() : QJsonValue(t.toInt()));
        });
        l->addWidget(ed);
        QString note;
        if (e.kind == K::Character && v.isDouble()) {
            const QJsonValue birth = w->field(owner, QStringLiteral("birth"));
            if (def.key == QStringLiteral("death") && birth.isDouble()) note = tr("aos %1").arg(v.toInt() - birth.toInt());
            if (def.key == QStringLiteral("birth") && m_catalog.lifeAt(e.id, m_year) == WorldCatalog::Life::Alive)
                note = tr("%1 anos em %2").arg(m_year - v.toInt()).arg(m_year);
        }
        if (!note.isEmpty()) {
            auto* n = new QLabel(note, box);
            n->setObjectName(QStringLiteral("crNote"));
            l->addWidget(n);
        }
        l->addStretch(1);
        return box;
    }
    case FieldType::Link:
    case FieldType::Links: {
        auto* box = new QWidget;
        auto* fl = new FlowLayout(box, 12);
        QStringList ids;
        if (def.type == FieldType::Link) { if (!v.toString().isEmpty()) ids << v.toString(); }
        else for (const auto& x : v.toArray()) ids << x.toString();
        for (const QString& id : ids) {
            if (!m_catalog.entry(def.target, id)) continue;
            fl->addWidget(chip(WorldStore::ownerKey(def.target, id), {}, [this, w, owner, def, id]() {
                if (!w) return;
                const QJsonValue before = w->field(owner, def.key);
                pushUndo(tr("Ligação com “%1” tirada.").arg(m_catalog.name(def.target, id)), [w, owner, def, before]() {
                    w->setField(owner, def.key, before);
                });
                if (def.type == FieldType::Link) { w->setField(owner, def.key, QJsonValue()); return; }
                QJsonArray a = w->field(owner, def.key).toArray();
                for (int i = a.size() - 1; i >= 0; --i) if (a[i].toString() == id) a.removeAt(i);
                w->setField(owner, def.key, a);
            }, secret));
        }
        if (def.type == FieldType::Links || ids.isEmpty()) {
            fl->addWidget(addButton(ids.isEmpty() ? tr("+ ligar") : QStringLiteral("+"), def.target, [w, owner, def](const QString& id) {
                if (!w) return;
                if (def.type == FieldType::Link) { w->setField(owner, def.key, id); return; }
                QJsonArray a = w->field(owner, def.key).toArray();
                for (const auto& x : a) if (x.toString() == id) return;
                a.append(id);
                w->setField(owner, def.key, a);
            }));
        }
        return box;
    }
    case FieldType::Reign: {
        auto* box = new QWidget;
        auto* vl = new QVBoxLayout(box);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(2);
        const auto list = readReign(v);
        // A barra mede só o trecho que interessa: os períodos dela e o ano escolhido.
        WorldCatalog::Range range{m_year, m_year};
        for (const auto& p : list) {
            if (p.from) range.min = qMin(range.min, *p.from);
            if (p.to) range.max = qMax(range.max, *p.to);
        }
        range.min -= 8;
        range.max += 8;
        static const QList<QColor> pal{QColor("#d97757"), QColor("#e3b56b"), QColor("#c7a3d9"), QColor("#8fb3c9"), QColor("#8fbf9f"), QColor("#e39a8a")};
        const auto cur = currentAt(list, m_year);
        if (!list.isEmpty()) {
            QList<ReignBar::Seg> segs;
            for (int i = 0; i < list.size(); ++i) {
                const auto& p = list[i];
                const QColor c = def.target == K::Faction ? m_catalog.colorOf(K::Faction, p.id, m_year) : pal.at(i % pal.size());
                segs.append({p.from.value_or(range.min), p.to.value_or(range.max), c,
                             m_catalog.name(def.target, p.id).section(QLatin1Char(' '), 0, 0),
                             cur && cur->id == p.id && cur->from == p.from, WorldStore::ownerKey(def.target, p.id)});
            }
            auto* bar = new ReignBar(segs, range.min, range.max, m_year, box);
            bar->onClick = [this](const QString& k) { navigate(k); };
            vl->addWidget(bar);
        }
        for (int i = 0; i < list.size(); ++i) {
            const auto& p = list[i];
            auto* row = new HoverRow(box);
            auto* rl = new QHBoxLayout(row);
            rl->setContentsMargins(0, 0, 0, 0);
            rl->setSpacing(8);
            const QString per = tr("%1 a %2").arg(p.from ? QString::number(*p.from) : QStringLiteral("?"),
                                                  p.to ? QString::number(*p.to) : tr("hoje"));
            rl->addWidget(chip(WorldStore::ownerKey(def.target, p.id), per, {}, secret));
            if (cur && cur->id == p.id && cur->from == p.from) {
                auto* now = new QLabel(tr("agora"), row);
                now->setObjectName(QStringLiteral("crNow"));
                rl->addWidget(now);
            }
            rl->addStretch(1);
            auto* x = new QToolButton(row);
            x->setObjectName(QStringLiteral("crChipX"));
            x->setText(QStringLiteral("×"));
            x->setToolTip(tr("Remover"));
            x->setVisible(false);
            connect(x, &QToolButton::clicked, this, [this, w, owner, def, i]() {
                const QJsonValue before = w->field(owner, def.key);
                pushUndo(tr("Período tirado."), [w, owner, def, before]() { w->setField(owner, def.key, before); });
                auto l = readReign(w->field(owner, def.key));
                if (i < l.size()) l.removeAt(i);
                w->setField(owner, def.key, writeReign(l));
            });
            rl->addWidget(x);
            row->hoverOnly << x;
            vl->addWidget(row);
        }
        const int y = m_year;
        vl->addWidget(addButton(tr("+ novo a partir de %1").arg(y), def.target, [w, owner, def, y](const QString& id) {
            w->setField(owner, def.key, writeReign(addFromYear(readReign(w->field(owner, def.key)), id, y)));
        }), 0, Qt::AlignLeft);
        return box;
    }
    case FieldType::CalendarDate: {
        const auto& cal = w->world().calendar;
        auto* box = new QWidget;
        auto* l = new QHBoxLayout(box);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(6);
        const QJsonObject d = v.toObject();
        auto* day = new QSpinBox(box);
        day->setObjectName(QStringLiteral("crSpin"));
        auto* month = new QComboBox(box);
        month->setObjectName(QStringLiteral("crCombo"));
        month->addItem(QStringLiteral("—"), -1);
        for (int i = 0; i < cal.months.size(); ++i) month->addItem(cal.months[i].name, i);
        const int mi = d.contains("month") ? d.value("month").toInt() : -1;
        month->setCurrentIndex(qBound(0, mi + 1, month->count() - 1));
        const auto days = [&cal](int m) { return m >= 0 && m < cal.months.size() ? cal.months[m].days : 30; };
        day->setRange(1, days(mi));
        day->setValue(qMax(1, d.value("day").toInt(1)));
        day->setEnabled(mi >= 0);
        const auto commit = [w, owner, def, month, day]() {
            const int m = month->currentData().toInt();
            if (m < 0) w->setField(owner, def.key, QJsonValue());
            else w->setField(owner, def.key, QJsonObject{{"month", m}, {"day", day->value()}});
        };
        connect(month, &QComboBox::activated, this, [commit]() { commit(); });
        connect(day, &QSpinBox::editingFinished, this, [commit]() { commit(); });
        l->addWidget(day);
        l->addWidget(month);
        l->addStretch(1);
        return box;
    }
    case FieldType::External: {
        // Mora no dono original (fonte única): só mostra, com o caminho de volta.
        if (e.kind == K::System) return buildSystemField(e, def.key);
        if (e.kind == K::Place && def.key == QStringLiteral("population")) return buildPopulation(e.id);
        // Campos da ficha do território (fonte única: TerritorioStore). Antes só se mexia
        // na janela do território; o Criador agora edita direto (14/12/2026).
        if (e.kind == K::Place) {
            static const QStringList profileKeys{QStringLiteral("climate"), QStringLiteral("government"), QStringLiteral("leadership"),
                                                 QStringLiteral("cultures"), QStringLiteral("economy"), QStringLiteral("military")};
            if (!profileKeys.contains(def.key)) return nullptr;
            TerritorioStore* places = m_catalog.sources().places;
            if (!places || places->isProvisional(e.id)) {
                // astro só clicado: a primeira letra o faria virar lugar; deixa a escrita pra quando ele existir
                if (!places) return nullptr;
            }
            auto* ed = new QLineEdit(m_catalog.placeProfile(e.id, def.key));
            ed->setObjectName(QStringLiteral("crText"));
            ed->setPlaceholderText(QStringLiteral("—"));
            const QString id = e.id, key = def.key;
            connect(ed, &QLineEdit::editingFinished, this, [this, ed, id, key]() {
                TerritorioStore* st = m_catalog.sources().places;
                if (!st || st->territorio(id) == nullptr) return;
                const QString val = ed->text().trimmed();
                if (val == m_catalog.placeProfile(id, key)) return;
                if (st->isProvisional(id)) st->promote(id);
                st->setProfileValue(id, key, val);
            });
            return ed;
        }
        // Onde o personagem nasceu e onde ele está agora: guardados no item da gaveta
        // (o mesmo que as Estatísticas usam), escolhidos aqui entre os Lugares.
        if (e.kind == K::Character && (def.key == QStringLiteral("origin") || def.key == QStringLiteral("current"))) {
            ProjectModel* pm = m_catalog.sources().project;
            const DrawerItem* it = pm ? pm->findDrawerItem(e.id) : nullptr;
            if (!it) return nullptr;
            const bool origin = def.key == QStringLiteral("origin");
            const QString cur = origin ? it->origemTerritorioId : it->localAtualTerritorioId;
            const QString itemId = e.id;
            const auto set = [this, itemId, origin](const QString& placeId) {
                ProjectModel* m = m_catalog.sources().project;
                const DrawerItem* i = m ? m->findDrawerItem(itemId) : nullptr;
                if (!i) return;
                m->updateDrawerItemTerritorios(itemId, origin ? placeId : i->origemTerritorioId,
                                               origin ? i->localAtualTerritorioId : placeId);
                if (m_catalog.sources().saveProject) m_catalog.sources().saveProject();
            };
            auto* box = new QWidget;
            auto* fl = new FlowLayout(box, 12);
            if (!cur.isEmpty() && m_catalog.entry(K::Place, cur))
                fl->addWidget(chip(WorldStore::ownerKey(K::Place, cur), {}, [this, set, cur]() {
                    pushUndo(tr("Ligação com “%1” tirada.").arg(m_catalog.name(K::Place, cur)), [set, cur]() { set(cur); });
                    set(QString());
                }));
            else
                fl->addWidget(addButton(tr("+ escolher lugar"), K::Place, set));
            return box;
        }
        // Como o personagem está (morto, ferido, preso...): o mesmo estado das Estatísticas.
        if (e.kind == K::Character && def.key == QStringLiteral("status")) {
            ProjectModel* pm = m_catalog.sources().project;
            const DrawerItem* it = pm ? pm->findDrawerItem(e.id) : nullptr;
            if (!it) return nullptr;
            auto* ed = new QLineEdit(it->charStatus);
            ed->setObjectName(QStringLiteral("crText"));
            ed->setPlaceholderText(QStringLiteral("—"));
            const QStringList presets{tr("Morto"), tr("Desaparecido"), tr("Ferido"), tr("Curado"), tr("Apaixonado"), tr("Raivoso"),
                                      tr("Feliz"), tr("Triste"), tr("Confuso"), tr("Traído"), tr("Com medo"), tr("Em fuga"),
                                      tr("Preso"), tr("Transformado"), tr("Aliviado"), tr("Perdido")};
            auto* comp = new QCompleter(presets, ed);
            comp->setCaseSensitivity(Qt::CaseInsensitive);
            comp->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
            ed->setCompleter(comp);
            ed->setToolTip(tr("Como o personagem está agora. É o mesmo estado das Estatísticas."));
            const QString itemId = e.id;
            connect(ed, &QLineEdit::editingFinished, this, [this, ed, itemId]() {
                ProjectModel* m = m_catalog.sources().project;
                const DrawerItem* i = m ? m->findDrawerItem(itemId) : nullptr;
                if (!i || i->charStatus == ed->text().trimmed()) return;
                m->updateDrawerItemConsistency(itemId, ed->text().trimmed(), i->charStatusDetail, i->charLocation);
                if (m_catalog.sources().saveProject) m_catalog.sources().saveProject();
            });
            return ed;
        }
        // Família: os vínculos moram na gaveta (os mesmos do quadro de vínculos). Daqui dá pra
        // criar e desfazer; "Pai de A = B" fica gravado com a direção, sem depender de palpite.
        if (e.kind == K::Character && def.key == QStringLiteral("parents")) {
            auto* box = new QWidget;
            auto* fl = new FlowLayout(box, 12);
            const auto bonds = m_catalog.familyBonds(e.id);
            for (const auto& b : bonds) {
                if (!m_catalog.entry(K::Character, b.otherId)) continue;
                const QString bondId = b.bondId;
                const QString otherName = m_catalog.name(K::Character, b.otherId);
                fl->addWidget(chip(WorldStore::ownerKey(K::Character, b.otherId), b.role, [this, bondId, otherName]() {
                    ProjectModel* pm = m_catalog.sources().project;
                    if (!pm) return;
                    for (const auto& cb : pm->characterBonds())
                        if (cb.id == bondId) {
                            const CharacterBond keep = cb;
                            pushUndo(tr("Vínculo com “%1” tirado.").arg(otherName), [this, keep]() {
                                if (ProjectModel* m = m_catalog.sources().project) m->restoreCharacterBond(keep);
                                if (m_catalog.sources().saveProject) m_catalog.sources().saveProject();
                            });
                            break;
                        }
                    if (ProjectModel* m = m_catalog.sources().project) m->removeCharacterBond(bondId);
                    if (m_catalog.sources().saveProject) m_catalog.sources().saveProject();
                }));
            }
            auto* add = new QToolButton(box);
            add->setObjectName(QStringLiteral("crAdd"));
            add->setText(bonds.isEmpty() ? tr("+ vínculo de família") : QStringLiteral("+"));
            add->setCursor(Qt::PointingHandCursor);
            const QString me = e.id;
            connect(add, &QToolButton::clicked, this, [this, add, me]() {
                ProjectModel* m = m_catalog.sources().project;
                QString drawerKey;
                if (!m || !m->findDrawerItem(me, &drawerKey)) return;
                QMenu menu(add);
                const auto people = m_catalog.entries(K::Character);
                const qreal dpr = devicePixelRatioF();
                // tipo gravado (pt-BR, como na gaveta) → quem é o pai/mãe do laço (vazio = não é laço de pai e filho)
                struct Kind { const char* raw; bool otherIsParent; bool parentChild; };
                static const Kind kinds[] = {{"Pai", true, true}, {"Mãe", true, true}, {"Filho", false, true}, {"Filha", false, true},
                                             {"Irmão", false, false}, {"Irmã", false, false}, {"Cônjuge", false, false},
                                             {"Avô", false, false}, {"Avó", false, false}, {"Tio", false, false}, {"Tia", false, false},
                                             {"Primo", false, false}, {"Prima", false, false}};
                for (const auto& k : kinds) {
                    const QString raw = QString::fromUtf8(k.raw);
                    QMenu* sub = menu.addMenu(BondTypes::displayName(raw));
                    int n = 0;
                    for (const auto& o : people) {
                        if (o.id == me) continue;
                        ++n;
                        auto* a = sub->addAction(QIcon(m_catalog.portrait(o, 18, dpr, m_year)), o.name);
                        const QString other = o.id;
                        const bool pc = k.parentChild, otherParent = k.otherIsParent;
                        connect(a, &QAction::triggered, this, [this, drawerKey, me, other, raw, pc, otherParent]() {
                            ProjectModel* pm = m_catalog.sources().project;
                            if (!pm) return;
                            // a gaveta guarda um vínculo só por par: se já existe ("Amigo"), ele vira o novo tipo
                            const CharacterBond* old = nullptr;
                            for (const auto& b : pm->characterBondsForItem(me))
                                if (b.fromItemId == other || b.toItemId == other) { old = pm->findCharacterBond(b.id); break; }
                            QString id;
                            if (old) {
                                id = old->id;
                                const QString was = BondTypes::displayName(old->type);
                                if (old->type != raw) {
                                    pm->updateCharacterBond(id, raw, old->description, old->color);
                                    flash(tr("Os dois já tinham um vínculo (%1). Agora é %2.").arg(was, BondTypes::displayName(raw)));
                                }
                            } else {
                                id = pm->addCharacterBond(drawerKey, me, other, raw, QString(), BondTypes::defaultColor());
                            }
                            if (pc && !id.isEmpty()) m_catalog.setParentOf(id, otherParent ? other : me);
                            if (m_catalog.sources().saveProject) m_catalog.sources().saveProject();
                        });
                    }
                    if (n == 0) sub->addAction(tr("Nenhum outro personagem ainda"))->setEnabled(false);
                }
                menu.exec(add->mapToGlobal(QPoint(0, add->height())));
            });
            fl->addWidget(add);
            return box;
        }
        // Onde o evento aconteceu: o lugar mora no evento da Timeline (fonte única).
        if (e.kind == K::Event && def.key == QStringLiteral("place")) {
            const QString p = m_catalog.eventPlace(e.id);
            const QString evId = e.id;
            const auto set = [this, evId](const QString& placeId) {
                if (m_catalog.sources().setEventPlace) m_catalog.sources().setEventPlace(evId, placeId);
                scheduleRefresh();
            };
            auto* box = new QWidget;
            auto* fl = new FlowLayout(box, 12);
            if (!p.isEmpty() && m_catalog.entry(K::Place, p))
                fl->addWidget(chip(WorldStore::ownerKey(K::Place, p), {}, [this, set, p]() {
                    pushUndo(tr("Ligação com “%1” tirada.").arg(m_catalog.name(K::Place, p)), [set, p]() { set(p); });
                    set(QString());
                }));
            else if (m_catalog.sources().setEventPlace)
                fl->addWidget(addButton(tr("+ escolher lugar"), K::Place, set));
            else {
                auto* l = new QLabel(QStringLiteral("—"));
                l->setObjectName(QStringLiteral("crValue"));
                fl->addWidget(l);
            }
            return box;
        }
        return nullptr;
    }
    }
    return nullptr;
}

QWidget* CriadorWindow::buildBacklinks(const WorldCatalog::Entry& e)
{
    auto backs = m_catalog.backlinks(e.key());
    if (m_hideSecrets) backs.erase(std::remove_if(backs.begin(), backs.end(), [](const auto& b) { return b.secret; }), backs.end());
    // os sistemas do lugar já estão na seção deles, lá em cima
    if (e.kind == K::Place) backs.erase(std::remove_if(backs.begin(), backs.end(), [](const auto& b) { return b.ownerKey.startsWith(WorldStore::ownerKey(K::System, QString())); }), backs.end());
    const auto mentions = m_book.mentionsTo(e.key(), m_hideSecrets);
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crSection"));
    auto* vl = new QVBoxLayout(sec);
    vl->setContentsMargins(0, 10, 0, 6);
    vl->setSpacing(4);
    auto* title = new QLabel(tr("Ligações que o mundo fez sozinho"), sec);
    title->setObjectName(QStringLiteral("crSecTitle"));
    vl->addWidget(title);
    if (backs.isEmpty() && mentions.isEmpty()) {
        auto* l = new QLabel(tr("Nada aponta pra cá ainda. Quando outra ficha ligar em %1, aparece aqui, sem ninguém digitar.").arg(e.name), sec);
        l->setObjectName(QStringLiteral("crMuted"));
        l->setWordWrap(true);
        vl->addWidget(l);
        return sec;
    }
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(4);
    grid->setColumnMinimumWidth(0, 118);
    grid->setColumnStretch(1, 1);
    QStringList order;
    QHash<QString, QList<WorldCatalog::Back>> groups;
    QHash<QString, QPair<QString, QString>> mentionLabel;   // "dono|artigo" -> (rótulo, artigo)
    for (const auto& m : mentions) {
        WorldCatalog::Back b;
        b.label = tr("Mencionado em");
        b.ownerKey = m.owner + QLatin1Char('|') + m.art;
        b.secret = m.secret;
        mentionLabel.insert(b.ownerKey, qMakePair(QStringLiteral("%1 › %2").arg(m_catalog.nameByKey(m.owner), m.artName), m.art));
        backs.append(b);
    }
    for (const auto& b : backs) {
        if (!groups.contains(b.label)) order << b.label;
        groups[b.label].append(b);
    }
    int row = 0;
    for (const QString& label : order) {
        auto* l = new QLabel(label, sec);
        l->setObjectName(QStringLiteral("crFieldLabel"));
        grid->addWidget(l, row, 0, Qt::AlignTop);
        auto* box = new QWidget(sec);
        auto* fl = new FlowLayout(box, 12);
        for (const auto& b : groups.value(label)) {
            QString per;
            if (b.hasPeriod) per = QStringLiteral("%1–%2").arg(b.from ? QString::number(*b.from) : QStringLiteral("?"),
                                                                 b.to ? QString::number(*b.to) : QString());
            QWidget* c = nullptr;
            if (mentionLabel.contains(b.ownerKey)) {
                const QString owner = b.ownerKey.section(QLatin1Char('|'), 0, 0);
                const QString art = mentionLabel.value(b.ownerKey).second;
                c = chip(owner, {}, {}, b.secret, mentionLabel.value(b.ownerKey).first, [this, owner, art]() {
                    navigate(owner);
                    m_article->openArticle(art);
                });
            } else {
                c = chip(b.ownerKey, per, {}, b.secret);
            }
            if (b.hasPeriod && !activeAt(b.from, b.to, m_year)) {
                auto* fx = new QGraphicsOpacityEffect(c);
                fx->setOpacity(.5);
                c->setGraphicsEffect(fx);
            }
            fl->addWidget(c);
        }
        grid->addWidget(box, row, 1);
        ++row;
    }
    vl->addLayout(grid);
    auto* hint = new QLabel(tr("Ninguém escreveu isto nesta ficha: vem dos campos das outras."), sec);
    hint->setObjectName(QStringLiteral("crMuted"));
    vl->addWidget(hint);
    return sec;
}

QWidget* CriadorWindow::buildHeader(const WorldCatalog::Entry& e)
{
    const qreal dpr = devicePixelRatioF();
    // ---- cabeçalho: faixa + retrato + nome + situação no ano
    const QImage bannerImg = m_catalog.bannerImage(e);
    auto* banner = new Banner(bannerImg, nullptr);
    // o mapa saiu da faixa (casa nova, 01/12): mora no minimapa
    auto* bl = new QVBoxLayout(banner);
    bl->setContentsMargins(26, bannerImg.isNull() ? 22 : 0, 26, 8);
    bl->addStretch(1);
    auto* head = new QWidget(banner);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(16);
    const bool showAvatar = e.kind == K::Character || bannerImg.isNull();
    if (showAvatar) {
        const int px = e.kind == K::Character ? 88 : 64;
        auto* av = new QLabel(head);
        av->setPixmap(m_catalog.portrait(e, px, dpr, m_year));
        av->setFixedSize(px, px);
        hl->addWidget(av, 0, Qt::AlignVCenter);
    }
    auto* texts = new QWidget(head);
    auto* tl = new QVBoxLayout(texts);
    tl->setContentsMargins(0, 0, 0, 0);
    tl->setSpacing(3);
    const bool renamable = WorldCatalog::canRename(e.kind);
    if (renamable) {
        auto* name = new QLineEdit(e.name, texts);
        name->setObjectName(QStringLiteral("crNameEdit"));
        name->setFont(serif(32));
        name->setMinimumWidth(320);
        const K kind = e.kind;
        const QString id = e.id;
        connect(name, &QLineEdit::editingFinished, this, [this, name, kind, id]() {
            const QString t = name->text().trimmed();
            if (t.isEmpty()) return;
            if (WorldStore::isOwnKind(kind)) { if (auto* w = m_catalog.sources().world) w->renameEntity(id, t); }
            else if (kind == K::Place) { if (auto* p = m_catalog.sources().places) p->updateTerritorio(id, t); }
            else if (kind == K::System) { if (auto* st = m_catalog.sources().systems) st->renameSystem(id, t); }
            else if (kind == K::Character || kind == K::Item) m_catalog.renameDrawerEntry(id, t);
            // nome repetido: avisa e deixa (lugar pode repetir de verdade: o estado e a cidade de São Paulo)
            if (kind != K::Place && !m_catalog.nameTaken(kind, t, id).isEmpty())
                flash(kind == K::Character || kind == K::Item
                          ? tr("Já existe outro “%1”. O Qenna acha os dois pelo nome no texto, então vale diferenciar (um sobrenome, um apelido).").arg(t)
                          : tr("Já existe outra ficha chamada “%1” aqui.").arg(t));
        });
        tl->addWidget(name);
        if (QWidget* rn = buildRealName(e)) tl->addWidget(rn);   // o nome real guardado embaixo do da história
    } else {
        auto* name = new QLabel(e.name, texts);
        name->setObjectName(QStringLiteral("crName"));
        name->setFont(serif(32));
        tl->addWidget(name);
    }
    auto* subRow = new QWidget(texts);
    auto* sl = new QHBoxLayout(subRow);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(6);
    auto* kindIcon = new QLabel(subRow);
    kindIcon->setPixmap(WorldCatalog::kindIcon(e.kind, tc(th().textMuted), 13, dpr));
    sl->addWidget(kindIcon);
    QString sub = WorldCatalog::kindSingular(e.kind);
    if (!e.subtitle.isEmpty()) sub += QStringLiteral("   ") + e.subtitle;
    const real::Item* rit = e.kind == K::Place ? realItem(e.id) : nullptr;
    if (rit) sub = real::Facts::kindLine(*rit);
    auto* subL = new QLabel(sub, subRow);
    subL->setObjectName(QStringLiteral("crSub"));
    sl->addWidget(subL);
    if (rit && rit->isReal() && e.name.trimmed() != rit->realName) {
        // a etiqueta do Lab: "real: São Paulo"
        auto* tag = new QLabel(tr("real: %1").arg(rit->realName), subRow);
        tag->setStyleSheet(QStringLiteral("color:%1;font-size:12px;font-weight:600;background:transparent;").arg(Theme::accentInfo()));
        sl->addWidget(tag);
    }
    if (e.kind == K::Character && !e.drawerKey.isEmpty()) {
        auto* open = new QToolButton(subRow);
        open->setObjectName(QStringLiteral("crAdd"));
        open->setText(tr("abrir na gaveta"));
        open->setCursor(Qt::PointingHandCursor);
        const QString dk = e.drawerKey, id = e.id;
        connect(open, &QToolButton::clicked, this, [this, dk, id]() { emit openCharacterSheetRequested(dk, id); });
        sl->addWidget(open);
    }
    if (WorldStore::isOwnKind(e.kind) || e.kind == K::Place || e.kind == K::System) {
        auto* img = new QToolButton(subRow);
        img->setObjectName(QStringLiteral("crAdd"));
        img->setText(bannerImg.isNull() ? tr("pôr imagem") : tr("trocar imagem"));
        img->setCursor(Qt::PointingHandCursor);
        const WorldCatalog::Entry copy = e;
        connect(img, &QToolButton::clicked, this, [this, copy]() { changeImage(copy); });
        sl->addWidget(img);
        if (!bannerImg.isNull()) {
            auto* rm = new QToolButton(subRow);
            rm->setObjectName(QStringLiteral("crAdd"));
            rm->setText(tr("tirar imagem"));
            rm->setCursor(Qt::PointingHandCursor);
            connect(rm, &QToolButton::clicked, this, [this, copy]() {
                if (WorldStore::isOwnKind(copy.kind)) { if (auto* w = m_catalog.sources().world) w->clearEntityImage(copy.id); }
                else if (copy.kind == K::System) { if (auto* w = m_catalog.sources().world) w->clearOwnerImage(copy.key()); }
                else if (auto* p = m_catalog.sources().places) p->updateTerritorioAvatar(copy.id, QString());
            });
            sl->addWidget(rm);
        }
    }
    if (e.kind == K::Place && !m_minimapOn) {   // com minimapa, o "Edição" dele faz isso
        auto* map = new QToolButton(subRow);
        map->setObjectName(QStringLiteral("crAdd"));
        map->setText(tr("ver no mapa"));
        map->setCursor(Qt::PointingHandCursor);
        const QString id = e.id;
        connect(map, &QToolButton::clicked, this, [this, id]() { emit openOnMapRequested(id); });
        sl->addWidget(map);
    }
    sl->addStretch(1);
    tl->addWidget(subRow);
    const QString status = m_catalog.statusHtml(e, m_year);
    if (!status.isEmpty()) {
        auto* st = new QLabel(status, texts);
        st->setObjectName(QStringLiteral("crStatus"));
        st->setTextFormat(Qt::RichText);
        st->setText(QStringLiteral("<style>a{color:%1;font-weight:600;}</style>").arg(th().textPrimary) + status);
        st->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
        connect(st, &QLabel::linkActivated, this, [this](const QString& href) {
            if (href.startsWith(QStringLiteral("go:"))) navigate(href.mid(3));
        });
        tl->addWidget(st);
    }
    hl->addWidget(texts, 1);
    bl->addWidget(head);
    return banner;
}

CriadorMap* CriadorWindow::ensureMap()
{
    if (!m_map) {
        m_map = new CriadorMap(m_mapBody);
        m_map->setDocked(true);
        m_map->setFrameColors(tc(th().appBackground), tc(th().textPrimary), tc(th().textMuted));
        m_map->hide();
        connect(m_map, &CriadorMap::placeClicked, this, [this](const QString& pid) { navigate(WorldStore::ownerKey(K::Place, pid)); });
        connect(m_map, &CriadorMap::expandRequested, this, [this]() { setView(QStringLiteral("mapa")); });
        connect(m_map, &CriadorMap::realChanged, this, &CriadorWindow::scheduleRefresh);
        // desfazer um lugar trazido pro mapa: a ficha só sai junto se nada no projeto a usa
        m_map->placeInUse = [this](const QString& pid) {
            const QString key = WorldStore::ownerKey(K::Place, pid);
            if (auto* w = m_catalog.sources().world; w && !w->fields(key).isEmpty()) return true;
            if (!m_catalog.backlinks(key).isEmpty()) return true;
            if (auto* pm = m_catalog.sources().project)
                for (const auto& d : pm->drawers())
                    for (const auto& it : d.items)
                        if (it.origemTerritorioId == pid || it.localAtualTerritorioId == pid) return true;
            return false;
        };
        connect(m_map, &CriadorMap::loaded, this, [this]() {
            if (m_galaxyOn) return;
            if (m_map->available() != m_minimapOn) rebuildPage();
            else updateMinimap(m_catalog.entry(m_kind, m_selected));
        });
    }
    m_map->setProject(m_catalog.sources().root, m_catalog.sources().places);
    return m_map;
}

// ---------------------------------------------------------------- minimapa (casa nova, 01/12)

void CriadorWindow::buildMapDock(QWidget* parent)
{
    m_mapDock = new QWidget(parent);
    m_mapDock->setObjectName(QStringLiteral("crMapDock"));
    auto* v = new QVBoxLayout(m_mapDock);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto* head = new QWidget(m_mapDock);
    head->setObjectName(QStringLiteral("crMapHead"));
    auto* h = new QHBoxLayout(head);
    h->setContentsMargins(12, 6, 8, 6);
    h->setSpacing(5);
    m_mapTitle = new QLabel(tr("Mapa"), head);
    m_mapTitle->setObjectName(QStringLiteral("crMapTitle"));
    h->addWidget(m_mapTitle);
    h->addStretch(1);
    const qreal dpr = devicePixelRatioF();
    const QColor ic = tc(th().textMuted);
    // o olho: a vista do mapa (Completo, Atlas, Tinta...), pedido do Pe em 01/12
    auto* eye = new QToolButton(head);
    eye->setObjectName(QStringLiteral("crMapBtn2"));
    eye->setIcon(CriadorMap::glyph(QStringLiteral("eye"), ic, dpr));
    eye->setToolTip(tr("Vista do mapa: Completo, Atlas, Tinta..."));
    eye->setCursor(Qt::PointingHandCursor);
    connect(eye, &QToolButton::clicked, this, [this, eye]() { if (m_map) m_map->showViewMenu(eye); });
    h->addWidget(eye);
    m_paintMini = new QToolButton(head);
    m_paintMini->setObjectName(QStringLiteral("crMapBtn2"));
    m_paintMini->setCursor(Qt::PointingHandCursor);
    m_paintMini->setAccessibleName(tr("Pintar"));
    connect(m_paintMini, &QToolButton::clicked, this, [this]() { showPaintMenu(m_paintMini); });
    h->addWidget(m_paintMini);
    m_mapPosBtn = new QToolButton(head);
    m_mapPosBtn->setObjectName(QStringLiteral("crMapBtn2"));
    m_mapPosBtn->setCursor(Qt::PointingHandCursor);
    connect(m_mapPosBtn, &QToolButton::clicked, this, [this]() { setMapUp(!m_mapUp); });
    h->addWidget(m_mapPosBtn);
    auto* expand = new QToolButton(head);
    expand->setObjectName(QStringLiteral("crMapBtn2"));
    expand->setText(tr("Expandir"));
    expand->setIcon(CriadorMap::glyph(QStringLiteral("expand"), ic, dpr));
    expand->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    expand->setToolTip(tr("Mesa do cartógrafo: o mapa grande, com a ficha ao lado"));
    expand->setCursor(Qt::PointingHandCursor);
    connect(expand, &QToolButton::clicked, this, [this]() { setView(QStringLiteral("mapa")); });
    h->addWidget(expand);
    // "Edição" (Pe, 01/12): era "Tela inteira", mas é onde o mapa se edita (no minimapa e na Mesa, não)
    auto* full = new QToolButton(head);
    full->setObjectName(QStringLiteral("crMapBtn2"));
    full->setText(tr("Edição"));
    full->setIcon(CriadorMap::glyph(QStringLiteral("edit"), ic, dpr));
    full->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    full->setToolTip(tr("Edição: o Mapa na janela dele, com todas as ferramentas de editar"));
    full->setCursor(Qt::PointingHandCursor);
    connect(full, &QToolButton::clicked, this, [this]() { emit openOnMapRequested(m_mapFocus); });
    h->addWidget(full);
    v->addWidget(head);
    m_mapBody = new QWidget(m_mapDock);
    m_mapBody->setObjectName(QStringLiteral("crMapBody"));
    m_mapBody->setMinimumHeight(90);
    auto* bl = new QVBoxLayout(m_mapBody);
    bl->setContentsMargins(0, 0, 0, 0);
    v->addWidget(m_mapBody, 1);
    m_listW = qBound(220, QSettings().value(QStringLiteral("criador/minimapW"), kListOpen).toInt(), 440);
    auto* grip = new MapGrip(m_mapDock);
    m_mapGrip = grip;
    struct Start { int w = 0, h = 0; };
    auto start = std::make_shared<Start>();
    grip->onPress = [this, start]() { start->w = m_listW; start->h = m_mapDock->height(); };
    grip->onDrag = [this, start](QPoint d) {
        m_listW = qBound(220, start->w + d.x(), 440);
        m_listPane->setFixedWidth(m_listW);
        const int total = m_leftSplit->height() - m_leftSplit->handleWidth();
        const int mh = qBound(140, start->h + (m_mapUp ? d.y() : -d.y()), qMax(140, total - 200));
        if (m_leftSplit->widget(0) == m_mapDock) m_leftSplit->setSizes({ mh, total - mh });
        else m_leftSplit->setSizes({ total - mh, mh });
    };
    grip->onRelease = [this]() {
        QSettings().setValue(QStringLiteral("criador/minimapW"), m_listW);
        QSettings().setValue(QStringLiteral("criador/minimapH"), m_mapDock->height());
    };
    grip->onReset = [this]() {
        QSettings().remove(QStringLiteral("criador/minimapW"));
        QSettings().remove(QStringLiteral("criador/minimapH"));
        m_listW = kListOpen;
        m_listPane->setFixedWidth(m_listW);
        applyLeftSizes();
    };
    m_mapDock->installEventFilter(this);
    m_mapBody->installEventFilter(this);
    m_mapDock->hide();
}

// a alça no canto livre do mapa: embaixo à direita (minimapa em cima) ou em cima à direita, logo abaixo do cabeçalho
void CriadorWindow::placeMapGrip()
{
    auto* grip = static_cast<MapGrip*>(m_mapGrip);
    if (!grip || !m_mapBody) return;
    grip->setUp(m_mapUp);
    const QRect b = m_mapBody->geometry();
    grip->move(b.right() + 1 - grip->width(), m_mapUp ? b.bottom() + 1 - grip->height() : b.top());
    grip->raise();
}

void CriadorWindow::setMapUp(bool up)
{
    m_mapUp = up;
    QSettings().setValue(QStringLiteral("criador/minimapUp"), up);
    if (m_mapPosBtn) {
        m_mapPosBtn->setIcon(CriadorMap::glyph(up ? QStringLiteral("down") : QStringLiteral("up"), tc(th().textMuted), devicePixelRatioF()));
        m_mapPosBtn->setToolTip(up ? tr("Levar o minimapa pra baixo da lista") : tr("Levar o minimapa pro canto de cima"));
    }
    if (!m_leftSplit || m_inCarto) return;
    m_leftSplit->insertWidget(up ? 0 : 1, m_mapDock);
    applyLeftSizes();
    placeMapGrip();
}

// a altura do minimapa (gravada) com o resto pra lista
void CriadorWindow::applyLeftSizes()
{
    if (!m_leftSplit || m_leftSplit->count() < 2) return;
    const int total = qMax(400, m_leftSplit->height());
    const int mh = qBound(110, QSettings().value(QStringLiteral("criador/minimapH"), 400).toInt(), qMax(110, total - 200));
    if (m_leftSplit->widget(0) == m_mapDock) m_leftSplit->setSizes({ mh, total - mh });
    else m_leftSplit->setSizes({ total - mh, mh });
}

void CriadorWindow::applyRailMode()
{
    if (fixedLeft()) {
        // o Lab aprovado: barra só de ícones, lista aberta, nada recolhe (o minimapa fica sempre à vista)
        m_collapseTimer->stop();
        m_collapsed = false;
        m_rail->setFixedWidth(kRailShut);
        m_listPane->setFixedWidth(m_listW);   // a largura da alça do minimapa (o mapa ocupa barra + lista)
    } else {
        m_rail->setFixedWidth(m_collapsed ? kRailShut : kRailOpen);
        m_listPane->setFixedWidth(m_collapsed ? kListShut : kListOpen);
    }
    m_listHead->setVisible(!m_collapsed);
    for (auto* b : m_rail->findChildren<QToolButton*>(QStringLiteral("crKind")))
        b->setToolButtonStyle(railIcons() ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    if (auto* t = m_rail->findChild<QLabel*>(QStringLiteral("crRailTitle"))) t->setVisible(!railIcons());
    refreshTrashButton();
}

void CriadorWindow::updateMinimap(const std::optional<WorldCatalog::Entry>& e)
{
    CriadorMap* map = ensureMap();
    const bool avail = !m_galaxyOn && map->available();
    if (avail != m_minimapOn) {
        m_minimapOn = avail;
        applyRailMode();
        rebuildRail();
        QTimer::singleShot(0, this, &CriadorWindow::rebuildTabs);   // a aba Mapa aparece ou some
    }
    m_mapDock->setVisible(avail && !m_inCarto);
    if (!avail) {
        map->hide();
        if (m_inCarto) QTimer::singleShot(0, this, [this]() { setView(QStringLiteral("ficha")); });
        return;
    }
    QWidget* host = m_inCarto ? m_cartoMapHost : m_mapBody;
    if (map->parentWidget() != host) map->setParent(host);
    if (!m_inCarto && host->layout()->indexOf(map) < 0) host->layout()->addWidget(map);   // nasce filho da caixa, mas fora da arrumação
    map->show();
    if (m_inCarto) { map->lower(); layoutCarto(); }
    QString title = tr("Mapa"), focus;
    if (e) {
        if (const auto p = mapPlaceFor(*e); p && !p->isEmpty()) {
            focus = *p;
            title = e->kind == K::Place ? tr("Onde fica") : e->kind == K::Character ? tr("De onde vem") : tr("Onde aconteceu");
        }
    }
    // Pintar: por um dado, ou onde vale o sistema e a religião da ficha aberta. Antes do voo: pintado, o mapa abre inteiro
    const QString painted = syncPaint(e);
    const bool own = m_paint.isEmpty() && !painted.isEmpty();   // aceso pela própria ficha
    if (own) title = tr("Onde vale");
    m_mapTitle->setText(title);
    m_mapFocus = focus;
    if (m_inCarto) layoutCarto();   // o texto do botão Pintar muda de tamanho
    // a Vinheta: o nome do lugar embaixo do minimapa e a linha dele no ano do mundo ("Em 316: governado por...")
    if (own) {
        // o nome do sistema ou da religião e os lugares onde vale
        QStringList where;
        const auto colors = colorsForPaint(painted);
        const bool sys = e->kind == K::System;
        if (!sys) { for (const auto& p : m_catalog.entries(K::Place)) if (!paintValues(painted, p.id, colors).isEmpty()) where << p.name; }
        else if (!m_catalog.systemGone(e->id, m_year)) for (const QString& pid : systemPlaces(e->id)) where << m_catalog.name(K::Place, pid);
        const QString sub = sys && m_catalog.systemGone(e->id, m_year) ? tr("não vale em %1").arg(m_year)
                          : sys && where.isEmpty() ? tr("vale no mundo todo")
                          : where.isEmpty() ? tr("em nenhum lugar ainda") : where.join(QStringLiteral(", "));
        map->setCaption(e->name, sub);
    }
    else if (focus.isEmpty()) map->setCaption(QString(), QString());
    else if (const auto pe = m_catalog.entry(K::Place, focus))
    {
        // "Em 316: governado por Ilyra Valdren, sob Casa Valdren." vira "governado por Ilyra Valdren, sob Casa Valdren"
        // (o ano já está na régua de cima; embaixo do mapa cabe pouco)
        QString sub = QTextDocumentFragment::fromHtml(m_catalog.statusHtml(*pe, m_year)).toPlainText().trimmed();
        const int colon = sub.indexOf(QLatin1Char(':'));
        if (colon > 0 && colon < 14) sub = sub.mid(colon + 1).trimmed();
        if (sub.endsWith(QLatin1Char('.'))) sub.chop(1);
        map->setCaption(pe->name, sub);
    }
    else map->setCaption(m_catalog.name(K::Place, focus), QString());
    map->focusPlace(focus, QString(), true);
}

// ---------------------------------------------------------------- Mesa do cartógrafo (aba Mapa)

void CriadorWindow::buildCartoPage()
{
    m_cartoPage = new QWidget(m_stack);
    auto* l = new QHBoxLayout(m_cartoPage);
    l->setContentsMargins(0, 0, 0, 0);
    m_cartoSplit = new QSplitter(Qt::Horizontal, m_cartoPage);
    m_cartoSplit->setObjectName(QStringLiteral("crSplit"));
    m_cartoSplit->setChildrenCollapsible(false);
    m_cartoSplit->setHandleWidth(9);
    m_cartoMapHost = new QWidget(m_cartoSplit);
    m_cartoMapHost->setObjectName(QStringLiteral("crCartoHost"));
    m_cartoMapHost->setMinimumWidth(360);
    m_cartoMapHost->installEventFilter(this);
    m_cartoSplit->addWidget(m_cartoMapHost);
    connect(m_cartoSplit, &QSplitter::splitterMoved, this, [this]() {
        if (m_cartoSplit->count() > 1) QSettings().setValue(QStringLiteral("criador/cartoDossier"), m_cartoSplit->sizes().value(1));
        layoutCarto();
    });
    l->addWidget(m_cartoSplit);
    m_stack->addWidget(m_cartoPage);

    const qreal dpr = devicePixelRatioF();
    const QColor ic(236, 233, 225, 200);
    // a lista flutuando: botão de recolher
    m_navShut = new QToolButton(m_cartoMapHost);
    m_navShut->setObjectName(QStringLiteral("crCartoBtn"));
    m_navShut->setText(QStringLiteral("‹"));
    m_navShut->setToolTip(tr("Recolher a lista"));
    m_navShut->setCursor(Qt::PointingHandCursor);
    connect(m_navShut, &QToolButton::clicked, this, [this]() {
        m_navHidden = !m_navHidden;
        m_navShut->setText(m_navHidden ? QStringLiteral("›") : QStringLiteral("‹"));
        m_navShut->setToolTip(m_navHidden ? tr("Mostrar a lista") : tr("Recolher a lista"));
        layoutCarto();
        if (m_map) QTimer::singleShot(0, m_map, [this]() { m_map->focusPlace(m_mapFocus, QString(), true); });
    });
    // as ferramentas do Mapa: Explorar fica aqui; as de pintar abrem o Mapa em tela inteira já com elas
    m_cartoBar = new QWidget(m_cartoMapHost);
    m_cartoBar->setObjectName(QStringLiteral("crCartoBar"));
    auto* tb = new QHBoxLayout(m_cartoBar);
    tb->setContentsMargins(4, 4, 4, 4);
    tb->setSpacing(2);
    const QList<QPair<QString, QString>> tools{ { QStringLiteral("explore"), tr("Explorar") }, { QStringLiteral("brush"), tr("Terreno") },
                                                { QStringLiteral("realm"), tr("Territórios") }, { QStringLiteral("build"), tr("Construções") },
                                                { QStringLiteral("names"), tr("Nomes") } };
    for (const auto& t : tools) {
        auto* b = new QToolButton(m_cartoBar);
        b->setText(t.second);
        b->setCheckable(true);
        b->setChecked(t.first == QLatin1String("explore"));
        b->setCursor(Qt::PointingHandCursor);
        const QString id = t.first;
        if (id == QLatin1String("explore")) {
            b->setToolTip(tr("Explorar: clique num território pra abrir a ficha"));
            connect(b, &QToolButton::clicked, b, [b]() { b->setChecked(true); });
        } else {
            b->setToolTip(tr("Abre o Mapa em tela inteira com essa ferramenta"));
            connect(b, &QToolButton::clicked, this, [this, b, id]() { b->setChecked(false); emit openMapToolRequested(m_mapFocus, id); });
        }
        tb->addWidget(b);
    }
    // embaixo: voltar ao minimapa e tela inteira
    m_cartoBtns = new QWidget(m_cartoMapHost);
    m_cartoBtns->setObjectName(QStringLiteral("crCartoBtns"));
    auto* bb = new QHBoxLayout(m_cartoBtns);
    bb->setContentsMargins(0, 0, 0, 0);
    bb->setSpacing(6);
    auto* back = new QToolButton(m_cartoBtns);
    back->setObjectName(QStringLiteral("crCartoBtn"));
    back->setText(tr("Voltar ao minimapa"));
    back->setIcon(CriadorMap::glyph(QStringLiteral("back"), ic, dpr));
    back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    back->setCursor(Qt::PointingHandCursor);
    back->setToolTip(tr("Voltar ao minimapa"));
    connect(back, &QToolButton::clicked, this, [this]() { setView(QStringLiteral("ficha")); });
    auto* full = new QToolButton(m_cartoBtns);
    full->setObjectName(QStringLiteral("crCartoBtn"));
    full->setText(tr("Edição"));
    full->setIcon(CriadorMap::glyph(QStringLiteral("edit"), ic, dpr));
    full->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    full->setToolTip(tr("Edição: o Mapa na janela dele, com todas as ferramentas de editar"));
    full->setCursor(Qt::PointingHandCursor);
    connect(full, &QToolButton::clicked, this, [this]() { emit openOnMapRequested(m_mapFocus); });
    auto* eye = new QToolButton(m_cartoBtns);
    m_cartoEye = eye;
    eye->setObjectName(QStringLiteral("crCartoBtn"));
    eye->setText(tr("Vista"));
    eye->setIcon(CriadorMap::glyph(QStringLiteral("eye"), ic, dpr));
    eye->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    eye->setToolTip(tr("Vista do mapa: Completo, Atlas, Tinta..."));
    eye->setCursor(Qt::PointingHandCursor);
    connect(eye, &QToolButton::clicked, this, [this, eye]() { if (m_map) m_map->showViewMenu(eye); });
    bb->addWidget(back);
    bb->addWidget(full);
    bb->addWidget(eye);
    m_paintBtn = new QToolButton(m_cartoBtns);
    m_paintBtn->setObjectName(QStringLiteral("crCartoBtn"));
    m_paintBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_paintBtn->setCursor(Qt::PointingHandCursor);
    connect(m_paintBtn, &QToolButton::clicked, this, [this]() { showPaintMenu(m_paintBtn); });
    bb->addWidget(m_paintBtn);
    buildPaintLegend();
    syncPaint(m_catalog.entry(m_kind, m_selected));
}

void CriadorWindow::enterCarto()
{
    if (!m_cartoPage) buildCartoPage();
    if (!m_inCarto) {
        m_inCarto = true;
        // a lista sai da coluna e flutua por cima do mapa
        m_leftSplit->hide();
        m_nav->setParent(m_cartoMapHost);
        m_nav->setProperty("floating", true);
        m_nav->show();
        m_navHidden = false;
        m_navShut->setText(QStringLiteral("‹"));
        // a ficha vira o dossiê da direita: faixa, artigo em cima, campos embaixo
        m_stack->removeWidget(m_fichaPage);
        m_cartoSplit->addWidget(m_fichaPage);
        m_fichaPage->show();
        m_split->setOrientation(Qt::Vertical);
        m_split->insertWidget(0, m_article);
        // as larguras só depois que a página se acomoda (antes disso a largura é a de nascença)
        QTimer::singleShot(0, this, [this]() {
            if (!m_inCarto) return;
            const int total = m_cartoSplit->width();
            const int dw = qBound(360, QSettings().value(QStringLiteral("criador/cartoDossier"), 500).toInt(), qMax(360, total - 420));
            m_cartoSplit->setSizes({ total - dw, dw });
            const int th = m_split->height();
            m_split->setSizes({ th * 55 / 100, th - th * 55 / 100 });
            layoutCarto();
            if (m_map) m_map->focusPlace(m_mapFocus, QString(), false);
        });
        // o mapa vai junto (o mundo real ganha as ferramentas dele)
        if (m_map) { m_map->setParent(m_cartoMapHost); m_map->show(); m_map->lower(); m_map->setDesk(true); }
        style()->unpolish(m_nav);
        style()->polish(m_nav);
    }
    m_stack->setCurrentWidget(m_cartoPage);
    layoutCarto();
    if (m_map) QTimer::singleShot(0, m_map, [this]() { m_map->focusPlace(m_mapFocus, QString(), false); });
}

void CriadorWindow::leaveCarto()
{
    if (!m_inCarto) return;
    m_inCarto = false;
    m_split->setOrientation(Qt::Horizontal);
    m_split->insertWidget(0, m_scroll);
    const QByteArray state = QSettings().value(QStringLiteral("criador/split")).toByteArray();
    if (!state.isEmpty()) m_split->restoreState(state);
    else { const int t = qMax(800, m_split->width()); m_split->setSizes({ t * 45 / 100, t - t * 45 / 100 }); }
    m_stack->insertWidget(0, m_fichaPage);
    m_nav->setProperty("floating", false);
    m_leftSplit->insertWidget(m_mapUp ? 1 : 0, m_nav);
    m_nav->show();
    style()->unpolish(m_nav);
    style()->polish(m_nav);
    m_leftSplit->show();
    if (m_map) {
        m_map->setDesk(false);
        m_map->setCover(0);   // no minimapa nada flutua por cima
        m_map->setParent(m_mapBody);
        m_mapBody->layout()->addWidget(m_map);
        m_map->show();
    }
    m_mapDock->setVisible(m_minimapOn);
    applyLeftSizes();
    if (m_map) QTimer::singleShot(0, m_map, [this]() { m_map->focusPlace(m_mapFocus, QString(), false); });
}

void CriadorWindow::layoutCarto()
{
    if (!m_inCarto || !m_cartoMapHost) return;
    const QRect r = m_cartoMapHost->rect();
    if (m_map && m_map->parentWidget() == m_cartoMapHost) { m_map->setGeometry(r); m_map->lower(); }
    const int navW = kRailShut + m_listW;
    m_nav->setGeometry(10, 10, navW, qMax(200, r.height() - 20));
    m_nav->setVisible(!m_navHidden);
    m_nav->raise();
    m_navShut->adjustSize();
    m_navShut->move(m_navHidden ? 10 : navW + 18, 10);
    m_navShut->raise();
    // Mundo real: as ferramentas são as dele (no mapa, depois da lista); as do mapa de fantasia e o olho saem
    const bool real = realMode();
    m_cartoBar->setVisible(!real);
    if (m_cartoEye) m_cartoEye->setVisible(!real);
    m_cartoBar->adjustSize();
    m_cartoBar->move(qMax(m_navHidden ? 50 : navW + 60, r.width() - m_cartoBar->width() - 12), 10);
    m_cartoBar->raise();
    layoutCartoBtns();
    layoutPaintLegend();
    if (m_map) m_map->setCover(real ? m_navShut->geometry().right() + 8 : m_navHidden ? 0 : navW + 14);
}

std::optional<QString> CriadorWindow::mapPlaceFor(const WorldCatalog::Entry& e)
{
    QString pid;
    if (e.kind == K::Place) pid = e.id;
    else if (e.kind == K::Character) pid = m_catalog.characterOrigin(e.id);
    else if (e.kind == K::Event) pid = m_catalog.eventPlace(e.id);
    else return std::nullopt;
    if (!ensureMap()->available()) return std::nullopt;
    // sobe pelo "Fica em" até achar um território que está no mapa (Alta Vela → Reino de Valdren)
    QSet<QString> seen;
    for (QString cur = pid; !cur.isEmpty() && !seen.contains(cur);) {
        if (m_map->hasPlace(cur)) return cur;
        seen.insert(cur);
        const auto* w = m_catalog.sources().world;
        cur = w ? w->field(WorldStore::ownerKey(K::Place, cur), QStringLiteral("parent")).toString() : QString();
    }
    return QString();
}

QWidget* CriadorWindow::buildFicha(const WorldCatalog::Entry& e)
{
    auto* page = new QWidget;
    auto* pl = new QVBoxLayout(page);
    pl->setContentsMargins(0, 0, 0, 30);
    pl->setSpacing(0);
    const qreal dpr = devicePixelRatioF();


    // ---- campos + ligações (a coluna do artigo chega na etapa 3)
    auto* body = new QWidget(page);
    auto* vl = new QVBoxLayout(body);
    vl->setContentsMargins(26, 10, 26, 0);
    vl->setSpacing(8);
    WorldStore* w = m_catalog.sources().world;
    const QString astro = selfAstro(e);
    if (m_galaxyOn && !m_pageIn) vl->addWidget(buildGalaxyTitle(e));   // na Página, o título já está por cima do planeta
    for (const auto& a : m_catalog.alerts())
        if (a.keys.contains(e.key()) && !m_catalog.isIgnored(a)) vl->addWidget(buildAlertCard(a, true));
    if (QWidget* rf = buildRealFacts(e)) vl->addWidget(rf);   // o que o mapa da Terra sabe do lugar
    const auto astroKind = m_galaxy->kindOf(astro);
    if (isMapOnly(e)) {
        vl->addWidget(buildMapOnly(astro));
        vl->addWidget(buildAstroFacts(astro));
        if (QWidget* tech = buildTech(astro)) vl->addWidget(tech);
        if (astroKind == GalaxyWorld::Kind::Planet && !m_galaxy->children(astro).isEmpty()) vl->addWidget(buildInside(astro, tr("Aqui dentro"), m_galaxy->children(astro)));
        if (QWidget* foot = buildSysFoot(astro)) vl->addWidget(foot);
        pl->addWidget(body);
        pl->addStretch(1);
        return page;
    }
    if (!astro.isEmpty() && astroKind != GalaxyWorld::Kind::Region && astroKind != GalaxyWorld::Kind::Galaxy) vl->addWidget(buildAstroFacts(astro));
    if (astroKind == GalaxyWorld::Kind::Galaxy) {
        vl->addWidget(buildRealms());
        if (!m_galaxy->nav() || !m_galaxy->looseMine().isEmpty()) vl->addWidget(buildInside(astro, tr("Fora de território"), m_galaxy->looseMine()));
    }
    for (const auto& section : sections(e.kind)) {
        if (e.kind == K::Place && &section == &sections(e.kind).at(1)) if (QWidget* sys = buildPlaceSystems(e)) vl->addWidget(sys);   // depois de Geografia
        auto* sec = new QWidget(body);
        sec->setObjectName(QStringLiteral("crSection"));
        auto* sv = new QVBoxLayout(sec);
        sv->setContentsMargins(0, 10, 0, 6);
        sv->setSpacing(4);
        auto* title = new QLabel(label(section.title), sec);
        title->setObjectName(QStringLiteral("crSecTitle"));
        sv->addWidget(title);
        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(4);
        grid->setColumnMinimumWidth(0, 118);
        grid->setColumnStretch(1, 1);
        int row = 0;
        for (const auto& def : section.fields) {
            if (def.type == FieldType::CalendarDate && (!w || w->world().calendar.isEmpty())) continue;
            // num astro, onde fica e o tipo a galáxia já sabe; clima só onde tem chão
            if (!astro.isEmpty() && (def.key == QStringLiteral("parent") || def.key == QStringLiteral("type"))) continue;
            if (!astro.isEmpty() && def.key == QStringLiteral("climate") && !m_galaxy->isWorld(astro) && astroKind != GalaxyWorld::Kind::Place) continue;
            if (e.kind == K::Character && def.key == QStringLiteral("spouse")) continue;   // entra junto com os vínculos
            const bool stored = def.type != FieldType::External;
            const bool secret = stored && w && w->isSecret(e.key(), def.key);
            if (secret && m_hideSecrets) continue;
            QWidget* editor = buildField(e, def);
            if (!editor) continue;
            QString lab = label(def.label);
            if (e.kind == K::Character && def.key == QStringLiteral("parents")) lab = tr("Vínculos");
            if (e.kind == K::System && def.key == QStringLiteral("users")) {
                const auto* sy = m_catalog.sources().systems ? m_catalog.sources().systems->system(e.id) : nullptr;
                lab = SystemKit::usersLabel(sy ? sy->categoryId : QString());
            }
            auto* labBox = new HoverRow(sec);
            auto* lbl = new QHBoxLayout(labBox);
            lbl->setContentsMargins(0, 0, 0, 0);
            lbl->setSpacing(4);
            auto* l = new QLabel(lab, labBox);
            l->setObjectName(QStringLiteral("crFieldLabel"));
            lbl->addWidget(l);
            if (stored && !m_hideSecrets) {
                // cadeado: some sem o mouse em cima, a não ser que o campo já seja segredo
                auto* lock = new QToolButton(labBox);
                lock->setObjectName(QStringLiteral("crLock"));
                lock->setIcon(QIcon(WorldCatalog::icon(QStringLiteral("lock"), secret ? QColor("#d98fa5") : tc(th().textMuted), 12, devicePixelRatioF())));
                lock->setIconSize(QSize(12, 12));
                lock->setCursor(Qt::PointingHandCursor);
                lock->setToolTip(secret ? tr("Segredo: fica fora das exportações. Clique pra tornar público.") : tr("Marcar como segredo"));
                const QString owner = e.key(), key = def.key;
                connect(lock, &QToolButton::clicked, this, [w, owner, key, secret]() { if (w) w->setSecret(owner, key, !secret); });
                lock->setVisible(secret);
                if (!secret) labBox->hoverOnly << lock;
                lbl->addWidget(lock, 0, Qt::AlignTop);
            }
            lbl->addStretch(1);
            grid->addWidget(labBox, row, 0, Qt::AlignTop);
            grid->addWidget(editor, row, 1);
            ++row;
        }
        if (row == 0) { delete grid; delete sec; continue; }
        sv->addLayout(grid);
        vl->addWidget(sec);
    }
    if (e.kind == K::Faction) if (QWidget* dip = buildDiplomacy(e)) vl->addWidget(dip);
    if (QWidget* chron = buildChronology(e)) vl->addWidget(chron);
    if (!astro.isEmpty()) {
        if (QWidget* tech = buildTech(astro)) vl->addWidget(tech);
        if (astroKind != GalaxyWorld::Kind::Build && astroKind != GalaxyWorld::Kind::Galaxy) vl->addWidget(buildInside(astro, m_galaxy->nav() && astroKind == GalaxyWorld::Kind::Region ? tr("Mundos na história") : tr("Aqui dentro"),
                                                                                                                                       astroKind == GalaxyWorld::Kind::Region ? m_galaxy->storyKids(astro) : m_galaxy->children(astro)));
    }
    vl->addWidget(buildBacklinks(e));
    if (e.kind == K::System) vl->addWidget(buildSystemQuotes(e));
    if (m_galaxy->isWorld(astro)) if (QWidget* foot = buildSysFoot(astro)) vl->addWidget(foot);
    pl->addWidget(body);
    pl->addStretch(1);
    return page;
}

// Dicas do Criador (Tutorial Lab 2): a lista dos tipos, as abas, a régua do
// ano, o "Segredos à vista" e o botão do mapa.
QList<QWidget*> CriadorWindow::tipParts(const QString& part) const
{
    QList<QWidget*> out;
    if (part == QLatin1String("rail")) out << m_rail;
    else if (part == QLatin1String("ruler")) out << m_ruler;
    else if (part == QLatin1String("reader")) out << m_readerBtn;
    else if (part == QLatin1String("tabs") || part == QLatin1String("map")) {
        if (!m_tabs) return out;
        for (QToolButton* b : m_tabs->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
            const bool map = b->objectName() == QLatin1String("crMapBtn");
            if ((part == QLatin1String("map")) == map && b->objectName() != QString()) out << b;
        }
    }
    out.removeAll(nullptr);
    return out;
}
