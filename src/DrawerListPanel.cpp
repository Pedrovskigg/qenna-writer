#include "DrawerListPanel.h"
#include <QAbstractButton>
#include <QPointer>
#include <QTimer>
#include "AiGate.h"
#include "FlowLayout.h"
#include "SheetDialogs.h"
#include "DrawerViews.h"
#include "BondsLayer.h"
#include "ElementsStore.h"
#include "DocCache.h"
#include "IconUtils.h"
#include "ProjectStorage.h"
#include "GroupBadge.h"
#include "ProjectModel.h"
#include "RoleTiers.h"
#include "PanelMotion.h"
#include "Theme.h"

#include <QAction>
#include <QApplication>
#include <QByteArray>
#include <QColor>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSizePolicy>
#include <QSettings>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {
constexpr const char* kItemMime = "application/x-mira-drawer-item";
// "drawerKey|folderId" da pasta sendo arrastada.
constexpr const char* kFolderMime = "application/x-qenna-drawer-folder";
}

namespace {

struct CardSizeParams {
    int cardW;
    int cardH;
    int cardPhoto;
    int cols;
};
static const CardSizeParams kCardSizes[3] = {
    {  90,  90,  48, 3 },  // 0 = Small
    { 134, 118,  70, 2 },  // 1 = Medium (default)
    { 134, 155,  92, 2 },  // 2 = Large (foto maior, card mais alto, 2 colunas)
};

constexpr int kPanelWidth = 300;
constexpr int kMinPanelWidth = 240;
constexpr int kMaxPanelWidth = 900;
constexpr int kMinPanelHeight = 220;
constexpr int kResizeHandleWidth = 5;

// Função livre (sem Q_OBJECT) — precisa de QCoreApplication::translate() com
// contexto explícito, não tr() bruto, senão o texto nunca é traduzido em
// runtime mesmo com a tradução presente no .ts (mesmo bug do ThemeCard, ver
// translationmemories.md #2). O contexto e os textos batem com os tr()
// já existentes no menu de ordenação logo abaixo, então reaproveita as
// traduções que já existem pra eles.
QString sortLabelFor(DrawerListPanel::SortMode mode, bool asc) {
    switch (mode) {
        case DrawerListPanel::SortCreation:
            return asc ? QCoreApplication::translate("DrawerListPanel", "Criação ↑")
                       : QCoreApplication::translate("DrawerListPanel", "Criação ↓");
        case DrawerListPanel::SortAlpha:
            return QCoreApplication::translate("DrawerListPanel", "A → Z");
        case DrawerListPanel::SortRole:
            return QCoreApplication::translate("DrawerListPanel", "Por papel");
    }
    return QCoreApplication::translate("DrawerListPanel", "Criação ↑");
}

QString miniIconBtnQss() {
    return Theme::qss(QStringLiteral(R"(
        QToolButton {
            background: transparent;
            color: %1;
            border: 1px solid transparent;
            border-radius: @radius-control;
            font-size: 12px;
            padding: 2px 6px;
        }
        QToolButton:hover {
            background: %2;
            color: %3;
            border-color: %4;
        }
        QToolButton:checked, QToolButton[active="true"] {
            background: %5;
            color: %3;
            border-color: %4;
        }
    )")).arg(Theme::textMuted(), Theme::hoverOverlay(), Theme::textBright(), Theme::subtleBorder(), Theme::pressedOverlay());
}

QString folderPillQss() {
    return Theme::qss(QStringLiteral(R"(
        QPushButton {
            background: transparent;
            color: %1;
            border: 1px dashed %2;
            border-radius: @radius-control;
            padding: 2px 10px;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 11px;
        }
        QPushButton:hover {
            background: %3;
            color: %4;
            border-color: %5;
        }
    )")).arg(Theme::textMuted(), Theme::panelBorder(), Theme::hoverOverlay(), Theme::textBright(), Theme::textMuted());
}

QString folderChipQss() {
    // Chip de pasta: arredondado, fundo translúcido, ícone de pasta à esquerda.
    return Theme::qss(QStringLiteral(R"(
        QPushButton {
            background: %3;
            color: %1;
            border: 1px solid %4;
            border-radius: @radius-control;
            padding: 2px 10px;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 11px;
            text-align: left;
        }
        QPushButton:hover {
            background: %5;
            color: %2;
            border-color: %6;
        }
    )")).arg(Theme::textPrimary(), Theme::textBright(),
           Theme::hoverOverlay(), Theme::subtleBorder(),
           Theme::hoverStrong(), Theme::borderStrong());
}

QString folderBackQss() {
    // Botão "voltar" exibido quando se está dentro de uma pasta.
    return Theme::qss(QStringLiteral(R"(
        QPushButton {
            background: %3;
            color: %1;
            border: 1px solid %4;
            border-radius: @radius-control;
            padding: 2px 10px;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 11px;
            text-align: left;
        }
        QPushButton:hover {
            background: %5;
            color: %2;
            border-color: %6;
        }
    )")).arg(Theme::textBright(), Theme::textBright(),
           Theme::hoverOverlay(), Theme::subtleBorder(),
           Theme::hoverStrong(), Theme::focusBorder());
}

QString createButtonQss(const QString& accent) {
    // Botão grande "Criar novo X" — borda na cor da gaveta, fundo translúcido
    // com leve hint do accent. Espelha o .drawerNewItemGhost do Mira 1.
    const QColor c(accent);
    QColor bg = c; bg.setAlphaF(0.12);
    QColor bgHover = c; bgHover.setAlphaF(0.20);
    const QString bgStr = QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(0.10);
    const QString bgHoverStr = QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(0.20);
    return Theme::qss(QStringLiteral(R"(
        QPushButton {
            background: %4;
            color: %1;
            border: 1px solid %2;
            border-radius: @radius-control;
            padding: 10px 12px;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 14px;
            font-weight: 600;
            text-align: left;
        }
        QPushButton:hover {
            background: %3;
        }
        QPushButton:pressed {
            background: %5;
        }
    )")).arg(Theme::textBright(), accent, bgHoverStr, bgStr, bgHoverStr);
}

QPixmap circlePlusPixmap(const QColor& color, int size = 18) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color);
    pen.setWidthF(1.6);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    const int margin = 2;
    const QRectF r(margin, margin, size - margin * 2, size - margin * 2);
    p.drawEllipse(r);
    const double cx = size / 2.0;
    const double cy = size / 2.0;
    const double L = (size - margin * 2) * 0.34;
    p.drawLine(QPointF(cx - L, cy), QPointF(cx + L, cy));
    p.drawLine(QPointF(cx, cy - L), QPointF(cx, cy + L));
    return pm;
}

QPixmap pixFromDataUrl(const QString& dataUrl) {
    if (dataUrl.isEmpty()) return QPixmap();
    const int comma = dataUrl.indexOf(QLatin1Char(','));
    if (comma < 0) return QPixmap();
    const QByteArray raw = QByteArray::fromBase64(dataUrl.mid(comma + 1).toLatin1());
    QPixmap pm;
    pm.loadFromData(raw);
    return pm;
}

QPixmap photoRounded(const QPixmap& src, int side, int radius) {
    if (src.isNull()) return QPixmap();
    QPixmap scaled = src.scaled(side, side, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap out(side, side);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath path;
    path.addRoundedRect(0, 0, side, side, radius, radius);
    p.setClipPath(path);
    const int dx = (scaled.width() - side) / 2;
    const int dy = (scaled.height() - side) / 2;
    p.drawPixmap(-dx, -dy, scaled);
    return out;
}

QString roleColor(const QString& role) {
    // Mira 1 usa um tom só (cyan) pra todos os papéis. Aqui usamos accentInfo()
    // pra ter contraste tanto no tema escuro quanto no claro.
    Q_UNUSED(role);
    return Theme::accentInfo();
}

} // namespace

DrawerListPanel::DrawerListPanel(ProjectModel* model, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_titleLabel(nullptr)
    , m_listLayout(nullptr)
    , m_scroll(nullptr)
    , m_pinBtn(nullptr)
    , m_viewBtn(nullptr)
    , m_sortBtn(nullptr)
    , m_sizeBtn(nullptr)
    , m_createBtn(nullptr)
    , m_folderBtn(nullptr)
{
    setObjectName(QStringLiteral("drawerListPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    {
        const int stored = loadStoredWidth();
        const int w = stored > 0 ? qBound(kMinPanelWidth, stored, kMaxPanelWidth) : kPanelWidth;
        setMinimumWidth(kMinPanelWidth);
        setMaximumWidth(kMaxPanelWidth);
        resize(w, height());
    }
    {
        QSettings qs;
        m_cardSizeIdx = qBound(0, qs.value(QStringLiteral("ui/cardSizeIdx"), 1).toInt(), 2);
    }
    setStyleSheet(Theme::panelQss(QStringLiteral("drawerListPanel"), Theme::PanelKey::Drawers));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    {
        QSettings qs;
        m_toolAppears = qs.value(QStringLiteral("ui/drawerPanel/tool/appears"), false).toBool();
        m_toolHover = qs.value(QStringLiteral("ui/drawerPanel/tool/hover"), true).toBool();
        m_toolTags = qs.value(QStringLiteral("ui/drawerPanel/tool/tags"), false).toBool();
        m_toolSize = qs.value(QStringLiteral("ui/drawerPanel/tool/size"), false).toBool();
    }

    // ---- Header ----
    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("drawerListHeader"));
    header->setStyleSheet(QStringLiteral(
        "#drawerListHeader { border-bottom: 1px solid %1; }").arg(Theme::panelBorder()));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(14, 10, 8, 10);
    headerLayout->setSpacing(4);

    m_titleLabel = new QLabel(tr("Gaveta"), header);
    m_titleLabel->setStyleSheet(QStringLiteral(
        "color: %1; font-family: 'Lora','Crimson Text',serif; font-size: 14px; font-weight: 600;")
        .arg(Theme::textBright()));
    m_titleLabel->setTextFormat(Qt::RichText);
    m_titleLabel->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    connect(m_titleLabel, &QLabel::linkActivated, this, [this](const QString& link) {
        if (link == QStringLiteral("root")) m_currentFolderId.clear();
        else m_currentFolderId = link;
        rebuildContents();
    });
    headerLayout->addWidget(m_titleLabel, /*stretch=*/1);

    auto makeMiniBtn = [this](const QString& glyph, const QString& tip, bool checkable = false) {
        auto* b = new QToolButton(this);
        b->setText(glyph);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setCheckable(checkable);
        b->setAutoRaise(true);
        b->setMinimumHeight(24);
        b->setStyleSheet(miniIconBtnQss());
        return b;
    };

    // Só lupa, ⋯, fixar e fechar: o título da gaveta tem prioridade (com seis
    // botões ele saía cortado, "Personage…"). Exibição, tamanho dos cards e
    // ordem moraram aqui; agora ficam no menu ⋯, junto com estilo e ferramentas.
    m_searchBtn = makeMiniBtn(QString(), tr("Buscar nesta gaveta"), /*checkable=*/true);
    m_searchBtn->setFixedWidth(28);
    m_searchBtn->setIcon(IconUtils::loadToolbarIcon(
        QStringLiteral(":/icons/search.svg"),
        QColor(Theme::textPrimary()),
        QColor(Theme::textBright()),
        QColor(Theme::textBright()),
        QSize(13, 13)));
    connect(m_searchBtn, &QToolButton::toggled, this, &DrawerListPanel::setSearchActive);
    headerLayout->addWidget(m_searchBtn);

    // Ícones de verdade (eram "⋯" e "📌" em texto, que a fonte desenhava como
    // pontinhos). O de exibição é o mesmo layout.svg do Manuscrito, da
    // Referência e do Pensário; a cor entra em refreshHeaderIcons().
    m_moreBtn = makeMiniBtn(QString(), tr("Estilo, exibição, ordem e ferramentas"));
    m_moreBtn->setFixedWidth(28);
    connect(m_moreBtn, &QToolButton::clicked, this, &DrawerListPanel::showMoreMenu);
    headerLayout->addWidget(m_moreBtn);

    m_pinBtn = makeMiniBtn(QString(), tr("Fixar painel"), /*checkable=*/true);
    m_pinBtn->setFixedWidth(28);
    connect(m_pinBtn, &QToolButton::toggled, this, [this](bool on) {
        m_pinned = on;
    });
    headerLayout->addWidget(m_pinBtn);

    m_tipsBtn = makeMiniBtn(QStringLiteral("?"), tr("Passo a passo da gaveta de personagens"));
    m_tipsBtn->setFixedWidth(28);
    m_tipsBtn->hide();   // só a gaveta de personagens tem passo a passo (openDrawer mostra)
    connect(m_tipsBtn, &QToolButton::clicked, this, &DrawerListPanel::tipsRequested);
    headerLayout->addWidget(m_tipsBtn);

    auto* btnClose = makeMiniBtn(QStringLiteral("×"), tr("Fechar"));
    btnClose->setFixedWidth(28);
    btnClose->setStyleSheet(miniIconBtnQss());
    connect(btnClose, &QToolButton::clicked, this, &DrawerListPanel::closePanel);
    headerLayout->addWidget(btnClose);

    root->addWidget(header);
    m_header = header;
    refreshHeaderIcons();

    // ---- "Nesta cena" (LeftBar que lê a cena): escondida até ter o que mostrar ----
    m_sceneStrip = new QWidget(this);
    m_sceneStrip->setObjectName(QStringLiteral("drawerSceneStrip"));
    m_sceneStripLayout = new FlowLayout(m_sceneStrip, 6);
    m_sceneStripLayout->setContentsMargins(12, 10, 12, 2);
    m_sceneStrip->hide();
    root->addWidget(m_sceneStrip);

    // ---- Campo de busca (escondido até a lupa ser ligada) ----
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("Buscar nesta gaveta..."));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->hide();
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString& q) {
        m_searchQuery = q.trimmed();
        rebuildContents();
    });
    // Esc fecha a busca e devolve a gaveta como estava.
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() {
        if (m_searchQuery.isEmpty() && m_searchBtn) m_searchBtn->setChecked(false);
    });
    root->addWidget(m_searchEdit);

    // ---- Barra de ação (criar item + pasta) ----
    auto* actionBar = new QWidget(this);
    m_actionBar = actionBar;
    actionBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto* actionLayout = new QVBoxLayout(actionBar);
    actionLayout->setContentsMargins(12, 12, 12, 10);
    actionLayout->setSpacing(8);

    m_createBtn = new QPushButton(actionBar);
    m_createBtn->setCursor(Qt::PointingHandCursor);
    m_createBtn->setIconSize(QSize(18, 18));
    m_createBtn->setMinimumHeight(40);
    connect(m_createBtn, &QPushButton::clicked, this, [this]() {
        if (!m_currentKey.isEmpty()) emit newItemRequested(m_currentKey, m_currentFolderId);
    });
    actionLayout->addWidget(m_createBtn);

    // Strip horizontal: chips de pastas + botão "+ Pasta", igual Mira 1.
    m_folderStrip = new QWidget(actionBar);
    m_folderStripLayout = new FlowLayout(m_folderStrip, 6);
    m_folderBtn = new QPushButton(tr("+ Pasta"), m_folderStrip);
    m_folderBtn->setCursor(Qt::PointingHandCursor);
    m_folderBtn->setStyleSheet(folderPillQss());
    m_folderBtn->setMinimumHeight(24);
    connect(m_folderBtn, &QPushButton::clicked, this, [this]() {
        if (!m_currentKey.isEmpty()) emit newFolderRequested(m_currentKey, m_currentFolderId);
    });
    // Chips de pasta vão à esquerda e m_folderBtn logo depois; o que não cabe desce de linha.
    m_folderStripLayout->addWidget(m_folderBtn);
    actionLayout->addWidget(m_folderStrip);

    root->addWidget(actionBar);

    // ---- Scroll ----
    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("drawerListScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setStyleSheet(QStringLiteral("#drawerListScroll { background: transparent; }"));

    m_listHost = new QWidget(m_scroll);
    m_listHost->setObjectName(QStringLiteral("drawerListHost"));
    m_listHost->setStyleSheet(QStringLiteral("background: transparent;"));
    m_listLayout = new QVBoxLayout(m_listHost);
    m_listLayout->setContentsMargins(12, 0, 12, 12);
    m_listLayout->setSpacing(8);
    m_listLayout->addStretch();
    m_scroll->setWidget(m_listHost);
    root->addWidget(m_scroll, /*stretch=*/1);

    m_altHost = new QWidget(this);
    m_altLayout = new QVBoxLayout(m_altHost);
    m_altLayout->setContentsMargins(0, 0, 0, 0);
    m_altLayout->setSpacing(0);
    m_altHost->hide();
    root->addWidget(m_altHost, /*stretch=*/1);

    // Ficha no hover
    m_hoverTimer = new QTimer(this);
    m_hoverTimer->setSingleShot(true);
    m_hoverTimer->setInterval(450);
    connect(m_hoverTimer, &QTimer::timeout, this, &DrawerListPanel::showHoverCard);
    m_hoverCard = new QLabel(this, Qt::ToolTip | Qt::FramelessWindowHint);
    m_hoverCard->setAttribute(Qt::WA_ShowWithoutActivating);
    m_hoverCard->setTextFormat(Qt::RichText);
    m_hoverCard->setWordWrap(true);
    m_hoverCard->setFixedWidth(270);
    m_hoverCard->hide();

    // Overlay de vínculos — desenha por cima dos rowWraps (transparente p/ mouse).
    m_bondsLayer = new BondsLayer(m_listHost);
    m_bondsLayer->raise();
    m_listHost->setMouseTracking(true);
    m_listHost->installEventFilter(this);

    if (m_model) {
        connect(m_model, &ProjectModel::drawersChanged, this, &DrawerListPanel::onDrawersChanged);
    }
    // o documento aberto pela gaveta fica marcado nas formas de documento
    connect(this, &DrawerListPanel::itemActivated, this, [this](const QString&, const QString& id) {
        m_activeDocId = id;
        if (!isDocStyle(m_style) || !m_listHost) return;
        for (QWidget* w : m_listHost->findChildren<QWidget*>()) {
            const QVariant d = w->property("docId");
            if (!d.isValid()) continue;
            w->setProperty("on", d.toString() == id);
            w->style()->unpolish(w);
            w->style()->polish(w);
            w->update();
        }
    });

    updateSortButton();
    updateViewButton();

    // ---- Resize handle (borda direita) ----
    m_resizeHandle = new QWidget(this);
    m_resizeHandle->setObjectName(QStringLiteral("drawerResizeHandle"));
    m_resizeHandle->setCursor(Qt::SizeHorCursor);
    m_resizeHandle->setStyleSheet(QStringLiteral(
        "#drawerResizeHandle { background: transparent; }"
        "#drawerResizeHandle:hover { background: %1; }").arg(Theme::subtleBorder()));
    m_resizeHandle->setAttribute(Qt::WA_StyledBackground, true);
    m_resizeHandle->installEventFilter(this);
    m_resizeHandle->setGeometry(width() - kResizeHandleWidth, 0, kResizeHandleWidth, height());
    m_resizeHandle->raise();

    // ---- Resize handle (borda inferior) ----
    m_resizeHandleBottom = new QWidget(this);
    m_resizeHandleBottom->setObjectName(QStringLiteral("drawerResizeHandleBottom"));
    m_resizeHandleBottom->setCursor(Qt::SizeVerCursor);
    m_resizeHandleBottom->setStyleSheet(QStringLiteral(
        "#drawerResizeHandleBottom { background: transparent; }"
        "#drawerResizeHandleBottom:hover { background: %1; }").arg(Theme::subtleBorder()));
    m_resizeHandleBottom->setAttribute(Qt::WA_StyledBackground, true);
    m_resizeHandleBottom->installEventFilter(this);
    m_resizeHandleBottom->setGeometry(0, height() - kResizeHandleWidth,
                                      width() - kResizeHandleWidth, kResizeHandleWidth);
    m_resizeHandleBottom->raise();

    // Restaurar altura salva, se houver
    {
        const int storedH = loadStoredHeight();
        if (storedH > 0) {
            m_heightUserSet = true;
            m_desiredHeight = qMax(kMinPanelHeight, storedH);
            resize(width(), m_desiredHeight);
        }
    }

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged,
            this, &DrawerListPanel::applyTheme);

    hide();
}

