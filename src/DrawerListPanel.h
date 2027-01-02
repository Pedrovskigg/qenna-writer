#pragma once

// ProjectModel traz Drawer/DrawerItem/Folder, usados por valor na busca.
#include "ProjectModel.h"

#include <QFrame>
#include <QPair>
#include <QHash>
#include <QSet>
#include <QList>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <functional>

class QLabel;
class QPushButton;
class QToolButton;
class QVBoxLayout;
class QHBoxLayout;
class QScrollArea;
class ProjectModel;
class ElementsStore;
class BondsLayer;
class DocCache;
class QLineEdit;
class QMenu;
class QTimer;
struct DwBond;
struct DwEntry;

class DrawerListPanel : public QWidget {
    Q_OBJECT
public:
    enum SortMode { SortCreation, SortAlpha, SortRole, SortAppearances };
    // Estilos da gaveta — cada gaveta lembra o seu, e o menu só oferece o que
    // cabe no tipo dela (Retratos, Polaroid, Crachás e Galeria só pra gaveta
    // de elemento; Árvore, Fichário, Sumário e Caderno corrido só pra gaveta de documento).
    enum class Style { Classic, Portraits, Polaroid, Badges, Gallery, Dossier, Table,
                       DocTree, DocCards, DocToc, DocNotebook };

    // Cascata das linhas (gaveta abrindo, troca de estilo ou de gaveta).
    void playIntro(int delayMs = 70);

    explicit DrawerListPanel(ProjectModel* model, QWidget* parent = nullptr);

    void setElementsStore(ElementsStore* store);
    // Necessários para a busca olhar o CONTEÚDO dos documentos, não só o
    // título: o cache evita reler do disco o que já está aberto.
    void setDocCache(DocCache* cache);
    void setProjectRoot(const QString& root) { m_projectRoot = root; }

