#include "OutlinePanel.h"
#include "OnboardingTour.h"
#include "SheetDialogs.h"
#include "DialogueStore.h"
#include "DocPreview.h"
#include "ElementsStore.h"
#include "ProjectModel.h"
#include "Theme.h"
#include "WordCounter.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QSet>
#include <QShowEvent>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QVBoxLayout>

#include <algorithm>

using OutlineDraw::Colors;

namespace {

// Corpo da gaveta de leitura. O manuscrito costuma estar em 16pt (tamanho de
// página); numa coluna de 400px isso quebra a linha a cada cinco palavras.
constexpr int kPreviewFontPt = 13;   // mesmo padrão do preview do RefMenu

// Quanto de prévia cabe sem o texto ser cortado no meio: o cartão do mouse
// mostra umas quatro linhas, o de cena três.
constexpr int kChapterPreviewChars = 220;
constexpr int kScenePreviewChars = 120;

constexpr int kHoverShowMs = 120;    // o mouse tem que PARAR no bloco
constexpr int kHoverHideMs = 180;    // tempo de levar o mouse até o cartão

QString groupNumber(int n) { return QLocale().toString(n); }

QPixmap olIcon(const QString& kind, const QColor& c, int px = 16)
{
    const qreal dpr = 2.0;
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(px / 16.0, px / 16.0);
    p.setPen(QPen(c, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath path;
    if (kind == QLatin1String("close")) {
        path.moveTo(4, 4); path.lineTo(12, 12); path.moveTo(12, 4); path.lineTo(4, 12);
    } else if (kind == QLatin1String("left")) {
        path.moveTo(10, 3.5); path.lineTo(5.5, 8); path.lineTo(10, 12.5);
    } else if (kind == QLatin1String("right")) {
        path.moveTo(6, 3.5); path.lineTo(10.5, 8); path.lineTo(6, 12.5);
    } else if (kind == QLatin1String("down")) {
        path.moveTo(4.5, 6.5); path.lineTo(8, 10); path.lineTo(11.5, 6.5);
    }
    p.drawPath(path);
    return pm;
}

QIcon olIconSet(const QString& kind, const QColor& normal, const QColor& disabled)
{
    QIcon icon;
    icon.addPixmap(olIcon(kind, normal), QIcon::Normal);
    icon.addPixmap(olIcon(kind, disabled), QIcon::Disabled);
    return icon;
}

QString menuQss(const Colors& c)
{
    return Theme::qss(QStringLiteral(R"(
        QMenu { background: %1; border: 1px solid %2; border-radius: @radius-control; padding: 4px; }
        QMenu::item { color: %3; padding: 6px 14px 6px 10px; border-radius: @radius-item; font-size: 12px; }
        QMenu::item:selected { background: %4; color: %5; }
        QMenu::item:disabled { color: %6; }
        QMenu::separator { height: 1px; background: %2; margin: 4px 6px; }
        QMenu::indicator { width: 12px; height: 12px; }
    )")).arg(c.panel.name(), c.edge2.name(), c.soft.name(),
             Tracks::alpha(c.ink, 0.09).name(QColor::HexArgb), c.bright.name(), c.dim.name());
}

QString buttonQss(const Colors& c)
{
    return QStringLiteral(
        "QPushButton#olBtn { background: transparent; color: %1; border: 1px solid %2; border-radius: 6px;"
        " padding: 4px 10px; font-size: 12px; min-height: 18px; }"
        "QPushButton#olBtn:hover { border-color: %3; color: %4; }")
        .arg(c.soft.name(), c.edge2.name(), c.accent.name(), c.bright.name());
}

QToolButton* iconButton(QWidget* parent, const QString& tip)
{
    auto* b = new QToolButton(parent);
    b->setObjectName(QStringLiteral("olIcon"));
    b->setFixedSize(28, 28);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    b->setToolTip(tip);
    return b;
}

} // namespace

// ---------------------------------------------------------------------------
// Construção
// ---------------------------------------------------------------------------

OutlinePanel::OutlinePanel(ProjectModel* model, QWidget* parent)
    : QWidget(parent, Qt::Window)
    , m_model(model)
{
    setObjectName(QStringLiteral("outlinePanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle(tr("Outline"));
    setFocusPolicy(Qt::StrongFocus);
    resize(1400, 820);

    buildUi();

    if (m_model) {
        connect(m_model, &ProjectModel::chaptersChanged, this, &OutlinePanel::scheduleRebuild);
        connect(m_model, &ProjectModel::manuscriptsChanged, this, &OutlinePanel::scheduleRebuild);
        connect(m_model, &ProjectModel::loaded, this, [this]() {
            m_msId.clear();
            m_curId.clear();
            m_previewChapterId.clear();
            m_previewCache.clear();
            m_avatarCache.clear();
            setReadingOpen(false);
            scheduleRebuild();
        });
    }
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &OutlinePanel::applyTheme);

    applyTheme();
    rebuild();
}

void OutlinePanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // --- barra de cima -----------------------------------------------------
    m_top = new QWidget(this);
    m_top->setObjectName(QStringLiteral("olTop"));
    m_top->setAttribute(Qt::WA_StyledBackground);
    m_top->setFixedHeight(48);
    auto* top = new QHBoxLayout(m_top);
    top->setContentsMargins(16, 0, 12, 0);
    top->setSpacing(8);

    m_topTitle = new QLabel(tr("Outline"), m_top);
    m_topTitle->setObjectName(QStringLiteral("olTitle"));
    top->addWidget(m_topTitle);
    top->addSpacing(4);

    m_msBtn = new QToolButton(m_top);
    m_msBtn->setObjectName(QStringLiteral("olMs"));
    m_msBtn->setPopupMode(QToolButton::InstantPopup);
    m_msBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_msBtn->setLayoutDirection(Qt::RightToLeft);   // chevron à direita
    m_msBtn->setCursor(Qt::PointingHandCursor);
    m_msBtn->setFocusPolicy(Qt::NoFocus);
    m_msBtn->setToolTip(tr("Qual livro"));
    m_msBtn->setMenu(new QMenu(m_msBtn));
    connect(m_msBtn->menu(), &QMenu::aboutToShow, this, &OutlinePanel::rebuildManuscriptMenu);
    top->addWidget(m_msBtn);
    top->addStretch(1);

    m_stats = new QLabel(m_top);
    m_stats->setObjectName(QStringLiteral("olStats"));
    top->addWidget(m_stats);
    top->addSpacing(6);

    auto* tipsBtn = iconButton(m_top, tr("Passo a passo do Outline"));
    tipsBtn->setText(QStringLiteral("?"));
    top->addWidget(tipsBtn);
    connect(tipsBtn, &QToolButton::clicked, this, &OutlinePanel::tipsRequested);

    m_closeBtn = iconButton(m_top, tr("Fechar"));
    top->addWidget(m_closeBtn);
    connect(m_closeBtn, &QToolButton::clicked, this, [this]() { close(); });
    root->addWidget(m_top);

    // --- corpo: régua + capítulo | gaveta de leitura ----------------------
    auto* body = new QWidget(this);
    auto* bodyL = new QHBoxLayout(body);
    bodyL->setContentsMargins(0, 0, 0, 0);
    bodyL->setSpacing(0);

    m_main = new QWidget(body);
    m_main->setObjectName(QStringLiteral("olMain"));
    m_main->setAttribute(Qt::WA_StyledBackground);
    auto* mainL = new QVBoxLayout(m_main);
    mainL->setContentsMargins(0, 0, 0, 0);
    mainL->setSpacing(0);

    // A régua mora numa faixa que rola só na horizontal: cada bloco tem um
    // mínimo (o título inteiro); se o livro não cabe, rola em vez de espremer.
    m_rulerScroll = new QScrollArea(m_main);
    m_rulerScroll->setObjectName(QStringLiteral("olRulerScroll"));
    m_rulerScroll->setWidgetResizable(true);
    m_rulerScroll->setFrameShape(QFrame::NoFrame);
    m_rulerScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rulerScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_rulerScroll->setFocusPolicy(Qt::NoFocus);
    m_ruler = new OutlineRuler(m_rulerScroll);
    m_rulerScroll->setWidget(m_ruler);
    m_rulerScroll->viewport()->installEventFilter(this);
    connect(m_rulerScroll->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        hideHoverCard();
        m_ruler->update();   // rótulo e legenda ficam presos à parte visível
    });
    connect(m_rulerScroll->horizontalScrollBar(), &QScrollBar::rangeChanged, this, &OutlinePanel::fitRulerScroll);
    mainL->addWidget(m_rulerScroll);
    auto* sep = new QWidget(m_main);
    sep->setObjectName(QStringLiteral("olSep"));
    sep->setAttribute(Qt::WA_StyledBackground);
    sep->setFixedHeight(1);
    mainL->addWidget(sep);

    m_scroll = new QScrollArea(m_main);
    m_scroll->setObjectName(QStringLiteral("olScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setFocusPolicy(Qt::NoFocus);

    m_detail = new QWidget(m_scroll);
    m_detail->setObjectName(QStringLiteral("olDetail"));
    auto* detL = new QVBoxLayout(m_detail);
    detL->setContentsMargins(18, 12, 18, 30);
    detL->setSpacing(12);

    auto* head = new QHBoxLayout();
    head->setContentsMargins(0, 0, 0, 0);
    head->setSpacing(10);
    m_prevBtn = iconButton(m_detail, tr("Capítulo anterior (←)"));
    m_unitLbl = new QLabel(m_detail);
    m_unitLbl->setFont(Tracks::monoFont(11));
    m_chTitle = new QPushButton(m_detail);
    m_chTitle->setObjectName(QStringLiteral("olChTitle"));
    m_chTitle->setFont(Tracks::serifFont(18, QFont::DemiBold));
    m_chTitle->setCursor(Qt::PointingHandCursor);
    m_chTitle->setFocusPolicy(Qt::NoFocus);
    m_chTitle->setToolTip(tr("Ler o capítulo"));
    m_edTag = new QLabel(tr("✎ no editor"), m_detail);
    m_edTag->setFont(Tracks::monoFont(11));
    m_countLbl = new QLabel(m_detail);
    m_countLbl->setFont(Tracks::monoFont(11));
    m_nextBtn = iconButton(m_detail, tr("Próximo capítulo (→)"));
    head->addWidget(m_prevBtn);
    head->addWidget(m_unitLbl);
    head->addWidget(m_chTitle);
    head->addWidget(m_edTag);
    head->addWidget(m_countLbl);
    head->addWidget(m_nextBtn);
    head->addStretch(1);
    detL->addLayout(head);

    m_grid = new OutlineSceneGrid(m_detail);
    detL->addWidget(m_grid);
    detL->addStretch(1);
    m_scroll->setWidget(m_detail);
    m_scroll->viewport()->installEventFilter(this);
    mainL->addWidget(m_scroll, 1);
    bodyL->addWidget(m_main, 1);

    // A gaveta: o contêiner anima a própria largura (0 ↔ 400) e a leitura
    // fica encostada na borda direita dele, entrando da direita (como a
    // Timeline faz com o painel do evento).
    m_readHolder = new QWidget(body);
    m_readHolder->setFixedWidth(0);
    m_readHolder->installEventFilter(this);
    m_reader = new QWidget(m_readHolder);
    m_reader->setObjectName(QStringLiteral("olReader"));
    m_reader->setAttribute(Qt::WA_StyledBackground);
    m_readerW = clampReaderW(QSettings().value(QStringLiteral("ui/outlinePanel/readerWidth"), 400).toInt());
    m_reader->setFixedWidth(m_readerW);
    bodyL->addWidget(m_readHolder);
    m_readAnim = new QVariantAnimation(this);
    m_readAnim->setDuration(220);
    m_readAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_readAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_readHolder->setFixedWidth(v.toInt());
    });

    auto* rl = new QVBoxLayout(m_reader);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(0);
    m_readHead = new QWidget(m_reader);
    m_readHead->setObjectName(QStringLiteral("olReadHead"));
    m_readHead->setAttribute(Qt::WA_StyledBackground);
    auto* hl = new QVBoxLayout(m_readHead);
    hl->setContentsMargins(18, 12, 12, 12);
    hl->setSpacing(0);
    auto* urow = new QHBoxLayout();
    urow->setContentsMargins(0, 0, 0, 0);
    urow->setSpacing(8);
    m_rUnit = new QLabel(m_readHead);
    m_rUnit->setFont(Tracks::uiFont(12));
    m_rEdTag = new QLabel(tr("✎ no editor"), m_readHead);
    m_rEdTag->setFont(Tracks::monoFont(11));
    m_rClose = iconButton(m_readHead, tr("Fechar (Esc)"));
    urow->addWidget(m_rUnit);
    urow->addWidget(m_rEdTag);
    urow->addStretch(1);
    urow->addWidget(m_rClose);
    hl->addLayout(urow);
    m_rTitle = new QLabel(m_readHead);
    m_rTitle->setFont(Tracks::serifFont(22, QFont::DemiBold));
    m_rTitle->setWordWrap(true);
    hl->addSpacing(2);
    hl->addWidget(m_rTitle);
    m_rMeta = new OutlineMetaRow(m_readHead);
    hl->addSpacing(8);
    hl->addWidget(m_rMeta);
    auto* arow = new QHBoxLayout();
    arow->setContentsMargins(0, 0, 0, 0);
    arow->setSpacing(8);
    m_rOpen = new QPushButton(tr("Abrir no editor"), m_readHead);
    m_rMore = new QPushButton(QStringLiteral("⋯"), m_readHead);
    m_rMore->setToolTip(tr("Mais opções"));
    for (QPushButton* b : { m_rOpen, m_rMore }) {
        b->setObjectName(QStringLiteral("olBtn"));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        arow->addWidget(b);
    }
    arow->addStretch(1);
    hl->addSpacing(10);
    hl->addLayout(arow);
    rl->addWidget(m_readHead);

    auto* pvWrap = new QWidget(m_reader);
    auto* pvl = new QVBoxLayout(pvWrap);
    pvl->setContentsMargins(22, 14, 10, 0);
    pvl->setSpacing(0);
    m_preview = new QTextBrowser(pvWrap);
    m_preview->setFrameShape(QFrame::NoFrame);
    m_preview->setOpenExternalLinks(false);
    m_preview->setOpenLinks(false);
    pvl->addWidget(m_preview);
    rl->addWidget(pvWrap, 1);

    // Alça na borda esquerda da leitura: arrasta pra alargar ou estreitar.
    m_readGrip = new QWidget(m_reader);
    m_readGrip->setObjectName(QStringLiteral("olGrip"));
    m_readGrip->setAttribute(Qt::WA_StyledBackground);
    m_readGrip->setCursor(Qt::SizeHorCursor);
    m_readGrip->setToolTip(tr("Arraste para mudar a largura da leitura"));
    m_readGrip->installEventFilter(this);
    m_readGrip->setGeometry(0, 0, 6, 2000);
    m_readGrip->raise();

    root->addWidget(body, 1);

    // --- cartão do capítulo no mouse --------------------------------------
    m_hover = new OutlineHoverCard(this);
    m_hover->hide();
    m_hoverShow = new QTimer(this);
    m_hoverShow->setSingleShot(true);
    m_hoverHide = new QTimer(this);
    m_hoverHide->setSingleShot(true);
    connect(m_hoverShow, &QTimer::timeout, this, [this]() { showHoverCard(m_hoverPending); });
    connect(m_hoverHide, &QTimer::timeout, this, &OutlinePanel::hideHoverCard);
    connect(m_hover, &OutlineHoverCard::entered, m_hoverHide, &QTimer::stop);
    connect(m_hover, &OutlineHoverCard::left, this, [this]() { m_hoverHide->start(kHoverHideMs); });
    connect(m_hover, &OutlineHoverCard::readRequested, this, [this]() {
        const QString id = m_hover->card().chapterId;
        hideHoverCard();
        openReading(id, -1);
    });
    connect(m_hover, &OutlineHoverCard::openRequested, this, [this]() {
        const QString id = m_hover->card().chapterId;
        hideHoverCard();
        emit openRequested(activeManuscriptId(), id, -1);
    });
    connect(m_hover, &OutlineHoverCard::menuRequested, this, [this](const QPoint& pos) {
        const QString id = m_hover->card().chapterId;
        hideHoverCard();
        showCardMenu(id, -1, pos);
    });

    // --- régua -------------------------------------------------------------
    connect(m_ruler, &OutlineRuler::hovered, this, &OutlinePanel::onRulerHover);
    connect(m_ruler, &OutlineRuler::picked, this, [this](int i) {
        hideHoverCard();
        setCurrent(i);
    });
    connect(m_ruler, &OutlineRuler::menuRequested, this, [this](int i, const QPoint& pos) {
        hideHoverCard();
        if (i >= 0 && i < m_chapters.size()) showCardMenu(m_chapters.at(i).card.chapterId, -1, pos);
    });
    connect(m_ruler, &OutlineRuler::dragStarted, this, &OutlinePanel::hideHoverCard);
    connect(m_ruler, &OutlineRuler::edgeScrollRequested, this, [this](int dx) {
        QScrollBar* hb = m_rulerScroll->horizontalScrollBar();
        hb->setValue(hb->value() + dx);
    });
    connect(m_ruler, &OutlineRuler::chapterDropped, this, [this](const QString& id, int insert) {
        int src = -1;
        for (int i = 0; i < m_chapters.size(); ++i)
            if (m_chapters.at(i).card.chapterId == id) { src = i; break; }
        // Soltar no próprio lugar (ou logo depois dele) não é movimento.
        if (src >= 0 && (insert == src || insert == src + 1)) return;
        emit reorderChapterRequested(id, insert);
    });
    connect(m_ruler, &OutlineRuler::sceneDropped, this, [this](const QString& src, int idx, int target) {
        if (target < 0 || target >= m_chapters.size()) return;
        const OutlineChapterData& dst = m_chapters.at(target);
        if (dst.card.chapterId == src) return;
        // Na régua não há posição: a cena entra no fim do capítulo.
        emit moveSceneToChapterRequested(src, idx, dst.card.chapterId, dst.scenes.size());
    });

    // --- capítulo e grade ---------------------------------------------------
    connect(m_prevBtn, &QToolButton::clicked, this, [this]() { setCurrent(currentIndex() - 1); });
    connect(m_nextBtn, &QToolButton::clicked, this, [this]() { setCurrent(currentIndex() + 1); });
    connect(m_chTitle, &QPushButton::clicked, this, [this]() {
        if (m_curId.isEmpty()) return;
        if (m_previewChapterId == m_curId && m_previewSceneIndex < 0 && m_readHolder->maximumWidth() > 0)
            closeReading();
        else
            openReading(m_curId, -1);
    });
    connect(m_grid, &OutlineSceneGrid::cardClicked, this, [this](int i) {
        const int cur = currentIndex();
        if (cur < 0) return;
        const OutlineChapterData& d = m_chapters.at(cur);
        const int scene = d.scenes.isEmpty() ? -1 : i;
        const bool same = m_previewChapterId == d.card.chapterId && m_previewSceneIndex == scene
                          && m_readHolder->maximumWidth() > 0;
        if (same) closeReading();
        else openReading(d.card.chapterId, scene);
    });
    connect(m_grid, &OutlineSceneGrid::cardMenuRequested, this, [this](int i, const QPoint& pos) {
        const int cur = currentIndex();
        if (cur < 0) return;
        const OutlineChapterData& d = m_chapters.at(cur);
        showCardMenu(d.card.chapterId, d.scenes.isEmpty() ? -1 : i, pos);
    });
    connect(m_grid, &OutlineSceneGrid::emptyClicked, this, &OutlinePanel::closeReading);
    connect(m_grid, &OutlineSceneGrid::dragStarted, this, &OutlinePanel::hideHoverCard);
    connect(m_grid, &OutlineSceneGrid::sceneDropped, this, [this](const QString& src, int idx, int at) {
        if (m_curId.isEmpty() || idx < 0) return;
        if (src == m_curId) {
            if (at == idx || at == idx + 1) return;
            emit reorderSceneRequested(m_curId, idx, at);
        } else {
            emit moveSceneToChapterRequested(src, idx, m_curId, at);
        }
    });

    // --- gaveta ----------------------------------------------------------------
    connect(m_rClose, &QToolButton::clicked, this, &OutlinePanel::closeReading);
    connect(m_rOpen, &QPushButton::clicked, this, [this]() {
        if (m_previewChapterId.isEmpty()) return;
        emit openRequested(activeManuscriptId(), m_previewChapterId, m_previewSceneIndex);
    });
    connect(m_rMore, &QPushButton::clicked, this, [this]() {
        if (m_previewChapterId.isEmpty()) return;
        showCardMenu(m_previewChapterId, m_previewSceneIndex,
                     m_rMore->mapToGlobal(QPoint(0, m_rMore->height() + 4)));
    });
}

// ---------------------------------------------------------------------------
// Fontes de dados
// ---------------------------------------------------------------------------

void OutlinePanel::setWordCounter(WordCounter* counter)
{
    if (m_wordCounter == counter) return;
    m_wordCounter = counter;
    if (m_wordCounter) {
        connect(m_wordCounter, &WordCounter::countsChanged, this, [this]() {
            // Só com a janela aberta: as contagens mudam a cada digitada.
            if (isVisible()) scheduleRebuild();
        });
    }
    scheduleRebuild();
}

void OutlinePanel::setDialogueStore(DialogueStore* store)
{
    if (m_dialogueStore == store) return;
    m_dialogueStore = store;
    scheduleRebuild();
}

void OutlinePanel::setElementsStore(ElementsStore* store)
{
    if (m_elementsStore == store) return;
    m_elementsStore = store;
    scheduleRebuild();
}

void OutlinePanel::setProjectRoot(const QString& root)
{
    m_projectRoot = root;
    if (m_preview && !root.isEmpty()) {
        // Sem isto, imagem referenciada por caminho relativo no HTML salvo não
        // resolve e o documento aparece com buraco no lugar dela.
        m_preview->setSearchPaths({ root, root + QStringLiteral("/content/images") });
    }
}

void OutlinePanel::setEditorLocation(const QString& manuscriptId, const QString& chapterId, int sceneIndex)
{
    if (m_editorMsId == manuscriptId && m_editorChapterId == chapterId && m_editorScene == sceneIndex) return;
    m_editorMsId = manuscriptId;
    m_editorChapterId = chapterId;
    m_editorScene = sceneIndex;
    if (isVisible()) scheduleRebuild();
}

QString OutlinePanel::activeManuscriptId() const
{
    if (!m_model) return QString();
    auto exists = [this](const QString& id) {
        if (id.isEmpty()) return false;
        for (const auto& ms : m_model->manuscripts())
            if (ms.id == id) return true;
        return false;
    };
    if (exists(m_msId)) return m_msId;
    if (exists(m_editorMsId)) return m_editorMsId;
    return m_model->activeManuscriptId();
}

void OutlinePanel::rebuildManuscriptMenu()
{
    QMenu* menu = m_msBtn ? m_msBtn->menu() : nullptr;
    if (!menu || !m_model) return;
    menu->clear();
    const QString cur = activeManuscriptId();
    for (const auto& ms : m_model->manuscripts()) {
        QAction* a = menu->addAction(m_model->manuscriptEffectiveTitle(ms.id));
        a->setCheckable(true);
        a->setChecked(ms.id == cur);
        const QString id = ms.id;
        connect(a, &QAction::triggered, this, [this, id]() {
            if (id == activeManuscriptId()) return;
            m_msId = id;
            m_curId.clear();
            closeReading();
            hideHoverCard();
            rebuild();
        });
    }
}

void OutlinePanel::scheduleRebuild()
{
    if (m_rebuildScheduled) return;
    m_rebuildScheduled = true;
    QTimer::singleShot(0, this, [this]() {
        m_rebuildScheduled = false;
        rebuild();
    });
}

QString OutlinePanel::previewText(const QString& linkKey, int words, int maxChars) const
{
    if (!m_docTextResolver || linkKey.isEmpty()) return QString();

    const QString cacheKey = linkKey + QLatin1Char('#') + QString::number(words)
                           + QLatin1Char('#') + QString::number(maxChars);
    const auto hit = m_previewCache.constFind(cacheKey);
    if (hit != m_previewCache.constEnd()) return hit.value();

    QString text = m_docTextResolver(linkKey).simplified();
    // Corta numa fronteira de palavra e fecha com reticências.
    if (text.size() > maxChars) {
        int cut = text.lastIndexOf(QLatin1Char(' '), maxChars);
        if (cut < maxChars / 2) cut = maxChars;   // palavra gigante: corta seco
        text = text.left(cut).trimmed() + QStringLiteral("…");
    }
    // A contagem de palavras na chave invalida sozinha quando o texto muda;
    // esvaziar de vez em quando segura o tamanho em projeto grande.
    if (m_previewCache.size() > 400) m_previewCache.clear();
    m_previewCache.insert(cacheKey, text);
    return text;
}

void OutlinePanel::tallyDialogues()
{
    m_dlgScene.clear();
    m_dlgChapter.clear();
    if (!m_dialogueStore) return;
    // Mesma regra do DialogueStore::dialogueWordsForChapter (fala sem a tag,
    // contada como o WordCounter conta), senão a proporção não fecharia.
    for (const auto& dlg : m_dialogueStore->dialogues()) {
        const int w = WordCounter::countWordsInPlain(dlg.spokenText());
        auto& s = m_dlgScene[dlg.chapterId + QLatin1Char('|') + QString::number(dlg.sceneIndex)];
        s.first += 1;
        s.second += w;
        auto& c = m_dlgChapter[dlg.chapterId];
        c.first += 1;
        c.second += w;
    }
}

void OutlinePanel::rebuildCast(const QString& manuscriptId)
{
    m_castInfo.clear();
    if (!m_elementsStore || !m_model) return;

    // Presença: em quantos capítulos/cenas a pessoa aparece no livro.
    QHash<QString, int> presence;
    auto count = [&](const QString& docKey) {
        for (const QString& id : m_elementsStore->docElementIds(docKey)) presence[id] += 1;
    };
    for (const Chapter* ch : m_model->orderedChaptersForManuscript(manuscriptId)) {
        if (!ch) continue;
        if (ch->scenes.isEmpty()) count(ElementsStore::elementDocKeyForChapter(manuscriptId, ch->id));
        for (const Scene& sc : ch->scenes)
            count(ElementsStore::elementDocKeyForScene(manuscriptId, ch->id, sc.id));
        if (!ch->scenes.isEmpty()) {
            // quem só foi marcado no capítulo (não em cena) também conta
            for (const QString& id : m_elementsStore->docElementIds(
                     ElementsStore::elementDocKeyForChapter(manuscriptId, ch->id)))
                if (!presence.contains(id)) presence[id] = 1;
        }
    }

    QList<const Element*> cast;
    for (auto it = presence.constBegin(); it != presence.constEnd(); ++it) {
        const Element* el = m_elementsStore->findElement(it.key());
        // Só gente: cenário e objeto também moram no ElementsStore.
        if (el && el->type == QStringLiteral("character")) cast << el;
    }
    std::sort(cast.begin(), cast.end(), [&](const Element* a, const Element* b) {
        const int pa = presence.value(a->id), pb = presence.value(b->id);
        if (pa != pb) return pa > pb;
        return a->name.localeAwareCompare(b->name) < 0;
    });

    // Mesma regra de cor da Timeline: narrador (ou o mais presente) no
    // destaque, antagonista no perigo, o resto na paleta do tema pela ordem.
    const Tracks::Palette pal = Tracks::Palette::onPanels();
    const bool hasNarrator = std::any_of(cast.begin(), cast.end(), [](const Element* e) { return e->narrator; });
    auto isAntagonist = [](const Element* e) { return e->role.contains(QStringLiteral("ANTAG"), Qt::CaseInsensitive); };
    const bool hasAntagonist = std::any_of(cast.begin(), cast.end(), isAntagonist);
    QList<QColor> palette = { pal.warning, pal.info, pal.success };
    if (!hasAntagonist) palette << pal.danger;
    int ci = 0;
    bool accentUsed = false, dangerUsed = false;
    for (int i = 0; i < cast.size(); ++i) {
        const Element* e = cast.at(i);
        CastInfo info;
        info.presence = presence.value(e->id);
        info.ch.id = e->id;
        info.ch.name = e->name.isEmpty() ? tr("(sem nome)") : e->name;
        if (!accentUsed && (e->narrator || (!hasNarrator && i == 0))) { info.ch.color = pal.accent; accentUsed = true; }
        else if (!dangerUsed && isAntagonist(e)) { info.ch.color = pal.danger; dangerUsed = true; }
        else if (ci < palette.size()) info.ch.color = palette.at(ci++);
        else {
            uint h = 0;
            for (const QChar c : e->id) h = h * 131u + c.unicode();
            info.ch.color = QColor::fromHsv(int(h % 360), 150, 210);
        }
        if (!e->image.isEmpty()) {
            const QString key = e->id + QLatin1Char(':') + QString::number(e->image.size());
            auto it = m_avatarCache.constFind(key);
            if (it == m_avatarCache.constEnd()) {
                const int comma = e->image.indexOf(QLatin1Char(','));
                QImage img = QImage::fromData(QByteArray::fromBase64(e->image.mid(comma + 1).toLatin1()));
                if (!img.isNull()) img = img.scaled(64, 64, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                it = m_avatarCache.insert(key, img);
            }
            info.ch.avatar = it.value();
        }
        m_castInfo.insert(e->id, info);
    }
}

QList<Tracks::Character> OutlinePanel::castForDoc(const QString& docKey) const
{
    if (!m_elementsStore || docKey.isEmpty()) return {};
    QList<const CastInfo*> found;
    for (const QString& id : m_elementsStore->docElementIds(docKey)) {
        auto it = m_castInfo.constFind(id);
        if (it != m_castInfo.constEnd()) found << &it.value();
    }
    std::sort(found.begin(), found.end(), [](const CastInfo* a, const CastInfo* b) {
        if (a->presence != b->presence) return a->presence > b->presence;
        return a->ch.name.localeAwareCompare(b->ch.name) < 0;
    });
    QList<Tracks::Character> out;
    for (const CastInfo* c : found) out << c->ch;
    return out;
}

OutlineCardData OutlinePanel::buildChapterCard(const Chapter& chapter, int position, int count,
                                               bool plainNumbering) const
{
    OutlineCardData d;
    d.chapterId = chapter.id;
    d.sceneIndex = -1;
    const QString label = m_model ? m_model->chapterDisplayLabel(chapter) : chapter.title;
    // "CAPÍTULO 3 DE 13" só quando todo o livro é de capítulos comuns; com
    // prólogo/interlúdio no meio, "de 13" não fecharia com o número.
    d.unit = (plainNumbering ? tr("%1 de %2").arg(label).arg(count) : label).toUpper();
    Q_UNUSED(position);
    d.number = m_model ? m_model->chapterNumberLabel(chapter) : QString();
    d.title = chapter.title.trimmed().isEmpty() ? label : chapter.title.trimmed();
    d.summary = chapter.summary;
    d.statusId = chapter.status;
    d.statusLabel = ProjectModel::findWorkStatusLabel(chapter.status);
    d.statusColor = ProjectModel::findWorkStatusColor(chapter.status);
    d.timeMarker = chapter.timeMarker;
    d.povOther = chapter.povOther;
    d.words = m_wordCounter ? m_wordCounter->countChapter(chapter.id) : 0;

    // Sem descrição escrita, o começo do próprio capítulo. O Outline tem que
    // servir pra quem nunca preenche formulário, que é o uso normal.
    if (d.summary.isEmpty()) {
        d.summary = previewText(QStringLiteral("ch:") + chapter.id, d.words, kChapterPreviewChars);
        d.summaryIsPreview = !d.summary.isEmpty();
    }
    if (m_dialogueStore) {
        const auto t = m_dlgChapter.value(chapter.id);
        d.dialogues = t.first;
        d.dialogueWords = t.second;
    }
    // Elenco do capítulo inteiro: quem foi marcado nele ou em qualquer cena.
    QList<Tracks::Character> cast = castForDoc(
        ElementsStore::elementDocKeyForChapter(chapter.manuscriptId, chapter.id));
    for (const Scene& sc : chapter.scenes) {
        for (const auto& c : castForDoc(ElementsStore::elementDocKeyForScene(chapter.manuscriptId, chapter.id, sc.id))) {
            const bool has = std::any_of(cast.begin(), cast.end(), [&](const Tracks::Character& x) { return x.id == c.id; });
            if (!has) cast << c;
        }
    }
    std::stable_sort(cast.begin(), cast.end(), [this](const Tracks::Character& a, const Tracks::Character& b) {
        return m_castInfo.value(a.id).presence > m_castInfo.value(b.id).presence;
    });
    d.cast = cast;
    return d;
}

OutlineCardData OutlinePanel::buildSceneCard(const Chapter& chapter, int sceneIndex, bool withSummary) const
{
    OutlineCardData d;
    if (sceneIndex < 0 || sceneIndex >= chapter.scenes.size()) return d;
    const Scene& sc = chapter.scenes.at(sceneIndex);

    d.chapterId = chapter.id;
    d.sceneIndex = sceneIndex;
    d.unit = tr("Cena %1").arg(sceneIndex + 1).toUpper();
    d.title = sc.title.trimmed();
    d.statusId = sc.status;
    d.statusLabel = ProjectModel::findWorkStatusLabel(sc.status);
    d.statusColor = ProjectModel::findWorkStatusColor(sc.status);
    d.timeMarker = sc.timeMarker;
    d.povOther = sc.povOther;
    d.words = m_wordCounter ? m_wordCounter->countScene(chapter.id, sceneIndex) : 0;

    if (withSummary) {
        // Texto da própria cena primeiro; sem texto, a descrição do capítulo
        // (como a Timeline faz).
        d.summary = sc.summary;
        if (d.summary.isEmpty()) {
            d.summary = previewText(QStringLiteral("sc:") + sc.id, d.words, kScenePreviewChars);
            d.summaryIsPreview = !d.summary.isEmpty();
        }
        if (d.summary.isEmpty()) {
            d.summary = chapter.summary;
            d.summaryIsPreview = false;
        }
        d.cast = castForDoc(ElementsStore::elementDocKeyForScene(chapter.manuscriptId, chapter.id, sc.id));
    }
    if (m_dialogueStore) {
        const auto t = m_dlgScene.value(chapter.id + QLatin1Char('|') + QString::number(sceneIndex));
        d.dialogues = t.first;
        d.dialogueWords = t.second;
    }
    return d;
}

// ---------------------------------------------------------------------------
// Reconstrução
// ---------------------------------------------------------------------------

int OutlinePanel::currentIndex() const
{
    for (int i = 0; i < m_chapters.size(); ++i)
        if (m_chapters.at(i).card.chapterId == m_curId) return i;
    return -1;
}

void OutlinePanel::rebuild()
{
    if (!m_model || !m_ruler) return;
    m_rebuilding = true;

    const QString msId = activeManuscriptId();
    m_msBtn->setText(m_model->manuscriptEffectiveTitle(msId));
    rebuildCast(msId);
    tallyDialogues();
    m_script = m_model->isScreenplay();
    applyScriptWords();

    const QList<const Chapter*> chs = m_model->orderedChaptersForManuscript(msId);
    // capítulo escolhido: o que já estava, senão o do editor, senão o primeiro
    auto has = [&](const QString& id) {
        return std::any_of(chs.begin(), chs.end(), [&](const Chapter* c) { return c && c->id == id; });
    };
    if (!has(m_curId)) {
        m_curId.clear();
        if (m_editorMsId == msId && has(m_editorChapterId)) m_curId = m_editorChapterId;
        else if (!chs.isEmpty() && chs.first()) m_curId = chs.first()->id;
    }

    const bool plain = std::all_of(chs.begin(), chs.end(), [](const Chapter* c) {
        return !c || c->type == QStringLiteral("chapter");
    });
    m_chapters.clear();
    int scenes = 0, words = 0, editorIdx = -1;
    QSet<QString> usedStatus;
    for (int i = 0; i < chs.size(); ++i) {
        const Chapter* ch = chs.at(i);
        if (!ch) continue;
        OutlineChapterData d;
        d.card = buildChapterCard(*ch, i, chs.size(), plain);
        for (int s = 0; s < ch->scenes.size(); ++s)
            d.scenes << buildSceneCard(*ch, s, ch->id == m_curId);
        if (!d.card.statusId.isEmpty()) usedStatus.insert(d.card.statusId);
        for (const auto& s : d.scenes)
            if (!s.statusId.isEmpty()) usedStatus.insert(s.statusId);
        scenes += ch->scenes.size();
        words += d.card.words;
        if (m_editorMsId == msId && ch->id == m_editorChapterId) editorIdx = m_chapters.size();
        m_chapters << d;
    }

    QList<OutlineRuler::LegendItem> legend;
    for (const auto& st : ProjectModel::workStatuses())
        if (usedStatus.contains(st.id)) legend << OutlineRuler::LegendItem{ st.label, QColor(st.color) };

    m_stats->setText((m_script ? tr("%1 sequências · %2 cenas · %3 palavras")
                               : tr("%1 capítulos · %2 cenas · %3 palavras"))
                         .arg(groupNumber(m_chapters.size()), groupNumber(scenes), groupNumber(words)));
    m_ruler->setChapters(m_chapters, currentIndex(), editorIdx, legend);
    fitRulerScroll();
    refreshDetail();
    m_rebuilding = false;

    // A leitura aberta sobrevive à remontagem: não esvaziar na cara de quem lê.
    if (!m_previewChapterId.isEmpty()) {
        const Chapter* ch = m_model->findChapter(m_previewChapterId);
        if (ch && ch->manuscriptId == msId && m_previewSceneIndex < ch->scenes.size())
            loadPreview(m_previewChapterId, m_previewSceneIndex);
        else
            closeReading();
    }
    if (m_hover->isVisible()) {
        if (m_hoverShown >= 0 && m_hoverShown < m_chapters.size()) showHoverCard(m_hoverShown);
        else hideHoverCard();
    }
}

void OutlinePanel::applyScriptWords()
{
    // Roteiro fala sequência e roteiro, como a gaveta de Manuscritos (o Pe,
    // 07/12: num roteiro, "livro, livro, livro" faz achar que escolheu errado).
    m_ruler->setScript(m_script);
    m_grid->setScript(m_script);
    m_hover->setScript(m_script);
    m_msBtn->setToolTip(m_script ? tr("Qual roteiro") : tr("Qual livro"));
    m_prevBtn->setToolTip(m_script ? tr("Sequência anterior (←)") : tr("Capítulo anterior (←)"));
    m_nextBtn->setToolTip(m_script ? tr("Próxima sequência (→)") : tr("Próximo capítulo (→)"));
    m_chTitle->setToolTip(m_script ? tr("Ler a sequência") : tr("Ler o capítulo"));
}

void OutlinePanel::refreshDetail()
{
    const int cur = currentIndex();
    m_prevBtn->setEnabled(cur > 0);
    m_nextBtn->setEnabled(cur >= 0 && cur < m_chapters.size() - 1);
    if (cur < 0) {
        m_unitLbl->clear();
        m_chTitle->hide();
        m_edTag->hide();
        m_countLbl->setText(m_script ? tr("Nenhuma sequência neste roteiro.") : tr("Nenhum capítulo neste manuscrito."));
        m_grid->setCards({}, -1, -2, false);
        return;
    }
    const OutlineChapterData& d = m_chapters.at(cur);
    const bool inEditor = m_editorMsId == activeManuscriptId() && m_editorChapterId == d.card.chapterId;
    m_unitLbl->setText(d.card.unit);
    m_chTitle->setText(d.card.title);
    m_chTitle->show();
    m_edTag->setVisible(inEditor);
    const int n = d.scenes.size();
    m_countLbl->setText(n == 0 ? tr("· sem cenas") : n == 1 ? tr("· 1 cena") : tr("· %1 cenas").arg(n));

    const bool whole = d.scenes.isEmpty();
    const QList<OutlineCardData> cards = whole ? QList<OutlineCardData>{ d.card } : d.scenes;
    int sel = -1;
    if (m_previewChapterId == d.card.chapterId && m_readHolder->maximumWidth() > 0)
        sel = whole ? 0 : m_previewSceneIndex;
    m_grid->setCards(cards, sel, inEditor ? m_editorScene : -2, whole);
}

void OutlinePanel::setCurrent(int index, bool closeIt)
{
    if (m_chapters.isEmpty()) return;
    index = qBound(0, index, int(m_chapters.size()) - 1);
    const QString id = m_chapters.at(index).card.chapterId;
    if (id == m_curId) return;
    m_curId = id;
    if (closeIt) {
        m_previewChapterId.clear();
        m_previewSceneIndex = -1;
        setReadingOpen(false);
    }
    rebuild();   // as cenas do capítulo novo precisam do resumo
    m_scroll->verticalScrollBar()->setValue(0);
    revealBlock(index);
}

// ---------------------------------------------------------------------------
// Gaveta de leitura
// ---------------------------------------------------------------------------

void OutlinePanel::setReadingOpen(bool open)
{
    if (!m_readHolder) return;
    if (open) {
        // a janela pode ter encolhido desde que a largura foi escolhida
        const int w = clampReaderW(m_readerW);
        if (w != m_readerW) { m_readerW = w; m_reader->setFixedWidth(w); }
    }
    const int target = open ? m_readerW : 0;
    if (m_readHolder->maximumWidth() == target && m_readAnim->state() != QAbstractAnimation::Running) return;
    m_readAnim->stop();
    m_readAnim->setStartValue(m_readHolder->maximumWidth());
    m_readAnim->setEndValue(target);
    m_readAnim->start();
}

void OutlinePanel::openReading(const QString& chapterId, int sceneIndex)
{
    loadPreview(chapterId, sceneIndex);
    if (m_previewChapterId.isEmpty()) return;
    setReadingOpen(true);
    // seleciona no grid (o setReadingOpen anima; a seleção não pode esperar)
    const int cur = currentIndex();
    if (cur >= 0 && m_chapters.at(cur).card.chapterId == chapterId) {
        const bool whole = m_chapters.at(cur).scenes.isEmpty();
        m_grid->setSelected(whole ? 0 : sceneIndex);
    } else {
        m_grid->setSelected(-1);
    }
}

void OutlinePanel::closeReading()
{
    m_previewChapterId.clear();
    m_previewSceneIndex = -1;
    setReadingOpen(false);
    if (m_grid) m_grid->setSelected(-1);
}

void OutlinePanel::loadPreview(const QString& chapterId, int sceneIndex)
{
    if (!m_model || !m_preview) return;
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) { closeReading(); return; }

    const bool isScene = sceneIndex >= 0 && sceneIndex < ch->scenes.size();
    m_previewChapterId = chapterId;
    m_previewSceneIndex = isScene ? sceneIndex : -1;

    // --- cabeçalho ---------------------------------------------------------
    const QString chapterLabel = m_model->chapterDisplayLabel(*ch);
    m_rUnit->setText(isScene ? tr("%1 · Cena %2").arg(chapterLabel).arg(sceneIndex + 1) : chapterLabel);
    const bool inEditor = m_editorMsId == ch->manuscriptId && m_editorChapterId == chapterId
                          && (!isScene || m_editorScene == sceneIndex);
    m_rEdTag->setVisible(inEditor);

    OutlineCardData card;
    bool found = false;
    for (const auto& d : m_chapters) {
        if (d.card.chapterId != chapterId) continue;
        if (!isScene) { card = d.card; found = true; }
        else if (sceneIndex < d.scenes.size()) { card = d.scenes.at(sceneIndex); found = true; }
        break;
    }
    if (!found) card = isScene ? buildSceneCard(*ch, sceneIndex, false) : buildChapterCard(*ch, 0, 1, false);
    QString title = card.title;
    if (title.isEmpty()) title = isScene ? tr("Cena %1").arg(sceneIndex + 1) : chapterLabel;
    m_rTitle->setText(title);
    m_rMeta->setCard(card);

    // --- corpo -------------------------------------------------------------
    QString html;
    if (m_docHtmlResolver) {
        html = m_docHtmlResolver(isScene ? QStringLiteral("sc:") + ch->scenes.at(sceneIndex).id
                                         : QStringLiteral("ch:") + chapterId);
    }
    const int keepScroll = m_preview->verticalScrollBar()->value();
    const bool same = m_preview->property("olKey").toString()
                      == chapterId + QLatin1Char('|') + QString::number(m_previewSceneIndex);
    if (html.trimmed().isEmpty()) {
        m_preview->setHtml(QStringLiteral("<p style='color:%2;'><i>%1</i></p>")
                               .arg(tr("(documento vazio)"), Theme::textMuted()));
    } else {
        m_preview->setHtml(html);
        // setHtml troca o documento: a margem zerada tem que ser reaplicada.
        m_preview->document()->setDocumentMargin(0);
        // Ordem importa: primeiro o tamanho (mexe no charFormat de tudo),
        // depois a cor, senão o merge de fonte reescreveria o foreground.
        DocPreview::applyPreviewFontSize(m_preview->document(), kPreviewFontPt);
        // Obrigatório: o HTML salvo carrega a cor do tema da época em que foi
        // escrito. Sem isto, texto escrito no escuro some no claro.
        DocPreview::applyThemeTextColors(m_preview->document());
    }
    m_preview->setProperty("olKey", chapterId + QLatin1Char('|') + QString::number(m_previewSceneIndex));
    // Remontagem (digitação, contagem) não pode jogar quem lê de volta pro topo.
    m_preview->verticalScrollBar()->setValue(same ? keepScroll : 0);
}

// ---------------------------------------------------------------------------
// Cartão do capítulo no mouse
// ---------------------------------------------------------------------------

void OutlinePanel::onRulerHover(int index)
{
    if (index < 0) {
        m_hoverShow->stop();
        if (m_hover->isVisible()) m_hoverHide->start(kHoverHideMs);
        return;
    }
    if (QApplication::mouseButtons() != Qt::NoButton) return;   // arrastando
    m_hoverHide->stop();
    m_hoverPending = index;
    // Com o cartão já aberto, passar pro bloco vizinho troca na hora.
    if (m_hover->isVisible()) showHoverCard(index);
    else m_hoverShow->start(kHoverShowMs);
}

void OutlinePanel::showHoverCard(int index)
{
    if (index < 0 || index >= m_chapters.size() || !isVisible()) return;
    int editorIdx = -1;
    if (m_editorMsId == activeManuscriptId())
        for (int i = 0; i < m_chapters.size(); ++i)
            if (m_chapters.at(i).card.chapterId == m_editorChapterId) { editorIdx = i; break; }
    m_hover->setCard(m_chapters.at(index).card, index == editorIdx);

    const QRect br = m_ruler->blockRect(index);
    const QPoint bl = m_ruler->mapTo(this, br.bottomLeft());
    const int minX = m_main->mapTo(this, QPoint(12, 0)).x() - OutlineHoverCard::kShadow;
    const int maxX = m_main->mapTo(this, QPoint(m_main->width() - 12, 0)).x()
                     - OutlineHoverCard::kWidth - OutlineHoverCard::kShadow;
    const int x = maxX < minX ? minX : qBound(minX, bl.x() - OutlineHoverCard::kShadow, maxX);
    m_hover->move(x, bl.y() + 7);
    m_hover->show();
    m_hover->raise();
    m_hoverShown = index;
}

void OutlinePanel::hideHoverCard()
{
    if (m_hoverShow) m_hoverShow->stop();
    if (m_hoverHide) m_hoverHide->stop();
    if (m_hover) m_hover->hide();
    m_hoverShown = -1;
}

// ---------------------------------------------------------------------------
// Faixa da régua e largura da leitura
// ---------------------------------------------------------------------------

void OutlinePanel::fitRulerScroll()
{
    if (!m_rulerScroll || !m_ruler) return;
    // A faixa só cresce pra barra de rolagem quando a régua não cabe.
    QScrollBar* hb = m_rulerScroll->horizontalScrollBar();
    const bool needs = m_ruler->minimumWidth() > m_rulerScroll->viewport()->width() + (hb->isVisible() ? 0 : 0);
    const int h = m_ruler->height() + (needs ? hb->sizeHint().height() : 0);
    if (m_rulerScroll->height() != h) m_rulerScroll->setFixedHeight(h);
}

void OutlinePanel::revealBlock(int index)
{
    if (!m_rulerScroll || index < 0) return;
    const QRect r = m_ruler->blockRect(index);
    if (r.isEmpty()) return;
    m_rulerScroll->ensureVisible(r.center().x(), r.center().y(), r.width() / 2 + 24, 0);
}

int OutlinePanel::clampReaderW(int w) const
{
    // Nem estreita a ponto de virar coluna de jornal, nem larga a ponto de
    // engolir a régua e a grade.
    const int maxW = qMax(320, width() - 460);
    return qBound(320, w, qMin(maxW, 1100));
}

void OutlinePanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    hideHoverCard();
    if (m_readHolder && m_readHolder->maximumWidth() > 0 && !m_gripDrag) {
        const int w = clampReaderW(m_readerW);
        if (w != m_readerW) {
            m_readerW = w;
            m_reader->setFixedWidth(w);
            if (m_readAnim->state() != QAbstractAnimation::Running) m_readHolder->setFixedWidth(w);
        }
    }
}

