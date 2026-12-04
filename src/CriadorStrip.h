#pragma once

// Criador de Mundos — a faixa da galáxia (Lab "Casa da galáxia", aprovado em 03/12; porte de draw.js e app.js).
// Em cima da ficha: o sistema do que está aberto, com a estrela cortada e os mundos alinhados, o escolhido grande;
// sem sistema, a galáxia inclinada. O mesmo desenho se abre até a janela inteira (m_k 0 → 1): é o "Ver de perto".
// Ela é solta no corpo da janela: a geometria vai do lugar dela (home) até o corpo todo (full), sem refazer layout.
// No modo Map, é a aba Galáxia: a galáxia grande, de girar, inclinar e chegar perto, e o sistema em órbitas.
// O ver de perto e a aba moram em CriadorStripNear.cpp.

#include "galaxy/GalaxyGlobe.h"

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QPixmap>
#include <QWidget>

#include <algorithm>
#include <memory>
#include <vector>

class GalaxyWorld;
class QLineEdit;
class QTextDocument;
class QTimer;

class StripView : public QWidget {
    Q_OBJECT
public:
    enum class Mode { Strip, Map };
    StripView(GalaxyWorld* world, galaxy::Globes* globes, QWidget* parent, Mode mode = Mode::Strip);
    ~StripView() override;

    void setKey(const QString& key);      // o astro da ficha aberta ("" = a galáxia inteira)
    QString key() const { return m_key; }
    void setEventMark(bool on);           // a ficha é um evento: losango na galáxia
    // o que aparece escrito de perto e no cartão da aba Galáxia
    struct Head { QString name, kind, html; QPixmap icon; bool editable = false; };
    void setHead(const Head& h);
    void editName();                      // o nome pronto pra digitar

    // ---- ver de perto
    bool nearAble() const;                // tem um mundo ou uma estrela pra ver
    bool isNear() const { return m_near; }
    void setNear(bool on, bool now = false);
    void focusWorld(const QString& key);   // uma lua no lugar do planeta ("" = o planeta)
    bool goBack();                        // um passo pra trás (a lua, o sistema, o de perto)
    void zoomAtMost(double z) { m_zoom = std::min(m_zoom, z); wake(); }
    void setPage(int width, bool open);   // a página aberta por cima da direita
    void setAlways(bool on) { m_always = on; update(); }
    void setHome(const QRect& home, const QRect& full);
    void worldChanged();                  // a galáxia mudou: refaz o que estava guardado
    void setPaintable(bool on) { if (on != m_paintable) { m_paintable = on; update(); } }   // Navegador: o pincel de território à vista
    void setWaiting(bool on);   // o Navegador está chegando: só a paisagem
    void setQuiet(bool on) { m_quiet = on; }   // tem texto sendo escrito: anda mais devagar

    // ---- ferramentas do ver de perto (o painel delas é o NearTools, filho da faixa)
    QString tool() const { return m_tool; }
    void setTool(const QString& t);
    QString place() const { return m_place; }      // o que está na mão pra pôr: "" , um modelo ou "lugar"
    void setPlace(const QString& what);
    QString mainWorld() const;
    QString sysShown() const;                      // de perto num sistema em órbitas (sem mundo no meio)
    bool toolsShown() const { return m_near && m_k > .9 && !m_tool.isEmpty(); }
    void setPopulation(const QString& t) { if (t != m_pop) { m_pop = t; update(); } }
    QPixmap pixmapOf(const QString& key, int px) const;   // o ícone de um astro

signals:
    void picked(const QString& key);
    void galaxyAsked();
    void paintAsked(const QString& region);   // "" = um território novo
    void nearChanged(bool on);
    void nearReady();                     // acabou de abrir
    void pageAsked();
    void alwaysChanged(bool on);
    void renamed(const QString& name);
    void linkClicked(const QString& href);
    void fichaAsked();                    // aba Galáxia: abrir a ficha
    void toolChanged();
    void placed(const QString& what, double r, double a);       // clicou onde a coisa vai: órbita, ou latitude e longitude
    void populationTyped(const QString& text);
    void gripMoved(int height);           // altura pedida pela alça
    void gripReset();
    void gripDone();

protected:
    bool event(QEvent* e) override;
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;
    void leaveEvent(QEvent*) override;
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;

private:
    struct Hit { double x, y, r; QString key; bool back; };
    struct Ui { QRectF r; QString what; };
    struct Txt { double s = 12; int w = 600; bool serif = false; int align = 0; QColor c { 236, 233, 225 }; };   // align: -1 começa em x, 0 no meio, 1 termina em x
    struct Orb { double x = 0, R = 0, ox = 0, oy = 0, oR = 0, rr = 0, f = -1; bool front = false, ready = false; };
    struct Label { QImage img; QPointF base; double w = 0; };
    struct Drag { bool on = false; QString ui; QPointF last; double moved = 0; QString key; double a = 0; };   // key: o que se arrasta