void DrawerListPanel::setHeaderTint(bool on) {
    if (m_headerTint == on) return;
    m_headerTint = on;
    applyHeaderLook();
}

void DrawerListPanel::applyHeaderLook() {
    if (!m_header) return;
    if (m_headerTint && !m_currentKey.isEmpty()) {
        const QColor c(currentDrawerColor());
        const auto rgba = [&c](qreal a) {
            return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(QString::number(a, 'f', 2));
        };
        m_header->setStyleSheet(QStringLiteral(
            "#drawerListHeader { background: %1; border-bottom: 1px solid %2;"
            " border-top-left-radius: %3px; border-top-right-radius: %3px; }")
            .arg(rgba(0.14), rgba(0.30)).arg(Theme::panelRadius()));
    } else {
        m_header->setStyleSheet(QStringLiteral(
            "#drawerListHeader { border-bottom: 1px solid %1; }").arg(Theme::panelBorder()));
    }
}

void DrawerListPanel::setSceneHighlight(const QString& heading, const QList<QPair<QString, QString>>& items) {
    if (!m_sceneStrip || !m_sceneStripLayout) return;
    while (QLayoutItem* it = m_sceneStripLayout->takeAt(0)) {
        if (QWidget* w = it->widget()) { w->hide(); w->deleteLater(); }
        delete it;
    }
    if (heading.isEmpty() || items.isEmpty() || m_currentKey.isEmpty()) { m_sceneStrip->hide(); return; }
    const QColor c(currentDrawerColor());
    const auto rgba = [&c](qreal a) {
        return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(QString::number(a, 'f', 2));
    };
    auto* lab = new QLabel(heading.toUpper(), m_sceneStrip);
    lab->setStyleSheet(QStringLiteral("color: %1; font-size: 10px; font-weight: 700; letter-spacing: 1px; padding: 4px 2px 0 0;")
                           .arg(Theme::textMuted()));
    m_sceneStripLayout->addWidget(lab);
    for (const auto& item : items) {
        auto* chip = new QPushButton(item.second, m_sceneStrip);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setMinimumHeight(24);
        chip->setStyleSheet(QStringLiteral(
            "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: 11px; padding: 2px 10px; font-size: 12px; }"
            "QPushButton:hover { background: %4; }")
            .arg(rgba(0.14), Theme::textBright(), rgba(0.35), rgba(0.24)));
        const QString id = item.first;
        connect(chip, &QPushButton::clicked, this, [this, id]() {
            if (!m_currentKey.isEmpty()) emit itemActivated(m_currentKey, id);
        });
        m_sceneStripLayout->addWidget(chip);
    }
    m_sceneStrip->show();
}

void DrawerListPanel::refreshHeaderIcons() {
    const QColor ic(Theme::textMuted());
    const QColor ih(Theme::textBright());
    if (m_searchBtn)
        m_searchBtn->setIcon(IconUtils::loadToolbarIcon(QStringLiteral(":/icons/search.svg"),
                                                        QColor(Theme::textPrimary()), ih, ih, QSize(13, 13)));
    if (m_moreBtn)
        m_moreBtn->setIcon(IconUtils::loadToolbarIcon(QStringLiteral(":/icons/layout.svg"), ic, ih, ih, QSize(15, 15)));
    // Fixado, o alfinete acende na cor de destaque do tema.
    if (m_pinBtn)
        m_pinBtn->setIcon(IconUtils::loadToolbarIcon(QStringLiteral(":/icons/elements/pin.svg"), ic, ih,
                                                     QColor(Theme::accentDefault()), QSize(15, 15)));
}

void DrawerListPanel::applyTheme() {
    setStyleSheet(Theme::panelQss(QStringLiteral("drawerListPanel"), Theme::PanelKey::Drawers));
    applyHeaderLook();
    refreshHeaderIcons();
    // Os elementos internos (header, cards, chips, action bar) são reconstruídos
    // ao reabrir o painel — basta reaplicar a base do painel pro background/border
    // novo aparecerem imediatamente.
    if (isPanelOpen()) rebuildContents();
}

void DrawerListPanel::setElementsStore(ElementsStore* store) {
    m_elementsStore = store;
    if (store) {
        connect(store, &ElementsStore::changed, this, [this]() {
            if (!isPanelOpen()) return;
            rebuildContents();
        });
    }
}

void DrawerListPanel::openDrawer(const QString& drawerKey, const QString& folderId) {
    // Trocar de gaveta com o painel aberto: o conteúdo velho sai e o novo
    // entra em cascata (abrindo do zero, quem anima é o PanelMotion no show).
    const bool switching = isVisible() && drawerKey != m_currentKey;
    if (switching) PanelMotion::swapOut(motionArea());
    // Trocar de gaveta zera a busca — resultado da gaveta anterior não vale
    // aqui, e deixar o campo preenchido faria a nova abrir "vazia".
    if (drawerKey != m_currentKey) {
        m_searchQuery.clear();
        m_searchTextCache.clear();
        if (m_searchEdit) { m_searchEdit->clear(); m_searchEdit->hide(); }
        if (m_searchBtn && m_searchBtn->isChecked()) {
            const QSignalBlocker blocker(m_searchBtn);
            m_searchBtn->setChecked(false);
        }
    }
    if (m_currentKey != drawerKey) {
        m_currentKey = drawerKey;
        m_currentFolderId.clear();
        // Reset view mode default por gaveta: grid pra element drawer, list pra genérica.
        m_gridView = currentDrawerIsElement();
        m_style = storedStyleFor(drawerKey);
        m_tagFilter.clear();
        m_foldedFolders.clear();
        for (const QString& f : QSettings().value(QStringLiteral("ui/drawerFolded/") + drawerKey).toStringList()) m_foldedFolders.insert(f);
        m_dossierSel.clear();
        m_compareA.clear();
        m_compareB.clear();
        m_trashView = false;
        applyStyleWidth();
    }
    if (m_tipsBtn) m_tipsBtn->setVisible(currentDrawerIsCharacter());
    if (!folderId.isEmpty()) {
        m_currentFolderId = folderId;
    }
    updateActionBar();
    updateSortButton();
    updateViewButton();
    rebuildFolderStrip();
    rebuildContents();
    applyHeaderLook();
    show();
    if (switching) playIntro(60);
}

