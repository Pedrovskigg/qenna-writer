#pragma once

#include "DialogueStore.h"
#include "MemoriesStore.h"

#include <QHash>
#include <QPointer>
#include <QPixmap>
#include <QPoint>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

class QLabel;
class QToolButton;
class QComboBox;
class QLineEdit;
class QTextEdit;
class QPushButton;
class QListWidget;
class QListWidgetItem;
class QVBoxLayout;
class QScrollArea;
class QStackedWidget;
class QBoxLayout;
class QHBoxLayout;
class ProjectModel;
class MarkerStore;
class NotesStore;
class NoteEditPopup;
class NameGenerator;
class MapPanel;
class MapPinsStore;
class ElementsStore;
class GlossaryStore;
class GlossaryIndex;
class GlossaryAddPopup;
class QTimer;
struct Chapter;

// Pensário — painel "auxiliar criativo" do Mira 2 (Pensarium no i18n).
// Reúne ferramentas de apoio à escrita que não são o texto em si. Quatro abas:
// Comentários (agregador de marcadores comentados — funcional), Notas, Nomes e
// Mapa (placeholders, fatias futuras). Painel flutuante filho do container do
// editor; arrastável pelo header; geometria simples (ancora à direita ao abrir).
class PensarioPanel : public QWidget {
    Q_OBJECT
public:
    // Dicas da ferramenta (Tutorial Lab 2): o que os balões apontam.
    QList<QWidget*> tipParts(const QString& part) const;
    void tipShowComments();   // o balão dos Comentários abre a aba deles
    // Estilos (arranjo). As ferramentas — Lente, Busca, Cores com nome,
    // Revisão e Levar pro texto — valem em todos.
    enum class Style { Classic, Rail, TwoColumns, Mural, Notebook, Deck, Board, WhatsQenna,
                       Table, Magazine, Dock };

    PensarioPanel(MarkerStore* markers, ProjectModel* model, NotesStore* notes,
                  QWidget* parent = nullptr);
    ~PensarioPanel() override;

    void togglePanel();
    void openPanel();
    void closePanel();
    bool isPanelOpen() const;
    void openMap();
    // Abre direto na aba Diálogos, já apontada pro capítulo dado — a aba
    // sempre acompanhou o capítulo corrente, isto só junta as duas coisas num
    // ponto de entrada público (Tab e selectTab seguem privados de propósito).
    void openDialoguesForChapter(const QString& chapterId);

