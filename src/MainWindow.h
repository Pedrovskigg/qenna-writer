#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "BackupService.h"
#include "PovPicker.h"
#include "CharacterDetector.h"
#include <QPointer>
#include <QPixmap>
#include <QRectF>
#include <functional>
#include "ConstrutorStore.h"
#include "TerritorioStore.h"
class WorldStore;
class CriadorWindow;
#include "DialogueStore.h"
#include "EditorHost.h"
#include "MemoriesStore.h"
#include "GanchoStore.h"
#include "PresenceTypes.h"
#include "RepetitionDetector.h"
#include "BookSeams.h"
#include "SceneBreaks.h"
#include "PageBackgroundUi.h"
#include "TopToolbar.h"
#include "Exporter.h"

#include <QColor>
#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QTextCursor>
#include <QTextEdit>
#include <functional>
#include <memory>
#include <optional>

class QLabel;
class QScrollArea;
class QScrollBar;
class QTextEdit;
class QTimer;
class QPropertyAnimation;
// TopToolbar já incluído acima (necessário para TopToolbar::AlignScope)
class ImageOverlay;
class ImageHandlesOverlay;
class QMimeData;
class LeftBar;
class RightBar;
class DrawerListPanel;
class ManuscriptPanel;
class ProjectDrawerPanel;
class ProjectModel;
class DocCache;
class EditorHost;
class VariationBar;
class DocHeaderBar;
class GrannaNotifier;
class ScreenplayCompleter;
class ProjectSaver;
class WordCounter;
class WordCountPanel;
class RefMenuPanel;
class PensarioPanel;
class StatsPanel;
class ElementsStore;
class SpellChecker;
#include "SpellHighlighter.h"
class SpellEditor;
class SettingsPanel;
class SelectionPopup;
class ThemesPanel;
class ProjectInfoPanel;
class ProjectInfoHover;
class BondPopup;
class BondViewPanel;
class AISelectionChat;
class AIChatPanel;
class MarkerStore;
class NotesStore;
class MapPinsStore;
class GroupPicker;
class MarkerPickPopup;
class MarkerHoverPopup;
class AmbienceManager;
class AmbiencePanel;
class GlossaryStore;
class HelpPanel;
class OnboardingTour;
class GlossaryAddPopup;
class MemoriesStore;
class MemoryAddPopup;
class ConstrutorStore;
class ConstrutorMentionAddPopup;
class TerritorioWindow;
class TerritorioMentionAddPopup;
class MainMenuDialog;
class UpdateBanner;
class BackgroundWidget;
class RemindersStore;
class RemindersPanel;
class GroupsPanel;
class LousaPanel;
class MesaPanel;
class RecentesFeed;
struct RecentItem;
struct Chapter;
class OutlinePanel;
class TimelinePanel;
class CharacterSheetPanel;
class SheetTemplatesStore;
class MentionPopup;
class UpdateChecker;
class QNetworkAccessManager;
class QNetworkReply;
class QProgressBar;
class QTextBrowser;
class AutoNavHint;
class PageGlow;
class TypistOverlay;
class QToolButton;
class FindBar;
class GlobalSearchPanel;

namespace carto { class Panel; struct ProjectLink; }

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void setAvailableFontFamilies(const QStringList &families);
    bool hasProjectLoaded() const { return !projectRoot.isEmpty(); }
#ifdef Q_OS_LINUX
    // Teste do .deb na nuvem (QENNA_TEST_DEB_UPDATE no main.cpp): instala o
    // .deb dado pelo mesmo caminho da atualização de verdade.
    void runDebUpdateTest(const QString& debPath) { launchDownloadedInstaller(debPath); }
#endif

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    // A altura/largura "real" da janela maximizada só existe depois que o
    // window manager efetivamente mostra a janela — no construtor,
    // this->height()/width() ainda refletem o resize(1100,800) provisório.
    // Sem isso, a TopToolbar vertical (que usa height() pra se dimensionar)
    // fica montada pra uma altura errada até o usuário mexer na janela na
    // mão (o que dispara resizeEvent de verdade e conserta sozinho).
    void showEvent(QShowEvent *event) override;
    // Corpo comum de resizeEvent/showEvent — reposiciona toda a chrome
    // flutuante (toolbar, painéis, hotzones) a partir das dimensões atuais
    // da janela.
    void relayoutChrome();
    void changeEvent(QEvent *event) override;

