#pragma once

#include "PresenceTypes.h"
#include "TimelineTracksTypes.h"
#include "TimelineTypes.h"

#include <QHash>
#include <QList>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <functional>

class TimelineScene;
class TimelineView;
class ProjectModel;
class TerritorioStore;
class ElementsStore;
class TimelineBranchPopup;
class TimelineTracksView;
class TimelineBraidView;
class TimelineInspector;
class QStackedWidget;
class QButtonGroup;
class QPropertyAnimation;
class QLineEdit;

class TimelinePanel : public QWidget {
    Q_OBJECT
public:
    explicit TimelinePanel(QWidget* parent = nullptr);

    void setProjectRoot(const QString& root);
    void setProjectModel(ProjectModel* model);
    void setTerritorioStore(TerritorioStore* store) { m_territorioStore = store; }

    // Eventos com placeId == territorioId — usado pelo "O que aconteceu
    // aqui" do Criador de Mundos (filtro puro, não duplica dado).
    QList<TimelineEvent> eventsForPlace(const QString& territorioId) const;
    // Criador de Mundos 3.0: a lista de eventos pro tipo Evento (fonte única com a Timeline).
    QList<TimelineEvent> allEvents() const { return m_events; }
    // Criador de Mundos 3.0: "+ novo evento neste dia". Abre a janela de novo evento
    // com o marcador de tempo preenchido; devolve o id ou vazio se cancelou.
    QString promptWorldEvent(const QString& marker);
    // Zera placeId de todo evento que apontava pro território excluído —
    // chamado pelo MainWindow ao excluir um Território no Criador de Mundos,
    // pra não deixar placeId órfão apontando pra um território inexistente.
    void clearPlaceReferences(const QString& territorioId);
    // Criador de Mundos (14/12/2026): o "Onde" do evento escolhido na ficha. Vazio = sem lugar.
    void setEventPlace(const QString& eventId, const QString& territorioId);
    void setElementsStore(ElementsStore* store);
    // Resolve o texto de um doc vinculado (capítulo/cena/gaveta) p/ a descrição.
    void setDocTextResolver(std::function<QString(const QString&)> resolver);

    // Análise de presença por capítulo/cena (mesma do Drawer). Usada pra gerar
    // as trilhas automáticas de personagem com granularidade de cena.
    using PresenceProvider = std::function<void(
        const QStringList&, QHash<QString, CharPresenceResult>*, int*, int*)>;
    void setPresenceProvider(PresenceProvider fn) { m_presenceProvider = std::move(fn); }

    // Abre o popup de novo evento já pré-preenchido (ex.: criado a partir de um
    // trecho selecionado no editor). Usado pelo MainWindow.
    // title vazio = sugere a partir das primeiras palavras da descrição.
    // origin: "lousa" / "" (ver TimelineEvent::origin). Sem âncora → "Soltos".
    void promptNewEvent(const QString& description, const QString& marker,
                        const QString& title = QString(), const QString& origin = QString());
    // Evento criado a partir de uma seleção no editor: nasce no capítulo/cena
    // de onde veio (e na linha dele), na ordem do texto.
    void promptNewEventFromEditor(const QString& description, const QString& marker,
                                  const QString& chapterId, int sceneIndex,
                                  int textPos, int paragraph);

    // ── Evento rápido pela seleção (sem janela e sem mostrar a Timeline) ──────
    struct QuickLane { QString id; QString name; QColor color; };
    // As linhas na ordem da Timeline. sceneLane = a linha onde a cena já está
    // (o evento nasce nela se ninguém escolher outra).
    QVector<QuickLane> quickEventLanes(const QString& chapterId, int sceneIndex, QString* sceneLane);
    // Cria o evento no capítulo/cena de onde veio o trecho, na linha escolhida.
    // chapterId vazio (trecho de gaveta) = evento solto. Devolve o id.
    QString addEventFromEditor(const QString& title, const QString& description, const QString& marker,
                               const QString& chapterId, int sceneIndex, int textPos, int paragraph,
                               const QString& laneId);
    // Seleciona o evento (quem chama mostra o painel).
    void revealEvent(const QString& id);
    QString eventTitle(const QString& id) const;   // nulo = apagado (Recentes)

    // Capítulo/cena aberto no editor — selo "✎" na régua e manuscrito padrão.
    void setEditorLocation(const QString& manuscriptId, const QString& chapterId, int sceneIndex);

