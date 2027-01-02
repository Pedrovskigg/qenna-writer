#include "CharacterSheetPanel.h"
#include "AiGate.h"
#include <QApplication>
#include <QTextDocument>
#include <QTextBlock>
#include <QRegularExpression>
#include "SheetDialogs.h"

#include "AvatarUtils.h"
#include "CharacterImageGenDialog.h"
#include "CharacterImageGenService.h"
#include "EditorLayout.h"
#include "ElementsStore.h"
#include "ImageCropDialog.h"
#include "RoleTiers.h"
#include "SheetTemplatesStore.h"
#include "Theme.h"
#include "LampChrome.h"
#include "TimelineTracksTypes.h"
#include "WorldStore.h"

#include <QAbstractTextDocumentLayout>
#include <QActionGroup>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QHash>
#include <QIcon>
#include <QTextFragment>
#include <QtMath>
#include <functional>
#include <utility>

using Tracks::alpha;
using Tracks::mix;

namespace {

// Dados compactos quebram linha sem perder texto
// quando o rótulo é estreito. Acima de oito linhas, a edição passa a rolar.
class SheetDataEdit : public QTextEdit {
public:
    explicit SheetDataEdit(QWidget* parent = nullptr) : QTextEdit(parent) {
        setObjectName(QStringLiteral("shData"));
        setAcceptRichText(false);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setLineWrapMode(QTextEdit::WidgetWidth);
        setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        document()->setDocumentMargin(0);
        connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
                this, [this]() { scheduleHeight(); });
        scheduleHeight();
    }
protected:
    void resizeEvent(QResizeEvent* e) override { QTextEdit::resizeEvent(e); scheduleHeight(); }
private:
    bool m_pending = false;
    void scheduleHeight() {
        if (m_pending) return;
        m_pending = true;
        QTimer::singleShot(0, this, [this]() {
            m_pending = false;
            const int frame = height() - viewport()->height();
            const int content = qCeil(document()->size().height()) + frame + 2;
            const int cap = fontMetrics().lineSpacing() * 8 + frame + 2;
            setVerticalScrollBarPolicy(content > cap ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
            const int h = qBound(fontMetrics().lineSpacing() + frame + 2, content, cap);
            if (height() != h) setFixedHeight(h);
        });
    }
};

constexpr const char* kKeyLastLayout = "sheet/lastLayout";
const QString kDossie     = QStringLiteral("dossie");
const QString kInfobox    = QStringLiteral("infobox");
const QString kProntuario = QStringLiteral("prontuario");
const QString kRevista    = QStringLiteral("revista");
const QString kAbas       = QStringLiteral("abas");
bool knownLayout(const QString& v) { return v == kDossie || v == kInfobox || v == kProntuario || v == kRevista || v == kAbas; }

// O ⋮⋮ das seções fica pendurado na margem da página, à esquerda do título:
// cada bloco que não é seção ganha esse recuo pra tudo alinhar pelo texto.
constexpr int kGripW = 24;

QString css(const QColor& c)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue())
        .arg(QString::number(c.alphaF(), 'f', 3));
}

QWidget* indented(QWidget* w)
{
    auto* box = new QWidget;
    auto* l = new QVBoxLayout(box);
    l->setContentsMargins(kGripW, 0, 0, 0);
    l->setSpacing(0);
    l->addWidget(w);
    return box;
}

// Botão que só aparece com o mouse sobre o campo, sem empurrar o layout.
void makeReveal(QWidget* w)
{
    w->setProperty("reveal", true);
    QSizePolicy sp = w->sizePolicy();
    sp.setRetainSizeWhenHidden(true);
    w->setSizePolicy(sp);
    w->setVisible(false);
}

QToolButton* makeRemoveBtn(const QString& tip)
{
    auto* b = new QToolButton;
    b->setObjectName(QStringLiteral("shX"));
    b->setText(QStringLiteral("×"));
    b->setToolTip(tip);
    b->setAutoRaise(true);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    makeReveal(b);
    return b;
}

// Layout que quebra linha (os botões do índice do Prontuário).
class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent, int spacing) : QLayout(parent), m_spacing(spacing) {}
    ~FlowLayout() override { while (QLayoutItem* it = takeAt(0)) delete it; }
    void addItem(QLayoutItem* it) override { m_items.append(it); }
    int count() const override { return m_items.size(); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem* takeAt(int i) override { return (i >= 0 && i < m_items.size()) ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return place(QRect(0, 0, w, 0), false); }
    void setGeometry(const QRect& r) override { QLayout::setGeometry(r); place(r, true); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
        QSize s;
        for (QLayoutItem* it : m_items) s = s.expandedTo(it->minimumSize());
        const QMargins m = contentsMargins();
        return s + QSize(m.left() + m.right(), m.top() + m.bottom());
    }

private:
    int place(const QRect& rect, bool apply) const
    {
        const QMargins m = contentsMargins();
        const QRect r = rect.adjusted(m.left(), m.top(), -m.right(), -m.bottom());
        int x = r.x(), y = r.y(), line = 0;
        for (QLayoutItem* it : m_items) {
            const QSize sh = it->sizeHint();
            if (x + sh.width() > r.right() + 1 && line > 0) {
                x = r.x();
                y += line + m_spacing;
                line = 0;
            }
            if (apply) it->setGeometry(QRect(QPoint(x, y), sh));
            x += sh.width() + m_spacing;
            line = qMax(line, sh.height());
        }
        return y + line - rect.y() + m.bottom();
    }
    QList<QLayoutItem*> m_items;
    int m_spacing;
};

} // namespace

namespace {

// Cadeado pequeno desenhado (o app não usa emoji como ícone).
QPixmap lockPixmap(const QColor& color, int px, qreal dpr)
{
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = px / 16.0;
    p.scale(s, s);
    QPen pen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(3.5, 7.0, 9.0, 7.0), 1.6, 1.6);
    QPainterPath arc;
    arc.moveTo(5.5, 7.0);
    arc.lineTo(5.5, 5.0);
    arc.arcTo(QRectF(5.5, 2.0, 5.0, 5.0), 180, -180);
    arc.lineTo(10.5, 7.0);
    p.drawPath(arc);
    return pm;
}

QColor secretColor(const QColor& ink, const QColor& page)
{
    // âmbar do Lab; em tema claro, um âmbar mais escuro (o claro some no creme)
    Q_UNUSED(ink);
    return page.lightness() > 150 ? QColor(QStringLiteral("#9a6619")) : QColor(QStringLiteral("#d4a04c"));
}

// Título que ocupa só a largura do texto: a etiqueta "artigo" fica colada nele, como no Lab.
void fitTitle(QLineEdit* le)
{
    const QString t = le->text().isEmpty() ? le->placeholderText() : le->text();
    const int w = QFontMetrics(le->font()).horizontalAdvance(t) + 14;
    le->setMinimumWidth(qMax(80, w));
    le->setMaximumWidth(qMax(80, w));
}

} // namespace

// Cores da ficha: as da página do editor (não as da chrome), pra ela ser a
// folha e não um painel por cima dela.
struct CharacterSheetPanel::Colors {
    QColor ink, dim, accent, rule, page, paper, hover, focus, box;
    static Colors now()
    {
        const Tracks::Palette pal = Tracks::Palette::onPage();
        Colors c;
        c.page = QColor(Theme::editorBackground());
        c.ink = QColor(Theme::editorTextColor());
        if (!c.ink.isValid()) c.ink = pal.ink;
        c.dim = mix(c.ink, c.page, 0.58);
        c.accent = pal.accent;
        c.rule = alpha(c.ink, 0.16);
        c.hover = alpha(c.ink, 0.06);
        c.focus = alpha(c.accent, 0.10);
        c.box = mix(c.ink, c.page, 0.04);
        // Mesma cor E opacidade da folha (ver DocHeaderBar): a ficha mora no
        // lugar da página, logo abaixo da faixa do título.
        c.paper = c.page;
        c.paper.setAlpha(qBound(0, Theme::editorOpacity(), 100) * 255 / 100);
        return c;
    }
};

// A foto da ficha. Com imagem: o retrato preenche o quadro (corte puxado pro
// terço de cima) e, com o mouse em cima, aparecem Trocar · Ajustar · Gerar · Remover.
// Sem imagem: o mesmo quadrado com silhueta do Novo personagem, apagado até o
// mouse passar, com Escolher · Gerar.
class SheetPhoto : public QWidget {
public:
    std::function<void()> onPick, onAdjust, onGenerate, onRemove;
    QString elementType = QStringLiteral("character");

    explicit SheetPhoto(const QSize& size, QWidget* parent = nullptr) : QWidget(parent)
    {
        setFixedSize(size);
        setCursor(Qt::PointingHandCursor);
        setMouseTracking(true);
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(150);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_hover = v.toReal();
            update();
        });
    }

    void setRadius(qreal r) { m_radius = r; update(); }
    void setImage(const QPixmap& pm)
    {
        m_pix = pm;
        m_cache = QPixmap();
        update();
    }