    // Altura da TopToolbar flutuante — o painel ancora logo abaixo dela.
    void setTopInset(int px) { m_topInset = px; }
    // Espaço reservado na borda direita por causa de uma barra vertical ali
    // (ex.: TopToolbar configurada pra ficar na lateral) — sem isso o painel
    // (que já se ancora à direita, ver ancorRight()) nasceria por baixo dela.
    void setRightInset(int px) { m_rightInset = px; }
    void setMapPinsStore(MapPinsStore* s) { m_mapPins = s; }
    void setMemoriesStore(MemoriesStore* s);
    void setDialogueStore(DialogueStore* s);
    void setElementsStore(ElementsStore* s);
    void setGlossaryStore(GlossaryStore* s);
    // Glossário (aba Dicionário): contagem/1º uso vêm do índice; criar e
    // editar termo usam o mesmo popup do "Adicionar ao glossário" do editor.
    void setGlossaryIndex(GlossaryIndex* index);
    void setGlossaryPopup(GlossaryAddPopup* popup);
    // Abre o Pensário na aba Glossário, rolado até o termo (ficha do editor).
    void openGlossaryTerm(const QString& entryId);
    // Abre a nota pra editar, com o Pensário na aba de notas. false = apagada.
    bool openNote(const QString& id);
    // O texto do livro mudou: a contagem de cada termo pode ter mudado.
    void glossaryTextChanged();
    // Chamado pelo MainWindow toda vez que o capítulo/cena aberto no editor
    // muda. Enquanto o usuário não mexer manualmente no filtro "Cap.: " da
    // aba Diálogos, ele acompanha o capítulo atual — abrir a aba já mostra
    // as falas de onde o usuário está, em vez de "Todos" (caro em projeto
    // grande). Depois da primeira escolha manual, para de seguir.
    void setCurrentChapterId(const QString& chapterId);
    // Projeto novo carregado: volta o filtro da aba Diálogos pro padrão
    // (segue o capítulo atual outra vez, paginação zerada) — senão a escolha
    // manual do projeto anterior (ex.: "Todos") vazava pro projeto seguinte.
    void resetDialogueFilterState();

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    // Pedido pra abrir um documento no editor e saltar até o trecho comentado.
    void openMarkerRequested(QString docKey, int start, int end, QString text);
    // Pedido pra abrir a fonte de uma memória no editor (com o trecho marcado).
    void openMemoryInEditorRequested(MemoriesStore::Memory mem);
    // Pedido pra abrir a fonte de uma memória no RefMenu (com o trecho marcado).
    void openMemoryInRefRequested(MemoriesStore::Memory mem);
    // Pedido pra abrir a fonte de um diálogo detectado no editor.
    void openDialogueInEditorRequested(DialogueStore::Dialogue dlg);
    // Edição feita no card do Pensário. O MainWindow é quem aplica a troca
    // no documento-fonte, pois ele é o dono do editor vivo e do cache. — Mira
    void editDialogueRequested(DialogueStore::Dialogue dlg, QString replacement);
    // Botão de "load" na aba Diálogos: pede pra varrer todos os capítulos
    // do projeto em lote (mesma ideia do rescan de presença por cena).
    void rescanAllDialoguesRequested();
    // Fala de figurante atribuída à mão: MainWindow oferece virar apelido.
    void extraSpeakerAssigned(const QString& extraLabel, const QString& characterId);
    // Levar pro texto: inserir nota, memória ou fala no cursor do editor.
    void insertTextRequested(QString text);

public slots:
    void refresh();
    // Progresso do scan em lote pedido acima — quem chama (MainWindow) avisa
    // a cada capítulo processado. running=false com done==total marca o fim.
    void setDialogueScanState(bool running, int done, int total);

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyTheme();

private:
    enum class Tab { Comments = 0, Notes = 1, Names = 2, Memories = 3, Dialogues = 4, Glossary = 5 };
    enum class SortMode { Chapters, Creation };
    enum class NameCategory { Character, Place, Weapon };
    enum class Gender { Female, Male };

    // Item de qualquer seção, do jeito que os estilos novos desenham.
    struct PnItem {
        Tab kind = Tab::Comments;
        QString id;           // marcador / nota / memória / fala
        QString docKey;       // comentário: onde está
        int start = 0, end = 0;
        QString color;
        QString title;        // comentário / título da nota / da memória / quem fala
        QString body;         // texto da nota / a fala
        QString quote;        // trecho marcado / texto da memória
        QString origin;       // "Capítulo 3 • Cena 2"
        QString group;        // cabeçalho (capítulo) — "" = sem
        QString chapterId;
        QStringList tags;
        QString speakerId;
        qint64 created = 0;
        int rank = 0;
        bool task = false, done = false;
    };
    enum class Nav { Tabs, Rail, Dock, Dividers, None };