private:
    // Painéis e popups flutuantes são janelas Tool + StaysOnTop: ficam por
    // cima de QUALQUER programa, e o fechamento deles só escuta clique dentro
    // do app. Minimizar ou trocar de programa deixava o painel aberto
    // flutuando sobre o navegador. Aqui eles são escondidos quando a janela
    // minimiza ou o app perde o foco, e os mesmos voltam quando o app volta.
    // Popups de hover (Qt::ToolTip ou propriedade "qennaNoRestore") só somem.
    void suspendFloatingPopups();
    void restoreFloatingPopups();
    QList<QPointer<QWidget>> m_suspendedPopups;

    void setupEditor();
    void setupToolbar();
    void updateEditorContainerMargins();
    void applyEditorStyle();
    void formatPastedRange(int from, int to);
    void applyTextColor();
    void applyEditorFont();
    // Modo de página: em quantas folhas um HTML cai, montado como o editor monta (contador de páginas).
    int sheetsLikeEditor(const QString& html, bool manuscript) const;
    QString sheetStamp() const;
    void updateDocCachePinnedKeys();

    // Camadas de ExtraSelections do editor — focus mode (cor do bloco focado)
    // e find (highlight da busca local) precisam coexistir. Cada chamador
    // atualiza só a sua camada via setEditorSelectionsLayer e o helper aplica
    // a união no editor.
    void setEditorSelectionsLayer(const QString& layer, const QList<QTextEdit::ExtraSelection>& sels);
    void positionFindBar();
    void positionGlobalSearchPanel();

    void setFontFamily(const QString &family);
    // Fonte só do trecho selecionado (ou do que for digitado daqui em diante);
    // vazio devolve o trecho pra fonte do projeto. Ver TrechoFont.h.
    void setTrechoFont(const QString &family);
    void setFontSize(qreal pt);
    void setLineHeight(int percent);
    void applyProjectTypeDefaults();
    QHash<QString, QString> screenplayCastCues() const;
    QMap<QString, int> screenplayLocations() const;
    void updateScreenplayGuide();
    void importFountainIntoProject(const QString& path);
    // Livro com o nome do projeto (vira o ativo). Devolve o id.
    QString createDefaultManuscript();
    // Projeto novo: livro + Capítulo 1 aberto no editor.
    bool seedFirstChapter();
    // O "?" de cada painel (10/12/2026): o passo a passo daquele painel, na hora,
    // mesmo pra quem já viu ou recusou a ajuda do projeto novo.
    void showPanelTips(const QString& id);
    bool m_forceTips = false;   // toolTipsDue diz sim enquanto o "?" pede
    void onAlignmentRequested(Qt::Alignment alignment, TopToolbar::AlignScope scope);
    void setFirstLineIndent(bool enabled);
    void setParagraphSpacingBefore(int px);
    void setParagraphSpacingAfter(int px);
    void setBold(bool enabled);
    void setItalic(bool enabled);
    void setUnderline(bool enabled);
    void setStrikethrough(bool enabled);
    void syncInlineFormatButtons();
    void setFocusMode(bool enabled);
    void setReadMode(bool enabled);
    void positionReadModeHotzones();
    void updateFocusedBlock();
    void onAddImageRequested();
    void onNewProjectRequested();
    void onNewIdeaRequested();
    void maybeOfferThemeWelcome();
    // Passeio de boas-vindas (07/12/2026; MainWindowTour.cpp): a janelinha no
    // projeto novo e os balões nas barras. invite=false: direto no passeio (Ajuda).
    void maybeOfferTour();
    void startTour(bool invite);
    // Dicas das ferramentas (07/12/2026): é hora de mostrar as desta ferramenta?
    bool toolTipsDue(const QString& id) const;
    void markToolTipsSeen(const QString& id);
    void replayToolTips();   // Ajuda › "Rever as dicas das ferramentas"
    // As das ferramentas da janela (Tutorial Lab 2, MainWindowToolTips.cpp): um
    // vigia vê qual está aberta e solta os balões dela na primeira vez.
    void armToolTips();
    void pollToolTips();
    bool toolTipToolOpen(const QString& id) const;
    void startToolTipsFor(const QString& id);
    QTimer* m_toolTipPoll = nullptr;
    QPointer<OnboardingTour> m_toolTip;
    QString m_toolTipId, m_toolTipCandidate;
    void onOpenProjectRequested();
    void onSettingsRequested();
    void onExportRequested();
    void onThemePanelRequested();
    void onThemeChanged();
    void onEditorLayoutChanged();
    void onUiScaleChanged();
    void applyEditorLayout();
    int editorSidePadding() const;
    QString editorPageCss() const;
    QString m_editorPageBgCss;
    void resizeEditorColumnToViewport();
    // Altura útil da "folha" visível (viewport do editorScroll menos elementos
    // fora da folha). É o teto natural do comprimento de página: acima disso a
    // folha seria cortada fora da janela.
    int availableSheetHeight() const;
    // Altura que a faixa de titulo rouba da folha; 0 quando ela nao existe.
    int docHeaderExtent() const;
    void applyPageShadow();
    // Modo de página (folhas separadas, tipo o Layout de Impressão do Word).
    // Preferência global (QSettings editor/pageMode), como a largura da página.
    bool pageModeEnabled() const;
    void setPageModeEnabled(bool on);
    void applyBackgroundFromTheme();
    void applySpellLanguageFromModel();
    // Aviso curto no rodapé do editor, some sozinho.
    void showEditorToast(const QString& text, int durationMs = 1800);
    void positionWordCountPanel();
    void positionDocTabs();
    void refreshDocTabs();
    void positionSidePanels();
    // Reaplica nos paineis flutuantes a largura da chrome (barras) que eles
    // precisam evitar. Tem que rodar DEPOIS da janela aparecer — ver definicao.
    void updatePanelInsets();
    // Ficha de Personagem: painel embutido que substitui o editor para itens isSheet.
    CharacterSheetPanel* ensureCharacterSheetPanel();
    void showCharacterSheet(const QString& itemId);
    void hideCharacterSheet();
    void positionCharacterSheet();
    bool confirmDiscardOrSave(bool* discarded = nullptr);
    // "Nova Ideia": formaliza o rascunho solto (sem projeto) num projeto de
    // verdade — roda o wizard enxuto (nome + pasta) e migra o capítulo
    // solto pro manuscrito recém-criado. No-op se não houver rascunho ativo.
    void formalizeIdeaDraft();
    // Ponto único dos gatilhos explícitos de salvar (Ctrl+S / botão da
    // toolbar): redireciona pro wizard de formalização quando em modo
    // "Nova Ideia", ou salva normalmente.
    void triggerManualSave();
    bool loadProjectFrom(const QString& root, QString* errorOut = nullptr);
    void rememberLastProject(const QString& root);
    QString loadLastProjectPath() const;
    QStringList loadRecentProjects() const;
    void saveRecentProjects(const QStringList& list);
    void openMainMenu();
    void rememberLastDocFor(const QString& root);
    void restoreLastDocFor(const QString& root);
    // "Onde parei" da gaveta de Manuscritos (QSettings por projeto).
    void recordResumePoint();
    void loadResumeTrail();
    void editChapterDetails(const QString& chapterId);
    QList<PovPicker::Option> povOptionsFor(const QString& manuscriptId, const QString& chapterId) const;
    QString narratorElementId() const;
    void resumeAt(const QString& manuscriptId, const QString& chapterId, int sceneIndex,
                  const QString& sentence, int position);
    void applyProjectRoot(const QString& root);
    void closeProject();

    // Pensário: abre o documento de um comentário e salta até o trecho.
    void openMarkerInEditor(const QString& docKey, int start, int end, const QString& text);
    EditorHost::ViewMode viewModeForDocKey(const QString& docKey) const;

    // Mira (chat de IA): citação clicável — abre o capítulo/ficha referenciado.
    void openDocKeyInEditor(const QString& docKey);

    // Depois que o autor renomeia um elemento pelo diálogo de edição do item,
    // oferece propagar o nome novo pro resto do projeto (prosa, @menções,
    // fichas, variações de cena). Silencioso quando não há nada a trocar.
    void offerProjectWideRename(const QString& elementId, const QString& oldName,
                                const QString& newName);
    QString currentEditorDocTitle() const;

    void openMarkerPickerForSelection(bool withComment);
    void openMarkerPickerForEdit(const QString& markerId);
    void applyMarkerFromPicker(const QColor& color, const QString& comment);
    void removeMarkerFromPicker();
    bool markerAtViewportPos(const QPoint& viewportPos, QString& outId,
                             QRect& outBoundsGlobal) const;

    void showReminderToast(const QString& title, const QString& body, const QString& reminderId = QString());
    // Atualiza o texto "Último backup: ..." e o estado do botão "Fazer backup
    // agora" no SettingsPanel a partir do projeto aberto no momento.
    void refreshBackupStatusLabel();
    // Espaço reservado nessa borda da janela por causa de uma barra de chrome
    // fixa (hoje só a TopToolbar, que mora no Top ou no Right conforme
    // configuração) — 0 se nenhuma barra ocupa esse lado. Centraliza a conta
    // que antes cada função de posicionamento (~10 delas) fazia na mão
    // assumindo "toolbar sempre no topo"; qualquer nova barra móvel futura
    // (ex.: LeftBar) só precisa entrar aqui, não em cada função de novo.
    int chromeInset(Qt::Edge edge) const;
    // So a chrome que FLUTUA por cima do conteudo (ver definicao).
    int floatingChromeInset(Qt::Edge edge) const;
    // Geometria do toolbarHolder (filho flutuante fora do layout system) —
    // faixa horizontal no topo, ou coluna vertical na direita, conforme
    // toolbar->barSide(). Chamado nos 3 lugares que antes duplicavam essa
    // conta na mão (setCentralWidget, resizeEvent, onUiScaleChanged).
    void layoutToolbarHolder();
    void syncRibbonPageCenter();
    // Reage a uma troca de lado da barra AO VIVO (holder, faixa de titulo,
    // insets dos paineis, layout do editor). Ver TopToolbar::setBarSide.
    void applyToolbarSide();
    // Refaz a geometria do editor depois que a chrome muda (ver definicao).
    void relayoutEditorForChrome();
    // --- modo focado: revelar/esconder as barras no hover ---
    // Verdadeiro enquanto houver painel, menu ou popup aberto: nesse estado a
    // barra NAO recua, senao ela some por baixo do proprio menu que abriu.
    bool chromeBusy() const;
    // Esconde com atraso (ver kChromeHideDelayMs) e cancela se o mouse voltar.
    void scheduleChromeHide(QWidget* bar);
    void cancelChromeHide(QWidget* bar);
    void revealToolbarChrome();
    void revealLeftBarChrome();
    void hideToolbarChrome();
    void hideLeftBarChrome();
    // Fade de opacidade. `onFinished` roda no fim (pra so esconder depois).
    void fadeChrome(QWidget* target, bool appearing, std::function<void()> onFinished = {});

    QTimer* m_toolbarHideTimer = nullptr;
    QTimer* m_leftBarHideTimer = nullptr;
    // Folha de personagem/cenário/objeto aberta ao lado da gaveta (sem modal):
    // uma de cada vez, e fecha ao trocar de projeto.
    QPointer<QDialog> m_elementSheet;
    QPointer<OnboardingTour> m_tour;
    // "O mapa se mudou de casa" (10/12/2026): uma vez, pra quem já usava o Qenna
    // quando o Mapa saiu da LeftBar e foi morar no Criador de Mundos.
    QPointer<OnboardingTour> m_mapMoved;
    void maybeShowMapMoved();
    void startMapMoved();
    QPointer<QPropertyAnimation> m_toolbarFade;
    QPointer<QPropertyAnimation> m_leftBarFade;
    // Reage a LeftBar trocar de lado (ordem no layout, hotzone do modo focado,
    // paineis flutuantes que abriam colados nela).
    void applyLeftBarSide();
    void positionReminderToast();

    // Atualizações (GitHub Releases): checagem silenciosa no startup; se
    // houver versão nova, mostra um toast com botão pra baixar+instalar.
    void showUpdateToast(const QString& version, const QString& downloadUrl,
                         const QString& releaseNotes);
    void positionUpdateToast();
    void startUpdateDownload();
    void cancelUpdateDownload();
    void showUpdateDownloadError(const QString& message);
    void resetUpdateToastIdle();
    // Faixa grande do menu principal: mostra a versão nova do app se o menu
    // estiver aí e o usuário não disse "Depois".
    void syncMenuUpdateBanner();
    void launchDownloadedInstaller(const QString& destPath);
    QString cachedUpdateSetup(const QString& version) const;
