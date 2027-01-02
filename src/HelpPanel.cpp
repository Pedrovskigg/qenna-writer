#include <QApplication>
#include "HelpPanel.h"
#include "A11y.h"
#include "AnchorUtils.h"
#include "IconUtils.h"

#include "Theme.h"

#include <QAbstractTextDocumentLayout>
#include <QCoreApplication>
#include <QDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QImageReader>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QScreen>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextObjectInterface>
#include <QUrl>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSet>
#include <QSettings>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QToolButton>

namespace {

// Substitui o QTextImageHandler padrão do Qt para ativar SmoothPixmapTransform
// antes de desenhar cada imagem — sem isso, o QTextBrowser escala os prints
// (vários deliberadamente exibidos acima da resolução nativa) com interpolação
// de baixa qualidade, ficando serrilhado. Mesmo fix já usado em SpellEditor.cpp.
class SmoothImageHandler : public QObject, public QTextObjectInterface {
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)

    QHash<QUrl, QSize> m_sizeCache;

public:
    explicit SmoothImageHandler(QObject* parent = nullptr) : QObject(parent) {}

    // A largura pedida no <img> é o teto: se a coluna de texto for mais
    // estreita (o padding global do QTextEdit come 200px), o print encolhe
    // proporcionalmente em vez de ser cortado na borda direita.
    QSizeF intrinsicSize(QTextDocument* doc, int pos, const QTextFormat& format) override {
        QSizeF size = requestedSize(format);
        const qreal avail = doc ? doc->textWidth() - 2 * doc->documentMargin() - 4 : -1;
        Q_UNUSED(pos);
        if (avail > 50 && size.width() > avail)
            size = QSizeF(avail, size.height() * avail / size.width());
        return size;
    }

    QSizeF requestedSize(const QTextFormat& format) {
        const QTextImageFormat fmt = format.toImageFormat();
        const bool hasW = fmt.hasProperty(QTextFormat::ImageWidth);
        const bool hasH = fmt.hasProperty(QTextFormat::ImageHeight);

        if (hasW && hasH)
            return QSizeF(fmt.width(), fmt.height());

        const QUrl url(fmt.name());
        if (!m_sizeCache.contains(url)) {
            QSize sz;
            const QString path = url.toLocalFile();
            if (!path.isEmpty()) {
                QImageReader reader(path);
                sz = reader.size();
            } else {
                QImageReader reader(fmt.name());
                sz = reader.size();
            }
            m_sizeCache[url] = sz.isEmpty() ? QSize(100, 100) : sz;
        }

        const QSize nat = m_sizeCache.value(url, QSize(100, 100));
        if (hasW && nat.height() > 0)
            return QSizeF(fmt.width(), fmt.width() * nat.height() / nat.width());
        if (hasH && nat.width() > 0)
            return QSizeF(fmt.height() * nat.width() / nat.height(), fmt.height());
        return QSizeF(nat);
    }

    void drawObject(QPainter* painter, const QRectF& rect, QTextDocument* doc,
                    int /*pos*/, const QTextFormat& format) override {
        const QUrl url(format.toImageFormat().name());
        const QVariant data = doc->resource(QTextDocument::ImageResource, url);

        QImage image;
        if (data.userType() == QMetaType::QPixmap)
            image = qvariant_cast<QPixmap>(data).toImage();
        else if (data.userType() == QMetaType::QImage)
            image = qvariant_cast<QImage>(data);
        else if (data.userType() == QMetaType::QByteArray)
            image.loadFromData(data.toByteArray());
        if (image.isNull())
            image = QImage(format.toImageFormat().name());

        if (image.isNull()) return;

        painter->save();
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->drawImage(rect, image, image.rect());
        painter->restore();
    }
};
#include "HelpPanel.moc"


// Item da lista de tópicos com o selo "NOVO" à direita (tópico que mudou na
// versão atual e ainda não foi aberto).
class HelpListDelegate : public QStyledItemDelegate {
public:
    static constexpr int NewRole = Qt::UserRole + 2;
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override {
        const bool isNew = idx.data(NewRole).toBool();
        QStyleOptionViewItem o = opt;
        if (isNew) o.rect.adjust(0, 0, -44, 0);
        QStyledItemDelegate::paint(p, o, idx);
        if (!isNew) return;
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        QFont f = opt.font;
        f.setPixelSize(9);
        f.setBold(true);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 0.6);
        p->setFont(f);
        const QString text = QCoreApplication::translate("HelpPanel", "NOVO");
        const int w = QFontMetrics(f).horizontalAdvance(text) + 12;
        const QRectF pill(opt.rect.right() - w - 6, opt.rect.center().y() - 8, w, 16);
        const QColor c = Theme::toColor(Theme::accentSuccess());
        QColor border = c;
        border.setAlphaF(0.6);
        p->setPen(QPen(border, 1));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(pill, 8, 8);
        p->setPen(c);
        p->drawText(pill, Qt::AlignCenter, text);
        p->restore();
    }
};

// Sem acento e em minúsculas, pra "memoria" achar "Memória".
QString foldForSearch(const QString& s)
{
    const QString d = s.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(d.size());
    for (const QChar c : d)
        if (c.category() != QChar::Mark_NonSpacing) out.append(c.toLower());
    return out;
}

// Print clicável no padrão da Ajuda (miniatura que abre ampliada).
QString helpImage(const QString& path, int width)
{
    return QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:%1' style='text-decoration:none;'>"
        "<img src=':%1' width='%2'>"
        "<br><span style='font-size:11px;color:%3;'>%4</span>"
        "</a>"
        "</p>"
    ).arg(path, QString::number(width), Theme::textMuted(),
          QCoreApplication::translate("HelpPanel", "Clique para expandir"));
}

constexpr int kPanelWidth = 980;
constexpr int kPanelHeight = 640;
constexpr int kMinWidth = 760;
constexpr int kMinHeight = 480;
constexpr int kGapBelowAnchor = 6;
constexpr int kSidebarWidth = 212;
constexpr int kRailWidth = 54;
constexpr int kTocWidth = 190;
constexpr int kThumbWidth = 480;
// Larguras de exibição das screenshots — aumentadas propositalmente acima da
// resolução nativa de várias delas (leve upscale) porque a qualidade das
// capturas é boa o bastante pra aguentar e, em compensação, ficam legíveis
// sem precisar clicar pra expandir toda hora (pedido do usuário 2026-07-18:
// "aumenta um pouco o tamanho dos prints").
constexpr int kManuscriptsThumbWidth = 360; // nativo 412x700 (2.5)
constexpr int kDrawersCreateThumbWidth  = 650; // nativo 556
constexpr int kDrawersOpenThumbWidth    = 460; // nativo 372
constexpr int kDrawersMenuThumbWidth    = 400; // nativo 300
constexpr int kEditorFocusOnThumbWidth      = 320; // nativo 230
constexpr int kCounterThumbWidth       = 360; // nativo 269
constexpr int kCounterPanelThumbWidth  = 340; // nativo 264 (recorte alto, 264x509)
constexpr int kCalendarThumbWidth      = 340; // nativo 264 (aba Mês)
constexpr int kStatisticsThumbWidth    = 420; // nativo 337
constexpr int kOffDaysThumbWidth       = 340; // nativo 264 (página das folgas)
constexpr int kRefMenuOpenThumbWidth   = 500; // nativo 498, recorte alto
constexpr int kRefMenuSearchThumbWidth = 500; // nativo 460
constexpr int kRefMenuEditThumbWidth   = 480; // nativo 454, recorte alto
constexpr int kCreateDocSelectMenuThumbWidth = 560; // nativo 563
constexpr int kCreateDocDialogThumbWidth  = 480; // nativo 559
constexpr int kMarkerSelectMenuThumbWidth   = 500; // nativo 455
constexpr int kMarkerColorPickerThumbWidth  = 300; // nativo 284
constexpr int kMarkerCommentPickerThumbWidth = 340; // nativo 328
constexpr int kMarkerCommentHoverThumbWidth = 380; // nativo 340
constexpr int kMarkerPlainThumbWidth        = 400; // nativo 387
constexpr int kMemoryCreationMenuThumbWidth = 480; // nativo 446
constexpr int kMemoryCreationDialogThumbWidth = 380; // nativo 338
constexpr int kMemoryPensarioTabThumbWidth  = 420; // nativo 395
constexpr int kBuilderSystemThumbWidth    = 720; // nativo 1400
constexpr int kBuilderTerritoryThumbWidth = 720; // nativo 1400
constexpr int kPensarioPanelThumbWidth      = 420; // nativo 376
constexpr int kPensarioCreateNote1ThumbWidth = 420; // nativo 377
constexpr int kPensarioCreateNote2ThumbWidth = 400; // nativo 352
constexpr int kPensarioDialogueThumbWidth   = 420; // nativo 385
constexpr int kPensarioNameGeneratorThumbWidth = 420; // nativo 397
constexpr int kBondOptionThumbWidth   = 260; // nativo 166
constexpr int kBondCreatorThumbWidth  = 420; // nativo 363
constexpr int kBondDisplayThumbWidth  = 380; // nativo 365, recorte alto (365x715)
constexpr int kMapPanelThumbWidth     = 700; // nativo 798
constexpr int kGalaxyThumbWidth       = 720; // nativo 1200
constexpr int kMapNoTextureThumbWidth = 680; // nativo 710
constexpr int kMapPinThumbWidth       = 480; // nativo 511
constexpr int kGlossaryTabThumbWidth    = 320; // nativo 380, recorte alto (380x560)
constexpr int kGlossaryAddThumbWidth    = 360; // nativo 372
constexpr int kGlossaryInTextThumbWidth = 620; // nativo 720 (ficha montada por cima)
constexpr int kAmbiencePanelThumbWidth = 318; // nativo 318 (rework de 14/11/2026)
constexpr int kReminderPanelThumbWidth = 420; // nativo 389
constexpr int kReminderNotificationThumbWidth = 380; // nativo 295
constexpr int kSceneVarManuscriptThumbWidth = 400; // nativo 282
constexpr int kSceneVarButtonThumbWidth = 620; // nativo 570, recorte largo e baixo
constexpr int kSceneVarOptionsThumbWidth = 380; // nativo 308
}

HelpPanel::HelpPanel(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("helpPanel"));
    // Janela normal (não-modal, com decoração própria do SO): fica aberta ao
    // lado do app, sem fechar sozinha quando o usuário clica de volta no
    // editor pra seguir as instruções.
    setWindowFlags(Qt::Window);
    setWindowTitle(tr("Ajuda"));
    setMinimumSize(kMinWidth, kMinHeight);
    resize(kPanelWidth, kPanelHeight);

    buildTopics();
    buildUi();
    applyTheme();

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, [this]() {
        applyTheme();
        refreshRailIcons();
        updateContent();   // as cores do título e dos passos vêm do tema
    });

    // Abre no último tópico lido (ou em "Comece aqui").
    QString last = QSettings().value(QStringLiteral("help/lastTopic"), QStringLiteral("comece-aqui")).toString();
    if (groupOf(last) < 0) last = QStringLiteral("comece-aqui");
    selectTopic(last);

    hide();
}

// Tópicos e grupos. Os rótulos vêm do Mira 1; a ordem dentro dos grupos é a
// de quem está aprendendo (primeiro o que se usa todo dia).
void HelpPanel::buildTopics()
{
    m_topics = {
        { QStringLiteral("comece-aqui"), tr("Comece aqui") },
        { QStringLiteral("barras"), tr("Personalizar as barras") },
        { QStringLiteral("manuscritos"), tr("Manuscritos") },
        { QStringLiteral("gavetas"), tr("Gavetas") },
        { QStringLiteral("exportacao"), tr("Exportação") },
        { QStringLiteral("editor"), tr("Editor") },
        { QStringLiteral("roteiro"), tr("Roteiro") },
        { QStringLiteral("meta-diaria-contador"), tr("Meta Diária e Contador") },
        { QStringLiteral("menu-referencia"), tr("Menu de Referência") },
        { QStringLiteral("funcao-timeline"), tr("Função Timeline") },
        { QStringLiteral("outline"), tr("Outline") },
        { QStringLiteral("mesa"), tr("Mesa") },
        { QStringLiteral("lousa"), tr("Lousa") },
        { QStringLiteral("criar-capas"), tr("Criar capas") },
        { QStringLiteral("atalhos-teclado"), tr("Atalhos de teclado") },
        { QStringLiteral("marcadores"), tr("Marcadores e Comentários") },
        { QStringLiteral("memorias"), tr("Memórias") },
        { QStringLiteral("criar-documentos"), tr("Criar Documentos a partir do texto ou comentários") },
        { QStringLiteral("funcao-temas"), tr("Função de Temas") },
        { QStringLiteral("construtor"), tr("Criador de Mundos") },
        { QStringLiteral("criador-artigos"), tr("Criador: artigos") },
        { QStringLiteral("criador-vistas"), tr("Criador: família, facções e mais") },
        { QStringLiteral("criador-sistemas"), tr("Criador: sistemas") },
        { QStringLiteral("criador-mapa"), tr("Criador: mapa e galáxia") },
        { QStringLiteral("pensario"), tr("Pensário") },
        { QStringLiteral("ganchos"), tr("Ganchos") },
        { QStringLiteral("trechos"), tr("Trechos") },
        { QStringLiteral("estatisticas"), tr("Estatísticas") },
        { QStringLiteral("vinculos"), tr("Vínculos") },
        { QStringLiteral("mapa-mundi"), tr("Mapa-múndi") },
        { QStringLiteral("mapa"), tr("Mapa") },
        { QStringLiteral("galaxy-maps"), tr("Galaxy Maps") },
        { QStringLiteral("glossario"), tr("Glossário") },
        { QStringLiteral("som-imersivo"), tr("Som Imersivo") },
        { QStringLiteral("lembretes"), tr("Lembretes") },
        { QStringLiteral("variacao-cenas"), tr("Variação de cenas") },
    };
    m_groups = {
        { tr("Começo"),    QStringLiteral(":/icons/home.svg"),
          { QStringLiteral("comece-aqui"), QStringLiteral("barras"), QStringLiteral("atalhos-teclado") } },
        { tr("Escrever"),  QStringLiteral(":/icons/edit.svg"),
          { QStringLiteral("editor"), QStringLiteral("roteiro"), QStringLiteral("manuscritos"), QStringLiteral("variacao-cenas"),
            QStringLiteral("meta-diaria-contador"), QStringLiteral("marcadores"), QStringLiteral("som-imersivo"),
            QStringLiteral("lembretes") } },
        { tr("Organizar"), QStringLiteral(":/icons/pensario.svg"),
          { QStringLiteral("pensario"), QStringLiteral("ganchos"), QStringLiteral("trechos"), QStringLiteral("memorias"), QStringLiteral("glossario"),
            QStringLiteral("estatisticas"), QStringLiteral("funcao-timeline"), QStringLiteral("outline"), QStringLiteral("mesa"),
            QStringLiteral("lousa"), QStringLiteral("criar-documentos") } },
        { tr("Mundo"),     QStringLiteral(":/icons/worldmap.svg"),
          { QStringLiteral("gavetas"), QStringLiteral("construtor"), QStringLiteral("criador-artigos"),
            QStringLiteral("criador-vistas"), QStringLiteral("criador-sistemas"), QStringLiteral("criador-mapa"),
            QStringLiteral("vinculos"),
            QStringLiteral("mapa"), QStringLiteral("galaxy-maps"), QStringLiteral("mapa-mundi"), QStringLiteral("menu-referencia") } },
        { tr("Publicar"),  QStringLiteral(":/icons/ereader.svg"),
          { QStringLiteral("exportacao"), QStringLiteral("criar-capas"), QStringLiteral("funcao-temas") } },
    };
}

void HelpPanel::buildUi()
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Trilho: os grupos e, embaixo, a busca.
    auto* rail = new QWidget(this);
    rail->setObjectName(QStringLiteral("helpRail"));
    rail->setFixedWidth(kRailWidth);
    auto* railLay = new QVBoxLayout(rail);
    railLay->setContentsMargins(8, 12, 8, 12);
    railLay->setSpacing(6);
    for (int g = 0; g < m_groups.size(); ++g) {
        auto* b = new QToolButton(rail);
        b->setObjectName(QStringLiteral("helpRailBtn"));
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(m_groups.at(g).label);
        b->setAccessibleName(m_groups.at(g).label);
        b->setFixedSize(38, 38);
        b->setIconSize(QSize(18, 18));
        connect(b, &QToolButton::clicked, this, [this, g]() { selectGroup(g); });
        railLay->addWidget(b, 0, Qt::AlignHCenter);
        m_railButtons << b;
    }
    railLay->addStretch(1);
    m_searchButton = new QToolButton(rail);
    m_searchButton->setObjectName(QStringLiteral("helpRailBtn"));
    m_searchButton->setCheckable(true);
    m_searchButton->setCursor(Qt::PointingHandCursor);
    m_searchButton->setToolTip(tr("Buscar na Ajuda"));
    m_searchButton->setFixedSize(38, 38);
    m_searchButton->setIconSize(QSize(18, 18));
    connect(m_searchButton, &QToolButton::clicked, this, [this]() { setSearchMode(!m_searchMode); });
    railLay->addWidget(m_searchButton, 0, Qt::AlignHCenter);
    refreshRailIcons();
    root->addWidget(rail);

    // Lista do grupo (ou resultados da busca).
    auto* side = new QWidget(this);
    side->setObjectName(QStringLiteral("helpSidebar"));
    side->setFixedWidth(kSidebarWidth);
    auto* sideLay = new QVBoxLayout(side);
    sideLay->setContentsMargins(8, 12, 8, 12);
    sideLay->setSpacing(6);
    m_listTitle = new QLabel(side);
    m_listTitle->setObjectName(QStringLiteral("helpListTitle"));
    m_listTitle->setContentsMargins(8, 4, 0, 4);
    sideLay->addWidget(m_listTitle);
    m_searchEdit = new QLineEdit(side);
    m_searchEdit->setObjectName(QStringLiteral("helpSearch"));
    m_searchEdit->setPlaceholderText(tr("O que você quer fazer?"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->hide();
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { runSearch(); });
    sideLay->addWidget(m_searchEdit);
    m_list = new QListWidget(side);
    m_list->setObjectName(QStringLiteral("helpList"));
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setWordWrap(true);
    m_list->setItemDelegate(new HelpListDelegate(m_list));
    connect(m_list, &QListWidget::currentItemChanged,
            this, [this](QListWidgetItem*, QListWidgetItem*) { onTopicSelected(); });
    sideLay->addWidget(m_list, 1);
    root->addWidget(side);

    // Texto do tópico, numa coluna de leitura.
    m_content = new QTextBrowser(this);
    m_content->setObjectName(QStringLiteral("helpContent"));
    m_content->setOpenExternalLinks(false);
    m_content->setOpenLinks(false);
    m_content->setFrameShape(QFrame::NoFrame);
    m_content->setLineWrapMode(QTextEdit::WidgetWidth);
    m_content->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_content->document()->setDocumentMargin(30);
    m_content->document()->documentLayout()->registerHandler(
        QTextFormat::ImageObject, new SmoothImageHandler(m_content));
    connect(m_content, &QTextBrowser::anchorClicked, this, &HelpPanel::onAnchorClicked);
    connect(m_content->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() { updateTocHighlight(); });
    root->addWidget(m_content, 1);

    // "Neste tópico": os passos numerados do tópico, na margem.
    m_tocPanel = new QWidget(this);
    m_tocPanel->setObjectName(QStringLiteral("helpToc"));
    m_tocPanel->setFixedWidth(kTocWidth);
    m_tocLayout = new QVBoxLayout(m_tocPanel);
    m_tocLayout->setContentsMargins(4, 30, 16, 16);
    m_tocLayout->setSpacing(0);
    root->addWidget(m_tocPanel);
}

void HelpPanel::refreshRailIcons()
{
    const QColor muted = Theme::toColor(Theme::textMuted());
    const QColor bright = Theme::toColor(Theme::textBright());
    for (int g = 0; g < m_railButtons.size(); ++g)
        m_railButtons.at(g)->setIcon(IconUtils::loadToolbarIcon(m_groups.at(g).icon, muted, bright, bright, QSize(18, 18)));
    if (m_searchButton)
        m_searchButton->setIcon(IconUtils::loadToolbarIcon(QStringLiteral(":/icons/search.svg"), muted, bright, bright, QSize(18, 18)));
}

void HelpPanel::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#helpPanel { background: %1; }"
        "QWidget#helpRail { background: %6; border-right: 1px solid %2; }"
        "QToolButton#helpRailBtn { background: transparent; border: none; border-radius: @radius-item; }"
        "QToolButton#helpRailBtn:hover { background: %5; }"
        "QToolButton#helpRailBtn:checked { background: %7; border-left: 3px solid %8; }"
        "QWidget#helpSidebar { background: %1; border-right: 1px solid %2; }"
        "QLabel#helpListTitle { color: %4; font-size: 10px; font-weight: bold; letter-spacing: 1px; }"
        "QLineEdit#helpSearch { background: %9; color: %3; border: 1px solid %2; border-radius: @radius-control; padding: 6px 8px; font-size: 12.5px; }"
        "QListWidget#helpList { background: transparent; color: %3; border: none; outline: 0; font-size: 13px; }"
        "QListWidget#helpList::item { padding: 7px 8px; border-radius: @radius-item; }"
        "QListWidget#helpList::item:hover { background: %5; }"
        "QListWidget#helpList::item:selected { background: %7; color: %3; }"
        // padding 0: o QTextEdit global tem 80/100px de padding (é do editor).
        "QTextBrowser#helpContent { background: transparent; color: %3; border: none; padding: 0; font-size: 14px; }"
        "QWidget#helpToc { background: transparent; }"
        "QLabel#helpTocTitle { color: %4; font-size: 10px; font-weight: bold; letter-spacing: 1px; padding: 0 0 8px 0; }"
        "QPushButton#helpTocItem { text-align: left; background: transparent; color: %4; border: none;"
        "  border-left: 2px solid %2; padding: 4px 0 4px 10px; font-size: 12px; }"
        "QPushButton#helpTocItem:hover { color: %3; }"
        "QPushButton#helpTocItem[current=\"true\"] { color: %3; border-left: 2px solid %8; }"
    ).arg(Theme::panelBackground(),   // 1
          Theme::subtleBorder(),      // 2
          Theme::textPrimary(),       // 3
          Theme::textMuted(),         // 4
          Theme::hoverOverlay(),      // 5
          Theme::chromeBackground(),     // 6
          Theme::accentInfoSoft(),    // 7
          Theme::accentDefault(),     // 8
          Theme::inputBackground())));// 9
}

int HelpPanel::groupOf(const QString& id) const
{
    for (int g = 0; g < m_groups.size(); ++g)
        if (m_groups.at(g).topicIds.contains(id)) return g;
    return -1;
}

QString HelpPanel::labelOf(const QString& id) const
{
    for (const Topic& t : m_topics)
        if (t.id == id) return t.label;
    return QString();
}

// Tópicos reescritos ganham "NOVO" na lista até serem abertos. O valor é a
// versão em que o tópico mudou: abrir grava essa versão em help/seen/<id>, e
// uma reescrita futura (versão nova aqui) acende o selo de novo.
static QString helpChangedIn(const QString& id)
{
    static const QHash<QString, QString> changed = {
        { QStringLiteral("comece-aqui"),  QStringLiteral("2.5.0") },
        { QStringLiteral("barras"),       QStringLiteral("2.5.0") },
        { QStringLiteral("manuscritos"),  QStringLiteral("2.5.0") },
        { QStringLiteral("editor"),       QStringLiteral("3.0.0") },
        { QStringLiteral("exportacao"),   QStringLiteral("3.0.0") },
        { QStringLiteral("criar-capas"),  QStringLiteral("3.0.0") },
        { QStringLiteral("funcao-temas"), QStringLiteral("2.5.0") },
        { QStringLiteral("funcao-timeline"), QStringLiteral("2.5.0") },
        { QStringLiteral("glossario"),    QStringLiteral("0.18.1") },
        { QStringLiteral("construtor"),   QStringLiteral("3.0.0") },
        { QStringLiteral("ganchos"),      QStringLiteral("3.0.0") },
        { QStringLiteral("estatisticas"), QStringLiteral("3.0.0") },
        { QStringLiteral("outline"),      QStringLiteral("3.0.0") },
        { QStringLiteral("lousa"),        QStringLiteral("3.0.0") },
        { QStringLiteral("mesa"),         QStringLiteral("3.2.0") },
        { QStringLiteral("trechos"),      QStringLiteral("3.2.0") },
        { QStringLiteral("roteiro"),      QStringLiteral("3.0.0") },
        { QStringLiteral("criador-artigos"), QStringLiteral("3.0.0") },
        { QStringLiteral("criador-vistas"), QStringLiteral("3.0.0") },
        { QStringLiteral("criador-sistemas"), QStringLiteral("3.0.0") },
        { QStringLiteral("criador-mapa"), QStringLiteral("3.0.0") },
    };
    return changed.value(id);
}

bool HelpPanel::isNew(const QString& id) const
{
    const QString v = helpChangedIn(id);
    return !v.isEmpty() && QSettings().value(QStringLiteral("help/seen/") + id).toString() != v;
}

void HelpPanel::rebuildList()
{
    if (!m_list) return;
    m_filling = true;
    m_list->clear();
    const Group& g = m_groups.at(m_group);
    m_listTitle->setText(g.label.toUpper());
    for (const QString& id : g.topicIds) {
        auto* item = new QListWidgetItem(labelOf(id), m_list);
        item->setData(Qt::UserRole, id);
        item->setData(Qt::UserRole + 1, -1);
        item->setData(HelpListDelegate::NewRole, isNew(id));
        // O selo "NOVO" é só desenho: o leitor de tela ouve junto do nome.
        if (isNew(id))
            item->setData(Qt::AccessibleTextRole, labelOf(id) + QStringLiteral(", ")
                                                      + QCoreApplication::translate("HelpPanel", "NOVO").toLower());
        if (id == m_selectedId) m_list->setCurrentItem(item);
    }
    m_filling = false;
}

void HelpPanel::selectGroup(int group)
{
    if (group < 0 || group >= m_groups.size()) return;
    // Trocar de grupo abre o primeiro tópico dele.
    selectTopic(m_groups.at(group).topicIds.value(0));
}

void HelpPanel::selectTopic(const QString& id, int step)
{
    const int g = groupOf(id);
    if (g < 0) return;
    const bool fromSearch = m_searchMode;
    if (!fromSearch) {
        m_group = g;
        for (int i = 0; i < m_railButtons.size(); ++i) m_railButtons.at(i)->setChecked(i == g);
    }
    m_selectedId = id;
    QSettings().setValue(QStringLiteral("help/lastTopic"), id);
    if (!fromSearch) rebuildList();
    updateContent();
    if (isNew(id)) {
        // Abriu: tira o "NOVO" (grava a versão em que o tópico mudou).
        QSettings().setValue(QStringLiteral("help/seen/") + id, helpChangedIn(id));
        for (int i = 0; i < m_list->count(); ++i)
            if (m_list->item(i)->data(Qt::UserRole).toString() == id)
            {
                m_list->item(i)->setData(HelpListDelegate::NewRole, false);
                m_list->item(i)->setData(Qt::AccessibleTextRole, QVariant());
            }
    }
    if (step >= 0) {
        // O layout do documento só existe depois do setHtml assentar.
        QTimer::singleShot(0, this, [this, step]() {
            m_content->scrollToAnchor(QStringLiteral("step-%1").arg(step + 1));
        });
    }
}

void HelpPanel::onTopicSelected()
{
    if (m_filling) return;
    auto* item = m_list ? m_list->currentItem() : nullptr;
    if (!item) return;
    const QString id = item->data(Qt::UserRole).toString();
    const int step = item->data(Qt::UserRole + 1).toInt();
    if (id == m_selectedId && step < 0) return;
    selectTopic(id, step);
}

void HelpPanel::setSearchMode(bool on)
{
    m_searchMode = on;
    m_searchButton->setChecked(on);
    m_searchEdit->setVisible(on);
    for (int i = 0; i < m_railButtons.size(); ++i) m_railButtons.at(i)->setChecked(!on && i == m_group);
    if (on) {
        m_listTitle->setText(tr("BUSCAR"));
        m_searchEdit->setFocus();
        runSearch();
    } else {
        const QSignalBlocker block(m_searchEdit);
        m_searchEdit->clear();
        m_group = qMax(0, groupOf(m_selectedId));
        for (int i = 0; i < m_railButtons.size(); ++i) m_railButtons.at(i)->setChecked(i == m_group);
        rebuildList();
    }
}

// Busca no texto inteiro dos tópicos (não só nos títulos). Cada resultado é
// um tópico, com o passo em que a palavra aparece primeiro.
void HelpPanel::runSearch()
{
    if (m_searchIndex.isEmpty()) {
        for (const Topic& t : m_topics) {
            QStringList steps;
            const QString html = decorate(t.id, contentFor(t.id), &steps);
            // Corta o HTML nas âncoras dos passos: antes da primeira é a introdução.
            static const QRegularExpression anchorRe(QStringLiteral("<a name=\"step-(\\d+)\"></a>"));
            int last = 0, lastStep = -1;
            auto push = [&](int end) {
                const QString plain = QTextDocumentFragment::fromHtml(html.mid(last, end - last)).toPlainText();
                m_searchIndex.append({ t.id, lastStep, lastStep >= 0 ? steps.value(lastStep) : QString(),
                                       foldForSearch(t.label + QLatin1Char(' ') + plain) });
            };
            auto it = anchorRe.globalMatch(html);
            while (it.hasNext()) {
                const auto m = it.next();
                push(m.capturedStart());
                last = m.capturedStart();
                lastStep = m.captured(1).toInt() - 1;
            }
            push(html.size());
        }
    }
    m_filling = true;
    m_list->clear();
    const QString q = foldForSearch(m_searchEdit->text().trimmed());
    if (q.size() >= 2) {
        QSet<QString> seen;
        for (const SearchChunk& c : std::as_const(m_searchIndex)) {
            if (seen.contains(c.topicId) || !c.folded.contains(q)) continue;
            seen.insert(c.topicId);
            const QString text = c.step >= 0
                ? QStringLiteral("%1\n%2. %3").arg(labelOf(c.topicId)).arg(c.step + 1).arg(c.stepTitle)
                : labelOf(c.topicId);
            auto* item = new QListWidgetItem(text, m_list);
            item->setData(Qt::UserRole, c.topicId);
            item->setData(Qt::UserRole + 1, c.step);
        }
        m_listTitle->setText(seen.isEmpty() ? tr("NADA ENCONTRADO") : tr("%n TÓPICO(S)", "", int(seen.size())));
    } else {
        m_listTitle->setText(tr("BUSCAR"));
    }
    m_filling = false;
}

