#pragma once

#include "ElementsStore.h"
#include "PresenceTypes.h"

#include <QHash>
#include <QColor>
#include <QVector>
#include <QStringList>
#include <QPoint>
#include <QString>
#include <QWidget>
#include <functional>

class QLabel;
class QToolButton;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;
class QHBoxLayout;
class QMenu;
class ProjectModel;
class DocCache;
class DialogueStore;
class TerritorioStore;
class WordCounter;
struct DrawerItem;
struct Chapter;

// Painel de Estatísticas — visão global do elenco/manuscrito (Fase 1: fileira
// de avatares + barras de participação) e drill-down por personagem (foto,
// nome, doc real da ficha/gaveta embutido, resumo de presença). Segue o
// mesmo padrão de painel flutuante do PensarioPanel (QWidget filho do
// container, ancorado à direita, tema reativo). Substitui aos poucos o
// antigo Modo Consistência do DrawerListPanel — ver plano em
// stats-panel-feature (memória do projeto).
class ScreenplayBreakdown;
class StatsPartitura;
class FlowLayout;
class QTimer;

class StatsPanel : public QWidget {
    Q_OBJECT
public:
    explicit StatsPanel(ProjectModel* model, ElementsStore* elements, QWidget* parent = nullptr);

    // Os três ligam o refresh automático (09/12/2026): com o painel aberto, escrever atualiza
    // palavras, falas e presença sozinho, sem precisar fechar e abrir.
    void setDocCache(DocCache* cache);
    void setDialogueStore(DialogueStore* s);
    void setTerritorioStore(TerritorioStore* s) { m_territorioStore = s; }
    void setWordCounter(WordCounter* wc);
    void setProjectRoot(const QString& root) { m_projectRoot = root; }

    void togglePanel();
    void openPanel();
    void closePanel();
    bool isPanelOpen() const;

    // Altura da TopToolbar flutuante — o painel ancora logo abaixo dela
    // (mesmo raciocínio do PensarioPanel::setTopInset).
    void setTopInset(int px) { m_topInset = px; }
    // Idem, mas pra borda direita — barra vertical ali (ver PensarioPanel).
    void setRightInset(int px) { m_rightInset = px; }

    // Mesma forma do PresenceProvider de DrawerListPanel/TimelinePanel —
    // fn(charNames, outResults, outTotalScenes, outTotalChapters).
    using PresenceProvider = std::function<void(
        const QStringList&,
        QHash<QString, CharPresenceResult>*,
        int* /*totalScenes*/,
        int* /*totalChapters*/)>;
    void setPresenceProvider(PresenceProvider fn) { m_presenceProvider = std::move(fn); }

signals:
    // Breakdown do roteiro: clicou numa cena da tira de produção.
    void sceneOpenRequested(QString manuscriptId, QString chapterId, int sceneIndex, bool chapterHasScenes);

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyTheme();

private:
    void buildUi();
    QWidget* buildOverviewPage();
    QWidget* buildCharacterPage();
    void rebuildOverview();
    void rebuildBreakdown();
    // Partitura (Lab 05/12): lombada + linhas do elenco + resumo.
    void rebuildPartitura();
    void rebuildSummary();
    void updateChapterInfo(int index);
    // Cor de cada personagem nas bolinhas: a média da foto (combina com o
    // avatar) ou, sem foto, a mesma cor estável do círculo com a inicial.
    QColor characterColor(const Element& e) const;
    QVector<int> perChapterScenes(const QString& name) const;
    // Sem foto, cada personagem ganha uma cor bem distinta da paleta (o hash
    // do avatar comum repete tons parecidos); bolinha e avatar usam a mesma.
    void assignColors(const QList<Element>& characters);
    QPixmap avatarFor(const Element& e, int size) const;
    QHash<QString, QColor> m_colorById;
    // Filtro por território (M7) — repopula o menu e reaplica o esmaecimento
    // sem refazer os cards inteiros (mais barato que rebuildOverview()).
    void rebuildTerritorioFilterMenu();
    // Escopo do painel: um manuscrito ou a obra inteira.
    void rebuildManuscriptScopeMenu();
    // Capítulos do escopo atual, já na ordem de leitura (por manuscrito, depois
    // por order) — a lista crua de chapters() segue a ordem de criação.
    QList<Chapter> scopedChapters() const;
    void applyTerritorioFilterDimming();
    void openChapterStats(const QString& manuscriptId, const QString& chapterId);
    void rebuildCharacterPage();
    void rebuildChemistry();
    void openChemistryPopup(const QString& otherElementId);
    void showStatusPicker(const QString& itemId, const QPoint& globalPos);
    void showLocationPicker(const QString& itemId, const QPoint& globalPos);
    // isOrigem=true edita origemTerritorioId; false edita localAtualTerritorioId.
    void showTerritorioPicker(const QString& itemId, const QPoint& globalPos, bool isOrigem);
    void refreshPresenceCache();
    void openCharacter(const QString& elementId);
    void backToOverview();
    void ancorRight();
    // Arrastar pelo cabeçalho e redimensionar pelas bordas (pedido do Pe na
    // escolha da Partitura). O tamanho fica salvo; a posição vale pra sessão.
    void clampToParent();
    void layoutGrips();
    void resetPlacement();
    const DrawerItem* drawerItemForElement(const QString& elementId) const;
    // Personagens "de verdade" do projeto: só quem tem um item numa gaveta de
    // personagem (drawerElementType == "character"), não qualquer Element solto
    // no ElementsStore — um elemento pode sobreviver órfão lá (sem item de
    // gaveta) depois de excluído/nunca vinculado, e não deve aparecer aqui.
    QList<Element> projectCharacters() const;