// ---------------------------------------------------------------------------
// Eventos
// ---------------------------------------------------------------------------

void OutlinePanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    // Ao abrir, mostra o capítulo em que o editor está, se ele mudou desde a
    // última vez; senão fica onde a pessoa deixou.
    if (!m_editorChapterId.isEmpty() && m_editorChapterId != m_lastShowEditorCh
        && m_editorMsId == activeManuscriptId()) {
        m_curId = m_editorChapterId;
    }
    m_lastShowEditorCh = m_editorChapterId;
    rebuild();
    setFocus();
    maybeStartTips();
}

void OutlinePanel::hideEvent(QHideEvent* event)
{
    // Fechou o Outline no meio das dicas: elas saem sem contar como vistas
    // (voltam na próxima vez). Minimizar não conta.
    if (!event->spontaneous() && m_tips) delete m_tips.data();
    QWidget::hideEvent(event);
    hideHoverCard();
}

void OutlinePanel::closeEvent(QCloseEvent* event)
{
    QWidget::closeEvent(event);
    emit closeRequested();
}

void OutlinePanel::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Left:
    case Qt::Key_Right: {
        const int cur = currentIndex();
        const int next = cur + (event->key() == Qt::Key_Right ? 1 : -1);
        if (cur >= 0 && next >= 0 && next < m_chapters.size()) {
            hideHoverCard();
            setCurrent(next);
        }
        event->accept();
        return;
    }
    case Qt::Key_Escape:
        if (m_hover->isVisible()) { hideHoverCard(); event->accept(); return; }
        if (m_readHolder->maximumWidth() > 0 || !m_previewChapterId.isEmpty()) {
            closeReading();
            setFocus();
            event->accept();
            return;
        }
        break;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

