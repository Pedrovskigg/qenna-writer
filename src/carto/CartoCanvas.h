#pragma once

// A mesa do mapa: mostra o mundo pintado pelo núcleo, com zoom, rotação e
// inclinação, nuvens, a luz da hora, a cena por cima (estradas, sprites,
// nomes) e as ferramentas. A pintura cheia roda em segundo plano (a janela
// nunca trava); girando, aparece uma prévia em resolução menor e a nitidez
// volta quando a mão para.

#include "CartoDoc.h"
#include "CartoEdit.h"
#include "CartoPaint.h"
#include "CartoScene.h"
#include "CartoTint.h"

#include <QElapsedTimer>
#include <QHash>
#include <QStringList>
#include <QImage>
#include <QTransform>
#include <QPointer>
#include <QTimer>
#include <QWidget>

#include <atomic>
#include <unordered_map>
#include <functional>
#include <memory>
#include <optional>

class QThreadPool;

namespace carto {

enum class Tool { Pan, Area, Brush, Realm, Build, Names, Ruler, Explore };



// Explorar: o que o painel manda desenhar por cima do mapa
struct ExploreLinkView { QString id; int a = -1, b = -1; QString label; QColor color; };
struct ExploreView {
    int sel = -1, hov = -1;                  // território escolhido e o do mouse
    std::vector<int> counts;                 // documentos de cada território
    QString tag;                             // filtro por tag: as pílulas contam só os que têm ela
    std::vector<ExploreLinkView> links;      // arcos: as conexões do escolhido (ou a do lado a lado)
    bool duo = false;                        // lado a lado aberto: o arco vem cheio
    QString selArt;                          // construção batizada escolhida (um Lugar filho do território)
    std::vector<QString> arts;               // construções batizadas que viram ponto clicável ("art:<id>")
    std::vector<int> acts;                   // "Atua em": territórios por onde o grupo escolhido se espalha
    QColor actsColor;
};

// opções das ferramentas (a doca do painel mostra e muda)
struct ToolOpts {
    // territórios: seed · paint · neutral
    int realmSel = 0;
    QString realmTool = QStringLiteral("seed");
    double realmBrush = 22;
    // construir
    QString buildKind = QStringLiteral("castle");   // select castle tower lighthouse windmill temple ruins (e os de artSpecs()) bridge village fields wall road erase
    int castleSize = 1;
    QString castleStyle;                             // "" humano · norman · moat · chateau · crag · eyrie · terraced · tiered · star · slavic · motte · elven · dwarf · orc · oriental · desert · dark · ice
    QString treeMode = QStringLiteral("auto");       // pincel Floresta: auto (do clima) · broad · pine · palm · cherry · autumn · dead · mushroom · crystal
    int orchardMode = 4;                             // pincel Pomar: 4 pomar · 5 vinhedo · 6 lavanda
    QString tentMode = QStringLiteral("army");       // pincel Acampamento: army (barracas em fileira) · nomad (iurtas)
    QString wallKind;                                // muralha: "" pedra · wood paliçada
    double buildBrush = 14;
    QString roadMode = QStringLiteral("route");      // route · hand
    QString roadKind = QStringLiteral("road");       // trail · road · royal
    // nomes
    QString nameStyle = QStringLiteral("land");      // land · water
    // vista
    bool sprites = true;
    bool frame = false;     // moldura: onde a área desenhável do mapa começa e termina
    bool spinLight = false; // giro leve: girar só torce a pintura pronta (o de antes, pra computador fraco)
    // qualidade (Ajustes do mapa), separada pro terreno e pros sprites: 0 baixa · 1 média · 2 alta · 3 ultra.
    // Alta é o desenho de sempre. Nada some do mapa: só muda em quantos pixels se pinta.
    int terrainQ = 2;
    int spriteQ = 2;
    double labelScale = 1;   // tamanho dos nomes (a faixa do Criador de Mundos usa um mapa pequeno)
    double spriteSize = 1;   // tamanho das construções e dos símbolos (o minimapa do Criador usa menos; 01/12)
    // minimapa do Criador (Pe, 01/12: "a qualidade cai com o zoom longe e mata o mapa pequeno"): lodBias > 1 pinta o
    // chão mais fino do que o zoom pediria; outlineScale afina o contorno dos territórios
    double lodBias = 1;
    double outlineScale = 1;
    double minZoomFit = 0.35; // o quanto dá pra afastar, em relação ao mapa inteiro na tela (o Criador não deixa passar dele)
};

struct GlTerrain;   // CartoGl.h

class Canvas : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(QWidget* parent = nullptr);
    ~Canvas() override;

