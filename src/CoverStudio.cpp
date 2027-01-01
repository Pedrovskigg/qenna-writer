#include "CoverStudio.h"

#include "ColorPopover.h"
#include "CoverRings.h"
#include "CoverStage.h"
#include "CoverUtils.h"
#include "SheetDialogs.h"
#include "Theme.h"
#include "TimelineTracksTypes.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QBuffer>
#include <QTextBoundaryFinder>

#include <memory>

using namespace Tracks;
using QuickCover::Layer;
using QuickCover::kW;
using QuickCover::kH;

namespace {

// Ícones do Lab (traço de 24×24 em currentColor).
const char* kIco_tpl = R"(<rect x="4" y="3" width="16" height="18" rx="1.5"/><path d="M8 14h8M8 17h5M8 7h8v4H8z"/>)";
const char* kIco_titles = R"(<path d="M4 19L9 5l5 14M6 14h6"/><path d="M18.5 3.5v4M16.5 5.5h4M18.5 12v3M17 13.5h3"/>)";
const char* kIco_photo = R"(<rect x="3" y="5" width="18" height="14" rx="2"/><circle cx="9" cy="10" r="2"/><path d="M21 16l-5-5-8 8"/>)";
const char* kIco_text = R"(<path d="M5 6V4h14v2M12 4v16M9 20h6"/>)";
const char* kIco_sym = R"(<path d="M12 3l2.6 5.6 6 .7-4.5 4.1 1.2 6L12 16.5 6.7 19.4l1.2-6L3.4 9.3l6-.7z"/>)";
const char* kIco_shape = R"(<circle cx="8" cy="8" r="4.5"/><rect x="11" y="11" width="9" height="9" rx="1"/>)";
const char* kIco_ring = R"(<circle cx="12" cy="12" r="8"/><circle cx="12" cy="12" r="5"/><path d="M12 1.5V4M12 20v2.5M1.5 12H4M20 12h2.5M4.6 4.6l1.7 1.7M17.7 17.7l1.7 1.7M19.4 4.6l-1.7 1.7M6.3 17.7l-1.7 1.7"/>)";
const char* kIco_image = R"(<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M3 15l5-5 5 5M14 13l2-2 5 5"/>)";
const char* kIco_adjust = R"(<path d="M4 7h10M18 7h2M4 17h4M12 17h8"/><circle cx="16" cy="7" r="2"/><circle cx="10" cy="17" r="2"/>)";
const char* kIco_layers = R"(<path d="M12 3l9 5-9 5-9-5 9-5z"/><path d="M3 13l9 5 9-5"/>)";
const char* kIco_undo = R"(<path d="M9 7L4 12l5 5"/><path d="M4 12h11a5 5 0 010 10h-3"/>)";
const char* kIco_redo = R"(<path d="M15 7l5 5-5 5"/><path d="M20 12H9a5 5 0 000 10h3"/>)";
const char* kIco_eye = R"(<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>)";
const char* kIco_eyeoff = R"(<path d="M3 3l18 18M10.6 5.1A10 10 0 0112 5c6 0 10 7 10 7a17 17 0 01-3.2 3.9M6.6 6.6C3.8 8.4 2 12 2 12s4 7 10 7a9.8 9.8 0 005.4-1.6"/>)";
const char* kIco_lock = R"(<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V7a4 4 0 018 0v4"/>)";
const char* kIco_unlock = R"(<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V7a4 4 0 017.5-2"/>)";
const char* kIco_trash = R"(<path d="M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"/>)";
const char* kIco_dup = R"(<rect x="8" y="8" width="12" height="12" rx="2"/><path d="M16 8V5a1 1 0 00-1-1H5a1 1 0 00-1 1v10a1 1 0 001 1h3"/>)";
const char* kIco_close = R"(<path d="M6 6l12 12M18 6L6 18"/>)";
const char* kIco_chev = R"(<path d="M6 9l6 6 6-6"/>)";
const char* kIco_folder = R"(<path d="M3 7a2 2 0 012-2h4l2 2h8a2 2 0 012 2v8a2 2 0 01-2 2H5a2 2 0 01-2-2z"/>)";
const char* kIco_alL = R"(<path d="M4 6h16M4 10h10M4 14h16M4 18h10"/>)";
const char* kIco_alC = R"(<path d="M4 6h16M7 10h10M4 14h16M7 18h10"/>)";
const char* kIco_alR = R"(<path d="M4 6h16M10 10h10M4 14h16M10 18h10"/>)";
const char* kIco_horiz = R"(<path d="M4 12h16M16 8l4 4-4 4"/>)";
const char* kIco_vert = R"(<path d="M12 4v16M8 16l4 4 4-4"/>)";
const char* kIco_flipH = R"(<path d="M12 3v18M9 7L4 12l5 5V7zM15 7l5 5-5 5V7z"/>)";
const char* kIco_flipV = R"(<path d="M3 12h18M7 9l5-5 5 5H7zM7 15l5 5 5-5H7z"/>)";
const char* kIco_warn = R"(<path d="M12 3l10 18H2z"/><path d="M12 10v5M12 18v.5"/>)";
const char* kIco_save = R"(<path d="M12 4v11M7.5 10.5L12 15l4.5-4.5M5 19.5h14"/>)";
const char* kIco_up = R"(<path d="M12 19V5M6 11l6-6 6 6"/>)";
const char* kIco_down = R"(<path d="M12 5v14M6 13l6 6 6-6"/>)";

QIcon svgIco(const char* body, const QColor& c, int px)
{
    const QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"%1\" "
                                       "stroke-width=\"1.8\" stroke-linecap=\"round\" stroke-linejoin=\"round\">%2</svg>")
                            .arg(c.name(), QString::fromUtf8(body));
    QSvgRenderer r(svg.toUtf8());
    QPixmap pm(QSize(px, px) * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    r.render(&p, QRectF(0, 0, px, px));
    return QIcon(pm);
}

QString css(const QColor& c) { return c.name(QColor::HexArgb); }

// Slider que não rouba a rolagem da gaveta.
class NoWheelSlider : public QSlider {
public:
    using QSlider::QSlider;
protected:
    void wheelEvent(QWheelEvent* e) override { e->ignore(); }
};

// Amostra de cor (com xadrez embaixo, pra cor transparente aparecer).
class Swatch : public QAbstractButton {
public:
    explicit Swatch(QWidget* parent = nullptr) : QAbstractButton(parent)
    {
        setFixedSize(30, 24);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
    }
    void setColor(const QColor& c) { m_c = c; update(); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
        QPainterPath path;
        path.addRoundedRect(r, 6, 6);
        p.setClipPath(path);
        if (m_c.alpha() < 255) {
            for (int y = 0; y < height(); y += 6)
                for (int x = 0; x < width(); x += 6)
                    p.fillRect(QRect(x, y, 6, 6), ((x + y) / 6) % 2 ? QColor(200, 200, 200) : QColor(255, 255, 255));
        }
        p.fillRect(r, m_c);
        p.setClipping(false);
        const Palette pal = Palette::current();
        p.setPen(QPen(underMouse() ? pal.bright : alpha(pal.ink, 0.35), 1.2));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }
    void enterEvent(QEnterEvent* e) override { QAbstractButton::enterEvent(e); update(); }
    void leaveEvent(QEvent* e) override { QAbstractButton::leaveEvent(e); update(); }
private:
    QColor m_c;
};

// Cabeçalho de seção que abre e fecha (gaveta Ajustes).
class SecHeader : public QAbstractButton {
public:
    SecHeader(const QString& text, QWidget* parent = nullptr) : QAbstractButton(parent)
    {
        setText(text);
        setCheckable(true);
        setFixedHeight(34);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Palette pal = Palette::current();
        p.setPen(alpha(pal.border, 0.9));
        p.drawLine(QPointF(0, 0.5), QPointF(width(), 0.5));
        p.setPen(underMouse() ? pal.bright : pal.ink);
        p.setFont(uiFont(12.5, QFont::DemiBold));
        p.drawText(QRectF(0, 0, width() - 24, height()), Qt::AlignVCenter | Qt::AlignLeft, text());
        p.save();
        p.translate(width() - 10, height() / 2.0);
        if (!isChecked()) p.rotate(-90);
        svgIco(kIco_chev, pal.dim, 14).paint(&p, QRect(-7, -7, 14, 14));
        p.restore();
    }
    void enterEvent(QEnterEvent* e) override { QAbstractButton::enterEvent(e); update(); }
    void leaveEvent(QEvent* e) override { QAbstractButton::leaveEvent(e); update(); }
};

// Lista das camadas: de cima pra baixo como na capa; arrastar muda a ordem,
// duplo clique no nome renomeia, olho esconde, cadeado trava.
class LayerList : public QWidget {
public:
    struct Row { QString id; QString name; bool hidden = false, locked = false; QPixmap thumb; };
    std::function<void(const QString&)> onSelect, onToggleHidden, onToggleLock;
    std::function<void(const QString&, int)> onMove;            // id, nova posição contada de cima
    std::function<void(const QString&, const QString&)> onRename;
    static constexpr int kRow = 42;

    explicit LayerList(QWidget* parent = nullptr) : QWidget(parent) { setMouseTracking(true); }
    void setRows(const QVector<Row>& rows, const QString& sel)
    {
        m_rows = rows;
        m_sel = sel;
        setFixedHeight(qMax(1, int(rows.size())) * kRow);
        update();
    }
    void setSelected(const QString& id) { m_sel = id; update(); }
protected:
    QRectF eyeRect(int i) const { return QRectF(width() - 58, i * kRow + 9, 24, 24); }
    QRectF lockRect(int i) const { return QRectF(width() - 30, i * kRow + 9, 24, 24); }
    QRectF nameRect(int i) const { return QRectF(58, i * kRow + 4, width() - 58 - 64, kRow - 8); }
    int rowAt(qreal y) const { const int i = int(y / kRow); return i >= 0 && i < m_rows.size() ? i : -1; }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const Palette pal = Palette::current();
        for (int i = 0; i < m_rows.size(); ++i) {
            const Row& r = m_rows.at(i);
            const QRectF rr(0, i * kRow + 2, width(), kRow - 4);
            const bool on = r.id == m_sel;
            p.setPen(on ? QPen(pal.accent, 1.2) : QPen(alpha(pal.border, 0.7), 1));
            p.setBrush(on ? alpha(pal.accent, 0.13) : (i == m_hover ? alpha(pal.ink, 0.06) : alpha(pal.ink, 0.03)));
            p.drawRoundedRect(rr.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
            // alça
            p.setPen(Qt::NoPen);
            p.setBrush(pal.dim);
            for (int k = 0; k < 3; ++k) {
                p.drawEllipse(QPointF(10, rr.center().y() - 5 + k * 5), 1.1, 1.1);
                p.drawEllipse(QPointF(14.5, rr.center().y() - 5 + k * 5), 1.1, 1.1);
            }
            // miniatura
            const QRectF th(22, rr.center().y() - 14, 28, 28);
            p.setBrush(mix(pal.app, Qt::black, 0.55));
            p.drawRoundedRect(th, 5, 5);
            if (!r.thumb.isNull()) p.drawPixmap(th.toRect(), r.thumb);
            // nome
            QFont f = uiFont(12.5, on ? QFont::DemiBold : QFont::Normal);
            f.setItalic(r.hidden);
            p.setFont(f);
            p.setPen(r.hidden ? pal.dim : (on ? pal.bright : pal.ink));
            const QRectF nr = nameRect(i);
            p.drawText(nr, Qt::AlignVCenter | Qt::AlignLeft, QFontMetrics(f).elidedText(r.name, Qt::ElideRight, int(nr.width())));
            svgIco(r.hidden ? kIco_eyeoff : kIco_eye, r.hidden ? pal.dim : pal.ink, 15).paint(&p, eyeRect(i).adjusted(4.5, 4.5, -4.5, -4.5).toRect());
            svgIco(r.locked ? kIco_lock : kIco_unlock, r.locked ? pal.accent : pal.dim, 15).paint(&p, lockRect(i).adjusted(4.5, 4.5, -4.5, -4.5).toRect());
        }
        if (m_dragging && m_drop >= 0) {
            p.setPen(QPen(pal.accent, 2));
            const qreal y = m_drop * kRow;
            p.drawLine(QPointF(4, y), QPointF(width() - 4, y));
        }
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const int i = rowAt(e->position().y());
        if (i < 0) return;
        const QString id = m_rows.at(i).id;
        if (eyeRect(i).contains(e->position())) { if (onToggleHidden) onToggleHidden(id); return; }
        if (lockRect(i).contains(e->position())) { if (onToggleLock) onToggleLock(id); return; }
        m_press = i;
        m_pressPos = e->position();
        if (onSelect) onSelect(id);
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        const int h = rowAt(e->position().y());
        if (h != m_hover) { m_hover = h; update(); }
        if (m_press < 0 || !(e->buttons() & Qt::LeftButton)) return;
        if (!m_dragging && (e->position() - m_pressPos).manhattanLength() > 5) m_dragging = true;
        if (m_dragging) {
            m_drop = qBound(0, qRound(e->position().y() / kRow), int(m_rows.size()));
            setCursor(Qt::ClosedHandCursor);
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (m_dragging && m_press >= 0 && m_drop >= 0 && onMove) {
            int to = m_drop;
            if (to > m_press) --to;
            if (to != m_press) onMove(m_rows.at(m_press).id, to);
        }
        m_press = -1;
        m_dragging = false;
        m_drop = -1;
        unsetCursor();
        update();
    }
    void leaveEvent(QEvent*) override { m_hover = -1; update(); }
    void mouseDoubleClickEvent(QMouseEvent* e) override
    {
        const int i = rowAt(e->position().y());
        if (i < 0 || !nameRect(i).contains(e->position())) return;
        const QString id = m_rows.at(i).id;
        auto* ed = new QLineEdit(m_rows.at(i).name, this);
        ed->setObjectName(QStringLiteral("csSearch"));
        ed->setGeometry(nameRect(i).adjusted(-4, 4, 0, -4).toRect());
        ed->selectAll();
        ed->show();
        ed->setFocus();
        auto done = std::make_shared<bool>(false);
        auto finish = [this, ed, id, done]() {
            if (*done) return;
            *done = true;
            const QString name = ed->text().trimmed();
            ed->deleteLater();
            if (onRename) onRename(id, name);
        };
        connect(ed, &QLineEdit::editingFinished, this, finish);
    }
private:
    QVector<Row> m_rows;
    QString m_sel;
    int m_hover = -1;
    int m_press = -1;
    QPointF m_pressPos;
    bool m_dragging = false;
    int m_drop = -1;
};

QStringList fontFamilies()
{
    QStringList fams = QuickCover::bundledFamilies();
    if (fams.isEmpty()) fams = QFontDatabase::families();
    static const QRegularExpression weight(QStringLiteral(
        "\\s+(Thin|Hairline|ExtraLight|Extra Light|UltraLight|Light|Book|Medium|SemiBold|Semi Bold|DemiBold|"
        "ExtraBold|Extra Bold|UltraBold|Black|Heavy|ExtraBlack)$"), QRegularExpression::CaseInsensitiveOption);
    QStringList kept;
    for (const QString& fam : std::as_const(fams)) {
        QString base = fam;
        base.remove(weight);
        if (base != fam && fams.contains(base, Qt::CaseInsensitive)) continue;
        if (fam.startsWith(QLatin1String("Material")) || fam.startsWith(QLatin1String("Qenna"))) continue;
        kept << fam;
    }
    return kept;
}

bool isMetal(const QString& b)
{
    return b == QLatin1String("gold") || b == QLatin1String("silver") || b == QLatin1String("copper") || b == QLatin1String("custom");
}

// Preenche ícones aos poucos (um por volta do laço), pra gaveta abrir na hora.
void lazyIcons(QWidget* owner, const QVector<QToolButton*>& btns, std::function<QIcon(int)> make, int perTick = 1)
{
    auto* t = new QTimer(owner);
    t->setInterval(0);
    auto idx = std::make_shared<int>(0);
    QObject::connect(t, &QTimer::timeout, owner, [t, btns, make, idx, perTick]() {
        for (int k = 0; k < perTick; ++k) {
            if (*idx >= btns.size()) { t->stop(); return; }
            btns.at(*idx)->setIcon(make(*idx));
            ++*idx;
        }
    });
    t->start();
}

QString sanitize(const QString& raw)
{
    QString s = raw;
    static const QRegularExpression bad(QStringLiteral("[\\\\/:*?\"<>|]"));
    s.replace(bad, QStringLiteral(" "));
    s = s.simplified();
    return s.isEmpty() ? QStringLiteral("capa") : s;
}

} // namespace