protected:
    void enterEvent(QEnterEvent* e) override { animateTo(1.0); QWidget::enterEvent(e); }
    void leaveEvent(QEvent* e) override { m_hotPill = -1; animateTo(0.0); QWidget::leaveEvent(e); }
    void resizeEvent(QResizeEvent* e) override { m_cache = QPixmap(); QWidget::resizeEvent(e); }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        int hot = -1;
        for (int i = 0; i < m_pills.size(); ++i)
            if (m_pills[i].contains(e->position())) hot = i;
        if (hot != m_hotPill) { m_hotPill = hot; update(); }
    }

    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        for (int i = 0; i < m_pills.size(); ++i) {
            if (!m_pills[i].contains(e->position())) continue;
            const auto act = pillActions().value(i);
            if (act) act();
            return;
        }
        if (onPick) onPick();
    }

    void paintEvent(QPaintEvent*) override
    {
        const Tracks::Palette pal = Tracks::Palette::onPage();
        const QColor ink(Theme::editorTextColor());
        const QColor page(Theme::editorBackground());
        const qreal h = m_hover;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath box;
        box.addRoundedRect(r, m_radius, m_radius);

        const bool has = !m_pix.isNull();
        if (has) {
            // Cache na resolução real da tela: no Retina a foto era esticada e borrava.
            const qreal dpr = devicePixelRatioF();
            if (m_cache.isNull() || !qFuzzyCompare(m_cache.devicePixelRatio(), dpr)) {
                const QSize target = (QSizeF(size()) * dpr).toSize();
                const QPixmap sc = m_pix.scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                const int dx = (sc.width() - target.width()) / 2;
                const int dy = int((sc.height() - target.height()) * 0.25);
                m_cache = sc.copy(dx, dy, target.width(), target.height());
                m_cache.setDevicePixelRatio(dpr);
            }
            p.save();
            p.setClipPath(box);
            p.drawPixmap(QPointF(0, 0), m_cache);
            if (h > 0.01) {
                QLinearGradient g(0, height() * 0.45, 0, height());
                g.setColorAt(0, QColor(0, 0, 0, 0));
                g.setColorAt(1, QColor(0, 0, 0, int(140 * h)));
                p.fillRect(rect(), g);
            }
            p.restore();
        } else {
            p.save();
            p.setOpacity(0.5 + 0.5 * h);
            p.fillPath(box, mix(alpha(pal.accent, 0.09), alpha(ink, 0.05), h));
            p.setClipPath(box);
            const bool character = elementType == QStringLiteral("character");
            const qreal side = qMin(width(), height()) * (character ? 0.795 : 0.54);
            const qreal s = side / 250.0;
            p.translate((width() - side) / 2.0, character ? height() - side : (height() - side) / 2.0);
            p.scale(s, s);
            QPainterPath fig;
            if (character) {
            fig.addEllipse(QPointF(125, 92), 52, 52);
            fig.moveTo(28, 250);
            fig.cubicTo(32, 184, 72, 148, 125, 148);
            fig.cubicTo(178, 148, 218, 184, 222, 250);
            fig.closeSubpath();
            p.fillPath(fig, mix(alpha(pal.accent, 0.5), alpha(ink, 0.4), h));
            } else {
                p.setPen(QPen(mix(alpha(pal.accent, 0.5), alpha(ink, 0.4), h), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                if (elementType == QStringLiteral("setting")) {
                    fig.moveTo(20, 205); fig.lineTo(230, 205);
                    fig.moveTo(38, 205); fig.lineTo(38, 95); fig.lineTo(125, 40);
                    fig.lineTo(212, 95); fig.lineTo(212, 205);
                    fig.moveTo(38, 95); fig.lineTo(212, 95);
                    fig.moveTo(80, 205); fig.lineTo(80, 115); fig.lineTo(170, 115); fig.lineTo(170, 205);
                    fig.moveTo(110, 205); fig.lineTo(110, 155); fig.lineTo(140, 155); fig.lineTo(140, 205);
                } else {
                    fig.moveTo(125, 25); fig.lineTo(210, 75); fig.lineTo(210, 175);
                    fig.lineTo(125, 225); fig.lineTo(40, 175); fig.lineTo(40, 75); fig.closeSubpath();
                    fig.moveTo(40, 75); fig.lineTo(125, 125); fig.lineTo(210, 75);
                    fig.moveTo(125, 125); fig.lineTo(125, 225);
                    fig.moveTo(82, 50); fig.lineTo(167, 100);
                }
                p.drawPath(fig);
            }
            p.restore();
            p.save();
            p.setOpacity(0.5 + 0.5 * h);
            QPen pen(mix(pal.accent, alpha(ink, 0.32), h), 1);
            pen.setStyle(h < 0.5 ? Qt::DashLine : Qt::SolidLine);
            p.setPen(pen);
            p.drawPath(box);
            p.restore();
        }

        // Pílulas de ação: em linha se couberem, senão empilhadas no meio.
        m_pills.clear();
        if (h <= 0.01) return;
        QStringList labels = has
            ? QStringList{ QCoreApplication::translate("CharacterSheetPanel", "Trocar"),
                           QCoreApplication::translate("CharacterSheetPanel", "Ajustar"),
                           QCoreApplication::translate("CharacterSheetPanel", "Gerar"),
                           QCoreApplication::translate("CharacterSheetPanel", "Remover") }
            : QStringList{ QCoreApplication::translate("CharacterSheetPanel", "Escolher"),
                           QCoreApplication::translate("CharacterSheetPanel", "Gerar") };
        if (!canGenerate()) labels.removeAll(QCoreApplication::translate("CharacterSheetPanel", "Gerar"));
        const QFont f = Tracks::uiFont(11, QFont::Medium);
        const QFontMetricsF fm(f);
        const qreal ph = 20, gap = 4;
        QList<qreal> widths;
        qreal rowW = -gap;
        for (const QString& l : labels) { widths << fm.horizontalAdvance(l) + 18; rowW += widths.last() + gap; }
        const bool row = rowW <= width() - 12;
        qreal x = (width() - rowW) / 2.0;
        qreal y = row ? height() - 8 - ph : (height() - (labels.size() * (ph + gap) - gap)) / 2.0;
        p.setOpacity(h);
        p.setFont(f);
        for (int i = 0; i < labels.size(); ++i) {
            const QRectF pr = row ? QRectF(x, y, widths[i], ph)
                                  : QRectF((width() - widths[i]) / 2.0, y, widths[i], ph);
            m_pills << pr;
            const bool hot = i == m_hotPill;
            if (has) {
                p.setPen(QPen(QColor(255, 255, 255, 150), 1));
                p.setBrush(hot ? QColor(255, 255, 255, 60) : QColor(0, 0, 0, 70));
            } else {
                p.setPen(QPen(hot ? alpha(ink, 0.45) : alpha(ink, 0.22), 1));
                p.setBrush(hot ? mix(ink, page, 0.08) : page);
            }
            p.drawRoundedRect(pr.adjusted(0.5, 0.5, -0.5, -0.5), ph / 2, ph / 2);
            p.setPen(has ? QColor(Qt::white) : ink);
            p.drawText(pr, Qt::AlignCenter, labels[i]);
            if (row) x += widths[i] + gap; else y += ph + gap;
        }
    }

private:
    qreal m_radius = 6;
    // "Gerar" é da IA: só com chave de API (ver AiGate.h).
    bool canGenerate() const { return onGenerate && AiGate::enabled(); }
    QList<std::function<void()>> pillActions() const
    {
        if (!canGenerate()) return m_pix.isNull() ? QList<std::function<void()>>{ onPick }
                                             : QList<std::function<void()>>{ onPick, onAdjust, onRemove };
        if (!m_pix.isNull()) return { onPick, onAdjust, onGenerate, onRemove };
        return { onPick, onGenerate };
    }
    void animateTo(qreal v)
    {
        m_anim->stop();
        m_anim->setStartValue(m_hover);
        m_anim->setEndValue(v);
        m_anim->start();
    }

    QPixmap m_pix, m_cache;
    QVariantAnimation* m_anim = nullptr;
    qreal m_hover = 0;
    QList<QRectF> m_pills;
    int m_hotPill = -1;
};

CharacterSheetPanel::CharacterSheetPanel(ProjectModel* model, ElementsStore* elements, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_elements(elements)
{
    setObjectName(QStringLiteral("characterSheetPanel"));

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(600);
    connect(m_saveTimer, &QTimer::timeout, this, &CharacterSheetPanel::commitNow);
    if (m_model) {
        connect(m_model, &ProjectModel::drawersChanged, this, &CharacterSheetPanel::syncFromModel, Qt::QueuedConnection);
        connect(m_model, &ProjectModel::drawerItemSheetChanged, this, [this](const QString& id) {
            if (id == m_itemId) syncFromModel();
        }, Qt::QueuedConnection);
    }

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    buildFindBar();
    outer->addWidget(m_findBar);
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setObjectName(QStringLiteral("sheetScroll"));
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    outer->addWidget(m_scroll);
    connect(m_scroll->verticalScrollBar(), &QScrollBar::valueChanged, this, &CharacterSheetPanel::updateStickies);

    // Aviso no pé (remoção com "Desfazer", modelo aplicado…), por cima da folha.
    m_toast = new QWidget(this);
    m_toast->setObjectName(QStringLiteral("shToast"));
    m_toast->setAttribute(Qt::WA_StyledBackground, true);
    auto* th = new QHBoxLayout(m_toast);
    th->setContentsMargins(14, 7, 8, 7);
    th->setSpacing(10);
    m_toastText = new QLabel;
    m_toastText->setObjectName(QStringLiteral("shToastText"));
    th->addWidget(m_toastText);
    m_toastUndo = new QPushButton(tr("Desfazer"));
    m_toastUndo->setObjectName(QStringLiteral("shToastUndo"));
    m_toastUndo->setCursor(Qt::PointingHandCursor);
    connect(m_toastUndo, &QPushButton::clicked, this, &CharacterSheetPanel::undoLast);
    // Ctrl+Z com o foco num campo que não tem o que desfazer também chega aqui:
    // ver o ShortcutOverride no eventFilter.
    auto* undoShortcut = new QShortcut(QKeySequence::Undo, this);
    undoShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(undoShortcut, &QShortcut::activated, this, &CharacterSheetPanel::undoLast);
    th->addWidget(m_toastUndo);
    m_toast->hide();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    connect(m_toastTimer, &QTimer::timeout, this, [this]() { m_toast->hide(); m_undo = {}; });

    applyStyle();
    // Sem isto a ficha ficava com as cores do tema em que foi aberta pela
    // primeira vez: folha escura embaixo de um DocHeader creme.
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, [this]() {
        applyStyle();
        if (!m_itemId.isEmpty()) rebuild();
    });
    // Editou o personagem (nome, apelidos, papel, foto) por outra porta.
    if (m_elements)
        connect(m_elements, &ElementsStore::changed, this, [this]() { if (!m_itemId.isEmpty()) refreshPhoto(); });
}

QString CharacterSheetPanel::defaultLayout(const QString& elementType)
{
    const bool character = elementType == QStringLiteral("character");
    const QString fallback = character ? kDossie : kProntuario;
    const QString key = character ? QLatin1String(kKeyLastLayout) : QStringLiteral("sheet/%1/lastLayout").arg(elementType);
    const QString v = QSettings().value(key, fallback).toString();
    return knownLayout(v) ? v : fallback;
}

QString CharacterSheetPanel::elementType() const
{
    const DrawerItem* item = m_model ? m_model->findDrawerItem(m_itemId) : nullptr;
    if (item && !item->elementType.isEmpty()) return item->elementType;
    const Element* e = m_elements ? m_elements->findElement(m_elementId) : nullptr;
    return e && !e->type.isEmpty() ? e->type : QStringLiteral("character");
}

QString CharacterSheetPanel::layoutId() const
{
    const QString& v = m_sheet.layout;
    return knownLayout(v) ? v : defaultLayout(elementType());
}

void CharacterSheetPanel::setLayout(const QString& id)
{
    const QString type = elementType();
    QSettings().setValue(type == QStringLiteral("character") ? QLatin1String(kKeyLastLayout)
        : QStringLiteral("sheet/%1/lastLayout").arg(type), id);
    if (m_sheet.layout == id) return;
    m_sheet.layout = id;
    commitNow();
    rebuild();
    m_scroll->verticalScrollBar()->setValue(0);
}

void CharacterSheetPanel::applyStyle()
{
    Colors c = Colors::now();
    if (m_opaquePaper) c.paper.setAlpha(255);
    QPalette pal = palette();
    pal.setColor(QPalette::PlaceholderText, alpha(c.dim, 0.85));
    pal.setColor(QPalette::Text, c.ink);
    setPalette(pal);

    setStyleSheet(Theme::qss(QStringLiteral(
        "#characterSheetPanel { background: transparent; }"
        "#sheetScroll, #sheetOuter { background: transparent; border: none; }"
        "#sheetPage { background: %1; }"
        "QLineEdit#shLabel, QLineEdit#shValue, QLineEdit#shSecTitle {"
        "  border: none; background: transparent; padding: 1px 2px; border-radius: 4px; }"
        "QLineEdit#shLabel { color: %3; }"
        "QLineEdit#shValue, QLineEdit#shSecTitle { color: %2; }"
        "QLineEdit#shLabel:hover, QLineEdit#shValue:hover, QLineEdit#shSecTitle:hover { background: %5; }"
        "QLineEdit#shLabel:focus, QLineEdit#shValue:focus, QLineEdit#shSecTitle:focus { background: %6; }"
        "QTextEdit#shText { border: none; background: transparent; color: %2; padding: 2px; border-radius: 4px; }"
        "QTextEdit#shText:hover { background: %5; }"
        "QTextEdit#shText:focus { background: %6; }"
        "QTextEdit#shData { border: none; background: transparent; color: %2; padding: 1px 2px; border-radius: 4px; }"
        "QTextEdit#shData:hover { background: %5; }"
        "QTextEdit#shData:focus { background: %6; }"
        "QToolButton#shX { border: none; background: transparent; color: %3; font-size: 16px; padding: 0 4px; }"
        "QToolButton#shX:hover { color: %4; }"
        "QLabel#shGrip { color: %3; font-size: 13px; }"
        "QLabel#shRole { color: %4; }"
        "QLabel#shName { color: %2; }"
        "QLabel#shAlias { color: %3; }"
        "QFrame#shRule { background: %7; border: none; min-height: 1px; max-height: 1px; }"
        "QFrame#shDropLine { background: %4; border: none; }"
        "QPushButton#shAdd { border: 1px dashed %7; border-radius: 13px; background: transparent;"
        "  color: %3; padding: 4px 13px; font-size: 12.5px; }"
        "QPushButton#shAdd:hover { color: %2; border-color: %8; }"
        "QWidget#shBox { background: %9; border: 1px solid %7; border-radius: 8px; }"
        "QWidget#shRow { border-bottom: 1px solid %7; }"
        "QWidget#shRailRow { border-top: 1px solid %7; }"
        "QWidget#shRail { background: %1; border-right: 1px solid %7; }"
        "QWidget#shRailTop { border-bottom: 1px solid %7; }"
        "QWidget#shToc { background: %1; border-bottom: 1px solid %7; }"
        "QPushButton#shTocBtn { border: 1px solid %7; border-radius: 12px; background: transparent;"
        "  color: %3; padding: 3px 11px; font-size: 12px; }"
        "QPushButton#shTocBtn:hover { color: %2; border-color: %8; }"
        "QWidget#shHero { border-bottom: 1px solid %7; }"
        "QLabel#shQuote { color: %2; border: none; border-left: 3px solid %4; padding: 0 0 0 16px; background: transparent; }"
        "QLabel#shQuoteCap { color: %3; padding-left: 19px; }"
        "QLineEdit#shSecTitle[kicker=\"true\"] { color: %4; }"
        "QWidget#shFactsBox { background: %9; border-radius: 8px; }"
        "QWidget#shTabs { background: %1; border-bottom: 1px solid %7; }"
        "QPushButton#shTab { border: none; border-bottom: 2px solid transparent; border-radius: 0; background: transparent;"
        "  color: %3; padding: 9px 13px 8px; font-size: 13px; }"
        "QPushButton#shTab:hover { color: %2; }"
        "QPushButton#shTab[on=\"true\"] { color: %2; border-bottom-color: %4; font-weight: 600; }"
        "QWidget#shToast { background: %2; border-radius: 8px; }"
        "QLabel#shToastText { color: %10; font-size: 12.5px; }"
        "QPushButton#shToastUndo { border: none; background: transparent; color: %10; font-weight: 700;"
        "  font-size: 12.5px; padding: 2px 6px; text-decoration: underline; }"
        "#sheetFindBar { background: %10; border-bottom: 1px solid %7; }"
        "QLineEdit#sheetFindInput { background: %9; border: 1px solid %7; border-radius: @radius-control;"
        "  color: %2; padding: 4px 8px; }"
        "QLabel#sheetFindCount { color: %3; font-size: 12px; }"
        "QToolButton#sheetFindBtn { border: none; background: transparent; color: %3; font-size: 13px; padding: 0 4px; }"
        "QToolButton#sheetFindBtn:hover { color: %2; }"
    ).arg(css(c.paper), css(c.ink), css(c.dim), css(c.accent), css(c.hover), css(c.focus),
          css(c.rule), css(alpha(c.ink, 0.4)), css(c.box))
     .arg(css(c.page))));
    // Artigos do Criador dentro da ficha: pílulas tracejadas e o cadeado âmbar do segredo.
    {
        const QColor secret = secretColor(c.ink, c.page);
        setStyleSheet(styleSheet() + QStringLiteral(
            "QPushButton#shArtPill { border: 1px dashed %1; border-radius: 12px; background: transparent;"
            "  color: %2; padding: 3px 11px; font-size: 12px; }"
            "QPushButton#shArtPill:hover { color: %3; border-color: %4; }"
            "QPushButton#shArtNew { border: none; background: transparent; color: %5; padding: 3px 6px; font-size: 12px; }"
            "QPushButton#shArtNew:hover { color: %3; }"
            "QPushButton#shArtNew[inTabs=\"true\"] { padding: 9px 13px 8px; font-size: 13px; }"
            "QLabel#shArtKicker { color: %2; }"
            "QLabel#shArtTag { color: %2; border: 1px dashed %1; border-radius: 9px; padding: 1px 8px; background: transparent; }"
            "QLabel#shArtSecret, QLabel#shArtBannerText { color: %6; background: transparent; }"
            "QWidget#shArtBanner { background: %7; border-radius: 6px; }")
            .arg(css(alpha(c.ink, 0.30)), css(c.dim), css(c.ink), css(alpha(c.ink, 0.5)), css(c.accent),
                 css(secret), css(alpha(secret, 0.13))));
    }
    // Página inteira (tinta): a ficha fica na folha acesa e a barra de rolagem vira um traço
    // de tinta, sem a coluna escura do app ao lado da ficha.
    if (LampChrome::ink())
        setStyleSheet(styleSheet() + QStringLiteral(
            "#sheetScroll QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }"
            "#sheetScroll QScrollBar::handle:vertical { background: %1; border-radius: 4px; min-height: 30px; }"
            "#sheetScroll QScrollBar::handle:vertical:hover { background: %2; }"
            "#sheetScroll QScrollBar::add-line:vertical, #sheetScroll QScrollBar::sub-line:vertical { height: 0; }"
            "#sheetScroll QScrollBar::add-page:vertical, #sheetScroll QScrollBar::sub-page:vertical { background: transparent; }")
            .arg(css(alpha(c.ink, 0.22)), css(alpha(c.ink, 0.45))));
}

void CharacterSheetPanel::buildFindBar()
{
    m_findBar = new QWidget(this);
    m_findBar->setObjectName(QStringLiteral("sheetFindBar"));
    m_findBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* h = new QHBoxLayout(m_findBar);
    h->setContentsMargins(12, 6, 12, 6);
    h->setSpacing(6);

    m_findInput = new QLineEdit;
    m_findInput->setObjectName(QStringLiteral("sheetFindInput"));
    m_findInput->setPlaceholderText(tr("Buscar na ficha…"));
    m_findInput->setClearButtonEnabled(true);
    m_findInput->installEventFilter(this);   // Esc fecha
    connect(m_findInput, &QLineEdit::textChanged, this, &CharacterSheetPanel::onFindChanged);
    connect(m_findInput, &QLineEdit::returnPressed, this, &CharacterSheetPanel::findNext);
    h->addWidget(m_findInput, 1);

    m_findCount = new QLabel(QStringLiteral("0/0"));
    m_findCount->setObjectName(QStringLiteral("sheetFindCount"));
    h->addWidget(m_findCount);

    auto mkBtn = [this](const QString& glyph, void (CharacterSheetPanel::*slot)()) {
        auto* b = new QToolButton;
        b->setText(glyph);
        b->setObjectName(QStringLiteral("sheetFindBtn"));
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, slot);
        return b;
    };
    h->addWidget(mkBtn(QStringLiteral("↑"), &CharacterSheetPanel::findPrev));
    h->addWidget(mkBtn(QStringLiteral("↓"), &CharacterSheetPanel::findNext));
    h->addWidget(mkBtn(QStringLiteral("✕"), &CharacterSheetPanel::closeFind));

    m_findBar->setVisible(false);
}

