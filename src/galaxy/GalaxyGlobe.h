#pragma once

// O desenho de perto do Criador de Mundos: globos grandes, anéis, estrelas e a galáxia inclinada, tudo por software
// (porte de eng.js e draw.js do Lab "Casa da galáxia"). Cada globo só pinta o que está à vista e guarda a conta da
// geometria: enquanto só gira, o quadro custa a leitura da textura.

#include "GalaxyCore.h"

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <array>
#include <memory>

class QPainter;

namespace galaxy {

class Doc;

Frame globeFrame(const Body& b);
// Onde um ponto do corpo (latitude, longitude já com o giro) cai na câmera: x pra direita, y pra cima, z pra fora.
V3 globePoint(const Frame& fr, double pitch, double lat, double lon);
// O contrário: do ponto visto (x, y no raio 1) pra latitude e longitude (sem descontar o giro).
bool globePick(const Frame& fr, double pitch, double x, double y, double& lat, double& lon);

struct GlobeLook {
    double spin = 0.6, pitch = 0.3;
    V3 light { -0.63, 0.41, 0.66 };
    double detail = 0;   // 0 a 1: o grão fino de perto
};

class Globes : public QObject {
    Q_OBJECT
public:
    explicit Globes(QObject* parent = nullptr);

    // slot: quem é o globo na tela (cada um guarda a própria geometria).
    void sphere(QPainter& p, const QRectF& view, const QString& slot, const Body& b, double cx, double cy, double R, const GlobeLook& look, double dpr);
    void rings(QPainter& p, const Body& b, double cx, double cy, double R, double pitch, bool front);
    QImage ball(const Body& b, int px, double dpr, bool rings = true);   // ícone: o globo com o anel
    QImage starBall(const QColor& c, int px, double dpr);
    QImage model(const std::string& type, uint32_t seed, int px, double dpr);
    static void starGlow(QPainter& p, double x, double y, double r, const QColor& c);
    void clear();                       // trocou a galáxia
    void dropSlots() { m_shells.clear(); m_rings.clear(); }
    // 0 a 3 = Baixa, Média, Alta, Ultra. Quem mede o esforço é o próprio globo; a Ultra não baixa nunca parada.
    void setLevel(int level);
    int level() const { return m_level; }

    // a galáxia inclinada
    struct Cam { double x = 0, y = 0, span = 2.15, tilt = 0.95, rot = 0; };
    static bool project(const Cam& c, double W, double H, double x, double y, QPointF& out, double& k);
    bool planeSoft() const { return m_planeQ < 1; }   // a galáxia ainda vai sair inteira
    void plane(QPainter& p, const QRectF& rect, const Cam& c, Doc& d, const QString& hiRegion, double veil, double dpr, const QString& slot);

signals:
    void ready();   // chegou uma textura maior

private:
    struct Skin { std::shared_ptr<const Texture> tex; std::shared_ptr<const std::vector<uint32_t>> px; bool glows = false; };
    struct Tex { Skin best; std::shared_ptr<const Texture> small; int w = 0, pend = 0; };
    struct Shell;
    struct RingImg { std::array<double, 10> sig {}; QImage img; };
    static Skin skinOf(const Body& b, int w);
    const Skin& textureOf(const Body& b, int w);
    const Texture& iconTex(const Body& b, int w);
    double restTop() const;
    double qualityFor(Shell& S, double cx, double cy, double R, double pitch, double mpx);
    static QString texKey(const Body& b);
    void ensureDetail();
    void buildTerr(Doc& d);

    QHash<QString, Tex> m_tex;
    QHash<QString, std::shared_ptr<Shell>> m_shells;
    QHash<QString, QImage> m_icons;
    std::shared_ptr<std::vector<uint8_t>> m_detail;
    bool m_detailAsked = false;
    int m_running = 0;
    QHash<QString, RingImg> m_rings;
    QElapsedTimer m_clock;
    int m_level = 2;
    double m_quality = 1, m_rest = 1, m_spinMs = 0, m_geoMs = 0, m_upMs = 3;   // ms por milhão de pontos
    qint64 m_restAt = 0;
    QString m_planePose;
    qint64 m_planeMovedAt = -100000;
    double m_planeQ = 1, m_planeMs = 0;
    // a galáxia
    qint64 m_galKey = 0;
    std::vector<QImage> m_gal;        // a foto já revelada, em tamanhos cada vez menores
    uint32_t m_terrRev = 0xffffffffu;
    std::vector<uint8_t> m_terrV, m_terrI;
    std::vector<QColor> m_terrC;
    std::vector<QString> m_terrK;
    struct PlaneImg { QString key; QImage img; };
    QHash<QString, PlaneImg> m_planes;
};

} // namespace galaxy
