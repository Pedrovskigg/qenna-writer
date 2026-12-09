#include "StatsPanel.h"
#include <QTimer>
#include "ScreenplayBreakdown.h"
#include "StatsPartitura.h"
#include "FlowLayout.h"
#include "ProjectStorage.h"

#include "AvatarUtils.h"
#include "BondTypes.h"
#include "ChapterStatsDialog.h"
#include "DialogueChemistry.h"
#include "DialogueStore.h"
#include "DocCache.h"
#include "DocPreview.h"
#include "ElementsStore.h"
#include "ProjectModel.h"
#include "TerritorioStore.h"
#include "Theme.h"
#include "WordCounter.h"

#include <QColor>
#include <QAction>
#include <QActionGroup>
#include <QComboBox>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QPainter>
#include <QProgressBar>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QLocale>
#include <QGridLayout>
#include <QResizeEvent>
#include <QMap>
#include <QSet>
#include <QShowEvent>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {
constexpr int kPanelWidth = 560;
constexpr int kMinW = 400;       // menor largura em que a Partitura ainda respira
constexpr int kMinH = 320;
constexpr int kMargin = 12;
constexpr int kRowThumbSize = 28;
constexpr int kCharAvatar = 64;
constexpr int kDocHeight = 260;  // Ficha/documento: altura fixa, rola por dentro

const QString kSizeW = QStringLiteral("ui/stats/width");
const QString kSizeH = QStringLiteral("ui/stats/height"); // só quando a pessoa puxou a borda de baixo

// Mesma regra do ChapterStatsDialog/WritingStatsDialog: separador de milhar
// segue o idioma do app.
QLocale statsLocale()
{
    QSettings qs;
    const QString lang = qs.value(QStringLiteral("app/language")).toString();
    return lang.isEmpty() ? QLocale(QLocale::Portuguese, QLocale::Brazil) : QLocale(lang);
}

// Título de seção + dica pequena ao lado (+ um botão opcional na ponta).
QHBoxLayout* sectionRow(QWidget* parent, const QString& title, const QString& hint, QWidget* tail = nullptr)
{
    auto* row = new QHBoxLayout();
    row->setSpacing(8);
    auto* t = new QLabel(title, parent);
    t->setObjectName(QStringLiteral("stSectionLabel"));
    row->addWidget(t, 0, Qt::AlignBottom);
    if (!hint.isEmpty()) {
        auto* h = new QLabel(hint, parent);
        h->setObjectName(QStringLiteral("stHint"));
        h->setMinimumWidth(1);
        h->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        row->addWidget(h, 1, Qt::AlignBottom);
    } else {
        row->addStretch(1);
    }
    if (tail) row->addWidget(tail, 0, Qt::AlignBottom);
    return row;
}

// QSS dos pickers de Status/Local — migrado de DrawerListPanel (Modo
// Consistência), que deixou de existir nesta mesma fase.
QString pickerPopupQss() {
    return Theme::qss(QStringLiteral(R"(
        QFrame#stPicker {
            background: %1;
            border: 1px solid %2;
            border-radius: @radius-panel;
        }
        QPushButton#pickerOption {
            background: transparent;
            color: %3;
            border: none;
            border-radius: @radius-control;
            padding: 5px 10px;
            text-align: left;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 12px;
        }
        QPushButton#pickerOption:hover { background: %4; color: %5; }
        QPushButton#pickerOptionClear {
            background: transparent;
            color: %6;
            border: none;
            border-radius: @radius-control;
            padding: 5px 10px;
            text-align: left;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 11px;
            font-style: italic;
        }
        QPushButton#pickerOptionClear:hover { background: %4; color: %7; }
        QLineEdit#pickerInput {
            background: %8;
            color: %3;
            border: 1px solid %2;
            border-radius: @radius-control;
            padding: 4px 8px;
            font-size: 12px;
        }
    )")).arg(Theme::panelBackground(), Theme::panelBorder(),
            Theme::textPrimary(), Theme::hoverOverlay(), Theme::textBright(),
            Theme::textMuted(), Theme::accentDanger(), Theme::inputBackground());
}
}

StatsPanel::StatsPanel(ProjectModel* model, ElementsStore* elements, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_elements(elements)
{
    setObjectName(QStringLiteral("statsPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    buildUi();
    applyTheme();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged,
            this, &StatsPanel::applyTheme);
    m_autoRefresh = new QTimer(this);
    m_autoRefresh->setSingleShot(true);
    m_autoRefresh->setInterval(1200);
    connect(m_autoRefresh, &QTimer::timeout, this, [this]() { if (isVisible()) refresh(); });
    if (m_elements)
        connect(m_elements, &ElementsStore::changed, this, &StatsPanel::scheduleRefresh);
    hide();
}

// Fechado não faz conta nenhuma: ao abrir, openPanel() já refaz tudo.
void StatsPanel::scheduleRefresh()
{
    if (isVisible()) m_autoRefresh->start();
}

void StatsPanel::setDocCache(DocCache* cache)
{
    if (m_cache == cache) return;
    if (m_cache) disconnect(m_cache, nullptr, this, nullptr);
    m_cache = cache;
    if (m_cache) connect(m_cache, &DocCache::contentChanged, this, &StatsPanel::scheduleRefresh);
}

void StatsPanel::setDialogueStore(DialogueStore* s)
{
    if (m_dialogues == s) return;
    if (m_dialogues) disconnect(m_dialogues, nullptr, this, nullptr);
    m_dialogues = s;
    if (m_dialogues) connect(m_dialogues, &DialogueStore::changed, this, &StatsPanel::scheduleRefresh);
}

void StatsPanel::setWordCounter(WordCounter* wc)
{
    if (m_wordCounter == wc) return;
    if (m_wordCounter) disconnect(m_wordCounter, nullptr, this, nullptr);
    m_wordCounter = wc;
    if (m_wordCounter) connect(m_wordCounter, &WordCounter::countsChanged, this, &StatsPanel::scheduleRefresh);
}

void StatsPanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---------------- Header ----------------
    m_header = new QWidget(this);
    m_header->setObjectName(QStringLiteral("stHeader"));
    m_header->setFixedHeight(40);
    auto* headLay = new QHBoxLayout(m_header);
    headLay->setContentsMargins(10, 0, 8, 0);
    headLay->setSpacing(6);

    m_backBtn = new QToolButton(m_header);
    m_backBtn->setObjectName(QStringLiteral("stBack"));
    m_backBtn->setText(QStringLiteral("←"));
    m_backBtn->setCursor(Qt::PointingHandCursor);
    m_backBtn->setToolTip(tr("Voltar"));
    m_backBtn->setFixedSize(28, 28);
    m_backBtn->setVisible(false);
    connect(m_backBtn, &QToolButton::clicked, this, &StatsPanel::backToOverview);
    headLay->addWidget(m_backBtn);

    m_title = new QLabel(tr("Estatísticas"), m_header);
    m_title->setObjectName(QStringLiteral("stTitle"));
    headLay->addWidget(m_title);
    headLay->addStretch();

    // Escopo: um manuscrito ou a obra inteira. Só aparece em projeto com mais de
    // um manuscrito — numa saga, "o manuscrito ativo" raramente é a pergunta.
    m_msScopeBtn = new QToolButton(m_header);
    m_msScopeBtn->setObjectName(QStringLiteral("stChemSortBtn"));
    m_msScopeBtn->setCursor(Qt::PointingHandCursor);
    m_msScopeBtn->setPopupMode(QToolButton::InstantPopup);
    m_msScopeMenu = new QMenu(m_msScopeBtn);
    connect(m_msScopeMenu, &QMenu::aboutToShow, this, &StatsPanel::rebuildManuscriptScopeMenu);
    m_msScopeBtn->setMenu(m_msScopeMenu);
    m_msScopeBtn->setVisible(false);
    headLay->addWidget(m_msScopeBtn);

    // Arrastar pelo cabeçalho; duplo clique devolve o painel pro canto.
    m_header->setToolTip(tr("Arraste pra mover · duplo clique volta pro lugar"));
    m_header->installEventFilter(this);
    m_title->installEventFilter(this);

    m_closeBtn = new QToolButton(m_header);
    m_closeBtn->setObjectName(QStringLiteral("stClose"));
    m_closeBtn->setText(QStringLiteral("×"));
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setToolTip(tr("Fechar"));
    m_closeBtn->setFixedSize(28, 28);
    connect(m_closeBtn, &QToolButton::clicked, this, &StatsPanel::closePanel);
    headLay->addWidget(m_closeBtn);

    root->addWidget(m_header);

    // ---------------- Corpo (stack) ----------------
    m_stack = new QStackedWidget(this);
    m_stack->addWidget(buildOverviewPage());
    m_stack->addWidget(buildCharacterPage());
    root->addWidget(m_stack, 1);

    // Alças de tamanho: bordas esquerda/direita/de baixo e os dois cantos de
    // baixo. Em cima fica o cabeçalho, que é de arrastar. A da direita é fina
    // pra não roubar a barra de rolagem.
    const int edges[5] = { int(Qt::LeftEdge), int(Qt::RightEdge), int(Qt::BottomEdge),
                           int(Qt::LeftEdge | Qt::BottomEdge), int(Qt::RightEdge | Qt::BottomEdge) };
    const Qt::CursorShape cursors[5] = { Qt::SizeHorCursor, Qt::SizeHorCursor, Qt::SizeVerCursor,
                                         Qt::SizeBDiagCursor, Qt::SizeFDiagCursor };
    for (int i = 0; i < 5; ++i) {
        auto* g = new QWidget(this);
        g->setObjectName(QStringLiteral("stGrip"));
        g->setCursor(cursors[i]);
        g->setProperty("gripEdges", edges[i]);
        g->installEventFilter(this);
        m_grips[i] = g;
    }
    if (parentWidget()) parentWidget()->installEventFilter(this);
}

QWidget* StatsPanel::buildOverviewPage()
{
    auto* scroll = new QScrollArea(m_stack);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));

    auto* inner = new QWidget(scroll);
    auto* lay = new QVBoxLayout(inner);
    lay->setContentsMargins(16, 14, 16, 18);
    lay->setSpacing(6);

    // Roteiro: o breakdown vem antes de tudo (só em projeto de roteiro).
    m_breakdownLabel = new QLabel(tr("Roteiro"), inner);
    m_breakdownLabel->setObjectName(QStringLiteral("stSectionLabel"));
    lay->addWidget(m_breakdownLabel);
    m_breakdown = new ScreenplayBreakdown(inner);
    connect(m_breakdown, &ScreenplayBreakdown::sceneActivated, this, &StatsPanel::sceneOpenRequested);
    lay->addWidget(m_breakdown);
    lay->addSpacing(8);
    m_breakdownLabel->setVisible(false);
    m_breakdown->setVisible(false);

    // ---- o número grande ----
    auto* hero = new QHBoxLayout();
    hero->setSpacing(12);
    auto* heroL = new QVBoxLayout();
    heroL->setSpacing(0);
    m_heroWords = new QLabel(inner);
    m_heroWords->setObjectName(QStringLiteral("stHeroNum"));
    heroL->addWidget(m_heroWords);
    m_heroSub = new QLabel(inner);
    m_heroSub->setObjectName(QStringLiteral("stHeroSub"));
    m_heroSub->setWordWrap(true);
    heroL->addWidget(m_heroSub);
    hero->addLayout(heroL, 1);
    m_heroStreak = new QLabel(inner);
    m_heroStreak->setObjectName(QStringLiteral("stHeroSub"));
    m_heroStreak->setTextFormat(Qt::RichText);
    hero->addWidget(m_heroStreak, 0, Qt::AlignRight | Qt::AlignBottom);
    lay->addLayout(hero);
    lay->addSpacing(12);

    // ---- a lombada ----
    lay->addLayout(sectionRow(inner, tr("A lombada"), tr("largura = palavras do capítulo · parte colorida = diálogo")));
    m_lombada = new StatsPartitura(StatsPartitura::Mode::Lombada, inner);
    m_lombada->setReserveColumns(true);
    connect(m_lombada, &StatsPartitura::chapterClicked, this, &StatsPanel::openChapterStats);
    connect(m_lombada, &StatsPartitura::chapterHovered, this, &StatsPanel::updateChapterInfo);
    lay->addWidget(m_lombada);
    m_chapterInfo = new QLabel(inner);
    m_chapterInfo->setObjectName(QStringLiteral("stHint"));
    m_chapterInfo->setTextFormat(Qt::RichText);
    m_chapterInfo->setWordWrap(true);
    lay->addWidget(m_chapterInfo);
    lay->addSpacing(12);

    // ---- quem aparece onde ----
    m_territorioFilterBtn = new QToolButton(inner);
    m_territorioFilterBtn->setObjectName(QStringLiteral("stChemSortBtn"));
    m_territorioFilterBtn->setCursor(Qt::PointingHandCursor);
    m_territorioFilterBtn->setPopupMode(QToolButton::InstantPopup);
    m_territorioFilterBtn->setText(tr("Território: Todos"));
    m_territorioFilterMenu = new QMenu(m_territorioFilterBtn);
    connect(m_territorioFilterMenu, &QMenu::aboutToShow, this, &StatsPanel::rebuildTerritorioFilterMenu);
    m_territorioFilterBtn->setMenu(m_territorioFilterMenu);
    m_territorioFilterBtn->setVisible(false); // só aparece se houver territórios
    lay->addLayout(sectionRow(inner, tr("Quem aparece onde"), tr("bolinha maior = mais cenas no capítulo"),
                              m_territorioFilterBtn));
    m_rows = new StatsPartitura(StatsPartitura::Mode::Rows, inner);
    connect(m_rows, &StatsPartitura::rowClicked, this, &StatsPanel::openCharacter);
    lay->addWidget(m_rows);
    m_rowsEmpty = new QLabel(tr("Nenhum personagem no projeto ainda."), inner);
    m_rowsEmpty->setObjectName(QStringLiteral("stEmpty"));
    m_rowsEmpty->setVisible(false);
    lay->addWidget(m_rowsEmpty);
    m_rowsWarning = new QLabel(inner);
    m_rowsWarning->setObjectName(QStringLiteral("stInconsistencyWarning"));
    m_rowsWarning->setWordWrap(true);
    m_rowsWarning->setVisible(false);
    lay->addWidget(m_rowsWarning);
    lay->addSpacing(12);

    // ---- resumo ----
    lay->addLayout(sectionRow(inner, tr("Resumo"), QString()));
    auto* tiles = new QGridLayout();
    tiles->setSpacing(8);
    const QString keys[3] = { tr("Maior capítulo"), tr("Menor capítulo"), tr("Mais diálogo") };
    for (int i = 0; i < 3; ++i) {
        auto* tile = new QFrame(inner);
        tile->setObjectName(QStringLiteral("stTile"));
        tile->setAttribute(Qt::WA_StyledBackground, true);
        auto* tl = new QVBoxLayout(tile);
        tl->setContentsMargins(12, 9, 12, 10);
        tl->setSpacing(1);
        auto* k = new QLabel(keys[i], tile);
        k->setObjectName(QStringLiteral("stTileKey"));
        tl->addWidget(k);
        m_tileValue[i] = new QLabel(tile);
        m_tileValue[i]->setObjectName(QStringLiteral("stTileValue"));
        tl->addWidget(m_tileValue[i]);
        m_tileDetail[i] = new QLabel(tile);
        m_tileDetail[i]->setObjectName(QStringLiteral("stTileKey"));
        m_tileDetail[i]->setMinimumWidth(1);
        m_tileDetail[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        tl->addWidget(m_tileDetail[i]);
        tiles->addWidget(tile, 0, i);
        tiles->setColumnStretch(i, 1);
    }
    lay->addLayout(tiles);
    lay->addSpacing(12);

    lay->addLayout(sectionRow(inner, tr("Vínculos"), QString()));
    m_bondChips = new QWidget(inner);
    m_bondChipsLay = new FlowLayout(m_bondChips, 6);
    lay->addWidget(m_bondChips);

    lay->addStretch();
    scroll->setWidget(inner);
    return scroll;
}