    // o mapa (de quem chama; o canvas só aponta)
    void setDoc(Doc* d, bool refit);
    Doc* doc() const { return m_doc; }
    World* world() const { return m_world; }
    void worldReplaced();             // mundo trocado inteiro (gerar, área, desfazer): repinta tudo
    void layersReplaced();            // territórios mudaram (desfazer): repinta
    void repaintBox(const std::array<int, 4>& box);   // pedaço do mundo mudou (desfazer pincelada)
    void waitIdle();                  // espera a pintura de fundo (antes de mexer no mundo)

    // vista
    double angle() const { return m_ang; }
    double pitch() const { return m_pitch; }
    double hour() const { return m_hour; }
    QString mode() const { return m_mode; }   // full · atlas · ink · terrain
    QString terrainStyle() const { return m_style; }   // rich · mira
    void setView(double ang, double pitch, bool quick);
    void presetView(double ang, double pitch) { m_ang = ang; m_pitch = std::round(std::max(20.0, std::min(90.0, pitch))); }   // antes de pôr o mapa (o setDoc ainda trava o mapa de imagem)
    // mapa de imagem: inclina só até 70° (mais deitada, a imagem plana parece um papel no chão; a 70° os castelos ainda têm fachada)
    double minPitch() const { return m_world && isImageWorld(*m_world) ? 70.0 : 20.0; }
    void setMode(const QString& mode);
    void setTerrainStyle(const QString& style);
    void setHour(double hour, bool force);
    void setShowClimate(bool on);
    bool showClimate() const { return m_showClimate; }
    void fit();
    void zoomBy(double f, QPointF at = QPointF(-1, -1));
    double zoom() const { return m_zoom; }
    double fitZoom() const { return m_fitZoom; }
    // o zoom de enquadrar medido agora (o m_fitZoom só se refaz no fit/voo: depois de mudar de tamanho ele fica velho)
    double fitZoomNow() const { if (!m_world || width() < 10) return m_fitZoom; double z, px, py; fitTarget(z, px, py); return z; }
    double sq() const;

    // ferramentas
    void setTool(Tool t);
    Tool tool() const { return m_tool; }
    void setBrush(Brush b) { m_brush = b; update(); }
    Brush brush() const { return m_brush; }
    void setBrushSize(double r) { m_brushSize = r; update(); }
    double brushSize() const { return m_brushSize; }
    void setBrushStrength(double s) { m_brushStr = s; }
    ToolOpts& opts() { return m_opts; }
    void optsChanged();               // a doca mudou uma opção
    void qualityChanged();            // a qualidade do terreno ou dos sprites mudou: pinta de novo
    QString selArt() const { return m_selArt; }
    void setSelArt(const QString& id);
    Art* selectedArt();
    std::optional<QRectF> selectedArtRect();   // a caixa do desenho do selecionado na tela
    std::function<void()> afterPaint;          // depois de cada quadro (a pílula do selecionado anda junto)
    QString selName() const { return m_selName; }
    void setSelName(const QString& ref);
    QString toolMessage() const { return m_toolMsg; }
    bool consumeNewName() { const bool v = m_newName; m_newName = false; return v; }   // nome livre acabou de nascer: a doca foca o texto
    bool cancelAction();              // Esc: larga a estrada encadeada, a ponte no meio; true se tinha algo
    // edições com desfazer (a doca e o teclado usam): foto antes, muda, foto depois
    void realmEdit(const std::function<void(Info&)>& fn);
    void userEdit(const std::function<bool(Info&)>& fn);
    void nameEdit(const std::function<bool(LabelLayer&)>& fn);
    void layersLive();                                        // mudou ao vivo (slider no meio do arrasto): só redesenha
    void commitLayers(std::shared_ptr<Doc::Layers> before);  // fim do arrasto: um passo de desfazer
    void syncMoats();                                         // o fosso dos castelos "com fosso" segue o estado deles
    Scene& scene() { return m_scene; }
    QImage exportImage(double scale, const std::function<void(QPainter&)>& extra = {}, const std::vector<QRectF>& avoid = {});
    // régua: distância e tempo de viagem
    void clearRuler() { m_ruler.clear(); m_rulerDone = false; update(); }
    bool hasRuler() const { return !m_ruler.empty(); }
    double leaguePx() const;           // quantos px da tela dá uma légua (1 légua = 6 km; 1 px do mundo = 0,6 km na escala Normal)
    SceneState sceneState() const;