    // ---- estilos e ferramentas (PensarioStyles.cpp) ----
    void loadStyleSettings();
    void setStyle(Style s);
    void showStyleMenu();
    static QString styleId(Style s);
    static Style styleFromId(const QString& id);
    int styleWidth() const;
    Nav navFor(Style s) const;
    void applyStyleLayout();
    void rebuildNav();
    void updateNavChecks();
    void updateSectionRow();
    int tabCount(Tab t) const;
    QString tabName(Tab t) const;
    QString tabIcon(Tab t) const;
    QString itemKey(const PnItem& it) const;
    void renderItems(Tab tab, const QVector<PnItem>& items, QVBoxLayout* lay, QWidget* inner);
    QWidget* renderClassic(const PnItem& it, QWidget* parent);
    QWidget* renderPostit(const PnItem& it, QWidget* parent);
    QWidget* renderNotebookEntry(const PnItem& it, QWidget* parent);
    QWidget* renderBubble(const PnItem& it, QWidget* parent);
    QWidget* renderPullQuote(const PnItem& it, bool featured, QWidget* parent);
    QWidget* renderListRow(const PnItem& it, QWidget* parent);
    QWidget* renderDeck(Tab tab, const QVector<PnItem>& items, QWidget* parent);
    QWidget* renderTable(Tab tab, const QVector<PnItem>& items, QWidget* parent);
    void decorateCard(QWidget* card, const PnItem& it);
    void wireItem(QWidget* w, const PnItem& it);
    void activateItem(const PnItem& it, const QPoint& globalPos);
    void showItemMenu(const PnItem& it, const QPoint& globalPos);
    QString insertableText(const PnItem& it) const;
    void updateDetail();
    // coletores (sem os filtros de página)
    QVector<PnItem> collectComments(bool applyToolFilters) const;
    QVector<PnItem> collectNotes(bool applyToolFilters) const;
    QVector<PnItem> collectMemories() const;
    QVector<PnItem> collectDialogues(const QString& chapterId, int limit) const;
    PnItem dialogueItem(const DialogueStore::Dialogue& d) const;
    // ferramentas
    QWidget* buildColorLegendBar(Tab tab, const QVector<PnItem>& items, QWidget* parent);
    QWidget* buildReviewBar(QWidget* parent);
    QString colorName(const QString& hex) const;
    void editColorLegend();
    void rebuildToolsBar();
    void rebuildSearchPage();
    void rebuildLensPage();
    void rebuildBoard();
    bool alternateViewActive() const;