void CharacterSheetPanel::openFind()
{
    if (!m_findBar) return;
    m_findBar->setVisible(true);
    m_findInput->setFocus();
    m_findInput->selectAll();
    onFindChanged(m_findInput->text());
}

void CharacterSheetPanel::onFindChanged(const QString& q)
{
    m_matches.clear();
    m_activeMatch = -1;
    if (!q.isEmpty()) {
        for (QWidget* w : m_searchFields) {
            QString text;
            if (auto* te = qobject_cast<QTextEdit*>(w)) text = te->toPlainText();
            else if (auto* le = qobject_cast<QLineEdit*>(w)) text = le->text();
            int from = 0;
            while (true) {
                const int idx = text.indexOf(q, from, Qt::CaseInsensitive);
                if (idx < 0) break;
                m_matches.append({ w, idx, int(q.size()) });
                from = idx + q.size();
            }
        }
    }
    applyFindHighlights();
    if (!m_matches.isEmpty()) gotoMatch(0);
    else if (m_findCount) m_findCount->setText(QStringLiteral("0/0"));
}

void CharacterSheetPanel::applyFindHighlights()
{
    QColor hl(Theme::accentWarning());
    if (!hl.isValid()) hl = QColor(255, 213, 79);
    hl.setAlpha(110);
    for (QTextEdit* te : m_textEdits) {
        QList<QTextEdit::ExtraSelection> sels;
        for (const FindMatch& m : m_matches) {
            if (m.w != te) continue;
            QTextCursor c(te->document());
            c.setPosition(m.pos);
            c.setPosition(m.pos + m.len, QTextCursor::KeepAnchor);
            QTextEdit::ExtraSelection es;
            es.cursor = c;
            es.format.setBackground(hl);
            sels.append(es);
        }
        te->setExtraSelections(sels);
    }
}

void CharacterSheetPanel::gotoMatch(int idx)
{
    if (idx < 0 || idx >= m_matches.size()) return;
    m_activeMatch = idx;
    const FindMatch& m = m_matches[idx];
    if (auto* te = qobject_cast<QTextEdit*>(m.w)) {
        QTextCursor c(te->document());
        c.setPosition(m.pos);
        c.setPosition(m.pos + m.len, QTextCursor::KeepAnchor);
        te->setTextCursor(c);
    } else if (auto* le = qobject_cast<QLineEdit*>(m.w)) {
        le->setSelection(m.pos, m.len);
    }
    if (m_scroll && m.w) m_scroll->ensureWidgetVisible(m.w, 50, 120);
    if (m_findCount)
        m_findCount->setText(QStringLiteral("%1/%2").arg(idx + 1).arg(m_matches.size()));
}

void CharacterSheetPanel::findNext()
{
    if (m_matches.isEmpty()) return;
    gotoMatch((m_activeMatch + 1) % m_matches.size());
}

void CharacterSheetPanel::findPrev()
{
    if (m_matches.isEmpty()) return;
    gotoMatch((m_activeMatch - 1 + m_matches.size()) % m_matches.size());
}

void CharacterSheetPanel::closeFind()
{
    if (m_findBar) m_findBar->setVisible(false);
    m_matches.clear();
    m_activeMatch = -1;
    for (QTextEdit* te : m_textEdits) te->setExtraSelections({});
    setFocus();
}

void CharacterSheetPanel::syncFromModel()
{
    if (m_itemId.isEmpty() || !m_model || (m_saveTimer && m_saveTimer->isActive())) return;
    const DrawerItem* item = m_model->findDrawerItem(m_itemId);
    if (!item || !item->isSheet) return;
    if (ProjectModel::characterSheetToJson(item->sheet) == ProjectModel::characterSheetToJson(m_sheet)) return;
    // quem está digitando aqui não perde o lugar: guarda a rolagem e relê
    const int scroll = m_scroll ? m_scroll->verticalScrollBar()->value() : 0;
    m_sheet = item->sheet;
    rebuild();
    if (m_scroll) QTimer::singleShot(0, this, [this, scroll]() { if (m_scroll) m_scroll->verticalScrollBar()->setValue(scroll); });
}

void CharacterSheetPanel::openItem(const QString& itemId)
{
    const DrawerItem* item = m_model ? m_model->findDrawerItem(itemId) : nullptr;
    if (!item || !item->isSheet) return;
    if (m_saveTimer->isActive()) { m_saveTimer->stop(); commitNow(); }   // a ficha anterior não perde nada
    flushArticles();
    m_itemId = itemId;
    m_elementId = item->elementId;
    m_sheet = item->sheet;
    // Ficha que ainda não tem forma adota a última escolhida, e guarda.
    if (m_sheet.layout.isEmpty()) {
        m_sheet.layout = defaultLayout(elementType());
        m_model->updateDrawerItemSheet(itemId, m_sheet);
    }
    m_toast->hide();
    m_undo = {};
    m_removedFields.clear();
    rebuild();
    m_scroll->verticalScrollBar()->setValue(0);
}

void CharacterSheetPanel::setContentFont(const QFont& f)
{
    if (m_contentFont.family() == f.family()) { m_contentFont = f; return; }
    m_contentFont = f;
    if (!m_itemId.isEmpty()) rebuild();
}

QFont CharacterSheetPanel::contentFont(int px, int weight, bool italic) const
{
    QFont f(m_contentFont.family().isEmpty() ? QStringLiteral("Georgia") : m_contentFont.family());
    f.setPixelSize(px);
    f.setWeight(QFont::Weight(weight));
    f.setItalic(italic);
    return f;
}

void CharacterSheetPanel::scheduleSave()
{
    if (m_saveTimer) m_saveTimer->start();
}

void CharacterSheetPanel::commitNow()
{
    if (m_itemId.isEmpty() || !m_model) return;
    m_model->updateDrawerItemSheet(m_itemId, m_sheet);
    emit edited();
}

void CharacterSheetPanel::setFieldValue(const QString& id, const QString& value)
{
    for (auto& f : m_sheet.fields) {
        if (f.id == id) { f.value = value; return; }
    }
}

QList<SheetField> CharacterSheetPanel::fieldsOfKind(const QString& kind) const
{
    QList<SheetField> out;
    for (const auto& f : m_sheet.fields) {
        const bool isText = f.kind == QStringLiteral("text");
        if (isText == (kind == QStringLiteral("text"))) out << f;
    }
    return out;
}

void CharacterSheetPanel::addField(const QString& kind)
{
    SheetField f;
    f.id = ProjectModel::uid();
    f.kind = kind;
    f.label = (kind == QStringLiteral("text")) ? tr("Nova seção") : tr("Novo dado");
    // Coluna do leiaute antigo: mantida pra quem abrir o projeto numa versão anterior.
    f.column = kind == QStringLiteral("text") ? QStringLiteral("right") : QStringLiteral("left");
    f.order = m_sheet.fields.size();
    m_sheet.fields.append(f);
    m_focusAfterRebuild = f.id;
    if (kind == QStringLiteral("text") && layoutId() == kAbas) setCurrentTab(f.id);
    commitNow();
    rebuild();
}

void CharacterSheetPanel::removeField(const QString& id)
{
    for (int i = 0; i < m_sheet.fields.size(); ++i) {
        if (m_sheet.fields[i].id != id) continue;
        const SheetField gone = m_sheet.fields.takeAt(i);
        commitNow();
        rebuild();
        setFocus(); // o campo que tinha o foco acabou de ser refeito: o Ctrl+Z precisa ter pra onde ir
        const QString name = gone.label.trimmed().isEmpty() ? tr("Campo") : gone.label.trimmed();
        // Devolver um campo não apaga nada, então isso continua valendo depois
        // que o aviso some. Modelo e foto, que restauram o estado anterior,
        // só desfazem enquanto o aviso está na tela.
        m_removedFields.append([this, gone, i]() {
            m_sheet.fields.insert(qMin(i, int(m_sheet.fields.size())), gone);
            commitNow();
            rebuild();
            setFocus();
        });
        showToast(tr("\"%1\" removido").arg(name), [this]() {
            if (!m_removedFields.isEmpty()) m_removedFields.takeLast()();
        });
        return;
    }
}

void CharacterSheetPanel::moveField(const QString& id, int targetIndex)
{
    bool text = false;
    for (const auto& f : m_sheet.fields) if (f.id == id) text = f.kind == QStringLiteral("text");
    QStringList order;
    for (const auto& f : fieldsOfKind(text ? QStringLiteral("text") : QStringLiteral("data"))) order << f.id;
    const int from = order.indexOf(id);
    if (from < 0 || targetIndex == from || targetIndex == from + 1) return;
    order.removeAt(from);
    order.insert(targetIndex > from ? targetIndex - 1 : targetIndex, id);
    // Seção troca de lugar com seção, e dado com dado: o outro grupo fica onde está.
    QHash<QString, SheetField> byId;
    for (const auto& f : m_sheet.fields) byId.insert(f.id, f);
    int k = 0;
    for (auto& f : m_sheet.fields)
        if ((f.kind == QStringLiteral("text")) == text) f = byId.value(order.at(k++));
    for (int i = 0; i < m_sheet.fields.size(); ++i) m_sheet.fields[i].order = i;
    commitNow();
    rebuild();
}

void CharacterSheetPanel::applyTemplate(const QString& templateId)
{
    const SheetTemplate* t = m_templates ? m_templates->findById(templateId) : nullptr;
    if (!t || t->elementType != elementType()) return;
    // Os campos do modelo vêm primeiro, na ordem dele; campo com o mesmo nome
    // reaproveita o que já foi escrito. O que o modelo não tem continua no fim:
    // nada do que você escreveu sai da ficha.
    QList<SheetField> pool = m_sheet.fields;
    QList<SheetField> out;
    for (const SheetField& tf : t->sheet.fields) {
        int hit = -1;
        for (int i = 0; i < pool.size(); ++i)
            if (pool[i].kind == tf.kind && pool[i].label.trimmed().compare(tf.label.trimmed(), Qt::CaseInsensitive) == 0) { hit = i; break; }
        if (hit >= 0) {
            out << pool.takeAt(hit);
        } else {
            SheetField f = tf;
            f.id = ProjectModel::uid();
            f.value.clear();
            out << f;
        }
    }
    out << pool;
    for (int i = 0; i < out.size(); ++i) out[i].order = i;
    const QList<SheetField> before = m_sheet.fields;
    m_sheet.fields = out;
    commitNow();
    rebuild();
    showToast(tr("Modelo \"%1\" aplicado").arg(t->name), [this, before]() {
        m_sheet.fields = before;
        commitNow();
        rebuild();
    });
}