QString HelpPanel::contentFor(const QString& id) const
{
    if (id == QStringLiteral("comece-aqui")) return startHereContent();
    if (id == QStringLiteral("barras")) return barsContent();
    if (id == QStringLiteral("manuscritos")) return manuscriptsContent();
    if (id == QStringLiteral("gavetas")) return drawersContent();
    if (id == QStringLiteral("exportacao")) return exportContent();
    if (id == QStringLiteral("editor")) return editorContent();
    if (id == QStringLiteral("meta-diaria-contador")) return dailyGoalCounterContent();
    if (id == QStringLiteral("menu-referencia")) return referenceMenuContent();
    if (id == QStringLiteral("atalhos-teclado")) return keyboardShortcutsContent();
    if (id == QStringLiteral("marcadores")) return markersContent();
    if (id == QStringLiteral("memorias")) return memoriesContent();
    if (id == QStringLiteral("funcao-timeline")) return timelineContent();
    if (id == QStringLiteral("criar-capas")) return coverContent();
    if (id == QStringLiteral("criar-documentos")) return createDocumentsContent();
    if (id == QStringLiteral("funcao-temas")) return themesContent();
    if (id == QStringLiteral("construtor")) return builderContent();
    if (id == QStringLiteral("pensario")) return pensarioContent();
    if (id == QStringLiteral("ganchos")) return ganchosContent();
    if (id == QStringLiteral("trechos")) return trechosContent();
    if (id == QStringLiteral("outline")) return outlineContent();
    if (id == QStringLiteral("criador-artigos")) return criadorArticlesContent();
    if (id == QStringLiteral("criador-vistas")) return criadorViewsContent();
    if (id == QStringLiteral("criador-sistemas")) return criadorSystemsContent();
    if (id == QStringLiteral("criador-mapa")) return criadorMapContent();
    if (id == QStringLiteral("lousa")) return lousaContent();
    if (id == QStringLiteral("mesa")) return mesaContent();
    if (id == QStringLiteral("roteiro")) return screenplayContent();
    if (id == QStringLiteral("estatisticas")) return statsContent();
    if (id == QStringLiteral("vinculos")) return bondsContent();
    if (id == QStringLiteral("mapa-mundi")) return worldMapContent();
    if (id == QStringLiteral("mapa")) return fantasyMapContent();
    if (id == QStringLiteral("galaxy-maps")) return galaxyMapsContent();
    if (id == QStringLiteral("glossario")) return glossaryContent();
    if (id == QStringLiteral("som-imersivo")) return ambienceContent();
    if (id == QStringLiteral("lembretes")) return remindersContent();
    if (id == QStringLiteral("variacao-cenas")) return sceneVariationContent();
    // Placeholder até reescrevermos o conteúdo das demais seções.
    return QStringLiteral("<p>%1</p>")
        .arg(tr("Conteúdo desta seção será adicionado em breve."));
}

// Conteúdo escrito pelo usuário em help-panel/start-here/, montado aqui em HTML.
// A imagem fica em miniatura (números do callout ainda legíveis) e é
// clicável — abre ampliada numa janela própria via onAnchorClicked/openImageZoom.
QString HelpPanel::startHereContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr("Olá, seja bem-vindo ao Qenna Writer!"));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Qenna Writer é um programa voltado para a escrita criativa e conta com "
        "inúmeras opções para torná-la mais fácil, organizada e aprofundada."));
    html += QStringLiteral("<p>%1</p>").arg(tr("Vamos começar!"));
    // O passeio de boas-vindas mora aqui pra quem quiser rever (07/12/2026).
    html += QStringLiteral("<p><a href='tour:start' style='color:%1;text-decoration:none;font-weight:600;'>%2</a>"
                           "<br><span style='color:%3;'>%4</span></p>")
                .arg(Theme::accentDefault(), tr("Fazer o passeio guiado pelas barras"),
                     Theme::textMuted(), tr("Balões curtinhos mostram o que tem em cada barra do app."));
    html += QStringLiteral("<p><a href='tips:tools' style='color:%1;text-decoration:none;font-weight:600;'>%2</a>"
                           "<br><span style='color:%3;'>%4</span></p>")
                .arg(Theme::accentDefault(), tr("Rever as dicas das ferramentas"),
                     Theme::textMuted(), tr("Os balões de cada ferramenta (gavetas, Referência, Criador, Pensário, Ganchos, Contador, Lousa, Mesa, Mapa, Linha do Tempo e Outline) aparecem de novo na próxima vez que você abrir cada uma."));
    html += QStringLiteral("<p>%1</p>").arg(tr("Aqui, está a sua interface básica de usuário."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/start-here/numbered-ui.png' style='text-decoration:none;'>"
        "<img src=':/help/start-here/numbered-ui.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O editor é dividido em seções, para que tudo seja acessível no mesmo lugar sem "
        "que se espalhe. Conforme a screenshot acima, aqui estão o que cada número é:"));

    struct Step { const char* title; const char* desc; };
    // 2.5: a janela de fábrica é a barra Giratória + a barra da direita.
    const Step steps[] = {
        { QT_TR_NOOP("O Q."),
          QT_TR_NOOP("O menu do arquivo: voltar ao Menu Principal, criar um projeto novo, abrir, salvar, "
                     "exportar, a Ajuda e as Configurações.") },
        { QT_TR_NOOP("O rolo das seções."),
          QT_TR_NOOP("Editor, Revisão e Ambiente. Gire com a roda do mouse, com um clique ou arrastando, "
                     "e as ferramentas do lado mudam junto, como um cadeado de segredo.") },
        { QT_TR_NOOP("As ferramentas da seção."),
          QT_TR_NOOP("No Editor: fonte, tamanho, negrito, itálico, sublinhado, tachado, alinhamento, "
                     "entrelinha, recuo, Página, Imagem e Buscar. Na Revisão: Repetições e Ler em voz alta. "
                     "No Ambiente: Editor Focado, Modo Foco, Som Imersivo, Temas e Tela cheia.") },
        { QT_TR_NOOP("Salvar e opções da barra."),
          QT_TR_NOOP("O disquete salva o projeto (Ctrl+S). O botão do lado troca o estilo da barra na hora: "
                     "abas como no Word, a barra clássica e outros.") },
        { QT_TR_NOOP("Documento em edição."),
          QT_TR_NOOP("Mostra o capítulo, a cena ou o documento aberto. Quando há pra onde ir, aparecem "
                     "setinhas no canto pra voltar e avançar entre os documentos (Alt+← e Alt+→).") },
        { QT_TR_NOOP("Acesso geral de projeto e planejamento."),
          QT_TR_NOOP("Informações da obra, Lousa, Timeline, Mapa, Manuscritos, Outline e Grupos.") },
        { QT_TR_NOOP("Gavetas."),
          QT_TR_NOOP("Para criar novas gavetas e acessar as que já existem. Não há um limite de quantas gavetas você pode criar.") },
        { QT_TR_NOOP("Contador."),
          QT_TR_NOOP("Aqui você visualiza o seu contador de palavras e acessa o gerenciamento das suas metas de escrita.") },
        { QT_TR_NOOP("A barra da direita."),
          QT_TR_NOOP("As ferramentas do projeto, do outro lado da folha: Criador de Mundos, Menu de "
                     "Referência, Pensário, Ganchos, Lembretes e Estatísticas.") },
        { QT_TR_NOOP("A folha."),
          QT_TR_NOOP("Onde você escreve. Os documentos que você abriu ficam em abinhas no canto de baixo à "
                     "direita: elas sobem quando o mouse chega lá.") },
    };

    // Numeração manual em vez de <ol>: o motor de rich text do Qt tem
    // problemas de layout com listas (indent/margin bugados, empurram o
    // texto todo pra direita). Um <p> com o número em negrito é confiável.
    for (int i = 0; i < static_cast<int>(sizeof(steps) / sizeof(steps[0])); ++i) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>")
            .arg(QString::number(i + 1), tr(steps[i].title), tr(steps[i].desc));
    }

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "A UI básica do app é pensada para manter as opções fora do seu caminho e não lhe "
        "atrapalharem durante o processo de escrita. Pode parecer que são muitos botões, mas "
        "acredite, é fácil de se acostumar."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "E se o jeito de fábrica não for o seu, quase tudo aqui muda de cara: veja \"Personalizar as barras\"."));
    return html;
}