QWidget* StatsPanel::buildCharacterPage()
{
    auto* scroll = new QScrollArea(m_stack);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));

    auto* page = new QWidget(scroll);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(16, 14, 16, 18);
    lay->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(14);
    m_charPhoto = new QLabel(page);
    m_charPhoto->setObjectName(QStringLiteral("stCharAvatar"));
    m_charPhoto->setFixedSize(kCharAvatar, kCharAvatar);
    topRow->addWidget(m_charPhoto, 0, Qt::AlignTop);

    auto* infoCol = new QVBoxLayout();
    infoCol->setSpacing(2);
    m_charName = new QLabel(page);
    m_charName->setObjectName(QStringLiteral("stCharName"));
    m_charName->setWordWrap(true);
    infoCol->addWidget(m_charName);

    m_charPresenceSummary = new QLabel(page);
    m_charPresenceSummary->setObjectName(QStringLiteral("stPresenceSummary"));
    m_charPresenceSummary->setWordWrap(true);
    infoCol->addWidget(m_charPresenceSummary);
    infoCol->addStretch();
    topRow->addLayout(infoCol, 1);
    lay->addLayout(topRow);
    lay->addSpacing(6);

    lay->addLayout(sectionRow(page, tr("Na lombada"), tr("altura = parte das cenas do capítulo em que aparece")));
    m_charLombada = new StatsPartitura(StatsPartitura::Mode::CharacterLombada, page);
    connect(m_charLombada, &StatsPartitura::chapterClicked, this, &StatsPanel::openChapterStats);
    lay->addWidget(m_charLombada);

    m_charInconsistencyWarning = new QLabel(page);
    m_charInconsistencyWarning->setObjectName(QStringLiteral("stInconsistencyWarning"));
    m_charInconsistencyWarning->setWordWrap(true);
    m_charInconsistencyWarning->setVisible(false);
    lay->addWidget(m_charInconsistencyWarning);
    lay->addSpacing(6);

    lay->addLayout(sectionRow(page, tr("Situação"), QString()));
    auto* statusWrap = new QWidget(page);
    auto* statusRow = new FlowLayout(statusWrap, 6);

    m_charStatusBtn = new QPushButton(statusWrap);
    m_charStatusBtn->setObjectName(QStringLiteral("stStatusBtn"));
    m_charStatusBtn->setCursor(Qt::PointingHandCursor);
    connect(m_charStatusBtn, &QPushButton::clicked, this, [this]() {
        const DrawerItem* item = drawerItemForElement(m_currentElementId);
        if (!item) return;
        showStatusPicker(item->id, m_charStatusBtn->mapToGlobal(
            QPoint(0, m_charStatusBtn->height() + 2)));
    });
    statusRow->addWidget(m_charStatusBtn);

    m_charLocationBtn = new QPushButton(statusWrap);
    m_charLocationBtn->setObjectName(QStringLiteral("stStatusBtn"));
    m_charLocationBtn->setCursor(Qt::PointingHandCursor);
    connect(m_charLocationBtn, &QPushButton::clicked, this, [this]() {
        const DrawerItem* item = drawerItemForElement(m_currentElementId);
        if (!item) return;
        showLocationPicker(item->id, m_charLocationBtn->mapToGlobal(
            QPoint(0, m_charLocationBtn->height() + 2)));
    });
    statusRow->addWidget(m_charLocationBtn);

    m_charOrigemBtn = new QPushButton(statusWrap);
    m_charOrigemBtn->setObjectName(QStringLiteral("stStatusBtn"));
    m_charOrigemBtn->setCursor(Qt::PointingHandCursor);
    connect(m_charOrigemBtn, &QPushButton::clicked, this, [this]() {
        const DrawerItem* item = drawerItemForElement(m_currentElementId);
        if (!item) return;
        showTerritorioPicker(item->id, m_charOrigemBtn->mapToGlobal(
            QPoint(0, m_charOrigemBtn->height() + 2)), /*isOrigem=*/true);
    });
    statusRow->addWidget(m_charOrigemBtn);

    m_charLocalAtualBtn = new QPushButton(statusWrap);
    m_charLocalAtualBtn->setObjectName(QStringLiteral("stStatusBtn"));
    m_charLocalAtualBtn->setCursor(Qt::PointingHandCursor);
    connect(m_charLocalAtualBtn, &QPushButton::clicked, this, [this]() {
        const DrawerItem* item = drawerItemForElement(m_currentElementId);
        if (!item) return;
        showTerritorioPicker(item->id, m_charLocalAtualBtn->mapToGlobal(
            QPoint(0, m_charLocalAtualBtn->height() + 2)), /*isOrigem=*/false);
    });
    statusRow->addWidget(m_charLocalAtualBtn);
    lay->addWidget(statusWrap);
    lay->addSpacing(6);

    auto* chemRow = new QHBoxLayout();
    auto* chemLabel = new QLabel(tr("Química — quem mais contracenou"), page);
    chemLabel->setObjectName(QStringLiteral("stSectionLabel"));
    chemRow->addWidget(chemLabel);
    chemRow->addStretch();

    m_chemSortBtn = new QToolButton(page);
    m_chemSortBtn->setObjectName(QStringLiteral("stChemSortBtn"));
    m_chemSortBtn->setCursor(Qt::PointingHandCursor);
    m_chemSortBtn->setPopupMode(QToolButton::InstantPopup);
    auto* chemMenu = new QMenu(m_chemSortBtn);
    auto* actScenes = chemMenu->addAction(tr("Cenas conjuntas"));
    auto* actChapters = chemMenu->addAction(tr("Capítulos conjuntos"));
    auto* actCross = chemMenu->addAction(tr("Diálogos cruzados"));
    actScenes->setCheckable(true);
    actChapters->setCheckable(true);
    actCross->setCheckable(true);
    actScenes->setChecked(true);
    auto* chemGrp = new QActionGroup(chemMenu);
    chemGrp->addAction(actScenes);
    chemGrp->addAction(actChapters);
    chemGrp->addAction(actCross);
    m_chemSortBtn->setMenu(chemMenu);
    auto updateChemSortText = [this]() {
        const QString label = (m_chemSort == ChemistrySort::Scenes) ? tr("Cenas")
            : (m_chemSort == ChemistrySort::Chapters) ? tr("Capítulos") : tr("Diálogos");
        m_chemSortBtn->setText(label + QStringLiteral(" ▾"));
    };
    connect(actScenes, &QAction::triggered, this, [this, updateChemSortText]() {
        m_chemSort = ChemistrySort::Scenes; updateChemSortText(); rebuildChemistry();
    });
    connect(actChapters, &QAction::triggered, this, [this, updateChemSortText]() {
        m_chemSort = ChemistrySort::Chapters; updateChemSortText(); rebuildChemistry();
    });
    connect(actCross, &QAction::triggered, this, [this, updateChemSortText]() {
        m_chemSort = ChemistrySort::CrossDialogues; updateChemSortText(); rebuildChemistry();
    });
    updateChemSortText();
    chemRow->addWidget(m_chemSortBtn);
    lay->addLayout(chemRow);

    m_chemList = new QWidget(page);
    m_chemLay = new QVBoxLayout(m_chemList);
    m_chemLay->setContentsMargins(0, 0, 0, 0);
    m_chemLay->setSpacing(4);
    lay->addWidget(m_chemList);

    auto* bondsLabel = new QLabel(tr("Vínculos"), page);
    bondsLabel->setObjectName(QStringLiteral("stSectionLabel"));
    lay->addWidget(bondsLabel);

    m_charBondsList = new QWidget(page);
    m_charBondsLay = new QVBoxLayout(m_charBondsList);
    m_charBondsLay->setContentsMargins(0, 0, 0, 0);
    m_charBondsLay->setSpacing(4);
    lay->addWidget(m_charBondsList);

    auto* docLabel = new QLabel(tr("Ficha / documento"), page);
    docLabel->setObjectName(QStringLiteral("stSectionLabel"));
    lay->addWidget(docLabel);

    // Não é um QTextBrowser: é só um QLabel em modo rich text (sem imagens —
    // ver DocPreview::stripImages) dentro de um QScrollArea com altura
    // limitada. QLabel participa do layout normalmente (sem viewport próprio
    // brigando com o resto da página); quem rola por dentro é só esse cartão.
    auto* docScroll = new QScrollArea(page);
    docScroll->setObjectName(QStringLiteral("stCharDocScroll"));
    docScroll->setWidgetResizable(true);
    docScroll->setFrameShape(QFrame::NoFrame);
    docScroll->setFixedHeight(kDocHeight);
    docScroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));

    m_charDoc = new QLabel(docScroll);
    m_charDoc->setObjectName(QStringLiteral("stCharDoc"));
    m_charDoc->setTextFormat(Qt::RichText);
    m_charDoc->setWordWrap(true);
    m_charDoc->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    docScroll->setWidget(m_charDoc);
    lay->addWidget(docScroll);

    lay->addStretch();
    scroll->setWidget(page);
    return scroll;
}

