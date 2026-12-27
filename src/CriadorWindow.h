#pragma once

// Criador de Mundos 3.0 — a janela nova (etapa 2 do plano).
// Requisito visual: o Lab SKZzTBsYVaypvXYRN1tkyf (concepts/criador-3).
//   - barra de tipos + lista que RECUAM quando o cursor fica no conteúdo
//     (só ícones e bolinhas) e voltam quando ele passa pra esquerda;
//   - régua do ano no alto, que vale pra tudo;
//   - ficha: faixa com imagem, retrato (foto ou silhueta pintada na cor da
//     facção), campos ligados como texto com pontinho de cor (× e + só com o
//     mouse em cima), barras de reinado, "Ligações que o mundo fez sozinho".
// Os artigos (coluna da direita) chegam na etapa 3; as vistas, na 4.

#include "WorldArticles.h"
#include "WorldCatalog.h"

#include <memory>
#include <QHash>
#include <QPointer>
#include <QWidget>

#include <functional>
#include <optional>

class QLabel;
class QLineEdit;
class QListWidget;
class QScrollArea;
class QTimer;
class QToolButton;
class QVBoxLayout;
class QPropertyAnimation;
class QFrame;
class YearRuler;
class ArticlePane;
class QSplitter;
class QStackedWidget;
class FamilyView;
class FactionWeb;
class CriadorMap;
class GalaxyWorld;
class StripView;
class NearTools;
class AstroTree;
class QMenu;
class QShortcut;
class PageEdge;
namespace galaxy { class Globes; class NewGalaxy; class Panel; }
namespace carto { struct ProjectLink; }
namespace real { class NewRealMap; struct Item; }

class CriadorWindow : public QWidget {
    Q_OBJECT
public:
    explicit CriadorWindow(const WorldCatalog::Sources& sources, QWidget* parent = nullptr);
    // Dicas da ferramenta (Tutorial Lab 2): o que os balões apontam.
    QList<QWidget*> tipParts(const QString& part) const;