    void buildUi();
    void selectTab(Tab tab);
    void rebuildComments();
    QWidget* buildCommentCard(const QString& docKey, const QString& color,
                              const QString& comment, const QString& text,
                              int start, int end, const QString& origin = QString());
    QWidget* buildNotesPage();
    void rebuildNotes();
    QWidget* buildNoteCard(const QString& id, const QString& color,
                           const QString& title, const QString& text);
    void ensureNotePopup();
    void openNoteCreate();
    void openNoteEditById(const QString& id);
    void openMapPanel();
    QWidget* buildNamesPage();
    // Memórias do projeto: lista filtrável (todas / projeto / por personagem).
    QWidget* buildMemoriesPage();
    void rebuildMemories();
    QWidget* buildMemoryCard(const QString& memId, const QString& title,
                             const QString& text, const QStringList& tags, QWidget* parent);
    // Chips multi-select de tags (facet ortogonal ao filtro de destino acima).
    void rebuildMemTagChips(const QVector<MemoriesStore::Memory>& all);
    // Clique numa memória → menu (abrir no editor / no refmenu).
    void showMemoryActions(const QString& memId, const QPoint& globalPos);
    // Diálogos detectados automaticamente: lista filtrável (todos / por
    // personagem que fala) + chips de "também fala nessa cena".
    QWidget* buildDialoguesPage();
    void rebuildDialogues();
    void rebuildDialoguePresenceChips(const QVector<DialogueStore::Dialogue>& all);
    QWidget* buildDialogueCard(const DialogueStore::Dialogue& dlg, const QString& speakerName,
                               const QString& originLabel, QWidget* parent);
    // Miniatura circular do personagem (foto real se tiver; senão um círculo
    // colorido — cor derivada do id, estável — com a inicial do nome).
    // Cacheada em m_avatarCache — em manuscritos grandes, o mesmo personagem
    // aparece em centenas/milhares de cards de diálogo, e decodificar a
    // foto (base64 -> QPixmap) e redesenhar o círculo a cada card sozinho já
    // é fatia relevante do travamento ao entrar/filtrar a aba.
    QPixmap characterAvatar(const QString& elementId, int size) const;
    // Avatar placeholder para diálogo sem locutor — círculo neutro (não a
    // paleta hash-por-id de characterAvatar), pra não parecer visualmente
    // igual ao caso de personagem órfão/deletado (mesmo estilo "sem foto"
    // de characterAvatar(""), mas semanticamente outra coisa).
    QPixmap unattributedAvatar(int size) const;
    // Rótulo do locutor de um diálogo pro card/estatísticas: nome do
    // personagem, ou "Sem locutor" se characterId vazio. Ponto único pra não
    // duplicar essa checagem em vários lugares (card, "Diálogo mais longo").
    QString dialogueSpeakerLabel(const QString& characterId) const;
    // Rótulo do card: nome; "Nome · provável" (deduzido pela conversa, falta
    // confirmar); "O porteiro · figurante"; "Sem locutor".
    QString dialogueSpeakerLabel(const DialogueStore::Dialogue& d) const;
    // Aba Diálogos no desenho "Elenco na frente" (PensarioDialogues.cpp), só
    // nos estilos de cartão padrão (Clássico, Trilho, Doca).
    bool dialogueScriptLayout() const;
    void rebuildDialoguesScript(const QVector<DialogueStore::Dialogue>& all);
    QString dialogueManuscriptId() const;
    void showDialogueHelp(QWidget* anchor);
    void showDialogueManuscriptMenu(QWidget* anchor);
    void showDialogueChapterMenu(QWidget* anchor);
    void showDialogueLineMenu(const QString& dlgId, const QPoint& globalPos);
    void beginDialogueInlineEdit(const DialogueStore::Dialogue& dialogue, QLabel* label, QVBoxLayout* layout);
    void commitDialogueInlineEdit();
    void cancelDialogueInlineEdit();
    // Diálogo bate no filtro de origem (capítulo/cena) atual? Extraído do
    // corpo de rebuildDialogues pra ser reaproveitado no cálculo do badge de
    // "Diálogos sem atribuição" em rebuildDialoguePresenceChips.
    bool dialogueMatchesOriginFilter(const DialogueStore::Dialogue& d) const;
    // Clique direito num card de diálogo → "Alterar locutor" → esta lista
    // (todos os personagens do projeto, não só quem já foi detectado
    // falando) — corrige atribuições erradas do detector (heurística de
    // proximidade às vezes pega quem é CITADO, não quem fala).
    void showChangeSpeakerPopup(const QString& dlgId, const QPoint& globalPos);
    // Glossário como aba do Pensário, no desenho de Dicionário: letra grande,
    // verbetes (termo, tipo, outras grafias, definição, 1º uso e contagem) e
    // o alfabeto na borda direita (PensarioGlossary.cpp).
    QWidget* buildGlossaryPage();
    void rebuildGlossary();
    void showGlossaryEntryMenu(const QString& entryId, const QPoint& globalPos);
    void goToGlossaryFirstUse(const QString& entryId);
    void scrollGlossaryToLetter(const QString& letter);
    void setNameCategory(NameCategory c);
    void updateGenderVisibility();
    void generateNames();
    void copyName(const QString& name);
    QWidget* buildPlaceholderPage(const QString& title, const QString& subtitle);
    QString docTitleForKey(const QString& docKey) const;
    const Chapter* chapterForKey(const QString& docKey) const;
    // Rótulo de origem completo ("Capítulo X" ou "Capítulo X • Cena Y").
    QString originLabel(const QString& docKey, int sceneIndex) const;
    // Posição do doc na ordem da obra (capítulos primeiro, na ordem; resto ao fim).
    // Agrupa por manuscrito: numa saga, os livros não podem ficar intercalados.
    int rankForKey(const QString& docKey) const;
    // Rótulo do capítulo, prefixado com o manuscrito quando o projeto tem mais
    // de um — senão "Capítulo 1" aparece repetido e indistinguível.
    QString chapterLabel(const QString& manuscriptId, const QString& title) const;
    void ancorRight();