    // Explorar (CartoCanvasExplore.cpp)
    void setExplore(ExploreView v) { m_explore = std::move(v); update(); }
    void setTint(Tint t);             // pintar os territórios por dado da ficha (vazio = o mapa como ele é)
    int realmAtScreen(QPointF s) const;                    // território em terra embaixo do ponto (−1 = nenhum)
    std::optional<QPointF> realmCenterOnScreen(int r) const;
    std::optional<QPointF> worldOnScreen(double x, double y) const;
    void panBy(double dx, double dy);
    // a árvore do Explorar leva o mapa até o lugar: voa até o ponto do mundo, que para em `at`
    // (zoomFit = o zoom em vezes o "caber tudo"); flyFit volta pro mapa inteiro
    void flyTo(double wx, double wy, double zoomFit, QPointF at);
    void flyFit();

    // tela ↔ mundo
    QPointF screenToPlane(QPointF s) const;
    std::array<double, 2> screenToWorld(QPointF s) const;
    QString timing() const { return m_timing; }
    bool busy() const { return m_jobs.load() > 0; }
    bool dragging() const { return m_drag != Drag::None; }

signals:
    void viewChanged();                       // ângulo, inclinação, zoom ou modo
    void hourChanged(double hour);
    void ringRequested(QPoint at);            // clique com o botão direito (sem arrastar)
    void strokeFinished(Snapshot before, Snapshot after, int riverId);
    void areaAdded(std::shared_ptr<World> before);
    void layersEdited(std::shared_ptr<Doc::Layers> before);   // território, construção ou nome mudou
    void selectionChanged();                  // artefato, nome ou território selecionado
    void statusChanged();
    void exploreHover(int realm, QString linkId, QPoint at);   // Explorar: o que está embaixo do mouse
    void exploreClicked(int realm, QString linkId);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    View currentView(double step) const;
    const RealmPaint* prepareRealms();
    void paintPreview(int step);
    void requestFull();
    void adoptBase(std::shared_ptr<Render> r);
    void presentRect(int x0, int y0, int x1, int y1);
    void refreshLight();
    void refreshClimate();
    void paintBox(const std::array<int, 4>& box, bool live);
    void startStroke(QPointF pos, bool inverse);
    void moveStroke(QPointF pos);
    void endStroke();
    void dab(double qx, double qy, double nx, double ny);
    bool infoOn() const { return m_mode != QLatin1String("terrain"); }
    void layersDone(std::shared_ptr<Doc::Layers> before, bool repaint);