// Estilos das barras (2.5): a de cima, a lateral, a da direita, relevo e carrossel.
QString HelpPanel::barsContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "As barras do Qenna mudam de jeito sem mudar de lugar: os mesmos botões, arrumados do modo que "
        "combina com você. Tudo fica em Configurações → Aparência, e várias escolhas também estão a um "
        "clique, na própria barra."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>1- %1</b></p>").arg(tr("A barra de cima."));
    html += helpImage(QStringLiteral("/help/barras/topbar-styles.png"), 720);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "São sete estilos. A Giratória é a de fábrica: o Q, um rolo com as seções e as ferramentas da seção "
        "do lado. A Clássica é a barra de sempre, com tudo à mostra. As Abas completas, simples, em cartão e "
        "de pasta funcionam como no Word: uma aba por seção (Editor, Revisão e Ambiente, mais Mundo quando a "
        "barra da direita está desligada). Em Só as "
        "abas, a faixa desce por cima do texto quando você clica numa aba e sobe quando volta a escrever."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Troque pelo botão do lado do Salvar, ou em Configurações → Aparência → Estilo da barra. Ali também "
        "ficam a Posição da barra (de ponta a ponta, como o teto da janela, ou flutuando em cima da folha) e, "
        "com ela flutuando, a Largura da barra."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>2- %1</b></p>").arg(tr("A barra lateral."));
    html += helpImage(QStringLiteral("/help/barras/leftbar-styles.png"), 620);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Clique com o botão direito na barra da esquerda (ou vá em Configurações → Aparência → Estilo da "
        "barra lateral). A Clássica é a de fábrica. Gavetas com cor põe as gavetas em ladrilhos coloridos, "
        "numa bandeja. A Barra com nomes fica larga, com tudo escrito, e as gavetas abrem como árvore ali "
        "mesmo. No Tambor de gavetas, as gavetas giram como um tambor e a do meio acende. Lê a cena "
        "acende as gavetas de quem aparece no capítulo aberto, com um numerinho."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "O Comprimento da barra lateral vale pra todos os estilos: De ponta a ponta, até o chão, ou Placa, "
        "só do tamanho do que a barra tem, deixando o fundo do tema livre embaixo."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>3- %1</b></p>").arg(tr("A barra da direita."));
    html += helpImage(QStringLiteral("/help/barras/rightbar.png"), 160);
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Uma plaquinha do outro lado da folha com as ferramentas do projeto: Criador de Mundos, Menu de "
        "Referência, Pensário, Ganchos, Lembretes e Estatísticas. Vem ligada. Desligada (Configurações → "
        "Aparência → Barra da direita), esses botões voltam pra barra de cima."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>4- %1</b><br>%2</p>")
        .arg(tr("Barras em relevo."),
             tr("Com essa opção ligada (Configurações → Aparência), as barras paradas perdem a caixa e os "
                "botões ficam gravados no fundo do tema. O mouse chega e a barra acorda; sai, e ela volta a "
                "dormir devagar. Os botões nunca saem do lugar."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Quando não cabe."),
             tr("Em janela estreita, nenhum botão some: a fileira da barra de cima gira como um carrossel, "
                "e as gavetas da barra lateral também, quando são muitas pra altura. A roda do mouse gira, e "
                "clicar num botão da ponta traz ele pro meio."));
    return html;
}

// Conteúdo escrito pelo usuário em help-panel/manuscripts/, montado aqui em HTML.
QString HelpPanel::manuscriptsContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr("Bem-vindo à gaveta de Manuscrito — ou só Manuscrito."));
    html += QStringLiteral("<p>%1</p>").arg(tr("É aqui onde você gerencia os manuscritos do seu projeto."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Não há um limite de quantos manuscritos você pode ter. Você pode escrever uma saga de 60 "
        "livros no mesmo projeto — em teoria pelo menos."));
    html += QStringLiteral("<p>%1</p>").arg(tr("A gaveta de Manuscrito é bem direta, então vamos aos detalhes."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/manuscripts/manuscript-tutorial.png' style='text-decoration:none;'>"
        "<img src=':/help/manuscripts/manuscript-tutorial.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kManuscriptsThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("O livro aberto."),
             tr("A capa, o nome e a contagem do manuscrito aberto. Com mais de um manuscrito, as capas "
                "ficam na coluna da esquerda, e clicar numa abre aquele livro. Clique com o botão direito "
                "no livro pra renomear, abrir o manuscrito completo ou excluir."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Capítulo | Livro inteiro."),
             tr("Escolhe se o editor mostra um capítulo por vez ou o livro todo numa folha só. Veja "
                "\"Livro inteiro\", mais abaixo."));

    html += QStringLiteral(
        "<p style='margin-bottom:4px;'><b>3- %1</b></p>"
        "<p style='margin-bottom:4px;'>%2</p>"
        "<p style='margin-bottom:4px;'>%3</p>"
        "<p style='margin-bottom:12px;'>%4</p>")
        .arg(tr("Criar novo capítulo"),
             tr("Nesse botão, você cria novos capítulos."),
             tr("É necessário que já haja um manuscrito para que capítulos sejam criados. Caso não "
                "tenha um, o app chamará a opção para criá-lo."),
             tr("Ao criar um novo capítulo, o app chamará uma janela pedindo duas informações: o nome "
                "do capítulo e quando ele se passa. Sobre quando ele se passa, essa informação é usada "
                "para organização da linha do tempo na Timeline, mas falaremos disso quando chegar a "
                "hora."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>4- %1</b><br>%2</p>")
        .arg(tr("Capítulos"),
             tr("Os capítulos criados aparecem nessa lista. Para acessá-los no editor, é somente "
                "clicar. Você também pode usar o clique direito para acessar as opções dele (renomear, "
                "excluir, abrir no Menu de Referência, definir elementos presentes e etc)."));

    html += QStringLiteral(
        "<p style='margin-bottom:4px;'><b>%1</b></p>"
        "<p style='margin-bottom:2px;'>%2</p>"
        "<p style='margin:2px 0 2px 16px; font-family:monospace;'>%3</p>"
        "<p style='margin-bottom:12px;'>%4</p>")
        .arg(tr("Cenas"),
             tr("Para criar uma cena, digite quatro riscas em uma linha vazia e aperte Enter:"),
             QStringLiteral("----"),
             tr("Ao fazer isso, o app cria uma nova cena automaticamente. Com isso, você pode gerar "
                "novas cenas a qualquer momento no seu capítulo, sem atrapalhar o seu fluxo de "
                "escrita. Pelo mouse, o botão \"Nova cena\", logo depois do de novo capítulo na gaveta, faz "
                "o mesmo: a cena nova começa onde o cursor está no texto (no meio de um parágrafo, ele é "
                "dividido em dois). Se a linha da cena ficou no lugar errado, Ctrl+Z desfaz."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Criar Manuscrito"),
             tr("Aperte nesse botão para criar novos Manuscritos."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>6- %1</b><br>%2</p>")
        .arg(tr("É através desse botão que você abre a gaveta de Manuscritos."),
             tr("Ele fica na barra à esquerda, acessível a qualquer momento."));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Embaixo do botão de novo capítulo ficam a prévia de e-reader (o livro como o leitor vai ver) e as "
        "estatísticas do manuscrito. No fim da lista, \"Nova parte\" agrupa capítulos em partes. E o botão "
        "no canto do título da gaveta troca o jeito dela: são vários estilos, de lista a estante de capas."));

    html += QStringLiteral("<p style='margin:18px 0 4px 0;'><b>7- %1</b></p>").arg(tr("Livro inteiro"));
    html += helpImage(QStringLiteral("/help/manuscripts/whole-book.png"), 640);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Vire a chave pra Livro inteiro (ou clique com o botão direito no livro e escolha \"Abrir manuscrito "
        "completo\") e o livro todo abre numa folha só, capítulo atrás de capítulo. Cada capítulo começa numa "
        "abertura com o número e o título."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Escrever, colar, apagar, buscar e desfazer valem no livro inteiro, e cada coisa volta pro capítulo "
        "certo. As aberturas são protegidas: Backspace no começo de um capítulo não junta ele com o anterior, "
        "e apagar um trecho que atravessa capítulos apaga o texto de cada um e deixa as aberturas."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Com o livro aberto, a gaveta vira o sumário: clicar num capítulo rola até ele. Shift+PgUp e "
        "Shift+PgDown pulam pro capítulo anterior e o seguinte. O corretor, os diálogos e a Timeline olham "
        "o capítulo onde está o cursor, o que deixa o livro leve mesmo quando ele é grande."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Voltar a chave pra Capítulo abre o capítulo do cursor, no mesmo ponto do texto. O livro inteiro "
        "volta aberto na próxima vez que o projeto abrir."));

    html += QStringLiteral("<p style='margin:18px 0 4px 0;'><b>8- %1</b></p>").arg(tr("Abertura de capítulo"));
    html += helpImage(QStringLiteral("/help/manuscripts/chapter-openings.png"), 640);
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "A abertura que começa cada capítulo tem seis estilos: Fios, Nó, Numeral, Romano, Margem e Fleurão. "
        "O mesmo nó aparece em miniatura na faixa do documento, em cima da folha. Escolha clicando com o "
        "botão direito na abertura ou no nome do documento, ou em Configurações → Escrita."));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/drawers/, montado aqui em HTML.
QString HelpPanel::drawersContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "As gavetas são uma parte fundamental da organização do seu projeto no app. Nelas, "
        "você pode dividir os seus documentos com base em contexto e função, mantendo cada "
        "coisa em seu devido lugar."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Não há um limite de gavetas — você pode ter quantas o seu projeto precisar."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/drawers/drawer-create.png' style='text-decoration:none;'>"
        "<img src=':/help/drawers/drawer-create.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kDrawersCreateThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Para criar uma gaveta, clique no botão de \"+\" que aparece na imagem acima (1). Ao "
        "clicar nele, surge um popup de criação (2)."));
    html += QStringLiteral("<p>%1</p>").arg(tr("Nesse popup, você tem as seguintes opções:"));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Ícone e cor da gaveta."),
             tr("Você pode escolher qualquer ícone da lista e escolher uma cor na paleta de cores."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Nome da gaveta."),
             tr("Defina o nome da sua gaveta. Com base no nome, a gaveta pode receber elementos "
                "de forma automática."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("Elemento das gavetas."),
             tr("Os elementos definem o que aquela gaveta armazena. Atualmente, há três opções: "
                "Personagens, Cenários e Objetos. Gavetas com esses três elementos têm um padrão "
                "de exibição diferente e recebem opções adicionais com base no elemento dela — "
                "falaremos dessas opções abaixo."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Após criar sua gaveta, você a encontrará na barra da esquerda e pode clicar para abri-la."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/drawers/drawer-open.png' style='text-decoration:none;'>"
        "<img src=':/help/drawers/drawer-open.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kDrawersOpenThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Dentro da gaveta aberta, você tem as opções a seguir (seguindo as áreas numeradas da "
        "imagem acima)."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Fixar, alternar exibição entre listas e blocos, "
                "configurar o tamanho dos blocos e ordenar os itens da gaveta."),
             tr("A ordenação inclui opções como A-Z e ordem de criação, entre outras."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("O botão grande e colorido."),
             tr("Nele, você cria novos documentos dentro dessa gaveta. Nas opções abaixo dele, "
                "você consegue criar pastas dentro da gaveta e acessar pastas que já existam no "
                "projeto."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Algumas opções só existem em gavetas de elementos (como o tamanho dos blocos)."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Para os documentos e itens dentro das gavetas, você encontra as seguintes opções ao "
        "dar um clique direito neles:"));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/drawers/drawer-item-menu.png' style='text-decoration:none;'>"
        "<img src=':/help/drawers/drawer-item-menu.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kDrawersMenuThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Editar metadados..."),
             tr("Altera nome, foto e demais opções. Para personagens, há opções adicionais, "
                "como definir apelido ou narrador."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Remover elemento."),
             tr("Remove o elemento de um documento (torna um cenário um documento comum, por "
                "exemplo)."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("Adicionar ao grupo."),
             tr("Adiciona o documento a um grupo específico da função de Grupos (falaremos dela "
                "mais tarde)."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>4- %1</b><br>%2</p>")
        .arg(tr("Abrir no Menu de Referência."),
             tr("Abre o documento em questão no Menu de Referência."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Mover para."),
             tr("Move o documento para outra gaveta."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>6- %1</b><br>%2</p>")
        .arg(tr("Mandar pra lixeira."),
             tr("Tira o documento da gaveta sem perguntar nada: aparece um aviso com \"Desfazer\" no pé "
                "da gaveta. Se passar do aviso, ele continua guardado na lixeira daquela gaveta, que abre "
                "pelo menu ⋯ (\"Ver lixeira\"). De lá ele volta com \"Restaurar\", com o texto, a ficha, "
                "a foto e os vínculos, pro mesmo lugar. Só \"Excluir de vez\", de dentro da lixeira, "
                "apaga de verdade. Personagem mandado pra lixeira pelo Criador de Mundos cai na mesma lixeira."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("A foto do elemento."),
             tr("Ao escolher a foto de um personagem, cenário ou objeto, a janela do recorte também tem filtros "
                "(P&amp;B, Sépia, Noir...), brilho, contraste, saturação e temperatura. \"Repetir o último visual\" usa "
                "na foto nova o mesmo visual da anterior. \"Aplicar em todos os personagens\" (ou cenários, ou "
                "objetos) põe o visual em todas as fotos de uma vez, cada uma com o próprio recorte; se não gostar, "
                "o Desfazer fica nessa mesma janela. Pra mudar uma foto depois, passe o "
                "mouse na foto da ficha e clique em Ajustar: a original fica guardada na pasta do projeto, então dá "
                "pra refazer o recorte ou voltar às cores de antes."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("A ordem da ficha."),
             tr("Os dados (Nascimento, Profissão...) e as seções ficam na ordem que você quiser. Pra mover um dado, "
                "clique no rótulo e arraste, ou use o ⋮⋮ que aparece com o mouse em cima; uma linha mostra onde ele "
                "vai cair. As seções se movem pelo ⋮⋮ ao lado do título."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("Vários de uma vez."),
             tr("Segure Ctrl e clique nos itens da gaveta pra selecionar quantos quiser; com Shift, vai tudo do "
                "último marcado até o clicado. Uma faixa aparece embaixo com Tags, Mover, Grupo e Lixeira, e o que "
                "você escolher vale pra todos. Dá pra arrastar o conjunto pra uma pasta também. Errou? O aviso que "
                "aparece tem Desfazer. Esc limpa a seleção e Ctrl+A marca todos os que estão aparecendo."));

    return html;
}

// Exportação (reescrita na 2.5, com o painel novo de prévia das páginas).
QString HelpPanel::exportContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "A exportação é onde você tira o que escreveu de dentro do app e transforma num "
        "arquivo de verdade, pronto pra ler em outro programa, mandar pra alguém ou até "
        "publicar."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Pra abrir, clique no Q (ou em Arquivo, nas barras com abas) e em \"Exportar\". Na barra clássica, "
        "é o botão de Exportar."));
    html += helpImage(QStringLiteral("/help/export/export-topbar.png"), 196);

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O painel mostra, à esquerda, a folha do que vai sair, montada pelo próprio exportador. À direita "
        "ficam as escolhas."));
    html += helpImage(QStringLiteral("/help/export/export-panel.png"), 640);

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("A prévia."),
             tr("Muda na hora com cada opção. Folheie com as setinhas embaixo dela ou com a roda do mouse em "
                "cima da folha. O formato de editora mostra a página de rosto; com um arquivo por capítulo, você "
                "vê o primeiro."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("No EPUB, a prévia vira um leitor."),
             tr("O livro inteiro, da capa ao glossário, como fica pra quem lê: escolha o aparelho (e-reader de "
                "tinta, celular ou tablet), a cor do papel, o tamanho e a letra, e o texto se rearruma como no "
                "Kindle. Embaixo, a trilha leva direto à capa, ao índice ou a qualquer capítulo. \"Letra "
                "capitular\" liga a primeira letra grande de cada capítulo, e \"Abrir a prévia grande\" abre a "
                "sala de leitura em tela cheia (a mesma do \"Ler como e-book\" no menu do Q, ou F8)."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Formato."),
             tr("PDF, DOCX, EPUB e ODT, nos botões do topo (num roteiro, os botões são PDF, DOCX e Fountain, e ODT e EPUB ficam no \"Mais\"). Eles ligam e "
                "desligam: marque mais de um pra exportar vários formatos de uma vez, sempre com pelo menos um "
                "ligado. A prévia mostra o último que você ligou, e a dica embaixo dos botões diz qual é. Os formatos "
                "marcados ficam lembrados pra próxima vez."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("O que vai."),
             tr("Já abre com o manuscrito inteiro marcado. Clique pra abrir a lista e marcar só alguns "
                "capítulos, outro manuscrito ou documentos das gavetas."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("As fichas saem como na tela."),
             tr("Ficha de personagem, cenário ou objeto sai no PDF, no DOCX e no ODT na forma que você escolheu "
                "nela (Dossiê, Infobox, Prontuário, Revista ou Abas), com a foto, as colunas, a caixa e os fios. "
                "Campo vazio fica de fora. Nas Abas, as seções saem todas, uma embaixo da outra. No EPUB, a ficha "
                "vai como texto corrido."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>4- %1</b><br>%2</p>")
        .arg(tr("Um arquivo ou um por capítulo."),
             tr("Junta tudo num arquivo só, na ordem do livro, ou gera um arquivo pra cada capítulo. Logo "
                "embaixo, \"Levar os marcadores\" decide se os grifos dos Marcadores vão pro arquivo."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Formato de editora."),
             tr("Courier, espaço duplo e uma página de rosto com o seu contato, do jeito que muitas editoras "
                "e agentes pedem. Num roteiro, essa chave vira \"Numerar as cenas\"."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("As fontes vão junto."),
             tr("O DOCX leva embutidas as fontes que vêm com o Qenna (a do livro e a dos trechos com fonte própria): "
                "quem abrir no Word sem ter a fonte instalada vê a letra certa. No EPUB, essas fontes também vão "
                "dentro do livro. Fonte que já vem no computador vai só pelo nome."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "No pé do painel, o nome do que vai sair (\"Sai A Travessia.pdf\", \"Saem A Travessia.pdf + "
        "A Travessia.docx\"), com a contagem de capítulos e palavras. Clique em Exportar e escolha onde salvar, uma "
        "vez só: com vários formatos, o Qenna exporta um por vez sozinho (\"Exportando PDF (1 de 2)\") e os arquivos "
        "saem lado a lado, com o mesmo nome. Um formato que rende vários arquivos (um por capítulo) vai num .zip "
        "dele. Se algum nome já existir na pasta, o Qenna pergunta uma vez se pode substituir."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Se uma cena tiver variações, a exportação usa a variação marcada como primária. E o link \"Exportar "
        "a bíblia do universo…\", no pé, junta o que você criou no Glossário, no Criador de Mundos e no Mapa-múndi num documento só."));

    return html;
}

// Editor (reescrito na 2.5: Giratória, menu de seleção em carrossel, Página e margens).
QString HelpPanel::editorContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Editor é onde você realmente escreve — é a página em branco (ou não tão em branco "
        "assim) que ocupa o centro da tela. É a parte do app onde você passará mais tempo, "
        "então foi construída para ser confortável."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>1- %1</b></p>")
        .arg(tr("Formatação (seção Editor da barra de cima)."));
    html += helpImage(QStringLiteral("/help/editor/toolbar-options.png"), 720);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Fonte, tamanho, negrito, itálico, sublinhado, tachado, alinhamento, entrelinha e recuo (\"¶\"). "
        "Tamanho, entrelinha e recuo não pedem seleção: valem pro documento inteiro que você está editando. A "
        "entrelinha também guarda o espaço antes e depois do parágrafo. A fonte vale pro projeto inteiro, a não ser "
        "que você escolha \"Só a seleção\" (passo 7)."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "O alinhamento tem um extra: a setinha do lado escolhe onde aplicar (só esse documento, todos, só o "
        "manuscrito ou só as gavetas)."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Inserir imagem."),
             tr("Seletor de arquivo → diálogo com prévia, alinhamento e largura ajustável. "
                "Clicar na imagem depois de inserida abre um menu pra realinhar/redimensionar "
                "sem refazer tudo."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>3- %1</b></p>")
        .arg(tr("Selecionar um trecho."));
    html += helpImage(QStringLiteral("/help/editor/selection-menu.png"), 560);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Um menu aparece junto da seleção: formatação, marcador, marcador com comentário, Glossário, "
        "criar documento, evento na Timeline, memória, alinhamento e mais. Ele é um carrossel: a fita de "
        "botões gira acompanhando o mouse (e com a roda), e os risquinhos embaixo mostram em que grupo você "
        "está."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Prefere que ela fique parada? Clique no ↔ da lingueta: o meio para pra você mirar e a fita só gira "
        "com o mouse nas pontas. A escolha vale também pra barra de cima e pras gavetas."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>4- %1</b></p>")
        .arg(tr("Editor Focado × Modo Foco."));
    html += helpImage(QStringLiteral("/help/editor/focus-modes.png"), 720);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Os dois ficam na seção Ambiente da barra de cima."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Editor Focado recua toda a UI, deixa só a página (mouse no topo/esquerda traz de "
        "volta)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Modo Foco (Ctrl+F10) esmaece o texto todo menos o parágrafo atual (segurar Ctrl "
        "mostra tudo por um instante)."));
    html += helpImage(QStringLiteral("/help/editor/focus-mode-on.png"), kEditorFocusOnThumbWidth);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Dá pra usar os dois juntos para um modo foco extremo."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Ao lado deles mora o <b>Modo máquina de escrever</b> (Máquina de escrever): a linha que você está "
        "escrevendo fica sempre no meio da tela, como no tema Penina Typist, com ou sem página, até na "
        "primeira e na última linha do capítulo. Só o teclado puxa a linha pro meio: a roda e o clique do "
        "mouse rolam livres, e a próxima letra traz a linha de volta. Combina com os outros dois. "
        "Com a Penina Typist (ou outro tema de máquina) ele desliga sozinho: a máquina já segura a linha do jeito dela."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>5- %1</b></p>")
        .arg(tr("Página e margens."));
    html += helpImage(QStringLiteral("/help/editor/page-configuration.png"), 380);
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "O botão Página, na seção Editor, junta o jeito da folha: o modo de página (folhas separadas, como no "
        "Word), a largura, o comprimento, as margens e o desenho da quebra de cena. As mesmas opções estão em "
        "Configurações → Escrita."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>6- %1</b><br>%2</p>")
        .arg(tr("Voltar, avançar e as abas."),
             tr("Cada documento lembra onde o cursor e a rolagem estavam, até de um dia pro outro. Alt+← e "
                "Alt+→ (ou os botões laterais do mouse) voltam e avançam entre os documentos, como num "
                "navegador. Os documentos abertos ficam em abinhas no canto de baixo à direita, que sobem "
                "quando o mouse chega lá."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>7- %1</b><br>%2</p>")
        .arg(tr("Uma fonte só pra um trecho."),
             tr("A carta escrita à mão, a mensagem no celular, a página do diário: um trecho pode ter fonte própria. Abra "
                "a fonte na barra de cima e, no alto da lista, escolha entre \"Projeto inteiro\" e \"Só a seleção\". Com "
                "texto selecionado, a fonte nova vale só pra ele. Sem seleção, a opção vira \"Só o que eu digitar\": o que "
                "você escrever dali em diante sai na fonte nova, e o resto não muda."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "O botão da fonte mostra a fonte do trecho onde o cursor está, e a dica dele lembra qual é a do projeto. \"Voltar à "
        "fonte do projeto\" desfaz; com o cursor dentro de um trecho, sem seleção, ele devolve o trecho inteiro, mesmo "
        "com vários parágrafos. Trocar a fonte do projeto não mexe nos trechos que têm fonte própria, e eles saem com a "
        "fonte deles no PDF, no DOCX, no ODT e no EPUB. Texto colado do Word ou de um site entra direto na fonte do livro."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>8- %1</b><br>%2</p>")
        .arg(tr("Letra capitular."),
             tr("A primeira letra de cada capítulo pode sair grande, como nos livros. O botão de capitular, na barra de "
                "cima, liga e desliga, escolhe a fonte dela e o tamanho (2 ou 3 linhas). As mesmas opções ficam em Configurações → Escrita. Se o capítulo começar com travessão de fala, ele fica sem capitular. A "
                "capitular é só aparência: o texto salvo não muda."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>9- %1</b><br>%2</p>")
        .arg(tr("Contar as palavras de um trecho."),
             tr("Selecione um trecho e o contador mostra \"Seleção\" com o número de palavras dele, em qualquer estilo "
                "de contador. Soltou a seleção, ele volta ao normal."));

    return html;
}

// Conteúdo escrito pelo assistente em help-panel/daily-goal-counter/, revisado
// pelo usuário, montado aqui em HTML.
QString HelpPanel::dailyGoalCounterContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Contador é o painel flutuante no canto inferior esquerdo da tela — aquele que "
        "mostra quantas palavras você já escreveu. Além de contar, ele também cuida da sua "
        "meta diária, de sprints de escrita e guarda um histórico completo do seu progresso."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/daily-goal-counter/counter.png' style='text-decoration:none;'>"
        "<img src=':/help/daily-goal-counter/counter.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kCounterThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr("Ele tem dois modos de exibição:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Compacto: mostra dois cartões (por padrão, Palavras e Caracteres) e, se você quiser, "
        "uma barrinha fina de progresso da meta do dia. Você pode alternar o que é exibido "
        "nele usando o clique direito (palavras, tempo de sessão, páginas e etc)."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Completo: abre o painel do contador completo — de onde contar, meta diária, sprint "
        "de escrita e o calendário. Tudo é acessível dentro dele."));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Clique no triângulo pra recolher/expandir o contador menor. Para exibir o painel "
        "completo, clique no corpo do contador pequeno. Pra reduzi-lo novamente, é o mesmo "
        "processo."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/daily-goal-counter/counter-panel.png' style='text-decoration:none;'>"
        "<img src=':/help/daily-goal-counter/counter-panel.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kCounterPanelThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "No painel completo, você encontrará as seguintes opções:"));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>0- %1</b><br>%2</p>")
        .arg(tr("O contador minúsculo."),
             tr("Ainda é exibido no modo completo. Para recuar do modo completo, basta clicar "
                "nele novamente."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("De onde contar."),
             tr("Clique com o botão direito no contador. Em \"Contar em\" você escolhe o que "
                "ele conta: só os capítulos do manuscrito, só o documento que está aberto no "
                "editor agora, só as gavetas, ou tudo junto. No mesmo menu você escolhe quais "
                "métricas aparecem nele (Palavras, Caracteres, Palavras hoje, Páginas, entre "
                "outras), o estilo e o tamanho."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Meta diária."),
             tr("O modo completo tem três abas: Meta, Sprint e Mês. Na aba Meta você define "
                "uma meta — em palavras ou em tempo (minutos escrevendo) — e escolhe se ela "
                "conta só os capítulos, só as gavetas, ou tudo. Uma barra fina mostra quanto do "
                "dia já saiu, ao lado de quanto tempo falta pra meta reiniciar. Em \"Reset\", "
                "no pé da aba, você escolhe o horário em que o dia vira ou zera o progresso de "
                "hoje, se precisar."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Logo abaixo ficam quatro números (sequência atual, recorde, média de palavras e média "
        "de tempo por dia) e as barrinhas dos últimos 14 dias: quanto mais alta e mais forte a "
        "cor, mais da meta você fez naquele dia."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "E existe um sistema de folgas: dependendo de quantos dias seguidos você bate a meta, "
        "o app libera dias de descanso que não quebram seu streak."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("Sprint de escrita."),
             tr("Um sprint é uma corrida contra o tempo: na aba Sprint você define uma duração "
                "(padrão 25 minutos) e uma meta de palavras (padrão 300), aperta \"Iniciar "
                "sprint\", e um cronômetro regressivo aparece junto com a contagem de palavras "
                "escritas desde que você começou. Se você trocar de aba, um pontinho na aba "
                "Sprint avisa que ele continua correndo. Ao final (ou quando você encerrar), o "
                "app mostra quantas palavras saíram e se você bateu a meta do sprint."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>4- %1</b></p>")
        .arg(tr("Calendário."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "A aba Mês mostra um calendário mensal. A cor de cada dia esquenta conforme a meta, e "
        "cada dia mostra até 5 estrelinhas — quanto mais vezes você bateu sua meta diária "
        "naquele dia, mais estrelas. Dias de folga aparecem com um ícone de lua. Clicando num "
        "dia, você vê os detalhes: quantas palavras escreveu e quanto tempo passou escrevendo. "
        "Clicando com o botão direito, você pode marcar ou desmarcar aquele dia como folga, "
        "usando o sistema de folgas (explicado mais abaixo)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Em cima do calendário fica a meta do mês: quanto você escreveu no mês, a meta, a "
        "porcentagem e uma barra. A meta do mês é a soma da meta de cada dia. Um mês de 31 dias "
        "com meta de 1.000 palavras por dia tem meta de 31.000. Dia de folga não entra na conta, "
        "e, se você mudar a meta diária no meio do mês, cada dia continua valendo a meta que "
        "tinha. Voltando pros meses anteriores, cada um mostra o dele, e o mês em que você bateu "
        "a meta ganha uma estrela dourada do lado do nome. Na aba Meta, o link do mês mostra a "
        "porcentagem do mês em andamento."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "O botão Dias | Ritmo troca o calendário por um gráfico do mês acumulado. A linha "
        "tracejada é onde a meta manda você estar em cada dia, a linha cheia é o que você "
        "escreveu, e a pontilhada mostra até onde o seu ritmo atual leva até o fim do mês. "
        "Embaixo, uma frase diz com quanto você fecha o mês nesse ritmo e quanto falta por dia "
        "pra bater a meta. Passe o mouse no gráfico pra ver cada dia. A meta do mês é só pra "
        "acompanhar: ela não trava nem cobra nada."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/daily-goal-counter/calendar.png' style='text-decoration:none;'>"
        "<img src=':/help/daily-goal-counter/calendar.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kCalendarThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;margin-top:12px;'><b>5- %1</b></p>")
        .arg(tr("Estatísticas."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Tudo que você faz no editor é contabilizado e salvo — e pode ser consultado."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/daily-goal-counter/statistics.png' style='text-decoration:none;'>"
        "<img src=':/help/daily-goal-counter/statistics.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kStatisticsThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "No modo compacto ou completo, o botão \"Estatísticas\" abre um resumo de tudo que "
        "você já escreveu no projeto: dias com meta batida, streak atual e recorde, total de "
        "palavras e tempo de escrita, seu recorde diário, sua média por dia ativo, qual dia da "
        "semana você mais escreve, e qual documento você mais trabalhou."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Ele também mostra os meses: quantos meses você bateu a meta, sua média por mês e o seu "
        "melhor mês. Em \"Mês a mês\", os últimos seis meses aparecem em barras, com um "
        "risquinho na altura da meta de cada um, e uma linha compara este mês com o anterior até "
        "o mesmo dia (não o mês inteiro contra alguns dias). Em \"Hábitos\", os sete dias da "
        "semana aparecem em barras, com o dia em que você mais escreve e o em que menos escreve. "
        "Essa média conta todos os dias desde o seu primeiro registro: dia sem escrita conta "
        "como zero, e folga fica de fora. Se a janela ficar maior que a tela, ela rola."));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Uma coisa importante: os cartões do topo mostram um total acumulado (de onde você "
        "escolheu contar), a barra da meta mostra seu progresso de hoje, e as Estatísticas "
        "mostram o histórico completo do projeto — são três números diferentes, cada um com "
        "seu propósito."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>6- %1</b></p>")
        .arg(tr("O sistema de folgas."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/daily-goal-counter/off-days.png' style='text-decoration:none;'>"
        "<img src=':/help/daily-goal-counter/off-days.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kOffDaysThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "O sistema de folgas é simples de entender e dinâmico."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Ele é desbloqueado após sua primeira semana completa (7 dias) batendo a meta diária "
        "— a partir daí você pode configurar o seu sistema de folgas no link \"Folgas\", no "
        "pé da aba Meta. Ele funciona assim: "
        "cada vez que você bater sua meta diária ou manter sua streak pelo tempo configurado "
        "nele, você ganha direito a uma folga, que pode ser marcada no calendário. No dia de "
        "folga marcado, se nada for escrito, sua streak não é perdida — afinal foi uma folga."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Você pode marcar folgas no calendário da aba Mês clicando com o botão direito no dia que deseja "
        "folgar. Também é possível guardar folgas e depois tirá-las todas de uma vez quando "
        "quiser."));

    html += QStringLiteral("<p style='font-style:italic;color:%1;'>%2</p>")
        .arg(Theme::textMuted(), tr(
            "Nota do dev: por favor, ignore minhas metas e números nos prints acima. Como "
            "desenvolvedor, não tenho escrito muito, então meus números estão péssimos, mas "
            "vou voltar aos trilhos em breve, prometo."));

    return html;
}

// Conteúdo escrito pelo assistente em help-panel/reference-menu/, revisado
// pelo usuário, montado aqui em HTML.
QString HelpPanel::referenceMenuContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Menu de Referência é um painel flutuante que deixa você consultar (ou até editar) "
        "outro documento do projeto sem sair do que está escrevendo agora. Quer conferir a "
        "ficha de um personagem, reler uma cena anterior ou dar uma olhada num nó do "
        "Construtor enquanto escreve? É pra isso que ele existe — o editor principal continua "
        "exatamente do jeito que você deixou."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Pra abrir, clique no botão de Menu de Referência na barra do topo, ou use o atalho "
        "F6."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/reference-menu/refmenu-open.png' style='text-decoration:none;'>"
        "<img src=':/help/reference-menu/refmenu-open.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kRefMenuOpenThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Existem várias formas de abrir um documento dentro dele:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Ctrl+clique em qualquer @menção no seu texto abre automaticamente aquilo que foi "
        "mencionado (uma ficha, um capítulo, uma cena)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Clique direito num capítulo, cena ou item de gaveta e escolha \"Abrir no Menu de "
        "Referência\"."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Dentro do próprio painel, use os seletores \"Manuscritos ▾\" e \"Gaveta ▾\" no topo "
        "pra navegar até o que você quer."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Use a busca (ícone de lupa, ou Ctrl+Alt+F) pra filtrar manuscritos, capítulos, cenas "
        "e gavetas de uma vez e pular direto pro resultado."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/reference-menu/refmenu-search.png' style='text-decoration:none;'>"
        "<img src=':/help/reference-menu/refmenu-search.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kRefMenuSearchThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Dá pra editar o documento aberto ali? Sim, com algumas restrições. O botão de lápis "
        "no topo do painel liga o modo de edição. Capítulos inteiros e itens de gaveta "
        "(fichas de personagem, cenários, etc.) podem ser editados direto dali. Cenas "
        "individuais, por enquanto, são só leitura. E se o mesmo documento já estiver aberto "
        "no editor principal, a edição fica bloqueada no Menu de Referência — pra evitar você "
        "editar a mesma coisa em dois lugares ao mesmo tempo e perder alguma coisa."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Uma vez ativado o modo edição, ela é feita diretamente na área de visualização do "
        "texto no Menu de Referência, conforme o print abaixo."));

    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/reference-menu/edit-mode.png' style='text-decoration:none;'>"
        "<img src=':/help/reference-menu/edit-mode.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kRefMenuEditThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Outras coisas que você pode fazer no painel:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Arrastar pela alcinha no topo pra mover, ou puxar as bordas pra redimensionar. Duplo "
        "clique na alcinha reseta a posição."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Esconder a área de navegação e deixar só o preview visível, pra ganhar espaço de "
        "leitura."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Ajustar o tamanho da fonte do texto exibido (botão \"Aa\")."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Em gavetas de personagens/cenários/objetos, alternar entre visualização em grade "
        "(com foto) ou lista simples."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Fechar com o \"✕\" ou apertando F6 de novo."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Caso você use múltiplos monitores, o Menu de Referência pode ser arrastado para "
        "outro monitor."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O painel lembra onde você deixou (posição, tamanho, tamanho da fonte) na próxima vez "
        "que abrir o app."));

    return html;
}

// Conteúdo escrito pelo assistente (sem rascunho prévio do usuário — feature
// sem tela própria pra fotografar, então não há screenshots aqui).
QString HelpPanel::keyboardShortcutsContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Uma lista com todos os atalhos de teclado do Qenna Writer, separados por onde eles "
        "atuam. Os atalhos padrão de edição de texto (Ctrl+Z para desfazer, Ctrl+Y/Ctrl+Shift+Z "
        "para refazer, Ctrl+C/Ctrl+X/Ctrl+V para copiar/recortar/colar, Ctrl+A para selecionar "
        "tudo) também funcionam normalmente e não estão listados abaixo."));

    auto key = [](const QString& k) {
        return Theme::qss(QStringLiteral(
            "<span style='background:%1;color:%2;border-radius: @radius-item;padding:1px 7px;"
            "font-family:Consolas,monospace;font-size:12px;'>%3</span>")
            .arg(Theme::hoverOverlay(), Theme::textPrimary(), k));
    };
    auto row = [&key](const QString& k, const QString& desc) {
        return QStringLiteral(
            "<tr>"
            "<td style='padding:3px 14px 3px 0; white-space:nowrap; vertical-align:top;'>%1</td>"
            "<td style='padding:3px 0;'>%2</td>"
            "</tr>").arg(key(k), desc);
    };
    auto group = [](const QString& title) {
        return QStringLiteral("<p style='margin:14px 0 4px 0;'><b>%1</b></p>").arg(title);
    };

    html += group(tr("Painéis e navegação"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("F1"), tr("Abrir a Ajuda."));
    html += row(QStringLiteral("F2"), tr("Abrir a Lousa."));
    html += row(QStringLiteral("F3"), tr("Abrir a Timeline."));
    html += row(QStringLiteral("F4"), tr("Abrir/fechar o Pensário."));
    html += row(QStringLiteral("Shift+F4"), tr("Abrir o Mapa do Pensário."));
    html += row(QStringLiteral("F5"), tr("Abrir os Grupos."));
    html += row(QStringLiteral("F6"), tr("Abrir/fechar o Menu de Referência."));
    html += row(QStringLiteral("F7"), tr("Abrir/fechar os Lembretes."));
    html += row(QStringLiteral("F8"), tr("Ver o manuscrito como num e-reader."));
    html += row(QStringLiteral("F10"), tr("Puxar ou guardar a Mesa."));
    html += row(QStringLiteral("F11"), tr("Ativar/sair da tela cheia."));
    html += row(QStringLiteral("F12"), tr("Voltar ao Menu Principal."));
    html += row(QStringLiteral("Ctrl+F10"), tr("Ativar/desativar o Modo Foco."));
    html += QStringLiteral("</table>");

    html += group(tr("Manuscrito e gavetas"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("Ctrl+S"), tr("Salvar o projeto."));
    html += row(QStringLiteral("Ctrl+Shift+N"), tr("Criar um novo capítulo no manuscrito ativo."));
    html += row(QStringLiteral("----&nbsp;+&nbsp;Enter"), tr(
        "Dividir o capítulo em cenas: quatro tracinhos (ou mais) sozinhos numa linha e Enter começam uma cena nova ali."));
    html += row(QStringLiteral("Ctrl+N"), tr("Criar um novo item na gaveta aberta no momento."));
    html += row(QStringLiteral("Shift+Page&nbsp;Down"), tr(
        "Ir para o próximo capítulo (ou próximo item da gaveta aberta)."));
    html += row(QStringLiteral("Shift+Page&nbsp;Up"), tr(
        "Ir para o capítulo anterior (ou item anterior da gaveta aberta)."));
    html += row(QStringLiteral("Alt+←"), tr(
        "Voltar ao documento que estava aberto antes, com o cursor onde você parou (os botões laterais do mouse também servem)."));
    html += row(QStringLiteral("Alt+→"), tr("Avançar de novo pro documento de onde você voltou."));
    html += row(tr("Mouse no canto ↘"), tr(
        "Mostra as abas dos documentos abertos, no canto de baixo à direita. Clique numa pra trocar; o × (ou o botão do meio do mouse) fecha a aba, sem apagar nada."));
    html += QStringLiteral("</table>");

    html += group(tr("Busca"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("Ctrl+F"), tr(
        "Buscar dentro do documento aberto no editor (ou dentro da ficha, se ela estiver "
        "aberta na tela)."));
    html += row(QStringLiteral("Ctrl+Shift+F"), tr("Busca global — em todo o projeto."));
    html += row(QStringLiteral("Ctrl+Alt+F"), tr("Buscar dentro do Menu de Referência."));
    html += row(QStringLiteral("Alt+F"), tr(
        "Buscar dentro do preview do documento já aberto no Menu de Referência."));
    html += QStringLiteral("</table>");

    html += group(tr("Formatação de texto"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("Ctrl+B"), tr("Negrito."));
    html += row(QStringLiteral("Ctrl+I"), tr("Itálico."));
    html += row(QStringLiteral("Ctrl+U"), tr("Sublinhado."));
    html += row(QStringLiteral("Ctrl+Shift+S"), tr("Tachado."));
    html += row(QStringLiteral("Ctrl+-"), tr("Inserir um travessão (—) na posição do cursor."));
    html += QStringLiteral("</table>");

    html += group(tr("Com um trecho selecionado no editor"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("Ctrl+M"), tr("Marcar o trecho selecionado (abre a escolha da cor)."));
    html += row(QStringLiteral("Ctrl+Shift+M"), tr("Marcar o trecho selecionado com um comentário."));
    html += row(QStringLiteral("Ctrl+G"), tr("Marcar o trecho selecionado como gancho."));
    html += row(QStringLiteral("Ctrl+Shift+G"), tr("Marcar o trecho selecionado como cumprimento de um gancho."));
    html += row(QStringLiteral("Ctrl+Shift+L"), tr("Adicionar o trecho selecionado à memória."));
    html += QStringLiteral("</table>");

    html += group(tr("Roteiro"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("Tab"), tr(
        "Trocar o elemento da linha (Cena, Ação, Personagem, Diálogo...) para o próximo."));
    html += row(QStringLiteral("Shift+Tab"), tr("Trocar o elemento da linha para o anterior."));
    html += row(QStringLiteral("Enter"), tr(
        "Abrir a linha seguinte já no elemento que costuma vir depois. Numa linha vazia, volta para Ação."));
    html += QStringLiteral("</table>");

    html += group(tr("Lousa"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("?"), tr("Abrir a cola com todos os atalhos da Lousa."));
    html += row(QStringLiteral("Ctrl+N"), tr("Post-it"));
    html += row(QStringLiteral("Ctrl+T"), tr("Texto livre"));
    html += row(QStringLiteral("Alt+C"), tr("Comentário"));
    html += row(QStringLiteral("Ctrl+G"), tr("Imagem"));
    html += row(QStringLiteral("Ctrl+H"), tr("Documento de uma gaveta"));
    html += row(QStringLiteral("Ctrl+Shift+C"), tr("Personagem"));
    html += row(QStringLiteral("Ctrl+F"), tr("Buscar um card"));
    html += row(QStringLiteral("Ctrl+0"), tr("Ver tudo"));
    html += row(QStringLiteral("F"), tr("Lista das áreas"));
    html += row(tr("Shift+S (segurar)"), tr("Pincel: marca o que o mouse tocar"));
    html += row(QStringLiteral("Ctrl+X · Ctrl+V"), tr("Recorta e cola onde está o mouse"));
    html += row(QStringLiteral("Ctrl+] · Ctrl+["), tr("Adesivo pra frente / pra trás"));
    html += row(QStringLiteral("Delete"), tr("Guarda na gaveta da lousa"));
    html += row(QStringLiteral("Shift+Delete"), tr("Apaga de vez"));
    html += row(QStringLiteral("Ctrl+Z · Ctrl+Y"), tr("Desfazer e refazer (até 50 vezes)."));
    html += row(QStringLiteral("Ctrl+D"), tr("A área marcada vira uma gaveta"));
    html += row(QStringLiteral("Ctrl+Shift+D"), tr("Todas as áreas viram gavetas"));
    html += row(QStringLiteral("Esc"), tr("Cancela"));
    html += QStringLiteral("</table>");

    html += group(tr("Outline, Linha do tempo e Criador de Mundos"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("← · →"), tr("No Outline: ir para o capítulo anterior ou o próximo."));
    html += row(QStringLiteral("Esc"), tr("No Outline: fechar o cartão ou a leitura do capítulo."));
    html += row(QStringLiteral("Ctrl+Enter"), tr(
        "Ao preencher a Linha do tempo: salvar o evento e passar para o próximo."));
    html += row(QStringLiteral("Esc"), tr(
        "No Criador de Mundos: voltar um passo (ou largar o texto que você está escrevendo na página)."));
    html += QStringLiteral("</table>");

    html += group(tr("Só pelo teclado"));
    html += QStringLiteral("<table cellspacing='0' cellpadding='0'>");
    html += row(QStringLiteral("Tab · Shift+Tab"), tr(
        "Passar pelos botões e campos. Na Lousa e no Mapa, também passa de card em card e de alfinete em alfinete."));
    html += row(QStringLiteral("Enter"), tr("Abrir o card ou o alfinete escolhido."));
    html += row(tr("Setas · Home · End"), tr("Andar pela grade de temas."));
    html += row(QStringLiteral("Page&nbsp;Up · Page&nbsp;Down"), tr("Pular três fileiras de temas de uma vez."));
    html += row(QStringLiteral("Enter"), tr("Aplicar o tema escolhido."));
    html += row(tr("Espaço"), tr("Escolher o tema sem aplicar, como um clique."));
    html += row(QStringLiteral("F"), tr("Favoritar ou desfavoritar o tema escolhido."));
    html += QStringLiteral("</table>");

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/markers/, montado aqui em HTML.
QString HelpPanel::markersContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Marcadores são grifos coloridos que você aplica sobre um trecho do texto — com ou "
        "sem um comentário junto. Servem pra sinalizar o que precisa de atenção (\"revisar "
        "esse diálogo\", \"checar esse fato depois\") sem interromper a escrita: o grifo fica "
        "ali, visível, esperando você voltar."));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Pra criar um, selecione o trecho — o menu flutuante de seleção tem duas opções:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'><b>%1</b><br>%2</p>")
        .arg(tr("Marcador (Ctrl+M)"),
             tr("Só pinta o trecho com a cor escolhida, sem comentário."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("Marcador com comentário (Ctrl+Shift+M)"),
             tr("Pinta o trecho e abre um campo de texto pra você escrever uma nota sobre "
                "ele."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Pelo teclado é mais rápido: selecione o trecho e aperte Ctrl+M (marcador) ou "
        "Ctrl+Shift+M (com comentário). A mesma janela abre em cima da seleção."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/markers/select-menu.png' style='text-decoration:none;'>"
        "<img src=':/help/markers/select-menu.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMarkerSelectMenuThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Nos dois casos, um popup de cores aparece acima da seleção: oito cores prontas, mais "
        "um botão pra escolher qualquer cor customizada. No modo \"com comentário\" o popup "
        "também mostra a caixinha de texto pro comentário."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/markers/color-picker.png' style='text-decoration:none;'>"
        "<img src=':/help/markers/color-picker.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "&nbsp;&nbsp;"
        "<a href='zoom:/help/markers/comment-picker.png' style='text-decoration:none;'>"
        "<img src=':/help/markers/comment-picker.png' width='%4'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMarkerColorPickerThumbWidth), Theme::textMuted(),
          tr("Clique para expandir"), QString::number(kMarkerCommentPickerThumbWidth));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Passando o mouse sobre um trecho marcado que tem comentário, um balão aparece "
        "mostrando o texto da nota, com botões pra editar (cor e/ou comentário) ou excluir o "
        "marcador."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/markers/comment-hover.png' style='text-decoration:none;'>"
        "<img src=':/help/markers/comment-hover.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMarkerCommentHoverThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Marcadores sem comentário não têm esse balão — pra mudar a cor de um deles (ou pra "
        "removê-lo de vez), é só selecionar o trecho de novo: o popup de cores reabre, com um "
        "botão de lixeira ao lado de confirmar/cancelar."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/markers/plain-marker.png' style='text-decoration:none;'>"
        "<img src=':/help/markers/plain-marker.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMarkerPlainThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Todos os seus marcadores comentados ficam reunidos numa lista só, dentro do "
        "Pensário, na aba \"Comentários\" — dá pra ordenar por data de criação ou agrupados "
        "na ordem do próprio manuscrito (por capítulo/cena), e clicar num deles leva direto "
        "pro trecho de origem. Mas o Pensário é um assunto diferente, falaremos dele quando "
        "chegar a hora."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Na hora de exportar, você escolhe se os marcadores aparecem no arquivo final ou se "
        "são removidos — essa opção fica na própria janela de Exportação (já falamos dela lá "
        "atrás)."));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/memories/, montado aqui em HTML.
QString HelpPanel::ganchosContent() const
{
    // Reescrito em 08/12/2026 ("a Ajuda tem que valer a abrida"): manual completo.
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("Um gancho é um trecho que abre uma ponta na história: a carta que ninguém abriu, a pergunta que "
            "ficou sem resposta, a arma pendurada na parede. Mais cedo ou mais tarde, o leitor espera que essa "
            "ponta seja amarrada. Os Ganchos guardam essas pontas, mostram em que capítulo cada uma nasceu e onde "
            "foi fechada, e deixam à vista as que ainda estão soltas."));
    para(tr("Funciona em duas pontas: você marca o trecho que planta o gancho e, quando escrever o trecho que paga, "
            "marca o cumprimento. Entre uma coisa e outra, o painel dos Ganchos desenha um fio."));

    step(1, tr("Marcar um gancho."),
         tr("Num capítulo ou numa cena do manuscrito, selecione o trecho que abre a ponta e escolha \"Marcar como "
            "gancho\" no menu que aparece em cima da seleção (ou aperte Ctrl+G). Se você estiver lendo o livro inteiro de uma vez, o "
            "gancho fica no capítulo onde o trecho está. Fora do manuscrito (numa gaveta, numa ficha) a opção avisa "
            "que os Ganchos moram nos capítulos."));
    html += helpImage(QStringLiteral("/help/ganchos/mark.png"), 376);
    para(tr("A janelinha mostra o capítulo (e a cena, se for o caso) e o trecho escolhido. O nome já vem sugerido "
            "com as primeiras palavras do trecho, sem o travessão de fala do começo e sem a pontuação do fim. O "
            "nome vem selecionado: é só digitar por cima pra trocar. Enter marca, Esc ou um clique fora da "
            "janelinha cancela. Marcado, o Qenna confirma num aviso no canto e o botão dos Ganchos pisca."));

    step(2, tr("Dar um prazo (opcional)."),
         tr("Em \"Fechar em até\", diga em quantos capítulos depois deste o gancho deveria ser fechado. Use o − e o "
            "+ (segurar o botão vai contando sozinho) ou gire a roda do mouse em cima do número. Vai de \"Sem "
            "prazo\", que é o padrão, até 99 capítulos."));
    para(tr("Com prazo, quando você chegar ao capítulo combinado (ou passar dele) e o gancho continuar aberto, o "
            "Qenna avisa no canto da tela: \"Gancho em aberto\". Ele confere isso quando você troca de capítulo "
            "(inclusive descendo pelo livro inteiro), quando cria ou reordena capítulos e quando muda um prazo. Se "
            "vários vencerem juntos, vem um aviso só com todos os nomes."));
    para(tr("O aviso sai uma vez por gancho, não a cada troca de capítulo. Mudar o prazo ou reabrir o gancho arma "
            "o aviso de novo. Um gancho que você acabou de marcar não é avisado na mesma hora, mesmo que o prazo "
            "já tenha passado: o aviso espera a próxima troca de capítulo. E o prazo nunca trava nada: é só um "
            "lembrete."));

    step(3, tr("Cumprir um gancho."),
         tr("Quando escrever o trecho que paga a ponta, selecione e escolha \"Cumprimento de gancho\" (ou aperte "
            "Ctrl+Shift+G). A lista "
            "mostra os ganchos em aberto, cada um com o capítulo onde nasceu, há quantos capítulos está esperando e "
            "o prazo, se tiver. Clique no que o trecho cumpre e o gancho é encerrado: o aviso diz \"Gancho "
            "cumprido\"."));
    html += helpImage(QStringLiteral("/help/ganchos/payoff.png"), 376);

    step(4, tr("Ecos."),
         tr("Embaixo dos abertos vêm os ganchos já cumpridos. Escolher um deles marca um eco: um trecho que volta "
            "a um gancho que já foi pago, como a frase que o leitor reconhece no último capítulo. O eco não reabre "
            "nada. Ele aparece no fio como um tracinho depois do anel e, no detalhe do gancho, na linha \"Ecos\". "
            "Se ainda não houver gancho nenhum, a janelinha explica que é preciso marcar o primeiro antes."));

    step(5, tr("O painel dos fios."),
         tr("O botão Ganchos (o anzol) fica na barra da direita. Se você desligou a barra da direita nas "
            "Configurações, ele aparece na barra de cima, junto das outras ferramentas do projeto."));
    html += helpImage(QStringLiteral("/help/ganchos/panel.png"), 520);
    para(tr("No topo, a conta: quantos estão em aberto, quantos foram cumpridos e quantas são pistas falsas. "
            "Embaixo, uma régua com os capítulos do livro (passe o mouse num número pra ver o título do capítulo) e "
            "a coluna \"fim\". Cada gancho é uma linha, com o nome e uma frase curta embaixo."));
    sub(tr("Cumprido."), tr("Uma linha cheia que sai do ponto onde o gancho nasceu e termina num anel, no capítulo do "
                            "cumprimento. Ecos aparecem como tracinhos depois do anel."));
    sub(tr("Em aberto."), tr("Uma linha tracejada que segue até o fim do livro e se enrola numa ponta solta. A frase "
                             "embaixo do nome diz há quantos capítulos ele espera. Com prazo, uma bandeirinha marca a "
                             "coluna do capítulo combinado. Se o prazo passou, a bandeirinha e a frase ficam vermelhas."));
    sub(tr("Pista falsa."), tr("Uma linha pontilhada e apagada, em cinza."));
    para(tr("A ordem é sempre a mesma: primeiro os abertos, depois os cumpridos, depois as pistas falsas, e dentro de "
            "cada grupo na ordem dos capítulos. Uma legenda embaixo dos fios lembra o que é cada traço."));

    step(6, tr("O detalhe de um gancho."),
         tr("Clique num fio pra ver o gancho embaixo. O nome fica em cima: clique nele pra renomear e aperte Enter. "
            "Logo abaixo, dois cartões lado a lado: à esquerda o trecho do gancho, com o capítulo e a cena; à "
            "direita o trecho do cumprimento. Se ele ainda não foi cumprido, o cartão da direita diz há quantos "
            "capítulos ele espera. Dá pra selecionar e copiar o texto dos cartões."));
    html += helpImage(QStringLiteral("/help/ganchos/deadline.png"), 520);
    sub(tr("Prazo."), tr("Num gancho aberto, o \"Fechar em até\" aparece de novo e dá pra mudar o prazo ali mesmo, com "
                         "a frase do lado dizendo até que capítulo vai (ou que ele já passou). Num gancho cumprido, a "
                         "frase diz se ele fechou dentro do prazo ou quantos capítulos depois."));
    sub(tr("Ir ao gancho e Ir ao cumprimento."),
        tr("Abrem o capítulo (ou a cena, se ela ainda existir) e põem o cursor no trecho. Com o livro inteiro aberto, "
           "só rola até lá. O trecho é procurado pelo texto: se você reescreveu essa parte depois de marcar, o Qenna "
           "abre o capítulo e avisa que o trecho mudou. Se o capítulo foi apagado, ele também avisa."));
    sub(tr("É pista falsa, Não é pista falsa e Reabrir."),
        tr("O terceiro link muda com o estado. Num gancho aberto, transforma em pista falsa. Numa pista falsa, volta a "
           "ser gancho aberto. Num cumprido, \"Reabrir\" tira o cumprimento e os ecos e devolve o gancho pras pontas "
           "soltas."));
    sub(tr("Excluir."), tr("Pede dois cliques: o primeiro troca o texto pra \"Clique de novo pra excluir\", e o segundo "
                           "(em até alguns segundos) apaga o gancho. O texto do capítulo não muda: só some a marcação."));

    step(7, tr("Pistas falsas."),
         tr("Plantou de propósito pra enganar o leitor? Marque o gancho como pista falsa. Ela sai das pontas soltas, "
            "não recebe aviso de prazo e fica em cinza no fim da lista, pra você lembrar que aquilo foi uma escolha e "
            "não um esquecimento."));

    step(8, tr("Projetos com mais de um livro."),
         tr("Se o projeto tiver mais de um manuscrito, aparece um botão no topo do painel. \"Este livro (o aberto)\" "
            "mostra só os capítulos do livro em que você está; \"Obra inteira\" põe todos os livros na mesma régua; e "
            "dá pra escolher um livro específico. Um gancho plantado no primeiro livro e cumprido no segundo aparece "
            "com a linha indo até a borda, quando você olha só o primeiro. Nas listas, o capítulo de outro livro vem "
            "com o nome do livro na frente."));

    step(9, tr("Mover e redimensionar."),
         tr("Arraste o painel pela barra do título pra levar ele pra onde quiser. Puxe as bordas (dos lados e de "
            "baixo) pra mudar o tamanho, que fica lembrado. Um clique duplo no título devolve o painel pro lugar de "
            "sempre, encostado na direita."));

    para(tr("Os Ganchos ficam no arquivo ganchos.json, dentro da pasta do projeto, e vão junto em qualquer cópia ou "
            "backup dele. O trecho é guardado como texto: renomear um personagem pela ferramenta de renomear também "
            "atualiza os trechos dos Ganchos."));
    para(tr("Nada é cobrado: um gancho aberto não trava nada, e uma ponta solta no fim do livro também pode ser "
            "escolha sua."));
    return html;
}

// Trechos (tópico novo em 23/12/2026, junto com a ferramenta).
QString HelpPanel::trechosContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("Trechos são pedaços do texto que você ainda não decidiu. Uma frase que talvez sobre, um parágrafo que "
            "pede outra versão, uma passagem pra olhar com calma depois. Você marca o trecho, segue escrevendo, e "
            "decide quando quiser. São três tipos: <b>Não sei se fica</b>, <b>Reescrever</b> e <b>Revisar depois</b>."));

    step(1, tr("Marcar um trecho."),
         tr("Selecione o trecho num capítulo ou numa cena. No menu que aparece em cima da seleção, no fim do grupo "
            "\"Ouvir e revisar\", ficam os três botões. Um trecho fica sempre dentro de um capítulo só; fora do "
            "manuscrito (numa gaveta, numa ficha) o Qenna avisa que os trechos valem no texto dos capítulos."));

    step(2, tr("Não sei se fica."),
         tr("O trecho fica apagadinho, com pontinhos embaixo, e continua no texto. Clique nele pra abrir o balão:"));
    sub(tr("Ler a cena sem este trecho."),
        tr("O trecho some da tela e, no lugar dele, fica um [...]. É pra ler a cena sem ele e sentir se faz falta. "
           "Ele continua no texto: o arquivo, a contagem e o salvamento não mudam, e o cursor pula o [...] pra "
           "ninguém escrever no escuro. Clique no [...] e o trecho volta. Trocar de capítulo também traz tudo de volta."));
    sub(tr("Contar nas palavras."),
        tr("Desligado, o trecho sai da contagem de palavras do capítulo, da cena e do livro, mas continua no texto. "
           "A meta do dia não muda: ela conta o que você escreveu, não o que ficou."));
    sub(tr("Fica e Sai."),
        tr("\"Fica\" tira a marca e o trecho volta a ser texto normal. \"Sai\" tira o trecho do texto. Os dois "
           "se desfazem com Ctrl+Z, e o trecho volta marcado como antes."));

    step(3, tr("Reescrever."),
         tr("A versão de agora fica guardada, a Versão 2 já abre no lugar e o trecho ganha um fio azul embaixo, "
            "com um selo do lado (2/2: a versão na página e quantas existem). A seleção continua: é só escrever "
            "por cima. Clicar no selo passa pra próxima versão. Clique no trecho pra abrir o balão com as versões (Original, Versão 2...): "
            "clicar numa delas troca o texto na página, e a que saiu fica guardada do jeito que estava. "
            "\"+ Nova\" começa mais uma versão a partir da que está na página. Com muitas versões, as setas "
            "passam de uma em uma."));
    para(tr("Quando decidir, use \"Ficar com esta versão\": a marca sai e a versão da página fica. As outras "
            "continuam guardadas no arquivo do projeto, nada é apagado."));

    step(4, tr("Revisar depois."),
         tr("É o marcador com comentário, já marcado como tarefa. Abre a mesma janelinha dos marcadores: escreva o "
            "que precisa ser revisto e confirme. Ele aparece no Pensário, como todo comentário, e também no painel "
            "dos Trechos. Quando marcar a tarefa como feita, ele aparece riscado."));

    step(5, tr("O painel dos Trechos."),
         tr("O botão Trechos fica na barra da direita (ou na de cima, se a da direita estiver desligada). O painel "
            "mostra tudo o que está marcado, com quatro abas: Tudo, Incerto, Reescrita e Revisar, cada uma com a "
            "conta. Primeiro vêm os trechos do capítulo aberto, depois os do resto do livro, na ordem dos "
            "capítulos. Cada linha mostra o começo do trecho, o capítulo e o que importa dele (quantas versões, "
            "se está fora da conta). Clique numa linha pra ir até o trecho."));
    para(tr("O painel se arrasta pelo título e muda de tamanho pelas bordas. Um clique duplo no título devolve ele "
            "pro lugar."));

    step(6, tr("Se o texto mudar."),
         tr("Pode editar o trecho à vontade: a marca acompanha o texto. Se você apagar o trecho inteiro à mão, ele "
            "some do painel, mas fica guardado; um Ctrl+Z traz o texto e a marca de volta."));

    para(tr("Os trechos ficam no arquivo trechos.json, dentro da pasta do projeto, e vão junto em qualquer cópia "
            "ou backup. O texto do capítulo não ganha nada a mais: a marca só existe dentro do Qenna."));
    return html;
}

// Outline (tópico novo em 08/12/2026, com a Régua do livro).
QString HelpPanel::outlineContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("O Outline mostra o livro inteiro de uma vez, do tamanho de cada capítulo ao andamento de cada cena. "
            "É o lugar pra enxergar a estrutura: onde o livro engorda, onde tem diálogo demais ou de menos, o que já "
            "está pronto e o que ainda é rascunho. E dá pra reorganizar tudo arrastando, sem abrir capítulo nenhum."));
    para(tr("Pra abrir, clique em Outline na barra da esquerda. Ele abre numa janela própria, que você pode mover e "
            "redimensionar como quiser, já no capítulo que está no editor."));
    html += helpImage(QStringLiteral("/help/outline/panel.png"), 720);

    step(1, tr("O topo."),
         tr("O nome do livro fica à esquerda. Se o projeto tiver mais de um manuscrito, clique nele pra escolher "
            "qual livro ver. À direita, a conta do livro: capítulos, cenas e palavras."));

    step(2, tr("A régua do livro."),
         tr("Cada bloco é um capítulo, na ordem do livro, com o número e o título. A largura do bloco acompanha o "
            "número de palavras: capítulo comprido, bloco largo. Só tem uma exceção: todo bloco é largo o bastante "
            "pro título inteiro caber, e se a soma passar da janela, a régua rola pro lado."));
    sub(tr("As faixas dentro do bloco."), tr("São as cenas do capítulo, cada uma do tamanho das suas palavras. A cor "
                                            "é o status (a legenda fica no canto direito, em cima da régua): "
                                            "rascunho, revisado, final. Sem status, a faixa fica neutra."));
    sub(tr("A parte clara."), tr("A parte mais clara, subindo do pé de cada faixa, é o diálogo: quanto mais alta, mais "
                                 "fala tem a cena. Dá pra ver de longe um capítulo que é só conversa ou só narração."));
    sub(tr("O lápis."), tr("O ✎ do lado do número marca o capítulo que está aberto no editor agora."));
    para(tr("Clique num bloco pra escolher o capítulo, ou use as setas ← e → do teclado pra andar entre eles. O "
            "capítulo escolhido ganha a borda na cor do tema."));

    step(3, tr("O cartão do capítulo."),
         tr("Pare o mouse em cima de um bloco e, num instante, aparece o cartão dele: o título, a descrição, a data "
            "da Linha do Tempo, as palavras, a porcentagem de diálogo, o status e quem está no capítulo (os "
            "personagens marcados nele ou em qualquer cena dele). Dá pra levar o mouse até o cartão sem ele sumir."));
    html += helpImage(QStringLiteral("/help/outline/hover-card.png"), 720);
    para(tr("Embaixo do cartão: \"Ler o capítulo\" abre a leitura dentro do Outline, \"Abrir no editor\" abre o capítulo no editor, "
            "atrás da janela do Outline (que continua aberta pra você voltar), e o \"⋯\" abre o mesmo menu do botão direito. Esc fecha o cartão."));

    step(4, tr("As cenas do capítulo."),
         tr("Embaixo da régua fica o capítulo escolhido: \"Capítulo 3 de 5\", o título, o aviso \"✎ no editor\" se for o "
            "que está aberto, e quantas cenas ele tem. As setinhas dos lados levam ao capítulo anterior e ao próximo, e "
            "clicar no título abre a leitura do capítulo inteiro."));
    para(tr("As cenas aparecem em cartões, em até quatro colunas (menos, se a janela for estreita). Cada cartão mostra o "
            "número e o título da cena, a descrição, a data, as palavras, o status, quem está na cena e, no pé, uma "
            "barrinha com a porcentagem de diálogo. Capítulo sem cenas vira um cartão só, com o capítulo inteiro."));
    sub(tr("Sem descrição?"), tr("Se você não escreveu uma descrição, o cartão mostra o começo do próprio texto, em "
                                 "itálico e mais apagado, pra não passar por resumo. O Outline serve mesmo pra quem "
                                 "nunca preenche nada. Se a cena estiver vazia, aparece \"Sem descrição\"."));

    step(5, tr("Ler sem sair do Outline."),
         tr("Clique num cartão de cena pra abrir a leitura do lado direito: o capítulo e a cena, o título, data, "
            "palavras, diálogo e status, e o texto inteiro pra ler. Clique de novo no mesmo cartão, num espaço vazio, "
            "no × ou aperte Esc pra fechar. Trocar de capítulo também fecha."));
    html += helpImage(QStringLiteral("/help/outline/reading.png"), 720);
    para(tr("Pra ler com mais ou menos espaço, arraste a borda esquerda da leitura. A largura fica lembrada. "
            "\"Abrir no editor\" leva direto pra cena, e o \"⋯\" abre o menu dela."));

    step(6, tr("Reorganizar arrastando."),
         tr("Tudo no Outline se move com o mouse:"));
    sub(tr("Mudar a ordem dos capítulos."), tr("Arraste um bloco da régua pro lugar novo. Uma marquinha mostra onde ele "
                                               "vai cair. Perto da borda da régua, ela rola sozinha."));
    sub(tr("Mudar a ordem das cenas."), tr("Arraste um cartão de cena pra outra posição na grade."));
    sub(tr("Levar uma cena pra outro capítulo."), tr("Arraste o cartão da cena até o bloco do outro capítulo, lá na "
                                                     "régua. Ela entra no fim daquele capítulo."));

    step(7, tr("O menu do botão direito."),
         tr("Clique com o botão direito num bloco da régua, num cartão de cena ou no \"⋯\" pra ver as opções:"));
    sub(tr("Ler aqui e Abrir no editor."), tr("Ler abre a leitura dentro do Outline. Abrir no editor leva o editor até o "
                                              "capítulo ou a cena, com o Outline ainda aberto."));
    sub(tr("Abrir no menu de referência."), tr("Abre o capítulo ou a cena no Menu de Referência, pra consultar enquanto "
                                               "escreve outra coisa."));
    sub(tr("Ver diálogos deste capítulo."), tr("Abre a aba Diálogos do Pensário já no capítulo, com todas as falas dele."));
    sub(tr("Status."), tr("Marca o capítulo ou a cena como rascunho, revisado, final (ou sem estágio). A cor da régua "
                          "muda na hora."));
    sub(tr("Ponto de vista de outro personagem."), tr("Marca que aquele trecho é contado por outra pessoa. É a mesma "
                                                      "marca da Linha do Tempo, que usa isso pra desenhar as "
                                                      "ramificações."));
    sub(tr("Renomear e Alterar descrição."), tr("Trocam o título e a descrição. A descrição é a mesma que aparece na "
                                                "Linha do Tempo: mudar num lugar muda no outro."));

    para(tr("Num projeto de roteiro, o Outline fala em sequências em vez de capítulos, com tudo funcionando do mesmo "
            "jeito. O × no canto de cima, ou o botão Outline de novo, fecha a janela."));
    return html;
}

QString HelpPanel::memoriesContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Memórias são trechos de texto que você guarda de lado pra consultar depois — uma "
        "fala marcante, uma descrição que você quer reaproveitar, um detalhe de lore que "
        "surgiu no meio de uma cena e você não quer perder. Diferente do Marcador (que fica "
        "grudado no texto original), a Memória vira um cartão avulso, guardado à parte."));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Pra criar uma, selecione o trecho no editor e escolha \"Adicionar à memória\" no "
        "menu flutuante de seleção, ou aperte Ctrl+Shift+L."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/memories/creation-menu.png' style='text-decoration:none;'>"
        "<img src=':/help/memories/creation-menu.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMemoryCreationMenuThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr("Um popup abre com:"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Destino."),
             tr("Guardar como memória do Projeto (geral) ou de um Personagem específico — "
                "nesse caso, você escolhe qual, numa lista dos personagens já cadastrados no "
                "projeto."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Nome (opcional)."),
             tr("Dê um título pra memória, se quiser. Se deixar em branco, ela aparece "
                "identificada pela fonte de onde veio (ex: \"Memória do Capítulo 3\")."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("Tags."),
             tr("Marque uma ou mais etiquetas livres pra organizar suas memórias — o popup "
                "sugere as tags que você já usou antes no projeto, pra manter consistência."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/memories/creation-dialog.png' style='text-decoration:none;'>"
        "<img src=':/help/memories/creation-dialog.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMemoryCreationDialogThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "A memória guarda também, automaticamente, de onde ela veio (o capítulo, a cena ou o "
        "documento de gaveta), então você sempre sabe o contexto original."));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Pra consultar, abra o Pensário e vá na aba \"Memórias\": lá você filtra entre "
        "memórias do Projeto ou de cada Personagem, e também por tag. Clicar num cartão leva "
        "você até o trecho de origem no editor; o \"×\" no canto do cartão exclui a memória."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/memories/pensario-tab.png' style='text-decoration:none;'>"
        "<img src=':/help/memories/pensario-tab.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMemoryPensarioTabThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/timeline/, montado aqui em HTML.
QString HelpPanel::timelineContent() const
{
    // Reescrita na 2.5 pra Timeline nova (Trilhos, Trança, inspetor, Preencher).
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "A Timeline é a função responsável por organizar a linha do tempo da história. Ela gera "
        "ramificações, conexões, backstories e muito mais conforme você escreve o seu projeto."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Ela se alimenta sozinha do que você já preenche nos capítulos, e o painel mostra a história "
        "como uma mesa de som: cada linha da trama é uma pista, e o capítulo aberto no editor fica marcado. "
        "Vem comigo."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Pra abrir, clique no botão de Timeline na barra lateral (ou use o atalho F3)."));
    html += helpImage(QStringLiteral("/help/timeline/timeline-panel.png"), 680);

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>1- %1</b></p>")
        .arg(tr("A data-base da sua história."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Quando você cria um manuscrito (ou clica com o botão direito nele e escolhe renomear), a folha "
        "tem o campo opcional \"Quando a história começa\". Esse é o marco zero da sua Timeline: a partir "
        "dele, o app sabe distinguir o que é \"a história principal\" do que é \"flashback\". Embaixo do "
        "campo aparece o que o Qenna entendeu da data."));
    html += helpImage(QStringLiteral("/help/timeline/manuscript-data.png"), 420);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "O marco zero da história é importante. Tenha uma data boa em mente. Usando um marcador "
        "não convencional — como uma medição temporal fictícia, textos com números (ex: verão, "
        "1988) e etc. — ela ainda deverá funcionar caso o marcador usado tenha lógica e o "
        "sistema consiga compreender o que se passa antes ou depois do marco zero, mas fica mais "
        "propenso a erros."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Como dev, eu realmente recomendo que seja utilizado um formato de data convencional. "
        "Como Dia/Mês/Ano, Mês/Dia/Ano, Dia/Mês, Mês/Ano, e etc. O sistema funciona de forma "
        "MUITO mais precisa desse modo."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>2- %1</b></p>")
        .arg(tr("Marcador e resumo do capítulo (e da cena)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Ao criar ou editar um capítulo, a folha tem \"Quando se passa\" e \"Resumo\". Preenchendo os dois, "
        "o app cria sozinho o evento daquele capítulo na Timeline, com o resumo como descrição. Embaixo do "
        "marcador aparece o que o Qenna entendeu, e dois atalhos ajudam: um copia o marcador do capítulo "
        "anterior e o outro soma um dia a ele."));
    html += helpImage(QStringLiteral("/help/timeline/chapter-scene-data.png"), 360);
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Se um capítulo tiver cenas separadas (lembra do \"----\"?), cada cena pode ter seu próprio "
        "marcador e resumo. Se você não preencher o da cena, ela herda o do capítulo."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>3- %1</b></p>")
        .arg(tr("História × Flashback: a organização automática."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Aqui está o pulo do gato. Comparando o marcador de cada capítulo/cena com a data-base "
        "do manuscrito, o app decide sozinho onde aquele evento entra:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Se a data é igual ou depois da data-base, vai pra linha \"Narrativa\" (a história andando pra frente)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Se a data é antes da data-base, vai sozinha pra linha \"Flashback\"."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Você não precisa arrastar nada nem escolher trilha manualmente — só escrever a data "
        "certa no capítulo/cena."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>4- %1</b></p>")
        .arg(tr("Ramificações automáticas: quando a história se divide sozinha."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Dentro da trilha \"Narrativa\", o app também percebe sozinho quando a sua história "
        "deixou de ser uma linha só. Três coisas disparam uma ramificação nova:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "— Regressão cronológica: um capítulo/cena com marcador anterior ao do capítulo/cena "
        "que veio antes na leitura, sem virar Flashback (porque ainda está depois da data-base "
        "do manuscrito)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "— Elenco totalmente diferente: mesmo período de tempo, mas nenhum personagem em comum "
        "com o que estava presente até então — sinal de que você pulou pra outro grupo de "
        "personagens."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "— Outro POV: na folha do capítulo ou da cena, \"Este capítulo é de outro POV (não do narrador)\" "
        "aparece quando a obra tem um narrador definido. Marque pra forçar a ramificação mesmo sem os "
        "outros dois sinais."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Uma anomalia isolada não é o bastante — o app espera confirmar o padrão (duas anomalias "
        "parecidas seguidas) antes de criar a ramificação de verdade, pra não reagir a um único "
        "capítulo fora de ordem. Quando as duas ramificações se reencontram (elenco em comum de "
        "novo), o app desenha uma conexão entre elas — nunca funde as linhas. Casos "
        "genuinamente ambíguos (empate entre continuar na linha atual ou retomar outra) abrem um "
        "popup discreto perguntando qual ramificação é a certa; sua escolha fica salva e não "
        "pergunta de novo pro mesmo evento."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Cada ramificação nova ganha uma cor sorteada automaticamente, só pra ficar fácil "
        "distinguir uma da outra de relance."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "E agora, vamos explorar o painel da Timeline de fato."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>5- %1</b></p>").arg(tr("Os Trilhos."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "É o modo de abertura. À esquerda ficam as linhas (clique numa pra focar nela e esmaecer o resto); "
        "em cima, a régua com os capítulos e cenas na ordem de leitura, e o capítulo aberto no editor "
        "marcado com um lápis. Cada evento é uma bolinha com a data e o título. Bolinha vazada é capítulo "
        "sem data. Quando a história pula muito tempo, o salto vem escrito no trilho."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Embaixo, o Elenco: uma faixa por personagem, mostrando em que capítulos cada um aparece. A "
        "divisória entre as linhas e o Elenco se arrasta. Ctrl+roda do mouse (ou Pontos, Títulos e Resumos, "
        "no rodapé) muda quanto cada evento mostra."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>6- %1</b></p>").arg(tr("O evento aberto."));
    html += helpImage(QStringLiteral("/help/timeline/inspector.png"), 680);
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Clique num evento e o painel da direita abre com a data, o resumo, quem aparece e as ligações "
        "(o que vem antes e depois, de onde a linha se separou, onde ela reencontra outra). Dali você abre "
        "o capítulo no editor, edita o evento ou exporta ele como documento. Clique no vazio ou aperte Esc "
        "pra fechar."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>7- %1</b></p>").arg(tr("A Trança."));
    html += helpImage(QStringLiteral("/help/timeline/braid.png"), 680);
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Em cima, a ordem de leitura (como o leitor encontra); embaixo, a ordem da história (quando "
        "aconteceu). Um fio liga cada capítulo às duas. Fio que cruza pra trás é flashback, e fios que caem "
        "no mesmo ponto acontecem no mesmo dia."));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>8- %1</b><br>%2</p>")
        .arg(tr("Busca e filtros."),
             tr("A lupa, no topo, acha um evento pelo nome. Personagem e Lugar deixam em destaque só os "
                "eventos de quem você escolher, ou de onde eles aconteceram, e esmaecem o resto."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>9- %1</b></p>")
        .arg(tr("Criando e editando eventos e linhas do tempo manualmente."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Nem tudo precisa vir do capítulo. Selecione um trecho no editor e use \"Criar evento da linha do tempo\" no "
        "menu de seleção: o evento entra sozinho no capítulo certo. O botão \"+ Evento\", no topo, cria um "
        "evento sem lugar, que fica na faixa Soltos até você arrastá-lo pra uma linha, na altura do capítulo."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Qualquer evento pode ser arrastado pra outra linha. Sua escolha fica valendo (a detecção automática "
        "não desfaz), e o evento aberto mostra que você o moveu, com um Desfazer."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "No ⋯, \"Nova linha manual\" cria uma linha sua, boa pra lore e worldbuilding. Clique com o botão "
        "direito numa linha pra mudar a cor, editar ou excluir. As linhas automáticas (Narrativa, Flashback "
        "e as ramificações) não se excluem: elas voltariam sozinhas."));

    html += QStringLiteral("<p style='margin-bottom:4px;margin-top:12px;'><b>10- %1</b></p>")
        .arg(tr("Preencher: colocando projetos antigos em dia."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Se o seu projeto é de antes da Timeline orgânica existir, provavelmente boa parte dos "
        "seus capítulos e cenas não tem marcador nem resumo preenchido, e sem isso a bolinha "
        "fica vazada. Em vez de abrir capítulo por capítulo, clique em \"capítulos sem data · "
        "Preencher\" no rodapé da Timeline, ou em ⋯ → Preencher datas e resumos."));
    html += helpImage(QStringLiteral("/help/timeline/fill.png"), 680);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "O painel abre na direita, um capítulo por vez, mostrando como ele começa pra você "
        "lembrar quando acontece. Embaixo do marcador aparece o que o Qenna entendeu "
        "(\"→ dia 9\", \"→ 20 anos antes · Flashback\"); em laranja, ele não reconheceu o "
        "marcador, e o capítulo segue a ordem de leitura. Cada campo grava sozinho quando você "
        "sai dele, e \"Salvar e próximo\" (Ctrl+Enter) anda a fila."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Quando a primeira frase do capítulo já diz o tempo (\"cinco dias depois\", \"naquela "
        "mesma noite\"), aparece uma sugestão pronta; um clique aceita. \"igual\" copia o marcador "
        "do capítulo anterior (Ctrl+D) e \"+1 dia\" soma um dia a ele (Alt+↓). Capítulo com cenas "
        "é preenchido inteiro, e as cenas herdam; \"separar cenas\" dá um campo pra cada uma."));

    html += QStringLiteral("<p style='margin-bottom:12px;margin-top:12px;'><b>11- %1</b><br>%2</p>")
        .arg(tr("Outros modos e a Timeline antiga."),
             tr("No ⋯ também ficam Ramificações (uma constelação livre) e Espiral, os modos do motor "
                "antigo. E \"UI Legado\" traz de volta a Timeline anterior inteira, com as trilhas por "
                "personagem, pra quem prefere o jeito antigo. Um botão nela volta pra Timeline nova."));

    html += QStringLiteral("<p style='font-style:italic;color:%1;'><b>%2</b> %3</p>")
        .arg(Theme::textMuted(), tr("Nota do dev:"), tr(
            "A Timeline talvez seja a função que pareça mais complexa dentro do app. É UMA MINA "
            "DE OURO, mas tem uma leve curva de aprendizado para alcançar seu potencial máximo. "
            "Vale a pena tentar entendê-la, especialmente se sua obra exige um bom planejamento "
            "cronológico e consistente."));

    return html;
}

// A capa rápida: a capa feita dentro do Qenna (o Cover Creator externo foi
// descontinuado na 2.0).
QString HelpPanel::coverContent() const
{
    // Reescrito em 08/12/2026: a capa rápida ganhou o Estúdio.
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("A capa do seu livro é feita dentro do próprio Qenna. Ela aparece em três lugares: na folha de Novo projeto, no "
            "Editar projeto e no \"Criar capa\" (clique com o botão direito no card do livro, no Menu Principal)."));
    para(tr("Passe o mouse na capa da folha: ela se divide na diagonal. Em cima fica a CAPA RÁPIDA, que abre o Estúdio; "
            "embaixo, CARREGAR CAPA, pra usar uma capa pronta do seu computador do jeito que ela está."));

    step(1, tr("O Estúdio."),
         tr("A capa fica no meio da janela, grande. À esquerda, o trilho com as gavetas: Modelos, Títulos, Fotos, Texto, "
            "Símbolo, Forma, Anel, Imagem, Ajustes e Camadas. Em cima, desfazer e refazer, \"Salvar como imagem\", Cancelar e "
            "Pronto."));
    html += helpImage(QStringLiteral("/help/capa/studio.png"), 720);

    step(2, tr("Modelos."),
         tr("Cada modelo troca a fonte, a posição e os efeitos do título e do autor, em cima da sua foto: Thriller, "
            "Romance, Fantasia, Literário, Ficção científica, Terror e outros. O texto e o que você já adicionou ficam. "
            "Ctrl + Z desfaz se não gostar."));

    step(3, tr("Estilos de título."),
         tr("A gaveta Títulos mostra estilos prontos, desenhados com o título do seu livro: dourado em arco, entalhado, "
            "neon, letras finas... Um clique troca a fonte, a cor e os efeitos do título (ou do texto escolhido na capa). O "
            "texto e o lugar ficam."));
    html += helpImage(QStringLiteral("/help/capa/title-styles.png"), 720);

    step(4, tr("Mexer em qualquer coisa da capa."),
         tr("Clique num texto, símbolo, forma ou imagem da capa pra escolher. Arraste pra mover (no meio, ele gruda no "
            "centro), puxe as alças pra mudar o tamanho e use a alça de cima pra girar (com Shift, de 15 em 15 graus). As "
            "setas do teclado movem aos pouquinhos, Ctrl + D duplica e Delete apaga."));
    para(tr("Quando um item está escolhido, aparece uma barra em cima dele: fonte, tamanho, cor, negrito, itálico, tudo "
            "maiúsculo, alinhamento e quatro painéis:"));
    sub(tr("Texto."), tr("Entrelinha, espaço entre letras, largura, opacidade e a curva (reto, arco ou tigela)."));
    sub(tr("Acabamento."), tr("Nenhum, Relevo, Entalhe, Laser, Ouro, Prata, Cobre ou Metal na cor do texto, com a força."));
    sub(tr("Forma."), tr("Cor sólida ou degradê, com a segunda cor e a direção."));
    sub(tr("Efeitos."), tr("Contorno, sombra e brilho, cada um com cor, tamanho e distância."));
    html += helpImage(QStringLiteral("/help/capa/finish.png"), 720);
    para(tr("Clicar várias vezes no mesmo ponto passa pro próximo item que está embaixo dele, e dois cliques procuram o "
            "texto. Se o texto ficar com pouco contraste com a foto naquele ponto, o Estúdio avisa e sugere um contorno, uma "
            "sombra ou o degradê."));

    step(5, tr("Fotos e ajustes do fundo."),
         tr("Fotos mostra as fotos dos temas do Qenna, livres de direitos, e \"Do computador\" pra usar uma sua. Também dá "
            "pra fazer uma capa só com uma cor. Em Ajustes ficam o zoom e o foco da foto, os filtros, brilho, contraste, "
            "saturação, temperatura, desfoque, o degradê (embaixo, em cima, os dois ou vinheta), o grão e a moldura."));

    step(6, tr("Adicionar texto, símbolo, forma e imagem."),
         tr("Texto põe uma linha nova (texto, subtítulo, frase de capa, série ou volume). Símbolo tem dezenas de ícones que "
            "ganham cor e acabamento como um texto. Forma põe faixas, molduras, selos e fios. Imagem põe um PNG com fundo "
            "transparente por cima da foto: um brasão, uma assinatura, o selo de uma editora, e pode ser espelhada."));

    step(7, tr("Anel."),
         tr("São 60 ornamentos pra ficar atrás do título, separados por clima: runas, dragão, louros, guirlanda, teia, "
            "relógio, buraco negro... Clique num pra pôr na capa; com um na capa, clicar em outro troca o desenho, e \"Somar "
            "mais um anel\" põe outro junto. No painel Anel você regula o tamanho, a espessura, a quantidade (de folhas, "
            "raios, espadas, o que aquele anel tiver) e o giro, pode fazer ele sumir embaixo e abrir espaço pro título. Em "
            "Acabamento, ouro, prata, cobre ou relevo; em Efeitos, o brilho."));

    step(8, tr("Camadas."),
         tr("A lista de tudo que está na capa, de cima pra baixo, como na capa. Arraste pra mudar a ordem, dois cliques "
            "renomeiam, e dá pra esconder ou travar cada camada. Título e autor não saem da capa, mas podem ser escondidos "
            "aqui."));

    para(tr("O título e o autor da capa são os mesmos do projeto: mudou num, muda no outro. Quer o nome em duas linhas na "
            "capa? Aperte Enter na caixa do texto. A quebra fica só na capa."));
    para(tr("\"Pronto\" guarda a capa (ela é gravada quando você salva o projeto) e, na próxima vez, o Estúdio abre de onde "
            "você parou. \"Salvar como imagem\" baixa a capa em PNG (1600×2400) pra usar fora do Qenna: as fotos e as fontes "
            "são livres de direitos."));
    return html;
}

// Conteúdo escrito pelo usuário em help-panel/create-documents-from-text/,
// montado aqui em HTML.
QString HelpPanel::createDocumentsContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Às vezes você escreve algo no meio de um capítulo — uma descrição, uma fala "
        "marcante, um trecho de worldbuilding solto — e percebe depois que aquilo merece "
        "virar um documento próprio numa gaveta, em vez de ficar perdido no meio do texto. "
        "Pra isso, você não precisa copiar, colar e reescrever nada na mão: o app faz isso "
        "por você."));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Selecione o trecho que quer transformar (pode ser uma frase, um parágrafo, ou "
        "vários parágrafos — com ou sem marcador/comentário aplicado neles, tanto faz) e "
        "escolha \"Criar documento disso...\" no menu flutuante de seleção."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/create-documents/select-menu.png' style='text-decoration:none;'>"
        "<img src=':/help/create-documents/select-menu.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kCreateDocSelectMenuThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "É necessário ter pelo menos uma gaveta criada no projeto — se não tiver nenhuma, o "
        "app avisa e cancela a ação."));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr("Uma janela abre com:"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Nome do documento."),
             tr("Já vem sugerido a partir das primeiras palavras do trecho selecionado (até "
                "8 palavras ou ~48 caracteres), mas você pode mudar livremente."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Gaveta de destino."),
             tr("Escolha em qual gaveta o novo documento vai entrar."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/create-documents/creation-dialog.png' style='text-decoration:none;'>"
        "<img src=':/help/create-documents/creation-dialog.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kCreateDocDialogThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Se a gaveta escolhida for uma gaveta de elemento (Personagens, Cenários ou "
        "Objetos), ao confirmar o app abre em seguida o cadastro do elemento (foto, "
        "apelido/papel, conforme o tipo) antes de finalizar — o documento nasce já com a "
        "ficha certa."));

    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "O texto selecionado vira o conteúdo do documento novo, com os parágrafos "
        "preservados (linhas separadas por quebra dupla viram parágrafos separados). O "
        "trecho original continua no capítulo de onde veio — criar o documento não remove "
        "nem corta nada do texto-fonte, só copia."));

    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Em resumo, essa é uma função inestimável para:"));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Criar personagens, cenários ou outros elementos diretamente do seu texto, sem sair "
        "do seu fluxo."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Gerar documentos de trechos ou passagens importantes da história."));

    return html;
}

// Temas (reescrito na 2.5: painel novo, Criador de Temas novo, crédito das fotos).
QString HelpPanel::themesContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Qenna Writer vem com mais de 500 temas prontos, e você ainda pode criar os seus. "
        "Pra abrir, vá na seção Ambiente da barra de cima e clique em Temas (ou em Configurações → "
        "Aparência → Tema)."));
    html += helpImage(QStringLiteral("/help/themes/theme-panel.png"), 640);

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>1- %1</b></p>").arg(tr("Categorias."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Na coluna da esquerda: Claros, Amarelados, Escuros, Coloridos, Estampados (com foto ou pintura de "
        "fundo) e Animados (com clima na mesa: chuva, neve, cidade, vela...). Embaixo ficam os Favoritos, os "
        "Meus temas e o Dia e noite. A busca no topo acha um tema pelo nome."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>2- %1</b></p>").arg(tr("A grade."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Em cima dela, Tudo, Novidades (os temas desta versão e da anterior) e Últimos usados, e a ordem: a "
        "do Qenna, os mais novos, os mais antigos ou pelo nome. Na ordem do Qenna, as recomendações de cada "
        "categoria vêm primeiro."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>3- %1</b></p>").arg(tr("O tema escolhido."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "À direita, o tema aparece vestindo o app de verdade, nas cenas Escrita, Gavetas e Editor. Arraste a "
        "linha da prévia pra comparar com o tema que você usa agora."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Embaixo do nome vêm o autor do tema, quando ele tem um, e o crédito da foto de fundo (o nome abre a "
        "foto no site de origem). O selo \"Recomendação do desenvolvedor\" marca os favoritos do criador do "
        "Qenna. O coração guarda o tema nos Favoritos."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Contraste diz se o texto fica confortável de ler, e Parecidos com este sugere temas da mesma "
        "família. \"Aplicar\" usa o tema."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>4- %1</b></p>").arg(tr("Criar um tema seu."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Escolha um tema pra começar e clique em \"Personalizar\". Abre o Criador de Temas:"));
    html += helpImage(QStringLiteral("/help/themes/theme-editor.png"), 640);
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "O app ocupa quase o Criador inteiro, e a faixa embaixo guarda os controles. Clique em qualquer "
        "parte do app (fundo, painéis e barras, ícones, folha, título do capítulo, texto, destaque) e a faixa "
        "vira os controles daquilo; as pílulas da esquerda fazem o mesmo sem clicar. Um painel pode ter cor "
        "só dele."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "No Fundo, a aba \"Cor e foto\" põe uma imagem sua, e \"Degradê e grão\" escurece as bordas e dá "
        "textura. Com foto, todo seletor de cor abre com as cores tiradas da imagem, prontas pra clicar."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "\"Antes e depois\" compara com o tema de partida, e Desfazer volta um passo. Salvar grava o tema em "
        "Meus temas. Pelo \"…\" do lado de Personalizar, você exporta um tema seu pra mandar pra alguém, e "
        "\"Importar…\", no pé do painel, traz o tema que alguém te mandou."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>5- %1</b></p>").arg(tr("Dia e noite."));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Em Dia e noite, a troca automática alterna sozinha entre um tema diurno e um noturno, nos horários "
        "que você escolher. Se você aplicar um tema na mão com ela ligada, ela se desliga sozinha: o app não "
        "fica passando por cima de uma escolha sua."));

    return html;
}

// Criador de Mundos (a Enciclopédia): espelho em help-panel/builder/.
QString HelpPanel::builderContent() const
{
    // Reescrito em 08/12/2026 pro Criador de Mundos 3.0 (o de antes era o da 0.18).
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("O Criador de Mundos é onde o seu mundo vira um lugar de verdade: os reinos e cidades, as pessoas, as "
            "facções, os povos, as religiões, os idiomas, os objetos, os sistemas (de magia, de leis, de moeda...) e "
            "os acontecimentos. Cada coisa tem uma ficha, as fichas se ligam umas às outras e tudo anda junto com o ano "
            "do mundo."));
    para(tr("Ele abre pelo botão do Criador de Mundos, na barra da direita (ou na barra de cima, se a da direita "
            "estiver desligada). Este tópico explica a janela e as fichas. Os artigos, as vistas (Família, Facções, "
            "Calendário, Coerência), o mapa e os sistemas têm tópicos próprios, logo abaixo deste na lista."));
    html += helpImage(QStringLiteral("/help/construtor/overview.png"), 720);

    step(1, tr("Os tipos e a lista."),
         tr("A coluna fina da esquerda tem um ícone por tipo: Lugares, Personagens, Facções, Espécies, Religiões, Itens, "
            "Idiomas, Sistemas e Eventos. Clique num tipo e a lista ao lado mostra as fichas dele, com retrato e uma "
            "linha curta embaixo do nome (o ano da morte, a gaveta de onde veio, o subtítulo). A busca no topo da lista "
            "filtra pelo nome."));
    sub(tr("Tudo nasce ali mesmo."), tr("Qualquer tipo se cria no \"+ Novo\" do lado da busca, sem sair do Criador. "
                                       "A ficha nova já abre com o nome selecionado, pronto pra trocar."));
    sub(tr("Personagens, Itens e Eventos são os mesmos do projeto."),
        tr("Não é cópia: é a mesma ficha. Um personagem ou item criado aqui aparece na gaveta também (se o projeto "
           "ainda não tem uma gaveta daquele tipo, ela nasce junto), e trocar o nome aqui troca lá. Se você tem mais "
           "de uma gaveta de personagens, todas aparecem juntas, com o nome da gaveta embaixo; \"abrir na gaveta\" "
           "leva até lá. Um evento novo abre a janela de evento da Linha do Tempo e fica nela também."));
    sub(tr("Lixeira."), tr("Clique com o botão direito numa ficha e escolha \"Mandar pra lixeira\" (ou aperte Delete). "
                           "Com Ctrl ou Shift+clique dá pra escolher várias e mandar todas de uma vez. Nada some de vez: "
                           "o botão \"Lixeira\", embaixo da lista, mostra o que foi pra lá e traz de volta com um clique. "
                           "Personagens e itens voltam pra gaveta com os vínculos deles."));
    sub(tr("Desfazer."), tr("Tirar uma ligação no ×, um período ou uma linha do calendário, ou mandar algo pra lixeira, "
                            "mostra um aviso com \"Desfazer\". O Ctrl+Z faz o mesmo, um passo de cada vez. No mapa do "
                            "mundo real, o Ctrl+Z desfaz o que você fez no mapa."));

    step(2, tr("O cabeçalho da ficha."),
         tr("Em cima, uma faixa com a imagem da ficha, o retrato, o nome, o tipo e uma frase que resume a situação no "
            "ano escolhido: \"Em 316: governado por Ilyra Valdren\", \"Em 316: vive, 15 anos\", \"Acontece neste ano\". "
            "Os nomes nessa frase são links pras fichas deles."));
    para(tr("\"trocar imagem\" abre o recorte: a mesma imagem serve de faixa larga e de retrato redondo (o centro dela). "
            "\"tirar imagem\" tira. Personagem sem foto ganha uma silhueta pintada na cor da facção dele."));

    step(3, tr("Os campos e as ligações."),
         tr("Embaixo do cabeçalho ficam os campos, em seções que mudam com o tipo. Um lugar tem Geografia (fica em, "
            "clima, população), Poder (governo, liderança, governantes, controle, religião oficial), Povos (com as "
            "culturas) e Recursos (economia e forças militares). Um personagem tem Vida (nascimento, morte, espécie, "
            "origem, onde está e estado), Família e Lealdades (facções, fé, mentor). Uma facção tem sede, "
            "liderança e religião, e um evento tem ano, data, lugar, participantes e lados."));
    para(tr("A maioria dos campos é uma ligação com outra ficha: aparece como um nome com um pontinho da cor dela. "
            "Clique no nome pra abrir a ficha. \"+ ligar\" escolhe uma ficha do tipo certo, e o × que aparece com o "
            "mouse em cima tira a ligação."));
    sub(tr("Ligações nos dois sentidos."), tr("Quando você diz que Ilyra governa Valdren, a ficha da Ilyra ganha "
                                              "\"Governa: Reino de Valdren\" sozinha. Isso aparece na seção \"Ligações "
                                              "que o mundo fez sozinho\": ninguém digitou, vem dos campos das outras "
                                              "fichas. Ali também fica \"Mencionado em\", com os artigos que citam o "
                                              "nome dela."));
    sub(tr("Um dado, um lugar só."), tr("Alguns campos são guardados junto com a ficha original, mas se editam ali "
                                       "mesmo: o clima, o governo, as culturas, a economia e as forças militares do "
                                       "território; a origem, onde o personagem está agora, o estado dele e os "
                                       "vínculos de família; o lugar do evento. Mudar no Criador muda na gaveta, no "
                                       "mapa e na Linha do Tempo, e o contrário também."));
    sub(tr("A ficha da gaveta no Visão geral."), tr("Se o personagem ou o item é uma ficha da gaveta, o Visão geral "
                                                   "mostra a própria ficha, e dá pra preencher ali. O que você escreve "
                                                   "aparece no editor também, e vice-versa."));

    step(4, tr("Reinados, lideranças e posses."),
         tr("Governantes, controle de um lugar, liderança de uma facção e quem tem um objeto são períodos: cada um com "
            "um ano de começo e, se já acabou, de fim. A ficha desenha uma barra com todos, na ordem, e um risco no ano "
            "escolhido. Embaixo, a lista com os anos e um \"agora\" em quem está no comando naquele ano. \"+ novo a "
            "partir de 316\" começa um período novo no ano em que você está."));
    html += helpImage(QStringLiteral("/help/construtor/power.png"), 480);

    step(5, tr("A régua do ano."),
         tr("A barra do alto mostra o nome do mundo, o ano escolhido (com a sigla da era, se o calendário tiver eras) e "
            "a régua. Arraste a bolinha, clique num ponto da régua, gire a roda do mouse em cima dela ou use as setas ← "
            "e → (com Shift, de dez em dez). Os risquinhos embaixo da régua são os eventos, e as faixas são os que "
            "duram mais de um ano, como uma guerra."));
    html += helpImage(QStringLiteral("/help/construtor/year.png"), 720);
    para(tr("Tudo segue o ano: quem governa, quem está vivo e com quantos anos, quem controla cada lugar, a população, a "
            "árvore da família, a teia das facções e a legenda embaixo do minimapa. Volte pro ano 310 e as Marcas de Cinza aparecem nas mãos "
            "do Clã Korr; volte pra 316 e elas são de Valdren de novo."));

    step(6, tr("O painel do mundo."),
         tr("Clique no nome do mundo, no canto de cima, pra abrir o painel dele: o nome, o ano de referência e a "
            "população total naquele ano."));
    html += helpImage(QStringLiteral("/help/construtor/world-panel.png"), 440);
    sub(tr("Ano de referência."), tr("É o ano em que os números que você digita valem. A régua abre nele."));
    sub(tr("População."), tr("A barra divide a população do mundo entre os territórios que não ficam dentro de outro, e o "
                             "que sobra é \"Fora desses lugares\". Nos outros anos, os números variam um pouco sozinhos, "
                             "pra cima e pra baixo, e uma guerra pesa onde acontece. Na ficha de cada lugar, a população "
                             "vem com uma linha do tempo pequena, a parte que ela é do lugar de cima e a divisão entre os "
                             "lugares de dentro. Se os de dentro somarem mais gente que o lugar, a Coerência avisa."));

    step(7, tr("Ficha e artigo lado a lado."),
         tr("À direita da ficha fica o artigo, onde você escreve a história e a lore daquela coisa (o tópico \"Criador: "
            "artigos\" explica tudo dele). A divisória entre os dois se arrasta, e dois cliques nela voltam ao meio a "
            "meio."));

    step(8, tr("Avisos na ficha."),
         tr("Se alguma coisa na ficha não bate (alguém governando depois de morrer, um personagem num capítulo que se "
            "passa antes de ele nascer), um aviso aparece no alto dela, com \"abrir Coerência\" e \"É de propósito, "
            "ignorar\". O número do lado da aba Coerência conta quantos avisos estão abertos no mundo todo."));

    para(tr("O Criador grava sozinho, logo depois que você para de digitar. Os dados do mundo ficam no arquivo world.json, "
            "e as imagens na pasta world-images, dentro da pasta do projeto."));
    return html;
}

// Os outros tópicos do Criador de Mundos (08/12/2026): artigos, vistas, mapa e sistemas.
// Lousa (tópico novo em 08/12/2026).
QString HelpPanel::lousaContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("A Lousa é um quadro sem fim pra pensar a história do jeito que a cabeça pensa: post-its, fichas, fotos, "
            "personagens e documentos espalhados, ligados por linhas, agrupados em áreas e rabiscados à mão. Abra pelo "
            "botão Lousa, na barra da esquerda. Tudo grava sozinho: não precisa salvar."));
    html += helpImage(QStringLiteral("/help/lousa/board.png"), 720);

    step(1, tr("Várias lousas."),
         tr("Clique no nome da lousa, no canto de cima à esquerda, pra trocar de lousa, criar uma nova, renomear ou excluir. "
            "Do lado ficam desfazer e refazer (até 50 passos). Uma lousa vazia oferece três modelos pra começar: Arco da "
            "História (os três atos, com os pontos de virada), Mapa de Personagens (protagonista, antagonista, mentor, "
            "aliado...) e Construção de Mundo (geografia, poder, cultura, história)."));

    step(2, tr("Pôr coisas no quadro."),
         tr("A barra de baixo tem tudo o que vai pro quadro:"));
    sub(tr("Post-it, Comentário e Texto."), tr("O post-it é o cartão de ideia, com título e texto (Ctrl+N). O comentário "
                                               "é uma nota menor (Alt+C). Texto é texto solto no quadro, sem cartão "
                                               "(Ctrl+T, ou dois cliques no fundo)."));
    sub(tr("Imagem, Símbolo e Adesivo."), tr("Imagem põe uma foto (Ctrl+G); dá pra arrastar ou colar um arquivo direto no "
                                             "quadro, e um PNG de fundo transparente vira adesivo. Símbolos e adesivos vêm "
                                             "prontos, e os PNGs que você usar ficam guardados pra qualquer projeto."));
    sub(tr("Personagem e Documento."), tr("Põem no quadro um personagem ou um documento do seu projeto (Ctrl+H pra "
                                          "documento de gaveta, Ctrl+Shift+C pra personagem), inclusive capítulos. Dois "
                                          "cliques abrem no editor."));
    sub(tr("Caneta e Esboço."), tr("Desenham à mão livre por cima do quadro, com cor e espessura. O estabilizador deixa o "
                                   "traço mais liso: quanto maior, mais o traço vem atrás da caneta. Esc sai da caneta."));
    para(tr("Cada cartão tem a sua barra quando é escolhido: cor, formato (post-it, ficha pautada, folha arrancada, foto...), "
            "com o que ele fica preso (alfinete, fita, clipe, grampo, cantoneiras) e a borda. Arraste a bolinha de cima pra "
            "girar, o canto pra mudar o tamanho da letra e a lateral pra mudar a largura do texto."));

    step(3, tr("Ligar."),
         tr("Arraste o alfinete de um cartão até outro pra ligar os dois, ou use Ligar na barra de baixo e clique num cartão "
            "e depois no outro. Dois cliques na linha dão um nome a ela (\"traiu\", \"é filho de\"). Segurar um post-it em "
            "cima de uma linha por um segundo transforma ele numa parada da linha. A linha pode ser reta ou em curva, e "
            "ganha a cor que você quiser."));

    step(4, tr("Áreas."),
         tr("Área marca um pedaço do quadro com tudo o que está dentro: arrastar a barra de cima dela leva o conteúdo junto. "
            "Dê um nome e uma cor. O botão Áreas, no canto de baixo (ou a tecla F), lista todas e leva até elas."));
    sub(tr("Uma área vira gaveta."), tr("Escolha uma área e use \"Exportar a área para uma gaveta\" (Ctrl+D): os post-its "
                                        "e comentários dela viram documentos numa gaveta nova, com o nome da área. Post-it "
                                        "sem título ganha o nome das primeiras palavras dele."));

    step(5, tr("Andar pelo quadro."),
         tr("Arraste o fundo pra mover e use a roda do mouse pra aproximar e afastar. Ctrl+0 mostra tudo. O minimapa, no canto "
            "de baixo, leva até qualquer ponto com um clique. Ctrl+F busca um cartão pelo texto: Enter vai pro próximo, "
            "Shift+Enter volta."));

    step(6, tr("Escolher, arrumar e guardar."),
         tr("Shift+clique marca mais de um cartão, e segurar Shift+S vira um pincel que marca tudo o que o mouse tocar. Com "
            "vários marcados, dá pra alinhar e espaçar igual. Ctrl+X e Ctrl+V recortam e colam onde o mouse está."));
    sub(tr("Nada se perde."), tr("Delete não apaga: guarda o cartão em Guardados, no canto de baixo, de onde ele volta pro "
                                 "quadro com um clique. Shift+Delete apaga de vez, e Ctrl+Z desfaz enquanto a lousa "
                                 "estiver aberta."));

    step(7, tr("Exportar como imagem."),
         tr("O botão de exportar, no canto de cima, salva a lousa como imagem: a lousa toda ou só o que está na tela, com o "
            "fundo e os cartões ou com fundo transparente, no tamanho que você escolher."));

    para(tr("O ponto de interrogação, no canto de cima, abre a lista de atalhos da Lousa a qualquer hora."));
    return html;
}

QString HelpPanel::mesaContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("A Mesa fica guardada em cima da janela, atrás da barra de ferramentas. Puxe a barra pra baixo e ela vem junto: "
            "um tampo com as suas notas e fotos, e a lista do que você mexeu por último. É o lugar do recado rápido, sem "
            "sair da página. Cada projeto tem a sua mesa, e tudo grava sozinho."));
    html += helpImage(QStringLiteral("/help/mesa/desk.png"), 720);

    step(1, tr("Puxar e guardar."),
         tr("Clique num vazio da barra de ferramentas (entre os botões) e arraste pra baixo. Passou da metade da janela, pode "
            "soltar: ela fica. Antes disso, ela sobe de volta. Com o mouse na barra aparece um puxador embaixo dela, que "
            "abre com um clique ou arrastando. Dois cliques no vazio da barra e a tecla F10 fazem o mesmo."));
    sub(tr("Pra fechar."), tr("Com a Mesa aberta, dê um puxão pra baixo, como naquelas gavetas que fecham sozinhas: ela solta "
                              "a trava e sobe. Também vale empurrar a barra pra cima, apertar F10 ou Esc."));
    sub(tr("Barra de pé ou escondida."), tr("Com a barra de ferramentas na lateral, ou no modo focado, a Mesa desce sozinha do "
                                            "topo com F10, e o puxador fica na beirada dela."));

    step(2, tr("Notas."),
         tr("Clique num dos bloquinhos do canto pra pôr uma nota nova, ou arraste uma folha dele até onde quiser. Um "
            "clique na nota já escreve; arrastar por qualquer ponto muda ela de lugar; o canto de baixo muda o tamanho. "
            "Ctrl+V cola um texto como nota."));
    sub(tr("Texto solto."), tr("Dois cliques num vazio do tampo escrevem direto na mesa, sem papel, como um título ou um lembrete "
                               "grande. A barrinha dele troca a cor, a fonte, o negrito e o itálico; a bolinha de cima gira e "
                               "o canto muda o tamanho da letra. Texto que fica vazio some sozinho."));
    sub(tr("Várias de uma vez."), tr("Segure Shift (ou Ctrl) e clique nas notas, fotos e textos que quiser: todas ficam marcadas, "
                                     "andam juntas quando você arrasta uma delas e vão juntas pra lixeira com Delete."));
    sub(tr("Espaço sem fim."), tr("O tampo não acaba na beirada da janela. Segure num vazio da mesa e arraste pra andar por "
                                  "ele, como quem empurra os papéis pro lado. A rodinha do mouse fora das notas também anda "
                                  "(com Shift, pros lados), e o botão do meio arrasta até por cima de uma nota. Longe do "
                                  "começo, aparece em cima o botão \"Voltar ao começo\"."));
    sub(tr("A barra da nota."), tr("Aparece quando a nota é escolhida. Muda a cor e o estilo (formato, presilha, borda e cor, os "
                                   "mesmos da Lousa, com a opção de usar nos próximos), guarda a nota no Pensário ou leva pra "
                                   "Lousa. As duas mudanças podem ser desfeitas no aviso que aparece embaixo."));
    sub(tr("Cores suas."), tr("A paleta na barra da nota abre o seletor: qualquer cor serve, e ela aparece na nota enquanto você "
                              "escolhe. Pra ter um bloquinho inteiro de outra cor, clique nele com o botão direito. As notas "
                              "novas dele já nascem assim, e \"Restaurar padrão\" devolve a cor original."));
    sub(tr("O alfinete."), tr("Faz a nota aparecer na mesa de todos os projetos, com um pino dourado. Serve pra lista de "
                              "compras, pro telefone do revisor, pra frase que você não quer esquecer."));
    sub(tr("Jogar fora."), tr("Delete manda a nota pra lixeira da Mesa, que aparece no canto de cima quando tem alguma coisa "
                              "dentro. De lá ela volta com um clique. Só \"Esvaziar a lixeira\" apaga de vez. Ctrl+Z e Ctrl+Y "
                              "desfazem e refazem."));

    step(3, tr("Fotos."),
         tr("O botão acima dos bloquinhos põe uma imagem na mesa como foto revelada. Também dá pra arrastar o arquivo pra cima "
            "da barra fechada (a Mesa abre pra receber) ou colar com Ctrl+V. Dois cliques mostram a foto grande, um clique "
            "embaixo escreve a legenda, e a presilha pode ser fita adesiva, clipe ou nenhuma. Com a foto escolhida, a "
            "bolinha em cima dela gira (com Shift, de 15 em 15 graus; dois cliques na bolinha endireitam)."));
    sub(tr("Adesivos."), tr("PNG com fundo transparente entra como adesivo: a figura solta, sem papel, com um recorte branco em "
                            "volta, igual aos da Lousa. Gira pela bolinha, muda de tamanho pelos cantos e pode ser espelhado. "
                            "\"Virar adesivo\", na barrinha da foto, faz o mesmo com qualquer imagem, e \"Virar foto revelada\" "
                            "desfaz."));

    step(4, tr("Recentes."),
         tr("A lista da direita junta, por dia, o que você fez por último no projeto: capítulos, cenas e livros novos, "
             "fichas e documentos das gavetas, eventos da Timeline, o que nasceu no Criador de Mundos, marcadores, "
             "comentários, notas do Pensário, trechos guardados, ganchos, lembretes, termos do glossário e post-its "
             "da Lousa. Os filtros de cima separam: Novos é o que foi criado, Marcações são os marcadores e comentários, e "
             "Notas é o que está no Pensário."));
    sub(tr("Clicar leva até lá."), tr("A Mesa sobe e o Qenna abre o lugar: o trecho no texto, a nota no Pensário, o evento na "
                                      "Timeline."));
    sub(tr("Arrastar vira nota."), tr("Solte um item da lista no tampo e ele vira uma nota com uma etiqueta embaixo, que diz "
                                      "de onde veio. Clicar na etiqueta volta pra origem."));
    sub(tr("Abrir e recolher a lista."), tr("A Mesa chega com a lista guardada no botão Recentes, no canto de cima, pra sobrar "
                                            "espaço. Um clique abre; o botão no canto dela recolhe de novo. Nota solta em cima "
                                            "da lista chega pro lado sozinha."));
    sub(tr("O que entra na lista."), tr("Muita coisa já tinha data, então a lista vem cheia até em projeto antigo. Livros, capítulos, "
                                         "cenas, documentos das gavetas, eventos da Timeline e post-its da Lousa não guardavam "
                                         "a data: só entram os criados a partir desta versão. Ficam de fora os diálogos e "
                                         "o que chega de uma vez numa importação."));

    step(5, tr("O tampo."),
         tr("O botão no canto de cima troca a mesa: madeira, a cor do tema, couro ou um dos fundos da Lousa (pontos, grade, "
            "caderno, liso, cortiça e lousa branca). \"Outra cor\" pinta o tampo da cor que você quiser. A escolha vale pra "
            "todos os projetos."));
    para(tr("O ponto de interrogação, no canto de cima, mostra o passo a passo da Mesa a qualquer hora."));
    return html;
}

QString HelpPanel::screenplayContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("O Qenna escreve roteiro no formato da indústria: Courier, uma coluna de 60 caracteres e cada linha no lugar "
            "do seu elemento (cena, ação, personagem, diálogo...). Você digita e ele arruma. O resto do app continua "
            "igual: gavetas, Criador, Lousa, Linha do Tempo e Outline funcionam do mesmo jeito."));

    step(1, tr("Criar um roteiro."),
         tr("No Novo projeto, em \"É um\", escolha Roteiro. O tipo é escolhido ali, na criação do projeto."));
    sub(tr("Trazer um roteiro que já existe."),
        tr("Escrevia em outro programa? Logo embaixo de Roteiro, \"escolher arquivo\" traz um arquivo Fountain (.fountain). "
           "Antes de criar, o Qenna mostra quantas cenas e personagens achou. Cada seção do arquivo vira uma sequência, "
           "cada cabeçalho vira uma cena, e quem tem duas falas ou mais vira personagem na gaveta."));

    step(2, tr("Os seis elementos."),
         tr("Cada linha do roteiro é um destes, e o Qenna põe cada um no seu lugar da página:"));
    sub(tr("Cena."), tr("O cabeçalho que abre a cena, como \"INT. LANCHONETE - NOITE\". Começa com INT., EXT., INT./EXT., "
                        "I/E, EST., INTERNA ou EXTERNA."));
    sub(tr("Ação."), tr("O que se vê e se ouve: a descrição, de margem a margem."));
    sub(tr("Personagem, Parênteses e Diálogo."), tr("O nome de quem fala, mais pro meio da página; embaixo, entre "
                                                     "parênteses, como a fala é dita, e depois a fala, numa coluna mais "
                                                     "estreita."));
    sub(tr("Transição."), tr("\"CORTA PARA:\", \"FUSÃO:\" e afins, encostada na margem da direita."));
    para(tr("Cena, Personagem e Transição ficam em caixa alta sozinhos: pode digitar em minúsculas. No roteiro, o "
            "espaçamento e o alinhamento do projeto não valem, porque cada linha segue o seu elemento."));

    step(3, tr("Trocar de elemento pelo teclado."),
         tr("Tab troca o elemento da linha pelo próximo da lista (Cena, Ação, Personagem, Diálogo, Parênteses, "
            "Transição), e Shift+Tab volta pro anterior."));
    sub(tr("Enter já sabe o que vem depois."),
        tr("Depois de uma Cena vem Ação; depois de um Personagem, o Diálogo; depois do Diálogo, Ação; depois dos "
           "Parênteses, o Diálogo; depois de uma Transição, uma Cena nova. Se o Enter abriu um elemento que você não "
           "queria, outro Enter na linha vazia troca ela pra Ação."));
    sub(tr("Parênteses."), tr("Digitar \"(\" no começo de uma fala vazia troca a linha pra Parênteses."));
    sub(tr("Em que elemento estou?"),
        tr("O canto direito da faixa do título, em cima da folha, mostra o elemento da linha do cursor e, embaixo, pra "
           "onde o Enter, o Tab e o Shift+Tab levam. Com a janela estreita, fica só o nome do elemento."));

    step(4, tr("O Qenna reconhece o que você digitou."),
         tr("Dá pra escrever tudo como Ação e deixar o Qenna arrumar ao sair da linha (com Enter, clique ou setas):"));
    sub(tr("Cena."), tr("Uma linha que começa com INT., EXT. ou os outros prefixos vira cabeçalho de cena."));
    sub(tr("Personagem."), tr("Uma linha curta toda em maiúsculas, como \"CIDA\" ou \"MOTOBOY\", vira o nome de quem "
                              "fala. O nome de quem já falou é reconhecido mesmo se for comprido. Uma linha que termina "
                              "em pontuação, como \"BUM!\", continua sendo ação."));
    sub(tr("Transição."), tr("\"CORTA PARA:\" e as outras transições conhecidas, ou uma linha curta em maiúsculas que "
                             "termina em dois-pontos."));

    step(5, tr("Autocompletar."),
         tr("Com o cursor no fim da linha, o Qenna oferece o resto enquanto você digita. Setas escolhem, Enter ou Tab "
            "aceitam, e Esc fecha a lista."));
    sub(tr("Personagem."), tr("As primeiras letras já mostram os personagens do projeto, com o nome completo do lado, "
                              "e quem já falou no documento."));
    sub(tr("Cena."), tr("Primeiro INT. e EXT.; depois do prefixo, os locais que você já usou no roteiro inteiro, com "
                        "quantas cenas cada um tem; depois do \" - \", a hora do dia (DIA, NOITE...)."));

    step(6, tr("Sequências e cenas."),
         tr("Num projeto de roteiro, a gaveta de Manuscritos fala em sequências em vez de capítulos: \"Nova sequência\" "
            "(Ctrl+Shift+N) cria uma, e \"Roteiro inteiro\" abre todas em ordem no editor. Cada cabeçalho de cena começa "
            "uma cena nova sozinho, e o nome da cena na gaveta é o próprio cabeçalho. Por isso o roteiro não usa o "
            "---- nem o botão Nova cena: escrever um INT. ou EXT. já basta."));

    step(7, tr("Páginas e minutos."),
         tr("Num roteiro, o Contador já começa com as páginas na frente e as palavras do lado, e as páginas vêm com o "
            "tempo de tela (\"Páginas · ~12 min\"): uma página no formato padrão dá mais ou menos um minuto de filme. "
            "As páginas são contadas do mesmo jeito que o PDF exportado, e a conta se refaz logo depois que você para de "
            "digitar. Dá pra trocar o que aparece nos espaços do Contador como em qualquer projeto."));

    step(8, tr("O breakdown, nas Estatísticas."),
         tr("Num roteiro, o painel de Estatísticas ganha a seção Roteiro, no topo, com um resumo (cenas, páginas e falas) "
            "e três vistas:"));
    sub(tr("Elenco."), tr("Cada personagem com o número de falas e as cenas em que fala. Clicar num nome leva pra tira "
                          "de cenas com as cenas dele acesas."));
    sub(tr("Cenas."), tr("A tira de produção: cada cena com o número, o cabeçalho, o tamanho em oitavos de página e quem "
                         "fala nela, nas cores de praxe pra interna ou externa, de dia ou à noite. Clicar numa cena abre "
                         "ela no editor."));
    sub(tr("Locais."), tr("Cada local com o número de cenas, quantas de dia e quantas à noite."));

    step(9, tr("Exportar."),
         tr("Num roteiro, os formatos na frente são PDF, DOCX e Fountain; ODT e EPUB ficam no \"Mais\"."));
    sub(tr("PDF e DOCX no formato da indústria."),
        tr("Courier 12, página Carta, margem larga à esquerda, página de rosto com \"Escrito por\" e número de página no "
           "canto. O nome de quem fala e o cabeçalho de cena nunca ficam sozinhos no pé da página. O contato da página "
           "de rosto vem dos dados do autor."));
    sub(tr("Numerar as cenas."), tr("No lugar do formato de editora, a chave \"Numerar as cenas\" põe o número de cada "
                                    "cena nas margens, como no roteiro de filmagem, seguindo a ordem do roteiro "
                                    "inteiro."));
    sub(tr("Fountain."), tr("O roteiro em texto puro, que abre em outros programas de roteiro. Leva só o manuscrito: "
                            "as gavetas ficam de fora."));

    para(tr("Os atalhos do roteiro também estão no tópico Atalhos de teclado."));
    return html;
}

QString HelpPanel::criadorMapContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("O mapa do seu mundo mora dentro do Criador de Mundos, mas sem roubar a cena: no dia a dia ele é um minimapa no "
            "canto, e cresce quando você pede. São três degraus: o minimapa, a Mesa do cartógrafo e a Edição. Se o mundo "
            "for uma galáxia, o Criador muda de cara (passo 6)."));

    step(1, tr("Criar ou trocar o mapa."),
         tr("O botão com o nome do mapa fica no canto de cima, à direita das abas. Clique pra trocar de mapa ou criar outro. "
            "Num mundo sem mapa, ele diz \"Criar mapa\": uma galáxia se cria ali mesmo, e um mapa de terra abre a janela Novo mapa do Mapa. Sem "
            "mapa, a ficha de um lugar mostra \"ver no mapa\" em vez do minimapa."));

    step(2, tr("O minimapa."),
         tr("Fica embaixo da lista, na coluna da esquerda, e acompanha a ficha aberta: mostra onde fica o lugar, de onde vem o "
            "personagem ou onde o evento aconteceu (o título muda com isso). Embaixo dele, o nome do lugar e a frase dele no "
            "ano escolhido, como \"governado por Ilyra Valdren\". Clique num território pra o mapa voar até ele."));
    html += helpImage(QStringLiteral("/help/construtor/minimap.png"), 345);
    sub(tr("Os botões do cabeçalho."), tr("O olho escolhe a vista do mapa (Completo, Atlas, Tinta e as outras de arte) só pro "
                                          "Criador, sem mudar a do Mapa grande. A seta leva o minimapa pro canto de cima ou "
                                          "de volta pra baixo da lista. Expandir e Edição são os próximos degraus."));
    sub(tr("O tamanho."), tr("Arraste o canto do minimapa pra mudar a largura e a altura juntas. Dois cliques voltam ao "
                             "tamanho padrão."));
    sub(tr("A bússola."), tr("A rosa dos ventos gira junto com o mapa, pra você saber de relance o que fica ao norte. "
                             "Arraste em volta dela pra girar o mapa, e um clique devolve o norte pra cima."));

    step(3, tr("A Mesa do cartógrafo."),
         tr("Expandir (ou a aba Mapa) transforma o Criador numa mesa de cartógrafo: o mapa grande ocupa a janela, a lista "
            "flutua por cima dele (a setinha recolhe e mostra) e a ficha fica encaixada à direita, com a faixa, o artigo em cima "
            "e os campos embaixo. A divisória entre artigo e campos se arrasta, e dois cliques voltam ao tamanho padrão."));
    html += helpImage(QStringLiteral("/help/construtor/cartographer.png"), 720);
    para(tr("A barra em cima do mapa tem Explorar, Terreno, Territórios, Construções e Nomes. Com Explorar, clicar num "
            "território abre a ficha dele ao lado. As outras abrem o Mapa grande já com aquela ferramenta na mão. Embaixo, "
            "\"Voltar ao minimapa\", Edição e Vista."));
    sub(tr("Pintar."), tr("A gota, no cabeçalho do minimapa e embaixo do mapa na Mesa, pinta cada território com a cor de um dado "
                          "da ficha dele: Controle, Religião oficial, Povos, Idiomas ou um dos seus sistemas. O controle e os "
                          "sistemas seguem a régua do ano: arraste pra 310 e as Marcas de Cinza ficam com a cor do Clã Korr. "
                          "Dois valores no mesmo lugar viram listras, e um lugar sem o dado fica apagado."));
    para(tr("Na Mesa, a legenda diz de quem é cada cor e em quantos territórios ela aparece. Passe o mouse numa linha pra destacar "
            "só aquela cor, e clique pra abrir a ficha. O ×, o Esc ou \"Nada, só o mapa\" param de pintar. A escolha fica "
            "guardada em cada projeto."));
    sub(tr("O mapa que acende sozinho."), tr("Abra a ficha de um sistema ou de uma religião e o mapa mostra onde ela vale, sem você "
                                             "escolher nada. Nos sistemas, os lugares que ficam dentro de um lugar onde ele vale "
                                             "aparecem mais claros."));

    step(4, tr("Edição."),
         tr("O lápis de Edição, no minimapa ou na Mesa, abre o Mapa na janela dele, com todas as ferramentas de pintar terreno, "
            "desenhar territórios, construir e exportar. É lá que o mapa se edita. Ao voltar pro Criador, ele já mostra o que "
            "mudou. O tópico Mapa, nesta mesma lista, explica cada ferramenta."));

    step(5, tr("Territórios e lugares."),
         tr("Cada território do mapa pode ser ligado a um Lugar do Criador. Ligado, clicar nele abre a ficha, e a ficha mostra "
            "ele no minimapa."));

    step(6, tr("Quando o mundo é uma galáxia."),
         tr("Com um mapa galáctico ativo, os Lugares viram uma árvore: territórios, e dentro deles os mundos que fazem parte da "
            "história. Lugares do projeto que não estão em nenhum astro ficam em \"Fora da galáxia\". No alto da ficha, a faixa "
            "mostra a galáxia, o sistema (a estrela e os mundos em fila) ou o mundo girando."));
    html += helpImage(QStringLiteral("/help/construtor/galaxy-strip.png"), 720);
    sub(tr("Ver de perto."), tr("Num mundo, \"Ver de perto\" (ou a roda do mouse na faixa, ou puxar a borda dela) abre a "
                                "faixa até a janela inteira, com o planeta no centro. Arraste pra girar e inclinar, a roda "
                                "aproxima, Shift + arrastar anda, e Esc ou Afastar volta. A fileira embaixo leva aos "
                                "vizinhos, e a Página do lado mostra o artigo e a ficha. \"Abrir mundos sempre de perto\" "
                                "faz isso virar o padrão."));
    sub(tr("As ferramentas de perto."), tr("A barra da esquerda tem Aparência (tipo, anéis e \"Outra cara\", que redesenha "
                                           "continentes e nuvens), Luas (\"+ Lua\"; arraste a lua pra mudar a órbita), "
                                           "Construções (escolha e clique na órbita), Lugares (\"+ Lugar no mundo\"; arraste o "
                                           "alfinete) e Ficha técnica (os números do mundo em volta dele). Num sistema, "
                                           "Estrela e Planetas: arraste um planeta pra trocar a ordem das órbitas. Ctrl + Z "
                                           "desfaz."));
    sub(tr("A aba Galáxia."), tr("Mostra o Mapa Galáctico inteiro, embutido no Criador: girar, aproximar, entrar nos "
                                 "sistemas e ligar o tráfego, sem sair da janela."));
    html += helpImage(QStringLiteral("/help/construtor/galaxy-tab.png"), 720);

    step(7, tr("Pintar territórios e proclamar mundos."),
         tr("\"Novo território\" cria o território e já entrega o pincel: pinte na galáxia, e os sistemas que ficam dentro "
            "da mancha entram nele. Pintar por cima de outro território tira dele. O pincel também aparece na faixa, na ficha "
            "do território, na linha dele na árvore e no clique com o botão direito."));
    para(tr("A galáxia vem cheia, mas nem todo mundo dela precisa fazer parte da sua história. Quando um território abraça "
            "sistemas novos, abre a janela de escolher mundos: clique nos que fazem parte da história e confirme. Isso é "
            "proclamar. Só os proclamados viram ficha e aparecem na árvore. Os outros continuam lá, dentro do território, "
            "e aparecem desfocados na faixa: \"Está no mapa, mas não na sua história.\" A ficha deles tem \"Proclamar\" pra "
            "trazer depois."));
    sub(tr("Escolher mundos e Perguntar a cada pincelada."), tr("\"Escolher mundos\" abre a janela de novo a qualquer hora. "
                                                                 "Com \"Perguntar a cada pincelada\" desligado, o Criador "
                                                                 "não interrompe: só junta os sistemas novos num aviso "
                                                                 "pra você escolher depois."));
    sub(tr("Tirar da história."), tr("Tira um mundo da história sem perder nada: o que você escreveu na ficha continua no "
                                     "projeto."));
    return html;
}

QString HelpPanel::criadorSystemsContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("Sistemas são as regras do seu mundo: como a magia funciona e quanto custa, quem herda o trono, o que vale "
            "como moeda, até onde vai a tecnologia, o que a fé exige. Eles moram no Criador de Mundos, no tipo Sistemas da "
            "coluna da esquerda, e cada um tem uma ficha e uma coluna de regras."));
    html += helpImage(QStringLiteral("/help/construtor/system.png"), 720);

    step(1, tr("Criar um sistema."),
         tr("Em Sistemas, clique em \"+ Novo\". Dê um nome e escolha a área. São doze: Magia, Política, Religião, "
            "Sociedade, Economia, Militar, Tecnologia, Cosmologia, Organização/Facção, Linhagem, Mitologia e Outro. A área "
            "decide o espectro e o modelo de regras."));
    html += helpImage(QStringLiteral("/help/construtor/system-new.png"), 720);
    para(tr("Com \"Começar com o modelo\" marcado, o sistema já nasce com seções e regras prontas, cada uma com perguntas "
            "pra guiar (de onde vem o poder? quem pode usar? o que custa?). As perguntas aparecem dentro de cada regra vazia "
            "e somem quando você escreve. O modelo aparece do lado antes de você criar. Tudo dá pra renomear, mover ou "
            "apagar depois."));
    para(tr("Religiões continuam no tipo Religiões. Um sistema da área Religião descreve as regras da fé: o clero, o "
            "dogma, as punições."));

    step(2, tr("Área e espectro."),
         tr("No alto da ficha, a área do sistema. Clique nela pra trocar: trocar a área não mexe nas regras que você já "
            "escreveu."));
    html += helpImage(QStringLiteral("/help/construtor/system-areas.png"), 420);
    para(tr("Embaixo, o espectro da área, com pontos de um extremo ao outro (na Magia, de Soft a Hard; na Política, de "
            "Anarquia a Totalitarismo). Escolha onde o seu sistema fica. A ficha explica o ponto escolhido e mostra o que ele "
            "favorece e o que ele exige na história, três de cada. \"Ver os 10 de cada\" mostra a lista inteira."));

    step(3, tr("No mundo e nas pessoas."),
         tr("Os campos ligam o sistema ao resto do mundo:"));
    sub(tr("Surge em e Deixa de valer."), tr("Os anos em que o sistema começa e termina. Fora desse período, ele aparece "
                                             "tracejado no Perfil do mundo."));
    sub(tr("Vale em."), tr("Os lugares onde ele vale. Vazio quer dizer o mundo todo."));
    sub(tr("Pela ficha do lugar."), tr("Todo lugar tem uma seção Sistemas, com os que valem ali, separados por área, os que vêm do lugar "
                                       "de cima e os que valem no mundo todo. Clique num deles pra ler as regras. \"+ ligar "
                                       "sistema\" liga um que já existe ou cria outro na hora, e o × desliga."));
    sub(tr("Quem pode."), tr("As espécies que podem usar. Se alguém de outra espécie usar, a Coerência avisa."));
    sub(tr("Depende de."), tr("Outros sistemas em que ele se apoia."));
    sub(tr("Quem usa, Quem controla e Fé ligada."), tr("Os personagens que usam o sistema (o nome do campo muda com a área: "
                                                       "Praticantes, Herdeiros, Clero...), as facções que controlam e a "
                                                       "religião ligada a ele."));
    para(tr("O cabeçalho resume tudo no ano escolhido: onde vale, há quanto tempo e quantas pessoas usam."));

    step(4, tr("As regras."),
         tr("A coluna da direita, em Regras, é o código do sistema, organizado como uma lei: seções numeradas em romano (I, "
            "II, III), regras em artigos (Art. 1, Art. 2) e sub-regras (1.1, 1.2). A numeração segue sozinha."));
    sub(tr("Escrever."), tr("Clique no título ou no texto de uma regra e escreva ali mesmo."));
    sub(tr("Criar."), tr("\"+ Regra\" e \"+ Seção\", no fim da coluna. Com o mouse em cima de uma regra aparecem os "
                         "atalhos dela: \"+ abaixo\" cria uma regra logo depois, e \"+ dentro\" cria uma sub-regra."));
    sub(tr("Mover e apagar."), tr("Subir e Descer mudam a ordem. Apagar manda a regra (ou a seção, com as regras dela) pra "
                                  "lixeira, com um \"Desfazer\" na hora."));
    sub(tr("Segredo."), tr("Uma regra pode ser segredo: a exceção que só a Ordem conhece, por exemplo. Ela aparece hachurada "
                           "e some no modo \"Como o leitor vê\" e na bíblia exportada."));
    para(tr("A chave no topo da coluna troca entre Regras e Artigos: o sistema também tem artigos livres, como qualquer "
            "ficha."));

    step(5, tr("No manuscrito."),
         tr("Uma regra pode mostrar onde ela aparece no livro. No editor, selecione um trecho e escolha \"Salvar como menção "
            "ao sistema\": dá pra ligar ao sistema todo ou a uma regra. Embaixo da regra aparece \"1 trecho no "
            "manuscrito\", e a ficha junta todos na seção No manuscrito."));

    step(6, tr("O Perfil do mundo."),
         tr("A aba Perfil do mundo mostra as doze áreas, uma por linha, cada uma com o seu espectro. Cada sistema seu é um "
            "ponto no lugar dele. Assim dá pra ver de longe o tipo de mundo que você está criando: magia suave, economia "
            "liberal, tecnologia medieval. Áreas sem sistema têm um \"+ criar\" pra começar."));
    html += helpImage(QStringLiteral("/help/construtor/world-profile.png"), 720);
    para(tr("O ponto fica tracejado quando o sistema ainda não existe ou já deixou de valer no ano escolhido na régua."));

    para(tr("Os sistemas ficam no arquivo construtor.json, o mesmo do Construtor antigo. Quem tinha sistemas criados nas "
            "versões anteriores encontra tudo aqui."));
    return html;
}