void StatsPanel::refresh()
{
    refreshPresenceCache();
    rebuildBreakdown();
    rebuildOverview();
    rebuildSummary();
    if (m_stack && m_stack->currentIndex() == 1) rebuildCharacterPage();
}

void StatsPanel::rebuildBreakdown()
{
    if (!m_breakdown) return;
    const bool on = m_model && m_model->isScreenplay();
    m_breakdownLabel->setVisible(on);
    m_breakdown->setVisible(on);
    if (!on) return;
    QList<ScreenplayBreakdownData::ChapterInput> in;
    for (const Chapter& ch : scopedChapters()) {
        ScreenplayBreakdownData::ChapterInput c;
        c.manuscriptId = ch.manuscriptId;
        c.chapterId = ch.id;
        const QString key = DocCache::chapterKey(ch.manuscriptId, ch.id);
        if (m_cache && m_cache->has(key)) c.html = m_cache->get(key);
        else if (!ch.file.isEmpty() && !m_projectRoot.isEmpty()) c.html = ProjectStorage::readChapter(m_projectRoot, ch.file);
        in << c;
    }
    m_breakdown->setData(ScreenplayBreakdownData::compute(in, m_elements ? m_elements->elements() : QList<Element>()));
}

QList<Element> StatsPanel::projectCharacters() const
{
    QList<Element> out;
    if (!m_model || !m_elements) return out;

    // Toda ficha de personagem que mora numa gaveta, de qualquer tipo de gaveta (09/12/2026):
    // antes só valia a gaveta "Personagens", e quem guardava o elenco numa gaveta própria
    // sumia das estatísticas. Ficha sem item de gaveta é fantasma antigo e fica fora.
    QSet<QString> seen;
    for (int pass = 0; pass < 2; ++pass)
    for (const Drawer& d : m_model->drawers()) {
        const bool charDrawer = d.drawerElementType == QStringLiteral("character");
        if ((pass == 0) != charDrawer) continue;   // a gaveta de personagens primeiro, pra manter a ordem
        for (const DrawerItem& it : d.items) {
            if (it.elementId.isEmpty() || seen.contains(it.elementId)) continue;
            if (const Element* e = m_elements->findElement(it.elementId);
                e && e->type == QStringLiteral("character")) {
                seen.insert(it.elementId);
                out.append(*e);
            }
        }
    }
    return out;
}

void StatsPanel::refreshPresenceCache()
{
    m_presenceResults.clear();
    m_totalScenes = 0;
    m_totalChapters = 0;
    if (!m_presenceProvider) return;

    QStringList names;
    for (const Element& e : projectCharacters()) {
        if (!e.name.isEmpty()) names.append(e.name);
    }
    if (names.isEmpty()) return;

    m_presenceProvider(names, &m_presenceResults, &m_totalScenes, &m_totalChapters);
}

void StatsPanel::rebuildOverview()
{
    if (m_territorioFilterBtn)
        m_territorioFilterBtn->setVisible(m_territorioStore && !m_territorioStore->territorios().isEmpty());

    if (m_msScopeBtn && m_model) {
        const int msCount = m_model->manuscripts().size();
        m_msScopeBtn->setVisible(msCount > 1);
        QString label;
        if (m_msScope == QLatin1String("*")) {
            label = tr("Obra inteira");
        } else {
            const QString id = m_msScope.isEmpty() ? m_model->activeManuscriptId() : m_msScope;
            label = m_model->manuscriptEffectiveTitle(id);
            if (label.isEmpty()) label = tr("Manuscrito");
        }
        m_msScopeBtn->setText(label + QStringLiteral(" ▾"));
    }

    rebuildPartitura();
}

QVector<int> StatsPanel::perChapterScenes(const QString& name) const
{
    QHash<QString, int> byChapter;
    const CharPresenceResult res = m_presenceResults.value(name.toLower());
    for (const PresenceChapterEntry& ce : res.chapters)
        byChapter.insert(ce.id, qMax(1, int(ce.scenes.size()))); // capítulo sem cenas = 1
    QVector<int> out;
    out.reserve(m_scoped.size());
    for (const ScopedChapter& sc : m_scoped) out.append(byChapter.value(sc.id, 0));
    return out;
}

QColor StatsPanel::characterColor(const Element& e) const
{
    static QHash<QString, QColor> cache;
    const QString key = e.id + QLatin1Char('|') + QString::number(e.image.size()) + e.image.right(24);
    const auto hit = cache.constFind(key);
    if (hit != cache.constEnd()) return hit.value();

    QColor c;
    const QPixmap pm = AvatarUtils::decodeDataUrl(e.image);
    if (!pm.isNull()) {
        // Média de um 8×8: dá a "cor da foto" sem pegar um pixel solto.
        const QImage img = pm.toImage().scaled(8, 8, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                               .convertToFormat(QImage::Format_RGB32);
        qint64 r = 0, g = 0, b = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) {
                const QRgb px = img.pixel(x, y);
                r += qRed(px); g += qGreen(px); b += qBlue(px);
            }
        const int n = qMax(1, img.width() * img.height());
        c = QColor(int(r / n), int(g / n), int(b / n));
        int h = 0, sat = 0, v = 0;
        c.getHsv(&h, &sat, &v);
        if (h < 0) h = 0;
        // Foto quase cinza fica cinza; o resto ganha cor pra bolinha aparecer.
        c = (sat < 30) ? QColor::fromHsv(h, sat, qBound(120, v, 190))
                       : QColor::fromHsv(h, qBound(110, sat, 210), qBound(140, v, 215));
    } else {
        // Mesma cor do círculo com a inicial (AvatarUtils::circularAvatar).
        c = QColor::fromHsv(int(qHash(e.id) % 360), 120, 165);
    }
    cache.insert(key, c);
    return c;
}