    // Força a resincronização das trilhas automáticas a partir do model,
    // mesmo com o painel escondido (os signals internos só resincronizam
    // se isVisible()). Usado depois de edições feitas fora daqui.
    void refreshFromModel();

    // Dicas da primeira vez (Tutorial Lab 5, aprovado 08/12/2026). Duas partes:
    // "timeline" (a barra) e "timelineBoard" (o quadro, só com datas). A
    // MainWindow liga as duas funções nas chaves de onboarding.
    std::function<bool(const QString&)> tipsDue;
    std::function<void(const QString&)> tipsSeen;
    void startTips();
    bool tipsRunning() const;

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    void closeRequested();
    void eventCreated(const QString& id, const QString& title);   // Recentes
    void saved() const;
    void exportEventAsDoc(TimelineEvent data);
    // "Abrir no editor" do painel lateral. textPos >= 0 = posiciona o cursor.
    void openInEditorRequested(const QString& manuscriptId, const QString& chapterId,
                               int sceneIndex, int textPos);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event)   override;
    void keyPressEvent(QKeyEvent* event)  override;
    void showEvent(QShowEvent* event)     override;
    void hideEvent(QHideEvent* event)     override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private slots:
    void applyTheme();
    void createTimeline();
    void editTimeline(const QString& id);
    void deleteTimeline(const QString& id);
    void createEventAt(const QPointF& scenePos);
    QString commitEvent(TimelineEvent e, const QPointF& scenePos); // cria o evento já resolvido; devolve o id
    void openEditPopup(const QString& eventId);
    void onExportEventAsDoc(const TimelineEvent& event);