QString HelpPanel::criadorViewsContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("As abas no alto do Criador de Mundos mostram o mesmo mundo de outros jeitos. Ninguém preenche essas vistas: "
            "elas se montam sozinhas com o que já está nas fichas, e todas seguem o ano escolhido na régua."));

    step(1, tr("Família."),
         tr("A árvore genealógica, montada com os vínculos de família dos personagens (pai, mãe, "
            "filho, cônjuge). Ela começa pelo personagem que está aberto. Clique em qualquer pessoa pra abrir a ficha "
            "dela."));
    html += helpImage(QStringLiteral("/help/construtor/family.png"), 720);
    sub(tr("O ano muda a árvore."), tr("Quem já tinha morrido no ano escolhido aparece apagado, e quem ainda não tinha "
                                       "nascido aparece com a borda tracejada."));
    sub(tr("O ponto de interrogação."), tr("O vínculo criado na gaveta diz que duas pessoas são pai e filho, mas não diz "
                                           "quem é quem. O Criador descobre pelas datas de nascimento. Quando falta uma "
                                           "data, ele chuta e põe um \"?\" na linha: um clique inverte, e a escolha fica "
                                           "guardada. Criado no Criador, o vínculo já sabe quem é o pai."));
    para(tr("Pra criar um vínculo, abra o personagem, vá em Família e use \"+ vínculo de família\": escolha o tipo "
            "(pai, mãe, irmã, cônjuge...) e a pessoa. Na gaveta também dá."));

    step(2, tr("Facções."),
         tr("Uma teia com as facções e as relações entre elas no ano escolhido: guerra, aliança, vassalagem, comércio, "
            "hostilidade e trégua, cada uma com sua cor. Arraste o ano e a teia muda: uma guerra que acabou some, uma "
            "aliança que ainda não começou não aparece. Clique numa facção pra abrir a ficha."));
    html += helpImage(QStringLiteral("/help/construtor/factions.png"), 720);
    para(tr("À direita, a lista com todas as relações do mundo, com os anos de cada uma e se ela está em vigor, já acabou "
            "ou ainda não começou."));
    sub(tr("Criar uma relação."), tr("Abra a ficha de uma facção e desça até a seção Diplomacia. \"+ nova relação\" "
                                     "escolhe a outra facção, o tipo, um nome se quiser (\"Guerra das Cinzas\") e os anos "
                                     "de começo e fim. A relação aparece nas duas facções. Na vassalagem, uma vira "
                                     "\"Vassala de\" e a outra \"Suserana de\". \"Desfazer a relação\" apaga."));
    html += helpImage(QStringLiteral("/help/construtor/diplomacy.png"), 560);

    step(3, tr("Calendário."),
         tr("O calendário do seu mundo, com meses, semana, luas e eras próprias. Se o mundo ainda não tem calendário, a "
            "aba oferece dois modelos pra começar: um igual ao nosso e um simples."));
    html += helpImage(QStringLiteral("/help/construtor/calendar.png"), 720);
    para(tr("A grade mostra um mês do ano escolhido. As setinhas trocam de mês. Os eventos com data aparecem dentro dos "
            "dias, e as bolinhas no canto marcam a lua cheia (cheia) e a lua nova (vazada) de cada lua. No alto, a era e os "
            "eventos longos que estão acontecendo."));
    sub(tr("A página do dia."), tr("Clique num dia pra abrir a página dele: a data completa, o dia da semana, a fase de cada "
                                   "lua, os eventos daquele dia com lugar e participantes e os eventos em curso. \"+ novo "
                                   "evento neste dia\" abre a janela de evento novo da Linha do Tempo, já com a data."));
    sub(tr("Ao lado da grade."), tr("Os meses do ano (clique pra ir até um), os eventos daquele ano e um resumo do "
                                    "calendário do mundo."));

    step(4, tr("Editar o calendário."),
         tr("\"Editar calendário\" abre o editor do lado, e a grade vira uma prévia que muda enquanto você mexe:"));
    html += helpImage(QStringLiteral("/help/construtor/calendar-editor.png"), 720);
    sub(tr("Meses."), tr("Nome e número de dias de cada um. Com o mouse em cima, as setinhas mudam a ordem e o × tira. \"+ "
                         "mês\" acrescenta."));
    sub(tr("Dias fora dos meses."), tr("Dias de festa que não pertencem a mês nenhum, no fim do ano, com o nome que você "
                                       "der. Eles ganham uma página própria na grade."));
    sub(tr("Semana."), tr("Os nomes dos dias. \"+ dia\" acrescenta, o × tira."));
    sub(tr("Luas."), tr("Quantas quiser, cada uma com cor, nome, ciclo em dias e o dia da primeira lua cheia. Um mundo "
                        "sem lua também vale."));
    sub(tr("Eras."), tr("Nome, sigla e ano de começo. A contagem dos anos segue reta: a era só muda a sigla que aparece ao "
                        "lado do ano."));
    para(tr("Começar de um modelo troca o calendário inteiro, mas as datas dos eventos ficam como estão. \"Pronto\" fecha "
            "o editor."));

    step(5, tr("Coerência."),
         tr("O Criador cruza as fichas, a família, os eventos e o manuscrito e avisa o que não bate. Ele só avisa: nada é "
            "travado. A aba mostra quantas coisas não batem e um cartão pra cada uma, com botões pra abrir as fichas "
            "envolvidas."));
    html += helpImage(QStringLiteral("/help/construtor/consistency.png"), 720);
    para(tr("O que é conferido:"));
    html += QStringLiteral("<ul><li>%1</li><li>%2</li><li>%3</li><li>%4</li><li>%5</li><li>%6</li></ul>").arg(
        tr("Reinado, liderança ou posse fora da vida da pessoa."),
        tr("Pai ou mãe jovem demais, ou filho que nasce depois da morte do pai ou da mãe."),
        tr("Participante de evento que ainda não tinha nascido ou já tinha morrido."),
        tr("Lugares de dentro somando mais gente que o lugar (ou que o mundo)."),
        tr("Personagem que aparece num capítulo que se passa antes de ele nascer ou depois de morrer (pelo \"quando se "
           "passa\" do capítulo)."),
        tr("Quem usa um sistema sem ser de um povo que pode usar, ou que morreu antes de o sistema existir."));
    sub(tr("É de propósito, ignorar."), tr("Às vezes não é erro: é uma lembrança, um flashback, um fantasma. Esse botão tira "
                                           "o aviso da lista. Os ignorados ficam contados embaixo, com \"mostrar de novo\"."));
    para(tr("O mesmo aviso aparece no alto da ficha de quem está envolvido, e o número na aba conta os avisos abertos."));

    step(6, tr("A cronologia de cada ficha."),
         tr("Na ficha de um personagem, de um lugar ou de uma facção, a seção Cronologia lista sozinha o que aconteceu com "
            "ela: nascimento, morte, reinados, casamentos, filhos e eventos, na ordem dos anos. Um marcador mostra onde está "
            "o ano escolhido."));
    return html;
}