void CharacterSheetPanel::saveAsTemplate()
{
    if (!m_templates) return;
    bool ok = false;
    const QString name = Sheets::askText(this, tr("Salvar como modelo"), tr("Nome do modelo"),
        QString(), &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    m_templates->add(name, m_sheet, elementType());
    showToast(tr("Modelo \"%1\" salvo").arg(name.trimmed()));
}

void CharacterSheetPanel::pickPhoto()
{
    if (m_elementId.isEmpty() || !m_elements) return;
    const QString dataUrl = ImageCropDialog::pickAndCropImage(this, elementType());
    if (dataUrl.isEmpty()) return;
    if (const Element* e = m_elements->findElement(m_elementId)) {
        Element copy = *e;
        copy.image = dataUrl;
        m_elements->updateElement(m_elementId, copy);
    }
    refreshPhoto();
    scheduleSave();
}

// Reabre a foto que já está na ficha: recorte, filtro e cores.
void CharacterSheetPanel::adjustPhoto()
{
    if (m_elementId.isEmpty() || !m_elements) return;
    const Element* e = m_elements->findElement(m_elementId);
    if (!e || e->image.isEmpty()) return;
    const QString dataUrl = ImageCropDialog::adjustPhoto(e->image, this, elementType());
    if (dataUrl.isEmpty()) return;
    if (const Element* cur = m_elements->findElement(m_elementId)) {
        Element copy = *cur;
        copy.image = dataUrl;
        m_elements->updateElement(m_elementId, copy);
    }
    refreshPhoto();
    scheduleSave();
}

void CharacterSheetPanel::generateImage()
{
    if (m_elementId.isEmpty() || !m_elements) return;
    const Element* e = m_elements->findElement(m_elementId);
    const bool character = elementType() == QStringLiteral("character");
    const QString context = CharacterImageGenService::sheetContextText(m_sheet);
    // O modo livre já existente evita dirigir um cenário/objeto como retrato.
    CharacterImageGenDialog dlg(character && e ? e->name : QString(), character ? context : QString(), this);
    if (!character) dlg.setInitialDescription(QStringLiteral("%1: %2\n%3")
        .arg(elementType() == QStringLiteral("setting") ? tr("Cenário") : tr("Objeto"), e ? e->name : QString(), context));
    dlg.setProjectRoot(m_projectRoot);
    if (dlg.exec() != QDialog::Accepted) return;

    const QString dataUrl = ImageCropDialog::cropImage(dlg.resultImage(), this, elementType());
    if (dataUrl.isEmpty()) return;
    if (const Element* cur = m_elements->findElement(m_elementId)) {
        Element copy = *cur;
        copy.image = dataUrl;
        m_elements->updateElement(m_elementId, copy);
    }
    refreshPhoto();
    scheduleSave();
}

void CharacterSheetPanel::removePhoto()
{
    if (m_elementId.isEmpty() || !m_elements) return;
    const Element* e = m_elements->findElement(m_elementId);
    if (!e || e->image.isEmpty()) return;
    const QString before = e->image;
    Element copy = *e;
    copy.image.clear();
    m_elements->updateElement(m_elementId, copy);
    refreshPhoto();
    scheduleSave();
    const QString elementId = m_elementId;
    showToast(tr("Foto removida"), [this, elementId, before]() {
        if (const Element* cur = m_elements->findElement(elementId)) {
            Element back = *cur;
            back.image = before;
            m_elements->updateElement(elementId, back);
        }
        refreshPhoto();
        scheduleSave();
    });
}

void CharacterSheetPanel::refreshPhoto()
{
    const Element* e = (!m_elementId.isEmpty() && m_elements)
        ? m_elements->findElement(m_elementId) : nullptr;
    QPixmap pm;
    if (e && !e->image.isEmpty()) pm = AvatarUtils::decodeDataUrl(e->image);
    for (const auto& ph : m_photos) if (ph) ph->setImage(pm);
    refreshIdentity();
}

void CharacterSheetPanel::refreshIdentity()
{
    const DrawerItem* item = m_model ? m_model->findDrawerItem(m_itemId) : nullptr;
    const Element* e = (!m_elementId.isEmpty() && m_elements)
        ? m_elements->findElement(m_elementId) : nullptr;
    const QString name = e && !e->name.isEmpty() ? e->name
                       : item && !item->title.isEmpty() ? item->title
                       : elementType() == QStringLiteral("setting") ? tr("Cenário")
                       : elementType() == QStringLiteral("object") ? tr("Objeto") : tr("Personagem");
    QString role = item ? item->role : QString();
    if (role.isEmpty() && e) role = e->role;
    if (elementType() == QStringLiteral("setting")) role = tr("Cenário");
    else if (elementType() == QStringLiteral("object")) role = tr("Objeto");
    const QString alias = e ? e->aliases.join(QStringLiteral(", ")) : QString();
    for (const auto& l : m_names) if (l) l->setText(name);
    for (const auto& l : m_aliases) if (l) { l->setText(alias); l->setVisible(!alias.isEmpty()); }
    for (const auto& l : m_roles) {
        if (!l) continue;
        l->setText(role.isEmpty() ? QString() : (elementType() == QStringLiteral("character") ? RoleTiers::roleDisplayName(role) : role).toUpper());
        l->setVisible(!role.isEmpty());
    }
}

// ---------------------------------------------------------------- peças

QWidget* CharacterSheetPanel::buildPhoto(const QSize& size)
{
    auto* ph = new SheetPhoto(size);
    ph->elementType = elementType();
    ph->onPick = [this]() { pickPhoto(); };
    ph->onAdjust = [this]() { adjustPhoto(); };
    ph->onGenerate = [this]() { generateImage(); };
    ph->onRemove = [this]() { removePhoto(); };
    m_photos << ph;
    return ph;
}

QWidget* CharacterSheetPanel::buildIdentity(int namePx, Qt::Alignment align, bool withAlias)
{
    auto* box = new QWidget;
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(5);

    auto* role = new QLabel;
    role->setObjectName(QStringLiteral("shRole"));
    QFont rf = Tracks::uiFont(10.5, QFont::Bold);
    rf.setLetterSpacing(QFont::AbsoluteSpacing, 1.4);
    role->setFont(rf);
    role->setAlignment(align);
    m_roles << role;
    v->addWidget(role);

    auto* name = new QLabel;
    name->setObjectName(QStringLiteral("shName"));
    name->setFont(contentFont(namePx, QFont::Bold));
    name->setWordWrap(true);
    name->setAlignment(align);
    name->setToolTip(elementType() == QStringLiteral("character") ? tr("Duplo clique pra editar nome, apelidos e papel")
                                                               : tr("Duplo clique para editar nome e outros nomes"));
    name->setProperty("isName", true);
    name->installEventFilter(this);
    m_names << name;
    v->addWidget(name);

    if (withAlias) {
        auto* alias = new QLabel;
        alias->setObjectName(QStringLiteral("shAlias"));
        alias->setFont(contentFont(qMax(15, namePx / 2 - 2), QFont::Normal, true));
        alias->setWordWrap(true);
        alias->setAlignment(align);
        m_aliases << alias;
        v->addWidget(alias);
    }
    return box;
}

QWidget* CharacterSheetPanel::buildFact(const SheetField& f, FactStyle style)
{
    const QString id = f.id;
    auto* box = new QWidget;
    box->setProperty("fieldBox", true);
    box->installEventFilter(this);
    if (style == FactStyle::Row) box->setObjectName(QStringLiteral("shRow"));
    if (style == FactStyle::Rail) box->setObjectName(QStringLiteral("shRailRow"));
    if (style != FactStyle::Dossie) box->setAttribute(Qt::WA_StyledBackground, true);

    auto* label = new QLineEdit(f.label);
    label->setObjectName(QStringLiteral("shLabel"));
    label->setPlaceholderText(tr("Rótulo"));
    label->setProperty("fieldId", id);
    label->setCursorPosition(0);
    if (style == FactStyle::Row) {
        label->setFont(Tracks::uiFont(11.5, QFont::DemiBold));
    } else {
        QFont lf = Tracks::uiFont(10.5, QFont::DemiBold);
        lf.setCapitalization(QFont::AllUppercase);
        lf.setLetterSpacing(QFont::AbsoluteSpacing, 1.3);
        label->setFont(lf);
    }
    connect(label, &QLineEdit::textEdited, this, [this, id](const QString& t) {
        for (auto& ff : m_sheet.fields) if (ff.id == id) { ff.label = t; break; }
        scheduleSave();
    });

    auto* value = new SheetDataEdit;
    value->setFont(contentFont(style == FactStyle::Dossie ? 18 : 16));
    value->setPlaceholderText(QStringLiteral("—"));
    value->setTabChangesFocus(elementType() == QStringLiteral("character"));
    value->setPlainText(f.value);
    connect(value, &QTextEdit::textChanged, this, [this, id, value]() {
        setFieldValue(id, value->toPlainText());
        scheduleSave();
    });
    m_textEdits << value;
    m_searchFields << label << value;

    // O ⋮⋮ divide o lugar com o rótulo e só ocupa espaço com o mouse em cima: nada anda na ficha.
    box->setProperty("factId", id);
    m_facts << box;
    label->setProperty("dragLabelFor", id);
    auto* grip = new QLabel(QStringLiteral("⋮⋮"));
    grip->setObjectName(QStringLiteral("shGrip"));
    grip->setCursor(Qt::OpenHandCursor);
    grip->setToolTip(tr("Arrastar pra mudar a ordem"));
    grip->setProperty("gripFor", id);
    grip->setProperty("reveal", true);
    grip->installEventFilter(this);
    grip->hide();
    auto* head = new QWidget;
    auto* hh = new QHBoxLayout(head);
    hh->setContentsMargins(0, 0, 0, 0);
    hh->setSpacing(2);
    hh->addWidget(label, 1);
    hh->addWidget(grip);

    auto* del = makeRemoveBtn(tr("Remover dado"));
    connect(del, &QToolButton::clicked, this, [this, id]() { removeField(id); });

    auto* g = new QGridLayout(box);
    g->setHorizontalSpacing(8);
    g->setVerticalSpacing(2);
    if (style == FactStyle::Row) {
        g->setContentsMargins(0, 6, 0, 6);
        head->setFixedWidth(86);
        g->addWidget(head, 0, 0);
        g->addWidget(value, 0, 1);
        g->addWidget(del, 0, 2);
        g->setColumnStretch(1, 1);
    } else {
        g->setContentsMargins(0, style == FactStyle::Rail ? 9 : 0, 0, 0);
        g->addWidget(head, 0, 0);
        g->addWidget(del, 0, 1);
        g->addWidget(value, 1, 0, 1, 2);
        g->setColumnStretch(0, 1);
        g->setRowStretch(2, 1);   // vizinho de um dado com mais linhas fica alinhado pelo topo
    }
    return box;
}

QWidget* CharacterSheetPanel::buildSection(const SheetField& f)
{
    const QString id = f.id;
    auto* box = new QWidget;
    box->setProperty("fieldBox", true);
    box->setProperty("sectionId", id);
    box->installEventFilter(this);
    auto* g = new QGridLayout(box);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(0);
    g->setVerticalSpacing(6);

    auto* grip = new QLabel(QStringLiteral("⋮⋮"));
    grip->setObjectName(QStringLiteral("shGrip"));
    grip->setFixedWidth(kGripW);
    grip->setCursor(Qt::OpenHandCursor);
    grip->setToolTip(tr("Arrastar pra mudar a ordem"));
    grip->setProperty("gripFor", id);
    grip->installEventFilter(this);
    makeReveal(grip);
    g->addWidget(grip, 0, 0, Qt::AlignVCenter);

    auto* head = new QHBoxLayout;
    head->setSpacing(4);
    auto* title = new QLineEdit(f.label);
    title->setObjectName(QStringLiteral("shSecTitle"));
    title->setPlaceholderText(tr("Título"));
    title->setFont(contentFont(23, QFont::Bold));
    title->setProperty("fieldId", id);
    title->setCursorPosition(0);
    connect(title, &QLineEdit::textEdited, this, [this, id](const QString& t) {
        for (auto& ff : m_sheet.fields) if (ff.id == id) { ff.label = t; break; }
        scheduleSave();
    });
    head->addWidget(title, 1);
    auto* del = makeRemoveBtn(tr("Remover seção"));
    connect(del, &QToolButton::clicked, this, [this, id]() { removeField(id); });
    head->addWidget(del);
    g->addLayout(head, 0, 1);

    auto* te = new QTextEdit;
    te->setObjectName(QStringLiteral("shText"));
    te->setLineWrapMode(QTextEdit::WidgetWidth);
    const QFont bodyFont = contentFont(17);
    te->document()->setDefaultFont(bodyFont);
    te->setHtml(f.value);
    {
        // O html salvo traz tamanho e família embutidos: a ficha manda.
        QTextCursor c(te->document());
        c.select(QTextCursor::Document);
        QTextCharFormat cf;
        cf.setFontFamilies({ bodyFont.family() });
        cf.setFontPointSize(17.0 * 72.0 / qMax(1, te->logicalDpiY()));
        c.mergeCharFormat(cf);
        te->setCurrentCharFormat(cf);
    }
    te->setPlaceholderText(tr("Escreva aqui…"));
    te->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    te->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    te->document()->setDocumentMargin(2);
    // O bloco cresce com o texto (a rolagem é a da ficha, não a dele).
    connect(te->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
            te, [te](const QSizeF& s) { te->setFixedHeight(qMax(34, int(s.height()) + 6)); });
    te->setFixedHeight(34);
    connect(te, &QTextEdit::textChanged, this, [this, id, te]() {
        setFieldValue(id, te->toHtml());
        scheduleSave();
    });
    // botão direito no texto: o menu de sempre e, na Revista, "Usar como destaque"
    te->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(te, &QTextEdit::customContextMenuRequested, this, [this, te](const QPoint& pos) {
        QMenu* menu = te->createStandardContextMenu(pos);
        if (layoutId() == kRevista) {
            QString pick = te->textCursor().selectedText();
            if (pick.trimmed().isEmpty()) pick = te->cursorForPosition(pos).block().text();
            pick = pick.replace(QChar(0x2029), QLatin1Char(' ')).simplified();
            if (!pick.isEmpty()) {
                menu->addSeparator();
                menu->addAction(tr("Usar como destaque"), this, [this, pick]() {
                    m_sheet.quote = pick;
                    commitNow();
                    QTimer::singleShot(0, this, &CharacterSheetPanel::rebuild);
                });
            }
        }
        menu->exec(te->viewport()->mapToGlobal(pos));
        delete menu;
    });
    m_textEdits << te;
    m_searchFields << title << te;
    g->addWidget(te, 1, 1);
    g->setColumnStretch(1, 1);

    m_sections << box;
    return box;
}

QPushButton* CharacterSheetPanel::buildAdd(const QString& kind)
{
    auto* b = new QPushButton(kind == QStringLiteral("text") ? tr("+ seção") : tr("+ dado"));
    b->setObjectName(QStringLiteral("shAdd"));
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    connect(b, &QPushButton::clicked, this, [this, kind]() { addField(kind); });
    return b;
}

QFrame* CharacterSheetPanel::buildRule()
{
    auto* r = new QFrame;
    r->setObjectName(QStringLiteral("shRule"));
    r->setFixedHeight(1);
    return r;
}

// ---------------------------------------------------------------- as três formas

void CharacterSheetPanel::rebuild()
{
    m_searchFields.clear();
    m_textEdits.clear();
    m_matches.clear();
    m_activeMatch = -1;
    m_photos.clear();
    m_names.clear();
    m_aliases.clear();
    m_roles.clear();
    m_stickies.clear();
    m_sections.clear();
    m_facts.clear();
    m_dragId.clear();
    m_pressLabel.clear();
    m_articlesSig = articlesSignature();

    auto* outer = new QWidget;
    outer->setObjectName(QStringLiteral("sheetOuter"));
    auto* outerLay = new QHBoxLayout(outer);
    outerLay->setContentsMargins(0, 0, 0, 0);
    outerLay->setSpacing(0);

    // A folha: a largura da página do editor. A sobra à direita do painel é
    // só a da barra de rolagem.
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("sheetPage"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    page->setFixedWidth(elementType() == QStringLiteral("character") && !m_fit ? EditorLayout::pageWidth()
        : qMin(EditorLayout::pageWidth(), qMax(360, width() - scrollBarRoom())));
    page->installEventFilter(this);
    m_page = page;

    const QString form = layoutId();
    if (form == kInfobox) buildInfobox(page);
    else if (form == kProntuario) buildProntuario(page);
    else if (form == kRevista) buildRevista(page);
    else if (form == kAbas) buildAbas(page);
    else buildDossie(page);

    m_dropLine = new QFrame(page);
    m_dropLine->setObjectName(QStringLiteral("shDropLine"));
    m_dropLine->setFixedHeight(2);
    m_dropLine->hide();

    outerLay->addWidget(page);  // sem AlignTop: a folha preenche a altura da viewport
    outerLay->addStretch();

    m_content = outer;
    // O conteúdo antigo sai com deleteLater, não destruído na hora: quem pede
    // o rebuild costuma ser um botão lá de dentro (o × de um dado ou seção),
    // ainda no meio do próprio clique. Destruí-lo ali crashava o app.
    if (QWidget* old = m_scroll->takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    m_scroll->setWidget(m_content);
    refreshPhoto();
    for (QLineEdit* field : m_content->findChildren<QLineEdit*>()) field->installEventFilter(this);
    for (QTextEdit* field : m_content->findChildren<QTextEdit*>()) field->installEventFilter(this);

    if (m_findBar && m_findBar->isVisible())
        onFindChanged(m_findInput->text());

    QTimer::singleShot(0, this, [this]() {
        updateStickies();
        if (!m_focusArticle.isEmpty()) {
            const QString aid = std::exchange(m_focusArticle, QString());
            for (QLineEdit* le : m_content->findChildren<QLineEdit*>()) {
                if (le->property("articleTitleFor").toString() != aid) continue;
                scrollToArticle(aid);
                le->setFocus();
                le->selectAll();
                break;
            }
        }
        if (m_focusAfterRebuild.isEmpty()) return;
        const QString id = std::exchange(m_focusAfterRebuild, QString());
        for (QWidget* w : std::as_const(m_searchFields)) {
            auto* le = qobject_cast<QLineEdit*>(w);
            if (!le || le->property("fieldId").toString() != id) continue;
            m_scroll->ensureWidgetVisible(le, 50, 160);
            le->setFocus();
            le->selectAll();
            break;
        }
    });
}

// Dossiê: a folha é um documento. Foto e nome no topo, os dados numa faixa
// entre dois fios, as seções embaixo numa largura boa de ler.
void CharacterSheetPanel::buildDossie(QWidget* page)
{
    const int hm = qMax(44, EditorLayout::horizontalMargin());
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(hm - kGripW, 34, hm, 60);
    root->setSpacing(30);

    auto* head = new QWidget;
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(22);
    hl->addWidget(buildPhoto(QSize(118, 148)), 0, Qt::AlignBottom);
    hl->addWidget(buildIdentity(38, Qt::AlignLeft, true), 1, Qt::AlignBottom);
    root->addWidget(indented(head));

    const QList<SheetField> facts = fieldsOfKind(QStringLiteral("data"));
    auto* factsBox = new QWidget;
    auto* fv = new QVBoxLayout(factsBox);
    fv->setContentsMargins(0, 0, 0, 0);
    fv->setSpacing(18);
    fv->addWidget(buildRule());
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(26);
    grid->setVerticalSpacing(18);
    const int avail = page->width() - 2 * hm;
    const int cols = avail >= 560 ? 3 : 2;
    int i = 0;
    for (const SheetField& f : facts) { grid->addWidget(buildFact(f, FactStyle::Dossie), i / cols, i % cols); ++i; }
    grid->addWidget(buildAdd(QStringLiteral("data")), i / cols, i % cols, Qt::AlignLeft | Qt::AlignVCenter);
    for (int c = 0; c < cols; ++c) grid->setColumnStretch(c, 1);
    fv->addLayout(grid);
    fv->addWidget(buildRule());
    root->addWidget(indented(factsBox));

    auto* secs = new QWidget;
    secs->setMaximumWidth(kGripW + 660);
    auto* sv = new QVBoxLayout(secs);
    sv->setContentsMargins(0, 0, 0, 0);
    sv->setSpacing(30);
    for (const SheetField& f : fieldsOfKind(QStringLiteral("text"))) sv->addWidget(buildSection(f));
    auto* add = buildAdd(QStringLiteral("text"));
    sv->addWidget(indented(add), 0, Qt::AlignLeft);
    if (!articleOwner().isEmpty()) sv->addWidget(buildArticlesBlock(false, true));
    root->addWidget(secs);
    root->addStretch();
}

// Infobox: como a página de personagem de uma wiki. Nome e texto à esquerda,
// a caixa com foto, papel e dados à direita, acompanhando a rolagem.
void CharacterSheetPanel::buildInfobox(QWidget* page)
{
    const int hm = qMax(44, EditorLayout::horizontalMargin());
    constexpr int kBoxW = 250;
    const bool narrow = page->width() < 700;   // página estreita: a caixa desce pro topo

    auto* body = new QWidget;
    auto* bv = new QVBoxLayout(body);
    bv->setContentsMargins(0, 0, 0, 0);
    bv->setSpacing(26);

    auto* box = new QWidget(narrow ? nullptr : page);
    box->setObjectName(QStringLiteral("shBox"));
    box->setAttribute(Qt::WA_StyledBackground, true);
    auto* xv = new QVBoxLayout(box);
    xv->setContentsMargins(12, 12, 12, 12);
    xv->setSpacing(10);
    xv->addWidget(buildPhoto(QSize(kBoxW - 24, (kBoxW - 24) * 4 / 3)), 0, Qt::AlignHCenter);
    xv->addWidget(buildIdentity(18, Qt::AlignHCenter, false));
    auto* tbl = new QWidget;
    auto* tv = new QVBoxLayout(tbl);
    tv->setContentsMargins(0, 0, 0, 0);
    tv->setSpacing(0);
    tv->addWidget(buildRule());
    for (const SheetField& f : fieldsOfKind(QStringLiteral("data"))) tv->addWidget(buildFact(f, FactStyle::Row));
    xv->addWidget(tbl);
    xv->addWidget(buildAdd(QStringLiteral("data")), 0, Qt::AlignLeft);
    // no topo (página estreita, como a coluna do Criador) a caixa usa a largura que tem: com 250 fixos, os
    // valores longos ("Klara Castelo Schumann") saíam cortados
    if (narrow) { box->setMinimumWidth(kBoxW); box->setMaximumWidth(520); }
    else box->setFixedWidth(kBoxW);

    auto* lead = buildIdentity(36, Qt::AlignLeft, true);
    m_roles.removeLast();      // o papel já está na caixa
    lead->findChild<QLabel*>(QStringLiteral("shRole"))->hide();
    if (narrow) bv->addWidget(indented(box));   // sem alinhar: estica junto com a coluna (até 520)
    bv->addWidget(indented(lead));
    for (const SheetField& f : fieldsOfKind(QStringLiteral("text"))) bv->addWidget(buildSection(f));
    bv->addWidget(indented(buildAdd(QStringLiteral("text"))), 0, Qt::AlignLeft);
    if (!articleOwner().isEmpty()) bv->addWidget(buildArticlesBlock(false, true));
    bv->addStretch();

    auto* root = new QHBoxLayout(page);
    root->setContentsMargins(hm - kGripW, 30, hm, 60);
    root->setSpacing(34);
    root->addWidget(body, 1);
    if (!narrow) {
        auto* holder = new QWidget;
        holder->setFixedWidth(kBoxW);
        holder->installEventFilter(this);
        root->addWidget(holder, 0, Qt::AlignTop);
        m_stickies << Sticky{ box, holder, 16 };
    }
}

// Prontuário: trilho com foto, nome e dados parado à esquerda; à direita, o
// índice das seções (grudado no topo) e as seções.
void CharacterSheetPanel::buildProntuario(QWidget* page)
{
    constexpr int kRailW = 250;
    const bool narrow = page->width() < 760;   // página estreita: o trilho vira topo

    auto* rail = new QWidget(narrow ? nullptr : page);
    rail->setObjectName(narrow ? QStringLiteral("shRailTop") : QStringLiteral("shRail"));
    rail->setAttribute(Qt::WA_StyledBackground, true);
    auto* rv = new QVBoxLayout(rail);
    rv->setContentsMargins(22, 28, 22, 24);
    rv->setSpacing(12);
    const int photoW = narrow ? 150 : kRailW - 44;
    rv->addWidget(buildPhoto(QSize(photoW, photoW * 5 / 4)), 0, Qt::AlignLeft);
    rv->addWidget(buildIdentity(25, Qt::AlignLeft, true));
    for (const SheetField& f : fieldsOfKind(QStringLiteral("data"))) rv->addWidget(buildFact(f, FactStyle::Rail));
    rv->addWidget(buildAdd(QStringLiteral("data")), 0, Qt::AlignLeft);
    if (!narrow) rail->setFixedWidth(kRailW);

    const QList<SheetField> secs = fieldsOfKind(QStringLiteral("text"));
    auto* main = new QWidget;
    auto* mv = new QVBoxLayout(main);
    mv->setContentsMargins(46 - kGripW, 0, 46, 60);
    mv->setSpacing(0);

    // Índice: um botão por seção, grudado no topo enquanto o resto rola.
    auto* toc = new QWidget(page);
    toc->setObjectName(QStringLiteral("shToc"));
    toc->setAttribute(Qt::WA_StyledBackground, true);
    auto* tocLay = new QVBoxLayout(toc);
    tocLay->setContentsMargins(0, 16, 0, 12);
    tocLay->setSpacing(12);
    auto* secRow = new QWidget;
    auto* flow = new FlowLayout(secRow, 6);
    flow->setContentsMargins(0, 0, 0, 0);
    tocLay->addWidget(secRow);
    if (secs.isEmpty()) secRow->hide();
    // os artigos do Criador: a segunda fileira do índice, com pílulas tracejadas (a "C" do Lab)
    const bool withArticles = !articleOwner().isEmpty();
    if (withArticles) tocLay->addWidget(buildArticlesHeader(true));
    for (const SheetField& f : secs) {
        auto* b = new QPushButton(f.label.trimmed().isEmpty() ? tr("Sem título") : f.label.trimmed());
        b->setObjectName(QStringLiteral("shTocBtn"));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        const QString id = f.id;
        connect(b, &QPushButton::clicked, this, [this, id, toc]() {
            for (const auto& s : std::as_const(m_sections)) {
                if (!s || s->property("sectionId").toString() != id) continue;
                const int y = s->mapTo(m_page, QPoint(0, 0)).y();
                m_scroll->verticalScrollBar()->setValue(y - toc->height() - 14);
                break;
            }
        });
        flow->addWidget(b);
    }
    auto* tocHolder = new QWidget;
    tocHolder->installEventFilter(this);
    mv->addWidget(indented(tocHolder));   // alinha pelo texto, não pelo ⋮⋮
    mv->addSpacing(24);
    m_stickies << Sticky{ toc, tocHolder, 0 };
    if (secs.isEmpty() && !withArticles) toc->hide();

    auto* list = new QWidget;
    auto* lv = new QVBoxLayout(list);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(34);
    for (const SheetField& f : secs) lv->addWidget(buildSection(f));
    lv->addWidget(indented(buildAdd(QStringLiteral("text"))), 0, Qt::AlignLeft);
    if (withArticles) lv->addWidget(buildArticlesBlock(false, false));
    mv->addWidget(list);
    mv->addStretch();

    if (narrow) {
        auto* root = new QVBoxLayout(page);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        root->addWidget(rail);
        root->addWidget(main, 1);
    } else {
        auto* root = new QHBoxLayout(page);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        auto* holder = new QWidget;
        holder->setFixedWidth(kRailW);
        holder->installEventFilter(this);
        root->addWidget(holder, 0, Qt::AlignTop);
        root->addWidget(main, 1);
        m_stickies << Sticky{ rail, holder, 0 };
    }
}

// A fala em destaque da Revista: a escolhida pelo autor, ou a primeira da seção de diálogos.
QString CharacterSheetPanel::quoteText(QString* caption) const
{
    if (caption) caption->clear();
    if (!m_sheet.quote.trimmed().isEmpty()) return m_sheet.quote.trimmed();
    static const QRegularExpression re(QStringLiteral("di[aá]logo|\\bfala"), QRegularExpression::CaseInsensitiveOption);
    for (const SheetField& f : m_sheet.fields) {
        if (f.kind != QStringLiteral("text") || !re.match(f.label).hasMatch()) continue;
        QTextDocument d;
        d.setHtml(f.value);
        for (const QString& line : d.toPlainText().split(QLatin1Char('\n'))) {
            const QString t = line.simplified();
            if (t.isEmpty()) continue;
            if (caption) *caption = f.label.trimmed();
            return t.size() > 260 ? t.left(258).trimmed() + QStringLiteral("…") : t;
        }
    }
    return QString();
}

// Revista: o retrato em pé ocupa a altura do topo; do lado, o papel, o nome grande, os apelidos e a fala
// em destaque. Os dados numa faixa, e as seções numa coluna estreita de ler, com o título em versalete.
void CharacterSheetPanel::buildRevista(QWidget* page)
{
    const int hm = qMax(44, EditorLayout::horizontalMargin());
    const bool narrow = page->width() < 700;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 60);
    root->setSpacing(0);

    auto* hero = new QWidget;
    hero->setObjectName(QStringLiteral("shHero"));
    hero->setAttribute(Qt::WA_StyledBackground, true);
    auto* hl = new QHBoxLayout(hero);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(0);
    const int photoW = narrow ? 220 : 330;
    QWidget* photo = buildPhoto(QSize(photoW, photoW * 4 / 3));
    static_cast<SheetPhoto*>(photo)->setRadius(0);
    hl->addWidget(photo, 0, Qt::AlignTop);
    auto* idBox = new QWidget;
    auto* iv = new QVBoxLayout(idBox);
    iv->setContentsMargins(narrow ? 24 : 44, 30, hm, 32);
    iv->setSpacing(12);
    iv->addStretch(1);
    iv->addWidget(buildIdentity(narrow ? 40 : 54, Qt::AlignLeft, true));
    if (!m_names.isEmpty() && m_names.last()) {
        QFont nf(QStringLiteral("Playfair Display"));
        nf.setPixelSize(narrow ? 40 : 56);
        m_names.last()->setFont(nf);
    }
    QString cap;
    const QString q = quoteText(&cap);
    if (!q.isEmpty()) {
        iv->addSpacing(10);
        auto* ql = new QLabel(q);
        ql->setObjectName(QStringLiteral("shQuote"));
        ql->setWordWrap(true);
        ql->setTextFormat(Qt::PlainText);
        QFont qf(QStringLiteral("Playfair Display"));
        qf.setPixelSize(21);
        qf.setItalic(true);
        ql->setFont(qf);
        ql->setToolTip(tr("No texto de uma seção, botão direito › Usar como destaque"));
        iv->addWidget(ql);
        if (!cap.isEmpty()) {
            auto* cl = new QLabel(cap.toUpper());
            cl->setObjectName(QStringLiteral("shQuoteCap"));
            QFont cf = Tracks::uiFont(10, QFont::DemiBold);
            cf.setLetterSpacing(QFont::AbsoluteSpacing, 1.4);
            cl->setFont(cf);
            iv->addWidget(cl);
        }
    }
    hl->addWidget(idBox, 1);
    root->addWidget(hero);

    // a faixa de dados, como a do Dossiê
    auto* factsWrap = new QWidget;
    auto* fw = new QVBoxLayout(factsWrap);
    fw->setContentsMargins(hm, 20, hm, 18);
    fw->setSpacing(18);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(26);
    grid->setVerticalSpacing(18);
    const int cols = page->width() - 2 * hm >= 560 ? 3 : 2;
    int i = 0;
    for (const SheetField& f : fieldsOfKind(QStringLiteral("data"))) { grid->addWidget(buildFact(f, FactStyle::Dossie), i / cols, i % cols); ++i; }
    grid->addWidget(buildAdd(QStringLiteral("data")), i / cols, i % cols, Qt::AlignLeft | Qt::AlignVCenter);
    for (int c = 0; c < cols; ++c) grid->setColumnStretch(c, 1);
    fw->addLayout(grid);
    fw->addWidget(buildRule());
    root->addWidget(factsWrap);

    // as seções numa coluna estreita, com o título pequeno em versalete na cor de destaque
    auto* col = new QWidget;
    col->setMaximumWidth(kGripW + 640);
    auto* cv = new QVBoxLayout(col);
    cv->setContentsMargins(0, 22, 0, 0);
    cv->setSpacing(34);
    QFont kf = Tracks::uiFont(11.5, QFont::DemiBold);
    kf.setCapitalization(QFont::AllUppercase);
    kf.setLetterSpacing(QFont::AbsoluteSpacing, 2.2);
    for (const SheetField& f : fieldsOfKind(QStringLiteral("text"))) {
        QWidget* s = buildSection(f);
        if (auto* t = s->findChild<QLineEdit*>(QStringLiteral("shSecTitle"))) { t->setFont(kf); t->setProperty("kicker", true); }
        cv->addWidget(s);
    }
    cv->addWidget(indented(buildAdd(QStringLiteral("text"))), 0, Qt::AlignLeft);
    if (!articleOwner().isEmpty()) cv->addWidget(buildArticlesBlock(true, true));
    auto* colWrap = new QWidget;
    auto* cw = new QHBoxLayout(colWrap);
    cw->setContentsMargins(qMax(0, hm - kGripW), 0, hm, 0);
    cw->addStretch(1);
    cw->addWidget(col, 100);
    cw->addStretch(1);
    root->addWidget(colWrap);
    root->addStretch();
}

QString CharacterSheetPanel::currentTab() const
{
    const QString t = QSettings().value(QStringLiteral("sheet/tab/") + m_itemId).toString();
    if (t == QLatin1String("all")) return t;
    for (const SheetField& f : m_sheet.fields) if (f.kind == QStringLiteral("text") && f.id == t) return t;
    if (t.startsWith(QLatin1String("art:")))
        for (const SheetArticle& a : sheetArticles()) if (QStringLiteral("art:") + a.id == t) return t;
    for (const SheetField& f : m_sheet.fields) if (f.kind == QStringLiteral("text")) return f.id;
    const QList<SheetArticle> arts = sheetArticles();
    if (!arts.isEmpty()) return QStringLiteral("art:") + arts.first().id;
    return QStringLiteral("all");
}
void CharacterSheetPanel::setCurrentTab(const QString& id)
{
    QSettings().setValue(QStringLiteral("sheet/tab/") + m_itemId, id);
}

// Abas: a foto, o nome e os dados num bloco compacto; embaixo, uma aba por seção (e "Tudo").
// A ficha lembra a última aba aberta.
void CharacterSheetPanel::buildAbas(QWidget* page)
{
    const int hm = qMax(44, EditorLayout::horizontalMargin());
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(hm - kGripW, 28, hm, 60);
    root->setSpacing(0);

    auto* head = new QWidget;
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(20);
    // a foto um pouco menor que a do Prontuário e o nome alinhado pelo topo dela (pedidos do Pe, 09/11)
    hl->addWidget(buildPhoto(QSize(175, 219)), 0, Qt::AlignTop);
    // como uma carteirinha: os primeiros dados ficam do lado da foto, embaixo do nome, e
    // ocupam o espaço que sobrava ali (pedido do Pe, 09/11); o resto vai pra caixa de baixo
    auto* idCol = new QWidget;
    auto* iv = new QVBoxLayout(idCol);
    iv->setContentsMargins(0, 0, 0, 0);
    iv->setSpacing(16);
    iv->addWidget(buildIdentity(34, Qt::AlignLeft, true));
    const QList<SheetField> data = fieldsOfKind(QStringLiteral("data"));
    // folha estreita: dois dados empilhados (em duas colunas eles cortavam); larga: quatro, dois a dois
    const int idCols = page->width() - 2 * hm - 195 >= 440 ? 2 : 1;
    const int besidePhoto = qMin(idCols * 2, int(data.size()));
    const auto makeFact = [&](const SheetField& f) {
        QWidget* fact = buildFact(f, FactStyle::Dossie);
        if (elementType() == QStringLiteral("character"))
            if (auto* v = fact->findChild<QTextEdit*>(QStringLiteral("shData"))) v->setFont(contentFont(16));
        return fact;
    };
    auto* idGrid = new QGridLayout;
    idGrid->setContentsMargins(0, 0, 0, 0);
    idGrid->setHorizontalSpacing(24);
    idGrid->setVerticalSpacing(12);
    for (int k = 0; k < besidePhoto; ++k) idGrid->addWidget(makeFact(data.at(k)), k / idCols, k % idCols);
    if (besidePhoto == data.size())   // sem caixa embaixo: o "+ dado" fica aqui mesmo
        idGrid->addWidget(buildAdd(QStringLiteral("data")), besidePhoto / idCols, besidePhoto % idCols, Qt::AlignLeft | Qt::AlignVCenter);
    for (int c = 0; c < idCols; ++c) idGrid->setColumnStretch(c, 1);
    iv->addLayout(idGrid);
    hl->addWidget(idCol, 1, Qt::AlignTop);
    root->addWidget(indented(head));
    root->addSpacing(22);

    if (besidePhoto < data.size()) {
        auto* facts = new QWidget;
        facts->setObjectName(QStringLiteral("shFactsBox"));
        facts->setAttribute(Qt::WA_StyledBackground, true);
        auto* grid = new QGridLayout(facts);
        grid->setContentsMargins(16, 14, 16, 14);
        grid->setHorizontalSpacing(24);
        grid->setVerticalSpacing(12);
        const int cols = page->width() - 2 * hm >= 560 ? 3 : 2;
        int i = 0;
        for (int k = besidePhoto; k < data.size(); ++k, ++i) grid->addWidget(makeFact(data.at(k)), i / cols, i % cols);
        grid->addWidget(buildAdd(QStringLiteral("data")), i / cols, i % cols, Qt::AlignLeft | Qt::AlignVCenter);
        for (int c = 0; c < cols; ++c) grid->setColumnStretch(c, 1);
        root->addWidget(indented(facts));
        root->addSpacing(22);
    }

    const QList<SheetField> secs = fieldsOfKind(QStringLiteral("text"));
    const QString tab = currentTab();
    // a barra de abas gruda no topo enquanto o texto rola
    auto* tabs = new QWidget(page);
    tabs->setObjectName(QStringLiteral("shTabs"));
    tabs->setAttribute(Qt::WA_StyledBackground, true);
    auto* flow = new FlowLayout(tabs, 0);
    flow->setContentsMargins(0, 0, 0, 0);
    const auto addTab = [&](const QString& id, const QString& text) -> QPushButton* {
        auto* b = new QPushButton(text);
        b->setObjectName(QStringLiteral("shTab"));
        b->setProperty("tabId", id);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setProperty("on", id == tab);
        connect(b, &QPushButton::clicked, this, [this, id]() {
            setCurrentTab(id);
            const int y = m_scroll->verticalScrollBar()->value();
            QTimer::singleShot(0, this, [this, y]() {
                rebuild();
                QTimer::singleShot(0, this, [this, y]() { m_scroll->verticalScrollBar()->setValue(y); });
            });
        });
        flow->addWidget(b);
        return b;
    };
    for (const SheetField& f : secs) addTab(f.id, f.label.trimmed().isEmpty() ? tr("Sem título") : f.label.trimmed());
    // na forma Abas, cada artigo do Criador vira uma aba (depois das seções da ficha)
    const bool withArticles = !articleOwner().isEmpty();
    const QList<SheetArticle> arts = withArticles ? sheetArticles() : QList<SheetArticle>();
    for (const SheetArticle& a : arts) {
        QPushButton* b = addTab(QStringLiteral("art:") + a.id, a.name.trimmed().isEmpty() ? tr("Sem título") : a.name.trimmed());
        b->setProperty("art", true);
        b->setToolTip(a.folder.isEmpty() ? tr("Artigo") : tr("Artigo · %1").arg(a.folder));
        if (a.secret) {
            const Colors c = Colors::now();
            b->setIcon(QIcon(lockPixmap(secretColor(c.ink, c.page), 12, devicePixelRatioF())));
            b->setIconSize(QSize(12, 12));
        }
    }
    if (secs.size() + arts.size() > 1) addTab(QStringLiteral("all"), tr("Tudo"));
    if (withArticles) {
        QPushButton* nb = buildNewArticleButton(true);
        nb->setText(tr("+ Artigo"));
        nb->setProperty("inTabs", true);   // mesma altura das abas
        flow->addWidget(nb);
    }
    auto* tabsHolder = new QWidget;
    tabsHolder->installEventFilter(this);
    root->addWidget(indented(tabsHolder));
    m_stickies << Sticky{ tabs, tabsHolder, 0 };
    if (secs.isEmpty() && !withArticles) tabs->hide();
    root->addSpacing(26);

    auto* panel = new QWidget;
    panel->setMaximumWidth(kGripW + 660);
    auto* pv = new QVBoxLayout(panel);
    pv->setContentsMargins(0, 0, 0, 0);
    pv->setSpacing(30);
    for (const SheetField& f : secs)
        if (tab == QLatin1String("all") || f.id == tab) pv->addWidget(buildSection(f));
    for (const SheetArticle& a : arts)
        if (tab == QLatin1String("all") || QStringLiteral("art:") + a.id == tab) pv->addWidget(buildArticle(a, false));
    pv->addWidget(indented(buildAdd(QStringLiteral("text"))), 0, Qt::AlignLeft);
    root->addWidget(panel);
    root->addStretch();
}

// Os que grudam no topo: o widget flutua por cima do lugar que ocupa no layout
// (o "holder", que só reserva o espaço) e desce junto com a rolagem até
// encostar no pé da folha.
void CharacterSheetPanel::updateStickies()
{
    if (!m_page) return;
    const int top = m_scroll->verticalScrollBar()->value();
    for (const Sticky& s : std::as_const(m_stickies)) {
        if (!s.w || !s.holder) continue;
        if (!s.w->isVisibleTo(m_page)) {   // índice sem seções: não reserva espaço
            if (s.holder->height() != 0) s.holder->setFixedHeight(0);
            continue;
        }
        const QRect h(s.holder->mapTo(m_page, QPoint(0, 0)), s.holder->size());
        const int wh = s.w->hasHeightForWidth() ? s.w->heightForWidth(h.width())
                                                 : s.w->sizeHint().height();
        if (s.holder->height() != wh) s.holder->setFixedHeight(wh);   // o layout se ajeita e chama de novo
        int y = qMax(h.y(), top + s.gap);
        y = qMax(h.y(), qMin(y, m_page->height() - wh - s.gap));
        // Mais alto que a tela: grudado, o pé (com o "+ dado") nunca apareceria.
        if (wh + s.gap > m_scroll->viewport()->height()) y = h.y();
        s.w->setGeometry(h.x(), y, h.width(), wh);
        s.w->raise();
    }
    if (m_dropLine) m_dropLine->raise();
}

void CharacterSheetPanel::undoLast()
{
    if (m_undo) {
        m_toast->hide();
        m_toastTimer->stop();
        std::exchange(m_undo, {})();
        return;
    }
    if (!m_removedFields.isEmpty()) m_removedFields.takeLast()();
}

void CharacterSheetPanel::showToast(const QString& text, std::function<void()> undo)
{
    m_undo = std::move(undo);
    m_toastText->setText(text);
    m_toastUndo->setVisible(bool(m_undo));
    m_toast->adjustSize();
    const int pageW = qMin(width(), EditorLayout::pageWidth());
    m_toast->move((pageW - m_toast->width()) / 2, height() - m_toast->height() - 18);
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start(m_undo ? 7000 : 2600);
}

void CharacterSheetPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (elementType() != QStringLiteral("character") || m_fit) {
        QTimer::singleShot(0, this, [this]() {
            if (!m_page || m_itemId.isEmpty() || (elementType() == QStringLiteral("character") && !m_fit)) return;
            const int w = qMin(EditorLayout::pageWidth(), qMax(360, width() - scrollBarRoom()));
            if (m_page->width() == w) return;
            const bool changeStructure = (m_page->width() < 760) != (w < 760)
                || (m_page->width() < 700) != (w < 700);
            if (changeStructure) rebuild();
            else m_page->setFixedWidth(w);
        });
    }
    if (m_toast && m_toast->isVisible()) {
        const int pageW = qMin(width(), EditorLayout::pageWidth());
        m_toast->move((pageW - m_toast->width()) / 2, height() - m_toast->height() - 18);
    }
    QTimer::singleShot(0, this, &CharacterSheetPanel::updateStickies);
}

int CharacterSheetPanel::scrollBarRoom() const
{
    return m_scroll->verticalScrollBar()->sizeHint().width() + 6;
}

// ---------------------------------------------------------------- o menu ⋯

void CharacterSheetPanel::openMenu(const QRect& anchorGlobal)
{
    if (m_itemId.isEmpty()) return;
    QMenu m(this);
    auto* cap = m.addAction(tr("Exibir como"));
    cap->setEnabled(false);
    auto* group = new QActionGroup(&m);
    const QList<QPair<QString, QString>> forms = {
        { kDossie, tr("Dossiê") }, { kInfobox, tr("Infobox") }, { kProntuario, tr("Prontuário") },
        { kRevista, tr("Revista") }, { kAbas, tr("Abas") } };
    for (const auto& form : forms) {
        QAction* a = m.addAction(form.second);
        a->setCheckable(true);
        a->setChecked(layoutId() == form.first);
        group->addAction(a);
        const QString id = form.first;
        connect(a, &QAction::triggered, this, [this, id]() { setLayout(id); });
    }
    if (layoutId() == kRevista && !m_sheet.quote.isEmpty())
        m.addAction(tr("Voltar à fala automática no destaque"), this, [this]() { m_sheet.quote.clear(); commitNow(); rebuild(); });
    m.addSeparator();
    m.addAction(tr("Adicionar dado"), this, [this]() { addField(QStringLiteral("data")); });
    m.addAction(tr("Adicionar seção"), this, [this]() { addField(QStringLiteral("text")); });
    m.addSeparator();
    QMenu* tm = m.addMenu(tr("Usar modelo"));
    const QVector<SheetTemplate> templates = m_templates ? m_templates->forType(elementType()) : QVector<SheetTemplate>();
    if (templates.isEmpty()) {
        tm->setEnabled(false);
    } else {
        for (const SheetTemplate& t : templates) {
            const QString id = t.id;
            tm->addAction(t.name, this, [this, id]() { applyTemplate(id); });
        }
    }
    QAction* save = m.addAction(tr("Salvar como modelo…"), this, [this]() { saveAsTemplate(); });
    save->setEnabled(m_templates != nullptr);
    m.addSeparator();
    m.addAction(tr("Buscar na ficha") + QStringLiteral("\tCtrl+F"), this, [this]() { openFind(); });
    const QSize sz = m.sizeHint();
    m.exec(QPoint(anchorGlobal.right() - sz.width() + 1, anchorGlobal.bottom() + 6));
}

// ---------------------------------------------------------------- arrastar

// A linha mostra onde o campo vai cair: entre seções, entre dados empilhados, ou
// em pé entre dois dados lado a lado.
void CharacterSheetPanel::dragTo(const QPoint& globalPos)
{
    if (!m_page || !m_dropLine) return;
    const QPoint at = m_page->mapFromGlobal(globalPos);
    auto rectOf = [this](const QWidget* w) { return QRect(w->mapTo(m_page, QPoint(0, 0)), w->size()); };
    QRect line;
    bool fact = false;
    for (const auto& f : std::as_const(m_facts)) if (f && f->property("factId").toString() == m_dragId) fact = true;

    if (fact) {
        // o dado mais perto do mouse, primeiro na altura e depois no lado
        int best = -1;
        qint64 bestD = 0;
        for (int i = 0; i < m_facts.size(); ++i) {
            if (!m_facts[i]) continue;
            const QRect r = rectOf(m_facts[i]);
            const int dy = qMax(0, qMax(r.top() - at.y(), at.y() - r.bottom()));
            const int dx = qMax(0, qMax(r.left() - at.x(), at.x() - r.right()));
            const qint64 d = qint64(dy) * 100000 + dx;
            if (best < 0 || d < bestD) { best = i; bestD = d; }
        }
        if (best < 0) return;
        const QWidget* ref = m_facts[best];
        const QRect r = rectOf(ref);
        const bool sideBySide = ref->parentWidget()->width() > ref->width() * 3 / 2;
        if (sideBySide) {
            const bool after = at.x() > r.center().x();
            m_dropIndex = best + (after ? 1 : 0);
            line = QRect(after ? r.right() + 12 : r.left() - 13, r.top(), 2, r.height());
        } else {
            const bool after = at.y() > r.center().y();
            const int gap = ref->objectName() == QStringLiteral("shRow") ? 0 : 6;   // meio do vão entre dois
            m_dropIndex = best + (after ? 1 : 0);
            line = QRect(r.x(), after ? r.bottom() + gap : r.top() - 1 - gap, r.width(), 2);
        }
    } else {
        int idx = m_sections.size();
        for (int i = 0; i < m_sections.size(); ++i)
            if (m_sections[i] && at.y() < rectOf(m_sections[i]).center().y()) { idx = i; break; }
        m_dropIndex = idx;
        if (const QWidget* ref = m_sections.value(qMin(idx, int(m_sections.size()) - 1))) {
            const QRect r = rectOf(ref);
            line = QRect(r.x() + kGripW, idx < m_sections.size() ? r.top() - 15 : r.bottom() + 15, r.width() - kGripW, 2);
        }
    }
    if (!line.isEmpty()) {
        m_dropLine->setFixedSize(line.size());
        m_dropLine->move(line.topLeft());
        m_dropLine->show();
        m_dropLine->raise();
    }
    // Perto da borda, a ficha rola sozinha.
    const QPoint vp = m_scroll->viewport()->mapFromGlobal(globalPos);
    QScrollBar* sb = m_scroll->verticalScrollBar();
    if (vp.y() < 40) sb->setValue(sb->value() - 12);
    else if (vp.y() > m_scroll->viewport()->height() - 40) sb->setValue(sb->value() + 12);
}

void CharacterSheetPanel::dropDragged()
{
    if (m_dropLine) m_dropLine->hide();
    const QString id = std::exchange(m_dragId, QString());
    const int idx = std::exchange(m_dropIndex, -1);
    if (idx >= 0) QTimer::singleShot(0, this, [this, id, idx]() { moveField(id, idx); });
}

// ---------------------------------------------------------------- eventos

bool CharacterSheetPanel::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type t = event->type();
    // Campo de texto sempre reivindica o Ctrl+Z, mesmo sem nada pra desfazer, e
    // aí o campo excluído não voltava. Com o texto sem histórico, ele cede a vez.
    if (t == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(event)->matches(QKeySequence::Undo)
        && (m_undo || !m_removedFields.isEmpty())) {
        auto* line = qobject_cast<QLineEdit*>(watched);
        auto* text = qobject_cast<QTextEdit*>(watched);
        const bool fieldCanUndo = (line && line->isUndoAvailable())
            || (text && text->document()->isUndoAvailable());
        if ((line || text) && !fieldCanUndo) {
            event->ignore();
            return true;
        }
    }
    // Esc fecha a busca local.
    if (watched == m_findInput && t == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) { closeFind(); return true; }
    }
    // Duplo clique no nome: a folha de editar personagem.
    if (t == QEvent::MouseButtonDblClick && watched->property("isName").toBool()) {
        emit editCharacterRequested(m_itemId);
        return true;
    }
    // A folha ou um lugar reservado mudou de tamanho/posição: os grudados acompanham.
    if (t == QEvent::Resize || t == QEvent::Move) {
        bool watch = watched == m_page;
        for (const Sticky& s : std::as_const(m_stickies)) if (s.holder == watched) watch = true;
        if (watch) QTimer::singleShot(0, this, &CharacterSheetPanel::updateStickies);
    }
    // Arrastar seção ou dado pelo ⋮⋮.
    const QString gripFor = watched->property("gripFor").toString();
    if (!gripFor.isEmpty()) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (t == QEvent::MouseButtonPress && me->button() == Qt::LeftButton) {
            m_dragId = gripFor;
            m_dropIndex = -1;
            static_cast<QWidget*>(watched)->setCursor(Qt::ClosedHandCursor);
            return true;
        }
        if (t == QEvent::MouseMove && !m_dragId.isEmpty() && m_page) {
            dragTo(me->globalPosition().toPoint());
            return true;
        }
        if (t == QEvent::MouseButtonRelease && !m_dragId.isEmpty()) {
            static_cast<QWidget*>(watched)->setCursor(Qt::OpenHandCursor);
            dropDragged();
            return true;
        }
    }
    // O rótulo de um dado também é alça (01/01/2027, ideia do Pe): clicar edita, clicar e puxar
    // arrasta. Com o rótulo já em edição, puxar continua selecionando o texto dele.
    const QString labelOf = watched->property("dragLabelFor").toString();
    if (!labelOf.isEmpty()) {
        auto* label = static_cast<QLineEdit*>(watched);
        // O Qt dá o foco antes de entregar o clique: é aqui que se sabe que este clique é o primeiro.
        if (t == QEvent::FocusIn) m_freshLabel = static_cast<QFocusEvent*>(event)->reason() == Qt::MouseFocusReason ? label : nullptr;
        if (t == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            const bool first = m_freshLabel == label || !label->hasFocus();
            m_freshLabel = nullptr;
            m_pressLabel = first && me->button() == Qt::LeftButton ? labelOf : QString();
            m_pressPos = me->globalPosition().toPoint();
        }
        if (t == QEvent::MouseMove && !m_pressLabel.isEmpty()) {
            const QPoint at = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
            if (m_dragId.isEmpty() && m_facts.size() > 1
                && (at - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
                m_dragId = m_pressLabel;
                m_dropIndex = -1;
                label->deselect();
                label->clearFocus();
                label->setCursor(Qt::ClosedHandCursor);
            }
            if (!m_dragId.isEmpty()) dragTo(at);
            return true;
        }
        if (t == QEvent::MouseButtonRelease) {
            m_pressLabel.clear();
            if (!m_dragId.isEmpty()) {
                label->setCursor(Qt::IBeamCursor);
                dropDragged();
                return true;
            }
        }
    }
    // Hover-reveal do × e do ⋮⋮ de cada campo.
    auto* box = qobject_cast<QWidget*>(watched);
    if (box && box->property("fieldBox").toBool() && (t == QEvent::Enter || t == QEvent::Leave)) {
        const bool on = t == QEvent::Enter || box->rect().contains(box->mapFromGlobal(QCursor::pos()));
        for (QWidget* w : box->findChildren<QWidget*>())
            if (w->property("reveal").toBool()) w->setVisible(on || (!m_dragId.isEmpty() && w->property("gripFor").toString() == m_dragId));
    }
    return QWidget::eventFilter(watched, event);
}