    // Estilo e ferramentas
    Style m_style = Style::Rail;
    bool m_toolLens = false;
    bool m_toolSearch = false;
    bool m_toolColors = false;
    bool m_toolReview = false;
    bool m_toolInsert = false;
    QString m_lensChapter;             // "" = todos
    bool m_lensView = false;           // mostrando a página da lente
    QString m_searchQuery;
    QString m_colorFilter;
    QString m_taskFilter = QStringLiteral("all");  // all | tasks | comments
    bool m_hideDone = false;
    int m_deckIndex[6] = {};
    QString m_pickKey;                 // Duas colunas: item escolhido
    QHash<QString, PnItem> m_itemIndex;
    QToolButton* m_styleBtn = nullptr;
    QWidget* m_tabsRow = nullptr;
    QWidget* m_toolsBar = nullptr;
    QVBoxLayout* m_toolsLay = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QWidget* m_rail = nullptr;
    QBoxLayout* m_railLay = nullptr;
    QWidget* m_dock = nullptr;
    QBoxLayout* m_dockLay = nullptr;
    QWidget* m_dividers = nullptr;
    QBoxLayout* m_dividersLay = nullptr;
    QLabel* m_sectionTitle = nullptr;
    QWidget* m_sectionRow = nullptr;
    QWidget* m_detail = nullptr;
    QVBoxLayout* m_detailLay = nullptr;
    QScrollArea* m_altScroll = nullptr;      // busca / lente
    QVBoxLayout* m_altLay = nullptr;
    QWidget* m_board = nullptr;
    int m_boardStart = 0;              // Quadro: primeira das duas seções à vista
    QWidget* m_resizeHandle = nullptr; // alça de largura (borda esquerda)
    bool m_resizing = false;
    int m_resizeStartX = 0, m_resizeStartW = 0, m_resizeStartRight = 0;
    QHBoxLayout* m_boardLay = nullptr;

    MarkerStore* m_markers = nullptr;
    ProjectModel* m_model = nullptr;
    NotesStore* m_notesStore = nullptr;
    MemoriesStore* m_memories = nullptr;
    DialogueStore* m_dialogues = nullptr;
    DialogueStore::Dialogue m_inlineDialogue;
    QPointer<QTextEdit> m_inlineDialogueEdit;
    QPointer<QLabel> m_inlineDialogueLabel;
    QPointer<QVBoxLayout> m_inlineDialogueLayout;
    ElementsStore* m_elements = nullptr;
    Tab m_tab = Tab::Comments;
    SortMode m_sortMode = SortMode::Chapters;
    int m_topInset = 0;
    int m_rightInset = 0;
    bool m_positioned = false;

    QWidget* m_header = nullptr;
    QLabel* m_title = nullptr;
    QToolButton* m_sortBtn = nullptr;
    QToolButton* m_closeBtn = nullptr;

    QToolButton* m_tabComments = nullptr;
    QToolButton* m_tabNotes = nullptr;
    QToolButton* m_tabMemories = nullptr;
    QToolButton* m_tabDialogues = nullptr;
    QToolButton* m_tabGlossary = nullptr;
    QToolButton* m_namesBtn = nullptr; // acesso discreto ao gerador, no header
    QToolButton* m_mapBtn = nullptr;   // acesso ao painel do mapa, no header
    QToolButton* m_glossaryBtn = nullptr; // acesso ao painelzinho do glossário, no header
    MapPanel* m_mapPanel = nullptr;
    MapPinsStore* m_mapPins = nullptr;

    QStackedWidget* m_stack = nullptr;
    QScrollArea* m_commentsScroll = nullptr;
    QWidget* m_commentsInner = nullptr;
    QVBoxLayout* m_commentsLay = nullptr;

    QScrollArea* m_notesScroll = nullptr;
    QWidget* m_notesInner = nullptr;
    QVBoxLayout* m_notesLay = nullptr;
    NoteEditPopup* m_notePopup = nullptr;
    QString m_editingNoteId; // vazio = criando nova

    NameGenerator* m_nameGen = nullptr;
    NameCategory m_nameCategory = NameCategory::Character;
    QToolButton* m_catChar = nullptr;
    QToolButton* m_catPlace = nullptr;
    QToolButton* m_catWeapon = nullptr;
    QComboBox* m_styleCombo = nullptr;
    QToolButton* m_genBtn = nullptr;
    Gender m_gender = Gender::Female;
    QWidget* m_genderRow = nullptr;
    QToolButton* m_genFem = nullptr;
    QToolButton* m_genMasc = nullptr;
    QWidget* m_filterRow = nullptr;
    QLineEdit* m_prefixEdit = nullptr;
    QLineEdit* m_suffixEdit = nullptr;
    QLabel* m_nameStatus = nullptr;
    QScrollArea* m_namesScroll = nullptr;
    QWidget* m_namesInner = nullptr;
    QVBoxLayout* m_namesLay = nullptr;