    // ferramentas das camadas (CartoCanvasTools.cpp)
    bool toolPress(QMouseEvent* e);
    bool toolMove(QMouseEvent* e);
    bool toolRelease(QMouseEvent* e);
    void drawToolOverlay(QPainter& p, const SceneState& st);
    void paintMap(QPainter& p, QSize sz, bool exporting);
    void drawRuler(QPainter& p, const SceneState& st);
    void drawGroundLayer(QPainter& p, const SceneState& st, QSize sz);
    void sceneChanged() { m_scene.invalidate(); m_sceneRev++; }
    void drawExploreOutlines(QPainter& p, const SceneState& st);   // antes dos nomes
    void drawExplore(QPainter& p, const SceneState& st);
    // Pintar por dado: a máscara de cada pintura (a inteira, a de perto e a do giro) e a cor por cima
    struct TintLayer {
        std::weak_ptr<void> src;
        int infoVer = -1, rev = -1, sub = 0;
        double line = 0, zoom = 0;
        TintMask mask;
        Tint tint;
        QImage img;
    };
    Tint m_tint;
    TintLayer m_tintBase, m_tintDetail, m_tintLive;
    bool m_tintPoke = false;
    const QImage& tintLayer(TintLayer& l, const std::shared_ptr<void>& src, const Geom& g, const Aux& aux, const QRect& r, double zoom, int sub, bool moving);
    void drawTint(QPainter& p, bool exporting);
    const std::vector<float>& exploreSegs(int slot, int r);
    QString exploreLinkAt(QPointF s) const;
    void exploreMove(QPointF pos);
    void realmDown(QPointF pos, bool shift);
    void buildDown(QPointF pos);
    void namesDown(QPointF pos);
    std::optional<std::array<int, 2>> seedNear(QPointF s) const;
    Art* artNear(QPointF s);
    std::array<double, 2> artExtent(const Art& a) const;
    std::optional<Pt> snapRoad(QPointF s);
    void startRoadAt(const Pt& p);
    void buildDab(double x, double y);

    Doc* m_doc = nullptr;
    World* m_world = nullptr;
    Scene m_scene;
    ToolOpts m_opts;
    // pintura atual (pode ser a prévia, com step > 1)
    std::shared_ptr<Render> m_base;
    // Detalhe de perto: o terreno inteiro é pintado a 1 px do mundo por px, e de perto esse
    // pixel vira um bloco (o litoral em escadinha, ao lado de sprites nítidos). Chegando perto,
    // só o pedaço da tela é repintado a 2–4 px por px do mundo e vai por cima (24/11/2026).
    struct Detail { Geom g; QRect r; std::vector<uint8_t> data; Aux aux; QImage img; };
    std::shared_ptr<Detail> m_detail;
    QTimer m_detailTimer;
    int m_detailGen = 0;
    std::shared_ptr<std::atomic<bool>> m_detailCancel;
    void requestDetail();
    void presentDetail();
    void dropDetail();
    // Giro em 3D (24/11/2026): enquanto a mão gira ou inclina, o relevo é repintado de verdade numa
    // resolução que se ajusta pra caber em ~30 ms (em vez de torcer a pintura pronta); árvores, casas e
    // estradas vão direto por cima. Soltou, a pintura nítida de sempre. Desligado no "Giro leve".
    bool m_liveSpin = false, m_liveBusy = false, m_livePending = false;
    int m_liveGen = 0;
    double m_liveStep = 3, m_liveMsSum = 0; int m_liveN = 0;
    double m_liveBudget = 650000;   // px por quadro do giro (se ajusta pelo tempo medido)
    // só o pedaço da tela, como se fosse um mapa pequeno (Geom com a origem e o tamanho do pedaço, "linha de
    // origem" do aux na conta dele): o chão das árvores, dos nomes e das estradas sai igual sem mudar nada lá.
    // O quadro inteiro do giro usa a vista da hora em que o pedaço foi pedido (um quadro atrás da mão: ninguém vê)
    struct LiveTile : Detail { double ang = 0, pitch = 40, zoom = 1, panX = 0, panY = 0; };
    std::shared_ptr<LiveTile> m_liveTile;
    // o último pedaço fica na tela depois que a mão solta, até a pintura nítida chegar (sem o quadro chapado no meio)
    bool liveOn() const { return m_liveTile && !m_opts.spinLight; }
    // Giro em OpenGL (experimental, Configurações › Avançado; ver CartoGl.h): a placa desenha o terreno do
    // pedaço, e o chão dos sprites sai de uma conta rápida. Sem a placa pronta, o giro de sempre.
    std::shared_ptr<GlTerrain> m_glTerrain;
    std::shared_ptr<std::atomic<bool>> m_glCancel;
    bool m_glBusy = false;
    quint64 glKey() const;
    void ensureGlTerrain();
    bool requestLiveGl();
    std::shared_ptr<std::atomic<bool>> m_liveCancel;
    QImage m_spinLayer;   // o chão e o que fica de pé, durante o giro
    void requestLive();
    static void litImage(Detail& d, const std::vector<float>& lut);
    QImage m_present;                // o que vai pra tela (com a luz da hora)
    // minimapa (lodBias > 1): a pintura encolhida por média de área, do tamanho da tela. Encolher 3-5× direto no
    // drawImage (bilinear, sem mipmap) deixava o chão granulado e com cara de baixa qualidade (Pe, 01/12)
    QImage m_mip;
    quint64 m_presentRev = 0, m_mipRev = ~0ull;
    bool m_mipPoke = false;
    std::vector<uint8_t> m_lit;
    std::vector<float> m_lut;
    double m_litHour = kHourDefault;
    QImage m_climate;
    QImage m_clouds;
    int m_cloudPad = 0, m_cloudDs = 1;
    QString m_cloudKey;
    void startClouds();             // em segundo plano; só dependem da semente e do tamanho
    QImage m_oceanTile, m_paperTile, m_atlasTile;
    QHash<QString, QImage> m_artTiles;

