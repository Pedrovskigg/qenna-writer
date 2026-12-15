#pragma once

#include <QImage>
#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QPolygonF>
#include <QWidget>

#include <functional>

class MapPinsStore;
class QTimer;
class QVariantAnimation;

// Mapa-múndi do Pensário (Fase 1): desenha países, fronteiras e cidades/capitais
// do Natural Earth com QPainter, projeção equiretangular, adotando o tema.
// Zoom com a roda (no cursor) e arrastar pra mover.
#include "A11y.h"

class MapView : public QWidget, public A11yItemSource {
    Q_OBJECT
public:
    explicit MapView(QWidget* parent = nullptr);

    // Navega o mapa até uma região (bounds em lon/lat) ou um ponto (cidade).
    void flyToBounds(const QRectF& lonlat);
    void flyToPoint(double lon, double lat);

    // Modo régua: cliques marcam 2 pontos e medem distância + diferença de fuso.
    void setRulerMode(bool on);
    bool rulerMode() const { return m_ruler; }

    // Pins de referência do projeto.
    void setPinsStore(MapPinsStore* s);
    void setAddPinMode(bool on); // clique no mapa cria um pin no ponto

    // Modo de exibição: texturizado (físico, cores próprias) ou simples (tema).
    void setTextured(bool on);
    bool textured() const { return m_textured; }

    // Projeção: plano (equiretangular) ou globo 3D (ortográfica).
    void setGlobeMode(bool on);
    // onde a escolha de globo/texturizado fica guardada ("map" = Mapa-múndi do Pensário; o Mundo real tem a dele)
    void setPrefsGroup(const QString& group);
    bool globeMode() const { return m_globe; }

    // Leitor de tela e teclado (issue #4): os pins viram uma lista. Tab / Shift+Tab passa de pin em pin
    // (o mapa voa até ele), Enter abre o pin.
    int a11yCount() const override;
    QString a11yName(int i) const override;
    QString a11yDescription(int i) const override;
    QRect a11yRect(int i) const override;
    int a11yFocus() const override;
    void a11yActivate(int i) override;

    // ---- Mundo real (Criador de Mundos, 14/12/2026): o mapa como chão de um mundo da história.
    // Nada disso muda o Mapa-múndi do Pensário: sem recorte, sem camada e sem ganchos, ele é o de sempre.
    struct Pick { int country = -1, state = -1, place = -1; QPointF lonlat; bool onEarth = false; };
    Pick pickAt(const QPoint& pos) const;                  // cidade (bem em cima do ponto) > estado > país
    QPointF toScreen(double lon, double lat, bool* visible = nullptr) const;
    bool toLonLat(const QPointF& screen, QPointF* lonlat) const;
    QPolygonF screenRing(const QPolygonF& lonlatRing) const;   // anel na tela; no globo, recortado no horizonte
    double zoomRatio() const;                              // 1 = o mundo inteiro na tela
    // o recorte do mundo (um país, um estado): fora dele fica apagado, ou quase preto (hideRest)
    void setScope(const QVector<QPolygonF>& rings, bool hideRest);
    void refreshScene() { invalidateScene(); }
    // por cima do mapa a cada quadro, embaixo das cidades e dos nomes (os lugares do mundo, o desenho em curso)
    std::function<void(QPainter&)> overlay;
    // ganchos do mouse: true = quem usa o mapa tratou (o mapa não faz o dele)
    std::function<bool(const QPoint&)> clickHook;
    std::function<void(const QPoint&)> moveHook;
    std::function<bool(const QPoint&)> doubleClickHook;
    std::function<bool(const QPoint& pos, const QPoint& global)> contextHook;   // botão direito (o Mundo real: menu do lugar)
    // a etiqueta do hover: quem usa o mapa pode trocar o nome (o lugar renomeado na história)
    std::function<QString(int state, int country)> hoverLabel;
    // saber quando a vista mudou (o minimapa lembra onde estava)
    std::function<void()> viewChanged;
    std::function<void(QPainter&)> overlayTop;   // por cima dos nomes e pontos do mapa
    std::function<QVector<QRectF>()> labelReserve;   // lugares da tela onde o nome de cidade não entra
    // a cidade com o nome escrito no mapa, com o clique em cima do ponto dela; −1 = nenhuma
    int labeledCityAt(const QPoint& pos) const;
    std::function<bool(int kind, int index)> skipLabel;   // kind 0 país · 1 estado · 2 cidade: quem desenha o nome por cima (o Mundo real)
    void viewState(bool* globe, double* a, double* b, double* c) const;   // globo: lon0, lat0, zoom; plano: escala, x, y
    void setViewState(bool globe, double a, double b, double c);

signals:
    // Clique numa feição: título, subtítulo, linhas "Rótulo: valor" e o ISO do
    // país (pra bandeira; vazio = sem bandeira).
    void featureClicked(QString title, QString subtitle, QStringList details, QString flagIso);
    void pinRequestedAt(double lon, double lat); // clique no modo "fixar pin"
    void pinClicked(QString id);                 // clique num pin existente

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool focusNextPrevChild(bool next) override;

private:
    QPointF project(double lon, double lat) const; // graus -> pixels
    QPointF screenToLonLat(const QPointF& s) const; // pixels -> graus
    void fitToWidget();                              // enquadra o mundo inteiro
    void hitTest(const QPoint& pos);                 // clique -> featureClicked
    // Identifica a feição sob um ponto (cidade > estado > país) e emite a ficha.
    // `proj` mapeia lon/lat -> tela e diz se o ponto está visível (pro globo).
    void pickFeatureAt(const QPointF& lonlat, const QPoint& screenPos, double r,
                       const std::function<QPointF(double, double, bool*)>& proj);
    void emitCountryFicha(int idx);                  // monta e emite a ficha do país
    int countryAt(const QPointF& lonlat) const;      // índice do país sob o ponto
    int stateAt(const QPointF& lonlat) const;        // índice do estado sob o ponto