// ═════════════════════════════════════════════════════════════════════════════

CoverStudio::CoverStudio(const QuickCover::Spec& spec, const QString& title, const QString& author, QWidget* parent)
    : QDialog(parent)
    , m_spec(spec)
    , m_title(title)
    , m_author(author)
{
    setObjectName(QStringLiteral("coverStudio"));
    setWindowTitle(tr("Capa rápida"));
    setModal(true);
    setMinimumSize(1000, 680);
    QSize want(1320, 880);
    if (const QScreen* s = (parent ? parent->screen() : QGuiApplication::primaryScreen())) {
        const QSize avail = s->availableGeometry().size() - QSize(40, 60);
        want = want.boundedTo(avail).expandedTo(minimumSize());
    }
    resize(want);

    m_initialJson = QuickCover::toJson(m_spec);
    m_initialTitle = m_title;
    m_initialAuthor = m_author;
    m_last = Snap{ m_spec, m_title, m_author };
    for (const Layer& l : std::as_const(m_spec.layers))
        if (l.role == QLatin1String("title")) { m_sel = l.id; break; }

    m_commitTimer = new QTimer(this);
    m_commitTimer->setSingleShot(true);
    m_commitTimer->setInterval(500);
    connect(m_commitTimer, &QTimer::timeout, this, &CoverStudio::commit);
    m_rebuildTimer = new QTimer(this);
    m_rebuildTimer->setSingleShot(true);
    m_rebuildTimer->setInterval(0);
    connect(m_rebuildTimer, &QTimer::timeout, this, [this]() {
        if (m_rebuildDrawerPending) rebuildDrawer();
        m_rebuildDrawerPending = false;
        rebuildBar();
    });
    m_warnTimer = new QTimer(this);
    m_warnTimer->setSingleShot(true);
    m_warnTimer->setInterval(260);
    connect(m_warnTimer, &QTimer::timeout, this, &CoverStudio::updateWarning);

    buildUi();
    applyStyle();
    m_stage->setTexts(m_title, m_author);
    m_stage->setSelected(m_sel);
    setRail(m_rail);
    syncUndo();
}

void CoverStudio::buildUi()
{
    const Palette pal = Palette::current();
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── barra de cima ──
    auto* top = new QFrame(this);
    top->setObjectName(QStringLiteral("csTop"));
    top->setFixedHeight(54);
    auto* th = new QHBoxLayout(top);
    th->setContentsMargins(18, 0, 14, 0);
    th->setSpacing(6);
    auto* name = new QLabel(tr("Capa rápida"), top);
    name->setFont(serifFont(17));
    name->setObjectName(QStringLiteral("csTitle"));
    th->addWidget(name);
    auto* sub = new QLabel(tr("Estúdio"), top);
    sub->setObjectName(QStringLiteral("csDim"));
    sub->setFont(uiFont(12));
    th->addSpacing(6);
    th->addWidget(sub);
    th->addSpacing(18);
    auto mk = [&](const char* ico, const QString& tip) {
        auto* b = new QToolButton(top);
        b->setObjectName(QStringLiteral("csTopIco"));
        b->setIcon(svgIco(ico, pal.ink, 18));
        b->setIconSize(QSize(18, 18));
        b->setFixedSize(34, 34);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        th->addWidget(b);
        return b;
    };
    m_undoBtn = mk(kIco_undo, tr("Desfazer (Ctrl+Z)"));
    m_redoBtn = mk(kIco_redo, tr("Refazer (Ctrl+Y)"));
    connect(m_undoBtn, &QToolButton::clicked, this, &CoverStudio::undo);
    connect(m_redoBtn, &QToolButton::clicked, this, &CoverStudio::redo);
    th->addStretch(1);
    auto text = [&](const QString& label, const QString& obj, const char* ico = nullptr) {
        auto* b = new QToolButton(top);
        b->setObjectName(obj);
        b->setText(label);
        if (ico) {
            b->setIcon(svgIco(ico, obj == QLatin1String("csPrimary") ? QColor(Qt::white) : pal.ink, 16));
            b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        }
        b->setFixedHeight(34);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        th->addWidget(b);
        return b;
    };
    auto* save = text(tr("Salvar como imagem"), QStringLiteral("csGhost"), kIco_save);
    connect(save, &QToolButton::clicked, this, &CoverStudio::exportImage);
    th->addSpacing(6);
    auto* cancel = text(tr("Cancelar"), QStringLiteral("csGhost"));
    connect(cancel, &QToolButton::clicked, this, &CoverStudio::reject);
    auto* done = text(tr("Pronto"), QStringLiteral("csPrimary"));
    connect(done, &QToolButton::clicked, this, [this]() { commit(); accept(); });
    root->addWidget(top);

    // ── corpo: trilho, gaveta, mesa ──
    auto* body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    root->addLayout(body, 1);

    auto* rail = new QFrame(this);
    rail->setObjectName(QStringLiteral("csRail"));
    rail->setFixedWidth(78);
    auto* rv = new QVBoxLayout(rail);
    rv->setContentsMargins(7, 10, 7, 10);
    rv->setSpacing(2);
    m_railGroup = new QButtonGroup(this);
    m_railGroup->setExclusive(true);
    const struct { const char* key; const char* ico; QString label; } items[] = {
        { "modelos", kIco_tpl, tr("Modelos") },
        { "titulos", kIco_titles, tr("Títulos") },
        { "fotos", kIco_photo, tr("Fotos") },
        { "texto", kIco_text, tr("Texto") },
        { "simbolo", kIco_sym, tr("Símbolo") },
        { "forma", kIco_shape, tr("Forma") },
        { "anel", kIco_ring, tr("Anel") },
        { "imagem", kIco_image, tr("Imagem") },
        { "ajustes", kIco_adjust, tr("Ajustes") },
        { "camadas", kIco_layers, tr("Camadas") },
    };
    for (const auto& it : items) {
        auto* b = new QToolButton(rail);
        b->setObjectName(QStringLiteral("csRailBtn"));
        b->setText(it.label);
        b->setIcon(svgIco(it.ico, pal.ink, 22));
        b->setIconSize(QSize(22, 22));
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setCheckable(true);
        b->setFixedSize(64, 58);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setProperty("rail", QLatin1String(it.key));
        m_railGroup->addButton(b);
        rv->addWidget(b, 0, Qt::AlignHCenter);
        const QString key = QLatin1String(it.key);
        connect(b, &QToolButton::clicked, this, [this, key]() { setRail(key); });
    }
    rv->addStretch(1);
    body->addWidget(rail);

    auto* drawer = new QFrame(this);
    drawer->setObjectName(QStringLiteral("csDrawer"));
    drawer->setFixedWidth(316);
    auto* dv = new QVBoxLayout(drawer);
    dv->setContentsMargins(0, 14, 0, 0);
    dv->setSpacing(8);
    m_drawerCap = new QLabel(drawer);
    m_drawerCap->setObjectName(QStringLiteral("csCap"));
    m_drawerCap->setFont(serifFont(16));
    m_drawerCap->setContentsMargins(18, 0, 18, 0);
    dv->addWidget(m_drawerCap);
    m_drawerScroll = new QScrollArea(drawer);
    m_drawerScroll->setObjectName(QStringLiteral("csScroll"));
    m_drawerScroll->setWidgetResizable(true);
    m_drawerScroll->setFrameShape(QFrame::NoFrame);
    m_drawerScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    dv->addWidget(m_drawerScroll, 1);
    body->addWidget(drawer);

    m_desk = new QFrame(this);
    m_desk->setObjectName(QStringLiteral("csDesk"));
    auto* deskL = new QVBoxLayout(m_desk);
    deskL->setContentsMargins(0, 0, 0, 0);
    m_stage = new CoverStage(&m_spec, m_desk);
    deskL->addWidget(m_stage);
    body->addWidget(m_desk, 1);

    connect(m_stage, &CoverStage::selectionChanged, this, [this]() { select(m_stage->selected()); });
    connect(m_stage, &CoverStage::edited, this, &CoverStudio::live);
    connect(m_stage, &CoverStage::committed, this, [this]() { commit(); m_warnTimer->start(); });
    connect(m_stage, &CoverStage::moved, this, &CoverStudio::placeBar);
    connect(m_stage, &CoverStage::textEditRequested, this, [this]() {
        const Layer* l = cur();
        if (!l) return;
        m_fsec = l->isSymbol() ? QStringLiteral("t-fin") : QStringLiteral("t-txt");
        rebuildBar();
        if (m_float) {
            if (auto* ed = m_float->findChild<QPlainTextEdit*>()) { ed->setFocus(); ed->selectAll(); }
        }
    });

    m_toast = new QLabel(m_desk);
    m_toast->setObjectName(QStringLiteral("csToast"));
    m_toast->hide();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(2400);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QLabel::hide);
}

void CoverStudio::applyStyle()
{
    const Palette pal = Palette::current();
    const QColor desk = mix(pal.app, Qt::black, 0.78);
    const QString s0 = Theme::qss(QStringLiteral(
        "QDialog#coverStudio { background: %1; }"
        "QFrame#csTop { background: %2; border-bottom: 1px solid %3; }"
        "QLabel#csTitle, QLabel#csCap { color: %4; }"
        "QLabel#csDim, QLabel#csHint { color: %5; }"
        "QLabel#csLbl { color: %6; font-size: 12px; }"
        "QLabel#csVal { color: %5; font-size: 11.5px; }"
        "QFrame#csRail { background: %2; border-right: 1px solid %3; }"
        "QToolButton#csRailBtn { background: transparent; border: none; border-radius: 10px; color: %5; font-size: 10.5px; padding-top: 6px; }"
        "QToolButton#csRailBtn:hover { color: %6; background: %7; }"
        "QToolButton#csRailBtn:checked { color: %4; background: %8; }"
        "QFrame#csDrawer { background: %2; border-right: 1px solid %3; }"
        "QFrame#csDesk { background: %9; }"
        "QScrollArea#csScroll, QScrollArea#csScroll > QWidget > QWidget { background: transparent; }"
        "QWidget#csInner { background: transparent; }"))
        .arg(pal.app.name(), pal.panel.name(), pal.border.name(), pal.bright.name(), pal.dim.name(),
             pal.ink.name(), css(alpha(pal.ink, 0.06)), css(alpha(pal.ink, 0.11)), desk.name());
    const QString s1 = Theme::qss(QStringLiteral(
        "QToolButton#csTopIco { background: transparent; border: none; border-radius: @radius-control; }"
        "QToolButton#csTopIco:hover { background: %1; }"
        "QToolButton#csTopIco:disabled { background: transparent; }"
        "QToolButton#csGhost { background: transparent; border: 1px solid %2; border-radius: @radius-control; color: %3; padding: 0 14px; font-size: 12.5px; }"
        "QToolButton#csGhost:hover { border-color: %4; color: %5; }"
        "QToolButton#csPrimary { background: %6; border: none; border-radius: @radius-control; color: white; padding: 0 20px; font-size: 12.5px; font-weight: 600; }"
        "QToolButton#csPrimary:hover { background: %7; }"
        "QToolButton#csPill { background: transparent; border: 1px solid %2; border-radius: @radius-control; color: %3; padding: 4px 10px; font-size: 12px; }"
        "QToolButton#csPill:hover { border-color: %4; }"
        "QToolButton#csPill:checked { border-color: %6; background: %8; color: %5; }"
        "QToolButton#csTile { background: transparent; border: 1px solid %2; border-radius: 9px; color: %9; font-size: 10.5px; padding: 4px 2px 3px 2px; }"
        "QToolButton#csTile:hover { border-color: %4; color: %3; }"
        "QToolButton#csTile:checked { border-color: %6; background: %8; color: %5; }"))
        .arg(css(alpha(pal.ink, 0.08)), pal.border.name(), pal.ink.name(), css(alpha(pal.ink, 0.45)), pal.bright.name(),
             pal.accent.name(), pal.accent.lighter(112).name(), css(alpha(pal.accent, 0.15)), pal.dim.name());
    const QString s2 = Theme::qss(QStringLiteral(
        "QFrame#csBar { background: %1; border: 1px solid %2; border-radius: 12px; }"
        "QToolButton#csBarBtn { background: transparent; border: none; border-radius: 7px; color: %3; padding: 5px 8px; font-size: 12px; }"
        "QToolButton#csBarBtn:hover { background: %4; }"
        "QToolButton#csBarBtn:checked { background: %5; color: %6; }"
        "QToolButton#csBarBtn:disabled { color: %7; }"
        "QFrame#csFloat { background: %1; border: 1px solid %2; border-radius: 12px; }"
        "QFrame#csSep { background: %2; }"
        "QLabel#csNum { color: %7; font-size: 12px; }"
        "QLabel#csWarn { color: %8; background: %9; border-radius: 8px; padding: 6px 9px; font-size: 11.5px; }"
        "QLabel#csToast { color: %6; background: %1; border: 1px solid %2; border-radius: 10px; padding: 8px 14px; font-size: 12px; }"))
        .arg(pal.panel.name(), pal.border.name(), pal.ink.name(), css(alpha(pal.ink, 0.08)), css(alpha(pal.accent, 0.2)),
             pal.bright.name(), pal.dim.name(), pal.warning.name(), css(alpha(pal.warning, 0.13)));
    const QString s3 = Theme::qss(QStringLiteral(
        "QSlider#csSlider::groove:horizontal { height: 4px; border-radius: 2px; background: %1; }"
        "QSlider#csSlider::sub-page:horizontal { height: 4px; border-radius: 2px; background: %2; }"
        "QSlider#csSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; background: %3; }"
        "QLineEdit#csSearch, QPlainTextEdit#csText { background: %4; border: 1px solid %1; border-radius: @radius-control; color: %5; padding: 5px 8px; selection-background-color: %6; }"
        "QLineEdit#csSearch:focus, QPlainTextEdit#csText:focus { border-color: %2; }"
        "QListWidget#csFonts { background: %4; border: 1px solid %1; border-radius: @radius-control; color: %5; outline: none; }"
        "QListWidget#csFonts::item { padding: 4px 8px; border-radius: 5px; }"
        "QListWidget#csFonts::item:hover { background: %7; }"
        "QListWidget#csFonts::item:selected { background: %6; color: %8; }"
        "QToolButton#csThumb { background: transparent; border: 2px solid transparent; border-radius: 6px; padding: 0; }"
        "QToolButton#csThumb:hover { border-color: %9; }"
        "QToolButton#csThumb:checked { border-color: %2; }"
        "QToolButton#csSym { background: %7; border: 1px solid transparent; border-radius: 6px; color: %5; }"
        "QToolButton#csSym:hover { border-color: %2; color: %8; }"
        "QToolButton#csPreset { background: %4; border: 1px solid %1; border-radius: 9px; color: %8; padding: 8px 12px; text-align: left; }"
        "QToolButton#csPreset:hover { border-color: %2; }"
        "QFrame#csFontPop { background: %10; border: 1px solid %1; border-radius: 10px; }"))
        .arg(pal.border.name(), pal.accent.name(), pal.bright.name(), mix(pal.app, pal.panel, 0.5).name(), pal.ink.name(),
             css(alpha(pal.accent, 0.25)), css(alpha(pal.ink, 0.07)), pal.bright.name(), css(alpha(pal.ink, 0.4)))
        .arg(pal.panel.name());
    setStyleSheet(s0 + s1 + s2 + s3);
}