QString HelpPanel::criadorArticlesContent() const
{
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("Toda ficha do Criador de Mundos tem, do lado direito, um artigo: o lugar de escrever a história, a lore e os "
            "detalhes que não cabem num campo. Uma ficha pode ter vários artigos, em pastas, e qualquer trecho pode virar "
            "marcador, comentário, memória ou segredo."));

    step(1, tr("Escrever."),
         tr("Clique no texto e escreva. A barrinha no alto do artigo tem Negrito, Itálico, Sublinhado, Título e Lista. O "
            "nome do artigo fica logo abaixo: clique nele pra renomear. Tudo grava sozinho, um instante depois que você "
            "para de digitar."));
    sub(tr("O artigo de quem vem das gavetas."), tr("Num personagem ou num item, o artigo principal é o próprio documento "
                                                     "da gaveta: o que você escreve aqui aparece lá, e o contrário também. "
                                                     "Num lugar, é o texto do território."));

    step(2, tr("Vários artigos e pastas."),
         tr("A tira fina na borda direita tem os botões da coluna. O primeiro abre a árvore com os artigos e as pastas da "
            "ficha. Clique num artigo pra abrir. \"+ Artigo\" e \"+ Pasta\" criam dentro da pasta escolhida (ou na raiz, "
            "se nenhuma estiver escolhida). Dois cliques renomeiam, e o botão direito manda pra lixeira."));
    html += helpImage(QStringLiteral("/help/construtor/article-tree.png"), 560);
    para(tr("O número em cima do botão conta quantos artigos a ficha tem. Os dois botões logo abaixo criam um artigo ou uma "
            "pasta direto, sem abrir a árvore."));

    step(3, tr("O menu da seleção."),
         tr("Selecione um trecho do artigo e aparece um menu em cima dele, com quatro opções:"));
    html += helpImage(QStringLiteral("/help/construtor/article-selection.png"), 560);
    sub(tr("Marcador."), tr("Grifa o trecho, pra achar depois."));
    sub(tr("Comentário."), tr("Abre uma caixinha pra escrever uma nota sobre o trecho. Clique no trecho comentado pra ler "
                              "ou mudar a nota, ou pra excluir o comentário."));
    sub(tr("Memória."), tr("Manda o trecho pro Pensário do projeto, como uma Memória. O aviso diz \"Guardado no "
                           "Pensário\"."));
    sub(tr("Segredo."), tr("Esconde o trecho do leitor (veja o passo 6)."));
    html += helpImage(QStringLiteral("/help/construtor/article-comment.png"), 560);

    step(4, tr("As listas da tira."),
         tr("Na mesma tira ficam os botões de Marcadores, Comentários e Memórias, cada um com o número do que tem naquela "
            "ficha. Clique pra ver a lista: clicar num item leva até o trecho e faz ele piscar, e o × tira a marca. Tirar "
            "uma memória daqui só tira a marca: a memória continua no Pensário."));

    step(5, tr("Menções automáticas."),
         tr("Você não precisa ligar nada à mão: quando o nome de outra ficha aparece num artigo, ele vira um link "
            "sozinho, sublinhado. Personagens também são achados pelo primeiro nome, quando só um tem aquele nome."));
    html += helpImage(QStringLiteral("/help/construtor/mention-card.png"), 290);
    para(tr("Pare o mouse em cima de um nome pra ver o cartão da ficha, com a situação dela no ano escolhido e \"Abrir "
            "ficha\". Ctrl + clique no nome abre direto. E a ficha citada ganha, na seção \"Mencionado em\", o link de "
            "volta pra cada artigo que fala dela."));

    step(6, tr("Segredos."),
         tr("Segredo é o que você sabe e o leitor ainda não pode saber: a reviravolta, a identidade verdadeira, o que "
            "aconteceu de verdade naquela noite. O Criador guarda segredo de três jeitos:"));
    sub(tr("Um trecho."), tr("Selecione e escolha \"Segredo\" no menu. O trecho fica marcado no texto. Selecionar de novo "
                             "e escolher \"Tirar segredo\" desfaz."));
    sub(tr("Um artigo inteiro."), tr("Clique em \"Segredo\", no canto do título do artigo. Na árvore, ele aparece com um "
                                     "cadeado."));
    html += helpImage(QStringLiteral("/help/construtor/article-secret.png"), 560);
    sub(tr("Um campo da ficha."), tr("Passe o mouse no nome de um campo (o mentor de alguém, por exemplo) e clique no "
                                     "cadeado que aparece. O campo fica marcado como segredo."));

    step(7, tr("Ver como o leitor vê."),
         tr("O botão \"Segredos à vista\", no canto de cima da janela, troca pra \"Como o leitor vê\": o mundo inteiro sem "
            "os segredos. Os artigos secretos somem, os trechos secretos saem do texto e os campos secretos ficam "
            "escondidos. Enquanto isso, o artigo fica só pra leitura. Clique de novo pra voltar."));
    html += helpImage(QStringLiteral("/help/construtor/reader-mode.png"), 720);
    para(tr("É assim que o mundo sai na bíblia do universo, a exportação do Criador: os segredos ficam de fora dela."));
    return html;
}