    ProjectModel* m_model = nullptr;
    ElementsStore* m_elements = nullptr;
    DocCache* m_cache = nullptr;
    DialogueStore* m_dialogues = nullptr;
    WordCounter* m_wordCounter = nullptr;
    QString m_projectRoot;

    QTimer* m_autoRefresh = nullptr;   // junta várias mudanças seguidas num refresh só
    void scheduleRefresh();
    PresenceProvider m_presenceProvider;
    QHash<QString, CharPresenceResult> m_presenceResults; // chave: nome em minúsculo
    int m_totalScenes = 0;
    int m_totalChapters = 0;

    int m_topInset = 0;
    int m_rightInset = 0;
    bool m_positioned = false;

    QLabel* m_breakdownLabel = nullptr;
    ScreenplayBreakdown* m_breakdown = nullptr;

    QWidget* m_header = nullptr;
    QLabel* m_title = nullptr;
    QToolButton* m_backBtn = nullptr;
    QToolButton* m_closeBtn = nullptr;

    QStackedWidget* m_stack = nullptr;

    // Página 0: overview (Partitura)
    QLabel* m_heroWords = nullptr;
    QLabel* m_heroSub = nullptr;
    QLabel* m_heroStreak = nullptr;
    StatsPartitura* m_lombada = nullptr;
    QLabel* m_chapterInfo = nullptr;
    StatsPartitura* m_rows = nullptr;
    QLabel* m_rowsEmpty = nullptr;
    QLabel* m_rowsWarning = nullptr;
    QLabel* m_tileValue[3] = {nullptr, nullptr, nullptr};
    QLabel* m_tileDetail[3] = {nullptr, nullptr, nullptr};
    QWidget* m_bondChips = nullptr;
    FlowLayout* m_bondChipsLay = nullptr;
    struct ScopedChapter { QString manuscriptId, id, title; int words = 0, dialoguePct = 0, scenes = 1; };
    QVector<ScopedChapter> m_scoped; // o que a lombada está mostrando agora

    // Filtro por território (M7) — esmaece (não esconde) quem não bate.
    QToolButton* m_territorioFilterBtn = nullptr;
    QMenu* m_territorioFilterMenu = nullptr;
    QString m_territorioFilterId; // Territorio::id filtrado; vazio = sem filtro
    QStringList m_rowElementIds;  // quem está nas linhas da Partitura
    // Nome curto e cenas por capítulo de cada linha (pra frase do capítulo).
    QVector<QPair<QString, QVector<int>>> m_rowPresence;

    // "" = segue o manuscrito ativo (padrão) | "*" = obra inteira | <id>
    QString m_msScope;
    QToolButton* m_msScopeBtn = nullptr;
    QMenu* m_msScopeMenu = nullptr;


    // Página 1: personagem
    QString m_currentElementId;
    QLabel* m_charPhoto = nullptr;
    QLabel* m_charName = nullptr;
    QLabel* m_charPresenceSummary = nullptr;
    StatsPartitura* m_charLombada = nullptr;
    QPushButton* m_charStatusBtn = nullptr;
    QPushButton* m_charLocationBtn = nullptr;
    QPushButton* m_charOrigemBtn = nullptr;
    QPushButton* m_charLocalAtualBtn = nullptr;
    TerritorioStore* m_territorioStore = nullptr;
    QLabel* m_charInconsistencyWarning = nullptr;
    QWidget* m_charBondsList = nullptr;
    QVBoxLayout* m_charBondsLay = nullptr;

    enum class ChemistrySort { Scenes, Chapters, CrossDialogues };
    ChemistrySort m_chemSort = ChemistrySort::Scenes;
    QToolButton* m_chemSortBtn = nullptr;
    QWidget* m_chemList = nullptr;
    QVBoxLayout* m_chemLay = nullptr;

    // Arrastar o popup de diálogos do par (Química) pelo cabeçalho — ver
    // openChemistryPopup()/eventFilter().
    bool m_chemPopupDragging = false;
    QPoint m_chemPopupDragOffset;

    QLabel* m_charDoc = nullptr;

    // Arrastar / redimensionar o painel.
    bool m_userPlaced = false;   // a pessoa moveu ou mudou o tamanho nesta sessão
    bool m_dragging = false;
    QPoint m_dragStartGlobal;
    QPoint m_dragStartPos;
    QWidget* m_grips[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    int m_resizeEdges = 0;       // Qt::Edges da alça em uso
    QPoint m_resizeStartGlobal;
    QRect m_resizeStartGeom;
};