    void setSources(const WorldCatalog::Sources& sources);   // troca de projeto
    void setGalaxyLink(const carto::ProjectLink& link);      // o que o Navegador precisa do projeto (o mesmo do Mapa)
    void flushGalaxy();                                      // grava a galáxia, já (fechar o app)
    void openEntry(WorldStore::Kind kind, const QString& id);
    void openPlaceArticle(const QString& placeId, const QString& nodeId);   // atalhos do Mapa, da Busca e das menções
    void openSystem(const QString& systemId, const QString& nodeId);       // sistema do Construtor (nodeId = regra que pisca)
    int year() const { return m_year; }
    void flash(const QString& msg, const QString& action = QString(), std::function<void()> onAction = {});   // aviso rápido no canto de cima

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    void openCharacterSheetRequested(const QString& drawerKey, const QString& itemId);
    void openOnMapRequested(const QString& placeId);
    // Mesa do cartógrafo: a ferramenta de pintar abre o Mapa em tela inteira já com ela
    void openMapToolRequested(const QString& placeId, const QString& tool);
    void newEarthMapRequested();      // a janela Novo mapa, do Mapa

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;   // Ctrl+Z: desfaz o último × ou lixeira da ficha
    void showEvent(QShowEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void buildUi();
    void applyTheme();
    void scheduleRefresh();
    void refreshAll();
    void rebuildRail();
    void rebuildList();
    void rebuildPage();
    void rebuildTabs();
    void addTipsButton();
    void rebuildView();
    void setView(const QString& view);
    void setYear(int year);
    void setCollapsed(bool collapsed);
    void selectKind(WorldStore::Kind kind);
    void navigate(const QString& ownerKey);
    void createNew();
    void trashEntries(WorldStore::Kind kind, const QStringList& ids);   // botão direito › Mandar pra lixeira (uma ou várias)
    // Desfazer (15/12): tirar uma ligação (×) e mandar pra lixeira avisam com "Desfazer", e o Ctrl+Z refaz o caminho
    struct UndoStep { QString msg; std::function<void()> fn; };
    QList<UndoStep> m_fichaUndo;
    void pushUndo(const QString& msg, std::function<void()> undo);
    bool undoFicha();
    void createPlain();               // a ficha nova, sem pergunta (o "+ Novo" de sempre)
    void changeImage(const WorldCatalog::Entry& e);
    void showTrashMenu();
    void refreshTrashButton();
    QWidget* buildFicha(const WorldCatalog::Entry& e);
    QWidget* buildHeader(const WorldCatalog::Entry& e);
    // O mapa (CriadorMap) é um só. Casa nova (Lab E9jSjuCogW3dJ4YWGbX5CT, aprovada 01/12):
    // minimapa embaixo (ou em cima) da lista, "Expandir" = Mesa do cartógrafo (aba Mapa),
    // "Tela inteira" = o Mapa na janela dele.
    CriadorMap* ensureMap();
    std::optional<QString> mapPlaceFor(const WorldCatalog::Entry& e);   // nada = essa ficha não tem mapa; "" = o mapa inteiro
    void buildMapDock(QWidget* parent);
    void buildCartoPage();
    void updateMinimap(const std::optional<WorldCatalog::Entry>& e);
    void applyRailMode();          // com minimapa: barra só de ícones e lista aberta, sem recolher
    bool railIcons() const { return m_collapsed || fixedLeft(); }
    bool fixedLeft() const { return m_minimapOn || m_galaxyOn; }   // coluna sempre aberta, nada recolhe
    void setMapUp(bool up);
    void applyLeftSizes();
    void placeMapGrip();
    void enterCarto();
    void leaveCarto();
    void layoutCarto();
    QWidget* buildField(const WorldCatalog::Entry& e, const WorldSchema::FieldDef& def);
    QWidget* buildBacklinks(const WorldCatalog::Entry& e);
    QWidget* buildChronology(const WorldCatalog::Entry& e);
    QWidget* buildDiplomacy(const WorldCatalog::Entry& e);
    QWidget* buildPopulation(const QString& placeId);
    QWidget* buildBreakdown(std::optional<qint64> total, const QStringList& kids);
    void openWorldPanel();
    void rebuildFactions();
    void rebuildCalendar();
    QWidget* buildCalendarEditor();
    QWidget* buildDayPanel(int month, int day);
    QWidget* buildAlertCard(const WorldCatalog::Alert& a, bool compact);
    void rebuildCoherence();
    // Sistemas (04/12, CriadorWindowSystems.cpp): área, espectro, "vale em", trechos e as vistas Perfil e Novo
    QWidget* buildSystemField(const WorldCatalog::Entry& e, const QString& key);
    QWidget* buildSystemQuotes(const WorldCatalog::Entry& e);
    void rebuildPerfil();
    void rebuildNovo();
    // Dados dos territórios (27/12, CriadorWindowPaint.cpp): Pintar no mapa e Sistemas na ficha do lugar
    struct PaintVal { QString key; QString name; QColor color; double k = 1; };
    QStringList systemPlaces(const QString& systemId) const;      // "Vale em" que ainda existe; vazio = o mundo todo
    QStringList placesAbove(const QString& placeId) const;        // sobe pelo "Fica em"
    QHash<QString, QColor> paintColors(WorldStore::Kind kind) const;
    QHash<QString, QColor> colorsForPaint(const QString& mode) const;
    QList<PaintVal> paintValues(const QString& mode, const QString& placeId, const QHash<QString, QColor>& colors) const;
    QString paintName(const QString& mode) const;
    void setPaint(const QString& mode);   // control · religion · peoples · languages · system:<id> · "" = nada
    QString syncPaint(const std::optional<WorldCatalog::Entry>& e);
    void buildPaintLegend();
    void layoutPaintLegend();
    void layoutCartoBtns();
    void showPaintMenu(QWidget* anchor);
    QWidget* buildPlaceSystems(const WorldCatalog::Entry& e);
    void linkSystem(const QString& systemId, const QString& placeId);
    void openSystemPicker(QWidget* anchor, const QString& placeId);
    QString m_paint, m_paintHot, m_paintRoot, m_paintSig;
    QToolButton* m_paintMini = nullptr;
    QToolButton* m_paintBtn = nullptr;
    QFrame* m_paintLegend = nullptr;
    QLabel* m_paintTitle = nullptr;
    QScrollArea* m_paintScroll = nullptr;
    void openNovo(const QString& categoryId);
    QWidget* m_perfPage = nullptr;
    QScrollArea* m_perfScroll = nullptr;
    QWidget* m_novoPage = nullptr;
    QScrollArea* m_novoScroll = nullptr;
    bool m_catOpen = false;          // grade das 12 áreas aberta na ficha
    bool m_fxAll = false;            // "Ver os 10 de cada"
    QString m_newCat = QStringLiteral("magic");
    QString m_newName;
    bool m_newTpl = true;
    QWidget* chip(const QString& ownerKey, const QString& extra, std::function<void()> onRemove, bool secret = false,
                  const QString& label = QString(), std::function<void()> onClick = {});
    QWidget* addButton(const QString& text, WorldStore::Kind target, std::function<void(const QString&)> onPick);
    void connectSources();

    // A casa da galáxia (Lab GXY97B1tJwUpwj2zXuuTsQ, 03/12; CriadorWindowGalaxy.cpp): com o mapa ativo sendo uma
    // galáxia, a faixa no lugar do cabeçalho e a árvore dos astros no lugar da lista de Lugares.
    void setupGalaxy();
    void syncGalaxyMode();
    void placeStrip();
    void applyGalaxyTheme();
    void buildNearPage();
    void syncPage();                  // põe a Página onde deve estar (ou devolve a ficha pro lugar dela)
    void onNear(bool on);
    void renameEntry(const WorldCatalog::Entry& e, const QString& name);
    QString headKind(const WorldCatalog::Entry& e) const;
    QStringList headHtml(const WorldCatalog::Entry& e) const;
    void openLink(const QString& href);
    QString astroOf(const WorldCatalog::Entry& e) const;    // onde a ficha fica na galáxia
    QString selfAstro(const WorldCatalog::Entry& e) const;  // a ficha É esse astro
    void updateStrip(const std::optional<WorldCatalog::Entry>& e);
    void pickAstro(const QString& key, bool keepSearch = false);
    void rebuildTree();
    bool treeShown() const { return m_galaxyOn && m_kind == WorldStore::Kind::Place; }
    void createAstro(int kind, const QString& parent, const QString& form = QString());
    void focusName();
    void fillAstroAdd(QMenu* menu, const QString& key);
    void fillBuildMenu(QMenu* menu, const QString& key);
    void astroNewMenu();
    void astroMenu(const QString& row, const QPoint& global);
    QPixmap astroIcon(const QString& key, int px) const;
    QWidget* buildGalaxyTitle(const WorldCatalog::Entry& e);
    class QToolButton* astroButton(const QString& key, QWidget* parent);
    QWidget* buildInside(const QString& key, const QString& title, const QStringList& kids);
    QWidget* buildAstroFacts(const QString& key);
    QWidget* buildTech(const QString& key);
    QWidget* buildRealms();
    void addAstroOptions(QMenu* menu, std::function<void(const QString&)> onPick);

    GalaxyWorld* m_galaxy = nullptr;
    galaxy::Globes* m_globes = nullptr;
    StripView* m_strip = nullptr;
    NearTools* m_tools = nullptr;     // o painel da ferramenta aberta de perto
    void setupTools();
    void syncTools();
    void removeAstro(const QString& key);
    void undoAstro(int id);           // 0 = a última
    void afterUndo(const QStringList& path);
    QShortcut* m_undoKey = nullptr;
    // aba Galáxia
    QWidget* m_galPage = nullptr;
    StripView* m_galMap = nullptr;
    // Navegador: a aba Galáxia é o mapa vivo, com exploração e criação (o Astrônomo fica com a galáxia do Lab)
    void enterLive();
    void leaveLive();
    void closeLive(const QString& nextRoot);
    bool liveMode() const;
    void loadLive();                  // refaz a galáxia do Navegador em segundo plano
    void showLive();
    QString m_liveLoading;            // o arquivo que está sendo lido ("" = nenhum)
    int m_liveToken = 0;
    bool liveShown() const;
    void liveSheet(const QString& key, bool close);
    galaxy::Panel* m_live = nullptr;
    std::shared_ptr<carto::ProjectLink> m_liveLink;
    QString m_livePick;               // astro escolhido no mapa, esperando a galáxia reler o arquivo
    QString m_liveSel;                // a ficha aberta na hora de entrar
    bool m_liveNear = false;
    // pintar território (Lab "Navegador por proclamação", 03/12)
    void paintRealm(const QString& region);
    void chooseWorlds(const QString& key);   // a gaveta de proclamar, no mapa vivo: um território ou um sistema
    void retireAstro(const QString& key);
    void offMap(std::function<void()> fn);   // mexer na galáxia com o mapa vivo aberto: ele grava e sai antes
    bool isMapOnly(const WorldCatalog::Entry& e) const;   // um mundo que ainda não é da história
    QWidget* buildMapOnly(const QString& key);
    QWidget* buildSysFoot(const QString& key);   // "" = um território novo
    QString m_paintKey;               // o que espera o mapa chegar ("+" = um novo)
    QString m_globesFile;
    // Mundo real (14/12, CriadorWindowReal.cpp): a Terra de verdade como o mapa do mundo
    bool realMode() const;
    const real::Item* realItem(const QString& placeId) const;   // o lugar no mapa real (nada = fora dele)
    QPixmap realSwatch(const real::Item& it, int px) const;
    QWidget* buildRealName(const WorldCatalog::Entry& e);
    QWidget* buildRealFacts(const WorldCatalog::Entry& e);
    void realTool(const QString& tool);
    void realNewMenu();
    void newRealMap();
    real::NewRealMap* m_newReal = nullptr;
    QToolButton* m_cartoEye = nullptr;
    // criar e trocar de mapa sem sair daqui
    void newMapWindow();
    void switchMap(const QString& id);
    void mapListChanged();            // outro mapa ativo: lê tudo de novo
    void fillMapMenu(QMenu* menu);
    galaxy::NewGalaxy* m_newGalaxy = nullptr;
    QWidget* m_noMap = nullptr;       // "Este mundo ainda não tem mapa"
    // ver de perto: a Página (artigo e ficha) por cima da direita
    QWidget* m_page = nullptr;
    QWidget* m_pageBody = nullptr;
    PageEdge* m_pageEdge = nullptr;
    QShortcut* m_esc = nullptr;
    QToolButton* m_pageArt = nullptr;
    QToolButton* m_pageFic = nullptr;
    bool m_pageIn = false;            // o artigo e a ficha estão morando na Página
    bool m_pageOpen = false;          // a escolha da pessoa
    bool m_pageFicha = false;
    int m_pageW = 380;
    bool m_always = false;
    int m_gripH = 0;
    QWidget* m_stripSlot = nullptr;   // o lugar da faixa; ela mesma é solta no m_body
    AstroTree* m_tree = nullptr;
    QWidget* m_body = nullptr;
    QString m_treeRow;
    int m_stripH = 0;                 // 0 = automática
    bool m_galaxyOn = false;
    std::function<void()> m_toastAction;
    QTimer* m_toastTimer = nullptr;

    WorldCatalog m_catalog;
    CriadorMap* m_map = nullptr;
    QString m_mapFocus;
    QSplitter* m_leftSplit = nullptr;   // [barra + lista] e o minimapa, um em cima do outro
    QWidget* m_nav = nullptr;           // barra dos tipos + lista (flutua por cima do mapa na Mesa do cartógrafo)
    QWidget* m_mapDock = nullptr;
    QWidget* m_mapBody = nullptr;
    QLabel* m_mapTitle = nullptr;
    QToolButton* m_mapPosBtn = nullptr;
    QWidget* m_mapGrip = nullptr;   // a alça do canto (MapGrip, no .cpp)
    int m_listW = 250;              // largura da lista com o minimapa (a alça muda)
    bool m_minimapOn = false;
    bool m_mapUp = false;
    bool m_leftInit = false;
    QWidget* m_cartoPage = nullptr;
    QSplitter* m_cartoSplit = nullptr;
    QWidget* m_cartoMapHost = nullptr;
    QWidget* m_cartoBar = nullptr;
    QWidget* m_cartoBtns = nullptr;
    QToolButton* m_navShut = nullptr;
    bool m_navHidden = false;
    bool m_inCarto = false;
    WorldArticles m_book{&m_catalog};
    ArticlePane* m_article = nullptr;
    QSplitter* m_split = nullptr;
    QVBoxLayout* m_headerLayout = nullptr;
    QWidget* m_header = nullptr;
    // abas: "ficha" | "fam" (as outras entram quando ficarem prontas)
    QString m_view = QStringLiteral("ficha");
    QWidget* m_tabs = nullptr;
    QStackedWidget* m_stack = nullptr;
    QWidget* m_fichaPage = nullptr;
    QWidget* m_famPage = nullptr;
    QLabel* m_famTitle = nullptr;
    QLabel* m_famSub = nullptr;
    QLabel* m_famEmpty = nullptr;
    QScrollArea* m_famScroll = nullptr;
    FamilyView* m_family = nullptr;
    QWidget* m_coerPage = nullptr;
    QWidget* m_facPage = nullptr;
    QLabel* m_facSub = nullptr;
    QLabel* m_facTitle = nullptr;
    FactionWeb* m_web = nullptr;
    QScrollArea* m_facList = nullptr;
    QString m_relEditing;                 // relação aberta no formulário ("" = nova)
    bool m_relFormOpen = false;
    QWidget* m_calPage = nullptr;
    QScrollArea* m_calScroll = nullptr;
    int m_calMonth = 0;
    int m_calDay = 0;            // 0 = nenhum dia aberto
    bool m_calEdit = false;
    QScrollArea* m_coerScroll = nullptr;
    WorldStore::Kind m_kind = WorldStore::Kind::Character;
    QString m_selected;
    int m_year = 0;
    bool m_yearTouched = false;
    bool m_collapsed = false;
    bool m_splitInit = false;
    bool m_hideSecrets = false;   // "Como o leitor vê" (etapa 4)
    QString m_filter;

    QWidget* m_rail = nullptr;
    QVBoxLayout* m_railLayout = nullptr;
    QWidget* m_listPane = nullptr;
    QWidget* m_listHead = nullptr;
    QLineEdit* m_search = nullptr;
    QToolButton* m_newBtn = nullptr;
    QToolButton* m_trashBtn = nullptr;
    QListWidget* m_list = nullptr;
    QWidget* m_main = nullptr;
    QScrollArea* m_scroll = nullptr;
    class QToolButton* m_worldBtn = nullptr;
    QLabel* m_worldName = nullptr;
    QLabel* m_yearLabel = nullptr;
    YearRuler* m_ruler = nullptr;
    QToolButton* m_readerBtn = nullptr;
    QLabel* m_toast = nullptr;
    void setReaderMode(bool on);
    QTimer* m_refreshTimer = nullptr;
    QTimer* m_collapseTimer = nullptr;
    bool m_pendingCollapse = false;
    QPropertyAnimation* m_railAnim = nullptr;
    QPropertyAnimation* m_listAnim = nullptr;
    QList<QMetaObject::Connection> m_sourceConnections;
};