#ifdef Q_OS_LINUX
    bool linuxSelfUpdatePossible() const;
    // Instalado pelo .deb (em /opt/qenna-writer) e com a janela de senha do
    // sistema (pkexec): a atualização baixa o .deb novo e instala sozinha.
    bool linuxDebUpdatePossible() const;
    void installDebUpdate(const QString& debPath);
#endif
    QString updateActionText() const;
    UpdateBanner* menuUpdateBanner() const;

    void closeBondPopup();
    void closeBondViewPanel();
    void openBondCreatePopup(const QString& drawerKey, const QString& fromItemId,
                             const QString& toItemId, const QPoint& spawnGlobal);
    void openBondViewPanel(const QString& drawerKey, const QString& bondId,
                           const QPoint& spawnGlobal);
    void openBondEditPopup(const QString& drawerKey, const QString& bondId,
                           const QPoint& spawnGlobal);
    void createDocFromBond(const QString& drawerKey, const QString& bondId);
    void createDocFromSelection();
    void saveSelectionDocTo(const QString& drawerKey);
    void saveSelectionEventTo(const QString& laneId);
    class QuickSavePopup* ensureQuickSavePopup();
    void generateImageFromSelection();
    void createTimelineEventFromSelection();
    // Abre o popup de "Adicionar à memória…" a partir da seleção atual.
    void addSelectionToMemory();
    // Abre a fonte da memória no editor e seleciona o trecho ("Ctrl+F" auto).
    void openMemoryInEditor(const MemoriesStore::Memory& mem);
    // Ganchos (MainWindowGanchos.cpp).
    bool ganchoPassageFromSelection(GanchoStore::Passage* out, QString* sourceLabel, QPoint* anchor);
    void markSelectionAsGancho();
    void fulfillGanchoFromSelection();
    void openGanchoPassage(const GanchoStore::Passage& passage);
    void ganchoNoticeAfterChange(const QString& id);
    void checkGanchoDeadlines();
    // Trechos (MainWindowTrechos.cpp, 23/12/2026): incerto, reescrita e o painel.
    void setupTrechos(QWidget* container);
    void markSelectionAsTrecho(bool reescrita);
    void markSelectionForReview();
    void applyTrechosToEditor();
    void refreshTrechoVisuals();
    void scheduleTrechoVisuals();
    bool trechoHoverAt(const QPoint& viewportPos);
    void onTrechoAction(const QString& id, int action, int arg);
    // "Ler a cena sem este trecho": o trecho some da tela (fica no arquivo) e vira [...].
    void setTrechoHidden(const QString& id, bool hidden);
    void rehighlightTrechoRange(int from, int to);
    QList<QPair<QRect, QString>> paintHiddenTrechos(class QPainter& p, const QRect& clip);
    bool trechoHiddenClick(const QPoint& viewportPos);
    void trechoHiddenHover(const QPoint& viewportPos);
    void appendTrechoTails(const class QTextBlock& b, QVector<SpellHighlighter::HiddenSpan>& out) const;
    void paintTrechoChip(class QPainter& p, const class QTextBlock& b, const class QTextLayout* layout, int at,
                         const QString& label, const QRect& clip, const QPoint& mouse,
                         QList<QPair<QRect, QString>>& tips);
    bool trechoChipClick(const QPoint& viewportPos);
    bool trechoKeyIntercept(class QKeyEvent* e);
    void guardCursorFromHiddenTrechos();
    void switchTrechoVersion(const QString& id, int version, bool fresh, bool quiet = false);
    void openTrechoInEditor(const QString& kind, const QString& docKey, const QString& id);
    QString trechoDocKeyAt(int position) const;
    int trechoSceneAt(int position) const;
    // Abre o popup de "Salvar como menção ao sistema…" a partir da seleção atual.
    void addSelectionToConstrutorMention();
    void addSelectionToTerritorioMention();
    // Abre a janela de chat da assistente de IA a partir da seleção atual.
    void openAISelectionChat();
    void closeAISelectionChat();
    // Nomes dos personagens já com presença confirmada no documento aberto
    // (cena ou capítulo) — contexto barato injetado automaticamente na IA.
    QString currentSceneCharacterNames() const;
    // LeftBar "Lê a cena": os elementos da folha aberta vão pra barra e pra
    // faixa "Nesta cena" do painel da gaveta.
    void refreshLeftBarScene();
    void refreshDrawerSceneStrip();
    // Abre a fonte de uma menção do Construtor no editor ("Ctrl+F" auto).
    void openConstrutorMentionInEditor(const ConstrutorStore::Mention& mention);
    // Reconstrói o ViewMode a partir de uma origem (capítulo/cena/gaveta) e faz
    // um "Ctrl+F" automático pelo início de searchText — lógica compartilhada
    // por openMemoryInEditor/openConstrutorMentionInEditor (mesmo shape de
    // origem, tipos de dono diferentes).
    void reopenSourceLocation(const QString& sourceType, const QString& chapterId,
                               int sceneIndex, const QString& manuscriptId,
                               const QString& itemId, const QString& searchText);
    // Abre a fonte de um diálogo detectado no editor e seleciona o trecho.
    void openDialogueInEditor(const DialogueStore::Dialogue& dlg);
    // Edição vinda do Pensário: altera o HTML autoritativo, nunca apenas a
    // cópia em DialogueStore, e então reanalisa o capítulo afetado. — Mira
    void editDialogueFromPensario(const DialogueStore::Dialogue& dialogue, const QString& replacement);
    void setupMesa();
    void loadMesa();
    void unloadMesa();
    void flushMesa();
    void openRecentItem(const RecentItem& item);
    LousaPanel* ensureLousaPanel();
    TimelinePanel* ensureTimelinePanel();  // cria o painel (lazy) e devolve
    OutlinePanel* ensureOutlinePanel();    // idem, pro Outline Mode
    // Cria (lazy) e devolve a janela do Criador de Mundos, já com as duas
    // stores/provider injetados — o Construtor mora embutido nela, não tem
    // mais janela própria.
    TerritorioWindow* ensureTerritorioWindow();
    // Criador de Mundos 3.0 (janela nova, em construção na branch criador-3).
    CriadorWindow* ensureCriadorWindow();
    void syncCriadorSources();
    void openCriadorSystem(const QString& systemId, const QString& nodeId);
    void openCriadorPlace(const QString& placeId, const QString& nodeId);
    CriadorWindow* criadorWindow = nullptr;
    void showCartoPanel();
    void connectCartoProject();
    carto::ProjectLink cartoProjectLink();
    // A sala de leitura do e-book (EbookRoom): "Ler como e-book" no menu do Q,
    // F8 e o botão de e-reader do Manuscrito. Salva o projeto antes de abrir,
    // pro disco refletir as edições (mesmo racional do onExportRequested).
    // Manuscrito vazio = o do capítulo aberto (ou o primeiro).
    void openReaderPreview(const QString& manuscriptId);
    // O estilo de parágrafo do projeto, pro Exporter.
    Exporter::DocStyle exportDocStyle() const;
    // Exporta de verdade (diálogo de destino, toast, erro).
    void runExport(const Exporter::Selection& sel);
    // Texto puro de um doc do projeto p/ a descrição de um evento da timeline.
    // linkKey: "ch:<id>" | "sc:<id>" | "doc:<id>". Trunca em ~600 palavras + aviso.
    // maxWords <= 0 = texto inteiro (o resumo pela IA no Preencher da Timeline)
    QString docTextForLink(const QString& linkKey, int maxWords = 600);
    // A cena que começa depois da quebra de número breakIndex no editor (título,
    // tempo, Flashback) — pro desenho da quebra (SceneBreaks).
    SceneBreaks::Info sceneBreakInfo(int breakIndex) const;
    // Abertura de capítulo (BookSeams): o que o nó mostra pra um capítulo, e o
    // menu do estilo (botão direito na abertura ou no nome da faixa de cima).
    BookSeams::Info bookSeamInfo(const QString& chapterId) const;
    // O documento que a faixa de cima mostra. No livro inteiro é o capítulo no
    // topo da folha (como a cena no capítulo sozinho), não o do cursor: rolar
    // pra ler muda a faixa; as ferramentas continuam no capítulo do cursor.
    EditorHost::ViewMode headerViewMode() const;
    void showChapterOpeningMenu(const QPoint& globalPos);
    QList<QRect> m_seamHits;   // onde as aberturas foram pintadas, pro botão direito
    // Fundo da folha: as faixas do documento aberto (uma por cena no capítulo)
    // e o fundo de cada uma. Vazio = nada a pintar.
    QList<PageBg::Region> pageBackgroundRegions() const;
    // --- Operações de cena compartilhadas entre painéis --------------------
    // Vivem aqui, e não no ProjectModel, porque mexem no TEXTO da cena, que
    // fica no DocCache/disco e não no modelo. Tanto o painel de Manuscritos
    // quanto o Outline chamam estes métodos — a regra nunca mora na UI.
    //
    // HTML do capítulo, preferindo o cache e caindo pro disco. Devolve string
    // vazia se não achar em lugar nenhum.
    QString chapterHtmlForEdit(const Chapter* chapter) const;
    // Recarrega o editor se ele estiver mostrando justamente este capítulo
    // (ou uma cena dele), pra tela não ficar com o texto antigo.
    void reloadEditorIfShowingChapter(const QString& chapterId);
    // Reordena cena dentro do MESMO capítulo.
    void reorderSceneWithinChapter(const QString& chapterId, int srcIndex, int targetIndex);
    // Move cena de um capítulo pro outro, texto e metadados juntos. Recusa
    // (retorna false, sem tocar em nada) quando a origem tem uma cena só.
    bool moveSceneAcrossChapters(const QString& srcChapterId, int srcIndex,
                                 const QString& dstChapterId, int dstIndex);

    void navigateAdjacentChapter(int dir);
    void activateNavZone(int dir, const EditorHost::ViewMode& vm);
    void deactivateNavZone();
    void positionExternalScrollBar();
    void positionPageGlow();
    // Modo de página: manda pra mesa onde estão as folhas visíveis (a sombra de
    // cada uma, nos temas Animados e no Mac, é pintada por ela).
    void syncDeskPages();
    void positionAutoNavHint();

    bool findImageAt(const QPoint &viewportPos, QTextCursor &imageCursor) const;
    int detectAlignmentForImage(const QTextCursor &imageCursor) const;
    void showOverlayForImage(const QTextCursor &imageCursor);
    void hideOverlay();
    void changeSelectedImageWidth(int delta);
    void changeSelectedImageAlignment(int alignment);
    bool insertImagesFromMime(const QMimeData *mime);
    void repositionImageUi();
    int imageMaxWidth() const;
    bool handleImageMouse(QEvent *event);
    void detectScenesForPending();
    // insertedAt >= 0: uma quebra nova abriu a cena desse índice — a cena nova
    // entra ali e as seguintes levam título, resumo e marcador junto (sem isso,
    // uma quebra no meio do capítulo deslocava os dados das cenas de baixo).
    void detectScenesForPendingAt(int insertedAt);
    // Deriva a presença por CENA (docKey "...::scene:<id>") a partir de quem já
    // está confirmado/auto-marcado no capítulo inteiro + match de token na cena.
    // Sem popup de confirmação própria — a confirmação já aconteceu no capítulo.
    void syncScenePresenceForChapter(const QString& chapterId);
    // Botão em Configurações: roda syncScenePresenceForChapter em todos os
    // capítulos do projeto, um por tick de timer (não trava a UI, ver pedido
    // do usuário após crash anterior do detector rodando tudo de uma vez).
    void rescanAllChapterScenesPresence();
    // Lê um capítulo do docCache/disco (não do editor vivo) e roda o motor
    // de diálogos nele — usado pelo scan em lote abaixo. O timer de diálogo
    // "ao vivo" (dialogueDetectionTimer) continua separado, dedicado ao
    // capítulo aberto no editor.
    void scanChapterDialogues(const QString& chapterId);
    // Scan do documento aberto no editor (capítulo inteiro ou só a cena).
    void detectDialoguesInEditor();
    // Só os votos de gênero de um capítulo (sem atribuir falas) — 1ª passada
    // do scan em lote, pra todo capítulo ser lido já sabendo quem é quem.
    void learnDialogueGender(const QString& chapterId);
    // Motor de diálogos (DialogueDetector) sobre um capítulo já cortado em
    // cenas, com o resultado aplicado no DialogueStore. sceneScope =
    // DialogueStore::kWholeChapter quando `scenes` é o capítulo inteiro, ou
    // o índice da cena quando só ela foi lida (cena aberta sozinha).
    struct DialogueSceneInput { QString html; int sceneIndex = -1; QString label; };
    QVector<DialogueSceneInput> dialogueScenesFromChapterHtml(const Chapter& ch, const QString& html) const;
    void runDialogueScan(const Chapter& ch, const QVector<DialogueSceneInput>& scenes, int sceneScope);
    // Pensário: fala de figurante ("o delegado") atribuída à mão — pergunta se
    // a tag vira apelido do personagem e reescaneia os capítulos com ela.
    void offerExtraAsAlias(const QString& extraLabel, const QString& characterId);
    // Botão no Pensário > Diálogos: mesmo padrão incremental de
    // rescanAllChapterScenesPresence, mas pro motor de diálogos — evita ter
    // que abrir capítulo por capítulo em projetos grandes.
    void rescanAllChapterDialogues();
    // Toast flutuante (centro inferior da janela) com barra de progresso do
    // scan em lote acima — criado no primeiro tick, atualizado a cada um,
    // destruído no final. Aviso visual mais forte pedido pelo usuário depois
    // de ver o app "travar" (na real, só sem feedback) num projeto grande.
    void updateDialogueScanToast(int done, int total);
    void hideDialogueScanToast();
    // Diagnóstico do scan em lote: compara as falas de um capítulo antes e
    // depois do scan e lista no toast cada fala nova, cada troca de locutor e
    // cada fala que saiu — onde está e quem disse. Clicar numa fala abre ela
    // no editor. O toast fica aberto no fim até ser fechado.
    void logDialogueScanDiff(const QHash<QString, DialogueStore::Dialogue>& before, const QString& chapterId);
    void appendDialogueScanEntry(const QString& kind, const DialogueStore::Dialogue& d, const QString& who);
    QString dialogueScanSpeaker(const DialogueStore::Dialogue& d) const;
    void finishDialogueScanToast(int total);
    // Persiste neverIds/rejectedKeys em QSettings, por projeto — chamar
    // sempre que um dos dois mudar, pra decisão do usuário nunca precisar ser
    // repetida.
    void saveDetectionState();
    // Clique numa foto do aviso de presença no DocHeader: "Não está aqui" ou
    // "Nunca detectar".
    void onPresenceClicked(const QString& elementId, const QRect& globalRect);

    SpellEditor *editor;
    TopToolbar *toolbar;
    ImageOverlay *imageOverlay;
    // Alças de redimensionar e prévia do arraste da imagem selecionada.
    ImageHandlesOverlay *imageHandles = nullptr;
    enum class ImgDrag { None, Pending, Move, Resize };
    ImgDrag m_imgDrag = ImgDrag::None;
    QPoint m_imgPressPos;
    QRectF m_imgStartRect;
    int m_imgHandle = -1;
    int m_imgAlign = 1;
    int m_imgPreviewW = 0;
    int m_imgDropAlign = 1;
    QPixmap m_imgDragPixmap;
    bool m_imgHoverCursor = false;
    bool m_floatReflowPending = false;
    int m_floatReflowFrom = 0;
    LeftBar *leftBar;
    RightBar *rightBar = nullptr;
    // Largura da barra flutuante (13/11): 0 = automática (a de cada estilo),
    // 1 = a da folha, 2 = personalizada (m_barWidthPx).
    int m_barWidthMode = 0;
    int m_barWidthPx = 900;
    bool rightBarShown() const;
    QRect reminderAnchor(Qt::Edge* side) const;
    DrawerListPanel *drawerListPanel;
    ManuscriptPanel *manuscriptPanel;
    ProjectDrawerPanel *projectDrawerPanel = nullptr;   // botão Informações da LeftBar
    // Análise de presença por capítulo/cena — compartilhada entre o Drawer
    // (consistência) e a Timeline (trilhas automáticas de personagem).
    std::function<void(const QStringList&, QHash<QString, CharPresenceResult>*,
                       int*, int*)> m_presenceProvider;
    ProjectModel *projectModel;
    DocCache *docCache;
    EditorHost *editorHost;
    VariationBar *variationBar;
    ProjectSaver *projectSaver;
    WordCounter *wordCounter;
    WordCountPanel *wordCountPanel;
    class DocTabs *docTabs = nullptr;   // abas dos documentos abertos (canto de baixo, do lado da RightBar)
    RefMenuPanel *refMenuPanel;
    PensarioPanel *pensarioPanel = nullptr;
    StatsPanel *statsPanel = nullptr;
    ElementsStore *elementsStore;
    SpellChecker *spellChecker;
    SpellHighlighter *spellHighlighter;
    SettingsPanel *settingsPanel;
    ThemesPanel *themesPanel;
    ProjectInfoPanel *projectInfoPanel = nullptr;
    ProjectInfoHover *projectInfoHover = nullptr;
    QTimer *projectInfoHoverOpenTimer = nullptr;
    QTimer *projectInfoHoverCloseTimer = nullptr;
    SelectionPopup *selectionPopup;
    BondPopup *bondPopup = nullptr;
    AISelectionChat *aiSelectionChat = nullptr;
    AIChatPanel *aiChatPanel = nullptr;
    BondViewPanel *bondViewPanel = nullptr;
    MarkerStore *markerStore = nullptr;
    NotesStore *notesStore = nullptr;
    MapPinsStore *mapPinsStore = nullptr;
    MarkerPickPopup *markerPickPopup = nullptr;
    MarkerHoverPopup *markerHoverPopup = nullptr;
    AmbienceManager *ambienceManager = nullptr;
    AmbiencePanel *ambiencePanel = nullptr;
    GlossaryStore *glossaryStore = nullptr;
    class GlossaryIndex *glossaryIndex = nullptr;
    class GlossaryInText *glossaryInText = nullptr;
    HelpPanel *helpPanel = nullptr;
    GlossaryAddPopup *glossaryAddPopup = nullptr;
    MemoriesStore *memoriesStore = nullptr;
    // Ganchos (06/12/2026): as pontas que a história abre e o trecho que as cumpre.
    GanchoStore *ganchoStore = nullptr;
    class GanchosPanel *ganchosPanel = nullptr;
    class GanchoPopup *ganchoPopup = nullptr;
    // Trechos (23/12/2026)
    class TrechoStore *trechoStore = nullptr;
    class TrechosPanel *trechosPanel = nullptr;
    class TrechoPopup *trechoPopup = nullptr;
    class QTimer *trechoVisualTimer = nullptr;
    QString trechoHoverId;
    QRect trechoPopupAnchor;
    QSet<QString> trechoHiddenIds;
    QList<QPair<QRect, QString>> trechoHiddenHits;   // onde cada [...] foi desenhado
    QList<QPair<QRect, QString>> trechoChipHits;     // onde cada selo de versão foi desenhado
    int trechoLastCursorPos = 0;
    QRect trechoHiddenHoverRect;
    bool trechoGuarding = false;
    std::optional<GanchoStore::Passage> m_pendingGancho;
    class Thesaurus *thesaurus = nullptr;
    class ThesaurusPopup *thesaurusPopup = nullptr;
    class ReadAloudController *readAloud = nullptr;
    class ReadAloudPanel *readAloudPanel = nullptr;
    // Detector de Repetições: interruptor na TopToolbar. Ligado, grifa em azul
    // o que se repete perto demais no documento aberto.
    bool repetitionsOn = false;
    // Janela em palavras. As regras (quantas palavras/parágrafos liberam a
    // repetição) ainda estão em aberto — o usuário quis decidir depois de ver
    // funcionando, então fica como constante até virar ajuste de verdade.
    int repetitionProximity = RepetitionDetector::Tight;
    QTimer *repetitionTimer = nullptr;
    void runRepetitionScan();
    // Veredito "é advérbio em -mente?" por palavra. Consultar o corretor (e às
    // vezes pedir sugestões) é caro, e a reanálise roda a cada pausa na
    // digitação — a mesma palavra não precisa ser julgada de novo. Zera quando
    // o idioma do corretor muda.
    QHash<QString, bool> adverbCache;
    QString adverbCacheLang;
    // Parágrafo longo: limite herdado do "Revisor Mira" do app antigo, onde o
    // número foi calibrado no uso real. 120 palavras num bloco só é hora de
    // considerar dividir.
    static constexpr int kLongParagraphWords = 120;
    // Inicia a leitura em voz alta. end < 0 = do cursor até o fim do doc.
    void startReadAloud(int start, int end);
    // Entrada compartilhada pelo botão da toolbar e pelo popup de seleção:
    // lê a seleção, ou do cursor até o fim; se já estiver lendo, para.
    void readAloudSelectionOrFromCursor();
    // Tamanho do doc quando a leitura começou. QTextEdit::textChanged também
    // dispara em mudança só de FORMATO (o Modo Foco repinta o texto a cada
    // movimento de cursor) — comparar o tamanho separa edição de verdade de
    // repintura, senão a leitura morreria sozinha a cada parágrafo.
    int readAloudDocChars = -1;
    bool readAloudExternal = false;             // lendo a folha da Criação Livre: o realce não é do editor principal
    QTextDocument* readAloudExternalDoc = nullptr;
    // Texto plano do manuscrito ativo, usado só pra ordenar sinônimos por
    // contexto. Montado sob demanda e zerado a cada save — ficar alguns
    // parágrafos atrasado não muda a ordenação, e reconstruir a cada consulta
    // custaria centenas de ms.
    QString rankCorpusCache;
    QString manuscriptCorpusForRanking();
    MemoryAddPopup *memoryAddPopup = nullptr;
    // Jogo rápido pela seleção (documento numa gaveta, evento numa linha):
    // o trecho fica aqui esperando o clique na lista.
    class QuickSavePopup *quickSavePopup = nullptr;
    // Ir pro menu principal esconde o editor (uma janela só na barra de
    // tarefas); fechar o menu sem escolher nada traz ele de volta como estava.
    bool m_editorHiddenForMenu = false;
    bool m_editorWasMaximized = false;
    // Descartou as alterações pra ir pro menu: o projeto em memória ainda tem
    // elas. Voltando pra ele, relê do disco; indo pra outro, não pergunta de novo.
    bool m_discardedForMenu = false;
    void restoreEditorAfterMenu();
    // Nova gaveta / Editar gaveta: o cartão rápido (sem modal); key vazia = criando
    class DrawerQuickPopup *drawerQuickPopup = nullptr;
    QString m_drawerQuickKey;
    class DrawerQuickPopup* ensureDrawerQuickPopup();
    enum class QuickKind { Doc, Event };
    QuickKind m_quickKind = QuickKind::Doc;
    QString m_quickSaveHtml;
    struct QuickEvent {
        QString description, marker, chapterId;
        int sceneIndex = -1, textPos = 0, paragraph = 0;
        QHash<QString, QString> laneNames;   // id → nome, pro "✓ Na Timeline · Klara"
    };
    QuickEvent m_quickEvent;
    DialogueStore *dialogueStore = nullptr;
    ConstrutorStore *construtorStore = nullptr;
    ConstrutorMentionAddPopup *construtorMentionAddPopup = nullptr;
    TerritorioMentionAddPopup *territorioMentionAddPopup = nullptr;
    TerritorioStore *territorioStore = nullptr;
    // Criador de Mundos 3.0: facções, espécies, religiões, idiomas, dados do
    // mundo e os campos de mundo dos donos de fora (world.json).
    WorldStore *worldStore = nullptr;
    TerritorioWindow *territorioWindow = nullptr;
    // Memória sendo criada: preenchida em addSelectionToMemory() (texto + fonte)
    // e completada no confirmed do popup (nome + destino).
    std::optional<MemoriesStore::Memory> m_pendingMemory;
    // Menção ao Construtor sendo criada: preenchida em
    // addSelectionToConstrutorMention() (texto + fonte) e completada no
    // confirmed do popup (systemId + nodeId opcional).
    std::optional<ConstrutorStore::Mention> m_pendingMention;
    // Menção ao Território sendo criada: mesmo padrão de m_pendingMention.
    std::optional<TerritorioStore::Mention> m_pendingTerritorioMention;
    RemindersStore *remindersStore = nullptr;
    RemindersPanel *remindersPanel = nullptr;
    SheetTemplatesStore *sheetTemplatesStore = nullptr;
    QTimer *m_reminderPollTimer = nullptr;
    // Backup completo de projeto (ver BackupService) — mesmo padrão de poll
    // a cada 60s do m_reminderPollTimer, checando se já passou do intervalo
    // configurado desde o último backup/lembrete do projeto aberto agora.
    enum class BackupToastState { Working, Done, Failed };
    void startBackup(bool automatic, bool closing = false);
    bool backupBeforeClose(QCloseEvent* event);
    void finishCloseBackup(bool ok, const QString& zipPath, const QString& error);
    bool m_closeBackupPending = false;   // o X foi clicado e o backup de fechar está rodando
    bool m_closeBackupDone = false;      // já fez (ou a pessoa desistiu): o próximo close fecha
    qint64 m_backupNextCheckAt = 0;      // projeto parado: só olha de novo depois disto
    void showBackupToast(const QString& title, const QString& body, BackupToastState state);
    QPointer<BackupService::Job> m_backupJob;
    QFrame *m_backupToast = nullptr;
    QLabel *m_backupToastTitle = nullptr;
    QLabel *m_backupToastBody = nullptr;
    QProgressBar *m_backupToastBar = nullptr;
    QToolButton *m_backupToastCancel = nullptr;
    QToolButton *m_backupToastClose = nullptr;
    QTimer *m_backupToastTimer = nullptr;
    QTimer *m_backupPollTimer = nullptr;
    bool m_backupFailWarnedThisSession = false;
    GroupsPanel *groupsPanel = nullptr;
    LousaPanel *lousaPanel = nullptr;
    // A Mesa e a lista de Recentes (MainWindowMesa.cpp).
    MesaPanel *mesaPanel = nullptr;
    RecentesFeed *recentesFeed = nullptr;
    carto::Panel *cartoPanel = nullptr;   // o Mapa (gerador de mundos)
    TimelinePanel *timelinePanel = nullptr;
    OutlinePanel *outlinePanel = nullptr;
    CharacterSheetPanel *characterSheetPanel = nullptr;
    MentionPopup *mentionPopup = nullptr;
    ScreenplayCompleter* screenplayCompleter = nullptr;
    QFrame  *m_reminderToast      = nullptr;
    QLabel  *m_reminderToastTitle = nullptr;
    QLabel  *m_reminderToastBody  = nullptr;
    QTimer  *m_reminderToastTimer = nullptr;
    QWidget *m_reminderToastActions = nullptr;   // "Feito" e "Adiar 10 min" (só no aviso de um lembrete)
    QString  m_reminderToastId;

    UpdateChecker *m_updateChecker = nullptr;
    QFrame      *m_updateToast         = nullptr;
    QLabel      *m_updateToastLabel    = nullptr;
    QLabel      *m_updateToastNotes    = nullptr;
    QScrollArea *m_updateToastNotesScroll = nullptr;
    QLabel      *m_updateToastError    = nullptr;
    QToolButton *m_updateToastBtn      = nullptr;
    QToolButton *m_updateToastCancelBtn = nullptr;
    QProgressBar *m_updateToastProgress = nullptr;
    QNetworkAccessManager *m_updateNam = nullptr;
    QNetworkReply *m_updateReply = nullptr;
    bool m_updateCancelledByUser = false;
    QString m_updateDownloadUrl;
    QString m_updateVersion;
    // A versão nova do APP guardada à parte (a faixa do menu baixa por ela).
    QString m_appUpdateVersion;
    QString m_appUpdateUrl;
    QString m_appUpdateNotes;
    bool m_appUpdateDismissed = false;
    bool m_appUpdateIncomplete = false;   // a instalação dessa versão parou no meio
    bool m_appUpdateReady = false;        // instalador dessa versão já baixado
    QString m_installIncompleteVersion;   // do install-state.txt que o instalador grava
    MainMenuDialog *mainMenuDialog = nullptr;
    BackgroundWidget *backgroundWidget = nullptr;
    FindBar *findBar = nullptr;
    GlobalSearchPanel *globalSearchPanel = nullptr;
    QString markerEditId; // GUID em edição (vazio = aplicar novo)
    QString markerHoverId; // GUID hover atual (pra evitar reabrir)
    int markerPendingStart = -1; // seleção capturada antes do popup abrir
    int markerPendingEnd = -1;
    QWidget *editorContainer;
    QWidget *editorColumn;
    // Faixa de titulo no topo da folha; so existe com a TopToolbar na lateral,
    // onde a barra nao tem mais onde mostrar o documento em edicao.
    DocHeaderBar *docHeader = nullptr;
    GroupPicker *m_docGroup = nullptr;
    class DocTagsPicker *m_docTags = nullptr;   // as tags livres do doc de gaveta aberto (no DocHeader)   // a etiqueta de grupo do doc de gaveta aberto (no DocHeader)
    PovPicker *m_docPov = nullptr;       // o narrador do capítulo/cena aberto (no DocHeader, com o POV à vista ligado)
    GrannaNotifier *grannaNotifier = nullptr;
    QScrollArea *editorScroll = nullptr;
    QScrollBar *externalScrollBar = nullptr;
    QWidget *toolbarHolder;
    QToolButton *selBoldBtn;
    QToolButton *selItalicBtn;
    QToolButton *selUnderlineBtn;
    QToolButton *selStrikeBtn;
    QString projectRoot;
    // "Nova Ideia": true enquanto há um capítulo solto em memória (sem
    // projeto/manuscrito) aberto no editor, aguardando ser salvo/formalizado.
    bool m_ideaDraftActive = false;
    QString m_ideaDraftChapterId;
    QString baseWindowTitle;
    QTimer *sceneDetectTimer;
    QString sceneDetectKey;
    QTimer *m_autoNavTimer = nullptr;
    int m_autoNavDir = 0;
    bool m_autoNavEnabled = true;
    bool m_autoNavCooldown = false;
    bool m_sliderHeld = false;
    bool m_scriptHidesScrollbar = false;   // o tema de roteiro esconde a barra do lado da folha
    int m_wheelOverscroll = 0;
    AutoNavHint *m_autoNavHint = nullptr;
    PageGlow *m_pageGlow = nullptr;
    // Penina Typist: a máquina de escrever na frente da folha.
    TypistOverlay *m_typist = nullptr;
    class ScriptOverlay *m_scriptOverlay = nullptr;
    mutable int m_pageMode = -1;   // -1 = ainda não lido do QSettings
    QTimer *m_autoNavProgressTimer = nullptr;
    int m_autoNavProgressMs = 0;
    QString m_autoNavTargetTitle;
    QTimer *detectionTimer = nullptr;
    QTimer *detectionBatchTimer = nullptr;
    // Timer irmão do de presença, mas dedicado à detecção de diálogos —
    // roda sozinho, sem entrar no DetectionScanState incremental acima.
    QTimer *dialogueDetectionTimer = nullptr;
    // true enquanto rescanAllChapterDialogues está rodando — evita disparar
    // um segundo scan em cima do primeiro se o usuário clicar de novo.
    bool dialogueScanRunning = false;
    QWidget *m_dialogueScanToast = nullptr;
    QLabel *m_dialogueScanToastLabel = nullptr;
    QProgressBar *m_dialogueScanToastBar = nullptr;
    QLabel *m_dialogueScanCounts = nullptr;
    QTextBrowser *m_dialogueScanLog = nullptr;
    QToolButton *m_dialogueScanClose = nullptr;
    int m_dialogueScanNew = 0;
    int m_dialogueScanChanged = 0;
    int m_dialogueScanRemoved = 0;
    bool detectionEnabled = true;
    QSet<QString> detectionNeverIds;
    QSet<QString> detectionRejectedKeys;
    // Estado do scan incremental (válido enquanto detectionBatchTimer estiver ativo)
    struct DetectionScanState {
        QString plainText;
        QString lowerText;
        QString docKey;
        QList<Element> elements;
        QSet<QString> alreadyPresent;
        QSet<QString> neverIds;
        QSet<QString> rejectedKeys;
        QSet<QString> sharedParts;   // sobrenome que dois ou mais têm: sozinho não conta
        int wordCount = 0;
        int idx = 0;
        ScanResult result;
    };
    std::unique_ptr<DetectionScanState> m_scanState;
    // Cache dos regex de detecção — construir QRegularExpression é caro, e
    // antes disso rodava do zero pra todo o elenco a CADA disparo dos timers
    // acima (a cada pausa de 3s de digitação), mesmo quando nada no elenco
    // tinha mudado desde o disparo anterior. Invalidado só quando
    // ElementsStore::changed dispara de verdade (personagem criado/editado/
    // removido), não a cada tecla.
    QHash<QString, QVector<QRegularExpression>> m_presenceRegexCache; // elementId -> regexes de nome/alias
    DialogueDetector::Cast m_dialogueCastCache;
    bool m_dialogueTokensCacheValid = false;
    // Detector de diálogos ligado (Configurações). Separado da detecção de
    // presença: antes, desligar "Detectar personagens" desligava as falas junto.
    bool m_dialogueDetectionEnabled = true;
    QStringList availableFontFamilies;
    QString currentFontFamily;
    qreal currentFontSize;
    int currentLineHeight;
    bool firstLineIndentEnabled;
    int paragraphSpacingBefore;
    int paragraphSpacingAfter;
    bool focusModeEnabled;
    // Enquanto o Ctrl está segurado ("ver os links"), o foco é suspenso para não
    // cobrir o realce das menções (uma seleção de foco que contém a da menção a
    // engole no render do Qt). Solto o Ctrl, o foco volta.
    bool refHighlightActive = false;
    bool readModeEnabled = false;
    QWidget *readModeHotTop = nullptr;   // faixa de hover no topo (filho de this)
    QWidget *readModeHotLeft = nullptr;  // faixa de hover à esquerda (filho do container)
    int savedHolderHeight = 0;
    QColor baseTextColor;
    QTextCursor selectedImageCursor;
    QMap<QString, QList<QTextEdit::ExtraSelection>> editorSelectionLayers;
};

#endif