    void openDrawer(const QString& drawerKey, const QString& folderId = QString());
    void closePanel();
    // LeftBar "Gavetas com cor": o cabeçalho herda a cor da gaveta.
    void setHeaderTint(bool on);
    // LeftBar "Lê a cena": faixa logo abaixo do cabeçalho com os itens dessa
    // gaveta que aparecem na folha aberta (id, título). Vazio esconde.
    void setSceneHighlight(const QString& heading, const QList<QPair<QString, QString>>& items);
    bool isPanelOpen() const { return !m_currentKey.isEmpty(); }
    bool showsCharacters() const { return currentDrawerIsCharacter(); }   // dicas da gaveta (Tutorial Lab 2)
    QString currentDrawerKey() const { return m_currentKey; }
    bool heightIsUserSet() const { return m_heightUserSet; }
    int desiredHeight() const { return m_desiredHeight; }
    // Aviso no pé da gaveta ("foi pra lixeira", com Desfazer). 15/12/2026.
    void showToast(const QString& text, std::function<void()> undo = {});
    // A lixeira desta gaveta, no lugar da lista (vem pelo menu ⋯).
    void showTrash(bool on);
    bool trashShown() const { return m_trashView; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    void itemActivated(QString drawerKey, QString itemId);
    void newItemRequested(QString drawerKey, QString folderId);
    void newFolderRequested(QString drawerKey, QString parentFolderId);
    void panelClosed();
    void editItemRequested(QString drawerKey, QString itemId);
    void deleteItemRequested(QString drawerKey, QString itemId);   // vai pra lixeira (15/12/2026)
    void restoreItemRequested(QString drawerKey, QString itemId);  // volta da lixeira
    void deleteItemsRequested(QString drawerKey, QStringList itemIds);   // vários (seleção)
    void purgeItemRequested(QString drawerKey, QString itemId);    // "Excluir de vez", de dentro da lixeira
    void openInRefMenuRequested(QString drawerKey, QString itemId);
    void addElementRequested(QString drawerKey, QString itemId);
    void removeElementRequested(QString drawerKey, QString itemId);
    void generateCharacterImageRequested(QString drawerKey, QString itemId);
    void panelWidthChanged();
    void panelHeightChanged();
    // Vínculos: arrastar nome de personagem em outro card
    void bondCreateRequested(QString drawerKey, QString fromItemId, QString toItemId,
                             QPoint spawnGlobalPos);
    void bondViewRequested(QString drawerKey, QString bondId, QPoint spawnGlobalPos);

public slots:
    // Re-emitidos pelo MainWindow após characterBondsChanged: dão a chance
    // do painel atualizar a BondsLayer e expandir a largura interna.
    void refreshBonds();

private slots:
    void onDrawersChanged();
    void applyTheme();

private:
    // ---- estilos e ferramentas (DrawerListPanelStyles.cpp) ----
    Style storedStyleFor(const QString& drawerKey) const;
    bool styleAllowed(Style s) const;
    void setStyle(Style s);
    void showMoreMenu();
    static QString styleId(Style s);
    QString widthKeyFor(Style s) const;
    int defaultWidthFor(Style s) const;
    void applyStyleWidth();
    QList<DrawerItem> visibleItems(bool* searching) const;
    QString effectiveRole(const DrawerItem& it) const;
    QPixmap itemPhoto(const DrawerItem& it) const;
    QString itemHtml(const DrawerItem& it) const;
    QString itemOneLine(const DrawerItem& it) const;
    QList<QPair<QString, QString>> itemFields(const DrawerItem& it) const;
    void computeAppearances();
    QList<bool> appearsFor(const DrawerItem& it) const;
    QString appearsMeta(const QList<bool>& ap) const;
    QList<DwBond> dwBonds() const;
    QList<DwEntry> dwEntries(const QList<DrawerItem>& items) const;
    void buildPortraits(const QList<DrawerItem>& items);
    void buildPolaroid(const QList<DrawerItem>& items);
    void buildBadges(const QList<DrawerItem>& items);
    QWidget* motionArea() const;
    void buildGallery(const QList<DrawerItem>& items);
    void buildDossier(const QList<DrawerItem>& items);
    void buildTable(const QList<DrawerItem>& items);
    void buildCompare();
    // ---- formas da gaveta de documento (DrawerDocStyles.cpp) ----
    // A gaveta inteira à vista, com as pastas como seções (ou galhos, na Árvore).
    struct DocInfo { int words = 0; QString excerpt; };
    static bool isDocStyle(Style s);
    DocInfo docInfo(const DrawerItem& it) const;
    QList<DrawerItem> docItems() const;              // a gaveta toda, filtrada pela tag e na ordem escolhida
    QStringList docTags() const;
    QWidget* makeTagBar();
    void wireDocWidget(QWidget* w, const QString& itemId);
    QWidget* makeFolderHeader(const QString& folderId, const QString& text, const QString& right, int kind);
    void buildDocTree();
    void buildDocCards();
    void buildDocToc();
    void buildDocNotebook();
    void wireView(class DwBondDragBase* v);
    void openCompare(const QString& a, const QString& b);
    void closeCompare();
    void addBondMenu(QMenu* menu, const QString& fromId);
    void addCompareMenu(QMenu* menu, const QString& itemId);
    void armHover(const QString& itemId, const QRect& globalRect);
    void disarmHover();
    void showHoverCard();

    void rebuildContents();
    void rebuildFolderStrip();
    void updateActionBar();
    void updateSortButton();
    void updateViewButton();
    void updateSizeButton();
    void enterFolder(const QString& folderId);
    void goUpOneLevel();
    void updateBreadcrumb();
    void showItemContextMenu(const QString& itemId, const QPoint& globalPos);
    void showFolderContextMenu(const QString& folderId, const QPoint& globalPos);
    void showNewGroupDialog(const QStringList& assignItemIds = {});

    // ---- seleção de vários (DrawerSelection.cpp) ----
    void markSelectable(QWidget* w, const QString& itemId);
    void activateItem(const QString& itemId);          // clique num item: abre, ou marca com Ctrl/Shift
    bool selectionClick(const QString& itemId);
    void clearSelection();
    void selectAllShown();
    QStringList shownItemIds() const;
    QStringList selectedIds() const;
    QStringList dragIds(const QString& itemId) const;
    void refreshSelection();                           // realce e faixa do pé
    void buildSelectionBar();
    void showSelectionMenu(const QPoint& globalPos);
    void fillMoveMenu(QMenu* menu, const QStringList& ids);
    void fillGroupMenu(QMenu* menu, const QStringList& ids);
    void announce(const QString& text, const QList<ProjectModel::ItemPlace>& before);
    void moveItems(const QStringList& ids, const QString& destKey, const QString& folderId);
    void groupItems(const QStringList& ids, const QString& groupId);
    void tagItems(const QStringList& ids);
    void trashItems(const QStringList& ids);
    QStringList m_selected;
    QString m_selAnchor;                               // de onde o Shift + clique conta
    QList<QPointer<QWidget>> m_selWidgets, m_selMarks;
    QPointer<class DwBondDragBase> m_selView;
    QPointer<class QTableWidget> m_selTable;
    QWidget* m_selBar = nullptr;
    QLabel* m_selCount = nullptr;

    QWidget* makeRow(const QString& label, bool isFolder, const QString& id, const QString& role);
    QWidget* makeElementCard(const QString& itemId, const QString& title, const QString& role, const QString& elementId);
    QWidget* makeEmptyState();

    // ── Busca dentro da gaveta aberta ──
    // Escopada à gaveta, e ignorando a pasta atual de propósito: o caso de uso
    // é justamente achar o item que está numa subpasta que o autor não lembra
    // qual é. Por isso cada resultado mostra em que pasta mora.
    void setSearchActive(bool on);
    void runDrawerSearch();
    QList<DrawerItem> searchHits() const;
    QString itemFolderPath(const QString& folderId) const;
    QString itemPlainText(const DrawerItem& it) const;
    QString folderTitle(const QString& folderId) const;
    QStringList ancestorFolderIds(const QString& folderId) const;

    QString createButtonLabel() const;
    QString menuQss() const;
    QString currentDrawerColor() const;
    bool currentDrawerIsCharacter() const;
    bool currentDrawerIsElement() const;

    void recomputeCardPositions();
    void positionBondsLayer();
    QPointF mapToListHost(const QPoint& globalPos) const;
    void updateBondHover(const QPoint& globalPos);
    void dispatchBondClick(const QPoint& globalPos);
    void startBondDrag(const QString& fromItemId);
    void updateBondDragPreview(const QPoint& globalPos);
    void finishBondDrag(const QPoint& globalPos);
    void cancelBondDrag();

    ProjectModel* m_model;
    ElementsStore* m_elementsStore = nullptr;
    QString m_currentKey;
    QString m_currentFolderId;
    QLabel* m_titleLabel;
    QWidget* m_header = nullptr;
    bool m_headerTint = false;
    void applyHeaderLook();
    void refreshHeaderIcons();
    QWidget* m_sceneStrip = nullptr;
    class QLayout* m_sceneStripLayout = nullptr;
    QVBoxLayout* m_listLayout;
    QScrollArea* m_scroll;
    QWidget* m_listHost = nullptr;

    // Vínculos
    BondsLayer* m_bondsLayer = nullptr;
    QHash<QString, QWidget*> m_cardByItemId;
    QString m_bondDragSource;            // itemId em drag de criação de bond
    QPointF m_bondDragFromLocal;         // anchor no listHost
    QPoint  m_bondDragStartGlobal;       // ponto inicial do press (pra threshold)
    bool m_bondDragActive = false;
    QWidget* m_bondDragWidget = nullptr; // widget que tem o grabMouse durante drag
    QLabel* m_bondHintLabel = nullptr;

    // Header / action bar
    QToolButton* m_moreBtn = nullptr;   // ⋯: estilo, exibição, tamanho, ordem, ferramentas
    QToolButton* m_pinBtn;
    QToolButton* m_viewBtn;
    QToolButton* m_sortBtn;
    QToolButton* m_sizeBtn;
    QToolButton* m_searchBtn = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QString m_searchQuery;
    DocCache* m_cache = nullptr;
    QString m_projectRoot;
    // Conteúdo em texto puro por item, montado sob demanda e jogado fora ao
    // fechar a busca. Sem isso, cada tecla digitada releria os arquivos todos.
    mutable QHash<QString, QString> m_searchTextCache;
    QPushButton* m_createBtn;
    QPushButton* m_folderBtn;
    QWidget* m_folderStrip = nullptr;
    class QLayout* m_folderStripLayout = nullptr;   // quebra linha: pasta de nome comprido não corta mais

    // Estado de UI por painel (não persiste entre projetos)
    SortMode m_sortMode = SortCreation;
    bool m_sortAscending = true;
    bool m_gridView = true;
    bool m_pinned = false;
    int m_cardSizeIdx = 2; // 0=S 1=M 2=G

    // Estilos e ferramentas
    Style m_style = Style::Classic;
    bool m_toolAppears = false;
    bool m_toolHover = true;
    bool m_toolTags = false;               // gaveta de documento: filtrar por tag
    bool m_toolSize = false;               // gaveta de documento: tamanho de cada um
    QString m_tagFilter;
    QString m_activeDocId;                 // o último aberto pela gaveta (marcado nas formas de documento)
    QSet<QString> m_foldedFolders;         // pastas dobradas na Árvore, por gaveta
    mutable QHash<QString, DocInfo> m_docInfo;
    QWidget* m_altHost = nullptr;          // Dossiê, Tabela e Lado a lado ocupam o painel todo
    class QVBoxLayout* m_altLayout = nullptr;
    QString m_dossierSel;
    QString m_compareA, m_compareB;
    bool m_compareDiff = false;
    QHash<QString, QList<bool>> m_appears;  // elementId -> presença por capítulo
    QStringList m_chapterLabels;
    mutable QHash<QString, QString> m_previewCache;
    QTimer* m_hoverTimer = nullptr;
    // contagem de palavras da tabela: o doc mudou no editor → refaz só aquela célula, depois de uma pausa
    QTimer* m_wordsTimer = nullptr;
    QSet<QString> m_wordsDirty;
    void onDocContentChanged(const QString& key);
    void refreshDirtyWordCells();
    QLabel* m_hoverCard = nullptr;
    QString m_hoverItemId;
    QRect m_hoverRect;

    // Drag state (foto -> reorder/mover)
    QPoint m_dragStartPos;
    QString m_pressedItemId;
    QWidget* m_dropIndicator = nullptr;

    // Resize state (handles direita / inferior)
    QWidget* m_resizeHandle = nullptr;       // borda direita (largura)
    QWidget* m_resizeHandleBottom = nullptr; // borda inferior (altura)
    bool m_resizing = false;                 // resize horizontal em curso
    bool m_resizingV = false;                // resize vertical em curso
    int m_resizeStartGlobalX = 0;
    int m_resizeStartGlobalY = 0;
    int m_resizeStartWidth = 0;
    int m_resizeStartHeight = 0;
    bool m_heightUserSet = false;            // se true, MainWindow respeita altura escolhida
    int m_desiredHeight = 0;                 // altura escolhida pelo user (preserva entre show/hide)
    void saveStoredWidth();
    int loadStoredWidth() const;
    void saveStoredHeight();
    int loadStoredHeight() const;
    void startItemDrag(QWidget* photoLabel, const QString& itemId);
    void clearItemDropIndicator();
    void showItemDropIndicatorAt(QWidget* targetCard, bool before);
    // Linha de soltar ao lado de uma pasta: em pé entre os chips, deitada
    // entre os cabeçalhos de pasta (estilos de documento).
    void showFolderDropIndicatorAt(QWidget* target, bool before);
    // Pasta pode ser arrastada pra trocar de lugar com as outras.
    void installFolderDragSource(QWidget* w, const QString& folderId);
    void installDropTargetOnCard(QWidget* card, const QString& itemId);
    void installDropTargetOnFolderChip(QWidget* chip, const QString& folderId);
    class QToolButton* m_tipsBtn = nullptr;

    // ---- lixeira da gaveta (DrawerTrash.cpp) ----
    bool m_trashView = false;
    QWidget* m_actionBar = nullptr;
    QWidget* m_toast = nullptr;
    QLabel* m_toastText = nullptr;
    QPushButton* m_toastUndo = nullptr;
    QTimer* m_toastTimer = nullptr;
    std::function<void()> m_toastUndoFn;
    QList<ProjectModel::TrashedItem> trashHere() const;
    void buildTrash();
    void placeToast();
    void showTrashItemMenu(const QString& itemId, const QPoint& globalPos);
};
