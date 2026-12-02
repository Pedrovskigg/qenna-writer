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

#include <QHash>
#include <QPointer>
#include <QWidget>

#include <optional>

class QLabel;
class QLineEdit;
class QListWidget;
class QScrollArea;
class QTimer;
class QToolButton;
class QVBoxLayout;
class QPropertyAnimation;
class YearRuler;
class ArticlePane;
class QSplitter;
class QStackedWidget;
class FamilyView;
class FactionWeb;
class CriadorMap;

class CriadorWindow : public QWidget {
    Q_OBJECT
public:
    explicit CriadorWindow(const WorldCatalog::Sources& sources, QWidget* parent = nullptr);

    void setSources(const WorldCatalog::Sources& sources);   // troca de projeto
    void openEntry(WorldStore::Kind kind, const QString& id);
    void openPlaceArticle(const QString& placeId, const QString& nodeId);   // atalhos do Mapa, da Busca e das menções
    int year() const { return m_year; }
    void flash(const QString& msg);   // aviso rápido no canto de cima

signals:
    void openCharacterSheetRequested(const QString& drawerKey, const QString& itemId);
    void openOnMapRequested(const QString& placeId);
    // Mesa do cartógrafo: a ferramenta de pintar abre o Mapa em tela inteira já com ela
    void openMapToolRequested(const QString& placeId, const QString& tool);

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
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
    void rebuildView();
    void setView(const QString& view);
    void setYear(int year);
    void setCollapsed(bool collapsed);
    void selectKind(WorldStore::Kind kind);
    void navigate(const QString& ownerKey);
    void createNew();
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
    bool railIcons() const { return m_collapsed || m_minimapOn; }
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
    QWidget* chip(const QString& ownerKey, const QString& extra, std::function<void()> onRemove, bool secret = false,
                  const QString& label = QString(), std::function<void()> onClick = {});
    QWidget* addButton(const QString& text, WorldStore::Kind target, std::function<void(const QString&)> onPick);
    void connectSources();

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