void StatsPanel::assignColors(const QList<Element>& characters)
{
    // Tons que se separam bem no claro e no escuro. Ordem alfabética: a cor
    // de cada um não muda quando o ranking muda.
    static const char* kPalette[] = {
        "#5b8fd6", "#d9a03f", "#a874c4", "#4f9e72", "#cf5f86", "#3fa7a3",
        "#c4683a", "#7a86d6", "#8c9a3c", "#b0607a", "#5f8fa0", "#9a7b5a",
    };
    constexpr int kN = int(sizeof(kPalette) / sizeof(kPalette[0]));
    QList<Element> sorted = characters;
    std::sort(sorted.begin(), sorted.end(), [](const Element& a, const Element& b) {
        const int c = a.name.localeAwareCompare(b.name);
        return c != 0 ? c < 0 : a.id < b.id;
    });
    m_colorById.clear();
    int next = 0;
    for (const Element& e : sorted) {
        if (!AvatarUtils::decodeDataUrl(e.image).isNull())
            m_colorById.insert(e.id, characterColor(e));
        else
            m_colorById.insert(e.id, QColor(QLatin1String(kPalette[next++ % kN])));
    }
}

QPixmap StatsPanel::avatarFor(const Element& e, int size) const
{
    // 2× pra não borrar em 125%/Retina.
    const int px = size * 2;
    QPixmap pm;
    if (!e.image.isEmpty() && !AvatarUtils::decodeDataUrl(e.image).isNull()) {
        pm = AvatarUtils::circularAvatar(e.image, e.name, e.id, px);
    } else {
        // Mesmo desenho do AvatarUtils (círculo + inicial), na cor da linha.
        pm = QPixmap(px, px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(m_colorById.value(e.id, characterColor(e)));
        p.drawEllipse(QRectF(0, 0, px, px));
        QFont f = p.font();
        f.setPixelSize(int(px * 0.42));
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, 235));
        const QString initial = StatsPartitura::shortNameFor(e.name).left(1).toUpper();
        p.drawText(QRectF(0, 0, px, px), Qt::AlignCenter, initial.isEmpty() ? QStringLiteral("?") : initial);
    }
    pm.setDevicePixelRatio(2.0);
    return pm;
}

void StatsPanel::rebuildPartitura()
{
    m_scoped.clear();
    m_rowPresence.clear();
    m_rowElementIds.clear();
    if (!m_lombada || !m_rows || !m_model) return;

    const QLocale loc = statsLocale();
    QVector<StatsPartitura::ChapterCol> cols;
    int totalScenes = 0;
    qint64 totalWords = 0;
    for (const Chapter& ch : scopedChapters()) {
        ScopedChapter sc;
        sc.manuscriptId = ch.manuscriptId;
        sc.id = ch.id;
        sc.title = ch.title.isEmpty() ? m_model->chapterDisplayLabel(ch) : ch.title;
        sc.words = m_wordCounter ? m_wordCounter->countChapter(ch.id) : 0;
        const int dlg = m_dialogues ? m_dialogues->dialogueWordsForChapter(ch.id) : 0;
        sc.dialoguePct = sc.words > 0 ? qBound(0, int(qint64(dlg) * 100 / sc.words), 100) : 0;
        sc.scenes = qMax(1, int(ch.scenes.size()));
        m_scoped.append(sc);
        StatsPartitura::ChapterCol c;
        c.manuscriptId = sc.manuscriptId; c.id = sc.id; c.title = sc.title;
        c.words = sc.words; c.dialoguePct = sc.dialoguePct; c.scenes = sc.scenes;
        cols.append(c);
        totalScenes += sc.scenes;
        totalWords += sc.words;
    }
    m_lombada->setChapters(cols);
    m_rows->setChapters(cols);
    if (m_charLombada) m_charLombada->setChapters(cols);

    // O número grande
    const int nCh = int(m_scoped.size());
    m_heroWords->setText(loc.toString(totalWords));
    const QString chTxt = (nCh == 1) ? tr("1 capítulo") : tr("%1 capítulos").arg(nCh);
    const QString scTxt = (totalScenes == 1) ? tr("1 cena") : tr("%1 cenas").arg(totalScenes);
    const int pages = (m_model->isScreenplay() && m_wordCounter)
        ? m_wordCounter->estimatedPages() : int((totalWords + 125) / 250);
    m_heroSub->setText(tr("palavras · %1 · %2 · ~%3 páginas").arg(chTxt, scTxt).arg(pages));
    m_lombada->setVisible(nCh > 0);

    // As linhas, de quem mais aparece pra quem menos
    const QList<Element> characters = projectCharacters();
    assignColors(characters);
    QVector<StatsPartitura::Row> rows;
    QStringList warnings;
    static const QStringList kAbsentStatuses = { tr("Morto"), tr("Desaparecido") };
    for (const Element& e : characters) {
        StatsPartitura::Row r;
        r.elementId = e.id;
        r.name = e.name.isEmpty() ? tr("(sem nome)") : e.name;
        r.shortName = StatsPartitura::shortNameFor(r.name);
        r.color = m_colorById.value(e.id, characterColor(e));
        r.avatar = avatarFor(e, StatsPartitura::kAvatar);
        r.perChapter = perChapterScenes(e.name);
        int sum = 0;
        for (int v : r.perChapter) sum += v;
        r.pct = totalScenes > 0 ? qMin(100, sum * 100 / totalScenes) : 0;
        rows.append(r);

        if (const DrawerItem* di = drawerItemForElement(e.id)) {
            if (!di->charStatus.isEmpty() && kAbsentStatuses.contains(di->charStatus) && sum > 0)
                warnings << tr("⚠ %1 está como “%2” e aparece em %3 cena(s)")
                                .arg(r.name, di->charStatus.toLower()).arg(sum);
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const StatsPartitura::Row& a, const StatsPartitura::Row& b) {
        if (a.pct != b.pct) return a.pct > b.pct;
        return a.name.localeAwareCompare(b.name) < 0;
    });
    for (const auto& r : rows) {
        m_rowElementIds << r.elementId;
        m_rowPresence.append({ r.shortName, r.perChapter });
    }
    m_rows->setRows(rows);
    m_rows->setVisible(!rows.isEmpty());
    m_rowsEmpty->setVisible(rows.isEmpty());
    m_rowsWarning->setVisible(!warnings.isEmpty());
    m_rowsWarning->setText(warnings.join(QLatin1Char('\n')));

    applyTerritorioFilterDimming();
    updateChapterInfo(-1);
}

void StatsPanel::updateChapterInfo(int index)
{
    if (!m_chapterInfo) return;
    if (m_scoped.isEmpty()) {
        m_chapterInfo->setText(tr("Nenhum capítulo neste manuscrito."));
        return;
    }
    if (index < 0 || index >= m_scoped.size()) {
        m_chapterInfo->setText(tr("Passe o mouse num capítulo pra ver os números dele; clique pra abrir as estatísticas."));
        return;
    }
    const ScopedChapter& sc = m_scoped.at(index);
    QStringList who;
    for (const auto& rp : m_rowPresence)
        if (index < rp.second.size() && rp.second.at(index) > 0) who << rp.first.toHtmlEscaped();
    const QLocale loc = statsLocale();
    QString txt = tr("<b>Cap. %1 · %2</b> · %3 palavras · %4% diálogo · %5 cena(s)")
                      .arg(index + 1).arg(sc.title.toHtmlEscaped(), loc.toString(sc.words))
                      .arg(sc.dialoguePct).arg(sc.scenes);
    if (!who.isEmpty()) txt += QStringLiteral(" · ") + who.join(QStringLiteral(", "));
    m_chapterInfo->setText(txt);
}

QList<Chapter> StatsPanel::scopedChapters() const
{
    QList<Chapter> out;
    if (!m_model) return out;
    const bool all = (m_msScope == QLatin1String("*"));
    const QString target = m_msScope.isEmpty() ? m_model->activeManuscriptId() : m_msScope;
    for (const Manuscript& ms : m_model->manuscripts()) {
        if (!all && ms.id != target) continue;
        for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id))
            if (ch) out.append(*ch);
    }
    return out;
}

void StatsPanel::rebuildManuscriptScopeMenu()
{
    if (!m_msScopeMenu || !m_model) return;
    m_msScopeMenu->clear();

    const QString active = m_model->activeManuscriptId();
    auto addEntry = [this](const QString& label, const QString& scope) {
        QAction* a = m_msScopeMenu->addAction(label);
        a->setCheckable(true);
        a->setChecked(m_msScope == scope);
        connect(a, &QAction::triggered, this, [this, scope]() {
            m_msScope = scope;
            refresh();
        });
    };

    addEntry(tr("Obra inteira"), QStringLiteral("*"));
    m_msScopeMenu->addSeparator();
    for (const Manuscript& ms : m_model->manuscripts()) {
        QString label = m_model->manuscriptEffectiveTitle(ms.id);
        if (label.isEmpty()) label = tr("Manuscrito sem título");
        if (ms.id == active) label += tr("  (aberto)");
        addEntry(label, ms.id);
    }
}