bool OutlinePanel::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == m_readHolder && ev->type() == QEvent::Resize) {
        m_reader->setGeometry(m_readHolder->width() - m_readerW, 0, m_readerW, m_readHolder->height());
        if (m_readGrip) m_readGrip->setGeometry(0, 0, 6, m_readHolder->height());
    } else if (obj == m_readGrip) {
        if (ev->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(ev);
            if (me->button() == Qt::LeftButton) {
                m_gripDrag = true;
                m_gripStartX = me->globalPosition().toPoint().x();
                m_gripStartW = m_readerW;
                return true;
            }
        } else if (ev->type() == QEvent::MouseMove && m_gripDrag) {
            auto* me = static_cast<QMouseEvent*>(ev);
            // borda esquerda: puxar pra esquerda alarga
            const int w = clampReaderW(m_gripStartW + (m_gripStartX - me->globalPosition().toPoint().x()));
            if (w != m_readerW) {
                m_readerW = w;
                m_readAnim->stop();
                m_reader->setFixedWidth(w);
                m_readHolder->setFixedWidth(w);
                m_reader->setGeometry(0, 0, w, m_readHolder->height());
            }
            return true;
        } else if (ev->type() == QEvent::MouseButtonRelease && m_gripDrag) {
            m_gripDrag = false;
            QSettings().setValue(QStringLiteral("ui/outlinePanel/readerWidth"), m_readerW);
            return true;
        }
    } else if (m_rulerScroll && obj == m_rulerScroll->viewport() && ev->type() == QEvent::Wheel) {
        // roda do mouse na régua anda pro lado (quando ela rola)
        auto* we = static_cast<QWheelEvent*>(ev);
        QScrollBar* hb = m_rulerScroll->horizontalScrollBar();
        if (hb->maximum() > 0) {
            const int d = we->angleDelta().y() != 0 ? we->angleDelta().y() : we->angleDelta().x();
            hb->setValue(hb->value() - d / 2);
            hideHoverCard();
        }
        return true;
    } else if (m_rulerScroll && obj == m_rulerScroll->viewport() && ev->type() == QEvent::Resize) {
        QTimer::singleShot(0, this, &OutlinePanel::fitRulerScroll);
    } else if (m_scroll && obj == m_scroll->viewport() && ev->type() == QEvent::Wheel) {
        hideHoverCard();
    } else if (m_scroll && obj == m_scroll->viewport() && ev->type() == QEvent::MouseButtonPress) {
        // clique no vazio embaixo da grade fecha a leitura (como no Lab)
        closeReading();
    }
    return QWidget::eventFilter(obj, ev);
}