QString HelpPanel::pensarioContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Pensário é um painel flutuante que reúne várias ferramentas de apoio à escrita num "
        "lugar só — pense nele como uma central de anotações e descobertas sobre o seu projeto. "
        "Pra abrir, use o atalho F4 (o mesmo fecha)."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/pensario/panel.png' style='text-decoration:none;'>"
        "<img src=':/help/pensario/panel.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kPensarioPanelThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p>%1</p>").arg(tr("Ele é dividido em abas:"));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Comentários e Memórias."),
             tr("Essas duas já têm seção própria aqui no Help Panel — Comentários reúne os "
                "marcadores comentados do projeto inteiro, Memórias guarda os trechos que você "
                "salvou de lado. Dá uma olhada nas seções \"Marcadores e Comentários\" e "
                "\"Memórias\" se ainda não viu."));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>2- %1</b></p>").arg(tr("Notas."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Notas são lembretes soltos, sem vínculo com nenhum trecho do texto — diferente de "
        "Memórias e Comentários, que sempre vêm de algum lugar do seu manuscrito. Clique em "
        "\"+ Nova nota\" pra criar uma, com cor e título opcionais."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/pensario/create-note-1.png' style='text-decoration:none;'>"
        "<img src=':/help/pensario/create-note-1.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kPensarioCreateNote1ThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/pensario/create-note-2.png' style='text-decoration:none;'>"
        "<img src=':/help/pensario/create-note-2.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kPensarioCreateNote2ThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>3- %1</b></p>").arg(tr("Diálogos."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Toda fala que você escreve com travessão, hífen, aspas ou « » é detectada alguns "
        "segundos depois que você para de digitar. O detector lê a cena como uma conversa: "
        "quando a tag diz o nome (\"— Não. — Klara disse.\"), a fala é daquele personagem; "
        "quando não diz, ele deduz por quem falou antes e por quem foi chamado pelo nome, e "
        "marca a fala como \"provável\". Essa aba lista tudo, com um filtro \"Fala: Todos ▾\" "
        "e chips que deixam filtrar por quem mais fala na mesma cena."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Fala provável pode estar errada, principalmente em cena com três pessoas conversando. "
        "Clique direito no card pra confirmar ou trocar o locutor: o que você corrige nunca é "
        "desfeito. Fala de quem não está no elenco (\"o porteiro\") fica em Figurantes; "
        "atribuir uma delas a um personagem pode transformar a tag em apelido dele. E o × tira "
        "uma linha que não é fala, sem ela voltar depois."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/pensario/dialogue.png' style='text-decoration:none;'>"
        "<img src=':/help/pensario/dialogue.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kPensarioDialogueThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:4px;'><b>4- %1</b></p>").arg(tr("Nomes (o ✦ no canto)."));
    html += QStringLiteral("<p style='margin-bottom:4px;'>%1</p>").arg(tr(
        "Um gerador de nomes pra quando a inspiração não vem: escolha a categoria (Personagens, "
        "Lugares ou Armas), um estilo (varia por categoria — inclui desde nomes reais, com "
        "opção de gênero, até estilos inventados), e clique em \"Gerar\". Pra estilos gerados "
        "(não os de nomes reais), dá pra filtrar o resultado por \"Começa com...\" e \"Termina "
        "com...\". Clicar num nome da lista copia ele pra área de transferência."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/pensario/name-generator.png' style='text-decoration:none;'>"
        "<img src=':/help/pensario/name-generator.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kPensarioNameGeneratorThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Glossário."),
             tr("A aba Glossário guarda os termos do seu mundo: siglas, facções, gírias. Ela tem um "
                "tópico só dela aqui na Ajuda."));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/additional-resources/bonds/, montado aqui em HTML.
QString HelpPanel::bondsContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Dentro de uma gaveta de Personagens, passe o mouse sobre um card: um botãozinho "
        "aparece no canto superior direito dele."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/vinculos/bond-option.png' style='text-decoration:none;'>"
        "<img src=':/help/vinculos/bond-option.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kBondOptionThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Arraste esse botão até outro personagem e solte. Se ainda não existir um vínculo "
        "entre os dois, abre a criação:"));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/vinculos/bond-creator.png' style='text-decoration:none;'>"
        "<img src=':/help/vinculos/bond-creator.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kBondCreatorThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Escolha um tipo (a lista já vem com várias opções prontas, organizadas por categoria "
        "— Família, Romântico, Social, Conflito e Poder — com alternância entre versão "
        "masculina/feminina, mas você também pode digitar um tipo personalizado), escreva uma "
        "descrição/histórico se quiser, e escolha a cor da linha. Note que essa opção só fica "
        "disponível quando a gaveta está exibindo os cards numa grade de até 2 colunas (grades "
        "mais densas não desenham vínculos)."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Feito isso, uma linha conectando os dois cards aparece na gaveta. Passe o mouse "
        "sobre a linha pra ver o tipo do vínculo, ou clique nela pra abrir a visão de leitura:"));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/vinculos/bond-display.png' style='text-decoration:none;'>"
        "<img src=':/help/vinculos/bond-display.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kBondDisplayThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Nessa visão, você pode editar o vínculo (lápis), criar um documento a partir dele — "
        "já sugerindo o nome \"Fulano ↔ Beltrana\" e pedindo a gaveta de destino —, excluir ou "
        "fechar. Mandar um personagem pra lixeira leva junto os vínculos dele, e eles voltam se ele for restaurado."));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/additional-resources/map/, montado aqui em HTML.