void StatsPanel::rebuildTerritorioFilterMenu()
{
    if (!m_territorioFilterMenu || !m_territorioStore) return;
    m_territorioFilterMenu->clear();

    QAction* all = m_territorioFilterMenu->addAction(tr("Todos"));
    connect(all, &QAction::triggered, this, [this]() {
        m_territorioFilterId.clear();
        if (m_territorioFilterBtn) m_territorioFilterBtn->setText(tr("Território: Todos"));
        applyTerritorioFilterDimming();
    });
    m_territorioFilterMenu->addSeparator();

    QList<TerritorioStore::Territorio> territorios = m_territorioStore->territorios();
    std::sort(territorios.begin(), territorios.end(),
              [](const TerritorioStore::Territorio& a, const TerritorioStore::Territorio& b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    for (const auto& t : territorios) {
        const QString name = t.name.isEmpty() ? tr("(sem nome)") : t.name;
        QAction* a = m_territorioFilterMenu->addAction(name);
        a->setCheckable(true);
        a->setChecked(t.id == m_territorioFilterId);
        const QString id = t.id;
        connect(a, &QAction::triggered, this, [this, id, name]() {
            m_territorioFilterId = id;
            if (m_territorioFilterBtn) m_territorioFilterBtn->setText(tr("Território: %1").arg(name));
            applyTerritorioFilterDimming();
        });
    }
}

void StatsPanel::applyTerritorioFilterDimming()
{
    if (!m_rows) return;
    QSet<QString> dim;
    if (!m_territorioFilterId.isEmpty()) {
        for (const QString& id : m_rowElementIds) {
            const DrawerItem* di = drawerItemForElement(id);
            const bool lit = di && (di->origemTerritorioId == m_territorioFilterId
                                 || di->localAtualTerritorioId == m_territorioFilterId);
            if (!lit) dim.insert(id);
        }
    }
    m_rows->setDimmed(dim);
}

void StatsPanel::openChapterStats(const QString& manuscriptId, const QString& chapterId)
{
    if (!m_wordCounter || !m_model) return;
    QHash<QString, QList<int>> extra;
    for (const Element& e : projectCharacters()) {
        const auto it = m_presenceResults.constFind(e.name.toLower());
        if (it == m_presenceResults.constEnd()) continue;
        for (const PresenceChapterEntry& ce : it->chapters) {
            if (ce.id != chapterId) continue;
            QList<int>& scenes = extra[e.id];
            for (const PresenceSceneEntry& se : ce.scenes) scenes.append(se.index);
        }
    }
    auto* dlg = new ChapterStatsDialog(m_wordCounter, m_dialogues, m_elements, m_model,
                                        manuscriptId, chapterId, this, extra);
    dlg->show();
}

void StatsPanel::rebuildSummary()
{
    const QLocale loc = statsLocale();

    if (m_heroStreak) {
        const int streak = m_wordCounter ? m_wordCounter->currentStreak() : 0;
        const int longest = m_wordCounter ? m_wordCounter->longestStreak() : 0;
        const QString days = (streak == 1) ? tr("1 dia") : tr("%1 dias").arg(streak);
        m_heroStreak->setText(tr("Sequência: <b>%1</b> · recorde %2").arg(days).arg(longest));
    }

    int big = -1, small = -1, talky = -1;
    for (int i = 0; i < m_scoped.size(); ++i) {
        const ScopedChapter& sc = m_scoped.at(i);
        if (big < 0 || sc.words > m_scoped.at(big).words) big = i;
        if (small < 0 || sc.words < m_scoped.at(small).words) small = i;
        if (talky < 0 || sc.dialoguePct > m_scoped.at(talky).dialoguePct) talky = i;
    }
    const int idx[3] = { big, small, talky };
    for (int t = 0; t < 3; ++t) {
        if (!m_tileValue[t]) continue;
        const int i = idx[t];
        if (i < 0) {
            m_tileValue[t]->setText(QStringLiteral("—"));
            m_tileDetail[t]->setText(QString());
            m_tileDetail[t]->setToolTip(QString());
            continue;
        }
        const ScopedChapter& sc = m_scoped.at(i);
        m_tileValue[t]->setText(t == 2 ? QStringLiteral("%1%").arg(sc.dialoguePct) : loc.toString(sc.words));
        const QString detail = QStringLiteral("%1. %2").arg(i + 1).arg(sc.title);
        m_tileDetail[t]->setText(detail);
        m_tileDetail[t]->setToolTip(detail);
    }

    if (m_bondChipsLay) {
        while (QLayoutItem* it = m_bondChipsLay->takeAt(0)) {
            if (QWidget* w = it->widget()) w->deleteLater();
            delete it;
        }
        QMap<QString, int> bondsByType;
        if (m_model)
            for (const CharacterBond& b : m_model->characterBonds())
                bondsByType[BondTypes::displayName(b.type)]++;
        if (bondsByType.isEmpty()) {
            auto* empty = new QLabel(tr("Nenhum vínculo registrado."), m_bondChips);
            empty->setObjectName(QStringLiteral("stEmpty"));
            m_bondChipsLay->addWidget(empty);
        }
        for (auto it = bondsByType.constBegin(); it != bondsByType.constEnd(); ++it) {
            auto* chip = new QLabel(QStringLiteral("%1: <b>%2</b>").arg(it.key().toHtmlEscaped()).arg(it.value()),
                                    m_bondChips);
            chip->setObjectName(QStringLiteral("stChip"));
            chip->setTextFormat(Qt::RichText);
            m_bondChipsLay->addWidget(chip);
        }
        m_bondChipsLay->invalidate();
        m_bondChips->updateGeometry();
    }
}

const DrawerItem* StatsPanel::drawerItemForElement(const QString& elementId) const
{
    if (!m_model || elementId.isEmpty()) return nullptr;
    for (const Drawer& d : m_model->drawers()) {
        for (const DrawerItem& it : d.items) {
            if (it.elementId == elementId) return &it;
        }
    }
    return nullptr;
}

void StatsPanel::openCharacter(const QString& elementId)
{
    m_currentElementId = elementId;
    rebuildCharacterPage();
    if (m_stack) m_stack->setCurrentIndex(1);
    if (m_backBtn) m_backBtn->setVisible(true);
}

void StatsPanel::backToOverview()
{
    m_currentElementId.clear();
    if (m_stack) m_stack->setCurrentIndex(0);
    if (m_backBtn) m_backBtn->setVisible(false);
    if (m_title) m_title->setText(tr("Estatísticas"));
}

void StatsPanel::rebuildCharacterPage()
{
    const Element* e = (m_elements && !m_currentElementId.isEmpty())
        ? m_elements->findElement(m_currentElementId) : nullptr;
    if (!e) return;

    if (m_title) m_title->setText(e->name.isEmpty() ? tr("(sem nome)") : e->name);

    if (m_charPhoto) {
        m_charPhoto->setPixmap(avatarFor(*e, kCharAvatar));
    }

    if (m_charName) m_charName->setText(e->name);

    // Presença contada no escopo da lombada (manuscrito ou obra inteira).
    const QVector<int> per = perChapterScenes(e->name);
    if (m_charPresenceSummary) {
        int scenes = 0, chapters = 0, total = 0;
        for (int v : per) { scenes += v; if (v > 0) ++chapters; }
        for (const ScopedChapter& sc : m_scoped) total += sc.scenes;
        const int pct = total > 0 ? qMin(100, scenes * 100 / total) : 0;
        int lines = 0, words = 0;
        if (m_dialogues) {
            lines = m_dialogues->dialoguesForCharacter(m_currentElementId).size();
            words = m_dialogues->dialogueWordsForCharacter(m_currentElementId);
        }
        m_charPresenceSummary->setText(
            tr("Aparece em %1 de %2 cena(s) (%3%) — %4 de %5 capítulo(s)")
                .arg(scenes).arg(total).arg(pct).arg(chapters).arg(m_scoped.size())
            + QLatin1Char('\n')
            + tr("%1 fala(s) detectada(s), %2 palavra(s) faladas").arg(lines).arg(words));
    }
    if (m_charLombada) {
        StatsPartitura::Row r;
        r.elementId = e->id;
        r.name = e->name;
        r.color = m_colorById.value(e->id, characterColor(*e));
        r.perChapter = per;
        m_charLombada->setFocusRow(r);
        m_charLombada->setVisible(!m_scoped.isEmpty());
    }

    const DrawerItem* item = drawerItemForElement(m_currentElementId);

    if (m_charStatusBtn) {
        const QString status = item ? item->charStatus : QString();
        m_charStatusBtn->setText(status.isEmpty() ? tr("Status: —") : tr("Status: %1").arg(status));
        m_charStatusBtn->setToolTip(item ? item->charStatusDetail : QString());
    }
    if (m_charLocationBtn) {
        const QString location = item ? item->charLocation : QString();
        m_charLocationBtn->setText(location.isEmpty() ? tr("Local: —") : tr("Local: %1").arg(location));
    }
    // Origem/Local atual resolvem o nome AO VIVO a partir do ID salvo — ao
    // contrário de charLocation acima (texto solto), renomear o território
    // não deixa referência desatualizada.
    auto territorioName = [this](const QString& id) -> QString {
        if (id.isEmpty() || !m_territorioStore) return QString();
        const auto* t = m_territorioStore->territorio(id);
        return t ? t->name : QString();
    };
    if (m_charOrigemBtn) {
        const QString name = item ? territorioName(item->origemTerritorioId) : QString();
        m_charOrigemBtn->setText(name.isEmpty() ? tr("Origem: —") : tr("Origem: %1").arg(name));
    }
    if (m_charLocalAtualBtn) {
        const QString name = item ? territorioName(item->localAtualTerritorioId) : QString();
        m_charLocalAtualBtn->setText(name.isEmpty() ? tr("Está em: —") : tr("Está em: %1").arg(name));
    }
    if (m_charInconsistencyWarning) {
        static const QStringList kAbsentStatuses = { tr("Morto"), tr("Desaparecido") };
        const QString status = item ? item->charStatus : QString();
        const CharPresenceResult res = m_presenceResults.value(e->name.toLower());
        const bool warn = !status.isEmpty() && kAbsentStatuses.contains(status) && res.sceneCount > 0;
        m_charInconsistencyWarning->setVisible(warn);
        if (warn) {
            m_charInconsistencyWarning->setText(
                tr("⚠ Aparece em %1 cena(s) após %2").arg(res.sceneCount).arg(status.toLower()));
        }
    }

    if (m_charBondsLay) {
        while (m_charBondsLay->count() > 0) {
            QLayoutItem* it = m_charBondsLay->takeAt(0);
            if (QWidget* w = it->widget()) w->deleteLater();
            delete it;
        }
        const QList<CharacterBond> bonds = (m_model && item)
            ? m_model->characterBondsForItem(item->id) : QList<CharacterBond>();
        if (bonds.isEmpty()) {
            auto* empty = new QLabel(tr("Nenhum vínculo registrado."), m_charBondsList);
            empty->setObjectName(QStringLiteral("stEmpty"));
            m_charBondsLay->addWidget(empty);
        } else {
            for (const CharacterBond& b : bonds) {
                const QString otherId = (b.fromItemId == item->id) ? b.toItemId : b.fromItemId;
                const DrawerItem* other = m_model ? m_model->findDrawerItem(otherId) : nullptr;
                const QString otherName = other ? other->title : tr("(desconhecido)");

                auto* row = new QWidget(m_charBondsList);
                auto* rowLay = new QHBoxLayout(row);
                rowLay->setContentsMargins(0, 0, 0, 0);
                rowLay->setSpacing(6);

                auto* dot = new QLabel(row);
                dot->setFixedSize(10, 10);
                QColor c(b.color);
                if (!c.isValid()) c = QColor(QStringLiteral("#4a9eff"));
                dot->setStyleSheet(Theme::qss(QStringLiteral("background:%1; border-radius: @radius-control;")).arg(c.name()));
                rowLay->addWidget(dot);

                auto* lbl = new QLabel(tr("%1 — %2").arg(otherName, BondTypes::displayName(b.type)), row);
                lbl->setObjectName(QStringLiteral("stParticName"));
                rowLay->addWidget(lbl, 1);

                m_charBondsLay->addWidget(row);
            }
        }
        m_charBondsLay->addStretch();
    }

    if (m_charDoc) {
        QString html = DocPreview::resolveDrawerItemHtml(
            item, m_elements, m_cache, m_projectRoot, /*includePhoto=*/false);
        html = DocPreview::stripImages(html);
        html = DocPreview::stripForegroundColors(html);
        m_charDoc->setText(html.trimmed().isEmpty()
            ? tr("<i>Sem ficha ou documento vinculado a este personagem.</i>")
            : html);
    }

    rebuildChemistry();
}

void StatsPanel::rebuildChemistry()
{
    if (!m_chemLay) return;

    while (m_chemLay->count() > 0) {
        QLayoutItem* it = m_chemLay->takeAt(0);
        if (QWidget* w = it->widget()) w->deleteLater();
        delete it;
    }

    if (!m_dialogues || m_currentElementId.isEmpty()) {
        auto* empty = new QLabel(tr("Sem diálogos detectados ainda."), m_chemList);
        empty->setObjectName(QStringLiteral("stEmpty"));
        m_chemLay->addWidget(empty);
        m_chemLay->addStretch();
        return;
    }

    QVector<DialogueChemistry::PairStats> pairs =
        DialogueChemistry::chemistryForCharacter(m_dialogues->dialogues(), m_currentElementId);

    std::sort(pairs.begin(), pairs.end(), [this](const DialogueChemistry::PairStats& a,
                                                  const DialogueChemistry::PairStats& b) {
        switch (m_chemSort) {
        case ChemistrySort::Chapters: return a.chaptersTogether > b.chaptersTogether;
        case ChemistrySort::CrossDialogues: return a.crossDialogues > b.crossDialogues;
        case ChemistrySort::Scenes:
        default: return a.scenesTogether > b.scenesTogether;
        }
    });

    if (pairs.isEmpty()) {
        auto* empty = new QLabel(tr("Ainda não contracenou com ninguém."), m_chemList);
        empty->setObjectName(QStringLiteral("stEmpty"));
        m_chemLay->addWidget(empty);
        m_chemLay->addStretch();
        return;
    }

    for (const DialogueChemistry::PairStats& ps : pairs) {
        const Element* other = m_elements ? m_elements->findElement(ps.otherElementId) : nullptr;
        const QString otherName = other ? other->name : tr("(desconhecido)");
        const QString otherImage = other ? other->image : QString();

        auto* row = new QToolButton(m_chemList);
        row->setObjectName(QStringLiteral("stChemRow"));
        row->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        row->setIcon(QIcon(AvatarUtils::circularAvatar(otherImage, otherName, ps.otherElementId, kRowThumbSize)));
        row->setIconSize(QSize(kRowThumbSize, kRowThumbSize));
        row->setCursor(Qt::PointingHandCursor);
        row->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        const QString statText = tr("%1 cena(s) · %2 capítulo(s) · %3 fala(s)")
            .arg(ps.scenesTogether).arg(ps.chaptersTogether).arg(ps.crossDialogues);
        row->setText(otherName + QStringLiteral("  —  ") + statText);

        const QString otherId = ps.otherElementId;
        connect(row, &QToolButton::clicked, this, [this, otherId]() { openChemistryPopup(otherId); });
        m_chemLay->addWidget(row);
    }
    m_chemLay->addStretch();
}

void StatsPanel::openChemistryPopup(const QString& otherElementId)
{
    if (!m_dialogues || !m_elements || m_currentElementId.isEmpty() || otherElementId.isEmpty()) return;
    const Element* a = m_elements->findElement(m_currentElementId);
    const Element* b = m_elements->findElement(otherElementId);
    if (!a || !b) return;

    const QVector<DialogueStore::Dialogue> shared =
        DialogueChemistry::sharedSceneDialogues(m_dialogues->dialogues(), m_currentElementId, otherElementId);

    auto* popup = new QFrame(nullptr);
    popup->setObjectName(QStringLiteral("stChemPopup"));
    // Qt::Tool (não Qt::Popup): precisa dar pra arrastar pelo cabeçalho, e
    // Qt::Popup fecha sozinho ao "sair" da área durante o drag (o cursor sai
    // do retângulo antigo no meio do arrasto) — Qt::Tool não tem esse
    // conflito, só perde o fechamento automático ao clicar fora, por isso o
    // botão de fechar explícito abaixo.
    popup->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#stChemPopup { background: %1; border: 1px solid %2; border-radius: @radius-panel; }")
        .arg(Theme::panelBackground(), Theme::panelBorder())));
    popup->setFixedSize(420, 480);

    auto* lay = new QVBoxLayout(popup);
    lay->setContentsMargins(12, 12, 12, 12);
    lay->setSpacing(8);

    auto* headerRow = new QHBoxLayout();
    auto* header = new QLabel(tr("%1 & %2").arg(a->name, b->name), popup);
    header->setStyleSheet(QStringLiteral("color: %1; font-size: 14px; font-weight: 600;")
        .arg(Theme::textPrimary()));
    header->setCursor(Qt::SizeAllCursor);
    header->setToolTip(tr("Arraste pra mover"));
    header->setProperty("dragHandle", true);
    header->installEventFilter(this);
    headerRow->addWidget(header, 1);

    auto* closeBtn = new QToolButton(popup);
    closeBtn->setText(QStringLiteral("×"));
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setFixedSize(22, 22);
    closeBtn->setStyleSheet(Theme::qss(QStringLiteral(
        "QToolButton { background: transparent; border: none; font-size: 16px; color: %1; border-radius: @radius-control; }"
        "QToolButton:hover { color: %2; background: %3; }")
        .arg(Theme::textMuted(), Theme::textBright(), Theme::hoverOverlay())));
    connect(closeBtn, &QToolButton::clicked, popup, &QWidget::close);
    headerRow->addWidget(closeBtn);

    lay->addLayout(headerRow);

    auto* chapterPicker = new QComboBox(popup);
    chapterPicker->setStyleSheet(Theme::qss(QStringLiteral(
        "QComboBox { color: %1; background: %2; border: 1px solid %3; border-radius: @radius-control; padding: 4px 8px; }")
        .arg(Theme::textPrimary(), Theme::inputBackground(), Theme::subtleBorder())));
    lay->addWidget(chapterPicker);

    auto* scroll = new QScrollArea(popup);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
    auto* inner = new QWidget(scroll);
    auto* innerLay = new QVBoxLayout(inner);
    innerLay->setContentsMargins(0, 0, 0, 0);
    innerLay->setSpacing(6);

    QHash<QString, QLabel*> chapterHeaders; // chapterId -> header widget (pra rolar até)
    QString lastChapterId;
    if (shared.isEmpty()) {
        auto* empty = new QLabel(tr("Nenhuma cena em comum encontrada."), inner);
        empty->setObjectName(QStringLiteral("stEmpty"));
        innerLay->addWidget(empty);
    }
    for (const DialogueStore::Dialogue& d : shared) {
        if (d.chapterId != lastChapterId) {
            lastChapterId = d.chapterId;
            const Chapter* ch = m_model ? m_model->findChapter(d.chapterId) : nullptr;
            const QString chTitle = ch ? ch->title : d.sourceLabel;
            auto* h = new QLabel(chTitle, inner);
            h->setStyleSheet(QStringLiteral(
                "color: %1; font-size: 11px; font-weight: 700; text-transform: uppercase;"
                " letter-spacing: 0.5px; padding-top: 6px;").arg(Theme::accentDefault()));
            innerLay->addWidget(h);
            chapterHeaders.insert(d.chapterId, h);
            chapterPicker->addItem(chTitle, d.chapterId);
        }
        const Element* speaker = m_elements->findElement(d.characterId);
        const QString speakerName = speaker ? speaker->name : tr("(desconhecido)");
        auto* line = new QLabel(QStringLiteral("<b>%1:</b> %2")
            .arg(speakerName.toHtmlEscaped(), d.text.toHtmlEscaped()), inner);
        line->setWordWrap(true);
        line->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(Theme::textPrimary()));
        innerLay->addWidget(line);
    }
    innerLay->addStretch();
    scroll->setWidget(inner);
    lay->addWidget(scroll, 1);

    connect(chapterPicker, &QComboBox::currentIndexChanged, this, [chapterPicker, chapterHeaders, scroll](int idx) {
        const QString chId = chapterPicker->itemData(idx).toString();
        if (QLabel* h = chapterHeaders.value(chId)) scroll->ensureWidgetVisible(h, 0, 0);
    });

    // Posiciona perto do centro do painel de Estatísticas (sem âncora específica
    // de card — quem chamou foi um botão de linha, não vale a pena carregar
    // globalPos só pra isso).
    const QPoint center = mapToGlobal(rect().center());
    popup->move(center.x() - popup->width() / 2, center.y() - popup->height() / 2);
    if (auto* screen = QGuiApplication::screenAt(center)) {
        const QRect avail = screen->availableGeometry();
        QPoint p = popup->pos();
        if (p.x() < avail.left()) p.setX(avail.left() + 4);
        if (p.y() < avail.top()) p.setY(avail.top() + 4);
        if (p.x() + popup->width() > avail.right()) p.setX(avail.right() - popup->width() - 4);
        if (p.y() + popup->height() > avail.bottom()) p.setY(avail.bottom() - popup->height() - 4);
        popup->move(p);
    }
    popup->show();
    popup->raise();
}