// ---------------------------------------------------------------------------
// Menu do cartão (botão direito, ⋯)
// ---------------------------------------------------------------------------

void OutlinePanel::showCardMenu(const QString& chapterId, int sceneIndex, const QPoint& globalPos)
{
    if (!m_model) return;
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) return;
    const bool isScene = sceneIndex >= 0;
    if (isScene && (sceneIndex >= ch->scenes.size())) return;

    QMenu menu(this);
    menu.setStyleSheet(menuQss(Colors::current()));
    const bool sc = m_script;
    QAction* read = menu.addAction(isScene ? tr("Ler a cena aqui")
                                           : sc ? tr("Ler a sequência aqui") : tr("Ler o capítulo aqui"));
    QAction* open = menu.addAction(isScene ? tr("Abrir cena no editor")
                                           : sc ? tr("Abrir sequência no editor") : tr("Abrir capítulo no editor"));
    QAction* ref = menu.addAction(isScene ? tr("Abrir cena no menu de referência")
                                          : sc ? tr("Abrir sequência no menu de referência")
                                               : tr("Abrir capítulo no menu de referência"));
    menu.addSeparator();
    QAction* dialogues = menu.addAction(sc ? tr("Ver diálogos desta sequência") : tr("Ver diálogos deste capítulo"));

    menu.addSeparator();
    QMenu* statusMenu = menu.addMenu(tr("Status"));
    statusMenu->setStyleSheet(menu.styleSheet());
    const QString current = isScene ? ch->scenes.at(sceneIndex).status : ch->status;
    QAction* none = statusMenu->addAction(tr("Sem estágio"));
    none->setCheckable(true);
    none->setChecked(current.isEmpty());
    none->setData(QString());
    for (const auto& st : ProjectModel::workStatuses()) {
        QAction* act = statusMenu->addAction(st.label);
        act->setCheckable(true);
        act->setChecked(current == st.id);
        act->setData(st.id);
    }

    QAction* pov = menu.addAction(tr("Ponto de vista de outro personagem"));
    pov->setCheckable(true);
    pov->setChecked(isScene ? ch->scenes.at(sceneIndex).povOther : ch->povOther);

    menu.addSeparator();
    QAction* rename = menu.addAction(isScene ? tr("Renomear cena")
                                             : sc ? tr("Renomear sequência") : tr("Renomear capítulo"));
    QAction* describe = menu.addAction(tr("Alterar descrição"));

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) return;

    if (chosen == read) {
        if (ch->id != m_curId) {
            // ler um capítulo de outro bloco leva o Outline até ele
            for (int i = 0; i < m_chapters.size(); ++i)
                if (m_chapters.at(i).card.chapterId == ch->id) { setCurrent(i, false); break; }
        }
        openReading(chapterId, sceneIndex);
    } else if (chosen == open) {
        emit openRequested(ch->manuscriptId, chapterId, sceneIndex);
    } else if (chosen == ref) {
        emit openInRefMenuRequested(ch->manuscriptId, chapterId, sceneIndex);
    } else if (chosen == dialogues) {
        emit chapterDialoguesRequested(ch->manuscriptId, chapterId);
    } else if (chosen == pov) {
        if (isScene) m_model->updateScenePovOther(chapterId, sceneIndex, chosen->isChecked());
        else m_model->updateChapterPovOther(chapterId, chosen->isChecked());
    } else if (chosen == rename) {
        promptRename(chapterId, sceneIndex);
    } else if (chosen == describe) {
        promptSummary(chapterId, sceneIndex);
    } else if (chosen->parentWidget() == statusMenu) {
        const QString id = chosen->data().toString();
        if (isScene) m_model->updateSceneStatus(chapterId, sceneIndex, id);
        else m_model->updateChapterStatus(chapterId, id);
    }
}