// ---------------------------------------------------------------- artigos do Criador (21/12/2026)
//
// A "C" do Lab de 14/12: os artigos extras do personagem (ou objeto) continuam a ficha, como
// seções a mais, com pílulas tracejadas. O texto mora no WorldStore, o mesmo que o Criador de
// Mundos mostra: nada é copiado.


void CharacterSheetPanel::setWorldStore(WorldStore* world)
{
    if (m_world == world) return;
    if (m_world) disconnect(m_world, nullptr, this, nullptr);
    m_world = world;
    if (!m_articleTimer) {
        m_articleTimer = new QTimer(this);
        m_articleTimer->setSingleShot(true);
        m_articleTimer->setInterval(500);
        connect(m_articleTimer, &QTimer::timeout, this, &CharacterSheetPanel::flushArticles);
    }
    if (m_world)
        connect(m_world, &WorldStore::changed, this, &CharacterSheetPanel::syncArticles, Qt::QueuedConnection);
    if (!m_itemId.isEmpty()) rebuild();
}

QString CharacterSheetPanel::articleOwner() const
{
    if (!m_world || m_itemId.isEmpty()) return {};
    const QString type = elementType();
    if (type == QStringLiteral("character")) return WorldStore::ownerKey(WorldStore::Kind::Character, m_itemId);
    if (type == QStringLiteral("object")) return WorldStore::ownerKey(WorldStore::Kind::Item, m_itemId);
    return {};   // cenário mora no Criador como Lugar (território), com artigos próprios
}

