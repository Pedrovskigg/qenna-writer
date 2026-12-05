// A mesa do Qenna's 100 Typist como cena do AnimBackground ("typist"): assim
// ela ganha de graça o relógio, a pausa fora de foco, a qualidade e o recorte
// da folha que os temas Animados já têm. E a máquina nas prévias do painel.
#include "Typist.h"

#include "AnimBackgroundEngines.h"

#include <QHash>
#include <QPainter>

namespace Typist {

namespace {

// A cena da prévia é a janela do Qenna desenhada em 1440x758: folha de 410 a 1076.
Rig previewRig(double W, double H)
{
    const double pageW = W * (666.0 / 1440.0), pageCx = W * (743.0 / 1440.0);
    return makeRig(W, H, pageCx, pageW, H, H * 0.95, pageW * 0.07, qMax(4.0, pageW / 80));
}

class DeskLayer : public AnimBg::Layer {
public:
    void init(AnimBg::Ctx&) override {}
    void resized(AnimBg::Ctx&) override {}
    void step(double dt, AnimBg::Ctx&) override { m_t += dt; }
    void paint(QPainter& p, const AnimBg::Pal&, AnimBg::Ctx& c) override
    {
        const Rig& live = liveRig();
        // A mesa de verdade usa a câmera da máquina; a das prévias monta a própria.
        const bool isLive = c.live && live.valid && live.winH > 0;
        if (isLive) {
            p.save();
            p.scale(c.H / live.winH, c.H / live.winH);
            paintDesk(p, live, look(), m_t, false);
            p.restore();
        } else {
            paintDesk(p, previewRig(c.W, c.H), look(), m_t, true);
        }
    }

private:
    double m_t = 0;
};

} // namespace

std::unique_ptr<AnimBg::Layer> makeDeskLayer() { return std::make_unique<DeskLayer>(); }

void paintPreviewMachine(QPainter& p, const QRectF& area, const QRectF& sheet)
{
    if (area.width() < 8 || area.height() < 8) return;
    const Rig r = makeRig(area.width(), area.height(), sheet.center().x() - area.left(), sheet.width(), area.height(), area.height() * 0.95,
                          sheet.width() * 0.07, qMax(3.0, sheet.width() / 80));
    const double dpr = qMax(1.0, qAbs(p.deviceTransform().m11()));
    // Uma máquina por tamanho de prévia (a grade, a prévia grande e a ampliada).
    static QHash<QString, std::shared_ptr<Machine>> cache;
    const QString key = QStringLiteral("%1x%2|%3|%4|%5").arg(int(area.width())).arg(int(area.height())).arg(int(sheet.width())).arg(look().machine).arg(dpr, 0, 'f', 2);
    auto it = cache.find(key);
    if (it == cache.end()) {
        if (cache.size() > 6) cache.clear();
        auto m = std::make_shared<Machine>();
        m->setup(r, QColor(look().machine), dpr);
        it = cache.insert(key, m);
    }
    p.save();
    p.setClipRect(area, Qt::IntersectClip);
    p.translate(area.topLeft());
    const Machine& m = **it;
    Dyn d;
    m.paintCarriage(p, d, QRectF(sheet.translated(-area.topLeft()).left(), -1e5, sheet.width(), 1e5 + r.slotY()));
    m.paintBody(p);
    m.paintMoving(p, d);
    p.restore();
}

} // namespace Typist