void StatsPanel::showStatusPicker(const QString& itemId, const QPoint& globalPos)
{
    if (!m_model) return;
    const DrawerItem* item = m_model->findDrawerItem(itemId);
    if (!item) return;

    const QString currentStatus = item->charStatus;
    const QString currentLocation = item->charLocation;

    auto* popup = new QFrame(nullptr, Qt::Popup | Qt::FramelessWindowHint);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setObjectName(QStringLiteral("stPicker"));
    popup->setStyleSheet(pickerPopupQss());
    popup->setFixedWidth(180);

    auto* lay = new QVBoxLayout(popup);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(2);

    auto* customInput = new QLineEdit(popup);
    customInput->setObjectName(QStringLiteral("pickerInput"));
    customInput->setPlaceholderText(tr("Status personalizado..."));
    customInput->setFixedHeight(28);
    lay->addWidget(customInput);

    auto* sep = new QFrame(popup);
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet(QStringLiteral("background: %1; border: none; margin: 2px 0;").arg(Theme::subtleBorder()));
    sep->setFixedHeight(1);
    lay->addWidget(sep);

    if (!currentStatus.isEmpty()) {
        auto* clearBtn = new QPushButton(tr("Limpar status"), popup);
        clearBtn->setObjectName(QStringLiteral("pickerOptionClear"));
        clearBtn->setFixedHeight(26);
        clearBtn->setCursor(Qt::PointingHandCursor);
        connect(clearBtn, &QPushButton::clicked, popup, [this, popup, itemId, currentLocation]() {
            m_model->updateDrawerItemConsistency(itemId, QString(), QString(), currentLocation);
            rebuildCharacterPage();
            popup->close();
        });
        lay->addWidget(clearBtn);
    }

    const QStringList presetStatuses = {
        tr("Morto"),       tr("Desaparecido"), tr("Ferido"),
        tr("Curado"),      tr("Apaixonado"),   tr("Raivoso"),
        tr("Feliz"),       tr("Triste"),       tr("Confuso"),
        tr("Traído"),      tr("Com medo"),     tr("Em fuga"),
        tr("Preso"),       tr("Transformado"), tr("Aliviado"),
        tr("Perdido"),
    };
    for (const auto& s : presetStatuses) {
        auto* btn = new QPushButton(s, popup);
        btn->setObjectName(QStringLiteral("pickerOption"));
        btn->setFixedHeight(26);
        btn->setCursor(Qt::PointingHandCursor);
        if (s == currentStatus) {
            btn->setStyleSheet(Theme::qss(QStringLiteral(
                "QPushButton { background: %1; color: %2; border: none; border-radius: @radius-control; "
                "padding: 0 10px; text-align: left; font-size: 12px; "
                "font-family: 'Lora','Crimson Text',serif; }")
                .arg(Theme::hoverOverlay(), Theme::accentDefault())));
        }
        connect(btn, &QPushButton::clicked, popup, [this, popup, itemId, s, currentLocation]() {
            m_model->updateDrawerItemConsistency(itemId, s, QString(), currentLocation);
            rebuildCharacterPage();
            popup->close();
        });
        lay->addWidget(btn);
    }

    connect(customInput, &QLineEdit::returnPressed, popup, [this, popup, customInput, itemId, currentLocation]() {
        const QString val = customInput->text().trimmed();
        if (!val.isEmpty()) {
            m_model->updateDrawerItemConsistency(itemId, val, QString(), currentLocation);
            rebuildCharacterPage();
            popup->close();
        }
    });

    popup->adjustSize();
    QPoint pos = globalPos;
    const QRect screen = popup->screen() ? popup->screen()->availableGeometry() : QRect(0, 0, 1920, 1080);
    if (pos.x() + popup->width() > screen.right())  pos.setX(screen.right() - popup->width());
    if (pos.y() + popup->height() > screen.bottom()) pos.setY(globalPos.y() - popup->height() - 30);
    popup->move(pos);
    popup->show();
    customInput->setFocus();
}