void OutlinePanel::promptRename(const QString& chapterId, int sceneIndex)
{
    if (!m_model) return;
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) return;
    const bool isScene = sceneIndex >= 0 && sceneIndex < ch->scenes.size();

    const QString current = isScene ? ch->scenes.at(sceneIndex).title : ch->title;
    bool ok = false;
    const QString value = Sheets::askText(this,
        isScene ? tr("Renomear cena") : m_script ? tr("Renomear sequência") : tr("Renomear capítulo"),
        tr("Título"), current, &ok, QString(), false, /*allowEmpty=*/true);
    if (!ok) return;

    if (isScene) m_model->updateSceneTitle(chapterId, sceneIndex, value.trimmed());
    else m_model->updateChapterTitle(chapterId, value.trimmed());
}

void OutlinePanel::promptSummary(const QString& chapterId, int sceneIndex)
{
    if (!m_model) return;
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) return;
    const bool isScene = sceneIndex >= 0 && sceneIndex < ch->scenes.size();

    const QString current = isScene ? ch->scenes.at(sceneIndex).summary : ch->summary;
    bool ok = false;
    const QString value = Sheets::askText(this, tr("Alterar descrição"), tr("Uma ou duas frases…"),
        current, &ok, QString(), /*multiline=*/true, /*allowEmpty=*/true,
        tr("Esta descrição é a mesma que aparece na Timeline."));
    if (!ok) return;

    if (isScene) m_model->updateSceneSummary(chapterId, sceneIndex, value.trimmed());
    else m_model->updateChapterSummary(chapterId, value.trimmed());
}