private:
    void buildUi();
    // Dicas (TimelineTips.cpp)
    void maybeStartTips();
    bool tipsBoardReady() const;   // pelo menos dois capítulos com data
    QRect tipRect(const QList<QWidget*>& ws) const;
    QRect tipFromTracks(const QRect& r) const;
    QString tipPickEvent(bool preferBranch, const QString& avoid) const;
    QPointer<class OnboardingTour> m_tips;
    bool m_tipBraided = false;     // as dicas puseram na Trança (voltam pros Trilhos)
    QString m_tipEvent, m_tipDrag;
    // Reforço de 11/12/2026: as dicas do Preencher e as emendas entre as partes.
    void startFillTips();           // as dicas de dentro do Preencher
    void chainTipsToFill();         // clicou no Preencher pelo balão: as dicas seguem lá dentro
    void tipsFillOpened();          // o Preencher abriu (setFillOpen)
    void tipsFillClosed();          // fechou: some com as dicas dele; o quadro pode começar
    QWidget* tipFillPart(const char* name) const;   // peça visível do Preencher pelo objectName
    QRect tipFillRect(const char* name, int dx = 4, int top = 4, int bottom = 4) const;
    bool m_tipsInFill = false;      // as dicas abertas são as do Preencher
    bool m_tipsChain = false;       // veio do balão "Comece por aqui": não espera o "já viu"
    bool m_tipsAndou = false;       // o quadro começa porque o Preencher acabou de fechar com datas
    QString m_tipsStepTag;          // em que balão as dicas estão ("comece" = o do Preencher)
    QStringList m_tipsShownParts;   // as partes do passeio aberto (intro, barra, quadro)
    // Dialog compartilhado de nome+cor+importância. Edita `def` in-place.
    // isNew muda só os textos (título/botão). Retorna true se confirmado.
    bool editTimelineDef(TimelineDef& def, bool isNew);
    void save() const;
    void load();
    void toggleViewMode();
    void toggleAxisMode();
    void refreshModeButtons();
    // Foco / Filtro por linha
    void rebuildFocusMenu();                 // repopula o menu com as linhas atuais
    void refreshFocusButtons();              // texto/estado dos botões de foco
    void setFocusTimeline(const QString& id); // id vazio = mostrar tudo
    void setFocusDepth(int depth);
    // Trilhas de personagem (legado) — toggle na topbar
    void toggleLegacyCharacterTracks(bool checked);
    // Filtro por personagem — repopula o menu e aplica o filtro selecionado
    void rebuildCharFilterMenu();
    void setCharFilter(const QString& characterId); // vazio = sem filtro
    // Filtro por território (M7) — mesmo padrão do filtro de personagem
    void rebuildTerritorioFilterMenu();
    void setPlaceFilter(const QString& territorioId); // vazio = sem filtro
    // Gera/atualiza as trilhas automáticas de personagem a partir do detector
    // de presença + roles. askSecondary = perguntar sobre papéis secundários.
    // Também gera conexões automáticas de copresença (mesma cena) entre
    // personagens elegíveis.
    void syncCharacterTimelines(bool askSecondary);
    // Gera/atualiza as trilhas automáticas "História"/"Flashback" a partir do
    // timeMarker dos capítulos + storyStartMarker do manuscrito.
    void syncStoryTimeline();

    // Capítulo/cena "batido" na Narrativa (não-Flashback), com o suficiente
    // pra detectar ramificações automáticas. Montado por syncStoryTimeline(),
    // consumido por syncAutoBranches() — struct de classe (não local a uma
    // função) só pra poder trafegar entre os dois métodos.
    struct AutoHit {
        int rank = 0; QString evId; QString title; QString marker;
        QString summary; QString docKey; QString linkedSceneId; QString manuscriptId;
        bool povOther = false;
    };

    // Ramificações automáticas da Timeline: detecta POV alternado/narrativa
    // fora de ordem dentro da Narrativa (nunca dentro do Flashback) e separa
    // em trilhas paralelas (`TimelineDef` kind=Parallel) sem exigir marcação
    // manual. Ver plano/memória "timeline-auto-branching-design". Chamado
    // logo depois de montar os eventos de story:main em syncStoryTimeline(),
    // mutando os mesmos events/conns/defs antes do push final pra cena.
    void syncAutoBranches(const QList<AutoHit>& mainHits,
                          const QHash<QString, QStringList>& presentByEvId,
                          QList<TimelineEvent>& events,
                          QList<TimelineConn>& conns,
                          QList<TimelineDef>& defs);
    // Persistência de decisões do popup de ambiguidade (evId -> branchId
    // escolhido), por projeto — nunca repergunta pro mesmo evento.
    QHash<QString, QString> loadBranchAssignments() const;
    void saveBranchAssignment(const QString& evId, const QString& branchId);
    // Enfileira o popup de desambiguação (só se o painel estiver visível —
    // ver comentário em syncAutoBranches). Enquanto não decidido, o hit fica
    // na ramificação de origem (reabsorvido, decisão não persistida ainda).
    void enqueueBranchAmbiguity(const QString& evId, const QString& evTitle,
                                const QStringList& candidateIds,
                                const QStringList& candidateLabels);

    // ── Timeline nova (Trilhos / Trança / painel lateral) ─────────────────────
    enum class NewMode { Tracks, Braid, Engine };
    void buildNewUi(QWidget* body);
    void applyNewTheme();
    void refreshNewUi();                       // reconstrói os dados e repinta
    Tracks::Data buildTracksData() const;
    QString currentManuscriptId() const;
    void setNewMode(NewMode m);
    void setLegacyUi(bool legacy);
    void selectEvent(const QString& id);
    void setInspectorOpen(bool open);
    void applyTracksFilter();
    void rebuildNewMenus();
    void refreshNewChips();
    void collapseSearch(bool clear);
    void onEventDropped(const QString& id, const QString& laneId, int col);
    void openEventInEditor(const QString& id);
    void fillMarker(const QString& id, const QString& marker);
    // Painel "Preencher" (o antigo Gerador de Timeline): um capítulo por vez,
    // no lugar do painel lateral. chapterId vazio = primeiro da fila.
    void openFill(const QString& chapterId);
    void setFillOpen(bool open);
    bool fillOpen() const;
    void applyFill(const QString& colKey, bool chapterLevel, bool summary, const QString& text);
    void refreshNoDateButton();
    void undoLaneMove(const QString& id);
    void editTracksEvent(const QString& id);
    void createAtColumn(const QString& laneId, int col);
    void removeManualEvent(const QString& id);
    void openLaneColor(const QString& laneId, const QPoint& globalPos);
    void resolveThemeBoundLaneColors(); // linhas presas a uma cor do tema
    // Evento vivo (cena) por id; nullptr se não existe (ex.: capítulo sem data).
    const TimelineEvent* liveEvent(const QString& id) const;
    QString sceneLaneFor(const QString& chapterId, int sceneIndex) const;
    // Grava a mudança num evento vivo (cena + lista local) e salva.
    void updateLiveEvent(const TimelineEvent& e);

    bool      m_legacyUi = false;
    bool      m_staleWhileHidden = false;
    NewMode   m_newMode  = NewMode::Tracks;
    QString   m_msId;                          // manuscrito mostrado na Timeline nova
    QString   m_editorMsId, m_editorChapterId;
    int       m_editorScene = -1;
    QString   m_sel;                           // evento selecionado (painel aberto)
    Tracks::Data   m_tracksData;
    Tracks::Filter m_tf;
    // Linha escolhida pelo usuário pra eventos de capítulo/cena (arraste),
    // por id "story:..." — salva no timeline.json, a detecção não desfaz.
    QHash<QString, QString> m_laneOverrides;
    QHash<QString, QString> m_autoLaneOf;      // linha automática antes do override
    QHash<QString, QStringList> m_presentByEvId; // "story:..." → nomes presentes
    mutable QHash<QString, QImage> m_avatarCache;

    QWidget*            m_newTop      = nullptr;
    QWidget*            m_newBottom   = nullptr;
    QStackedWidget*     m_stack       = nullptr;
    TimelineTracksView* m_tracks      = nullptr;
    TimelineBraidView*  m_braid       = nullptr;
    TimelineInspector*  m_inspector   = nullptr;
    QWidget*            m_inspHolder  = nullptr;
    class QVariantAnimation* m_inspAnim = nullptr;
    class QToolButton*  m_msBtn       = nullptr;
    class QToolButton*  m_segTracks   = nullptr;
    class QToolButton*  m_segBraid    = nullptr;
    class QPushButton*  m_addBtn      = nullptr;
    QWidget*            m_searchBox   = nullptr;
    class QToolButton*  m_searchBtn   = nullptr;
    QLineEdit*          m_searchEdit  = nullptr;
    QPropertyAnimation* m_searchAnim  = nullptr;
    class QToolButton*  m_chipChar    = nullptr;
    class QToolButton*  m_chipPlace   = nullptr;
    class QToolButton*  m_moreBtn     = nullptr;
    class QLabel*       m_statsLbl    = nullptr;
    class QToolButton*  m_noDateBtn   = nullptr;
    class QLabel*       m_savedLbl    = nullptr;   // "✓ salvo" do painel Preencher
    class TimelineFillPanel* m_fill   = nullptr;
    QWidget*            m_fillHolder  = nullptr;
    class QVariantAnimation* m_fillAnim = nullptr;
    class QTimer*       m_savedTimer  = nullptr;
    QWidget*            m_densityBox  = nullptr;
    QButtonGroup*       m_densityGrp  = nullptr;
    class QToolButton*  m_btnNewUi    = nullptr; // na barra antiga: volta pra UI nova

    TimelineScene*  m_scene        = nullptr;
    TimelineView*   m_view         = nullptr;
    QWidget*        m_toolbar      = nullptr;
    class QToolButton* m_btnView   = nullptr;
    class QToolButton* m_btnAxis   = nullptr;
    class QToolButton* m_btnFocus  = nullptr;
    class QToolButton* m_btnDepth  = nullptr;
    class QToolButton* m_btnAdd    = nullptr;   // "+" flutuante sobre o canvas
    class QMenu*       m_focusMenu = nullptr;
    class QToolButton* m_btnLegacyChars  = nullptr; // checkable — trilhas de personagem (legado)
    class QToolButton* m_btnCharFilter   = nullptr; // popup — filtro por personagem presente
    class QMenu*       m_charFilterMenu  = nullptr;
    QString            m_charFilterId;              // Element::id filtrado; vazio = sem filtro
    class QToolButton* m_btnPlaceFilter  = nullptr; // popup — filtro por território (M7)
    class QMenu*       m_placeFilterMenu = nullptr;
    QString            m_placeFilterId;              // TerritorioStore::Territorio::id filtrado; vazio = sem filtro

    QString         m_projectRoot;
    ProjectModel*   m_projectModel  = nullptr;
    TerritorioStore* m_territorioStore = nullptr;
    ElementsStore*  m_elementsStore = nullptr;
    std::function<QString(const QString&)> m_docTextResolver;
    PresenceProvider m_presenceProvider;

    // Popup de desambiguação de ramificações — fila, canto inferior-direito,
    // mesmo padrão do antigo popup de presença. Criado sob demanda (só quando o
    // algoritmo de fato encontra um caso ambíguo).
    TimelineBranchPopup* m_branchPopup = nullptr;
    TimelineBranchPopup* ensureBranchPopup();

    // dados — preenchidos nas etapas seguintes
    QList<TimelineDef>   m_timelines;
    QList<TimelineEvent> m_events;
    QList<TimelineConn>  m_connections;
};