void StatsPanel::showLocationPicker(const QString& itemId, const QPoint& globalPos)
{
    if (!m_model) return;
    const DrawerItem* item = m_model->findDrawerItem(itemId);
    if (!item) return;

    const QString currentStatus = item->charStatus;
    const QString currentDetail = item->charStatusDetail;
    const QString currentLocation = item->charLocation;

    QStringList settingNames;
    for (const auto& d : m_model->drawers()) {
        if (d.drawerElementType == QStringLiteral("setting")) {
            for (const auto& it : d.items) {
                if (!it.title.isEmpty()) settingNames.append(it.title);
            }
        }
    }

    auto* popup = new QFrame(nullptr, Qt::Popup | Qt::FramelessWindowHint);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setObjectName(QStringLiteral("stPicker"));
    popup->setStyleSheet(pickerPopupQss());
    popup->setFixedWidth(180);

    auto* lay = new QVBoxLayout(popup);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(2);

    auto* customInput = new QLineEdit(popup);
    customInput->setObjectName(QStringLiteral("pickerInput"));
    customInput->setPlaceholderText(tr("Local personalizado..."));
    customInput->setFixedHeight(28);
    lay->addWidget(customInput);

    auto* sep = new QFrame(popup);
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet(QStringLiteral("background: %1; border: none; margin: 2px 0;").arg(Theme::subtleBorder()));
    sep->setFixedHeight(1);
    lay->addWidget(sep);

    if (!currentLocation.isEmpty()) {
        auto* clearBtn = new QPushButton(tr("Limpar local"), popup);
        clearBtn->setObjectName(QStringLiteral("pickerOptionClear"));
        clearBtn->setFixedHeight(26);
        clearBtn->setCursor(Qt::PointingHandCursor);
        connect(clearBtn, &QPushButton::clicked, popup, [this, popup, itemId, currentStatus, currentDetail]() {
            m_model->updateDrawerItemConsistency(itemId, currentStatus, currentDetail, QString());
            rebuildCharacterPage();
            popup->close();
        });
        lay->addWidget(clearBtn);
    }

    if (settingNames.isEmpty()) {
        auto* emptyLbl = new QLabel(tr("Nenhum cenário criado."), popup);
        emptyLbl->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 11px; padding: 4px 10px; font-style: italic;").arg(Theme::textMuted()));
        lay->addWidget(emptyLbl);
    } else {
        for (const auto& s : settingNames) {
            auto* btn = new QPushButton(s, popup);
            btn->setObjectName(QStringLiteral("pickerOption"));
            btn->setFixedHeight(26);
            btn->setCursor(Qt::PointingHandCursor);
            if (s == currentLocation) {
                btn->setStyleSheet(Theme::qss(QStringLiteral(
                    "QPushButton { background: %1; color: %2; border: none; border-radius: @radius-control; "
                    "padding: 0 10px; text-align: left; font-size: 12px; "
                    "font-family: 'Lora','Crimson Text',serif; }")
                    .arg(Theme::hoverOverlay(), Theme::accentDefault())));
            }
            connect(btn, &QPushButton::clicked, popup, [this, popup, itemId, s, currentStatus, currentDetail]() {
                m_model->updateDrawerItemConsistency(itemId, currentStatus, currentDetail, s);
                rebuildCharacterPage();
                popup->close();
            });
            lay->addWidget(btn);
        }
    }

    connect(customInput, &QLineEdit::returnPressed, popup,
            [this, popup, customInput, itemId, currentStatus, currentDetail]() {
        const QString val = customInput->text().trimmed();
        if (!val.isEmpty()) {
            m_model->updateDrawerItemConsistency(itemId, currentStatus, currentDetail, val);
            rebuildCharacterPage();
            popup->close();
        }
    });

    popup->adjustSize();
    QPoint pos = globalPos;
    const QRect screen = popup->screen() ? popup->screen()->availableGeometry() : QRect(0, 0, 1920, 1080);
    if (pos.x() + popup->width() > screen.right())  pos.setX(screen.right() - popup->width());
    if (pos.y() + popup->height() > screen.bottom()) pos.setY(globalPos.y() - popup->height() - 30);
    popup->move(pos);
    popup->show();
    customInput->setFocus();
}

void StatsPanel::showTerritorioPicker(const QString& itemId, const QPoint& globalPos, bool isOrigem)
{
    if (!m_model) return;
    const DrawerItem* item = m_model->findDrawerItem(itemId);
    if (!item) return;

    const QString currentOrigem     = item->origemTerritorioId;
    const QString currentLocalAtual = item->localAtualTerritorioId;
    const QString currentId         = isOrigem ? currentOrigem : currentLocalAtual;

    auto* popup = new QFrame(nullptr, Qt::Popup | Qt::FramelessWindowHint);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setObjectName(QStringLiteral("stPicker"));
    popup->setStyleSheet(pickerPopupQss());
    popup->setFixedWidth(200);

    auto* lay = new QVBoxLayout(popup);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(2);

    auto apply = [this, popup, itemId, isOrigem, currentOrigem, currentLocalAtual](const QString& id) {
        if (isOrigem) m_model->updateDrawerItemTerritorios(itemId, id, currentLocalAtual);
        else          m_model->updateDrawerItemTerritorios(itemId, currentOrigem, id);
        rebuildCharacterPage();
        popup->close();
    };

    if (!currentId.isEmpty()) {
        auto* clearBtn = new QPushButton(tr("Limpar"), popup);
        clearBtn->setObjectName(QStringLiteral("pickerOptionClear"));
        clearBtn->setFixedHeight(26);
        clearBtn->setCursor(Qt::PointingHandCursor);
        connect(clearBtn, &QPushButton::clicked, popup, [apply]() { apply(QString()); });
        lay->addWidget(clearBtn);
    }

    const QList<TerritorioStore::Territorio> territorios =
        m_territorioStore ? m_territorioStore->territorios() : QList<TerritorioStore::Territorio>();
    if (territorios.isEmpty()) {
        auto* emptyLbl = new QLabel(tr("Nenhum território criado ainda."), popup);
        emptyLbl->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 11px; padding: 4px 10px; font-style: italic;").arg(Theme::textMuted()));
        lay->addWidget(emptyLbl);
    } else {
        for (const auto& t : territorios) {
            auto* btn = new QPushButton(t.name, popup);
            btn->setObjectName(QStringLiteral("pickerOption"));
            btn->setFixedHeight(26);
            btn->setCursor(Qt::PointingHandCursor);
            if (t.id == currentId) {
                btn->setStyleSheet(Theme::qss(QStringLiteral(
                    "QPushButton { background: %1; color: %2; border: none; border-radius: @radius-control; "
                    "padding: 0 10px; text-align: left; font-size: 12px; "
                    "font-family: 'Lora','Crimson Text',serif; }")
                    .arg(Theme::hoverOverlay(), Theme::accentDefault())));
            }
            const QString tid = t.id;
            connect(btn, &QPushButton::clicked, popup, [apply, tid]() { apply(tid); });
            lay->addWidget(btn);
        }
    }

    popup->adjustSize();
    QPoint pos2 = globalPos;
    const QRect screen2 = popup->screen() ? popup->screen()->availableGeometry() : QRect(0, 0, 1920, 1080);
    if (pos2.x() + popup->width() > screen2.right())  pos2.setX(screen2.right() - popup->width());
    if (pos2.y() + popup->height() > screen2.bottom()) pos2.setY(globalPos.y() - popup->height() - 30);
    popup->move(pos2);
    popup->show();
}

void StatsPanel::togglePanel()
{
    if (isPanelOpen()) closePanel();
    else openPanel();
}

void StatsPanel::openPanel()
{
    applyTheme();
    refresh();
    ancorRight();
    show();
    raise();
}

void StatsPanel::closePanel()
{
    hide();
}

bool StatsPanel::isPanelOpen() const
{
    return isVisible();
}