QWidget* DrawerListPanel::motionArea() const {
    return (m_altHost && m_altHost->isVisible()) ? m_altHost : m_scroll->viewport();
}

void DrawerListPanel::playIntro(int delayMs) {
    QList<QWidget*> rows;
    auto take = [&](QLayout* lay) {
        if (!lay) return;
        for (int i = 0; i < lay->count(); ++i) {
            QWidget* w = lay->itemAt(i)->widget();
            if (!w || !w->isVisible()) continue;
            // Retratos, Polaroid, Crachás e Galeria desenham os próprios itens.
            if (auto* v = qobject_cast<DwBondDragBase*>(w)) v->startIntro(delayMs);
            else rows << w;
        }
    };
    if (m_altHost && m_altHost->isVisible()) take(m_altLayout);
    else take(m_listLayout);
    // As linhas de vínculo do Clássico entram junto com os cards, não antes.
    if (m_bondsLayer && m_bondsLayer->isVisible() && !rows.isEmpty())
        rows.insert(std::min<qsizetype>(rows.size(), 13), m_bondsLayer);
    PanelMotion::cascade(rows, delayMs);
}

void DrawerListPanel::closePanel() {
    disarmHover();
    m_currentKey.clear();
    m_currentFolderId.clear();
    hide();
    emit panelClosed();
}

void DrawerListPanel::onDrawersChanged() {
    // Documento editado/renomeado: o texto guardado pra busca envelheceu.
    m_searchTextCache.clear();
    m_docInfo.clear();
    if (m_currentKey.isEmpty()) return;
    if (m_model && !m_model->findDrawer(m_currentKey)) {
        closePanel();
        return;
    }
    updateActionBar();
    rebuildFolderStrip();
    rebuildContents();
}

void DrawerListPanel::enterFolder(const QString& folderId) {
    m_currentFolderId = folderId;
    rebuildFolderStrip();
    rebuildContents();
}

void DrawerListPanel::goUpOneLevel() {
    if (m_currentFolderId.isEmpty() || !m_model) return;
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return;
    QString parent;
    for (const auto& f : drawer->folders) {
        if (f.id == m_currentFolderId) { parent = f.parentId; break; }
    }
    m_currentFolderId = parent;
    rebuildFolderStrip();
    rebuildContents();
}

void DrawerListPanel::updateBreadcrumb() {
    if (!m_model) return;
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return;

    const QString linkStyle    = QStringLiteral("color: %1; text-decoration: none;").arg(Theme::textMuted());
    const QString currentStyle = QStringLiteral("color: %1;").arg(Theme::textBright());
    const QString sepStyle     = QStringLiteral("color: %1;").arg(Theme::textMuted());

    QString html;
    const QString drawerTitle = drawer->title.isEmpty() ? tr("Gaveta") : drawer->title;

    if (m_currentFolderId.isEmpty()) {
        html = QStringLiteral("<span style='%1'>%2</span>").arg(currentStyle, drawerTitle.toHtmlEscaped());
    } else {
        html = QStringLiteral("<a href='root' style='%1'>%2</a>").arg(linkStyle, drawerTitle.toHtmlEscaped());
        const QStringList ancestors = ancestorFolderIds(m_currentFolderId);
        for (int i = ancestors.size() - 1; i >= 1; --i) {
            const QString fid = ancestors.at(i);
            html += QStringLiteral(" <span style='%1'>/</span> ").arg(sepStyle);
            html += QStringLiteral("<a href='%1' style='%2'>%3</a>")
                .arg(fid.toHtmlEscaped(), linkStyle, folderTitle(fid).toHtmlEscaped());
        }
        html += QStringLiteral(" <span style='%1'>/</span> ").arg(sepStyle);
        html += QStringLiteral("<span style='%1'>%2</span>")
            .arg(currentStyle, folderTitle(m_currentFolderId).toHtmlEscaped());
    }
    m_titleLabel->setText(html);
}

QString DrawerListPanel::createButtonLabel() const {
    if (!m_model || m_currentKey.isEmpty()) return tr("Criar novo documento");
    const Drawer* d = m_model->findDrawer(m_currentKey);
    if (!d) return tr("Criar novo documento");
    if (d->drawerElementType == QStringLiteral("character")) return tr("Criar novo personagem");
    if (d->drawerElementType == QStringLiteral("setting"))   return tr("Criar novo cenário");
    if (d->drawerElementType == QStringLiteral("object"))    return tr("Criar novo objeto");
    return tr("Criar novo documento");
}

QString DrawerListPanel::currentDrawerColor() const {
    // O tema pode pedir o destaque dele aqui dentro, no lugar da cor da gaveta.
    if (Theme::drawerAccentFromTheme()) return Theme::accentDefault();
    if (!m_model || m_currentKey.isEmpty()) return Theme::accentDefault();
    const Drawer* d = m_model->findDrawer(m_currentKey);
    if (!d || d->color.isEmpty()) return Theme::accentDefault();
    return d->color;
}

bool DrawerListPanel::currentDrawerIsCharacter() const {
    if (!m_model || m_currentKey.isEmpty()) return false;
    const Drawer* d = m_model->findDrawer(m_currentKey);
    return d && d->drawerElementType == QStringLiteral("character");
}

bool DrawerListPanel::currentDrawerIsElement() const {
    if (!m_model || m_currentKey.isEmpty()) return false;
    const Drawer* d = m_model->findDrawer(m_currentKey);
    if (!d) return false;
    return d->drawerElementType == QStringLiteral("character")
        || d->drawerElementType == QStringLiteral("setting")
        || d->drawerElementType == QStringLiteral("object");
}

void DrawerListPanel::rebuildFolderStrip() {
    if (!m_folderStripLayout || !m_folderBtn) return;

    // Tira tudo; o m_folderBtn volta no fim, depois das pastas.
    while (QLayoutItem* it = m_folderStripLayout->takeAt(0)) {
        if (QWidget* w = it->widget(); w && w != m_folderBtn) { w->hide(); w->deleteLater(); }
        delete it;
    }
    const auto finish = [this](bool showFolderBtn) {
        m_folderStripLayout->addWidget(m_folderBtn);
        m_folderBtn->setVisible(showFolderBtn);
        m_folderStripLayout->invalidate();
        if (m_folderStrip) m_folderStrip->updateGeometry();
    };

    if (!m_model || m_currentKey.isEmpty()) { finish(true); return; }
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) { finish(true); return; }
    // Árvore, Fichário, Sumário e Caderno mostram as pastas dentro da gaveta: aqui fica só o "+ Pasta".
    if (isDocStyle(m_style)) { finish(true); return; }

    // Ícone de pasta tintado com a cor do texto (mesmo pipeline da TopBar).
    static const QIcon folderIcon = IconUtils::loadToolbarIcon(
        QStringLiteral(":/icons/folder.svg"),
        QColor(Theme::textPrimary()),
        QColor(Theme::textBright()),
        QColor(Theme::textBright()),
        QSize(12, 12));

    if (!m_currentFolderId.isEmpty()) {
        // Dentro de uma pasta: mostra só o botão de voltar com o nome da pasta.
        const QString name = folderTitle(m_currentFolderId);
        auto* back = new QPushButton(QStringLiteral("◂  %1").arg(name.isEmpty() ? tr("Pasta") : name), m_folderStrip);
        back->setCursor(Qt::PointingHandCursor);
        back->setStyleSheet(folderBackQss());
        back->setMinimumHeight(24);
        connect(back, &QPushButton::clicked, this, [this]() {
            m_currentFolderId.clear();
            rebuildFolderStrip();
            rebuildContents();
        });
        m_folderStripLayout->addWidget(back);
        finish(false);
        return;
    }

    // Raiz: pastas filhas de "" como chips, e o m_folderBtn visível depois delas.
    const QList<Folder> roots = ProjectModel::childFolders(*drawer, QString());
    for (const auto& f : roots) {
        const QString fid = f.id;
        auto* chip = new QPushButton(f.title, m_folderStrip);
        chip->setIcon(folderIcon);
        chip->setIconSize(QSize(12, 12));
        chip->setCursor(Qt::PointingHandCursor);
        chip->setStyleSheet(folderChipQss());
        chip->setMinimumHeight(24);
        chip->setToolTip(f.title);
        chip->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(chip, &QPushButton::clicked, this, [this, fid]() {
            enterFolder(fid);
            rebuildFolderStrip();
        });
        connect(chip, &QPushButton::customContextMenuRequested, this, [this, chip, fid](const QPoint& pos) {
            showFolderContextMenu(fid, chip->mapToGlobal(pos));
        });
        installDropTargetOnFolderChip(chip, fid);
        installFolderDragSource(chip, fid);
        m_folderStripLayout->addWidget(chip);
    }
    finish(true);
}

void DrawerListPanel::updateActionBar() {
    if (!m_createBtn) return;
    const QString accent = currentDrawerColor();
    m_createBtn->setText(QStringLiteral("  ") + createButtonLabel());
    m_createBtn->setToolTip(tr("%1 (Ctrl+N)").arg(createButtonLabel()));
    m_createBtn->setIcon(QIcon(circlePlusPixmap(QColor(accent), 18)));
    m_createBtn->setStyleSheet(createButtonQss(accent));
    updateSizeButton();
}

void DrawerListPanel::updateSortButton() {
    if (!m_sortBtn) return;
    m_sortBtn->setText(QStringLiteral("⇅ %1").arg(sortLabelFor(m_sortMode, m_sortAscending)));
}

void DrawerListPanel::updateSizeButton() {
    if (!m_sizeBtn) return;
    const bool visible = currentDrawerIsElement() && m_gridView;
    m_sizeBtn->setVisible(visible);
    const char* labels[] = { "S", "M", "G" };
    m_sizeBtn->setText(QLatin1String(labels[m_cardSizeIdx]));
    const char* tips[] = {
        QT_TR_NOOP("Cards: Pequeno"),
        QT_TR_NOOP("Cards: Médio"),
        QT_TR_NOOP("Cards: Grande")
    };
    m_sizeBtn->setToolTip(tr(tips[m_cardSizeIdx]));
}

void DrawerListPanel::updateViewButton() {
    if (!m_viewBtn) return;
    // Só faz sentido alternar quando é element drawer.
    m_viewBtn->setVisible(currentDrawerIsElement());
    m_viewBtn->setText(m_gridView ? QStringLiteral("⊞") : QStringLiteral("☰"));
    m_viewBtn->setToolTip(m_gridView
        ? tr("Exibição: Blocos — clique para Lista")
        : tr("Exibição: Lista — clique para Blocos"));
    updateSizeButton();
}


// ───────────────────────── Busca dentro da gaveta ─────────────────────────

void DrawerListPanel::setSearchActive(bool on)
{
    if (!m_searchEdit) return;
    m_searchEdit->setVisible(on);
    if (on) {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    } else {
        m_searchEdit->clear();          // dispara textChanged -> volta a lista normal
        m_searchQuery.clear();
        // O texto dos documentos só interessa enquanto a busca está aberta;
        // segurar isso em memória depois seria desperdício num projeto grande.
        m_searchTextCache.clear();
        rebuildContents();
    }
}

QString DrawerListPanel::itemPlainText(const DrawerItem& it) const
{
    auto cached = m_searchTextCache.constFind(it.id);
    if (cached != m_searchTextCache.constEnd()) return cached.value();

    QString html;
    if (it.isSheet) {
        // Ficha de personagem não tem arquivo: o conteúdo vive nos campos.
        html = ProjectModel::characterSheetToHtml(it.sheet, it.title, QString(), QString());
    } else if (it.hasInlineHtml) {
        html = it.html;
    } else if (m_cache && m_cache->has(DocCache::itemKey(it.id))) {
        // Documento aberto nesta sessão: usa o que está em memória, que também
        // é a versão mais recente (pode ter edição ainda não salva).
        html = m_cache->get(DocCache::itemKey(it.id));
    } else if (!m_projectRoot.isEmpty() && !it.file.isEmpty()) {
        bool ok = false;
        html = ProjectStorage::readText(
            ProjectStorage::joinPath(m_projectRoot, it.file), &ok);
        if (!ok) html.clear();
    }

    QString plain;
    if (!html.isEmpty()) {
        QTextDocument doc;
        doc.setHtml(html);
        plain = doc.toPlainText();
    }
    m_searchTextCache.insert(it.id, plain);
    return plain;
}