QString HelpPanel::worldMapContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Pra acessar, abra o Pensário (F4) e clique no ícone de mapa no cabeçalho dele. Ele "
        "abre num painel próprio, flutuante e redimensionável."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/mapa-mundi/panel.png' style='text-decoration:none;'>"
        "<img src=':/help/mapa-mundi/panel.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMapPanelThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Você pode navegar por \"Ir para local\", escolhendo País, Estado e Cidade em "
        "sequência, ou buscar direto pelo nome (a busca sugere países, estados e cidades "
        "conforme você digita). Clicar em qualquer lugar do mapa mostra um card com "
        "informações dele (capital e população, no caso de países; população, no caso de "
        "cidades). Também há uma régua pra medir distância entre dois pontos, e botões pra "
        "alternar entre mapa simples ou texturizado, e entre projeção plana ou globo 3D."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/mapa-mundi/no-texture.png' style='text-decoration:none;'>"
        "<img src=':/help/mapa-mundi/no-texture.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMapNoTextureThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Pra fixar um marcador de referência (pin) num local, use o botão de fixar pin na "
        "barra de navegação e clique no mapa. O popup do pin pede um nome, uma nota opcional, "
        "e permite vincular esse pin a qualquer elemento das suas gavetas (um personagem, por "
        "exemplo) — ou deixar sem vínculo. Clicar num pin já existente reabre esse popup pra "
        "editar."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/mapa-mundi/pin.png' style='text-decoration:none;'>"
        "<img src=':/help/mapa-mundi/pin.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kMapPinThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    return html;
}