void CoverStudio::showEvent(QShowEvent* e)
{
    QDialog::showEvent(e);
    // a camada escolhida ao abrir (o título) já chega com a barra em cima
    QTimer::singleShot(0, this, [this]() { if (!m_bar) rebuildBar(); else placeBar(); m_warnTimer->start(); });
}

void CoverStudio::resizeEvent(QResizeEvent* e)
{
    QDialog::resizeEvent(e);
    placeBar();
}

// ── estado ──────────────────────────────────────────────────────────────────

void CoverStudio::live()
{
    m_dirty = true;
    m_stage->refresh();
    refreshValues();
}

void CoverStudio::commit()
{
    m_commitTimer->stop();
    if (!m_dirty) return;
    m_dirty = false;
    m_past.push_back(m_last);
    if (m_past.size() > 120) m_past.removeFirst();
    m_future.clear();
    m_last = Snap{ m_spec, m_title, m_author };
    syncUndo();
    m_warnTimer->start();
    // as prévias da gaveta (modelos, estilos, camadas) mostram a capa atual
    if (m_rail == QLatin1String("modelos") || m_rail == QLatin1String("titulos") || m_rail == QLatin1String("camadas"))
        scheduleRebuild();
}

void CoverStudio::change()
{
    m_dirty = true;
    m_stage->refresh();
    commit();
    refreshValues();
}

void CoverStudio::scheduleCommit() { m_commitTimer->start(); }

void CoverStudio::scheduleRebuild()
{
    m_rebuildDrawerPending = true;
    m_rebuildTimer->start();
}

void CoverStudio::undo()
{
    commit();
    if (m_past.isEmpty()) return;
    m_future.push_back(m_last);
    m_last = m_past.takeLast();
    restore(m_last);
}

void CoverStudio::redo()
{
    commit();
    if (m_future.isEmpty()) return;
    m_past.push_back(m_last);
    m_last = m_future.takeLast();
    restore(m_last);
}

void CoverStudio::restore(const Snap& s)
{
    m_spec = s.spec;
    m_title = s.title;
    m_author = s.author;
    m_dirty = false;
    if (!m_sel.isEmpty() && m_spec.indexOf(m_sel) < 0) m_sel.clear();
    refreshAll();
}

void CoverStudio::syncUndo()
{
    if (m_undoBtn) m_undoBtn->setEnabled(!m_past.isEmpty() || m_dirty);
    if (m_redoBtn) m_redoBtn->setEnabled(!m_future.isEmpty());
}

void CoverStudio::refreshAll()
{
    m_stage->setTexts(m_title, m_author);
    m_stage->setSelected(m_sel);
    syncUndo();
    scheduleRebuild();
    m_warnTimer->start();
}

void CoverStudio::refreshValues()
{
    m_filling = true;
    for (const auto& f : std::as_const(m_drawerBinds)) f();
    for (const auto& f : std::as_const(m_floatBinds)) f();
    m_filling = false;
    if (const Layer* l = cur()) {
        if (m_sizeNum) m_sizeNum->setText(QString::number(qRound(l->fontSize)));
        if (m_fontBtn) {
            m_fontBtn->setText(l->family);
            QFont f(l->family);
            f.setPixelSize(14);
            m_fontBtn->setFont(f);
        }
    }
    syncUndo();
}

void CoverStudio::select(const QString& id)
{
    const QString before = m_sel;
    const Layer* old = before.isEmpty() ? nullptr : m_spec.find(before);
    const QString oldKind = old ? (old->isSymbol() ? QStringLiteral("symbol") : old->kind) : QString();
    m_sel = id;
    const Layer* l = cur();
    const QString kind = l ? (l->isSymbol() ? QStringLiteral("symbol") : l->kind) : QString();
    if (kind != oldKind) m_fsec.clear();
    m_stage->setSelected(m_sel);
    if (m_rail == QLatin1String("titulos")) m_rebuildDrawerPending = true;
    if (m_rail == QLatin1String("camadas") && m_layerListSelect) m_layerListSelect(m_sel);
    m_rebuildTimer->start();
    refreshValues();
    m_warnText.clear();
    m_warnTimer->start();
}

void CoverStudio::addLayer(const Layer& l)
{
    m_spec.layers.push_back(l);
    m_sel = l.id;
    m_stage->setSelected(m_sel);
    change();
    scheduleRebuild();
    toast(tr("%1 na capa").arg(layerName(l)));
}

QString CoverStudio::layerName(const Layer& l) const
{
    if (!l.name.isEmpty()) return l.name;
    if (l.isText()) {
        if (l.role == QLatin1String("title")) return tr("Título");
        if (l.role == QLatin1String("author")) return tr("Autor");
        if (l.isSymbol()) return tr("Símbolo %1").arg(l.text);
        const QString first = l.text.section(QLatin1Char('\n'), 0, 0).left(22);
        return first.trimmed().isEmpty() ? tr("Texto") : first;
    }
    if (l.isShape()) {
        for (const auto& c : QuickCover::shapes()) if (c.key == l.shape) return c.label;
        return tr("Forma");
    }
    if (l.isRing()) return CoverRings::name(l.ring);
    return tr("Imagem");
}

void CoverStudio::act(const QString& what)
{
    const Layer* lp = cur();
    if (!lp) return;
    const Layer l = *lp;
    const int i = m_spec.indexOf(l.id);
    if (what == QLatin1String("dup")) {
        Layer c = l;
        c.id = QuickCover::newId(m_spec);
        if (c.isProjectField()) {
            c.text = QuickCover::layerText(l, m_title, m_author);
            c.role = QStringLiteral("extra");
            c.layout.clear();
        }
        c.name.clear();
        c.x = qMin(1.0, c.x + 0.03);
        c.y = qMin(1.0, c.y + 0.03);
        m_spec.layers.insert(i + 1, c);
        m_sel = c.id;
    } else if (what == QLatin1String("up")) {
        if (i < m_spec.layers.size() - 1) m_spec.layers.swapItemsAt(i, i + 1);
    } else if (what == QLatin1String("down")) {
        if (i > 0) m_spec.layers.swapItemsAt(i, i - 1);
    } else if (what == QLatin1String("del")) {
        if (l.isProjectField()) return;
        m_spec.layers.removeAt(i);
        m_sel.clear();
        m_fsec.clear();
    }
    m_stage->setSelected(m_sel);
    change();
    scheduleRebuild();
}

void CoverStudio::toast(const QString& text)
{
    m_toast->setText(text);
    m_toast->adjustSize();
    m_toast->move((m_desk->width() - m_toast->width()) / 2, m_desk->height() - m_toast->height() - 18);
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start();
}

void CoverStudio::updateWarning()
{
    QString w;
    if (const Layer* l = cur()) {
        const qreal r = QuickCover::contrastRatio(m_spec, *l, m_title, m_author);
        if (r > 0 && r < 2.2)
            w = tr("Pouco contraste com a foto nesse ponto (%1:1). Um contorno, uma sombra ou o degradê resolvem.")
                    .arg(QString::number(r, 'f', 1));
    }
    if (w == m_warnText) return;
    m_warnText = w;
    if (m_warn) {
        m_warn->setText(w);
        m_warn->setVisible(!w.isEmpty());
        if (m_bar) m_bar->adjustSize();
        placeBar();
    }
}

void CoverStudio::keyPressEvent(QKeyEvent* e)
{
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    const bool shift = e->modifiers() & Qt::ShiftModifier;
    if (ctrl && e->key() == Qt::Key_Z && !shift) { undo(); return; }
    if (ctrl && (e->key() == Qt::Key_Y || (e->key() == Qt::Key_Z && shift))) { redo(); return; }
    if (ctrl && e->key() == Qt::Key_D) { act(QStringLiteral("dup")); return; }
    if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) { act(QStringLiteral("del")); return; }
    if (e->key() == Qt::Key_Escape) {
        if (!m_fsec.isEmpty()) { m_fsec.clear(); rebuildBar(); return; }
        if (!m_sel.isEmpty()) { select(QString()); return; }
        return;   // Esc não fecha o Estúdio (perderia a capa)
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) return;
    const int dx = e->key() == Qt::Key_Left ? -1 : e->key() == Qt::Key_Right ? 1 : 0;
    const int dy = e->key() == Qt::Key_Up ? -1 : e->key() == Qt::Key_Down ? 1 : 0;
    if ((dx || dy) && cur() && !cur()->locked) {
        Layer* l = cur();
        const qreal step = shift ? 10 : 1;
        l->x += dx * step / kW;
        l->y += dy * step / kH;
        live();
        scheduleCommit();
        return;
    }
    QDialog::keyPressEvent(e);
}

void CoverStudio::reject()
{
    commit();
    const bool changed = QuickCover::toJson(m_spec) != m_initialJson || m_title != m_initialTitle || m_author != m_initialAuthor;
    if (changed) {
        const Sheets::SaveChoice c = Sheets::askSaveChanges(this, tr("Guardar as mudanças da capa?"));
        if (c == Sheets::SaveChoice::Cancel) return;
        if (c == Sheets::SaveChoice::Save) { accept(); return; }
    }
    QDialog::reject();
}

void CoverStudio::exportImage()
{
    commit();
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString path = QFileDialog::getSaveFileName(this, tr("Salvar capa como imagem"),
                                                      dir + QLatin1Char('/') + sanitize(m_title) + QStringLiteral(".png"),
                                                      tr("PNG (*.png)"));
    if (path.isEmpty()) return;
    // as fotos e as fontes do Qenna são livres de direitos: a capa é do autor
    if (QuickCover::render(m_spec, QSize(1600, 2400), true, m_title, m_author).save(path, "PNG"))
        toast(tr("Capa salva em %1").arg(QFileInfo(path).fileName()));
}

void CoverStudio::pickPhoto()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString path = QFileDialog::getOpenFileName(this, tr("Escolher foto da capa"), dir,
                                                      tr("Imagens (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (path.isEmpty()) return;
    const QString url = CoverUtils::loadCoverAsDataUrl(path);
    if (url.isEmpty()) return;
    m_spec.customImage = url;
    m_spec.image = QStringLiteral("custom");
    m_spec.focusX = m_spec.focusY = 0.5;
    m_spec.zoom = 1;
    change();
    scheduleRebuild();
}

void CoverStudio::pickImageLayer()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString path = QFileDialog::getOpenFileName(this, tr("Escolher imagem"), dir,
                                                      tr("Imagens (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (path.isEmpty()) return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) return;
    if (qMax(img.width(), img.height()) > 1200)
        img = img.scaled(1200, 1200, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    // PNG, pra transparência (brasão, assinatura) continuar transparente
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    const QString url = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(bytes.toBase64());
    addLayer(QuickCover::imageLayer(m_spec, url, qreal(img.height()) / img.width(),
                                    QFileInfo(path).completeBaseName().left(24)));
}

// ── controles ───────────────────────────────────────────────────────────────

QWidget* CoverStudio::hint(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("csHint"));
    l->setWordWrap(true);
    l->setFont(uiFont(11.5));
    l->setTextFormat(Qt::RichText);
    return l;
}

QWidget* CoverStudio::slider(const QString& label, double min, double max, double step, Getter get, Setter set, Fmt fmt)
{
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 2, 0, 2);
    h->setSpacing(8);
    auto* lab = new QLabel(label, row);
    lab->setObjectName(QStringLiteral("csLbl"));
    lab->setFixedWidth(96);
    h->addWidget(lab);
    auto* s = new NoWheelSlider(Qt::Horizontal, row);
    s->setObjectName(QStringLiteral("csSlider"));
    const int n = qMax(1, qRound((max - min) / step));
    s->setRange(0, n);
    s->setFocusPolicy(Qt::NoFocus);
    h->addWidget(s, 1);
    auto* val = new QLabel(row);
    val->setObjectName(QStringLiteral("csVal"));
    val->setFixedWidth(46);
    val->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    h->addWidget(val);
    auto show = [val, get, fmt, step]() {
        const double v = get();
        val->setText(fmt ? fmt(v) : (step >= 1 ? QString::number(qRound(v)) : QString::number(v, 'f', 2)));
    };
    auto upd = [s, get, min, step, show]() {
        const QSignalBlocker b(s);
        s->setValue(qRound((get() - min) / step));
        show();
    };
    upd();
    connect(s, &QSlider::valueChanged, this, [this, s, set, min, step, show](int v) {
        if (m_filling) return;
        set(min + v * step);
        show();
        live();
        if (!s->isSliderDown()) scheduleCommit();
    });
    connect(s, &QSlider::sliderReleased, this, &CoverStudio::commit);
    if (m_binds) m_binds->append(upd);
    return row;
}

QWidget* CoverStudio::sliderL(const QString& label, const QString& id, qreal Layer::* m, double min, double max, double step, Fmt fmt)
{
    return slider(label, min, max, step,
                  [this, id, m]() { const Layer* l = layer(id); return l ? double(l->*m) : 0.0; },
                  [this, id, m](double v) { if (Layer* l = layer(id)) l->*m = v; }, fmt);
}

QWidget* CoverStudio::sliderLi(const QString& label, const QString& id, int Layer::* m, double min, double max, Fmt fmt)
{
    return slider(label, min, max, 1,
                  [this, id, m]() { const Layer* l = layer(id); return l ? double(l->*m) : 0.0; },
                  [this, id, m](double v) { if (Layer* l = layer(id)) l->*m = qRound(v); }, fmt);
}

QWidget* CoverStudio::pills(const QList<QPair<QString, QString>>& opts, std::function<QString()> get, std::function<void(const QString&)> set)
{
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 2, 0, 2);
    h->setSpacing(6);
    const Palette pal = Palette::current();
    QVector<QToolButton*> btns;
    for (const auto& o : opts) {
        auto* b = new QToolButton(row);
        b->setObjectName(QStringLiteral("csPill"));
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        const QString label = o.second;
        if (label.startsWith(QLatin1Char('@'))) {
            static const QHash<QString, const char*> icons = {
                { QStringLiteral("@alL"), kIco_alL }, { QStringLiteral("@alC"), kIco_alC }, { QStringLiteral("@alR"), kIco_alR },
                { QStringLiteral("@horiz"), kIco_horiz }, { QStringLiteral("@vert"), kIco_vert },
            };
            const QString name = label.section(QLatin1Char('|'), 0, 0);
            const QString text = label.section(QLatin1Char('|'), 1);
            b->setIcon(svgIco(icons.value(name, kIco_alC), pal.ink, 15));
            if (!text.isEmpty()) { b->setText(text); b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); }
        } else {
            b->setText(label);
        }
        const QString v = o.first;
        connect(b, &QToolButton::clicked, this, [this, set, v]() {
            set(v);
            change();
            scheduleRebuild();
        });
        btns << b;
        h->addWidget(b);
    }
    h->addStretch(1);
    QVector<QString> vals;
    for (const auto& o : opts) vals << o.first;
    auto upd = [btns, vals, get]() {
        const QString cur = get();
        for (int i = 0; i < btns.size(); ++i) btns.at(i)->setChecked(vals.at(i) == cur);
    };
    upd();
    if (m_binds) m_binds->append(upd);
    return row;
}