    // vista
    double m_ang = 0, m_pitch = 40, m_hour = kHourDefault;
    QString m_mode = QStringLiteral("full"), m_style = QStringLiteral("rich");
    bool m_showClimate = false;
    double m_zoom = 1, m_fitZoom = 1, m_panX = 0, m_panY = 0;

    // pintura em segundo plano
    QThreadPool* m_pool = nullptr;
    QThreadPool* m_livePool = nullptr;    // a prévia do giro: fila própria, que também lê o mundo (o waitIdle espera as duas)
    std::atomic<int> m_jobs{ 0 };
    int m_gen = 0;
    QTimer m_settle;
    QString m_timing;

    // mouse
    Tool m_tool = Tool::Pan;
    Brush m_brush = Brush::Land;
    double m_brushSize = 36, m_brushStr = 0.5;
    enum class Drag { None, Pan, Turn, Area, Stroke, Tool } m_drag = Drag::None;
    QPointF m_press, m_last, m_hover;
    bool m_hasHover = false, m_moved = false;
    double m_ang0 = 0, m_pitch0 = 0, m_panX0 = 0, m_panY0 = 0;
    QRectF m_sel;
    // pincelada
    struct Stroke {
        // o mundo antes, só nos blocos de 64×64 que a pincelada tocou (copiar o mundo inteiro custava 90 MB no Super)
        struct Blk { std::vector<float> h, m, k; };
        std::unordered_map<int, Blk> saved;
        int bw = 0;
        std::optional<std::array<int, 4>> box, pending;
        double lastX = 0, lastY = 0;
        DabState st;
        Path river;                   // o rio guarda o traço (pro nome correr junto)
    };
    std::unique_ptr<Stroke> m_stroke;
    QTimer m_strokeTick;