void StatsPanel::ancorRight()
{
    QWidget* p = parentWidget();
    if (!p) return;
    if (m_userPlaced) { clampToParent(); m_positioned = true; return; }
    const int top = m_topInset + kMargin;
    const int avail = qMax(200, p->height() - top - kMargin);
    const int maxW = qMax(kMinW, p->width() - 2 * kMargin - m_rightInset);
    QSettings qs;
    const int savedW = qs.value(kSizeW, 0).toInt();
    const int savedH = qs.value(kSizeH, 0).toInt();
    const int w = savedW > 0 ? qBound(kMinW, savedW, maxW) : qMin(kPanelWidth, maxW);
    const int h = savedH > 0 ? qBound(qMin(kMinH, avail), savedH, avail) : avail;
    resize(w, h);
    move(p->width() - width() - kMargin - m_rightInset, top);
    m_positioned = true;
}

void StatsPanel::clampToParent()
{
    QWidget* p = parentWidget();
    if (!p) return;
    const int w = qMin(width(), p->width());
    const int h = qMin(height(), p->height());
    if (w != width() || h != height()) resize(w, h);
    move(qBound(0, x(), qMax(0, p->width() - w)), qBound(0, y(), qMax(0, p->height() - h)));
}

void StatsPanel::resetPlacement()
{
    m_userPlaced = false;
    QSettings qs;
    qs.remove(kSizeW);
    qs.remove(kSizeH);
    ancorRight();
}

void StatsPanel::layoutGrips()
{
    if (!m_grips[0]) return;
    const int w = width(), h = height();
    constexpr int t = 6;      // borda
    constexpr int thin = 3;   // borda direita: fina, pra não cobrir a barra de rolagem
    constexpr int c = 14;     // canto
    m_grips[0]->setGeometry(0, 0, t, h - c);
    m_grips[1]->setGeometry(w - thin, 0, thin, h - c);
    m_grips[2]->setGeometry(c, h - t, w - 2 * c, t);
    m_grips[3]->setGeometry(0, h - c, c, c);
    m_grips[4]->setGeometry(w - c, h - c, c, c);
    for (QWidget* g : m_grips) g->raise();
}

void StatsPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutGrips();
}

void StatsPanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_positioned) ancorRight();
}

bool StatsPanel::eventFilter(QObject* watched, QEvent* event)
{
    // A janela mudou de tamanho: painel no canto acompanha; painel que a
    // pessoa colocou em outro lugar só não pode sair pra fora.
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        if (isVisible()) {
            if (m_userPlaced) clampToParent();
            else ancorRight();
        }
        return QWidget::eventFilter(watched, event);
    }

    // Alças de tamanho.
    if (auto* grip = qobject_cast<QWidget*>(watched); grip && grip->property("gripEdges").isValid()) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (event->type() == QEvent::MouseButtonPress && me->button() == Qt::LeftButton) {
            m_resizeEdges = grip->property("gripEdges").toInt();
            m_resizeStartGlobal = me->globalPosition().toPoint();
            m_resizeStartGeom = geometry();
            return true;
        }
        if (event->type() == QEvent::MouseMove && m_resizeEdges) {
            const QPoint d = me->globalPosition().toPoint() - m_resizeStartGlobal;
            QRect g = m_resizeStartGeom;
            const QRect bounds = parentWidget() ? parentWidget()->rect() : QRect(QPoint(0, 0), g.size());
            if (m_resizeEdges & Qt::LeftEdge)
                g.setLeft(qBound(bounds.left(), m_resizeStartGeom.left() + d.x(), m_resizeStartGeom.right() - kMinW + 1));
            if (m_resizeEdges & Qt::RightEdge)
                g.setRight(qBound(m_resizeStartGeom.left() + kMinW - 1, m_resizeStartGeom.right() + d.x(), bounds.right()));
            if (m_resizeEdges & Qt::BottomEdge)
                g.setBottom(qBound(m_resizeStartGeom.top() + kMinH - 1, m_resizeStartGeom.bottom() + d.y(), bounds.bottom()));
            setGeometry(g);
            m_userPlaced = true;
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease && m_resizeEdges) {
            QSettings qs;
            qs.setValue(kSizeW, width());
            if (m_resizeEdges & Qt::BottomEdge) qs.setValue(kSizeH, height());
            m_resizeEdges = 0;
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }

    // Arrastar o painel pelo cabeçalho.
    if (watched == m_header || watched == m_title) {
        auto* me = static_cast<QMouseEvent*>(event);
        switch (event->type()) {
        case QEvent::MouseButtonDblClick:
            if (me->button() == Qt::LeftButton) { m_dragging = false; resetPlacement(); return true; }
            break;
        case QEvent::MouseButtonPress:
            if (me->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragStartGlobal = me->globalPosition().toPoint();
                m_dragStartPos = pos();
                return true;
            }
            break;
        case QEvent::MouseMove:
            if (m_dragging) {
                QPoint np = m_dragStartPos + (me->globalPosition().toPoint() - m_dragStartGlobal);
                if (QWidget* p = parentWidget()) {
                    np.setX(qBound(0, np.x(), qMax(0, p->width() - width())));
                    np.setY(qBound(0, np.y(), qMax(0, p->height() - height())));
                }
                if (np != pos()) { move(np); m_userPlaced = true; }
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            m_dragging = false;
            break;
        default:
            break;
        }
        return QWidget::eventFilter(watched, event);
    }

    // Arrastar o popup de diálogos do par (Química) pelo cabeçalho — ele abre
    // no centro do painel de Estatísticas e pode ficar bloqueando a visão do
    // resto, então dá pra puxar ele pra outro canto.
    if (auto* handle = qobject_cast<QWidget*>(watched); handle && handle->property("dragHandle").toBool()) {
        QWidget* win = handle->window();
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_chemPopupDragging = true;
                m_chemPopupDragOffset = me->globalPosition().toPoint() - win->pos();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            if (m_chemPopupDragging) {
                auto* me = static_cast<QMouseEvent*>(event);
                win->move(me->globalPosition().toPoint() - m_chemPopupDragOffset);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            if (m_chemPopupDragging) {
                m_chemPopupDragging = false;
                return true;
            }
        }
    }

    return QWidget::eventFilter(watched, event);
}

void StatsPanel::applyTheme()
{
    const QString bg      = Theme::panelBackground();
    const QString border  = Theme::borderStrong();
    const QString textPri = Theme::textPrimary();
    const QString textMut = Theme::textMuted();
    const QString textBrt = Theme::textBright();
    const QString cardBg  = Theme::inputBackground();
    const QString cardBd  = Theme::subtleBorder();
    const QString hover   = Theme::hoverStrong();
    const QString accent  = Theme::accentDefault();

    setStyleSheet(Theme::qss(QStringLiteral(R"(
        #statsPanel {
            background: %1;
            border: 1px solid %2;
            border-radius: @radius-panel;
        }
        #statsPanel QScrollArea { background: transparent; border: none; }
        #statsPanel QScrollArea > QWidget { background: transparent; }
        #stHeader { border-bottom: 1px solid %2; }
        #stTitle { color: %3; font-size: 15px; font-weight: 600; }
        #stClose, #stBack {
            color: %4;
            border: none;
            background: transparent;
            font-size: 16px;
            border-radius: @radius-control;
        }
        #stClose:hover, #stBack:hover { background: %7; color: %5; }
        #stSectionLabel {
            color: %4;
            font-size: 13px;
            font-weight: 600;
            padding: 4px 0 2px 0;
        }
        #stHint { color: %4; font-size: 12px; }
        #stHeroNum {
            color: %3;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 42px;
            font-weight: 600;
        }
        #stHeroSub { color: %4; font-size: 12px; }
        #stTile { background: %7; border: none; border-radius: @radius-panel; }
        #stTileKey { color: %4; font-size: 12px; }
        #stTileValue {
            color: %3;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 19px;
            font-weight: 600;
        }
        #stChip {
            color: %4;
            background: %6;
            border: 1px solid %9;
            border-radius: 11px;
            padding: 3px 10px;
            font-size: 12px;
        }
        #stGrip { background: transparent; }
        #stAvatarBtn {
            color: %3;
            background: transparent;
            border: none;
            border-radius: @radius-panel;
            font-size: 11px;
            padding: 4px;
        }
        #stAvatarBtn:hover { background: %7; }
        #stParticName { color: %3; font-size: 12px; }
        #stParticPct { color: %4; font-size: 11px; }
        #stEmpty { color: %4; font-size: 13px; }
        #stCharPhoto {
            background: %6;
            border: 1px solid %9;
            border-radius: @radius-panel;
            color: %4;
            font-size: 12px;
        }
        #stCharName {
            color: %3;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 23px;
            font-weight: 600;
        }
        #stPresenceSummary { color: %4; font-size: 12px; }
        #stStatusBtn {
            background: %6;
            color: %3;
            border: 1px solid %9;
            border-radius: 12px;
            padding: 4px 11px;
            font-size: 12px;
            text-align: left;
        }
        #stStatusBtn:hover { background: %7; color: %5; border-color: %8; }
        #stInconsistencyWarning { color: %10; font-size: 12px; font-weight: 600; }
        #stChemSortBtn {
            color: %4;
            background: transparent;
            border: 1px solid %9;
            border-radius: @radius-control;
            padding: 3px 8px;
            font-size: 11px;
        }
        #stChemSortBtn:hover { background: %7; color: %3; }
        #stChemSortBtn:checked { color: %3; border-color: %3; }
        #stBreakdownSummary { color: %4; font-size: 11px; }
        #stChemSortBtn::menu-indicator { image: none; width: 0; }
        #stChemRow {
            color: %3;
            background: %6;
            border: 1px solid %9;
            border-radius: @radius-control;
            padding: 4px 8px;
            font-size: 12px;
            text-align: left;
        }
        #stChemRow:hover { border-color: %8; }
        #stChapterBar {
            background: %8;
            border: none;
            border-radius: @radius-control;
        }
        #stChapterBar:hover { background: %5; }
        #stCharDocScroll {
            background: %6;
            border: 1px solid %9;
            border-radius: @radius-panel;
        }
        #stCharDocScroll QWidget { background: transparent; }
        #stCharDoc {
            color: %3;
            padding: 10px;
            font-size: 13px;
        }
    )"))
        .arg(bg, border, textPri, textMut, textBrt, cardBg, hover, accent, cardBd)
        .arg(Theme::accentWarning(), Theme::hoverOverlay()));
}