void CoverStudio::pickColor(QWidget* anchor, std::function<QColor()> get, std::function<void(const QColor&)> set, const QString& title)
{
    commit();   // o que já estava mexido vira passo antes da prévia da cor
    ColorPopover::Options opt;
    opt.title = title;
    opt.alpha = true;
    opt.suggested = QuickCover::photoPalette(m_spec);
    opt.suggestedTitle = tr("Cores da foto");
    const QColor orig = get();
    auto* pop = new ColorPopover(ColorPick::Choice{ orig, QString() }, opt, this);
    connect(pop, &ColorPopover::previewed, this, [this, set](const ColorPick::Choice& c) {
        if (c.color.isValid()) { set(c.color); live(); }
    });
    connect(pop, &ColorPopover::finished, this, [this, set, orig](const ColorPick::Choice& c, ColorPopover::Result r) {
        if (r == ColorPopover::Accepted && c.color.isValid()) {
            set(c.color);
            change();
        } else {
            set(orig);
            live();
            m_dirty = false;
            syncUndo();
        }
        scheduleRebuild();
    });
    pop->popupAt(anchor->mapToGlobal(QPoint(0, anchor->height() + 4)));
}

QWidget* CoverStudio::colorButton(std::function<QColor()> get, std::function<void(const QColor&)> set, const QString& title)
{
    auto* b = new Swatch;
    b->setToolTip(title);
    b->setColor(get());
    connect(b, &QAbstractButton::clicked, this, [this, b, get, set, title]() { pickColor(b, get, set, title); });
    if (m_binds) m_binds->append([b, get]() { b->setColor(get()); });
    return b;
}

QWidget* CoverStudio::colorRow(const QString& label, std::function<QColor()> get, std::function<void(const QColor&)> set, const QString& title)
{
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 2, 0, 2);
    h->setSpacing(8);
    auto* lab = new QLabel(label, row);
    lab->setObjectName(QStringLiteral("csLbl"));
    lab->setFixedWidth(96);
    h->addWidget(lab);
    h->addWidget(colorButton(get, set, title));
    h->addStretch(1);
    return row;
}

QWidget* CoverStudio::colorL(const QString& label, const QString& id, QColor Layer::* m, const QString& title)
{
    return colorRow(label,
                    [this, id, m]() { const Layer* l = layer(id); return l ? l->*m : QColor(); },
                    [this, id, m](const QColor& c) { if (Layer* l = layer(id)) l->*m = c; }, title);
}

QWidget* CoverStudio::section(const QString& id, const QString& title, QWidget* content, bool closedByDefault)
{
    auto* box = new QWidget;
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 6);
    v->setSpacing(4);
    auto* hd = new SecHeader(title, box);
    const bool open = !(closedByDefault && !m_openSecs.contains(id)) && !m_closedSecs.contains(id);
    hd->setChecked(open);
    content->setParent(box);
    content->setVisible(open);
    v->addWidget(hd);
    v->addWidget(content);
    connect(hd, &QAbstractButton::toggled, this, [this, id, content](bool on) {
        content->setVisible(on);
        if (on) { m_openSecs.insert(id); m_closedSecs.remove(id); }
        else { m_closedSecs.insert(id); m_openSecs.remove(id); }
    });
    return box;
}

namespace {

// Fundo das prévias pequenas: um pedaço da foto, escurecido.
QImage previewBackdrop(const QuickCover::Spec& s, const QSize& px, qreal fromY)
{
    QImage out(px, QImage::Format_ARGB32_Premultiplied);
    out.fill(QColor(QStringLiteral("#4a2f22")));
    const QImage ph = QuickCover::photo(s, QSize(px.width(), px.width() * 3 / 2));
    QPainter p(&out);
    if (!ph.isNull()) p.drawImage(QPointF(0, -ph.height() * fromY), ph);
    else p.fillRect(out.rect(), s.bg);
    p.fillRect(out.rect(), QColor(0, 0, 0, 80));
    return out;
}

} // namespace

QWidget* CoverStudio::finishTiles(const QString& id)
{
    auto* w = new QWidget;
    auto* g = new QGridLayout(w);
    g->setContentsMargins(0, 2, 0, 2);
    g->setSpacing(6);
    const Layer* lp = layer(id);
    if (!lp) return w;
    const Layer base = *lp;
    const QList<QuickCover::Choice> fins = QuickCover::finishes();
    const QSize tile(64, 35);
    const qreal dpr = 2.0;
    const QSize px(qRound(tile.width() * dpr), qRound(tile.height() * dpr));
    const QImage back = previewBackdrop(m_spec, px, 0.42);
    QVector<QToolButton*> btns;
    for (int i = 0; i < fins.size(); ++i) {
        auto* b = new QToolButton(w);
        b->setObjectName(QStringLiteral("csTile"));
        b->setText(fins.at(i).label);
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIconSize(tile);
        b->setCheckable(true);
        b->setChecked(base.bevel == fins.at(i).key);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumWidth(66);
        const QString key = fins.at(i).key;
        connect(b, &QToolButton::clicked, this, [this, id, key]() {
            if (Layer* l = layer(id)) l->bevel = key;
            change();
            scheduleRebuild();
        });
        g->addWidget(b, i / 4, i % 4);
        btns << b;
    }
    lazyIcons(w, btns, [base, fins, back, px, dpr](int i) {
        QImage img = back;
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(px.width() / 140.0, px.width() / 140.0);
        p.scale(0.6, 0.6);
        Layer d = base;
        d.bevel = fins.at(i).key;
        d.bevelStrength = qMax(4, base.bevelStrength);
        d.angle = 0;
        d.glowSize = 0;
        d.shadowBlur = d.shadowX = d.shadowY = 0;
        if (d.isShape()) {
            if (d.shape == QLatin1String("line")) d.shape = QStringLiteral("rect");
            d.x = 0.162; d.y = 0.0586; d.width = 0.12; d.height = 0.04;
        } else if (d.isRing()) {
            // um anel inteiro sumiria aqui: aparece o arco de cima, de perto
            d.x = 0.162; d.y = 0.19; d.width = 0.46; d.ringFade = 0; d.opacity = 1;
            d.ringWeight = qMax(1.3, base.ringWeight);
        } else if (d.isImage()) {
            d.x = 0.162; d.y = 0.0586; d.width = 0.12;
        } else {
            if (!d.isSymbol()) { d.role = QStringLiteral("extra"); d.text = QStringLiteral("Aa"); }
            d.x = 0.162; d.y = 0.045; d.fontSize = 66; d.curve = 0; d.vertical = false;
            d.letterSpacing = 0; d.upper = false; d.strokeWidth = 0; d.maxWidth = 0.9;
        }
        QuickCover::paintLayer(p, d, QString(), QString());
        p.end();
        QPixmap pm = QPixmap::fromImage(img);
        pm.setDevicePixelRatio(dpr);
        return QIcon(pm);
    });
    return w;
}

// ── gaveta ──────────────────────────────────────────────────────────────────

void CoverStudio::setRail(const QString& key)
{
    m_rail = key;
    for (QAbstractButton* b : m_railGroup->buttons())
        b->setChecked(b->property("rail").toString() == key);
    rebuildDrawer();
}

void CoverStudio::rebuildDrawer()
{
    static QString lastRail;
    const int scroll = (lastRail == m_rail && m_drawerScroll->verticalScrollBar()) ? m_drawerScroll->verticalScrollBar()->value() : 0;
    lastRail = m_rail;
    m_drawerBinds.clear();
    m_binds = &m_drawerBinds;
    QWidget* content = nullptr;
    QString cap;
    if (m_rail == QLatin1String("modelos")) { cap = tr("Modelos"); content = drawerModelos(); }
    else if (m_rail == QLatin1String("titulos")) { cap = tr("Estilos de título"); content = drawerTitulos(); }
    else if (m_rail == QLatin1String("fotos")) { cap = tr("Fotos"); content = drawerFotos(); }
    else if (m_rail == QLatin1String("texto")) { cap = tr("Texto"); content = drawerTexto(); }
    else if (m_rail == QLatin1String("simbolo")) { cap = tr("Símbolos"); content = drawerSimbolo(); }
    else if (m_rail == QLatin1String("forma")) { cap = tr("Formas"); content = drawerForma(); }
    else if (m_rail == QLatin1String("anel")) { cap = tr("Anéis"); content = drawerAnel(); }
    else if (m_rail == QLatin1String("imagem")) { cap = tr("Imagem"); content = drawerImagem(); }
    else if (m_rail == QLatin1String("ajustes")) { cap = tr("Ajustes do fundo"); content = drawerAjustes(); }
    else { cap = tr("Camadas"); content = drawerCamadas(); }
    m_binds = nullptr;
    m_drawerCap->setText(cap);
    auto* inner = new QWidget;
    inner->setObjectName(QStringLiteral("csInner"));
    auto* v = new QVBoxLayout(inner);
    v->setContentsMargins(18, 2, 14, 18);
    v->setSpacing(10);
    v->addWidget(content);
    v->addStretch(1);
    QWidget* old = m_drawerScroll->takeWidget();
    if (old) old->deleteLater();
    m_drawerScroll->setWidget(inner);
    QTimer::singleShot(0, this, [this, scroll]() { m_drawerScroll->verticalScrollBar()->setValue(scroll); });
}

QWidget* CoverStudio::drawerModelos()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addWidget(hint(tr("Cada modelo troca fonte, posição e efeitos do título e do autor, na sua foto. O texto e o que você adicionou ficam.")));
    auto* grid = new QWidget(w);
    auto* g = new QGridLayout(grid);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(10);
    const QSize th(118, 177);
    QVector<QToolButton*> btns;
    for (int i = 0; i < QuickCover::templateCount(); ++i) {
        auto* b = new QToolButton(grid);
        b->setObjectName(QStringLiteral("csTile"));
        b->setText(QuickCover::templateName(i));
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIconSize(th);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, [this, i]() {
            m_spec = QuickCover::applyTemplate(m_spec, i);
            if (!m_sel.isEmpty() && m_spec.indexOf(m_sel) < 0) m_sel.clear();
            m_stage->setSelected(m_sel);
            change();
            scheduleRebuild();
            toast(tr("Modelo %1 aplicado · Ctrl+Z desfaz").arg(QuickCover::templateName(i)));
        });
        g->addWidget(b, i / 2, i % 2);
        btns << b;
    }
    v->addWidget(grid);
    const QuickCover::Spec spec = m_spec;
    const QString title = m_title, author = m_author;
    const qreal dpr = devicePixelRatioF();
    lazyIcons(w, btns, [spec, title, author, th, dpr](int i) {
        QImage img = QuickCover::render(QuickCover::applyTemplate(spec, i), QSize(qRound(th.width() * dpr), qRound(th.height() * dpr)),
                                        true, title, author);
        QPixmap pm = QPixmap::fromImage(img);
        pm.setDevicePixelRatio(dpr);
        return QIcon(pm);
    });
    return w;
}