QList<CharacterSheetPanel::SheetArticle> CharacterSheetPanel::sheetArticles() const
{
    QList<SheetArticle> out;
    const QString owner = articleOwner();
    if (owner.isEmpty()) return out;
    std::function<void(const QList<WorldStore::ArticleNode>&, const QString&)> walk =
        [&](const QList<WorldStore::ArticleNode>& list, const QString& folder) {
            for (const auto& n : list) {
                if (n.trashedAt) continue;
                if (n.folder) {
                    const QString name = n.name.trimmed().isEmpty() ? tr("Pasta") : n.name.trimmed();
                    walk(n.children, folder.isEmpty() ? name : folder + QStringLiteral(" › ") + name);
                    continue;
                }
                SheetArticle a;
                a.id = n.id;
                a.name = n.name;
                a.folder = folder;
                a.secret = n.secret;
                a.html = n.html;
                // o que ainda não foi gravado vale mais que o do store
                if (m_pendingOwner == owner) {
                    a.html = m_pendingArticleHtml.value(n.id, a.html);
                    a.name = m_pendingArticleName.value(n.id, a.name);
                }
                out.append(a);
            }
        };
    walk(m_world->ownerArticles(owner), QString());
    return out;
}

QString CharacterSheetPanel::articlesSignature() const
{
    QString sig = articleOwner();
    for (const SheetArticle& a : sheetArticles())
        sig += QLatin1Char('\x1f') + a.id + QLatin1Char('\x1e') + a.name + QLatin1Char('\x1e') + a.folder
             + QLatin1Char('\x1e') + (a.secret ? QLatin1Char('1') : QLatin1Char('0')) + QLatin1Char('\x1e') + a.html;
    return sig;
}

