#pragma once

// Janela do Mapa (o gerador de mundos do Map Lab dentro do Qenna). Abre pelo
// botão Mapa da LeftBar, como a Lousa. A interface mora em cima do mapa:
// título no canto, pílula de cima, o Astrolábio e o anel de ferramentas
// (botão direito no mapa ou a pílula da ferramenta).

#include "CartoCanvas.h"
#include "CartoNewMap.h"
#include "CartoStore.h"

#include <QHash>
#include <QPointer>
#include <QWidget>

#include <deque>
#include <functional>
#include <memory>

class QButtonGroup;
class QThreadPool;
class QHBoxLayout;
class QVBoxLayout;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QSlider;
class QSpinBox;
class QToolButton;
class OnboardingTour;

namespace galaxy { class Panel; class NewGalaxy; }

namespace real { class Panel; class NewRealMap; }

namespace carto {

class Astrolabe;
class ArtPicker;
class BuildBar;
class Cartela;
class Explorer;
class Ring;
class Rose;
struct ProjectLink;

QString buildKindName(const QString& kind);   // "Castelo", "Vila", "Estrada"...

class Panel : public QWidget {
    Q_OBJECT
public:
    static QString chromeQss();   // o visual das peças flutuantes (o Navegador do Criador de Mundos usa também)
    explicit Panel(QWidget* parent = nullptr);
    ~Panel() override;
    void setProjectRoot(const QString& root);
    bool revealPlace(const QString& placeId);   // Criador de Mundos 3.0: abre o Explorar no território
    void useTool(const QString& id);            // Mesa do cartógrafo do Criador: abre já com a ferramenta (brush, realm, build, names...)
    void setProjectLink(const ProjectLink& link);   // Explorar: o projeto (gavetas, grupos, Criador de Mundos)
    void newMapWindow();   // a janela Novo mapa (o Criador de Mundos pede)
    void openNewReal();    // a janela Novo mapa › Mundo real
    void flushPending();                            // grava já o que estava esperando (o programa vai fechar)
    // Dicas do Mapa (08/12/2026, Tutorial Lab 4): balões na primeira vez que o
    // editor abre com um mundo. A MainWindow diz se elas ainda estão devendo.
    std::function<bool()> tipsDue;
    void startTips();
    bool tipsRunning() const;

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    void closeRequested();
    void tipsFinished(bool completed);

protected:
    void resizeEvent(QResizeEvent*) override;
    void showEvent(QShowEvent*) override;
    void changeEvent(QEvent* e) override;
    void hideEvent(QHideEvent*) override;
    void closeEvent(QCloseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    struct Undo {
        enum Kind { Patch, Full, Layers } kind = Patch;
        std::shared_ptr<World> world;                     // Full: o mundo inteiro (gerar, área)
        std::shared_ptr<Doc::Layers> layers;              // Full (gerar): as camadas do mapa antigo
        Snapshot before, after;                           // Patch: o pedaço da pincelada
        int riverId = 0;                                  // Patch: o rio que a pincelada criou
        River river;
        std::shared_ptr<Doc::Layers> lBefore, lAfter;     // Layers: territórios, construções e nomes
    };

    void buildUi();
    // dicas (CartoTips.cpp)
    void maybeStartTips();
    bool tipsEscHasJob() const;
    QRect tipRect(const QList<QWidget*>& ws) const;
    QPointer<OnboardingTour> m_tips;
    void buildBrushCard();
    // docas das camadas (CartoPanelDocks.cpp)
    void buildRealmCard();
    void buildNamesCard();
    void syncRealmCard();
    QString buildHint();     // a dica do Construir pro item escolhido
    void syncNamesCard();
    // Cartela, modo Cartela, exportar (CartoPanelUi.cpp)
    void buildCartelaUi();
    void buildExportCard();
    void applyUiMode();
    void syncCartela();
    void exportPng();
    // Escala real da imagem: o "1×" é o que a tela mostra, então multiplica
    // pela densidade dela (Retina = 2, Windows a 125% = 1,25). Teto de 7680 px
    // no lado maior pra imagem não estourar a memória.
    double exportScale() const;
    void cartelaPicked(int i);
    QString regionName();
    void flash(const QString& msg);
    QFrame* newCard(QLabel** title, const QString& text);
    QToolButton* newChoice(QWidget* parent, const QString& icon, const QString& text, const QString& tip);
    QHBoxLayout* newSeg(QWidget* parent, const QStringList& values, const QStringList& labels, const QStringList& tips, QHash<QString, QToolButton*>& out,
                        const std::function<void(const QString&)>& onPick);
    void buildSettings();
    void applyTheme();
    void positionOverlays();
    void placeDock();
    void syncUi();
    bool escapeOne();   // Esc fecha uma coisa por vez, da mais de cima pra de baixo

    // mapas
    void ensureMap();
    void followActive();   // o Criador de Mundos criou ou trocou de mapa: este acompanha
    void openMap(const QString& id);
    void newMap(World w, const QString& name, bool bare);
    void newBlankMap();
    void toolForNewWorld();
    void openNewMap(NewMap::Mode mode);
    void applyNewMap(const NewMapChoice& c, bool replace);
    QString fullLockedWhy() const;
    void showMapMenu();
    // a galáxia é mais um mapa da lista: abre por cima de tudo (o Galaxy Maps)
    void buildGalaxyHost();
    void fillMapList(QMenu& menu);
    bool isGalaxyMap(const QString& id) const;
    void openGalaxy(const QString& id);
    void leaveGalaxy();
    void dropEarth();
    void openNewGalaxy(bool regen);
    // o Mundo real (14/12/2026): a Terra de verdade, o terceiro tipo da lista (CartoPanelReal.cpp)
    void buildRealHost();
    bool isRealMap(const QString& id) const;
    void openReal(const QString& id);
    void leaveReal();
    void scheduleSave();
    void saveNow();
    QString autoTitle() const;

    // ferramentas e vista
    void pickTool(const QString& id, QPoint ringCenter);
    void setTool(const QString& id);
    void setBrush(Brush b);
    void setMode(const QString& mode);
    void setClimate(bool on);
    void setPlaying(bool on);
    void openRingAt(QPoint at);
    QString toolLabel() const;
    void ensureView(const QString& v);
    void rotateSelected(double d);
    void deleteSelected();
    void pushUndo(Undo u);
    void restore(bool undoing);

    Store m_store;
    QString m_mapId;
    Doc m_doc;
    bool m_hasWorld = false;
    MapViewState m_view;
    std::deque<Undo> m_undo, m_redo;

    Canvas* m_canvas = nullptr;
    Explorer* m_explore = nullptr;
    Astrolabe* m_astro = nullptr;
    ArtPicker* m_artPick = nullptr;
    Ring* m_ring = nullptr;
    QFrame* m_titlePill = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_sub = nullptr;
    QLineEdit* m_titleEdit = nullptr;
    QToolButton* m_mapsBtn = nullptr;
    QToolButton* m_genBtn = nullptr;
    QToolButton* m_fitBtn = nullptr;
    QToolButton* m_setBtn = nullptr;
    QFrame* m_hourPill = nullptr;
    QToolButton* m_playBtn = nullptr;
    QLabel* m_hourLabel = nullptr;
    QFrame* m_toolPill = nullptr;
    QToolButton* m_toolBtn = nullptr;
    QLabel* m_hint = nullptr;
    // doca das opções da ferramenta
    QFrame* m_dock = nullptr;
    QFrame* m_brushCard = nullptr;
    QLabel* m_brushTitle = nullptr;
    QHash<int, QToolButton*> m_brushBtns;
    QSlider* m_sizeSlider = nullptr;
    QLabel* m_sizeValue = nullptr;
    QSlider* m_strSlider = nullptr;
    QLabel* m_strValue = nullptr;
    QFrame* m_legend = nullptr;
    // interface: Astrolábio (padrão) ou Cartela
    QString m_ui = QStringLiteral("astro");
    bool m_cartelaOn = true;
    Cartela* m_cartela = nullptr;
    Rose* m_rose = nullptr;
    QFrame* m_cbar = nullptr;
    QFrame* m_cbarSep = nullptr;
    QHash<QString, QToolButton*> m_cbarBtns;
    QFrame* m_cview = nullptr;
    QSlider* m_cPitch = nullptr;
    QSlider* m_cHour = nullptr;
    QLabel* m_cPitchV = nullptr;
    QLabel* m_cHourV = nullptr;
    QToolButton* m_cPlay = nullptr;
    QWidget* m_viewSeg = nullptr;
    QHash<QString, QToolButton*> m_viewBtns;
    QToolButton* m_rulerBtn = nullptr;
    QToolButton* m_exportBtn = nullptr;
    QToolButton* m_helpBtn = nullptr;
    std::function<void(const QString&)> m_openHelp;
    QHash<QString, QToolButton*> m_uiBtns;
    QHash<QString, QToolButton*> m_terrainQBtns, m_spriteQBtns;   // qualidade: "0" baixa … "3" ultra
    QToolButton* m_cartelaChk = nullptr;
    QToolButton* m_spritesChk = nullptr;
    QToolButton* m_frameChk = nullptr;
    QToolButton* m_spinLightChk = nullptr;
    // exportar
    QFrame* m_export = nullptr;
    QHash<QString, QToolButton*> m_expScaleBtns;
    QToolButton* m_expCartela = nullptr;
    QLabel* m_expSize = nullptr;
    double m_expScale = 2;
    bool m_expWithCartela = true;
    bool m_dockFromCartela = false;
    QString m_flash;
    QTimer* m_flashTimer = nullptr;
    // territórios
    QFrame* m_realmCard = nullptr;
    QLabel* m_realmTitle = nullptr;
    QVBoxLayout* m_realmList = nullptr;
    QHash<QString, QToolButton*> m_realmToolBtns;
    QSlider* m_reachSlider = nullptr;
    QLabel* m_reachValue = nullptr;
    QWidget* m_realmSizeRow = nullptr;
    QSlider* m_realmSize = nullptr;
    QLabel* m_realmSizeValue = nullptr;
    QLabel* m_realmHint = nullptr;
    int m_realmListSig = -1;
    // construir: o catálogo de baixo (CartoBuild.cpp)
    BuildBar* m_build = nullptr;
    // nomes
    QFrame* m_namesCard = nullptr;
    QLabel* m_namesTitle = nullptr;
    QToolButton* m_namesAuto = nullptr;
    QHash<QString, QToolButton*> m_densBtns, m_nstyleBtns;
    QFrame* m_nameBox = nullptr;
    QLabel* m_nameKind = nullptr;
    QLineEdit* m_nameEdit = nullptr;
    QSlider* m_nameSize = nullptr;
    QLabel* m_nameSizeValue = nullptr;
    QToolButton* m_nameReset = nullptr;
    QToolButton* m_nameDel = nullptr;
    QLabel* m_namesHint = nullptr;
    std::shared_ptr<Doc::Layers> m_nameSizeBefore;
    QPoint m_dockAt;
    bool m_dockFromRing = false, m_dockUser = false;
    QPoint m_dockGrab;
    bool m_dockDragging = false;
    // novo mapa (nome, tamanho, estilo, bioma e a prévia)
    NewMap* m_newMap = nullptr;
    // ajustes
    QFrame* m_settings = nullptr;
    galaxy::Panel* m_galaxy = nullptr;
    galaxy::NewGalaxy* m_newGalaxy = nullptr;
    bool m_galaxyOpen = false;
    ::real::Panel* m_real = nullptr;
    ::real::NewRealMap* m_newReal = nullptr;
    bool m_realOpen = false;
    bool m_firstRun = false;      // o mapa em branco de fundo da janela de Novo mapa (o projeto ainda não tinha mapa)

    QString m_tool = QStringLiteral("pan");
    Brush m_brush = Brush::Land;
    QHash<int, double> m_brushSizes;   // tamanho por pincel (o rio é fino)
    double m_strength = 0.5;
    QTimer* m_saveTimer = nullptr;
    QThreadPool* m_savePool = nullptr;    // gravações em segundo plano, uma de cada vez e em ordem
    void flushSaves();
    QTimer* m_playTimer = nullptr;
    qint64 m_playLast = 0;
    QList<QPair<QToolButton*, QString>> m_icons;
};

} // namespace carto