QWidget* CoverStudio::drawerTitulos()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    const Layer* tgt = cur();
    if (!tgt || !tgt->isText() || tgt->isSymbol()) {
        tgt = nullptr;
        for (const Layer& l : std::as_const(m_spec.layers))
            if (l.role == QLatin1String("title")) { tgt = &l; break; }
    }
    if (!tgt) {
        v->addWidget(hint(tr("Escolha um texto na capa pra trocar o estilo dele.")));
        return w;
    }
    const QString tgtId = tgt->id;
    v->addWidget(hint(tgt->role == QLatin1String("title")
        ? tr("Um clique troca fonte, cor e efeitos do <b>título</b>. O texto e o lugar ficam.")
        : tr("Um clique troca fonte, cor e efeitos do <b>texto escolhido</b>. O texto e o lugar ficam.")));
    const QSize tile(270, 76);
    QVector<QToolButton*> btns;
    for (int i = 0; i < QuickCover::styleCount(); ++i) {
        auto* b = new QToolButton(w);
        b->setObjectName(QStringLiteral("csThumb"));
        b->setIconSize(tile);
        b->setFixedSize(tile + QSize(4, 4));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(QuickCover::styleName(i));
        connect(b, &QToolButton::clicked, this, [this, tgtId, i]() {
            Layer* l = layer(tgtId);
            if (!l) return;
            QuickCover::applyStyle(*l, i);
            m_sel = tgtId;
            m_stage->setSelected(m_sel);
            change();
            scheduleRebuild();
            toast(tr("%1 · Ctrl+Z desfaz").arg(QuickCover::styleName(i)));
        });
        v->addWidget(b);
        btns << b;
    }
    const QString shown = QuickCover::flatLine(QuickCover::layerText(*tgt, m_title, m_author));
    const QImage back = [&]() {
        QImage img(QSize(600, 168), QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(QStringLiteral("#2a1d18")));
        const QImage ph = QuickCover::photo(m_spec, QSize(600, 900));
        QPainter p(&img);
        if (!ph.isNull()) p.drawImage(QPointF(0, -900 * 0.55), ph);
        p.fillRect(img.rect(), QColor(0, 0, 0, 115));
        return img;
    }();
    lazyIcons(w, btns, [back, shown, tile](int i) {
        QImage img = back;
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.save();
        Layer d;
        d.kind = QStringLiteral("text");
        d.role = QStringLiteral("extra");
        QuickCover::applyStyle(d, i);
        d.text = shown.isEmpty() ? QStringLiteral("Aa") : shown;
        d.x = 0.5; d.y = 0.5; d.maxWidth = 0.95; d.fontSize = 76;
        d.curve = qMin(d.curve, 12); d.angle = 0; d.align = QStringLiteral("center"); d.vertical = false;
        p.scale(600.0 / kW, 600.0 / kW);
        p.translate(0, -kH / 2 + 168.0 * kW / 600.0 / 2 - 38);
        QuickCover::paintLayer(p, d, QString(), QString());
        p.restore();
        QFont f = uiFont(22, QFont::DemiBold);
        p.setFont(f);
        p.setPen(QColor(0, 0, 0, 160));
        p.drawText(QPointF(19, 161), QuickCover::styleName(i));
        p.setPen(QColor(255, 255, 255, 220));
        p.drawText(QPointF(18, 160), QuickCover::styleName(i));
        p.end();
        QPixmap pm = QPixmap::fromImage(img);
        pm.setDevicePixelRatio(600.0 / tile.width());
        return QIcon(pm);
    });
    return w;
}

QWidget* CoverStudio::drawerFotos()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    const Palette pal = Palette::current();
    auto* row = new QWidget(w);
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(8);
    auto* pc = new QToolButton(row);
    pc->setObjectName(QStringLiteral("csGhost"));
    pc->setText(tr("Do computador"));
    pc->setIcon(svgIco(kIco_folder, pal.ink, 15));
    pc->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    pc->setFixedHeight(30);
    pc->setCursor(Qt::PointingHandCursor);
    pc->setFocusPolicy(Qt::NoFocus);
    connect(pc, &QToolButton::clicked, this, &CoverStudio::pickPhoto);
    h->addWidget(pc);
    h->addStretch(1);
    auto* lbl = new QLabel(tr("Sem foto:"), row);
    lbl->setObjectName(QStringLiteral("csLbl"));
    lbl->setToolTip(tr("Capa só com uma cor de fundo"));
    h->addWidget(lbl);
    h->addWidget(colorButton([this]() { return m_spec.bg; },
                             [this](const QColor& c) { m_spec.image.clear(); m_spec.bg = c; }, tr("Cor de fundo")));
    v->addWidget(row);
    const QStringList names = QuickCover::imageNames();
    v->addWidget(hint(names.isEmpty() ? tr("As fotos dos temas não foram encontradas.")
                                      : tr("%1 fotos dos temas, livres de direitos").arg(names.size())));
    auto* grid = new QWidget(w);
    auto* g = new QGridLayout(grid);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(6);
    const QSize th(82, 123);
    QVector<QToolButton*> btns;
    for (int i = 0; i < names.size(); ++i) {
        auto* b = new QToolButton(grid);
        b->setObjectName(QStringLiteral("csThumb"));
        b->setIconSize(th);
        b->setFixedSize(th + QSize(6, 6));
        b->setCheckable(true);
        b->setChecked(m_spec.image == names.at(i));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        const QString name = names.at(i);
        connect(b, &QToolButton::clicked, this, [this, name]() {
            m_spec.image = name;
            m_spec.focusX = m_spec.focusY = 0.5;
            m_spec.zoom = 1;
            change();
            scheduleRebuild();
        });
        g->addWidget(b, i / 3, i % 3);
        btns << b;
    }
    v->addWidget(grid);
    if (m_binds) m_binds->append([this, btns, names]() {
        for (int i = 0; i < btns.size(); ++i) btns.at(i)->setChecked(m_spec.image == names.at(i));
    });
    const qreal dpr = devicePixelRatioF();
    lazyIcons(w, btns, [names, th, dpr](int i) {
        QPixmap pm = QuickCover::thumbnail(names.at(i), (QSizeF(th) * dpr).toSize());
        pm.setDevicePixelRatio(dpr);
        return QIcon(pm);
    }, 3);
    return w;
}

QWidget* CoverStudio::drawerTexto()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    v->addWidget(hint(tr("Clique pra pôr um texto na capa. Depois é só arrastar, escrever e escolher o estilo.")));
    struct Preset { QString label; QString text; QString family; qreal size; bool italic; bool upper; qreal spacing; qreal maxWidth; };
    const QVector<Preset> presets = {
        { tr("Texto"), tr("Texto"), QStringLiteral("Playfair Display"), 56, false, false, 0, 0.82 },
        { tr("Subtítulo"), tr("Um romance"), QStringLiteral("Cormorant Garamond"), 40, true, false, 0, 0.82 },
        { tr("Frase de capa"), tr("Uma frase que prende o leitor"), QStringLiteral("EB Garamond"), 30, true, false, 0, 0.7 },
        { tr("Série ou volume"), tr("Livro um"), QStringLiteral("Cinzel"), 26, false, true, 8, 0.82 },
    };
    for (const Preset& pr : presets) {
        auto* b = new QToolButton(w);
        b->setObjectName(QStringLiteral("csPreset"));
        b->setText(pr.label);
        QFont f(pr.family);
        f.setPixelSize(20);
        f.setItalic(pr.italic);
        if (pr.upper) { f.setCapitalization(QFont::AllUppercase); f.setLetterSpacing(QFont::AbsoluteSpacing, 2); }
        b->setFont(f);
        b->setMinimumHeight(48);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, [this, pr]() {
            Layer l = QuickCover::textLayer(m_spec);
            l.text = pr.text;
            l.family = pr.family;
            l.fontSize = pr.size;
            l.italic = pr.italic;
            l.upper = pr.upper;
            l.letterSpacing = pr.spacing;
            l.maxWidth = pr.maxWidth;
            l.y = 0.3;
            addLayer(l);
            m_fsec = QStringLiteral("t-txt");
        });
        v->addWidget(b);
    }
    return w;
}

QWidget* CoverStudio::drawerSimbolo()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addWidget(hint(tr("Clique num símbolo pra pôr na capa. Ele ganha cor e acabamento como um texto.")));
    auto* grid = new QWidget(w);
    auto* g = new QGridLayout(grid);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(4);
    QStringList glyphs;
    {
        const QString all = QuickCover::symbolGlyphs();
        QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, all);
        int prev = 0;
        while (f.toNextBoundary() != -1) { glyphs << all.mid(prev, f.position() - prev); prev = f.position(); }
    }
    QFont sf;
    sf.setFamilies(QuickCover::symbolFamilies());
    sf.setPixelSize(19);
    for (int i = 0; i < glyphs.size(); ++i) {
        auto* b = new QToolButton(grid);
        b->setObjectName(QStringLiteral("csSym"));
        b->setText(glyphs.at(i));
        b->setFont(sf);
        b->setFixedSize(34, 34);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        const QString gph = glyphs.at(i);
        connect(b, &QToolButton::clicked, this, [this, gph]() { addLayer(QuickCover::symbolLayer(m_spec, gph)); });
        g->addWidget(b, i / 7, i % 7);
    }
    v->addWidget(grid);
    return w;
}

QWidget* CoverStudio::drawerForma()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addWidget(hint(tr("Clique numa forma pra pôr na capa: faixa, moldura, selo, fio. Ela ganha cor, contorno e acabamento.")));
    auto* grid = new QWidget(w);
    auto* g = new QGridLayout(grid);
    g->setContentsMargins(0, 0, 0, 0);
    g->setSpacing(8);
    const QList<QuickCover::Choice> list = QuickCover::shapes();
    const Palette pal = Palette::current();
    const QColor fill = pal.ink;
    for (int i = 0; i < list.size(); ++i) {
        auto* b = new QToolButton(grid);
        b->setObjectName(QStringLiteral("csTile"));
        b->setText(list.at(i).label);
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIconSize(QSize(72, 44));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        const QString key = list.at(i).key;
        QPixmap pm(QSize(144, 88));
        pm.fill(Qt::transparent);
        {
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            p.scale(144.0 / 96 * 0.5, 144.0 / 96 * 0.5);
            Layer d = QuickCover::shapeLayer(m_spec, key);
            const bool line = key == QLatin1String("line");
            d.x = 0.133; d.y = 0.0556; d.width = 0.1; d.height = line ? 0.004 : 0.045;
            d.color = fill;
            d.strokeWidth = line ? 8 : 0;
            QuickCover::paintLayer(p, d, QString(), QString());
        }
        pm.setDevicePixelRatio(2.0);
        b->setIcon(QIcon(pm));
        connect(b, &QToolButton::clicked, this, [this, key]() { addLayer(QuickCover::shapeLayer(m_spec, key)); });
        g->addWidget(b, i / 3, i % 3);
    }
    v->addWidget(grid);
    return w;
}

QString CoverStudio::ringTarget() const
{
    const Layer* l = m_sel.isEmpty() ? nullptr : m_spec.find(m_sel);
    if (l && l->isRing()) return l->locked ? QString() : l->id;
    for (int i = m_spec.layers.size() - 1; i >= 0; --i)
        if (m_spec.layers.at(i).isRing() && !m_spec.layers.at(i).locked && !m_spec.layers.at(i).hidden) return m_spec.layers.at(i).id;
    return QString();
}

void CoverStudio::setRingColor(const QString& id, const QColor& c)
{
    Layer* x = layer(id);
    if (!x) return;
    // ouro, prata e cobre têm a cor deles: escolher uma cor vira "Metal na cor".
    // O brilho acompanha.
    x->color = c;
    if (x->glowSize > 0) x->glowColor = c;
    if (isMetal(x->bevel)) x->bevel = QStringLiteral("custom");
}

QWidget* CoverStudio::drawerAnel()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    v->addWidget(hint(tr("O anel entra atrás do título. Com um na capa, clicar em outro troca o desenho.")));

    auto put = [this](const QString& key) {
        Layer n = QuickCover::ringLayer(m_spec, key);
        // chega em volta do título ou logo acima (ou abaixo) dele, em vez de
        // passar por cima das letras
        for (const Layer& t : std::as_const(m_spec.layers)) {
            if (t.role != QLatin1String("title") || t.hidden || QuickCover::layerText(t, m_title, m_author).trimmed().isEmpty()) continue;
            const QRectF b = QuickCover::layerBox(t, m_title, m_author);
            const qreal c = b.center().y() / kH, top = b.top() / kH, low = b.bottom() / kH, rad = n.width * kW / 2 / kH;
            if (c > 0.56) n.y = qMin(n.y, qMax(rad - 0.01, top + 0.012 - rad));
            else if (c < 0.24) n.y = qMax(n.y, qMin(1.01 - rad, low - 0.012 + rad));
            else n.y = c;
            break;
        }
        // logo abaixo do primeiro texto: é fundo
        int at = 0;
        while (at < m_spec.layers.size() && !(m_spec.layers.at(at).isText() && !m_spec.layers.at(at).isSymbol())) ++at;
        m_spec.layers.insert(at, n);
        select(n.id);
        change();
        toast(tr("%1 na capa").arg(layerName(n)));
    };
    const Palette pal = Palette::current();
    auto* more = new QToolButton(w);
    more->setObjectName(QStringLiteral("csGhost"));
    more->setText(tr("Somar mais um anel"));
    more->setFixedHeight(34);
    more->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    more->setCursor(Qt::PointingHandCursor);
    more->setFocusPolicy(Qt::NoFocus);
    connect(more, &QToolButton::clicked, this, [this, put]() {
        const Layer* t = m_spec.find(ringTarget());
        put(t && t->ring == QLatin1String("fios") ? QStringLiteral("pontos") : QStringLiteral("fios"));
    });
    v->addWidget(more);

    QVector<QToolButton*> btns;
    QStringList keys;
    for (const CoverRings::Group& gr : CoverRings::groups()) {
        auto* grid = new QWidget;
        auto* g = new QGridLayout(grid);
        g->setContentsMargins(0, 0, 0, 0);
        g->setSpacing(8);
        for (int i = 0; i < gr.keys.size(); ++i) {
            const QString key = QLatin1String(gr.keys.at(i));
            auto* b = new QToolButton(grid);
            b->setObjectName(QStringLiteral("csTile"));
            b->setText(CoverRings::name(key));
            b->setToolTip(CoverRings::name(key));
            b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            b->setIconSize(QSize(70, 70));
            b->setFixedWidth(88);
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QToolButton::clicked, this, [this, key, put]() {
                const QString id = ringTarget();
                if (id.isEmpty()) { put(key); return; }
                if (Layer* l = layer(id)) QuickCover::setRing(*l, key);
                if (m_sel != id) select(id);
                change();
                m_rebuildTimer->start();   // a barra mostra a quantidade do anel novo
            });
            g->addWidget(b, i / 3, i % 3);
            btns << b;
            keys << key;
        }
        g->setColumnStretch(3, 1);
        v->addWidget(section(QStringLiteral("anel-") + QLatin1String(gr.title), CoverRings::groupTitle(gr), grid, false));
    }
    auto sync = [this, btns, keys, more]() {
        const Layer* t = m_spec.find(ringTarget());
        for (int i = 0; i < btns.size(); ++i) btns.at(i)->setChecked(t && t->ring == keys.at(i));
        more->setVisible(t != nullptr);
    };
    sync();
    if (m_binds) m_binds->append(sync);
    // as miniaturas ficam guardadas: a gaveta reabre pronta
    const QColor ink = pal.ink;
    lazyIcons(w, btns, [keys, ink](int i) {
        static QHash<QString, QIcon> cache;
        const QString id = keys.at(i) + ink.name();
        if (const auto it = cache.constFind(id); it != cache.constEnd()) return it.value();
        QImage img(140, 140, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        {
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing);
            Layer d;
            d.kind = QStringLiteral("ring");
            d.ring = keys.at(i);
            const CoverRings::Ring* r = CoverRings::find(d.ring);
            d.ringCount = r ? r->count : 12;
            d.ringWeight = d.ring == QLatin1String("pincel") ? 1.2 : 1.8;
            d.width = 0.8;
            d.color = ink;
            // anel com asa, raio ou galho passa do círculo: enquadra o desenho inteiro
            const QRectF b = CoverRings::art(d.ring, kW * d.width / 2, d.ringWeight, d.ringCount).bounds;
            const qreal side = qMin(qMax(b.width(), b.height()), kW * 0.98);
            const QPointF c = b.center();
            p.scale(140.0 / side, 140.0 / side);
            p.translate(side / 2 - kW * d.x - c.x(), side / 2 - kH * d.y - c.y());
            QuickCover::paintLayer(p, d, QString(), QString());
        }
        QPixmap pm = QPixmap::fromImage(img);
        pm.setDevicePixelRatio(2.0);
        return *cache.insert(id, QIcon(pm));
    }, 2);
    return w;
}