void CharacterSheetPanel::flushArticles()
{
    if (m_articleTimer) m_articleTimer->stop();
    if (!m_world || m_pendingOwner.isEmpty()) {
        m_pendingArticleHtml.clear();
        m_pendingArticleName.clear();
        return;
    }
    const QString owner = std::exchange(m_pendingOwner, QString());
    const auto names = std::exchange(m_pendingArticleName, {});
    const auto htmls = std::exchange(m_pendingArticleHtml, {});
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
        const QString n = it.value().trimmed();
        m_world->renameOwnerArticle(owner, it.key(), n.isEmpty() ? tr("Sem título") : n);
    }
    for (auto it = htmls.cbegin(); it != htmls.cend(); ++it)
        m_world->setOwnerArticleHtml(owner, it.key(), it.value());
    // o eco dessa gravação (WorldStore::changed) não deve refazer a ficha embaixo de quem digita
    if (owner == articleOwner()) m_articlesSig = articlesSignature();
}

void CharacterSheetPanel::syncArticles()
{
    if (m_itemId.isEmpty() || !isVisible()) return;
    if (m_articleTimer && m_articleTimer->isActive()) return;   // gravação nossa a caminho
    const QString sig = articlesSignature();
    if (sig == m_articlesSig) return;
    // mudou por outra porta (o Criador): relê sem perder a rolagem
    const int scroll = m_scroll ? m_scroll->verticalScrollBar()->value() : 0;
    rebuild();
    if (m_scroll) QTimer::singleShot(0, this, [this, scroll]() { if (m_scroll) m_scroll->verticalScrollBar()->setValue(scroll); });
}