    QScrollArea* m_memoriesScroll = nullptr;
    QWidget* m_memoriesInner = nullptr;
    QVBoxLayout* m_memoriesLay = nullptr;
    // Filtro da aba de Memórias: "all" | "project" | <elementId de personagem>.
    QString m_memFilter = QStringLiteral("all");
    // Facet ortogonal: tags marcadas (vazio = não filtra por tag).
    QSet<QString> m_memTagFilter;

    QScrollArea* m_dialoguesScroll = nullptr;
    QWidget* m_dialoguesInner = nullptr;
    QVBoxLayout* m_dialoguesLay = nullptr;
    // Filtro de capítulo/cena: "" (todos os capítulos) | chapterId (capítulo
    // inteiro) | "chapterId::sceneIndex" (cena específica) — combina em E com
    // o picker de "também fala" (ex.: "quem fala com a Klara no capítulo 5").
    QString m_dialogueOriginFilter;
    // Facet ortogonal: só mostra falas de cenas onde estes personagens
    // TAMBÉM têm fala salva (proxy de presença — mais barato que reescanear
    // o texto da cena, e os dados já estão no DialogueStore).
    QSet<QString> m_dialoguePresenceFilter;
    // Desenho "Elenco na frente": manuscrito escolhido no livro ("" = o do
    // capítulo aberto), vista Todas/Conferir/Figurantes ("" | "probable" |
    // "extras") e rostos marcados na faixa ("__extras__" = figurantes).
    QString m_dialogueManuscriptId;
    QString m_dialogueView;
    QSet<QString> m_dialogueSpeakerFilter;
    // Card de estatísticas (quem mais fala, capítulo com mais diálogo,
    // diálogo mais longo) — recolhido por padrão, atrás de um botão, pra
    // não poluir a aba com algo sempre visível.
    bool m_dialogueStatsExpanded = false;
    // Capítulo atualmente aberto no editor (setCurrentChapterId) — usado só
    // pra saber o default do filtro enquanto o usuário não escolhe um na mão.
    QString m_currentChapterId;
    bool m_dialogueOriginFilterUserSet = false;
    // Paginação do filtro "Todos os capítulos" — reseta pra kDialoguePageSize
    // toda vez que o filtro (origem ou presença) muda.
    int m_dialogueVisibleCount = 0;
    // Botão de scan em lote + estado de progresso (persistido aqui pra
    // sobreviver a um rebuildDialogues() no meio do scan — ex.: usuário mexe
    // num filtro enquanto o lote roda).
    QToolButton* m_dlgScanBtn = nullptr;
    bool m_dialogueScanRunning = false;
    int m_dialogueScanDone = 0;
    int m_dialogueScanTotal = 0;
    // Cache de characterAvatar(), chave "elementId:size". Limpa inteira a
    // cada ElementsStore::changed() — mais barato que rastrear qual
    // personagem mudou de foto, e edição de foto é rara comparado a quanto
    // a aba de Diálogos é reconstruída.
    mutable QHash<QString, QPixmap> m_avatarCache;

    // Glossário (aba Dicionário).
    GlossaryStore* m_glossary = nullptr;
    GlossaryIndex* m_glsIndex = nullptr;
    GlossaryAddPopup* m_glsPopup = nullptr;
    QScrollArea* m_glsScroll = nullptr;
    QWidget* m_glsInner = nullptr;
    QVBoxLayout* m_glsLay = nullptr;
    QLineEdit* m_glsSearch = nullptr;
    QWidget* m_glsAlpha = nullptr;
    QHash<QString, QWidget*> m_glsLetterHeads;
    QString m_glsFocusId;              // termo a destacar/rolar depois do rebuild
    QTimer* m_glsRebuildTimer = nullptr;

    bool m_dragging = false;
    QPoint m_dragOffset;

    // Resize por card: alça no rodapé que ajusta a altura visível do trecho.
    QWidget* m_resizingGrip = nullptr;
    QLabel* m_gripQuote = nullptr;
    int m_gripStartY = 0;
    int m_gripStartH = 0;
};