QWidget* CoverStudio::drawerImagem()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(12);
    v->addWidget(hint(tr("Um PNG com fundo transparente fica por cima da foto: brasão, assinatura, ilustração, o selo de uma editora.")));
    const Palette pal = Palette::current();
    auto* b = new QToolButton(w);
    b->setObjectName(QStringLiteral("csGhost"));
    b->setText(tr("Escolher imagem do computador"));
    b->setIcon(svgIco(kIco_folder, pal.ink, 16));
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setFixedHeight(36);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    connect(b, &QToolButton::clicked, this, &CoverStudio::pickImageLayer);
    v->addWidget(b);
    int count = 0;
    for (const Layer& l : std::as_const(m_spec.layers)) if (l.isImage()) ++count;
    if (count) v->addWidget(hint(tr("Na capa: %n imagem(ns). Escolha uma na capa ou nas Camadas pra mexer.", nullptr, count)));
    return w;
}

QWidget* CoverStudio::drawerAjustes()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    QuickCover::Spec& S = m_spec;
    const bool hasPhoto = !S.image.isEmpty();

    auto box = [](std::initializer_list<QWidget*> ws) {
        auto* b = new QWidget;
        auto* l = new QVBoxLayout(b);
        l->setContentsMargins(0, 2, 0, 8);
        l->setSpacing(4);
        for (QWidget* x : ws) l->addWidget(x);
        return b;
    };
    auto pct = [](double v) { return QStringLiteral("%1%").arg(qRound(v * 100)); };

    if (hasPhoto) {
        v->addWidget(section(QStringLiteral("foto"), tr("Foto"), box({
            slider(tr("Zoom"), 1, 3, 0.01, [&S]() { return S.zoom; }, [&S](double x) { S.zoom = x; }, pct),
            slider(tr("Foco ↔"), 0, 1, 0.01, [&S]() { return S.focusX; }, [&S](double x) { S.focusX = x; }, [](double x) { return QString::number(qRound(x * 100)); }),
            slider(tr("Foco ↕"), 0, 1, 0.01, [&S]() { return S.focusY; }, [&S](double x) { S.focusY = x; }, [](double x) { return QString::number(qRound(x * 100)); }),
        }), false));

        // filtros: miniaturas da própria foto
        auto* tiles = new QWidget;
        auto* g = new QGridLayout(tiles);
        g->setContentsMargins(0, 0, 0, 4);
        g->setSpacing(6);
        const QList<QuickCover::Choice> fl = QuickCover::filters();
        QuickCover::Spec plain = S;
        plain.filter = QStringLiteral("none");
        plain.brightness = plain.contrast = plain.saturation = 100;
        plain.temperature = 0;
        const QImage base = QuickCover::photo(plain, QSize(128, 192)).copy(0, 50, 128, 80);
        QVector<QToolButton*> btns;
        for (int i = 0; i < fl.size(); ++i) {
            auto* b = new QToolButton(tiles);
            b->setObjectName(QStringLiteral("csTile"));
            b->setText(QString(fl.at(i).label).replace(QLatin1Char('&'), QLatin1String("&&")));   // "P&B" não é atalho
            b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            b->setIconSize(QSize(58, 36));
            b->setCheckable(true);
            b->setChecked(S.filter == fl.at(i).key);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            const QString key = fl.at(i).key;
            connect(b, &QToolButton::clicked, this, [this, key]() { m_spec.filter = key; change(); scheduleRebuild(); });
            g->addWidget(b, i / 4, i % 4);
            btns << b;
        }
        lazyIcons(tiles, btns, [fl, base](int i) {
            QPixmap pm = QPixmap::fromImage(QuickCover::filtered(base, fl.at(i).key));
            pm.setDevicePixelRatio(128.0 / 58.0);
            return QIcon(pm);
        }, 4);
        v->addWidget(section(QStringLiteral("filtro"), tr("Filtro"), box({
            tiles,
            slider(tr("Brilho"), 40, 160, 1, [&S]() { return S.brightness; }, [&S](double x) { S.brightness = qRound(x); }),
            slider(tr("Contraste"), 40, 180, 1, [&S]() { return S.contrast; }, [&S](double x) { S.contrast = qRound(x); }),
            slider(tr("Saturação"), 0, 200, 1, [&S]() { return S.saturation; }, [&S](double x) { S.saturation = qRound(x); }),
            slider(tr("Temperatura"), -100, 100, 1, [&S]() { return S.temperature; }, [&S](double x) { S.temperature = qRound(x); }),
        }), true));
    } else {
        v->addWidget(hint(tr("Zoom, foco e filtros aparecem quando a capa tem foto (gaveta Fotos).")));
    }

    auto fadeGet = [&S]() { return QString::number(S.fadeType); };
    auto fadeSet = [&S](const QString& x) { S.fadeType = x.toInt(); };
    v->addWidget(section(QStringLiteral("degrade"), tr("Degradê"), box({
        pills({ { QStringLiteral("0"), tr("Nenhum") }, { QStringLiteral("1"), tr("Embaixo") },
                { QStringLiteral("2"), tr("Em cima") }, { QStringLiteral("3"), tr("Os dois") } }, fadeGet, fadeSet),
        pills({ { QStringLiteral("4"), tr("Vinheta") } }, fadeGet, fadeSet),
        colorRow(tr("Cor"), [&S]() { return S.fadeColor; }, [&S](const QColor& c) { S.fadeColor = c; }, tr("Cor do degradê")),
        slider(tr("Força"), 0, 100, 1, [&S]() { return S.fadeOpacity; }, [&S](double x) { S.fadeOpacity = qRound(x); }),
        slider(tr("Tamanho"), 5, 100, 1, [&S]() { return S.fadeSize; }, [&S](double x) { S.fadeSize = qRound(x); }),
    }), true));
    v->addWidget(section(QStringLiteral("grao"), tr("Grão"), box({
        slider(tr("Quanto"), 0, 100, 1, [&S]() { return S.grain; }, [&S](double x) { S.grain = qRound(x); }),
        slider(tr("Tamanho"), 1, 12, 1, [&S]() { return S.grainSize; }, [&S](double x) { S.grainSize = qRound(x); }),
    }), true));
    v->addWidget(section(QStringLiteral("borda"), tr("Moldura"), box({
        pills({ { QStringLiteral("0"), tr("Sem moldura") }, { QStringLiteral("1"), tr("Com moldura") } },
              [&S]() { return S.border ? QStringLiteral("1") : QStringLiteral("0"); },
              [&S](const QString& x) { S.border = x == QLatin1String("1"); }),
        colorRow(tr("Cor"), [&S]() { return S.borderColor; }, [&S](const QColor& c) { S.borderColor = c; }, tr("Cor da moldura")),
        slider(tr("Espessura"), 1, 30, 1, [&S]() { return S.borderWidth; }, [&S](double x) { S.borderWidth = x; }),
        slider(tr("Margem"), 0, 80, 1, [&S]() { return S.borderInset; }, [&S](double x) { S.borderInset = x; }),
    }), true));
    return w;
}

QWidget* CoverStudio::drawerCamadas()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    v->addWidget(hint(tr("De cima pra baixo, como na capa. Arraste pra mudar a ordem; duplo clique renomeia.")));
    auto* list = new LayerList(w);
    QVector<LayerList::Row> rows;
    const Palette pal = Palette::current();
    for (int i = m_spec.layers.size() - 1; i >= 0; --i) {
        const Layer& l = m_spec.layers.at(i);
        LayerList::Row r;
        r.id = l.id;
        r.name = layerName(l);
        r.hidden = l.hidden;
        r.locked = l.locked;
        QPixmap pm(QSize(56, 56));
        pm.fill(Qt::transparent);
        {
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            if (l.isText()) {
                QFont f;
                if (l.isSymbol()) { f.setFamilies(QuickCover::symbolFamilies()); f.setPixelSize(32); }
                else { f.setFamily(l.family); f.setPixelSize(26); f.setBold(true); }
                p.setFont(f);
                QColor c = l.color.alpha() < 60 ? l.strokeColor : l.color;
                if (isMetal(l.bevel)) c = l.bevel == QLatin1String("gold") ? QColor(QStringLiteral("#ffd700"))
                                      : l.bevel == QLatin1String("silver") ? QColor(QStringLiteral("#e0e0e0"))
                                      : l.bevel == QLatin1String("copper") ? QColor(QStringLiteral("#e8a462")) : c;
                c.setAlpha(255);
                p.setPen(c);
                p.drawText(QRect(0, 0, 56, 56), Qt::AlignCenter, l.isSymbol() ? l.text : QStringLiteral("Aa"));
            } else if (l.isShape()) {
                QColor c = l.color;
                c.setAlpha(255);
                p.setPen(l.hollow ? QPen(c, 4) : Qt::NoPen);
                p.setBrush(l.hollow ? Qt::NoBrush : QBrush(c));
                const QRectF r2(14, 14, 28, 28);
                if (l.shape == QLatin1String("circle")) p.drawEllipse(r2);
                else if (l.shape == QLatin1String("line")) { p.setPen(QPen(c, 5, Qt::SolidLine, Qt::RoundCap)); p.drawLine(QPointF(12, 28), QPointF(44, 28)); }
                else if (l.shape == QLatin1String("triangle")) p.drawPolygon(QPolygonF({ QPointF(28, 13), QPointF(43, 43), QPointF(13, 43) }));
                else if (l.shape == QLatin1String("diamond")) p.drawPolygon(QPolygonF({ QPointF(28, 11), QPointF(45, 28), QPointF(28, 45), QPointF(11, 28) }));
                else p.drawRoundedRect(r2, 3, 3);
            } else if (l.isRing()) {
                Layer d = l;
                d.x = d.y = 0.5; d.width = 0.7; d.opacity = 1; d.ringFade = 0; d.ringGap = false;
                d.glowSize = d.shadowBlur = d.shadowX = d.shadowY = 0;
                d.ringWeight = qMax(2.0, l.ringWeight);
                const qreal side = kW * d.width * 1.2;
                p.scale(56 / side, 56 / side);
                p.translate(side / 2 - kW / 2, side / 2 - kH / 2);
                QuickCover::paintLayer(p, d, QString(), QString());
            } else {
                const QPixmap src = CoverUtils::pixmapFromDataUrl(l.src);
                if (!src.isNull()) {
                    const QPixmap s = src.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    p.drawPixmap((56 - s.width()) / 2, (56 - s.height()) / 2, s);
                }
            }
        }
        pm.setDevicePixelRatio(2.0);
        r.thumb = pm;
        rows << r;
    }
    list->setRows(rows, m_sel);
    QPointer<LayerList> guard(list);
    m_layerListSelect = [guard](const QString& id) { if (guard) guard->setSelected(id); };
    list->onSelect = [this](const QString& id) { select(id); };
    list->onToggleHidden = [this](const QString& id) {
        if (Layer* l = layer(id)) l->hidden = !l->hidden;
        change();
        scheduleRebuild();
    };
    list->onToggleLock = [this](const QString& id) {
        if (Layer* l = layer(id)) l->locked = !l->locked;
        change();
        scheduleRebuild();
    };
    list->onMove = [this](const QString& id, int toFromTop) {
        const int from = m_spec.indexOf(id);
        if (from < 0) return;
        const Layer l = m_spec.layers.takeAt(from);
        const int to = qBound(0, int(m_spec.layers.size()) - toFromTop, int(m_spec.layers.size()));
        m_spec.layers.insert(to, l);
        change();
        scheduleRebuild();
    };
    list->onRename = [this](const QString& id, const QString& name) {
        if (Layer* l = layer(id)) l->name = name;
        change();
        scheduleRebuild();
    };
    v->addWidget(list);
    QStringList bg;
    bg << (m_spec.image.isEmpty() ? tr("cor") : tr("foto"));
    if (m_spec.fadeType) bg << tr("degradê");
    if (m_spec.grain) bg << tr("grão");
    if (m_spec.border) bg << tr("moldura");
    v->addWidget(hint(tr("Fundo: %1").arg(bg.join(QStringLiteral(" · ")))));
    auto* rowBtns = new QWidget(w);
    auto* rh = new QHBoxLayout(rowBtns);
    rh->setContentsMargins(0, 4, 0, 0);
    rh->setSpacing(6);
    auto mkb = [&](const char* ico, const QString& tip, const QString& what) {
        auto* b = new QToolButton(rowBtns);
        b->setObjectName(QStringLiteral("csGhost"));
        b->setIcon(svgIco(ico, pal.ink, 15));
        b->setToolTip(tip);
        b->setStyleSheet(QStringLiteral("padding: 0;"));   // só ícone: o padding do csGhost o esmagaria
        b->setFixedSize(34, 30);
        b->setEnabled(!m_sel.isEmpty());
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, [this, what]() { act(what); });
        if (m_binds) m_binds->append([this, b]() { b->setEnabled(!m_sel.isEmpty()); });
        rh->addWidget(b);
    };
    mkb(kIco_up, tr("Pra frente"), QStringLiteral("up"));
    mkb(kIco_down, tr("Pra trás"), QStringLiteral("down"));
    mkb(kIco_dup, tr("Duplicar (Ctrl+D)"), QStringLiteral("dup"));
    rh->addStretch(1);
    v->addWidget(rowBtns);
    return w;
}

// ── barra flutuante e painel ────────────────────────────────────────────────