void CharacterSheetPanel::hideEvent(QHideEvent* event)
{
    flushArticles();
    QWidget::hideEvent(event);
}

QPushButton* CharacterSheetPanel::buildArticlePill(const SheetArticle& a)
{
    const QString name = a.name.trimmed().isEmpty() ? tr("Sem título") : a.name.trimmed();
    auto* b = new QPushButton(a.folder.isEmpty() ? name : a.folder + QStringLiteral(" › ") + name);
    b->setObjectName(QStringLiteral("shArtPill"));
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    b->setProperty("articlePill", a.id);
    b->setProperty("articleFolder", a.folder);
    if (a.secret) {
        const Colors c = Colors::now();
        b->setIcon(QIcon(lockPixmap(secretColor(c.ink, c.page), 12, devicePixelRatioF())));
        b->setIconSize(QSize(12, 12));
        b->setToolTip(tr("Artigo secreto"));
    }
    const QString id = a.id;
    connect(b, &QPushButton::clicked, this, [this, id]() { scrollToArticle(id); });
    return b;
}

QPushButton* CharacterSheetPanel::buildNewArticleButton(bool pill)
{
    auto* b = new QPushButton(tr("+ Novo artigo"));
    b->setObjectName(pill ? QStringLiteral("shArtNew") : QStringLiteral("shAdd"));
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    b->setToolTip(tr("Um texto a mais nesta ficha. Ele também aparece no Criador de Mundos."));
    connect(b, &QPushButton::clicked, this, &CharacterSheetPanel::addArticle);
    return b;
}

// "ARTIGOS", as pílulas tracejadas (uma por artigo, levam até ele) e o "+ Novo artigo".
QWidget* CharacterSheetPanel::buildArticlesHeader(bool withPills)
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);
    auto* kick = new QLabel(tr("Artigos"));
    kick->setObjectName(QStringLiteral("shArtKicker"));
    QFont kf = Tracks::uiFont(10.5, QFont::DemiBold);
    kf.setCapitalization(QFont::AllUppercase);
    kf.setLetterSpacing(QFont::AbsoluteSpacing, 1.3);
    kick->setFont(kf);
    v->addWidget(kick);
    auto* row = new QWidget;
    auto* flow = new FlowLayout(row, 6);
    flow->setContentsMargins(0, 0, 0, 0);
    if (withPills)
        for (const SheetArticle& a : sheetArticles()) flow->addWidget(buildArticlePill(a));
    flow->addWidget(buildNewArticleButton(true));
    v->addWidget(row);
    return w;
}

QWidget* CharacterSheetPanel::buildArticlesBlock(bool kicker, bool withHeader)
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(30);
    if (withHeader) {
        auto* head = new QWidget;
        auto* hv = new QVBoxLayout(head);
        hv->setContentsMargins(0, 6, 0, 0);
        hv->setSpacing(16);
        hv->addWidget(buildRule());
        hv->addWidget(buildArticlesHeader(true));
        v->addWidget(indented(head));
    }
    for (const SheetArticle& a : sheetArticles()) v->addWidget(buildArticle(a, kicker));
    return w;
}

QWidget* CharacterSheetPanel::buildArticle(const SheetArticle& a, bool kicker)
{
    const QString id = a.id;
    const Colors c = Colors::now();
    auto* box = new QWidget;
    box->setProperty("fieldBox", true);
    box->setProperty("articleId", id);
    box->installEventFilter(this);
    auto* g = new QGridLayout(box);
    g->setContentsMargins(kGripW, 0, 0, 0);
    g->setHorizontalSpacing(0);
    g->setVerticalSpacing(6);

    auto* head = new QHBoxLayout;
    head->setSpacing(8);
    auto* title = new QLineEdit(a.name);
    title->setObjectName(QStringLiteral("shSecTitle"));
    title->setPlaceholderText(tr("Título"));
    if (kicker) {
        QFont kf = Tracks::uiFont(11.5, QFont::DemiBold);
        kf.setCapitalization(QFont::AllUppercase);
        kf.setLetterSpacing(QFont::AbsoluteSpacing, 2.2);
        title->setFont(kf);
        title->setProperty("kicker", true);
    } else {
        title->setFont(contentFont(23, QFont::Bold));
    }
    title->setProperty("articleTitleFor", id);
    title->setCursorPosition(0);
    title->setAccessibleName(tr("Título do artigo"));
    fitTitle(title);
    connect(title, &QLineEdit::textEdited, this, [this, id, title](const QString& t) {
        fitTitle(title);
        m_pendingOwner = articleOwner();
        m_pendingArticleName.insert(id, t);
        // a pílula de cima acompanha
        for (auto* p : m_content ? m_content->findChildren<QPushButton*>(QStringLiteral("shArtPill")) : QList<QPushButton*>()) {
            if (p->property("articlePill").toString() != id) continue;
            const QString f = p->property("articleFolder").toString();
            const QString n = t.trimmed().isEmpty() ? tr("Sem título") : t.trimmed();
            p->setText(f.isEmpty() ? n : f + QStringLiteral(" › ") + n);
        }
        for (auto* tb : m_content ? m_content->findChildren<QPushButton*>(QStringLiteral("shTab")) : QList<QPushButton*>())
            if (tb->property("tabId").toString() == QStringLiteral("art:") + id)
                tb->setText(t.trimmed().isEmpty() ? tr("Sem título") : t.trimmed());
        if (m_articleTimer) m_articleTimer->start();
    });
    head->addWidget(title);

    auto* tag = new QLabel(a.folder.isEmpty() ? tr("artigo") : tr("artigo · %1").arg(a.folder));
    tag->setObjectName(QStringLiteral("shArtTag"));
    tag->setFont(Tracks::uiFont(10.5));
    tag->setToolTip(tr("Artigo do Criador de Mundos: o mesmo texto aparece lá"));
    head->addWidget(tag, 0, Qt::AlignVCenter);
    if (a.secret) {
        auto* lock = new QLabel;
        lock->setObjectName(QStringLiteral("shArtLock"));
        lock->setPixmap(lockPixmap(secretColor(c.ink, c.page), 12, devicePixelRatioF()));
        head->addWidget(lock, 0, Qt::AlignVCenter);
        auto* sec = new QLabel(tr("segredo"));
        sec->setObjectName(QStringLiteral("shArtSecret"));
        sec->setFont(Tracks::uiFont(11));
        head->addWidget(sec, 0, Qt::AlignVCenter);
    }
    head->addStretch(1);
    auto* more = new QToolButton;
    more->setObjectName(QStringLiteral("shX"));
    more->setText(QStringLiteral("⋯"));
    more->setToolTip(tr("Opções do artigo"));
    more->setAccessibleName(tr("Opções do artigo"));
    more->setAutoRaise(true);
    more->setCursor(Qt::PointingHandCursor);
    more->setFocusPolicy(Qt::NoFocus);
    makeReveal(more);
    connect(more, &QToolButton::clicked, this, [this, id, more]() {
        openArticleMenu(id, more->mapToGlobal(QPoint(0, more->height())));
    });
    head->addWidget(more);
    g->addLayout(head, 0, 0);

    int row = 1;
    if (a.secret) {
        auto* banner = new QWidget;
        banner->setObjectName(QStringLiteral("shArtBanner"));
        banner->setAttribute(Qt::WA_StyledBackground, true);
        auto* bl = new QHBoxLayout(banner);
        bl->setContentsMargins(12, 7, 12, 7);
        bl->setSpacing(8);
        auto* ic = new QLabel;
        ic->setPixmap(lockPixmap(secretColor(c.ink, c.page), 12, devicePixelRatioF()));
        bl->addWidget(ic);
        auto* txt = new QLabel(tr("Artigo secreto: fica fora das exportações."));
        txt->setObjectName(QStringLiteral("shArtBannerText"));
        txt->setFont(Tracks::uiFont(11.5));
        txt->setWordWrap(true);
        bl->addWidget(txt, 1);
        g->addWidget(banner, row++, 0);
    }

    auto* te = new QTextEdit;
    te->setObjectName(QStringLiteral("shText"));
    te->setLineWrapMode(QTextEdit::WidgetWidth);
    te->setAccessibleName(a.name.trimmed().isEmpty() ? tr("Artigo") : tr("Artigo: %1").arg(a.name.trimmed()));
    const QFont bodyFont = contentFont(17);
    te->document()->setDefaultFont(bodyFont);
    te->setHtml(a.html);
    {
        // Mesma letra das seções da ficha. Os intertítulos do Criador (maiores que o texto) ficam
        // maiores aqui também. Só a tela muda: o artigo só é regravado quando alguém digita nele.
        const qreal pt = 17.0 * 72.0 / qMax(1, logicalDpiY());
        qreal base = 0;
        QHash<qreal, int> sizes;
        for (QTextBlock b = te->document()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().isValid()) sizes[it.fragment().charFormat().fontPointSize()] += it.fragment().length();
        int most = -1;
        for (auto it = sizes.cbegin(); it != sizes.cend(); ++it) if (it.value() > most) { most = it.value(); base = it.key(); }
        QTextCursor cur(te->document());
        for (QTextBlock b = te->document()->begin(); b.isValid(); b = b.next()) {
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment fr = it.fragment();
                if (!fr.isValid()) continue;
                const qreal s = fr.charFormat().fontPointSize();
                QTextCharFormat cf;
                cf.setFontFamilies({ bodyFont.family() });
                cf.setFontPointSize(base > 0 && s > base * 1.1 ? pt * 1.25 : pt);
                cur.setPosition(fr.position());
                cur.setPosition(fr.position() + fr.length(), QTextCursor::KeepAnchor);
                cur.mergeCharFormat(cf);
            }
        }
        QTextCharFormat cf;
        cf.setFontFamilies({ bodyFont.family() });
        cf.setFontPointSize(pt);
        te->setCurrentCharFormat(cf);
        te->document()->setModified(false);
        te->document()->clearUndoRedoStacks();
    }
    te->setPlaceholderText(tr("Escreva aqui…"));
    te->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    te->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    te->document()->setDocumentMargin(2);
    connect(te->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
            te, [te](const QSizeF& s) { te->setFixedHeight(qMax(34, int(s.height()) + 6)); });
    te->setFixedHeight(34);
    connect(te, &QTextEdit::textChanged, this, [this, id, te]() {
        if (!te->document()->isModified()) return;   // a arrumação da letra, acima, não é edição
        m_pendingOwner = articleOwner();
        m_pendingArticleHtml.insert(id, te->document()->isEmpty() ? QString() : te->toHtml());
        if (m_articleTimer) m_articleTimer->start();
    });
    m_textEdits << te;
    m_searchFields << title << te;
    g->addWidget(te, row, 0);
    g->setColumnStretch(0, 1);
    return box;
}

void CharacterSheetPanel::scrollToArticle(const QString& id)
{
    if (!m_content) return;
    for (QWidget* w : m_content->findChildren<QWidget*>()) {
        if (w->property("articleId").toString() != id || !w->isVisibleTo(m_content)) continue;
        // o índice grudado do Prontuário (e a barra de abas) cobre o topo: desconta a altura dele
        int cover = 0;
        for (const Sticky& s : std::as_const(m_stickies))
            if (s.w && s.w->isVisible() && (s.w->objectName() == QStringLiteral("shToc") || s.w->objectName() == QStringLiteral("shTabs")))
                cover = qMax(cover, s.w->height());
        const int y = w->mapTo(m_page, QPoint(0, 0)).y();
        m_scroll->verticalScrollBar()->setValue(y - cover - 14);
        return;
    }
    // Abas: o artigo mora na aba dele
    if (layoutId() == kAbas) {
        setCurrentTab(QStringLiteral("art:") + id);
        rebuild();
    }
}

void CharacterSheetPanel::addArticle()
{
    const QString owner = articleOwner();
    if (owner.isEmpty() || !m_world) return;
    flushArticles();
    const QString id = m_world->addOwnerArticle(owner, QString(), false, tr("Novo artigo"));
    if (id.isEmpty()) return;
    m_focusArticle = id;
    if (layoutId() == kAbas) setCurrentTab(QStringLiteral("art:") + id);
    rebuild();
    showToast(tr("Artigo criado. Ele também aparece no Criador de Mundos."));
}

void CharacterSheetPanel::setArticleSecret(const QString& id, bool secret)
{
    const QString owner = articleOwner();
    if (owner.isEmpty() || !m_world) return;
    flushArticles();
    const int scroll = m_scroll->verticalScrollBar()->value();
    m_world->setOwnerArticleSecret(owner, id, secret);
    rebuild();
    QTimer::singleShot(0, this, [this, scroll]() { m_scroll->verticalScrollBar()->setValue(scroll); });
}

void CharacterSheetPanel::trashArticle(const QString& id)
{
    const QString owner = articleOwner();
    if (owner.isEmpty() || !m_world) return;
    flushArticles();
    QString name;
    for (const SheetArticle& a : sheetArticles()) if (a.id == id) name = a.name.trimmed();
    if (name.isEmpty()) name = tr("Artigo");
    const int scroll = m_scroll->verticalScrollBar()->value();
    if (!m_world->trashOwnerArticle(owner, id)) return;
    if (layoutId() == kAbas && currentTab() == QStringLiteral("art:") + id) setCurrentTab(QString());
    rebuild();
    setFocus();
    QTimer::singleShot(0, this, [this, scroll]() { m_scroll->verticalScrollBar()->setValue(scroll); });
    // Nada é excluído de vez: vai pra Lixeira do Criador, e o aviso desfaz.
    showToast(tr("\"%1\" foi pra Lixeira").arg(name), [this, owner, id]() {
        if (!m_world || owner != articleOwner()) return;
        m_world->restoreOwnerArticle(owner, id);
        rebuild();
    });
}

void CharacterSheetPanel::openArticleMenu(const QString& id, const QPoint& globalPos)
{
    bool secret = false;
    bool found = false;
    for (const SheetArticle& a : sheetArticles()) if (a.id == id) { secret = a.secret; found = true; }
    if (!found) return;
    QMenu m(this);
    m.addAction(secret ? tr("Deixar de ser segredo") : tr("Marcar como segredo"), this,
                [this, id, secret]() { setArticleSecret(id, !secret); });
    m.addSeparator();
    m.addAction(tr("Mover pra Lixeira"), this, [this, id]() { trashArticle(id); });
    m.exec(globalPos);
}