QString DrawerListPanel::itemFolderPath(const QString& folderId) const
{
    if (folderId.isEmpty() || !m_model) return QString();
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return QString();
    QStringList partes;
    QString cur = folderId;
    // Sobe até a raiz montando o caminho; o guarda de 20 níveis existe só pra
    // um dado corrompido (ciclo de pastas) não travar a UI.
    for (int guard = 0; guard < 20 && !cur.isEmpty(); ++guard) {
        const Folder* achou = nullptr;
        for (const Folder& f : drawer->folders) {
            if (f.id == cur) { achou = &f; break; }
        }
        if (!achou) break;
        partes.prepend(achou->title);
        cur = achou->parentId;
    }
    return partes.join(QStringLiteral(" / "));
}

QList<DrawerItem> DrawerListPanel::searchHits() const
{
    QList<DrawerItem> hits;
    if (!m_model || m_searchQuery.isEmpty()) return hits;
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return hits;

    const QString needle = m_searchQuery.toLower();
    // Conteúdo só a partir de 3 letras. Com 1 ou 2, a busca por texto casaria
    // com quase tudo e ainda obrigaria a ler TODOS os documentos da gaveta de
    // uma vez — trabalho pesado disparado pela primeira tecla digitada, que é
    // exatamente o tipo de varredura que já travou o app antes. Título continua
    // valendo desde a primeira letra, e é barato.
    const bool varrerConteudo = needle.size() >= 3;

    // Título primeiro, conteúdo só se o título não bater: ler documento é o
    // caro aqui, e a maioria das buscas acha pelo nome.
    QList<DrawerItem> porTitulo, porConteudo;
    for (const DrawerItem& it : drawer->items) {
        if (it.title.toLower().contains(needle)) { porTitulo.append(it); continue; }
        if (varrerConteudo && itemPlainText(it).toLower().contains(needle))
            porConteudo.append(it);
    }
    // Quem bate no título vem antes: é quase sempre o que se procurava.
    hits = porTitulo;
    hits += porConteudo;
    return hits;
}

void DrawerListPanel::rebuildContents() {
    if (!m_listLayout) return;

    disarmHover();
    m_cardByItemId.clear();
    m_bondHintLabel = nullptr;
    if (m_altLayout) {
        while (m_altLayout->count() > 0) {
            QLayoutItem* item = m_altLayout->takeAt(0);
            if (auto* w = item->widget()) { w->hide(); w->deleteLater(); }
            delete item;
        }
    }

    while (m_listLayout->count() > 1) {
        QLayoutItem* item = m_listLayout->takeAt(0);
        if (auto* w = item->widget()) w->deleteLater();
        delete item;
    }

    if (!m_model || m_currentKey.isEmpty()) {
        if (m_bondsLayer) {
            m_bondsLayer->setBonds({});
            m_bondsLayer->setCardPositions({});
        }
        return;
    }
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) {
        if (m_bondsLayer) {
            m_bondsLayer->setBonds({});
            m_bondsLayer->setCardPositions({});
        }
        return;
    }

    updateBreadcrumb();
    updateViewButton();
    if (m_actionBar) m_actionBar->setVisible(!m_trashView);
    if (m_trashView) {
        if (m_bondsLayer) {
            m_bondsLayer->setBonds({});
            m_bondsLayer->setCardPositions({});
        }
        m_scroll->hide();
        m_altHost->show();
        buildTrash();
        return;
    }
    if (m_toolAppears && currentDrawerIsElement()) computeAppearances();
    else { m_appears.clear(); m_chapterLabels.clear(); }

    // Em busca, a pasta atual é ignorada de propósito: o valor está em achar o
    // que está numa subpasta que o autor não lembra qual é.
    const bool buscando = !m_searchQuery.isEmpty();

    // Lado a lado, Dossiê e Tabela ocupam o painel todo (sem o scroll da lista).
    // Resultado de busca sai sempre na lista do Clássico.
    const bool compare = !m_compareA.isEmpty() && !m_compareB.isEmpty();
    const bool alt = compare || (!buscando && (m_style == Style::Dossier || m_style == Style::Table));
    m_scroll->setVisible(!alt);
    m_altHost->setVisible(alt);
    if (alt || (!buscando && m_style != Style::Classic)) {
        if (m_bondsLayer) {
            m_bondsLayer->setBonds({});
            m_bondsLayer->setCardPositions({});
        }
        bool dummy = false;
        const QList<DrawerItem> its = visibleItems(&dummy);
        if (compare) buildCompare();
        else if (m_style == Style::Dossier) buildDossier(its);
        else if (m_style == Style::Table) buildTable(its);
        else if (m_style == Style::Portraits) buildPortraits(its);
        else if (m_style == Style::Polaroid) buildPolaroid(its);
        else if (m_style == Style::Badges) buildBadges(its);
        else if (m_style == Style::Gallery) buildGallery(its);
        else if (m_style == Style::DocTree) buildDocTree();
        else if (m_style == Style::DocCards) buildDocCards();
        else if (m_style == Style::DocToc) buildDocToc();
        else if (m_style == Style::DocNotebook) buildDocNotebook();
        return;
    }

    int row = 0;
    // "Voltar" sai de cena durante a busca — não há pasta corrente pra voltar.
    if (!m_currentFolderId.isEmpty() && !buscando) {
        auto* back = new QToolButton(this);
        back->setText(QStringLiteral("↑  %1").arg(tr("Voltar")));
        back->setCursor(Qt::PointingHandCursor);
        back->setMinimumHeight(28);
        back->setStyleSheet(Theme::qss(QStringLiteral(R"(
            QToolButton {
                background: transparent;
                color: %1;
                border: 1px solid transparent;
                border-radius: @radius-control;
                padding: 4px 10px;
                text-align: left;
                font-family: 'Lora','Crimson Text',serif;
                font-size: 13px;
                font-style: italic;
            }
            QToolButton:hover { background: %2; color: %3; }
        )")).arg(Theme::textMuted(), Theme::hoverOverlay(), Theme::textBright()));
        back->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(back, &QToolButton::clicked, this, &DrawerListPanel::goUpOneLevel);
        m_listLayout->insertWidget(row++, back);
    }

    int displayedCount = 0;

    // Pastas agora ficam no strip horizontal acima (rebuildFolderStrip),
    // não como linhas verticais.

    QList<DrawerItem> items;
    if (buscando) {
        items = searchHits();
    } else {
        for (const auto& it : drawer->items) {
            if (it.folderId == m_currentFolderId) items.append(it);
        }
    }

    // Resolve role efetivo (item.role; senão, do Element vinculado).
    auto effectiveRole = [this](const DrawerItem& it) -> QString {
        if (!it.role.isEmpty()) return it.role;
        if (m_elementsStore && !it.elementId.isEmpty()) {
            if (const Element* e = m_elementsStore->findElement(it.elementId)) return e->role;
        }
        return QString();
    };

    // Sort — a busca já vem ordenada por relevância (título antes de conteúdo),
    // então reordenar aqui só atrapalharia.
    const SortMode mode = buscando ? SortCreation : m_sortMode;
    const bool asc = buscando ? true : m_sortAscending;
    if (mode == SortAlpha) {
        std::sort(items.begin(), items.end(), [](const DrawerItem& a, const DrawerItem& b) {
            return QString::localeAwareCompare(a.title, b.title) < 0;
        });
    } else if (mode == SortRole) {
        std::sort(items.begin(), items.end(), [&effectiveRole](const DrawerItem& a, const DrawerItem& b) {
            const QString ra = effectiveRole(a);
            const QString rb = effectiveRole(b);
            const int cmp = QString::localeAwareCompare(ra, rb);
            if (cmp != 0) return cmp < 0;
            return QString::localeAwareCompare(a.title, b.title) < 0;
        });
    } else if (mode == SortAppearances) {
        std::stable_sort(items.begin(), items.end(), [this](const DrawerItem& a, const DrawerItem& b) {
            return appearsFor(a).count(true) > appearsFor(b).count(true);
        });
    } else if (!asc) {
        std::reverse(items.begin(), items.end());
    }

    // Resultado de busca sai sempre em lista: o card em grade não tem onde
    // dizer de qual pasta o item veio, que é metade da resposta.
    const bool gridView = !buscando && m_gridView && currentDrawerIsElement();
    if (gridView) {
        // Distribui os cards com stretches iguais antes, entre e depois — assim o
        // espaço extra (quando o painel é alargado) vira afastamento proporcional
        // entre os cards, deixando respiro pra linhas de vínculo entre eles.
        const CardSizeParams& csz = kCardSizes[m_cardSizeIdx];
        const int maxCols = csz.cols;
        const int rowH = csz.cardH;
        QHBoxLayout* currentRow = nullptr;
        int colInRow = 0;
        for (const auto& it : items) {
            if (colInRow == 0) {
                auto* rowWrap = new QWidget(this);
                rowWrap->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                rowWrap->setFixedHeight(rowH);
                rowWrap->setMouseTracking(true);
                rowWrap->setProperty("isBondRow", true);
                rowWrap->installEventFilter(this);
                currentRow = new QHBoxLayout(rowWrap);
                currentRow->setSpacing(0);
                currentRow->setContentsMargins(0, 0, 0, 0);
                currentRow->addStretch(1); // antes do primeiro
                m_listLayout->insertWidget(row++, rowWrap, /*stretch=*/0, Qt::AlignTop);
            }
            currentRow->addWidget(makeElementCard(it.id, it.title, effectiveRole(it), it.elementId));
            ++colInRow;
            ++displayedCount;
            if (colInRow < maxCols) {
                currentRow->addStretch(1); // entre cards
            } else {
                currentRow->addStretch(1); // após o último da linha
                colInRow = 0;
                currentRow = nullptr;
            }
        }
        if (currentRow) {
            // Linha incompleta no fim — fecha com stretches pros lados ficarem balanceados.
            for (int i = colInRow; i < maxCols; ++i) {
                currentRow->addStretch(1); // célula vazia
                currentRow->addStretch(1);
            }
            currentRow->addStretch(1);
        }
    } else {
        for (const auto& it : items) {
            QString label = it.title;
            if (buscando) {
                const QString pasta = itemFolderPath(it.folderId);
                label += QStringLiteral("   ·  %1")
                    .arg(pasta.isEmpty() ? tr("(raiz da gaveta)") : pasta);
            }
            m_listLayout->insertWidget(row++,
                makeRow(label, /*isFolder=*/false, it.id,
                        buscando ? QString() : effectiveRole(it)));
            ++displayedCount;
        }
    }

    if (displayedCount == 0) {
        if (buscando) {
            // O estado vazio normal convida a criar um item, o que não faz
            // sentido como resposta a uma busca sem resultado.
            auto* vazio = new QLabel(tr("Nada encontrado em %1.")
                                     .arg(m_model->findDrawer(m_currentKey)
                                          ? m_model->findDrawer(m_currentKey)->title
                                          : tr("nesta gaveta")), this);
            vazio->setAlignment(Qt::AlignCenter);
            vazio->setWordWrap(true);
            vazio->setStyleSheet(QStringLiteral(
                "color: %1; font-family: 'Lora','Crimson Text',serif;"
                "font-size: 13px; font-style: italic; padding: 18px 8px;")
                .arg(Theme::textMuted()));
            m_listLayout->insertWidget(row++, vazio);
        } else {
            m_listLayout->insertWidget(row++, makeEmptyState());
        }
    }

    // Hint de vínculos no rodapé (só em gavetas de personagem)
    if (currentDrawerIsCharacter() && displayedCount > 0 && gridView) {
        m_bondHintLabel = new QLabel(this);
        m_bondHintLabel->setText(tr("Clique e arraste no nome dos personagens pra criar vínculos entre eles."));
        m_bondHintLabel->setAlignment(Qt::AlignCenter);
        m_bondHintLabel->setWordWrap(true);
        m_bondHintLabel->setStyleSheet(QStringLiteral(
            "color: %1; font-family: 'Lora','Crimson Text',serif; font-size: 11px; "
            "font-style: italic; padding: 14px 8px 4px 8px;").arg(Theme::textMuted()));
        m_listLayout->insertWidget(row++, m_bondHintLabel);
    }

    // Após o rebuild, agenda recompute de posições e atualiza overlay de bonds.
    // Modo S (3 colunas) não renderiza vínculos — o corredor central fica sobre
    // a coluna do meio e o roteamento do BondsLayer atropela os cards.
    QMetaObject::invokeMethod(this, [this]() {
        recomputeCardPositions();
        if (m_bondsLayer && m_model) {
            const bool showBonds = (kCardSizes[m_cardSizeIdx].cols < 3);
            m_bondsLayer->setBonds(showBonds
                ? m_model->characterBondsForDrawer(m_currentKey)
                : QList<CharacterBond>{});
        }
        positionBondsLayer();
    }, Qt::QueuedConnection);
}

QWidget* DrawerListPanel::makeElementCard(const QString& itemId, const QString& title, const QString& role, const QString& elementId)
{
    const CardSizeParams& csz = kCardSizes[m_cardSizeIdx];

    QString imageDataUrl;
    if (m_elementsStore && !elementId.isEmpty()) {
        if (const Element* e = m_elementsStore->findElement(elementId)) {
            imageDataUrl = e->image;
        }
    }

    // Cor de grupo (markerId → group color)
    QString groupColor;
    if (const DrawerItem* itemForGroup = m_model->findDrawerItem(itemId)) {
        if (!itemForGroup->markerId.isEmpty()) {
            if (const Group* g = m_model->findGroup(itemForGroup->markerId))
                groupColor = g->color;
        }
    }

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("elemCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    card->setCursor(Qt::PointingHandCursor);
    card->setContextMenuPolicy(Qt::CustomContextMenu);
    card->setFixedSize(csz.cardW, csz.cardH);
    {
        const QString normalBorder  = !groupColor.isEmpty() ? groupColor : Theme::subtleBorder();
        const QString hoverBorder   = !groupColor.isEmpty() ? groupColor : Theme::borderStrong();
        const QString borderWidth   = !groupColor.isEmpty() ? QStringLiteral("2px") : QStringLiteral("1px");
        card->setStyleSheet(Theme::qss(QStringLiteral(R"(
            QFrame#elemCard {
                background: %1;
                border: %5 solid %2;
                border-radius: @radius-panel;
            }
            QFrame#elemCard:hover {
                background: %3;
                border-color: %4;
            }
        )")).arg(Theme::pressedOverlay(), normalBorder,
                Theme::hoverOverlay(), hoverBorder, borderWidth));
    }

    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(4);

    auto* photo = new QLabel(card);
    photo->setFixedSize(csz.cardPhoto, csz.cardPhoto);
    photo->setAlignment(Qt::AlignCenter);
    photo->setStyleSheet(Theme::qss(QStringLiteral(
        "background: %1; border-radius: @radius-panel; color: %2; font-size: 9px;")
        .arg(Theme::inputBackground(), Theme::textMuted())));
    QPixmap pm = pixFromDataUrl(imageDataUrl);
    if (!pm.isNull()) {
        photo->setPixmap(photoRounded(pm, csz.cardPhoto, 6));
    } else {
        photo->setText(tr("sem foto"));
    }
    // Foto vira handle de drag: instala event filter para interceptar press/move.
    photo->setCursor(Qt::OpenHandCursor);
    photo->setProperty("itemId", itemId);
    photo->setProperty("isItemPhoto", true);
    photo->installEventFilter(this);
    lay->addWidget(photo, 0, Qt::AlignHCenter);

    // Uma linha só, com reticências: o cartão tem altura fixa, e o nome que
    // quebrava em duas espremia o layout e subia por cima da foto ("Langdon/
    // River II Lloyd", relato da Marley). O nome inteiro fica no tooltip.
    const QString fullName = title.isEmpty() ? tr("(sem nome)") : title;
    const int textW = csz.cardW - 16;
    QFont nameFont = font();
    nameFont.setPixelSize(12);
    nameFont.setWeight(QFont::Bold);
    auto* nameLbl = new QLabel(QFontMetrics(nameFont).elidedText(fullName, Qt::ElideRight, textW), card);
    nameLbl->setFont(nameFont);
    nameLbl->setStyleSheet(QStringLiteral(
        "color: %1; font-size: 12px; font-weight: 700;").arg(Theme::textBright()));
    nameLbl->setAlignment(Qt::AlignHCenter);
    if (nameLbl->text() != fullName) nameLbl->setToolTip(fullName);
    lay->addWidget(nameLbl);

    // Botão discreto de criar vínculo — overlay no canto sup direito do card,
    // só visível ao hover. Vira o handle de drag (substituindo o nome).
    if (currentDrawerIsCharacter()) {
        constexpr int kBtnSize = 18;
        auto* bondBtn = new QToolButton(card);
        bondBtn->setObjectName(QStringLiteral("bondCreateBtn"));
        bondBtn->setFixedSize(kBtnSize, kBtnSize);
        bondBtn->move(csz.cardW - kBtnSize - 4, 4);
        bondBtn->setCursor(Qt::OpenHandCursor);
        bondBtn->setAutoRaise(true);
        bondBtn->setVisible(false);
        bondBtn->setToolTip(tr("Arrastar para criar vínculo"));
        bondBtn->setStyleSheet(Theme::qss(QStringLiteral(
            "QToolButton { background: transparent; border: none; border-radius: @radius-control; }"
            "QToolButton:hover { background: %1; }").arg(Theme::hoverOverlay())));
        {
            const QIcon ic = IconUtils::loadToolbarIcon(
                QStringLiteral(":/icons/create-bond.svg"),
                QColor(Theme::textMuted()), QColor(Theme::textPrimary()),
                QColor(Theme::textBright()), QSize(14, 14));
            if (!ic.isNull()) {
                bondBtn->setIcon(ic);
                bondBtn->setIconSize(QSize(14, 14));
            }
        }
        bondBtn->setProperty("isBondDragHandle", true);
        bondBtn->setProperty("itemId", itemId);
        bondBtn->installEventFilter(this);
        // WA_Hover no card → eventFilter recebe HoverEnter/HoverLeave para show/hide
        card->setAttribute(Qt::WA_Hover);
    }

    if (!role.isEmpty()) {
        QFont roleFont = font();
        roleFont.setPixelSize(9);
        roleFont.setWeight(QFont::ExtraBold);
        roleFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
        const QString roleText = RoleTiers::roleDisplayName(role).toUpper();
        auto* roleLbl = new QLabel(QFontMetrics(roleFont).elidedText(roleText, Qt::ElideRight, textW), card);
        roleLbl->setFont(roleFont);
        roleLbl->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 9px; font-weight: 800; letter-spacing: 0.8px;").arg(roleColor(role)));
        roleLbl->setAlignment(Qt::AlignHCenter);
        lay->addWidget(roleLbl);
    }

    lay->addStretch();

    // Aparições: tirinha no pé do card (fora do layout, que já está justo).
    if (m_toolAppears) {
        if (const DrawerItem* di = m_model->findDrawerItem(itemId)) {
            const QList<bool> ap = appearsFor(*di);
            if (!ap.isEmpty()) {
                auto* strip = new QLabel(card);
                const int sw = csz.cardW - 20;
                const qreal dpr = devicePixelRatioF();
                QPixmap pm(QSize(sw, 5) * dpr);
                pm.setDevicePixelRatio(dpr);
                pm.fill(Qt::transparent);
                QPainter sp(&pm);
                sp.setRenderHint(QPainter::Antialiasing);
                const qreal w = (sw - (ap.size() - 1) * 1.5) / ap.size();
                for (int i = 0; i < ap.size(); ++i) {
                    QColor c = ap.at(i) ? QColor(currentDrawerColor()) : Theme::toColor(Theme::textPrimary());
                    if (!ap.at(i)) c.setAlphaF(0.14);
                    sp.setPen(Qt::NoPen);
                    sp.setBrush(c);
                    sp.drawRoundedRect(QRectF(i * (w + 1.5), 0, w, 4), 1, 1);
                }
                sp.end();
                strip->setPixmap(pm);
                strip->setFixedSize(sw, 5);
                strip->move(10, csz.cardH - 9);
                strip->setToolTip(appearsMeta(ap));
            }
        }
    }

    const QString drawerKey = m_currentKey;
    card->setProperty("hoverItemId", itemId);
    card->installEventFilter(this);
    connect(card, &QWidget::customContextMenuRequested, this, [this, card, itemId](const QPoint& pos) {
        showItemContextMenu(itemId, card->mapToGlobal(pos));
    });
    card->setProperty("itemId", itemId);
    card->setProperty("drawerKey", drawerKey);

    installDropTargetOnCard(card, itemId);

    m_cardByItemId.insert(itemId, card);

    return card;
}