    void tick();
    void wake();
    void text(QPainter& p, const QString& s, double x, double y, const Txt& o);
    void starsBg(QPainter& p, uint32_t seed);
    void drawStrip(QPainter& p, double t);
    void drawGal(QPainter& p, const QRectF& rect, bool coin);
    void drawWorld(QPainter& p, const QString& key, double cx, double cy, double R, double t, double fs, bool hi, const galaxy::V3& light, const galaxy::GlobeLook* aside = nullptr);
    void drawFar(QPainter& p, double opacity);
    void drawCrumbs(QPainter& p, double x, double y, double room);
    void button(QPainter& p, const QRectF& r, const QString& id, const QString& text, int icon);   // icon: strip::Glyph
    double buttonWidth(const QString& text, bool icon) const;
    QFont px(double size, int weight) const;
    QFont serifPx(double size) const;
    double sentenceHeight(double w, int lines);
    void drawNear(QPainter& p, double opacity);
    void drawDock(QPainter& p, double mid, double maxW);
    void drawHead(QPainter& p, const QRectF& box, double nameSize, int lines);
    void drawMap(QPainter& p, double t);
    void drawSys(QPainter& p, const QString& sys, double t);
    void drawCard(QPainter& p);
    bool m_waiting = false, m_paintable = false;
    void applyGeometry();
    void endName(bool keep);
    bool moving() const;
    void galTarget(double& x, double& y, double& span) const;
    void homeTarget(double& x, double& y, double& span) const;   // o enquadramento de quem está aberto
    bool galShown() const;                                       // o que se vê é a galáxia inteira
    void zoomGal(const QPointF& at, double up);
    void hit(double x, double y, double r, const QString& key, bool back = false) { m_hits.push_back({ x, y, r, key, back }); }
    QString find(const QPointF& at) const;
    QString uiAt(const QPointF& at) const;
    double sysAng(const QString& sysKey, int i, double t, const QString& key) const;
    // ferramentas
    struct ToolDef { const char* id; QString name; const char* icon; };
    std::vector<ToolDef> toolList() const;
    void checkTool();
    void drawToolbar(QPainter& p);
    void drawPlate(QPainter& p);
    void drawGhost(QPainter& p, double t);
    bool grabbable(const QString& key) const;
    void dragTo(const QPointF& at);
    void dropHeld(const QString& key, double a);
    bool orbAt(const QPointF& at, double& r, double& a) const;
    bool pinAt(const QPointF& at, double& lat, double& lon) const;
    void editPopulation();
    void qualityMenu();
    bool held(const QString& key) const { return m_drag.on && m_drag.key == key && m_drag.moved >= 5; }

    GalaxyWorld* m_world;
    galaxy::Globes* m_globes;
    Mode m_mode;
    QString m_key, m_focus;
    Head m_head;
    std::unique_ptr<QTextDocument> m_doc;
    QLineEdit* m_name = nullptr;
    QPointF m_docAt;
    double m_docH = 0;
    QString m_nameWas;
    bool m_always = false, m_pageOpen = false;
    double m_dockX = 0, m_dockMax = 0;
    QRectF m_dockBox;
    QString m_dockKey;
    QRect m_home, m_full;
    QString m_inSys;                      // aba Galáxia: dentro de um sistema
    QString m_tgtKey;
    double m_tx = 0, m_ty = 0, m_ts = 2.15;
    bool m_tgtSet = false, m_tgtOwn = false;   // own: a pessoa mexeu na câmera
    double m_tickAt = 0;
    bool m_event = false, m_quiet = false, m_alive = true;
    QTimer* m_timer = nullptr;
    QElapsedTimer m_clock;
    double m_t = 0, m_dt = 33, m_paintAt = 0;
    qint64 m_wokeAt = 0;
    double m_k = 0, m_z = 1, m_zoom = 1, m_sw = 0, m_left = 0, m_page = 0;   // m_k: 0 = faixa, 1 = de perto
    bool m_near = false;
    QString m_wid;
    galaxy::Globes::Cam m_cam;
    bool m_camSet = false;
    double m_rot = 0, m_tilt = .95;
    QHash<QString, Orb> m_orb;
    QHash<QString, double> m_spin, m_pitch;
    QHash<QString, Label> m_labels;
    struct Blur { QImage im; qint64 at = 0; double R = 0, M = 0; bool close = false; std::vector<Hit> hits; };
    QHash<QString, Blur> m_blur;          // o mundo fora de foco, refeito poucas vezes por segundo
    QHash<QString, QImage> m_soft;        // os mundos fora da história, desfocados
    QImage m_coin;
    QString m_coinKey;
    std::vector<Hit> m_hits;
    std::vector<Ui> m_ui;
    Drag m_drag;
    QString m_hoverUi;
    QString m_tool, m_place, m_pop;
    bool m_plate = false;                 // a Ficha técnica em volta do mundo
    QPointF m_mouse;
    bool m_mouseIn = false;
    struct At { bool on = false; QString key; double cx = 0, cy = 0, R = 1, k = 1, pitch = 0; } m_at;      // o mundo do meio, como foi desenhado
    struct SysAt { bool on = false; QString key; double x = 0, y = 0, Rm = 1; } m_sysAt;                   // o sistema em órbitas
    QHash<QString, QPointF> m_pins;
    QLineEdit* m_popEdit = nullptr;
    QRectF m_popBox;
};