    // estado das ferramentas das camadas
    QString m_selArt, m_selName, m_toolMsg;
    std::shared_ptr<Doc::Layers> m_editBefore;   // foto antes do arrasto em curso
    std::vector<QPointF> m_trail;                // rastro na tela (pincel de território, muralha, estrada, nome)
    Path m_trailWorld;
    Pt m_lastWorld{};
    struct SeedDrag { int r, k; double x, y; };
    std::optional<SeedDrag> m_seedDrag;
    bool m_rstroke = false, m_bstroke = false;
    struct ArtDrag { QString id; double ox, oy; bool moved; };
    std::optional<ArtDrag> m_artDrag;
    std::optional<Pt> m_bridgeStart;
    std::unique_ptr<Router> m_roadFrom;
    int m_roadFromInfoVer = -1;
    struct NameDrag { QString ref; double x0, y0; bool moved; int edit; int custom; double bx, by; Path pts; };
    std::optional<NameDrag> m_nameDrag;
    bool m_nameNew = false;
    bool m_newName = false;
    std::vector<QRectF> m_avoid;   // lugares que os nomes evitam no PNG
    // camada da cena (plantações, estradas, sprites) em azulejos de 512 px presos ao mapa: arrastar
    // só desenha o azulejo que entra; os vizinhos vêm adiantados quando sobra tempo
    static constexpr int kTile = 512;
    QHash<qint64, QImage> m_tiles;
    QTimer m_tileTimer;
    QString m_sceneKey;
    double m_cachePanX = 0, m_cachePanY = 0;
    QString groundKey(bool withUser = true) const;
    QImage renderTile(const SceneState& st, int i, int j);
    // o que os azulejos desenharam: com o resto igual, uma construção nova só refaz os azulejos em volta dela
    struct TileBasis { QString keyNoUser; int docVer = -1; double maxLift = 0; UserLayer user; std::vector<int> bRealm; std::vector<RGB> colors; };
    // pincelada que terminou: o terreno mudou só nesse retângulo (do mundo) entre essas versões
    struct TerrainDirty { int from, to; std::array<int, 4> box; };
    std::optional<TerrainDirty> m_terrainDirty;
    double maxLift() const;          // o quanto o relevo mais alto sobe na tela (px do mundo)
    std::optional<TileBasis> m_tileBasis;
    TileBasis tileBasis() const;
    QString m_roadKey;
    void prefetchTile();
    int m_sceneRev = 0;
    // Explorar
    ExploreView m_explore;
    struct XOutline { int r = -1, infoVer = -1, rev = -1; const Info* info = nullptr; std::vector<float> segs; } m_xoutline[6];   // mouse, escolhido, 4 do "Atua em"
    void fitTarget(double& z, double& px, double& py) const;
    void flyStart(double z, double px, double py, double refX, double refY);
    QTimer* m_flyTimer = nullptr;
    QElapsedTimer m_flyClock;
    double m_fly[8] = {};   // zoom e pan de antes e de depois, e o ponto (plano) que guia a viagem
    std::vector<std::pair<QRectF, QString>> m_xhits;   // rótulos das conexões (clicáveis)
    int m_xhovRealm = -1; QString m_xhovLink;
    double m_cacheAng = 0, m_cacheSq = 1, m_cacheZoom = 1;
    // interação: durante giro, inclinação e zoom a imagem que existe se transforma (nada se repinta);
    // a pintura nítida vem em segundo plano quando a mão para
    QElapsedTimer m_lastMove;
    // transição na troca de detalhe (ver paintEvent): o quadro pinta numa imagem e o de antes se desfaz por cima
    QImage m_frame, m_prevFrame, m_fadeFrom;
    bool m_fadeArm = false, m_fading = false, m_fadeNextBase = false;
    QElapsedTimer m_fadeClock;
    QTimer m_fadeTimer;
    std::array<double, 5> m_fadeView{};          // pan, zoom, giro e inclinação quando a transição começou
    QTimer m_cacheTimer;
    std::shared_ptr<std::atomic<bool>> m_cancel;   // da pintura de fundo em curso
    bool baseMatches() const;
    int lodStep() const;                           // px do mundo por px pintado, pelo zoom (de longe não precisa de tudo)
    double baseStep() const;                       // o lodStep com a qualidade do terreno
    double spriteScale() const;                    // fração da resolução da tela em que os sprites se pintam
    QTransform baseTransform() const;              // imagem pintada → tela (gira e achata se a vista mudou)
    Path m_ruler;                  // pontos da régua (mundo)
    bool m_rulerDone = false;
    double m_nameNewLen = 0;
};

} // namespace carto