// Mapa de fantasia: espelho em help-panel/world-map/.
QString HelpPanel::fantasyMapContent() const
{
    QString html;
    html += QStringLiteral("<p style='color:%1;'>%2</p>").arg(Theme::textMuted(), tr(
        "O mapa também aparece no Criador de Mundos, como minimapa e na Mesa do cartógrafo, ligado às fichas dos lugares "
        "(o tópico \"Criador: mapa e galáxia\" explica). Este tópico é sobre o Mapa em si e as ferramentas dele."));
    const auto shot = [&](const QString& name) {
        html += QStringLiteral(
            "<p align='center'>"
            "<a href='zoom:/help/mapa/%1.png' style='text-decoration:none;'>"
            "<img src=':/help/mapa/%1.png' width='%2'>"
            "<br><span style='font-size:11px;color:%3;'>%4</span>"
            "</a>"
            "</p>"
        ).arg(name, QString::number(kGalaxyThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    };
    html += QStringLiteral("<p>%1</p>").arg(tr("O Mapa é onde o mundo da sua história ganha forma: continentes, serras, rios, climas, reinos, castelos, estradas e o nome de cada lugar. Ele gera um mundo inteiro a partir de uma semente, e você pode deixar como veio, mexer em tudo ou desenhar do zero. Não confunda com o Mapa-múndi do Pensário, que é a Terra de verdade: este aqui é o seu mundo."));
    html += QStringLiteral("<p>%1</p>").arg(tr("Parece muito na primeira vez, mas dá pra começar só arrastando pra mover e usando a rodinha pra chegar perto. O resto você pega quando precisar. Tudo se salva sozinho no projeto, e Ctrl+Z desfaz o que você desenha, constrói e nomeia no mapa."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Criando um mapa."),
             tr("O Mapa mora no Criador de Mundos. Pra criar um, use o botão do mapa à direita das abas do Criador (\"Criar mapa\", ou \"Novo mapa…\" na lista) e escolha um mapa de terra. Na janela Novo mapa, dê um nome e escolha o tamanho, o estilo (Continente, Arquipélago, Oceânico ou Vazio, que é só mar pra desenhar à mão), o bioma dominante e quanto é oceano. A prévia acompanha, e a mesma semente sempre dá o mesmo mundo. \"Gerar territórios e locais\" já traz reinos, cidades, estradas e nomes; desmarcado, vem só o relevo e o resto é com você. A setinha ao lado do título troca de mapa, cria outro, regenera, renomeia ou exclui. Um projeto pode ter vários mapas. Depois, o lápis de Edição, no minimapa do Criador, abre o Mapa com todas as ferramentas (veja o tópico Criador: mapa e galáxia). Se a sua história se passa no espaço, a mesma janela cria uma galáxia (veja o tópico Galaxy Maps)."));
    shot(QStringLiteral("new-map"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("Já tem um mapa desenhado?"),
             tr("Na janela Novo mapa, escolha Imagem pronta na chave de cima e abra a imagem (PNG ou JPG), ou arraste o arquivo pra janela. Ela vira o chão do mapa: gira e inclina com a mesa, e dá pra pôr territórios, construções e nomes e usar o Explorar em cima dela. O Qenna acha o mar pela cor da borda da imagem e, na prévia, pinta de azul o que entendeu como mar, pra os territórios ficarem só na terra. Se pegou terra ou deixou mar de fora, ajuste o Mar. Quanto maior o tamanho, mais nítida a imagem fica de perto. Nesse mapa, Área, Pincel e Clima ficam desligados, porque o terreno é a imagem. Pra trocar a imagem ou ajustar o Mar depois, use Gerar: se o tamanho não mudar, os territórios, as construções e os nomes ficam."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1</b><br>%2</p>")
        .arg(tr("A história se passa no mundo real?"),
             tr("Na janela Novo mapa, escolha Mundo real na chave de cima e decida o que entra: a Terra inteira, um país ou um estado (por enquanto, os estados de nove países). O mapa já vem com os países e as cidades de verdade, e com os estados desses nove. Com Trazer lugar real, clique num estado, país ou cidade: ele entra no mundo com a borda real e com dados como população e área. O que a história inventa, você desenha com Desenhar território ou marca com Marcar lugar, e o mapa descobre em que estado o lugar fica e perto de que cidade. Renomear dá a um lugar real o nome que ele tem na sua história, e o nome real fica guardado. No Criador, a lista de Lugares se divide em Do mundo real e Inventados, a ficha mostra o nome real, com um atalho pra voltar a ele, e Tirar do mapa tira o lugar do mapa sem apagar a ficha."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Andando pelo mapa."),
             tr("Arraste com o botão esquerdo pra mover e use a rodinha pra aproximar. Arrastar com o botão direito gira e inclina, Q e E giram de 15 em 15 graus, e a tecla F enquadra o mapa inteiro de novo. Com um pincel ou outra ferramenta na mão, o botão do meio (ou Alt + arrastar) continua movendo."));
    shot(QStringLiteral("overview"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("O anel de ferramentas."),
             tr("Um clique com o botão direito, sem arrastar, abre o anel: Mover, Gerar, Área, Pincel, Clima, Territórios, Construir, Nomes e Explorar. A pílula no canto de baixo mostra o que está na sua mão e abre o mesmo anel. Pelo teclado: H move, A área, B pincel, C clima, T territórios, K construir, N nomes, X explorar e R régua. Cada ferramenta leva o mapa pra vista em que ela funciona, e as opções aparecem numa doca que dá pra arrastar pelo título. Esc fecha uma coisa de cada vez e, no fim, volta pro Mover."));
    shot(QStringLiteral("ring"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>4- %1</b><br>%2</p>")
        .arg(tr("O Astrolábio e as vistas."),
             tr("O instrumento no canto de baixo junta o que muda o jeito de ver. No disco ficam as vistas: Completo (o terreno com tudo em cima), Atlas (cores lisas, cada reino com a sua), Terreno (só o chão, onde se desenha) e as seis de arte: Tinta, Pergaminho, Carta náutica, Topográfico, Aquarela e Planta de guerra. Clicar de novo na vista de arte abre a lista. O Completo abre quando o mapa tem um território, uma construção ou um nome. Arraste o meio pra girar, clique na agulha pro norte e use o arco da direita pra inclinar. Quem preferir botões pode trocar pra Cartela nos Ajustes (a engrenagem na barra da direita), onde também dá pra trocar o visual do terreno e esconder árvores, casas e castelos."));
    shot(QStringLiteral("view-ink"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Dia e noite."),
             tr("O sol anda pelo aro do Astrolábio: arraste pra mudar a hora, ou aperte P pra passar o dia sozinho. A hora muda a luz do relevo, e de noite as janelas, as tochas e os faróis acendem."));
    shot(QStringLiteral("night"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>6- %1</b><br>%2</p>")
        .arg(tr("Desenhando o terreno."),
             tr("Área: arraste um retângulo e nasce terra ali dentro. Pincel: Terra, Mar, Montanha, Suavizar e Rio mexem no relevo. Clima: mostra o mapa de clima por cima e dá os pincéis Úmido, Seco e Frio, que decidem o que a terra vira em cada lugar. Shift inverte o pincel (Terra vira Mar), [ e ] mudam o tamanho, e as teclas de 1 a 8 escolhem o pincel. Desenhar é sempre na vista Terreno, e a ferramenta leva você pra lá."));
    shot(QStringLiteral("brush"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>7- %1</b><br>%2</p>")
        .arg(tr("Territórios."),
             tr("Com \"Gerar territórios e locais\", os reinos nascem do terreno, e você edita do seu jeito. Semear: clique no mapa pra plantar o território selecionado, e ele cresce pelo terreno, com a fronteira caindo nas serras, nos vales e na costa; arraste a semente pra mover, e Shift+clique apaga. Pintar: pinte uma área pro território, e a borda continua seguindo o relevo. Neutro: pinte terra sem dono, que vira barreira. O Alcance controla até onde cada um chega. Na lista, você troca a cor e o nome ou apaga, e \"+ Novo território\" cria outro."));
    shot(QStringLiteral("territories"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>8- %1</b><br>%2</p>")
        .arg(tr("Construindo."),
             tr("Com Construir, o catálogo abre embaixo: Castelos (um estilo por povo, do humano ao élfico, anão e sombrio), Únicos, Pincéis (vila, cidade, plantação, floresta, rochedos, muralha, estrada e apagar), Mais, Lendas, Mar e Monumentos. Escolha uma cartinha e clique no mapa. Com a setinha, clique numa construção pra selecionar: a pílula em cima dela dá o nome, o giro, o tamanho e o apagar, e arrastar muda de lugar. Q e E giram, [ e ] mudam o tamanho, e Delete apaga. A estrada vai \"Pelo vale\", achando o caminho entre dois cliques, ou \"À mão\". A engrenagem tem a Escala do mundo (Normal, Menor, Pequena e Mínima: quanto menor, maior o mesmo continente parece) e a opção de esconder as cidades e estradas sugeridas."));
    shot(QStringLiteral("build"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>9- %1</b><br>%2</p>")
        .arg(tr("Nomes."),
             tr("O mapa sugere nomes pelo relevo: oceano, mares, serras, florestas, ilhas. Clique num nome pra trocar o texto ou o tamanho e arraste pra mover. \"Sugestão\" volta pro nome que o mapa deu, e Esconder tira ele do mapa. Clique num lugar vazio pra criar um nome seu; se arrastar enquanto clica, ele segue o traço, ótimo pra rio e serra. Dá pra escolher letras de terra ou de água e quantos nomes o mapa sugere."));
    shot(QStringLiteral("names"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>10- %1</b><br>%2</p>")
        .arg(tr("Explorar: os documentos no mapa."),
             tr("Com Explorar (X), cada território vira um lugar da sua história. O cartão mostra uma árvore: o mapa, os territórios e, dentro deles, as construções que você batizou e os grupos que criar. Clicar no território leva o mapa até ele e mostra os documentos: \"Novo documento\" cria um numa gaveta ou no Criador de Mundos, e \"Adicionar existente\" traz um do projeto. Dá pra arrastar um documento pra outro grupo da árvore. \"Grupo dentro de…\" cria uma cidade ou uma família. \"Filtrar por tag\" mostra só o que tem aquela tag e onde está no mapa. Os territórios são os mesmos grupos da barra lateral."));
    shot(QStringLiteral("explore"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>11- %1</b><br>%2</p>")
        .arg(tr("O leitor e as conexões."),
             tr("Clicar num documento abre o leitor ao lado do mapa, onde dá pra ler, editar, ampliar ou abrir no editor principal. O botão de conexões liga um território a outro: a ligação vira um arco no mapa, e clicar nela abre os dois lados e o texto da conexão lado a lado, bom pra guerras, tratados e rotas."));
    shot(QStringLiteral("explore-reader"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>12- %1</b><br>%2</p>")
        .arg(tr("Régua e imagem pro livro."),
             tr("A régua (R) mede o caminho: clique pra marcar e dê um duplo clique pra terminar. Ela mostra a distância em léguas e quilômetros e quanto tempo leva a pé, a cavalo ou de barco. O botão de imagem, na barra da direita, exporta a vista de agora como PNG, sem os botões, em 1×, 2× ou 3×, com ou sem a Cartela. Na vista Tinta, vira o mapa das primeiras páginas do livro."));
    shot(QStringLiteral("ruler"));
    return html;
}

// Galaxy Maps: espelho em help-panel/galaxy-maps/.
QString HelpPanel::galaxyMapsContent() const
{
    QString html;
    html += QStringLiteral("<p style='color:%1;'>%2</p>").arg(Theme::textMuted(), tr(
        "A galáxia também mora no Criador de Mundos: lá você vê cada mundo de perto, pinta territórios e escolhe quais "
        "mundos fazem parte da história (o tópico \"Criador: mapa e galáxia\" explica)."));
    const auto shot = [&](const QString& name) {
        html += QStringLiteral(
            "<p align='center'>"
            "<a href='zoom:/help/galaxy-maps/%1.png' style='text-decoration:none;'>"
            "<img src=':/help/galaxy-maps/%1.png' width='%2'>"
            "<br><span style='font-size:11px;color:%3;'>%4</span>"
            "</a>"
            "</p>"
        ).arg(name, QString::number(kGalaxyThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    };
    html += QStringLiteral("<p>%1</p>").arg(tr("O Galaxy Maps é o mapa de quem escreve no espaço: uma galáxia inteira que você atravessa com a rodinha do mouse, do braço espiral até a lua de um planeta. Os planetas têm temperatura, ano e atmosfera calculados pela estrela deles, e cada lugar pode guardar os documentos da sua história."));
    html += QStringLiteral("<p>%1</p>").arg(tr("Parece muito na primeira vez, mas dá pra começar só com duas coisas: arrastar pra mover e usar a rodinha pra chegar perto. O resto você pega quando precisar. Colocar, mover e apagar voltam com Ctrl+Z, e a galáxia se salva sozinha."));
    html += QStringLiteral("<p>%1</p>").arg(tr("O Galaxy Maps tem dois modos, e você escolhe um ao criar a galáxia: o Astrônomo, pra quem quer escrever, e o Navegador, pra quem quer explorar."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Criando uma galáxia."),
             tr("No Criador de Mundos, clique no botão do mapa à direita das abas (\"Criar mapa\", ou \"Novo mapa…\" na lista). Na janela que abre, escolha o modo da galáxia nos dois cartões: passe o mouse em cima de um deles pra ver os prós e os contras. Em Galáxia pronta há a Via Láctea, com o Sistema Solar no lugar dele, e outras galáxias reais; ou invente a sua com estilo, braços e tamanho. No Navegador, você também define a quantidade de sistemas e a mistura de mundos, e pode marcar \"Definir o espaço de cada classe\" pra dizer quanto a galáxia vai ter de cada classe de planeta: arraste as divisórias da barra ou digite a porcentagem. A prévia acompanha o que você escolhe. A mesma semente sempre dá a mesma galáxia."));
    shot(QStringLiteral("new-galaxy"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("Os dois modos."),
             tr("O Navegador já nasce com centenas de sistemas, planetas e luas, e tudo acontece em cima do mapa: você entra nos sistemas, constrói e escreve sobre o que encontrar. O Astrônomo nasce vazio e só existe o que você criar, na ordem que quiser; a tela é feita pra escrever, com o mapa a um clique. O modo é escolhido ao criar: a tela do Astrônomo só existe nas galáxias que nasceram nele. Os passos 3 a 5 são do Astrônomo e, do 6 em diante, do Navegador."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("Astrônomo: criando."),
             tr("A coluna da esquerda guarda o que você criou: os territórios, com os mundos e sistemas de cada um, e os mundos soltos. \"+ Território\" cria um império, e o \"+\" abre a aba de planeta novo, colada na coluna: nome (o dado sorteia um), tipo e construções. Enter cria e Esc fecha. O botão direito em qualquer coisa mostra o que dá pra fazer com ela: renomear, trocar o tipo, mover, tornar capital, ver no mapa, excluir. O que você cria e muda aqui volta com Ctrl+Z."));
    shot(QStringLiteral("astronomer-new"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>4- %1</b><br>%2</p>")
        .arg(tr("Astrônomo: escrevendo."),
             tr("Selecione um lugar e a folha dele abre no meio, com as fontes do app, formatação, corretor, Modo Foco, imagens e menções com @. A direita mostra onde você está e o planeta em 3D: arraste pra girar, use a rodinha pra aproximar e dê dois cliques pra voltar ao normal. \"+ Lua\" e \"+ Construção\" ficam ali mesmo, e \"Abrir ficha técnica completa\" mostra a aparência, a órbita e os outros dados. O app só gera o que você pedir: \"Gerar o que está vazio\", na ficha completa, preenche os campos em branco, e você escolhe se fica com o resultado ou dispensa."));
    shot(QStringLiteral("astronomer"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>5- %1</b><br>%2</p>")
        .arg(tr("Astrônomo: o mapa."),
             tr("No pé da coluna da esquerda fica o minimapa, só com o que você criou: a rodinha aproxima, arrastar move, o botão direito (ou Ctrl) gira, e clicar num lugar leva até ele. \"Ver no mapa\" abre o mapa da galáxia inteira, o mesmo do Navegador; \"Voltar pro Astrônomo\", ao lado do nome da galáxia, traz você de volta, e a tecla W faz o mesmo."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>6- %1</b><br>%2</p>")
        .arg(tr("Andando pelo mapa."),
             tr("Arraste com o botão esquerdo pra mover e use a rodinha pra aproximar: de longe cada sistema é um ponto, chegando perto ele abre em órbitas, e o planeta vira uma esfera girando; onde mora gente, as cidades acendem no lado da noite. Arrastar com o botão direito gira e inclina o mapa, e a tecla F enquadra tudo de novo. Com outra ferramenta na mão, o botão do meio (ou Alt + arrastar) continua movendo. Passe o mouse em cima de um sistema, em Mover ou Explorar, e um card no canto mostra os planetas e os dados dele, sem precisar de zoom. Dá pra desligar nos Ajustes."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>7- %1</b><br>%2</p>")
        .arg(tr("O anel de ferramentas."),
             tr("Um clique com o botão direito, sem arrastar, abre o anel com as ferramentas: Mover, Territórios, Construir, Nomes, Explorar, Editar e Tráfego. A pílula no canto de baixo mostra qual está na sua mão e abre o mesmo anel. Se preferir o teclado: H move, T territórios, K construir, N nomes, X explorar, R régua e C o Caderno. Esc desfaz uma coisa de cada vez: fecha o que está aberto, solta a peça da mão e, no fim, volta pro Mover."));
    shot(QStringLiteral("ring"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>8- %1</b><br>%2</p>")
        .arg(tr("O Astrolábio e as vistas."),
             tr("O instrumento no canto de baixo junta tudo o que muda o jeito de ver. No disco ficam as vistas: Completo, Atlas, Céu (só o céu, sem nomes nem órbitas) e as de arte, que abrem numa lista quando você clica de novo. São oito nascidas do espaço (Holograma, Rotas, Domínios, Gravidade, Harmonia, Infravermelho, Raio-X e Chapa de vidro) e seis de papel, como as do Mapa (Tinta, Pergaminho, Carta estelar, Topográfico, Aquarela e Planta de guerra). Cada uma mostra uma coisa: Rotas, como se vai de um lugar a outro; Domínios, quem manda onde; Infravermelho, a temperatura de cada mundo; Raio-X, onde mora o perigo. Arraste o meio pra girar, clique na agulha pra voltar ao norte, use o arco da direita pra inclinar e o marcador do aro pra adiantar o tempo. P pausa os planetas. Quem preferir botões a um instrumento pode trocar pra Cartela nos Ajustes (a engrenagem na barra da direita)."));
    shot(QStringLiteral("views"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>9- %1</b><br>%2</p>")
        .arg(tr("As classes de planeta."),
             tr("Cada mundo tem uma classe, que diz quanto custa viver nele: I Éden, II Áspero, III Marginal, IV Hostil, V Letal e VI Sem chão. A conta sai da temperatura, da gravidade, do ar e da estrela. A tecla L (ou o botão na barra da direita) acende a vista: a galáxia escurece, cada sistema brilha na cor do melhor mundo que tem e, de perto, cada mundo ganha o selo da classe. Clique numa classe no cartão pra ver só ela. O painel e o Caderno mostram a classe e o porquê, e em Editar você escolhe a classe na mão ou marca que dá pra respirar o ar daquele mundo. A sua escolha fica, mesmo se a temperatura mudar depois."));
    shot(QStringLiteral("classes"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>10- %1</b><br>%2</p>")
        .arg(tr("Escrevendo sobre um lugar."),
             tr("Com Explorar (X), clique em qualquer lugar: o painel abre com a foto, os dados e as abas Visão geral, Documentos, Aqui dentro e Dados. A busca no alto leva o mapa até um nome. \"Escrever sobre…\" abre um documento preso àquele lugar, e \"Salvar em\" escolhe onde ele mora: numa gaveta ou no Criador de Mundos, numa pasta com o caminho do lugar. Dá pra mudar depois sem perder o texto. \"Lugar aqui\" e \"Grupo social\" criam o que não está no mapa, como uma cidade ou uma família. O documento vazio não fica pra trás."));
    shot(QStringLiteral("explore"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>11- %1</b><br>%2</p>")
        .arg(tr("Conexões e personagens."),
             tr("Num território ou sistema, \"+ Nova conexão…\" liga ele a outro: clique no mapa ou escolha na lista. A conexão vira um arco no mapa e abre o lado a lado: os dois lugares nas pontas e, no meio, o texto do que liga os dois, bom pra guerras, tratados e rotas. Em qualquer lugar, \"+ Personagem\" traz uma ficha pra Personagens daqui, como quem mora ali ou quem nasceu ali. Isso fica na própria ficha, em Origem e \"Está em\", e tudo aparece também no Criador de Mundos."));
    shot(QStringLiteral("links"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>12- %1</b><br>%2</p>")
        .arg(tr("Territórios."),
             tr("Com Territórios (T), crie um em \"+ Novo território\", dê um nome e clique num sistema pra plantar: ele leva junto os vizinhos sem dono dentro do Alcance, e Shift+clique tira. Pintar passa o pincel e os sistemas embaixo entram no território; Neutro faz o contrário. Depois, em Explorar, clicar num território aproxima dele e desfoca o resto da galáxia; \"Sair do foco\" volta."));
    shot(QStringLiteral("territory"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>13- %1</b><br>%2</p>")
        .arg(tr("Construindo."),
             tr("Com Construir (K), o catálogo abre embaixo: astros, luas e cometas, estações, mundos e megaestruturas. Pegue uma peça e aproxime até um sistema abrir: a sombra da peça mostra onde ela vai cair, e a dica diz o que falta. Clique pra pôr. Perto de um planeta, a peça fica em volta dele; longe, em órbita da estrela. Anel orbital e elevador pedem um planeta, e a Esfera de Dyson vai na estrela. Sem peça na mão, clique pra selecionar e arraste pra mudar de órbita. Q e E giram, [ e ] mudam o tamanho e Delete apaga. Estrela nova pode ser posta em qualquer lugar da galáxia."));
    shot(QStringLiteral("build"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>14- %1</b><br>%2</p>")
        .arg(tr("Editando os dados."),
             tr("Editar fica no anel. Clique num planeta e a aba Editar deixa trocar o tipo, a temperatura, a água, a paisagem, a vegetação, as nuvens, a população, os anéis e as luas; num sistema, a estrela, e tudo em volta dela se recalcula. \"Gerar outro visual\" sorteia outra aparência sem mudar o resto."));
    shot(QStringLiteral("edit"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>15- %1</b><br>%2</p>")
        .arg(tr("O Caderno."),
             tr("A tecla C (ou o livrinho na barra da direita) abre a galáxia como um livro de consulta: a árvore de lugares à esquerda, a página do lugar no meio e, enquanto você escreve, a ficha técnica ao lado, pra não precisar sair do texto pra lembrar quanto dura o ano daquele planeta. \"Mostrar\" filtra a árvore por habitáveis, gasosos ou pelo que já tem nome ou documento. Esc sobe um nível, e \"Voltar pro mapa\" sai."));
    shot(QStringLiteral("caderno"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>16- %1</b><br>%2</p>")
        .arg(tr("Os detalhes."),
             tr("N põe e troca nomes: clique no vazio pra escrever um nome solto (o nome de um mar de estrelas, por exemplo) e Delete esconde um nome. R mede a distância em anos-luz: clique pra marcar o caminho e dê um duplo clique pra terminar. Tráfego, no anel, enche as rotas e os sistemas de naves. V troca o brilho da galáxia entre Cheio e Limpo, bom pra ler os nomes. E o quadradinho de imagem na barra da direita exporta um PNG da vista de agora, pronto pro livro."));
    return html;
}

// Glossário (aba do Pensário): espelho em help-panel/additional-resources/glossary/.
QString HelpPanel::glossaryContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "O Glossário guarda as palavras que só existem no seu livro: siglas, facções, "
        "lugares, títulos, gírias. Ele mora numa aba própria do Pensário (F4 pra abrir), e "
        "alimenta o corretor ortográfico, a Mira e a Bíblia do universo."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>1- %1</b><br>%2</p>")
        .arg(tr("Adicionando pelo texto."),
             tr("Selecione a palavra no editor e use \"Adicionar ao Glossário\" no menu de seleção (o "
                "mesmo item aparece no botão direito de uma palavra que o corretor sublinhou). O "
                "popup já mostra a frase em que o termo aparece pela primeira vez no livro, quantas "
                "vezes ele aparece e em quantos capítulos; \"Ir até a primeira vez\" leva direto pra "
                "lá."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/glossario/adicionar.png' style='text-decoration:none;'>"
        "<img src=':/help/glossario/adicionar.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kGlossaryAddThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p style='margin-bottom:12px;'>%1</p>").arg(tr(
        "Escolha um tipo (sigla, grupo, lugar, título, objeto ou gíria) e escreva a "
        "definição. Se o termo tem outras formas no texto, liste em \"Também escrito como\", "
        "separadas por vírgula: \"CAL\" e \"Comando Alto Leste\" viram um termo só, e as "
        "contagens somam. Tudo além do termo é opcional. Selecionando uma palavra que já está "
        "no glossário (ou uma das outras grafias dela), o popup abre direto na edição."));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>2- %1</b><br>%2</p>")
        .arg(tr("A aba Glossário."),
             tr("Os termos ficam em ordem alfabética, com o alfabeto na borda direita pra pular de "
                "letra. Cada verbete mostra o tipo, as outras grafias, a definição e a primeira vez "
                "que o termo aparece. Clique num termo pra editar; o botão direito tem Editar, Ir até "
                "a primeira vez e Remover termo. A busca no topo procura nos termos, nas outras "
                "grafias e nas definições, e \"+ Novo termo\" cria um do zero."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/glossario/aba.png' style='text-decoration:none;'>"
        "<img src=':/help/glossario/aba.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kGlossaryTabThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p style='margin-bottom:12px;'><b>3- %1</b><br>%2</p>")
        .arg(tr("Termo no texto."),
             tr("No editor, os termos do glossário ganham um sublinhado pontilhado discreto. Pare o "
                "mouse em cima pra ver a ficha: tipo, definição, a primeira vez e quantas vezes "
                "aparece. \"1ª vez\" leva ao primeiro uso e \"Glossário\" abre o verbete na aba. Se "
                "preferir o texto limpo, desligue em Configurações › Corretor › Termos do "
                "glossário no texto."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/glossario/no-texto.png' style='text-decoration:none;'>"
        "<img src=':/help/glossario/no-texto.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kGlossaryInTextThumbWidth), Theme::textMuted(), tr("Clique para expandir"));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Uma sigla toda em maiúsculas só é reconhecida em maiúsculas: ROTA é o termo, e "
        "\"rota\" continua sendo palavra comum. E o corretor para de marcar como erro cada "
        "termo e cada grafia dele, então vale cadastrar os nomes inventados nem que seja só "
        "por isso."));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/estatisticas/, montado aqui em HTML.
QString HelpPanel::statsContent() const
{
    // Reescrito em 08/12/2026: o painel virou a Partitura.
    QString html;
    auto step = [&html](int n, const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:12px;'><b>%1- %2</b><br>%3</p>").arg(n).arg(title, body);
    };
    auto para = [&html](const QString& t) { html += QStringLiteral("<p>%1</p>").arg(t); };
    auto sub = [&html](const QString& title, const QString& body) {
        html += QStringLiteral("<p style='margin-bottom:10px;'><b>%1</b><br>%2</p>").arg(title, body);
    };

    para(tr("As Estatísticas mostram o livro como uma partitura: o tamanho de cada capítulo, quanto dele é diálogo e quem "
            "aparece em cada um. Abra pelo botão de Estatísticas, na barra da direita (ou na barra de cima, se a da direita "
            "estiver desligada)."));
    html += helpImage(QStringLiteral("/help/estatisticas/partitura.png"), 560);

    step(1, tr("O topo."),
         tr("O total de palavras do manuscrito, com capítulos, cenas e páginas estimadas, e a sua sequência de escrita "
            "(dias seguidos e o recorde). Se o projeto tiver mais de um manuscrito, o botão no cabeçalho escolhe qual ver."));

    step(2, tr("A lombada."),
         tr("Cada bloco é um capítulo, na ordem do livro. A largura acompanha as palavras e a parte colorida, subindo do pé, "
            "é o diálogo. Passe o mouse num bloco pra ver os números dele (palavras, % de diálogo, cenas). Clique pra abrir "
            "as estatísticas completas daquele capítulo."));

    step(3, tr("Quem aparece onde."),
         tr("Uma linha por personagem, alinhada com a lombada: cada bolinha é um capítulo em que ele aparece, e quanto maior "
            "a bolinha, mais cenas daquele capítulo ele ocupa. A porcentagem no fim é a parte das cenas do livro em que ele "
            "está. Personagem sem foto ganha uma cor própria."));
    para(tr("A presença vem da detecção automática pelo nome (e dos personagens marcados nas cenas). O filtro \"Território\" "
            "mostra só quem é de um lugar. Clique num nome pra abrir a página dele."));

    step(4, tr("Resumo e vínculos."),
         tr("Embaixo, o maior capítulo, o menor e o que tem mais diálogo, e a lista de vínculos do projeto. Num roteiro, o resumo usa os números do roteiro."));

    step(5, tr("A página do personagem."),
         tr("O nome, a foto, em quantas cenas e capítulos ele aparece e quantas falas o detector de diálogos achou pra ele. "
            "A seta no cabeçalho volta pra visão geral."));
    html += helpImage(QStringLiteral("/help/estatisticas/character.png"), 560);
    sub(tr("Na lombada."), tr("A lombada do livro de novo, agora só com ele: a altura de cada bloco é a parte das cenas do "
                              "capítulo em que ele aparece."));
    sub(tr("Situação."), tr("Quatro botões: Status (Feliz, Ferido, Morto, Desaparecido, Preso... ou um seu), Local, Origem e "
                            "Está em. Clique pra escolher, ou em \"Limpar\". Se ele estiver como Morto ou Desaparecido e "
                            "ainda aparecer em cenas, um aviso chama a atenção."));
    sub(tr("Química."), tr("Com quem ele mais contracenou, ordenado por cenas em comum, capítulos em comum ou diálogos "
                           "cruzados (o menu do lado escolhe). Clique num nome pra abrir só os diálogos entre os dois, com "
                           "um menu pra pular pra um capítulo. Essa janela se arrasta pelo título."));
    html += helpImage(QStringLiteral("/help/estatisticas/chemistry-dialog.png"), 480);
    sub(tr("Vínculos e ficha."), tr("Os vínculos dele (que se criam na gaveta ou no Criador de Mundos) e o texto da ficha ou do documento, ali "
                                    "mesmo, sem abrir a gaveta."));

    step(6, tr("Mover e redimensionar."),
         tr("Arraste o painel pelo cabeçalho e puxe as bordas pra mudar o tamanho, que fica lembrado. Um clique duplo no "
            "cabeçalho devolve o painel pro lugar."));
    return html;
}

QString HelpPanel::ambienceContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Fica na barra superior, ao lado do botão de Lembretes."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/som-imersivo/panel.png' style='text-decoration:none;'>"
        "<img src=':/help/som-imersivo/panel.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kAmbiencePanelThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Os sons ficam em seis cartões: Natureza, Chuva e mar, Lugares, Música calma, Aventura "
        "e Suspense. Abra um cartão e clique num som pra tocar. Dá pra misturar: uma música por "
        "vez (escolher outra troca a que está tocando) e até 3 sons junto com ela, como chuva, "
        "fogueira ou cidade. Clicar de novo num som tira ele da mistura."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Em Mesa você ajusta o volume de cada som e o volume geral, escolhe uma mistura pronta "
        "e pode pedir pro som desligar sozinho em 15, 30 ou 60 minutos. A mistura e os volumes "
        "ficam salvos pra próxima vez que você abrir o app."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Gostou de uma combinação? Clique em Salvar esta mistura e dê um nome: ela vira uma "
        "pílula ao lado das prontas. Salvar com o mesmo nome atualiza a mistura; duplo clique na "
        "pílula renomeia, e o × dela exclui (com Desfazer logo em seguida)."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Pra usar suas próprias músicas, coloque arquivos .mp3 ou .ogg na pasta de sons (botão "
        "Abrir pasta). Elas aparecem num cartão novo, Suas músicas."));

    return html;
}

// Conteúdo escrito pelo usuário em help-panel/additional-resources/reminders/, montado aqui em HTML.
QString HelpPanel::remindersContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Fica na barra superior, ao lado do Som Imersivo. Um aviso vermelho aparece no botão "
        "quando você tem lembretes ativos."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/lembretes/panel.png' style='text-decoration:none;'>"
        "<img src=':/help/lembretes/panel.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kReminderPanelThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Digite o texto do lembrete e aperte Enter (ou o \"+\") pra criá-lo. Se marcar "
        "\"Notificar às\", escolha um horário do dia — ao chegar nesse horário, um aviso "
        "aparece dentro do próprio app (não é uma notificação do Windows). Lembretes não têm "
        "data específica (só horário), nem prioridade, nem vínculo com capítulos ou documentos "
        "— são só lembretes de texto livre mesmo."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/lembretes/notification.png' style='text-decoration:none;'>"
        "<img src=':/help/lembretes/notification.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kReminderNotificationThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Marque o quadradinho de um lembrete pra concluí-lo; ele vai pra uma lista de "
        "\"Concluídos\" que pode ser expandida ou escondida, com opção de limpar tudo de uma "
        "vez."));

    return html;
}

QString HelpPanel::sceneVariationContent() const
{
    QString html;
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Caso você tenha escrito uma cena, gostou dela, mas por algum motivo quer reescrevê-la, "
        "dá pra fazer isso sem perder a cena que já escreveu — e é mais simples do que parece."));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "No painel de Manuscrito, acesse a sua cena diretamente — essa opção não é acessível em "
        "capítulos completos, só em cenas isoladas. Então você precisa abrir a cena sozinha no "
        "editor, não o capítulo inteiro."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/variacao-cenas/scene-on-manuscript.png' style='text-decoration:none;'>"
        "<img src=':/help/variacao-cenas/scene-on-manuscript.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kSceneVarManuscriptThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Quando a cena abrir sozinha, aparece um botão discreto ao lado do nome dela, na barra "
        "superior. Clique nele — sim, ele é bem pequeno e discreto mesmo, é de propósito."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/variacao-cenas/button.png' style='text-decoration:none;'>"
        "<img src=':/help/variacao-cenas/button.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kSceneVarButtonThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "Ao clicar, aparecem três opções: nova, primária e apagar."));
    html += QStringLiteral(
        "<p align='center'>"
        "<a href='zoom:/help/variacao-cenas/options.png' style='text-decoration:none;'>"
        "<img src=':/help/variacao-cenas/options.png' width='%1'>"
        "<br><span style='font-size:11px;color:%2;'>%3</span>"
        "</a>"
        "</p>"
    ).arg(QString::number(kSceneVarOptionsThumbWidth), Theme::textMuted(), tr("Clique para expandir"));

    html += QStringLiteral("<p>%1</p>").arg(tr(
        "<b>+ nova</b> cria outra variação da cena: um popup pede um nome pra ela e, ao "
        "confirmar, a variação já abre em branco no editor, pronta pra escrever."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "<b>★ primária</b> define qual variação é a principal — é ela que aparece quando o "
        "capítulo inteiro é aberto de uma vez e também a que sai na exportação."));
    html += QStringLiteral("<p>%1</p>").arg(tr(
        "<b>✕ apagar</b> exclui a variação que está aberta no momento."));

    return html;
}

// Os passos que o conteúdo já escreve como "<b>1- Título.</b>" viram âncoras
// (step-1, step-2…) com o número discreto na frente; a lista dos títulos
// alimenta o "Neste tópico" e a busca. Em cima entram o grupo e o título.
QString HelpPanel::decorate(const QString& id, const QString& html, QStringList* steps) const
{
    static const QRegularExpression stepRe(QStringLiteral("<b>(\\d+)- ([^<]+)</b>"));
    QString out;
    int last = 0;
    auto it = stepRe.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        QString title = m.captured(2).trimmed();
        if (title.endsWith(QLatin1Char('.'))) title.chop(1);
        if (steps) steps->append(title);
        out += html.mid(last, m.capturedStart() - last);
        out += QStringLiteral("<a name=\"step-%1\"></a><span style=\"color:%2; font-weight:600;\">%1</span>&nbsp;&nbsp;"
                              "<span style=\"color:%3; font-size:15px; font-weight:600;\">%4</span>")
                   .arg(m.captured(1), Theme::textMuted(), Theme::textBright(), title);
        last = m.capturedEnd();
    }
    out += html.mid(last);

    const int g = groupOf(id);
    const QString head = QStringLiteral(
        "<p style=\"margin:0 0 4px 0; color:%1; font-size:10px; font-weight:bold; letter-spacing:1.4px;\">%2</p>"
        "<p style=\"margin:0 0 14px 0; color:%3; font-family:'Lora','Georgia',serif; font-size:26px; font-weight:600;\">%4</p>")
        .arg(Theme::accentDefault(), g >= 0 ? m_groups.at(g).label.toUpper().toHtmlEscaped() : QString(),
             Theme::textBright(), labelOf(id).toHtmlEscaped());
    return head + out;
}

// Leitor de tela (21/12/2026): cada print da Ajuda é um link com a legenda
// "Clique para expandir", e era só isso que o leitor falava, 95 vezes, sem
// dizer do que era a imagem. Com o leitor ligado, a legenda ganha o passo a
// que o print pertence ("Imagem: Calendário. Clique para expandir"). Sem
// leitor, a Ajuda fica como sempre foi.
QString HelpPanel::describeShots(const QString& html, const QString& topicTitle)
{
    static const QRegularExpression re(
        QStringLiteral("<a name=\"step-\\d+\"></a><span[^>]*>\\d+</span>&nbsp;&nbsp;<span[^>]*>([^<]*)</span>"
                       "|(<a href='zoom:[^']*'[^>]*>)(.*?)(</a>)"),
        QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression caption(QStringLiteral("<span([^>]*)>([^<]*)</span>\\s*$"));
    QString out;
    QString where = topicTitle;
    int last = 0;
    auto it = re.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        out += html.mid(last, m.capturedStart() - last);
        last = m.capturedEnd();
        if (!m.captured(1).isNull() && m.captured(2).isNull()) {   // um passo novo
            where = m.captured(1).trimmed();
            out += m.captured(0);
            continue;
        }
        QString inner = m.captured(3);
        const QString said = tr("Imagem: %1.").arg(where);
        const auto c = caption.match(inner);
        if (c.hasMatch())
            inner.replace(c.capturedStart(), c.capturedLength(),
                          QStringLiteral("<span%1>%2 %3</span>").arg(c.captured(1), said, c.captured(2)));
        else
            inner += QStringLiteral("<br>") + said;
        out += m.captured(2) + inner + m.captured(4);
    }
    out += html.mid(last);
    return out;
}

void HelpPanel::updateContent()
{
    if (!m_content) return;
    QStringList steps;
    QString html = decorate(m_selectedId, contentFor(m_selectedId), &steps);

    // Anterior / próximo, na ordem dos grupos.
    QStringList order;
    for (const Group& g : std::as_const(m_groups)) order += g.topicIds;
    const int i = order.indexOf(m_selectedId);
    auto link = [&](const QString& id, const QString& kicker, bool right) {
        if (id.isEmpty()) return QString();
        return QStringLiteral("<td%1 width=\"50%\"><a href=\"go:%2\" style=\"text-decoration:none;\">"
                              "<span style=\"color:%3; font-size:10px; letter-spacing:0.8px;\">%4</span><br>"
                              "<span style=\"color:%5; font-size:13.5px;\">%6</span></a></td>")
            .arg(right ? QStringLiteral(" align=\"right\"") : QString(), id, Theme::textMuted(),
                 kicker.toHtmlEscaped(), Theme::textPrimary(), labelOf(id).toHtmlEscaped());
    };
    const QString prev = i > 0 ? order.at(i - 1) : QString();
    const QString next = i >= 0 && i + 1 < order.size() ? order.at(i + 1) : QString();
    html += QStringLiteral("<hr style=\"margin-top:22px;\"><table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\"><tr>%1%2</tr></table>")
                .arg(prev.isEmpty() ? QStringLiteral("<td width=\"50%\"></td>") : link(prev, tr("‹ ANTERIOR"), false),
                     link(next, tr("PRÓXIMO ›"), true));

    if (A11y::screenReaderOn()) html = describeShots(html, labelOf(m_selectedId));
    m_content->setHtml(html);
    m_content->verticalScrollBar()->setValue(0);
    rebuildToc(steps);
}

void HelpPanel::rebuildToc(const QStringList& steps)
{
    qDeleteAll(m_tocButtons);
    m_tocButtons.clear();
    while (QLayoutItem* it = m_tocLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    // Tópico sem passos numerados (texto corrido): a margem some e o texto usa a largura.
    m_tocPanel->setVisible(!steps.isEmpty());
    if (steps.isEmpty()) return;
    auto* title = new QLabel(tr("NESTE TÓPICO"), m_tocPanel);
    title->setObjectName(QStringLiteral("helpTocTitle"));
    m_tocLayout->addWidget(title);
    for (int s = 0; s < steps.size(); ++s) {
        auto* b = new QPushButton(QStringLiteral("%1. %2").arg(s + 1).arg(steps.at(s)), m_tocPanel);
        b->setObjectName(QStringLiteral("helpTocItem"));
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(steps.at(s));
        // Texto longo quebra em vez de alargar a margem.
        b->setMinimumWidth(0);
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        const QFontMetrics fm(b->font());
        b->setText(fm.elidedText(b->text(), Qt::ElideRight, kTocWidth - 34));
        connect(b, &QPushButton::clicked, this, [this, s]() {
            m_content->scrollToAnchor(QStringLiteral("step-%1").arg(s + 1));
        });
        m_tocLayout->addWidget(b);
        m_tocButtons << b;
    }
    m_tocLayout->addStretch(1);
    updateTocHighlight();
}

// Marca na margem o passo que está no topo da leitura.
void HelpPanel::updateTocHighlight()
{
    if (m_tocButtons.isEmpty()) return;
    QTextDocument* doc = m_content->document();
    auto* layout = doc->documentLayout();
    const int y = m_content->verticalScrollBar()->value() + 40;
    int current = 0;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        for (auto f = b.begin(); !f.atEnd(); ++f) {
            const QStringList names = f.fragment().charFormat().anchorNames();
            for (const QString& n : names) {
                if (!n.startsWith(QLatin1String("step-"))) continue;
                if (layout->blockBoundingRect(b).top() <= y) current = n.mid(5).toInt() - 1;
            }
        }
    }
    // No fim da rolagem, o último passo é o atual mesmo que não chegue ao topo.
    const QScrollBar* sb = m_content->verticalScrollBar();
    if (sb->maximum() > 0 && sb->value() >= sb->maximum()) current = m_tocButtons.size() - 1;
    for (int i = 0; i < m_tocButtons.size(); ++i) {
        QPushButton* b = m_tocButtons.at(i);
        const bool cur = i == current;
        if (b->property("current").toBool() == cur) continue;
        b->setProperty("current", cur);
        b->style()->unpolish(b);
        b->style()->polish(b);
    }
}

void HelpPanel::onAnchorClicked(const QUrl& url)
{
    if (url.scheme() == QStringLiteral("go")) {
        if (m_searchMode) setSearchMode(false);
        selectTopic(url.path());
        return;
    }
    if (url.scheme() == QStringLiteral("tour")) {
        emit tourRequested();
        return;
    }
    if (url.scheme() == QStringLiteral("tips")) {
        emit toolTipsRequested();
        return;
    }
    if (url.scheme() != QStringLiteral("zoom")) return;
    openImageZoom(QStringLiteral(":") + url.path());
}

void HelpPanel::openImageZoom(const QString& resourcePath)
{
    const QPixmap pix(resourcePath);
    if (pix.isNull()) return;

    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Ajuda"));

    auto* layout = new QVBoxLayout(dlg);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* label = new QLabel(dlg);
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);

    const QScreen* screen = QGuiApplication::screenAt(geometry().center());
    if (!screen) screen = QGuiApplication::primaryScreen();
    QSize maxSize = screen ? screen->availableGeometry().size() * 0.85 : QSize(1200, 800);
    QPixmap shown = pix;
    if (shown.width() > maxSize.width() || shown.height() > maxSize.height()) {
        shown = shown.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    label->setPixmap(shown);
    dlg->setFixedSize(shown.size());
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void HelpPanel::openTopic(const QString& id)
{
    // Pedida de dentro de uma janela que trava o app (o passo a passo do Novo
    // projeto): a Ajuda abre modal por cima dela, senão ficaria travada atrás.
    // Ao fechar, volta a ser janela comum (hideEvent).
    QWidget* modal = QApplication::activeModalWidget();
    const bool overModal = modal && modal != this;
    if (overModal != (windowModality() == Qt::ApplicationModal)) {
        if (isVisible()) hide();
        setWindowModality(overModal ? Qt::ApplicationModal : Qt::NonModal);
    }
    selectTopic(id);
    m_positioned = true;
    show();
    raise();
    activateWindow();
    focusForReader();
}

void HelpPanel::openNear(const QRect& anchorGlobal, Qt::Edge barSide)
{
    if (!m_positioned) {
        m_positioned = true;
        QPoint pos(anchorGlobal.right() - width(), anchorGlobal.bottom() + kGapBelowAnchor);
        const QScreen* screen = QGuiApplication::screenAt(anchorGlobal.center());
        if (screen) {
            // Alinhado à direita do anchor (não à esquerda) quando a barra é
            // horizontal — constrói um anchor sintético já deslocado, pra
            // reaproveitar o mesmo AnchorUtils::positionNear dos outros popups.
            QRect effectiveAnchor = anchorGlobal;
            if (barSide == Qt::TopEdge || barSide == Qt::BottomEdge) {
                effectiveAnchor.moveLeft(anchorGlobal.right() - width());
                effectiveAnchor.setWidth(width());
            }
            pos = AnchorUtils::positionNear(effectiveAnchor, size(), barSide,
                                             screen->availableGeometry(), kGapBelowAnchor);
        }
        move(pos);
    }
    show();
    raise();
    activateWindow();
    focusForReader();
}

// Com leitor de tela, a Ajuda abre com o foco na lista de tópicos (o leitor
// diz o tópico aberto), e não no primeiro botão do trilho, a vários Tabs dela.
void HelpPanel::focusForReader()
{
    if (!A11y::screenReaderOn() || !m_list) return;
    QWidget* target = m_searchMode && m_searchEdit && m_searchEdit->isVisible() ? static_cast<QWidget*>(m_searchEdit)
                                                                                : static_cast<QWidget*>(m_list);
    QTimer::singleShot(0, this, [target = QPointer<QWidget>(target)]() {
        if (target && target->isVisible()) target->setFocus(Qt::TabFocusReason);
    });
}

void HelpPanel::hideEvent(QHideEvent* e)
{
    QFrame::hideEvent(e);
    if (windowModality() != Qt::NonModal)
        QTimer::singleShot(0, this, [this]() { if (!isVisible()) setWindowModality(Qt::NonModal); });
}