// ---------------------------------------------------------------------------
// Tema
// ---------------------------------------------------------------------------

void OutlinePanel::applyTheme()
{
    const Colors c = Colors::current();
    auto css = [](const QColor& x) { return x.name(QColor::HexArgb); };

    setStyleSheet(QStringLiteral("#outlinePanel { background: %1; }").arg(c.page.name()));

    m_top->setStyleSheet(Theme::qss(QStringLiteral(R"(
        QWidget#olTop { background: %1; border-bottom: 1px solid %2; }
        QLabel#olTitle { color: %3; font-size: 14px; font-weight: 600; }
        QToolButton#olMs { background: transparent; border: none; color: %3; font-family: '%4';
                           font-size: 15px; padding: 0 6px; min-height: 28px; border-radius: @radius-control; }
        QToolButton#olMs:hover { background: %5; }
        QToolButton#olMs::menu-indicator { image: none; width: 0; }
        QLabel#olStats { color: %6; font-size: 12px; }
        QToolButton#olIcon { background: transparent; border: none; border-radius: @radius-control;
                             color: %6; font-size: 13px; font-weight: 600; }
        QToolButton#olIcon:hover { background: %5; color: %3; }
    )")).arg(c.panel.name(), c.edge.name(), c.bright.name(), Tracks::serifFont(15).family(),
             css(Tracks::alpha(c.ink, 0.08)), c.mute.name()));
    m_msBtn->setIcon(QIcon(olIcon(QStringLiteral("down"), c.mute)));
    m_msBtn->menu()->setStyleSheet(menuQss(c));
    m_closeBtn->setIcon(QIcon(olIcon(QStringLiteral("close"), c.mute)));

    m_main->setStyleSheet(QStringLiteral(
        "QWidget#olMain { background: %1; } QWidget#olSep { background: %2; }"
        "QWidget#olDetail { background: transparent; }"
        "QToolButton#olIcon { background: transparent; border: none; border-radius: 6px; }"
        "QToolButton#olIcon:hover { background: %3; }"
        "QPushButton#olChTitle { background: transparent; border: none; color: %4; padding: 0; text-align: left; }"
        "QPushButton#olChTitle:hover { color: %5; }")
        .arg(c.page.name(), c.edge.name(), css(Tracks::alpha(c.ink, 0.08)), c.ink.name(), c.accent.name()));
    m_scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    m_rulerScroll->setStyleSheet(QStringLiteral(
        "QScrollArea#olRulerScroll { background: transparent; }"
        "QScrollBar:horizontal { background: transparent; height: 10px; margin: 0 18px 2px 18px; }"
        "QScrollBar::handle:horizontal { background: %1; border-radius: 4px; min-width: 40px; margin: 1px 0; }"
        "QScrollBar::handle:horizontal:hover { background: %2; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }")
        .arg(css(Tracks::alpha(c.ink, 0.18)), css(Tracks::alpha(c.ink, 0.32))));
    m_rulerScroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    m_unitLbl->setStyleSheet(QStringLiteral("color: %1;").arg(c.mute.name()));
    m_countLbl->setStyleSheet(QStringLiteral("color: %1;").arg(c.mute.name()));
    m_edTag->setStyleSheet(QStringLiteral("color: %1;").arg(c.accent.name()));
    m_prevBtn->setIcon(olIconSet(QStringLiteral("left"), c.mute, Tracks::alpha(c.mute, 0.3)));
    m_nextBtn->setIcon(olIconSet(QStringLiteral("right"), c.mute, Tracks::alpha(c.mute, 0.3)));

    m_reader->setStyleSheet(QStringLiteral(
        "QWidget#olGrip { background: transparent; }"
        "QWidget#olGrip:hover { background: %4; }"
        "QWidget#olReader { background: %1; border-left: 1px solid %2; }"
        "QWidget#olReadHead { background: transparent; border-bottom: 1px solid %2; }"
        "QToolButton#olIcon { background: transparent; border: none; border-radius: 6px; }"
        "QToolButton#olIcon:hover { background: %3; }")
        .arg(c.panel.name(), c.edge.name(), css(Tracks::alpha(c.ink, 0.08)),
             css(Tracks::alpha(c.accent, 0.45)))
        + buttonQss(c));
    m_rUnit->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(c.mute.name()));
    m_rEdTag->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(c.accent.name()));
    m_rTitle->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(c.bright.name()));
    m_rClose->setIcon(QIcon(olIcon(QStringLiteral("close"), c.mute)));
    // `padding: 0` NÃO é decoração: o stylesheet global tem
    // `QTextEdit { padding: 80px 100px; }` pra margem de página do editor, e
    // QTextBrowser herda de QTextEdit: sem anular aqui, a leitura perde 100px
    // de cada lado numa gaveta de 400.
    m_preview->setStyleSheet(QStringLiteral(
        "QTextBrowser { background: transparent; color: %1; border: none; padding: 0; }")
        .arg(c.soft.name()));
    if (m_preview->viewport())
        m_preview->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));

    m_hover->applyTheme();

    // As cores de status e do elenco vêm do tema e vão nos dados: remonta.
    if (!m_rebuilding) scheduleRebuild();
}