void CoverStudio::rebuildBar()
{
    m_floatBinds.clear();
    if (m_float && m_floatScroll) m_floatScrollPos = m_floatScroll->verticalScrollBar()->value();
    if (m_bar) { m_bar->hide(); m_bar->deleteLater(); m_bar = nullptr; }
    if (m_float) { m_float->hide(); m_float->deleteLater(); m_float = nullptr; }
    m_floatScroll = nullptr;
    m_warn = nullptr;
    m_sizeNum = nullptr;
    m_fontBtn = nullptr;
    const Layer* lp = cur();
    if (!lp) { m_fsec.clear(); return; }
    m_binds = &m_floatBinds;
    const Layer l = *lp;
    const QString id = l.id;
    const QString kind = l.isText() ? (l.isSymbol() ? QStringLiteral("symbol") : QStringLiteral("text")) : l.kind;
    const Palette pal = Palette::current();

    m_bar = new QFrame(m_desk);
    m_bar->setObjectName(QStringLiteral("csBar"));
    auto* shadow = new QGraphicsDropShadowEffect(m_bar);
    shadow->setBlurRadius(28);
    shadow->setOffset(0, 10);
    shadow->setColor(QColor(0, 0, 0, 130));
    m_bar->setGraphicsEffect(shadow);
    auto* bv = new QVBoxLayout(m_bar);
    bv->setContentsMargins(4, 4, 4, 4);
    bv->setSpacing(4);
    auto* row = new QWidget(m_bar);
    auto* h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(2);
    bv->addWidget(row);
    auto btn = [&](const QString& text, const QString& tip = QString()) {
        auto* b = new QToolButton(row);
        b->setObjectName(QStringLiteral("csBarBtn"));
        b->setText(text);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        h->addWidget(b);
        return b;
    };
    auto sep = [&]() {
        auto* s = new QFrame(row);
        s->setObjectName(QStringLiteral("csSep"));
        s->setFixedSize(1, 20);
        h->addSpacing(3);
        h->addWidget(s);
        h->addSpacing(3);
    };

    if (kind == QLatin1String("text")) {
        auto* fb = btn(l.family, tr("Fonte"));
        QFont f(l.family);
        f.setPixelSize(14);
        fb->setFont(f);
        fb->setMaximumWidth(160);
        fb->setIcon(svgIco(kIco_chev, pal.dim, 12));
        fb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        fb->setLayoutDirection(Qt::RightToLeft);
        m_fontBtn = fb;
        connect(fb, &QToolButton::clicked, this, [this, fb, id]() { openFontMenu(fb, id); });
    }
    if (kind == QLatin1String("text") || kind == QLatin1String("symbol")) {
        auto* minus = btn(QStringLiteral("−"), tr("Menor"));
        m_sizeNum = new QLabel(QString::number(qRound(l.fontSize)), row);
        m_sizeNum->setObjectName(QStringLiteral("csNum"));
        m_sizeNum->setFixedWidth(32);
        m_sizeNum->setAlignment(Qt::AlignCenter);
        h->addWidget(m_sizeNum);
        auto* plus = btn(QStringLiteral("+"), tr("Maior"));
        auto resize = [this, id](bool up) {
            if (Layer* x = layer(id)) x->fontSize = qBound(8, qRound(x->fontSize * (up ? 1.1 : 1 / 1.1)), 400);
            change();
        };
        connect(minus, &QToolButton::clicked, this, [resize]() { resize(false); });
        connect(plus, &QToolButton::clicked, this, [resize]() { resize(true); });
    }
    if (!l.isImage()) {
        sep();
        h->addWidget(colorButton([this, id]() { const Layer* x = layer(id); return x ? x->color : QColor(); },
                                 [this, id](const QColor& c) {
                                     Layer* x = layer(id);
                                     if (x && x->isRing()) setRingColor(id, c);
                                     else if (x) x->color = c;
                                 }, tr("Cor")));
        h->addSpacing(4);
    }
    if (kind == QLatin1String("text")) {
        auto toggle = [&](const QString& label, const QString& tip, bool Layer::* m, bool boldFace, bool italicFace) {
            auto* b = btn(label, tip);
            b->setCheckable(true);
            QFont f = uiFont(13, boldFace ? QFont::Bold : QFont::Normal);
            f.setItalic(italicFace);
            if (italicFace) f.setFamily(serifFont(13).family());
            b->setFont(f);
            connect(b, &QToolButton::clicked, this, [this, id, m]() {
                if (Layer* x = layer(id)) x->*m = !(x->*m);
                change();
            });
            m_floatBinds.append([this, b, id, m]() { const Layer* x = layer(id); b->setChecked(x && x->*m); });
            b->setChecked(l.*m);
        };
        toggle(QStringLiteral("B"), tr("Negrito"), &Layer::bold, true, false);
        toggle(QStringLiteral("I"), tr("Itálico"), &Layer::italic, false, true);
        toggle(QStringLiteral("AA"), tr("Tudo maiúsculo"), &Layer::upper, false, false);
        auto* al = btn(QString(), tr("Alinhamento"));
        al->setIcon(svgIco(l.align == QLatin1String("left") ? kIco_alL : l.align == QLatin1String("right") ? kIco_alR : kIco_alC, pal.ink, 15));
        connect(al, &QToolButton::clicked, this, [this, id]() {
            if (Layer* x = layer(id))
                x->align = x->align == QLatin1String("left") ? QStringLiteral("center")
                         : x->align == QLatin1String("center") ? QStringLiteral("right") : QStringLiteral("left");
            change();
            m_rebuildTimer->start();
        });
    }
    sep();
    QList<QPair<QString, QString>> secs;
    if (kind == QLatin1String("text"))
        secs = { { QStringLiteral("t-txt"), tr("Texto") }, { QStringLiteral("t-fin"), tr("Acabamento") },
                 { QStringLiteral("t-form"), tr("Forma") }, { QStringLiteral("fx"), tr("Efeitos") } };
    else if (kind == QLatin1String("symbol"))
        secs = { { QStringLiteral("t-fin"), tr("Acabamento") }, { QStringLiteral("t-form"), tr("Girar") }, { QStringLiteral("fx"), tr("Efeitos") } };
    else if (kind == QLatin1String("shape"))
        secs = { { QStringLiteral("s-shp"), tr("Forma") }, { QStringLiteral("s-fin"), tr("Acabamento") },
                 { QStringLiteral("s-pos"), tr("Posição") }, { QStringLiteral("fx"), tr("Efeitos") } };
    else if (kind == QLatin1String("ring"))
        secs = { { QStringLiteral("r-ring"), tr("Anel") }, { QStringLiteral("r-fin"), tr("Acabamento") }, { QStringLiteral("fx"), tr("Efeitos") } };
    else
        secs = { { QStringLiteral("i-pos"), tr("Imagem") }, { QStringLiteral("fx"), tr("Efeitos") } };
    bool valid = false;
    QString secTitle;
    for (const auto& s : secs) {
        auto* b = btn(s.second);
        b->setCheckable(true);
        b->setChecked(m_fsec == s.first);
        if (m_fsec == s.first) { valid = true; secTitle = s.second; }
        const QString key = s.first;
        connect(b, &QToolButton::clicked, this, [this, key]() {
            m_fsec = m_fsec == key ? QString() : key;
            m_rebuildTimer->start();
        });
    }
    if (!valid) m_fsec.clear();
    sep();
    auto* dup = btn(QString(), tr("Duplicar (Ctrl+D)"));
    dup->setIcon(svgIco(kIco_dup, pal.ink, 15));
    connect(dup, &QToolButton::clicked, this, [this]() { act(QStringLiteral("dup")); });
    auto* del = btn(QString(), l.isProjectField() ? tr("Título e autor não saem; esconda nas Camadas") : tr("Apagar (Delete)"));
    del->setIcon(svgIco(kIco_trash, l.isProjectField() ? pal.dim : pal.ink, 15));
    del->setEnabled(!l.isProjectField());
    connect(del, &QToolButton::clicked, this, [this]() { act(QStringLiteral("del")); });

    m_warn = new QLabel(m_bar);
    m_warn->setObjectName(QStringLiteral("csWarn"));
    m_warn->setWordWrap(true);
    m_warn->setText(m_warnText);
    m_warn->setVisible(!m_warnText.isEmpty());
    bv->addWidget(m_warn);
    m_bar->adjustSize();
    m_warn->setMaximumWidth(qMax(260, row->sizeHint().width()));
    m_bar->show();
    m_bar->raise();

    if (!m_fsec.isEmpty()) {
        m_float = new QFrame(m_desk);
        m_float->setObjectName(QStringLiteral("csFloat"));
        auto* fs = new QGraphicsDropShadowEffect(m_float);
        fs->setBlurRadius(40);
        fs->setOffset(0, 14);
        fs->setColor(QColor(0, 0, 0, 150));
        m_float->setGraphicsEffect(fs);
        m_float->setFixedWidth(330);
        auto* fv = new QVBoxLayout(m_float);
        fv->setContentsMargins(14, 10, 8, 12);
        fv->setSpacing(6);
        auto* hd = new QHBoxLayout;
        hd->setContentsMargins(0, 0, 4, 0);
        m_floatTitle = new QLabel(secTitle, m_float);
        m_floatTitle->setObjectName(QStringLiteral("csCap"));
        m_floatTitle->setFont(serifFont(14.5));
        hd->addWidget(m_floatTitle);
        hd->addStretch(1);
        auto* close = new QToolButton(m_float);
        close->setObjectName(QStringLiteral("csBarBtn"));
        close->setIcon(svgIco(kIco_close, pal.dim, 14));
        close->setToolTip(tr("Fechar (Esc)"));
        close->setCursor(Qt::PointingHandCursor);
        close->setFocusPolicy(Qt::NoFocus);
        connect(close, &QToolButton::clicked, this, [this]() { m_fsec.clear(); m_rebuildTimer->start(); });
        hd->addWidget(close);
        fv->addLayout(hd);
        m_floatScroll = new QScrollArea(m_float);
        m_floatScroll->setObjectName(QStringLiteral("csScroll"));
        m_floatScroll->setWidgetResizable(true);
        m_floatScroll->setFrameShape(QFrame::NoFrame);
        m_floatScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* inner = new QWidget;
        inner->setObjectName(QStringLiteral("csInner"));
        auto* iv = new QVBoxLayout(inner);
        iv->setContentsMargins(0, 0, 8, 0);
        iv->setSpacing(6);
        iv->addWidget(sectionContent(m_fsec, id));
        iv->addStretch(1);
        m_floatScroll->setWidget(inner);
        fv->addWidget(m_floatScroll, 1);
        const int want = inner->sizeHint().height() + 66;
        m_float->setFixedHeight(qMin(want, qMin(560, int(m_desk->height() * 0.78))));
        m_float->show();
        m_float->raise();
        // mesma camada e mesma seção: volta pra onde a pessoa estava
        const QString key = id + QLatin1Char('|') + m_fsec;
        if (key == m_floatKey) {
            const int pos = m_floatScrollPos;
            QPointer<QScrollArea> sa(m_floatScroll);
            QTimer::singleShot(0, this, [sa, pos]() { if (sa) sa->verticalScrollBar()->setValue(pos); });
        }
        m_floatKey = key;
    }
    m_binds = nullptr;
    m_filling = true;
    for (const auto& f : std::as_const(m_floatBinds)) f();
    m_filling = false;
    placeBar();
}

void CoverStudio::placeBar()
{
    if (!m_bar || !m_stage) return;
    const QPolygonF poly = m_stage->selectionPolygon();
    if (poly.isEmpty()) { m_bar->hide(); if (m_float) m_float->hide(); return; }
    m_bar->show();
    const QRectF sel = poly.boundingRect().translated(m_stage->pos());
    const QRectF cb = m_stage->coverRect().translated(m_stage->pos());
    const QSize desk = m_desk->size();
    m_bar->adjustSize();
    const int bw = m_bar->width(), bh = m_bar->height();
    int x = qBound(10, int(sel.center().x() - bw / 2.0), qMax(10, desk.width() - bw - 10));
    int y = int(sel.top()) - bh - 40;
    const bool above = y > 10;
    if (!above) y = qMin(desk.height() - bh - 10, int(sel.bottom()) + 16);
    // o anel ocupa quase a capa toda: a barra vai pra cima dela e o painel, pro lado
    const Layer* l = cur();
    const bool ring = l && l->isRing();
    if (ring) y = qMax(1, int(cb.top()) - bh - 2);
    m_bar->move(x, y);
    if (m_float) {
        m_float->show();
        const int fw = m_float->width(), fh = m_float->height();
        const QRectF keep = sel.adjusted(-8, -8, 8, 8);
        const QRect deskR(10, 10, desk.width() - 20, desk.height() - 20);
        // lugares possíveis, em ordem de preferência: embaixo da barra, em cima
        // dela, ao lado da capa e embaixo do elemento. Vale o primeiro que não
        // cobre o elemento escolhido; sem nenhum, o que cobre menos.
        const int ax = qBound(10, x + bw - fw, qMax(10, desk.width() - fw - 10));
        const int sideY = ring ? y + bh + 8 : int(sel.top());
        QList<QPoint> cand = {
            { ax, y + bh + 8 },
            { ax, y - fh - 8 },
            { int(cb.right()) + 16, sideY },
            { int(cb.left()) - fw - 16, sideY },
            { ax, int(sel.bottom()) + 12 },
            { ax, int(sel.top()) - fh - 12 },
        };
        if (ring) cand = { cand.at(2) };
        QPoint best = cand.first();
        qreal bestCost = 1e18;
        for (QPoint c : cand) {
            QRect r(c, QSize(fw, fh));
            if (r.right() > deskR.right()) r.moveRight(deskR.right());
            if (r.bottom() > deskR.bottom()) r.moveBottom(deskR.bottom());
            if (r.left() < deskR.left()) r.moveLeft(deskR.left());
            if (r.top() < deskR.top()) r.moveTop(deskR.top());
            const QRectF hit = QRectF(r).intersected(keep);
            const QRectF barHit = QRectF(r).intersected(QRectF(x, y, bw, bh));
            const qreal cost = hit.width() * hit.height() + barHit.width() * barHit.height() * 0.5;
            if (cost < bestCost - 0.5) { bestCost = cost; best = r.topLeft(); }
            if (cost <= 0.5) break;
        }
        m_float->move(best);
    }
}

void CoverStudio::openFontMenu(QWidget* anchor, const QString& id)
{
    auto* pop = new QFrame(this, Qt::Popup);
    pop->setObjectName(QStringLiteral("csFontPop"));
    pop->setAttribute(Qt::WA_DeleteOnClose);
    pop->setStyleSheet(styleSheet());
    pop->setFixedSize(280, 380);
    auto* v = new QVBoxLayout(pop);
    v->setContentsMargins(10, 10, 10, 10);
    v->setSpacing(8);
    auto* search = new QLineEdit(pop);
    search->setObjectName(QStringLiteral("csSearch"));
    const QStringList fams = fontFamilies();
    search->setPlaceholderText(tr("buscar fonte (%1)").arg(fams.size()));
    v->addWidget(search);
    auto* list = new QListWidget(pop);
    list->setObjectName(QStringLiteral("csFonts"));
    const Layer* l = layer(id);
    const QString curFam = l ? l->family : QString();
    for (const QString& f : fams) {
        auto* it = new QListWidgetItem(f, list);
        QFont fn(f);
        fn.setPixelSize(16);
        it->setFont(fn);
        if (f == curFam) list->setCurrentItem(it);
    }
    v->addWidget(list, 1);
    connect(search, &QLineEdit::textChanged, pop, [list](const QString& q) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!list->item(i)->text().contains(q, Qt::CaseInsensitive));
    });
    connect(list, &QListWidget::itemClicked, this, [this, id, pop](QListWidgetItem* it) {
        if (Layer* x = layer(id)) x->family = it->text();
        change();
        pop->close();
        m_rebuildTimer->start();
    });
    pop->move(anchor->mapToGlobal(QPoint(0, anchor->height() + 6)));
    pop->show();
    if (list->currentItem()) list->scrollToItem(list->currentItem(), QAbstractItemView::PositionAtCenter);
    search->setFocus();
}