    // Desenho em camadas (desempenho): o mapa parado fica guardado em duas
    // imagens, a de baixo (terra, relevo, estados) e a de cima (atmosfera,
    // cidades, nomes, pins). O destaque do hover vai entre as duas e a etiqueta
    // por cima de tudo, então passar o mouse não redesenha o mapa inteiro.
    enum class Part { Bottom, Hover, Top, Tooltip };
    void paintFlat(QPainter& p, Part part);
    void paintGlobe(QPainter& p, Part part);
    void invalidateScene() { m_sceneDirty = true; update(); }
    QString sceneKey() const;      // muda quando a imagem guardada não vale mais
    QString hoverName() const;     // nome do país/estado sob o cursor ("" = nada)
    QRectF tooltipBox(const QString& name) const; // caixa da etiqueta do hover
    QRect tooltipRect() const;     // onde a etiqueta está (pra repintar só ali)
    void setHover(int state, int country, const QPoint& pos);
    QVector<QPair<int, QRectF>> m_cityHits;   // as cidades com nome na tela (refeito com a cena)
    QString m_prefs = QStringLiteral("map");
    QVector<QPolygonF> m_scope;
    bool m_scopeHide = false;
    int m_scopeVer = 0;
    void paintScope(QPainter& p) const;
    QPixmap m_layerBottom;
    QPixmap m_layerTop;
    QString m_layerKey;
    bool m_sceneDirty = true;

    // Globo (projeção ortográfica).
    double globeRadius() const;
    double globeDetailRatio() const; // equivalente ao "r" de zoom do mapa plano
    double scaleToGlobeZoom(double scale) const; // escala do plano -> zoom do globo
    void startGlobeFly(double lon, double lat, double zoom); // anima o giro até o alvo
    QPointF projectGlobe(double lon, double lat, bool* visible) const;
    QPointF invGlobe(const QPointF& screen, bool* ok) const;
    const QImage& relief() const;  // textura de relevo equiretangular (lazy)
    const QImage& oceanTex() const; // textura de profundidade do oceano (lazy)
    void buildGlobeShade();        // projeta relevo + oceano no disco (cache)
    QImage earthImage(double r) const; // a Terra pintada (EarthRender) da vista de agora; r = razão de zoom

    double m_scale = 1.0;   // pixels por grau
    double m_fitScale = 1.0; // escala que enquadra o mundo (zoom out mínimo)
    QPointF m_offset;       // translação em pixels
    bool m_fitted = false;
    bool m_dragging = false;
    QPoint m_lastMouse;
    QPoint m_pressPos;

    bool m_ruler = false;
    int m_rulerCount = 0;   // 0 = vazio, 1 = ponto A, 2 = A e B
    QPointF m_rulerA;       // lon/lat
    QPointF m_rulerB;

    MapPinsStore* m_pins = nullptr;
    QString m_kbPinId;   // pin em foco do teclado
    void paintKbRing(QPainter& p, const QString& pinId, const QPointF& s) const;
    bool m_addPin = false;
    bool m_textured = true;

    int m_hoverCountry = -1; // hover ao vivo
    int m_hoverState = -1;
    QPoint m_hoverPos;

    bool m_globe = false;
    double m_globeLon0 = -50.0; // centro de visão (graus)
    double m_globeLat0 = 12.0;
    double m_globeZoom = 1.0;   // multiplicador do raio

    // Relevo (hillshade) + oceano (profundidade) e cache das projeções no globo.
    mutable QImage m_relief;
    mutable bool m_reliefTried = false;
    mutable QImage m_oceanTex;
    mutable bool m_oceanTried = false;
    QImage m_globeShade;
    QImage m_globeOcean;
    double m_shadeLon0 = 1e9, m_shadeLat0 = 1e9, m_shadeZoom = -1.0, m_shadeSS = -1.0;
    // Globo em movimento (arrasto, roda, voo): o relevo sai em resolução menor
    // e volta à cheia quando o globo para (m_settle).
    bool m_moving = false;
    QTimer* m_settle = nullptr;
    void markMoving();
    QSize m_shadeSize;

    // Animação de "voo" do globo até um lugar (busca/navegação).
    QVariantAnimation* m_flyAnim = nullptr;
    double m_flyLonFrom = 0.0, m_flyLonDelta = 0.0;
    double m_flyLatFrom = 0.0, m_flyLatTo = 0.0;
    double m_flyZoomFrom = 0.0, m_flyZoomTo = 0.0;
};