QWidget* DrawerListPanel::makeRow(const QString& label, bool isFolder, const QString& id, const QString& role) {
    // Cor de grupo para indicador visual (só itens, não pastas)
    QString groupColor;
    if (!isFolder && m_model) {
        if (const DrawerItem* it = m_model->findDrawerItem(id)) {
            if (!it->markerId.isEmpty()) {
                if (const Group* g = m_model->findGroup(it->markerId))
                    groupColor = g->color;
            }
        }
    }

    // Wrapper para poder adicionar o indicador de grupo à esquerda
    auto* wrap = new QWidget(this);
    wrap->setContextMenuPolicy(Qt::CustomContextMenu);
    auto* wrapLay = new QHBoxLayout(wrap);
    wrapLay->setContentsMargins(0, 0, 0, 0);
    wrapLay->setSpacing(0);

    if (!groupColor.isEmpty()) {
        auto* dot = new QFrame(wrap);
        dot->setFixedSize(4, 22);
        dot->setStyleSheet(Theme::qss(QStringLiteral(
            "background: %1; border-radius: @radius-control; margin: 4px 4px 4px 0;").arg(groupColor)));
        wrapLay->addWidget(dot, 0, Qt::AlignVCenter);
    }

    auto* btn = new QToolButton(wrap);
    // Folder usa ícone "▸", item usa marcador discreto. Role aparece à direita em cinza.
    const QString glyph = isFolder ? QStringLiteral("▸") : QStringLiteral("·");
    QString text = QStringLiteral("%1  %2").arg(glyph, label);
    if (!isFolder && !role.isEmpty()) {
        text += QStringLiteral("   —  %1").arg(RoleTiers::roleDisplayName(role).toUpper());
    }
    btn->setText(text);
    btn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setMinimumHeight(30);
    btn->setContextMenuPolicy(Qt::CustomContextMenu);
    btn->setStyleSheet(Theme::qss(QStringLiteral(R"(
        QToolButton {
            background: transparent;
            color: %1;
            border: 1px solid transparent;
            border-radius: @radius-control;
            padding: 4px 10px;
            text-align: left;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 13px;
        }
        QToolButton:hover {
            background: %2;
            color: %3;
            border-color: %4;
        }
    )")).arg(Theme::textPrimary(), Theme::hoverOverlay(), Theme::textBright(), Theme::subtleBorder()));
    btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    wrapLay->addWidget(btn);
    if (!isFolder) {
        btn->setProperty("hoverItemId", id);
        btn->installEventFilter(this);
        // Aparições: tirinha à direita da linha.
        if (m_toolAppears) {
            if (const DrawerItem* di = m_model->findDrawerItem(id)) {
                const QList<bool> ap = appearsFor(*di);
                if (!ap.isEmpty()) {
                    auto* strip = new QLabel(wrap);
                    const qreal dpr = devicePixelRatioF();
                    QPixmap pm(QSize(64, 8) * dpr);
                    pm.setDevicePixelRatio(dpr);
                    pm.fill(Qt::transparent);
                    QPainter sp(&pm);
                    sp.setRenderHint(QPainter::Antialiasing);
                    const qreal w = (64.0 - (ap.size() - 1)) / ap.size();
                    for (int i = 0; i < ap.size(); ++i) {
                        QColor c = ap.at(i) ? QColor(currentDrawerColor()) : Theme::toColor(Theme::textPrimary());
                        if (!ap.at(i)) c.setAlphaF(0.14);
                        sp.setPen(Qt::NoPen);
                        sp.setBrush(c);
                        sp.drawRoundedRect(QRectF(i * (w + 1), 1, w, 6), 1, 1);
                    }
                    sp.end();
                    strip->setPixmap(pm);
                    strip->setFixedSize(64, 8);
                    strip->setToolTip(appearsMeta(ap));
                    wrapLay->addWidget(strip, 0, Qt::AlignVCenter);
                }
            }
        }
    }

    const QString drawerKey = m_currentKey;
    connect(btn, &QToolButton::clicked, this, [this, isFolder, id, drawerKey]() {
        if (isFolder) enterFolder(id);
        else emit itemActivated(drawerKey, id);
    });
    connect(btn, &QToolButton::customContextMenuRequested, this, [this, btn, isFolder, id](const QPoint& pos) {
        if (isFolder) showFolderContextMenu(id, btn->mapToGlobal(pos));
        else showItemContextMenu(id, btn->mapToGlobal(pos));
    });
    connect(wrap, &QWidget::customContextMenuRequested, this, [this, wrap, isFolder, id](const QPoint& pos) {
        if (isFolder) showFolderContextMenu(id, wrap->mapToGlobal(pos));
        else showItemContextMenu(id, wrap->mapToGlobal(pos));
    });
    return wrap;
}

bool DrawerListPanel::eventFilter(QObject* watched, QEvent* event)
{
    auto* w = qobject_cast<QWidget*>(watched);

    // Ficha no hover (cards e linhas de item).
    if (w) {
        const QVariant hid = w->property("hoverItemId");
        if (hid.isValid()) {
            if (event->type() == QEvent::Enter)
                armHover(hid.toString(), QRect(w->mapToGlobal(QPoint(0, 0)), w->size()));
            else if (event->type() == QEvent::Leave || event->type() == QEvent::MouseButtonPress)
                disarmHover();
        }
        if (w->property("disarmOnLeave").toBool() && event->type() == QEvent::Leave) disarmHover();
    }

    // ---- listHost OU rowWrap: hover/click em bonds (overlay é click-through) ----
    const bool isBondHitSurface = w && (w == m_listHost
        || (w->property("isBondRow").toBool()));
    if (isBondHitSurface) {
        if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            updateBondHover(me->globalPosition().toPoint());
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                const QPoint global = me->globalPosition().toPoint();
                if (m_bondsLayer && m_model) {
                    const QPointF local = mapToListHost(global);
                    const QString bondId = m_bondsLayer->hitTestBond(local);
                    if (!bondId.isEmpty()) {
                        emit bondViewRequested(m_currentKey, bondId, global);
                        return true;
                    }
                }
            }
        } else if (event->type() == QEvent::Resize && w == m_listHost) {
            // Quando o listHost muda (scroll content cresce ou painel resize),
            // re-alinha a overlay e recompute as posições.
            QMetaObject::invokeMethod(this, [this]() {
                recomputeCardPositions();
                positionBondsLayer();
            }, Qt::QueuedConnection);
        }
    }

    // ---- Name label: drag-to-create bond (gaveta de personagem) ----
    if (w && w->property("isBondDragHandle").toBool()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_bondDragSource = w->property("itemId").toString();
                m_bondDragStartGlobal = me->globalPosition().toPoint();
                m_bondDragActive = false;
                w->setCursor(Qt::ClosedHandCursor);
                // Grab para receber todos os MouseMove/Release mesmo fora do label.
                m_bondDragWidget = w;
                w->grabMouse();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (!m_bondDragSource.isEmpty() && (me->buttons() & Qt::LeftButton)) {
                const QPoint global = me->globalPosition().toPoint();
                if (!m_bondDragActive) {
                    const int d = (global - m_bondDragStartGlobal).manhattanLength();
                    if (d >= QApplication::startDragDistance()) {
                        startBondDrag(m_bondDragSource);
                    }
                }
                if (m_bondDragActive) {
                    updateBondDragPreview(global);
                    return true;
                }
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                // Libera o grab antes de qualquer ação.
                if (m_bondDragWidget) {
                    m_bondDragWidget->releaseMouse();
                    m_bondDragWidget = nullptr;
                }
                w->setCursor(Qt::OpenHandCursor);
                if (m_bondDragActive) {
                    finishBondDrag(me->globalPosition().toPoint());
                    return true;
                }
                if (!m_bondDragSource.isEmpty()) {
                    // Clique curto: abre o item como doc.
                    const QString itemId = m_bondDragSource;
                    m_bondDragSource.clear();
                    emit itemActivated(m_currentKey, itemId);
                    return true;
                }
            }
        }
    }

    // ---- Resize handle (borda direita / largura) ----
    if (w && w == m_resizeHandle) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_resizing = true;
                m_resizeStartGlobalX = me->globalPosition().toPoint().x();
                m_resizeStartWidth = width();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            if (m_resizing) {
                auto* me = static_cast<QMouseEvent*>(event);
                const int dx = me->globalPosition().toPoint().x() - m_resizeStartGlobalX;
                int newW = m_resizeStartWidth + dx;
                newW = qBound(kMinPanelWidth, newW, kMaxPanelWidth);
                if (newW != width()) {
                    resize(newW, height());
                    emit panelWidthChanged();
                }
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            if (m_resizing) {
                m_resizing = false;
                saveStoredWidth();
                return true;
            }
        }
    }

    // ---- Resize handle (borda inferior / altura) ----
    if (w && w == m_resizeHandleBottom) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_resizingV = true;
                m_resizeStartGlobalY = me->globalPosition().toPoint().y();
                m_resizeStartHeight = height();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            if (m_resizingV) {
                auto* me = static_cast<QMouseEvent*>(event);
                const int dy = me->globalPosition().toPoint().y() - m_resizeStartGlobalY;
                int newH = m_resizeStartHeight + dy;
                // Limite máximo: até onde o parent permite (- margem 10*2)
                int maxH = QWIDGETSIZE_MAX;
                if (parentWidget()) maxH = parentWidget()->height() - 20;
                newH = qBound(kMinPanelHeight, newH, maxH);
                if (newH != height()) {
                    m_heightUserSet = true;
                    m_desiredHeight = newH;
                    resize(width(), newH);
                    emit panelHeightChanged();
                }
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            if (m_resizingV) {
                m_resizingV = false;
                saveStoredHeight();
                return true;
            }
        }
    }

    // ---- Foto do card vira handle de drag ----
    if (w && w->property("isItemPhoto").toBool()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                m_dragStartPos = me->pos();
                m_pressedItemId = w->property("itemId").toString();
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            if ((me->buttons() & Qt::LeftButton) && !m_pressedItemId.isEmpty()) {
                if ((me->pos() - m_dragStartPos).manhattanLength() >= QApplication::startDragDistance()) {
                    const QString itemId = m_pressedItemId;
                    m_pressedItemId.clear();
                    startItemDrag(w, itemId);
                    return true;
                }
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            // Click curto na foto = abrir o item (mesmo comportamento do card).
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton && !m_pressedItemId.isEmpty()) {
                const QString itemId = m_pressedItemId;
                m_pressedItemId.clear();
                emit itemActivated(m_currentKey, itemId);
                return true;
            }
            m_pressedItemId.clear();
        }
    }

    // ---- Hover no card: mostra/oculta o botão de criar vínculo ----
    if (w && w->objectName() == QStringLiteral("elemCard")) {
        if (event->type() == QEvent::HoverEnter) {
            if (auto* btn = w->findChild<QToolButton*>(QStringLiteral("bondCreateBtn")))
                btn->setVisible(true);
        } else if (event->type() == QEvent::HoverLeave) {
            if (auto* btn = w->findChild<QToolButton*>(QStringLiteral("bondCreateBtn")))
                btn->setVisible(false);
        }
    }

    // ---- Click no card abre o item ----
    if (event->type() == QEvent::MouseButtonRelease) {
        if (w && w->objectName() == QStringLiteral("elemCard")) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                const QString itemId = w->property("itemId").toString();
                const QString drawerKey = w->property("drawerKey").toString();
                if (!itemId.isEmpty()) emit itemActivated(drawerKey, itemId);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

QWidget* DrawerListPanel::makeEmptyState() {
    auto* lbl = new QLabel(tr("Vazio. Use o botão acima pra criar."), this);
    lbl->setAlignment(Qt::AlignCenter);
    lbl->setStyleSheet(QStringLiteral(
        "color: %1; font-style: italic; padding: 20px 12px;")
        .arg(Theme::textMuted()));
    lbl->setWordWrap(true);
    return lbl;
}

QString DrawerListPanel::folderTitle(const QString& folderId) const {
    if (!m_model || folderId.isEmpty()) return QString();
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return QString();
    for (const auto& f : drawer->folders) {
        if (f.id == folderId) return f.title;
    }
    return QString();
}

QStringList DrawerListPanel::ancestorFolderIds(const QString& folderId) const {
    QStringList chain;
    if (!m_model || folderId.isEmpty()) return chain;
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return chain;

    QString cursor = folderId;
    int safety = 0;
    while (!cursor.isEmpty() && safety++ < 64) {
        chain << cursor;
        bool found = false;
        for (const auto& f : drawer->folders) {
            if (f.id == cursor) { cursor = f.parentId; found = true; break; }
        }
        if (!found) break;
    }
    return chain;
}

void DrawerListPanel::showNewGroupDialog(const QString& assignItemId) {
    if (!m_model) return;

    static const QList<QColor> kDefaultColors = {
        QColor(QStringLiteral("#E57373")), QColor(QStringLiteral("#FFB74D")), QColor(QStringLiteral("#FFF176")),
        QColor(QStringLiteral("#81C784")), QColor(QStringLiteral("#4FC3F7")), QColor(QStringLiteral("#CE93D8")),
        QColor(QStringLiteral("#F06292")), QColor(QStringLiteral("#80CBC4")), QColor(QStringLiteral("#A1887F")),
    };

    bool ok = false;
    QColor color = kDefaultColors.first();
    const QString name = Sheets::askTextWithColor(this, tr("Novo grupo"), tr("Nome do grupo"),
                                                  kDefaultColors, &color, &ok, tr("Criar")).trimmed();
    if (!ok || name.isEmpty()) return;
    // o cartão pode ter sumido enquanto a folha estava aberta
    if (!assignItemId.isEmpty() && !m_model->findDrawerItem(assignItemId)) return;
    const QString id = m_model->addGroup(name, color.name().toUpper());
    if (!assignItemId.isEmpty())
        m_model->setDrawerItemGroup(assignItemId, id);
}

void DrawerListPanel::showItemContextMenu(const QString& itemId, const QPoint& globalPos) {
    if (!m_model) return;
    disarmHover();
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return;
    const DrawerItem* item = m_model->findDrawerItem(itemId);
    if (!item) return;

    const QString drawerKey = m_currentKey;
    const bool hasElement = !item->elementType.isEmpty();

    QMenu menu(this);
    menu.setStyleSheet(Theme::qss(QStringLiteral(R"(
        QMenu {
            background: %1;
            color: %2;
            border: 1px solid %3;
            border-radius: @radius-panel;
            padding: 4px;
        }
        QMenu::item { padding: 6px 16px; border-radius: @radius-item; }
        QMenu::item:selected { background: %4; color: %5; }
        QMenu::item:disabled { color: %6; }
        QMenu::separator { height: 1px; background: %3; margin: 4px 6px; }
    )")).arg(Theme::panelBackground(), Theme::textPrimary(), Theme::panelBorder(),
           Theme::hoverOverlay(), Theme::textBright(), Theme::textMuted()));

    auto* editAct = menu.addAction(tr("Editar metadados…"));
    connect(editAct, &QAction::triggered, this, [this, drawerKey, itemId]() {
        emit editItemRequested(drawerKey, itemId);
    });

    if (hasElement) {
        auto* removeElemAct = menu.addAction(tr("Remover elemento"));
        connect(removeElemAct, &QAction::triggered, this, [this, drawerKey, itemId]() {
            emit removeElementRequested(drawerKey, itemId);
        });
    } else {
        auto* addElemAct = menu.addAction(tr("Adicionar elemento…"));
        connect(addElemAct, &QAction::triggered, this, [this, drawerKey, itemId]() {
            emit addElementRequested(drawerKey, itemId);
        });
    }

    if (item->elementType == QStringLiteral("character") && AiGate::enabled()) {   // IA só com chave
        auto* genImgAct = menu.addAction(tr("Gerar imagem do personagem…"));
        connect(genImgAct, &QAction::triggered, this, [this, drawerKey, itemId]() {
            emit generateCharacterImageRequested(drawerKey, itemId);
        });
    }

    // ---- Grupos ----
    QMenu* groupMenu = menu.addMenu(tr("Adicionar ao grupo"));
    {
        const QString curGroupId = item->markerId;
        bool hasGroups = false;
        // em ordem de árvore, com recuo (grupo dentro de grupo)
        for (const auto& [gp, depth] : m_model->groupTree()) {
            const Group& g = *gp;
            hasGroups = true;
            auto* ga = groupMenu->addAction(QString(std::min(depth, 6) * 3, QLatin1Char(' ')) + g.title);
            ga->setCheckable(true);
            ga->setChecked(g.id == curGroupId);
            // o selo do grupo (Lugar cheio, Social em contorno)
            QPixmap dot(12, 12);
            dot.fill(Qt::transparent);
            QPainter p(&dot);
            GroupBadge::draw(p, QPointF(6, 6), 5.5, QColor(g.color), g.social());
            p.end();
            ga->setIcon(QIcon(dot));
            const QString gid = g.id;
            const bool alreadyIn = (gid == curGroupId);
            connect(ga, &QAction::triggered, this, [this, itemId, gid, alreadyIn]() {
                m_model->setDrawerItemGroup(itemId, alreadyIn ? QString() : gid);
            });
        }
        if (hasGroups) groupMenu->addSeparator();
        auto* newGroupAct = groupMenu->addAction(tr("Novo grupo..."));
        connect(newGroupAct, &QAction::triggered, this, [this, itemId]() {
            showNewGroupDialog(itemId);
        });
        if (!curGroupId.isEmpty()) {
            auto* removeGroupAct = groupMenu->addAction(tr("Remover do grupo"));
            connect(removeGroupAct, &QAction::triggered, this, [this, itemId]() {
                m_model->setDrawerItemGroup(itemId, QString());
            });
        }
    }

    auto* refMenuAct = menu.addAction(tr("Abrir no Menu de Referência"));
    connect(refMenuAct, &QAction::triggered, this, [this, drawerKey, itemId]() {
        emit openInRefMenuRequested(drawerKey, itemId);
    });
    // Vínculo por menu: o caminho que funciona em qualquer estilo.
    if (currentDrawerIsCharacter()) addBondMenu(&menu, itemId);
    if (currentDrawerIsElement()) addCompareMenu(&menu, itemId);

    menu.addSeparator();

    QMenu* moveMenu = menu.addMenu(tr("Mover para"));

    // ---- Dentro desta gaveta ----
    auto* hereLabel = moveMenu->addSection(drawer->title.isEmpty() ? tr("Esta gaveta") : drawer->title);
    Q_UNUSED(hereLabel);
    auto* rootAction = moveMenu->addAction(tr("Raiz da gaveta"));
    connect(rootAction, &QAction::triggered, this, [this, itemId]() {
        m_model->moveDrawerItem(m_currentKey, itemId, QString());
    });
    for (const auto& f : drawer->folders) {
        const QString fid = f.id;
        auto* a = moveMenu->addAction(QStringLiteral("📁 %1").arg(f.title));
        connect(a, &QAction::triggered, this, [this, itemId, fid]() {
            m_model->moveDrawerItem(m_currentKey, itemId, fid);
        });
    }

    // ---- Outras gavetas ----
    const QString srcKey = m_currentKey;
    bool firstOther = true;
    for (const auto& other : m_model->drawers()) {
        if (other.key == srcKey) continue;
        if (firstOther) {
            moveMenu->addSection(tr("Outras gavetas"));
            firstOther = false;
        }
        const QString destKey = other.key;
        const QString destTitle = other.title.isEmpty() ? tr("(sem nome)") : other.title;
        if (other.folders.isEmpty()) {
            auto* a = moveMenu->addAction(destTitle);
            connect(a, &QAction::triggered, this, [this, srcKey, itemId, destKey]() {
                m_model->moveDrawerItemToDrawer(srcKey, itemId, destKey, QString());
            });
        } else {
            QMenu* sub = moveMenu->addMenu(destTitle);
            auto* rootA = sub->addAction(tr("Raiz da gaveta"));
            connect(rootA, &QAction::triggered, this, [this, srcKey, itemId, destKey]() {
                m_model->moveDrawerItemToDrawer(srcKey, itemId, destKey, QString());
            });
            for (const auto& f : other.folders) {
                const QString fid = f.id;
                auto* a = sub->addAction(QStringLiteral("📁 %1").arg(f.title));
                connect(a, &QAction::triggered, this, [this, srcKey, itemId, destKey, fid]() {
                    m_model->moveDrawerItemToDrawer(srcKey, itemId, destKey, fid);
                });
            }
        }
    }

    menu.addSeparator();

    auto* deleteAct = menu.addAction(tr("Mandar pra lixeira"));
    connect(deleteAct, &QAction::triggered, this, [this, drawerKey, itemId]() {
        emit deleteItemRequested(drawerKey, itemId);
    });

    PanelMotion::animateMenu(&menu);
    menu.exec(globalPos);
}

void DrawerListPanel::showFolderContextMenu(const QString& folderId, const QPoint& globalPos) {
    if (!m_model) return;
    const Drawer* drawer = m_model->findDrawer(m_currentKey);
    if (!drawer) return;

    QMenu menu(this);
    menu.setStyleSheet(Theme::qss(QStringLiteral(R"(
        QMenu {
            background: %1;
            color: %2;
            border: 1px solid %3;
            border-radius: @radius-panel;
            padding: 4px;
        }
        QMenu::item { padding: 6px 16px; border-radius: @radius-item; }
        QMenu::item:selected { background: %4; color: %5; }
    )")).arg(Theme::panelBackground(), Theme::textPrimary(), Theme::panelBorder(),
           Theme::hoverOverlay(), Theme::textBright()));

    QString currentTitle;
    for (const auto& f : drawer->folders) if (f.id == folderId) { currentTitle = f.title; break; }
    connect(menu.addAction(tr("Renomear pasta")), &QAction::triggered, this, [this, folderId, currentTitle]() {
        bool ok = false;
        const QString title = Sheets::askText(this, tr("Renomear pasta"), tr("Nome da pasta"),
            currentTitle, &ok, tr("Renomear")).trimmed();
        if (!ok || title.isEmpty() || !m_model) return;
        m_model->renameDrawerFolder(m_currentKey, folderId, title);
    });
    menu.addSeparator();

    QMenu* moveMenu = menu.addMenu(tr("Mover pasta para"));
    auto* rootAction = moveMenu->addAction(tr("Raiz da gaveta"));
    connect(rootAction, &QAction::triggered, this, [this, folderId]() {
        m_model->moveDrawerFolder(m_currentKey, folderId, QString());
    });

    QStringList disallowed;
    disallowed << folderId;
    QStringList queue; queue << folderId;
    while (!queue.isEmpty()) {
        const QString cur = queue.takeFirst();
        for (const auto& f : drawer->folders) {
            if (f.parentId == cur) {
                disallowed << f.id;
                queue << f.id;
            }
        }
    }

    bool addedSeparator = false;
    for (const auto& f : drawer->folders) {
        if (disallowed.contains(f.id)) continue;
        if (!addedSeparator) { moveMenu->addSeparator(); addedSeparator = true; }
        const QString fid = f.id;
        auto* a = moveMenu->addAction(f.title);
        connect(a, &QAction::triggered, this, [this, folderId, fid]() {
            m_model->moveDrawerFolder(m_currentKey, folderId, fid);
        });
    }
    PanelMotion::animateMenu(&menu);
    menu.exec(globalPos);
}

void DrawerListPanel::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (m_toast && m_toast->isVisible()) placeToast();
    if (m_resizeHandle) {
        m_resizeHandle->setGeometry(width() - kResizeHandleWidth, 0, kResizeHandleWidth, height());
        m_resizeHandle->raise();
    }
    if (m_resizeHandleBottom) {
        m_resizeHandleBottom->setGeometry(0, height() - kResizeHandleWidth,
                                          width() - kResizeHandleWidth, kResizeHandleWidth);
        m_resizeHandleBottom->raise();
    }
    // Os stretches do row se ajustam automaticamente — não precisa rebuild,
    // o QHBoxLayout redistribui o espaço extra entre/ao redor dos cards.
    // Bonds: recomputa após o layout assentar.
    QMetaObject::invokeMethod(this, [this]() {
        recomputeCardPositions();
        positionBondsLayer();
    }, Qt::QueuedConnection);
}