QWidget* CoverStudio::sectionContent(const QString& sec, const QString& id)
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(5);
    const Layer* lp = layer(id);
    if (!lp) return w;
    const Layer l = *lp;
    const bool sym = l.isSymbol();
    const Palette pal = Palette::current();
    auto deg = [](double x) { return QStringLiteral("%1°").arg(qRound(x)); };
    auto pct = [](double x) { return QStringLiteral("%1%").arg(qRound(x * 100)); };

    if (sec == QLatin1String("t-txt")) {
        if (!sym) {
            auto* ed = new QPlainTextEdit(w);
            ed->setObjectName(QStringLiteral("csText"));
            ed->setFixedHeight(66);
            ed->setPlainText(QuickCover::layerText(l, m_title, m_author));
            connect(ed, &QPlainTextEdit::textChanged, this, [this, ed, id]() {
                if (m_filling) return;
                Layer* x = layer(id);
                if (!x) return;
                const QString t = ed->toPlainText();
                if (x->role == QLatin1String("title") || x->role == QLatin1String("author")) {
                    x->layout = t.contains(QLatin1Char('\n')) ? t : QString();
                    (x->role == QLatin1String("title") ? m_title : m_author) = QuickCover::flatLine(t);
                    m_stage->setTexts(m_title, m_author);
                } else {
                    x->text = t;
                }
                live();
                scheduleCommit();
            });
            m_floatBinds.append([this, ed, id]() {
                if (ed->hasFocus()) return;
                const Layer* x = layer(id);
                const QString t = x ? QuickCover::layerText(*x, m_title, m_author) : QString();
                if (ed->toPlainText() != t) { const QSignalBlocker b(ed); ed->setPlainText(t); }
            });
            v->addWidget(ed);
            if (l.isProjectField())
                v->addWidget(hint(l.role == QLatin1String("title")
                    ? tr("É o título do projeto. Enter quebra a linha só na capa.")
                    : tr("É o autor do projeto. Enter quebra a linha só na capa.")));
            // fontes
            auto* search = new QLineEdit(w);
            search->setObjectName(QStringLiteral("csSearch"));
            const QStringList fams = fontFamilies();
            search->setPlaceholderText(tr("buscar fonte (%1)").arg(fams.size()));
            v->addWidget(search);
            auto* list = new QListWidget(w);
            list->setObjectName(QStringLiteral("csFonts"));
            list->setFixedHeight(178);
            for (const QString& f : fams) {
                auto* it = new QListWidgetItem(f, list);
                QFont fn(f);
                fn.setPixelSize(16);
                it->setFont(fn);
                if (f == l.family) list->setCurrentItem(it);
            }
            v->addWidget(list);
            connect(search, &QLineEdit::textChanged, list, [list](const QString& q) {
                for (int i = 0; i < list->count(); ++i)
                    list->item(i)->setHidden(!list->item(i)->text().contains(q, Qt::CaseInsensitive));
            });
            connect(list, &QListWidget::itemClicked, this, [this, id](QListWidgetItem* it) {
                if (Layer* x = layer(id)) x->family = it->text();
                change();
            });
            QTimer::singleShot(0, list, [list]() { if (list->currentItem()) list->scrollToItem(list->currentItem(), QAbstractItemView::PositionAtCenter); });
            // sublinhado (B, I e AA estão na barra)
            v->addWidget(pills({ { QStringLiteral("0"), tr("Sem sublinhado") }, { QStringLiteral("1"), tr("Sublinhado") } },
                               [this, id]() { const Layer* x = layer(id); return x && x->underline ? QStringLiteral("1") : QStringLiteral("0"); },
                               [this, id](const QString& s) { if (Layer* x = layer(id)) x->underline = s == QLatin1String("1"); }));
        }
        v->addWidget(sliderL(tr("Tamanho"), id, &Layer::fontSize, 8, 400, 1));
    } else if (sec == QLatin1String("t-fin") || sec == QLatin1String("s-fin") || sec == QLatin1String("r-fin")) {
        v->addWidget(finishTiles(id));
        if (l.bevel != QLatin1String("none")) v->addWidget(sliderLi(tr("Força"), id, &Layer::bevelStrength, 1, 10));
        if (sec != QLatin1String("s-fin")) {
            if (!isMetal(l.bevel)) {
                v->addWidget(pills({ { QStringLiteral("0"), tr("Cor sólida") }, { QStringLiteral("1"), tr("Degradê") } },
                                   [this, id]() { const Layer* x = layer(id); return x && x->gradient ? QStringLiteral("1") : QStringLiteral("0"); },
                                   [this, id](const QString& s) { if (Layer* x = layer(id)) x->gradient = s == QLatin1String("1"); }));
                v->addWidget(colorL(tr("Cor"), id, &Layer::color, tr("Cor")));
                if (l.gradient) {
                    v->addWidget(colorL(tr("Segunda cor"), id, &Layer::color2, tr("Segunda cor")));
                    v->addWidget(sliderLi(tr("Direção"), id, &Layer::gradientAngle, 0, 360, deg));
                }
            } else {
                v->addWidget(hint(l.bevel == QLatin1String("custom") ? (l.isRing() ? tr("O metal usa a cor do anel.") : tr("O metal usa a cor do texto."))
                                                                          : tr("O metal tem a cor dele.")));
                if (l.bevel == QLatin1String("custom")) v->addWidget(colorL(tr("Cor"), id, &Layer::color, tr("Cor")));
            }
        }
    } else if (sec == QLatin1String("t-form")) {
        v->addWidget(sliderL(tr("Girar"), id, &Layer::angle, -180, 180, 1, deg));
        if (!sym) {
            v->addWidget(pills({ { QStringLiteral("h"), QStringLiteral("@horiz|") + tr("Deitado") }, { QStringLiteral("v"), QStringLiteral("@vert|") + tr("Em pé") } },
                               [this, id]() { const Layer* x = layer(id); return x && x->vertical ? QStringLiteral("v") : QStringLiteral("h"); },
                               [this, id](const QString& s) { if (Layer* x = layer(id)) { x->vertical = s == QLatin1String("v"); if (x->vertical) x->curve = 0; } }));
            if (!l.vertical)
                v->addWidget(sliderLi(tr("Curva"), id, &Layer::curve, -100, 100,
                                      [this](double x) { return qRound(x) == 0 ? tr("reto") : x > 0 ? tr("arco") : tr("tigela"); }));
            v->addWidget(pills({ { QStringLiteral("left"), QStringLiteral("@alL") }, { QStringLiteral("center"), QStringLiteral("@alC") }, { QStringLiteral("right"), QStringLiteral("@alR") } },
                               [this, id]() { const Layer* x = layer(id); return x ? x->align : QString(); },
                               [this, id](const QString& s) { if (Layer* x = layer(id)) x->align = s; }));
            v->addWidget(sliderL(tr("Entrelinha"), id, &Layer::lineHeight, 0.6, 2.5, 0.01));
            v->addWidget(sliderL(tr("Espaço letras"), id, &Layer::letterSpacing, -20, 60, 1));
            v->addWidget(sliderL(tr("Largura"), id, &Layer::maxWidth, 0.2, 0.95, 0.01, pct));
        }
        v->addWidget(sliderL(tr("Opacidade"), id, &Layer::opacity, 0, 1, 0.01, pct));
    } else if (sec == QLatin1String("s-shp")) {
        auto* grid = new QWidget(w);
        auto* g = new QGridLayout(grid);
        g->setContentsMargins(0, 0, 0, 2);
        g->setSpacing(6);
        const QList<QuickCover::Choice> list = QuickCover::shapes();
        for (int i = 0; i < list.size(); ++i) {
            auto* b = new QToolButton(grid);
            b->setObjectName(QStringLiteral("csPill"));
            b->setText(list.at(i).label);
            b->setCheckable(true);
            b->setChecked(l.shape == list.at(i).key);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            const QString key = list.at(i).key;
            connect(b, &QToolButton::clicked, this, [this, id, key]() {
                if (Layer* x = layer(id)) x->shape = key;
                change();
                scheduleRebuild();
            });
            g->addWidget(b, i / 3, i % 3);
        }
        v->addWidget(grid);
        const bool line = l.shape == QLatin1String("line");
        if (!line)
            v->addWidget(pills({ { QStringLiteral("solid"), tr("Cheia") }, { QStringLiteral("gradient"), tr("Degradê") }, { QStringLiteral("hollow"), tr("Vazada") } },
                               [this, id]() { const Layer* x = layer(id); return !x ? QString() : x->hollow ? QStringLiteral("hollow") : x->gradient ? QStringLiteral("gradient") : QStringLiteral("solid"); },
                               [this, id](const QString& s) {
                                   Layer* x = layer(id);
                                   if (!x) return;
                                   if (s == QLatin1String("hollow")) { x->hollow = true; if (x->strokeWidth <= 0) x->strokeWidth = 4; }
                                   else { x->hollow = false; x->gradient = s == QLatin1String("gradient"); }
                               }));
        if (!l.hollow || line) v->addWidget(colorL(tr("Cor"), id, &Layer::color, tr("Cor")));
        if (l.gradient && !l.hollow && !line) {
            v->addWidget(colorL(tr("Segunda cor"), id, &Layer::color2, tr("Segunda cor")));
            v->addWidget(sliderLi(tr("Direção"), id, &Layer::gradientAngle, 0, 360, deg));
        }
        if (!line) v->addWidget(colorL(tr("Contorno"), id, &Layer::strokeColor, tr("Cor do contorno")));
        v->addWidget(sliderL(tr("Espessura"), id, &Layer::strokeWidth, 0, 30, 1));
        if (l.shape == QLatin1String("rect")) v->addWidget(sliderL(tr("Cantos"), id, &Layer::cornerRadius, 0, 120, 1));
    } else if (sec == QLatin1String("s-pos")) {
        v->addWidget(sliderL(tr("Girar"), id, &Layer::angle, -180, 180, 1, deg));
        v->addWidget(sliderL(tr("Largura"), id, &Layer::width, 0.02, 1.2, 0.005, pct));
        if (l.shape != QLatin1String("line")) v->addWidget(sliderL(tr("Altura"), id, &Layer::height, 0.002, 1.2, 0.002, pct));
        v->addWidget(sliderL(tr("Opacidade"), id, &Layer::opacity, 0, 1, 0.01, pct));
    } else if (sec == QLatin1String("r-ring")) {
        const CoverRings::Ring* r = CoverRings::find(l.ring);
        v->addWidget(sliderL(tr("Tamanho"), id, &Layer::width, 0.1, 1.6, 0.01, pct));
        v->addWidget(sliderL(tr("Espessura"), id, &Layer::ringWeight, 0.3, 3, 0.05, pct));
        if (r) v->addWidget(sliderLi(CoverRings::countLabel(l.ring), id, &Layer::ringCount, r->min, r->max));
        v->addWidget(sliderL(tr("Girar"), id, &Layer::angle, -180, 180, 1, deg));
        v->addWidget(sliderL(tr("Sumir embaixo"), id, &Layer::ringFade, 0, 0.9, 0.02,
                             [this, pct](double x) { return x < 0.005 ? tr("não") : pct(x); }));
        v->addWidget(sliderL(tr("Opacidade"), id, &Layer::opacity, 0, 1, 0.01, pct));
        v->addWidget(pills({ { QStringLiteral("0"), tr("Anel inteiro") }, { QStringLiteral("1"), tr("Abre pro título") } },
                           [this, id]() { const Layer* x = layer(id); return x && x->ringGap ? QStringLiteral("1") : QStringLiteral("0"); },
                           [this, id](const QString& s) { if (Layer* x = layer(id)) x->ringGap = s == QLatin1String("1"); }));
    } else if (sec == QLatin1String("i-pos")) {
        v->addWidget(sliderL(tr("Tamanho"), id, &Layer::width, 0.04, 1.5, 0.01, pct));
        v->addWidget(sliderL(tr("Girar"), id, &Layer::angle, -180, 180, 1, deg));
        auto* row = new QWidget(w);
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(0, 2, 0, 2);
        h->setSpacing(6);
        auto* lab = new QLabel(tr("Espelhar"), row);
        lab->setObjectName(QStringLiteral("csLbl"));
        lab->setFixedWidth(96);
        h->addWidget(lab);
        auto flip = [&](const char* ico, const QString& tip, bool Layer::* m) {
            auto* b = new QToolButton(row);
            b->setObjectName(QStringLiteral("csPill"));
            b->setIcon(svgIco(ico, pal.ink, 15));
            b->setToolTip(tip);
            b->setCheckable(true);
            b->setChecked(l.*m);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QToolButton::clicked, this, [this, id, m]() { if (Layer* x = layer(id)) x->*m = !(x->*m); change(); });
            m_floatBinds.append([this, b, id, m]() { const Layer* x = layer(id); b->setChecked(x && x->*m); });
            h->addWidget(b);
        };
        flip(kIco_flipH, tr("Espelhar na horizontal"), &Layer::flipX);
        flip(kIco_flipV, tr("Espelhar na vertical"), &Layer::flipY);
        h->addStretch(1);
        v->addWidget(row);
        v->addWidget(sliderL(tr("Opacidade"), id, &Layer::opacity, 0, 1, 0.01, pct));
    } else if (sec == QLatin1String("fx")) {
        if (l.isText()) {
            v->addWidget(colorL(tr("Contorno"), id, &Layer::strokeColor, tr("Cor do contorno")));
            v->addWidget(sliderL(tr("Espessura"), id, &Layer::strokeWidth, 0, 20, 0.5,
                                 [](double x) { return QString::number(x, 'f', 1); }));
        }
        v->addWidget(colorL(tr("Sombra"), id, &Layer::shadowColor, tr("Cor da sombra")));
        v->addWidget(sliderL(tr("Desfoque"), id, &Layer::shadowBlur, 0, 60, 1));
        v->addWidget(sliderL(tr("Distância ↔"), id, &Layer::shadowX, -30, 30, 1));
        v->addWidget(sliderL(tr("Distância ↕"), id, &Layer::shadowY, -30, 30, 1));
        v->addWidget(colorL(tr("Brilho"), id, &Layer::glowColor, tr("Cor do brilho")));
        v->addWidget(sliderL(tr("Tamanho"), id, &Layer::glowSize, 0, 60, 1));
    }
    return w;
}