void DrawerListPanel::saveStoredWidth() {
    QSettings settings;
    settings.setValue(widthKeyFor(m_style), width());
}

int DrawerListPanel::loadStoredWidth() const {
    QSettings settings;
    return settings.value(QStringLiteral("ui/drawerListPanelWidth"), 0).toInt();
}

void DrawerListPanel::saveStoredHeight() {
    QSettings settings;
    // Salva a altura DESEJADA (não o height() atual, que pode ter sido encolhido
    // por show/hide reaplicando o sizeHint do layout interno).
    settings.setValue(QStringLiteral("ui/drawerListPanelHeight"),
                      m_desiredHeight > 0 ? m_desiredHeight : height());
}

int DrawerListPanel::loadStoredHeight() const {
    QSettings settings;
    return settings.value(QStringLiteral("ui/drawerListPanelHeight"), 0).toInt();
}

void DrawerListPanel::startItemDrag(QWidget* photoLabel, const QString& itemId) {
    if (!photoLabel || itemId.isEmpty()) return;
    QDrag* drag = new QDrag(photoLabel);
    auto* mime = new QMimeData();
    // Mime carrega "drawerKey|itemId" — drop targets sabem da origem.
    const QByteArray payload = (m_currentKey + QLatin1Char('|') + itemId).toUtf8();
    mime->setData(QLatin1String(kItemMime), payload);
    drag->setMimeData(mime);
    const QPixmap pm = photoLabel->grab();
    drag->setPixmap(pm);
    drag->setHotSpot(QPoint(pm.width() / 2, pm.height() / 2));
    drag->exec(Qt::MoveAction);
    clearItemDropIndicator();
}

void DrawerListPanel::clearItemDropIndicator() {
    if (m_dropIndicator) {
        m_dropIndicator->hide();
        m_dropIndicator->deleteLater();
        m_dropIndicator = nullptr;
    }
}

void DrawerListPanel::showItemDropIndicatorAt(QWidget* targetCard, bool before) {
    if (!targetCard) return;
    if (!m_dropIndicator) {
        // Indicador é uma linha fina filha do mesmo parent do card.
        m_dropIndicator = new QWidget(targetCard->parentWidget());
        m_dropIndicator->setFixedHeight(2);
        m_dropIndicator->setStyleSheet(Theme::qss(QStringLiteral(
            "background: %1; border-radius: @radius-item;").arg(Theme::accentDefault())));
        m_dropIndicator->setAttribute(Qt::WA_TransparentForMouseEvents);
    } else if (m_dropIndicator->parentWidget() != targetCard->parentWidget()) {
        m_dropIndicator->setParent(targetCard->parentWidget());
    }
    const int y = before ? targetCard->y() - 2 : targetCard->y() + targetCard->height();
    m_dropIndicator->setGeometry(targetCard->x(), y, targetCard->width(), 2);
    m_dropIndicator->raise();
    m_dropIndicator->show();
}

void DrawerListPanel::showFolderDropIndicatorAt(QWidget* target, bool before) {
    if (!target) return;
    const bool horizontal = target->parentWidget() == m_folderStrip;
    if (!horizontal) { showItemDropIndicatorAt(target, before); return; }
    if (!m_dropIndicator) {
        m_dropIndicator = new QWidget(target->parentWidget());
        m_dropIndicator->setStyleSheet(Theme::qss(QStringLiteral(
            "background: %1; border-radius: @radius-item;").arg(Theme::accentDefault())));
        m_dropIndicator->setAttribute(Qt::WA_TransparentForMouseEvents);
    } else if (m_dropIndicator->parentWidget() != target->parentWidget()) {
        m_dropIndicator->setParent(target->parentWidget());
    }
    m_dropIndicator->setMinimumHeight(0);
    m_dropIndicator->setMaximumHeight(QWIDGETSIZE_MAX);
    const int x = before ? target->x() - 3 : target->x() + target->width() + 1;
    m_dropIndicator->setGeometry(x, target->y() - 2, 2, target->height() + 4);
    m_dropIndicator->raise();
    m_dropIndicator->show();
}

void DrawerListPanel::installFolderDragSource(QWidget* w, const QString& folderId) {
    if (!w || folderId.isEmpty()) return;
    class FolderDragFilter : public QObject {
    public:
        FolderDragFilter(DrawerListPanel* panel, QWidget* w, QString folderId)
            : QObject(w), m_panel(panel), m_w(w), m_folderId(std::move(folderId)) {}
    protected:
        bool eventFilter(QObject* obj, QEvent* ev) override {
            if (obj != m_w) return false;
            if (ev->type() == QEvent::MouseButtonPress) {
                auto* me = static_cast<QMouseEvent*>(ev);
                if (me->button() == Qt::LeftButton) m_press = me->position().toPoint();
                else m_press = QPoint(-1, -1);
            } else if (ev->type() == QEvent::MouseMove && m_press.x() >= 0) {
                auto* me = static_cast<QMouseEvent*>(ev);
                if (!(me->buttons() & Qt::LeftButton)) { m_press = QPoint(-1, -1); return false; }
                if ((me->position().toPoint() - m_press).manhattanLength() < QApplication::startDragDistance())
                    return false;
                m_press = QPoint(-1, -1);
                // Solta o botão antes do arraste: senão o clique entraria na pasta.
                if (auto* ab = qobject_cast<QAbstractButton*>(m_w)) ab->setDown(false);
                auto* drag = new QDrag(m_w);
                auto* mime = new QMimeData();
                mime->setData(QLatin1String(kFolderMime),
                              (m_panel->m_currentKey + QLatin1Char('|') + m_folderId).toUtf8());
                drag->setMimeData(mime);
                const QPixmap pm = m_w->grab();
                drag->setPixmap(pm);
                drag->setHotSpot(me->position().toPoint());
                QPointer<DrawerListPanel> panel(m_panel);
                drag->exec(Qt::MoveAction);
                if (panel) panel->clearItemDropIndicator();
                return true;
            } else if (ev->type() == QEvent::MouseButtonRelease) {
                m_press = QPoint(-1, -1);
            }
            return false;
        }
    private:
        DrawerListPanel* m_panel;
        QWidget* m_w;
        QString m_folderId;
        QPoint m_press{-1, -1};
    };
    w->installEventFilter(new FolderDragFilter(this, w, folderId));
}

// Decompõe payload "drawerKey|itemId" do MIME.
static bool parseItemPayload(const QByteArray& payload, QString& drawerKey, QString& itemId) {
    const QString s = QString::fromUtf8(payload);
    const int sep = s.indexOf(QLatin1Char('|'));
    if (sep < 0) return false;
    drawerKey = s.left(sep);
    itemId = s.mid(sep + 1);
    return !drawerKey.isEmpty() && !itemId.isEmpty();
}

void DrawerListPanel::installDropTargetOnCard(QWidget* card, const QString& targetItemId) {
    card->setAcceptDrops(true);
    // Filtro de eventos pra responder a drag enter/move/leave/drop sem subclassar.
    class CardDropFilter : public QObject {
    public:
        CardDropFilter(DrawerListPanel* panel, QWidget* card, QString targetItemId)
            : QObject(card), m_panel(panel), m_card(card), m_targetItemId(std::move(targetItemId)) {}
    protected:
        bool eventFilter(QObject* obj, QEvent* ev) override {
            if (obj != m_card) return QObject::eventFilter(obj, ev);
            // Só aceita drag de item se sort = SortCreation (reorder)
            //   OU dst é card de outra pasta (mover entre pastas dentro da mesma gaveta).
            // Pra simplificar: aceitamos só reorder em SortCreation. Mover entre pastas
            // só funciona soltando no chip da pasta.
            if (ev->type() == QEvent::DragEnter) {
                auto* de = static_cast<QDragEnterEvent*>(ev);
                if (!de->mimeData()->hasFormat(QLatin1String(kItemMime))) return false;
                if (m_panel->m_sortMode != DrawerListPanel::SortCreation) return false;
                QString srcKey, srcId; parseItemPayload(de->mimeData()->data(QLatin1String(kItemMime)), srcKey, srcId);
                if (srcKey != m_panel->m_currentKey) return false; // só dentro da mesma gaveta
                if (srcId == m_targetItemId) return false;
                de->acceptProposedAction();
                return true;
            } else if (ev->type() == QEvent::DragMove) {
                auto* de = static_cast<QDragMoveEvent*>(ev);
                if (!de->mimeData()->hasFormat(QLatin1String(kItemMime))) return false;
                const bool before = de->position().y() < m_card->height() / 2;
                m_panel->showItemDropIndicatorAt(m_card, before);
                de->acceptProposedAction();
                return true;
            } else if (ev->type() == QEvent::DragLeave) {
                m_panel->clearItemDropIndicator();
                return true;
            } else if (ev->type() == QEvent::Drop) {
                auto* de = static_cast<QDropEvent*>(ev);
                if (!de->mimeData()->hasFormat(QLatin1String(kItemMime))) return false;
                QString srcKey, srcId; parseItemPayload(de->mimeData()->data(QLatin1String(kItemMime)), srcKey, srcId);
                m_panel->clearItemDropIndicator();
                if (srcKey != m_panel->m_currentKey || srcId == m_targetItemId || !m_panel->m_model) {
                    return false;
                }
                // Localiza índice do alvo no array geral da gaveta.
                const Drawer* d = m_panel->m_model->findDrawer(m_panel->m_currentKey);
                if (!d) return false;
                int targetIdx = -1;
                for (int i = 0; i < d->items.size(); ++i) {
                    if (d->items.at(i).id == m_targetItemId) { targetIdx = i; break; }
                }
                if (targetIdx < 0) return false;
                const bool before = de->position().y() < m_card->height() / 2;
                if (!before) targetIdx += 1;
                m_panel->m_model->reorderDrawerItem(m_panel->m_currentKey, srcId, targetIdx);
                de->acceptProposedAction();
                return true;
            }
            return false;
        }
    private:
        DrawerListPanel* m_panel;
        QWidget* m_card;
        QString m_targetItemId;
    };
    card->installEventFilter(new CardDropFilter(this, card, targetItemId));
}

void DrawerListPanel::recomputeCardPositions() {
    if (!m_listHost || !m_bondsLayer) return;
    QHash<QString, BondCardPos> positions;
    for (auto it = m_cardByItemId.cbegin(); it != m_cardByItemId.cend(); ++it) {
        QWidget* card = it.value();
        if (!card || !card->isVisible()) continue;
        // Mapeia geometria do card para coords do m_listHost.
        const QPoint topLeftLocal = card->mapTo(m_listHost, QPoint(0, 0));
        BondCardPos p;
        p.left = topLeftLocal.x();
        p.top = topLeftLocal.y();
        p.right = p.left + card->width();
        p.bottom = p.top + card->height();
        p.x = p.left + card->width() / 2.0;
        p.y = p.top + card->height() / 2.0;
        // anchor Y/X: usa o photoHalf real do tamanho atual
        const qreal ph = kCardSizes[m_cardSizeIdx].cardPhoto / 2.0;
        p.photoHalf = ph;
        p.ay = p.top + 8 + ph; // padding 8 + metade da foto
        positions.insert(it.key(), p);
    }
    m_bondsLayer->setCardPositions(positions);
    m_bondsLayer->setDrawerWidth(m_listHost->width());
}

void DrawerListPanel::positionBondsLayer() {
    if (!m_bondsLayer || !m_listHost) return;
    m_bondsLayer->setGeometry(0, 0, m_listHost->width(), m_listHost->height());
    m_bondsLayer->raise();
}

QPointF DrawerListPanel::mapToListHost(const QPoint& globalPos) const {
    if (!m_listHost) return QPointF();
    return QPointF(m_listHost->mapFromGlobal(globalPos));
}

void DrawerListPanel::updateBondHover(const QPoint& globalPos) {
    if (!m_bondsLayer) return;
    const QPointF local = mapToListHost(globalPos);
    const QString bondId = m_bondsLayer->hitTestBond(local);
    m_bondsLayer->setHoveredBond(bondId);
    if (m_listHost) {
        m_listHost->setCursor(bondId.isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
    }
}

void DrawerListPanel::dispatchBondClick(const QPoint& globalPos) {
    if (!m_bondsLayer || !m_model) return;
    const QPointF local = mapToListHost(globalPos);
    const QString bondId = m_bondsLayer->hitTestBond(local);
    if (!bondId.isEmpty()) emit bondViewRequested(m_currentKey, bondId, globalPos);
}

void DrawerListPanel::startBondDrag(const QString& fromItemId) {
    if (fromItemId.isEmpty()) return;
    m_bondDragActive = true;
    auto it = m_cardByItemId.find(fromItemId);
    if (it == m_cardByItemId.end() || !it.value()) return;
    QWidget* card = it.value();
    // Anchor inicial = centro da foto desse card.
    const QPoint topLeftLocal = card->mapTo(m_listHost, QPoint(0, 0));
    m_bondDragFromLocal = QPointF(topLeftLocal.x() + card->width() / 2.0,
                                  topLeftLocal.y() + 8 + 35);
    if (m_bondsLayer) {
        m_bondsLayer->setDragPreview(true, m_bondDragFromLocal, m_bondDragFromLocal);
    }
    // Grab mouse no name label fica via Qt::ClosedHandCursor; eventFilter cuida.
}

void DrawerListPanel::updateBondDragPreview(const QPoint& globalPos) {
    if (!m_bondsLayer || !m_bondDragActive) return;
    const QPointF local = mapToListHost(globalPos);
    m_bondsLayer->setDragPreview(true, m_bondDragFromLocal, local);
}

void DrawerListPanel::finishBondDrag(const QPoint& globalPos) {
    if (!m_bondDragActive) { m_bondDragSource.clear(); return; }
    m_bondDragActive = false;
    const QString fromId = m_bondDragSource;
    m_bondDragSource.clear();
    if (m_bondsLayer) m_bondsLayer->clearDragPreview();

    // Localiza o card de destino sob o ponteiro.
    QWidget* under = QApplication::widgetAt(globalPos);
    QWidget* card = under;
    QString toId;
    while (card) {
        if (card->objectName() == QStringLiteral("elemCard")) {
            toId = card->property("itemId").toString();
            break;
        }
        card = card->parentWidget();
    }
    if (toId.isEmpty() || toId == fromId) return;

    emit bondCreateRequested(m_currentKey, fromId, toId, globalPos);
}

void DrawerListPanel::cancelBondDrag() {
    if (m_bondDragWidget) {
        m_bondDragWidget->releaseMouse();
        m_bondDragWidget = nullptr;
    }
    m_bondDragActive = false;
    m_bondDragSource.clear();
    if (m_bondsLayer) m_bondsLayer->clearDragPreview();
}

void DrawerListPanel::refreshBonds() {
    if (!m_bondsLayer || !m_model) return;
    const bool showBonds = !m_currentKey.isEmpty() && (kCardSizes[m_cardSizeIdx].cols < 3);
    m_bondsLayer->setBonds(showBonds
        ? m_model->characterBondsForDrawer(m_currentKey)
        : QList<CharacterBond>{});
}

void DrawerListPanel::installDropTargetOnFolderChip(QWidget* chip, const QString& folderId) {
    chip->setAcceptDrops(true);
    class ChipDropFilter : public QObject {
    public:
        ChipDropFilter(DrawerListPanel* panel, QWidget* chip, QString folderId)
            : QObject(chip), m_panel(panel), m_chip(chip), m_folderId(std::move(folderId)) {}
    protected:
        bool eventFilter(QObject* obj, QEvent* ev) override {
            if (obj != m_chip) return QObject::eventFilter(obj, ev);
            // Pasta arrastada por cima de outra pasta: troca de lugar.
            if (m_folderId.isEmpty()) {
                // "Sem pasta" não é pasta: não entra na fila de reordenar.
            } else if (ev->type() == QEvent::DragEnter || ev->type() == QEvent::DragMove
                       || ev->type() == QEvent::Drop) {
                auto* de = static_cast<QDropEvent*>(ev);
                if (de->mimeData()->hasFormat(QLatin1String(kFolderMime))) {
                    QString srcKey, srcId;
                    parseItemPayload(de->mimeData()->data(QLatin1String(kFolderMime)), srcKey, srcId);
                    if (srcKey != m_panel->m_currentKey || srcId == m_folderId) {
                        de->ignore();
                        m_panel->clearItemDropIndicator();
                        return true;
                    }
                    const bool horizontal = m_chip->parentWidget() == m_panel->m_folderStrip;
                    const QPointF p = de->position();
                    const bool before = horizontal ? p.x() < m_chip->width() / 2.0
                                                   : p.y() < m_chip->height() / 2.0;
                    if (ev->type() == QEvent::Drop) {
                        m_panel->clearItemDropIndicator();
                        // Depois do arraste terminar: a lista é refeita e o
                        // chip que está sendo arrastado não pode sumir no meio.
                        QPointer<DrawerListPanel> panel(m_panel);
                        const QString key = m_panel->m_currentKey, target = m_folderId;
                        QTimer::singleShot(0, m_panel, [panel, key, srcId, target, before]() {
                            if (panel && panel->m_model)
                                panel->m_model->reorderDrawerFolder(key, srcId, target, before);
                        });
                    } else {
                        m_panel->showFolderDropIndicatorAt(m_chip, before);
                    }
                    de->acceptProposedAction();
                    return true;
                }
            } else if (ev->type() == QEvent::DragLeave) {
                m_panel->clearItemDropIndicator();
            }
            if (ev->type() == QEvent::DragEnter) {
                auto* de = static_cast<QDragEnterEvent*>(ev);
                if (!de->mimeData()->hasFormat(QLatin1String(kItemMime))) return false;
                QString srcKey, srcId; parseItemPayload(de->mimeData()->data(QLatin1String(kItemMime)), srcKey, srcId);
                if (srcKey != m_panel->m_currentKey) return false;
                de->acceptProposedAction();
                m_chip->setProperty("dropHover", true);
                m_chip->setStyleSheet(m_chip->styleSheet() + QStringLiteral(
                    "QPushButton { background: %1; border-color: %2; }")
                    .arg(Theme::hoverStrong(), Theme::focusBorder()));
                return true;
            } else if (ev->type() == QEvent::DragMove) {
                auto* de = static_cast<QDragMoveEvent*>(ev);
                if (!de->mimeData()->hasFormat(QLatin1String(kItemMime))) return false;
                de->acceptProposedAction();
                return true;
            } else if (ev->type() == QEvent::DragLeave) {
                if (m_chip->property("dropHover").toBool()) {
                    m_chip->setProperty("dropHover", false);
                    m_chip->style()->unpolish(m_chip);
                    m_chip->style()->polish(m_chip);
                }
                return true;
            } else if (ev->type() == QEvent::Drop) {
                auto* de = static_cast<QDropEvent*>(ev);
                if (!de->mimeData()->hasFormat(QLatin1String(kItemMime))) return false;
                QString srcKey, srcId; parseItemPayload(de->mimeData()->data(QLatin1String(kItemMime)), srcKey, srcId);
                if (srcKey != m_panel->m_currentKey || !m_panel->m_model) return false;
                m_panel->m_model->moveDrawerItem(m_panel->m_currentKey, srcId, m_folderId);
                de->acceptProposedAction();
                return true;
            }
            return false;
        }
    private:
        DrawerListPanel* m_panel;
        QWidget* m_chip;
        QString m_folderId;
    };
    chip->installEventFilter(new ChipDropFilter(this, chip, folderId));
}
