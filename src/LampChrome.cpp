#include "LampChrome.h"

#include "Theme.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCursor>
#include <cmath>
#include <QEvent>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRadialGradient>
#include <QTimer>
#include <QWidget>

namespace LampChrome {

namespace {

enum Kind { None = 0, Panel = 1, Bare = 2, Skip = 3, Self = 4 };
const char* kKind = "lampChrome";
const char* kForced = "lampForcedSheet";
const char* kDrawer = "lampDrawer";   // painel de gaveta: ganha a lampadinha no topo
const char* kLayer = "lampLightLayer";   // quem pinta a luz do mouse: fundo 0, barras 1, frente da folha 2

Look g_look;
bool g_suspended = false;
struct Light { bool on = false; QPoint pos; };
Light g_light;
int kLightR = 150;   // o raio da luz do mouse (o tema escolhe o tamanho: 150 x cursorLight)

int layerOf(const QWidget* w)
{
    const QVariant v = w->property(kLayer);
    return v.isValid() ? v.toInt() : 1;
}
QColor withAlpha(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }

Kind kindOf(const QWidget* w)
{
    const QVariant v = w->property(kKind);
    if (v.isValid()) return Kind(v.toInt());
    if (w->inherits("QMenu")) return Panel;
    // os popups do app (marcadores, fontes, sinônimos...) e a lista das caixas de escolha: janelas
    // soltas, sem fundo transparente (as transparentes têm sombra em volta e são marcadas uma a uma)
    if (w->isWindow() && !w->testAttribute(Qt::WA_TranslucentBackground)) {
        const Qt::WindowType wt = w->windowType();
        if (wt == Qt::Popup || wt == Qt::Tool) return Panel;
    }
    return None;
}

// O alvo da luzinha: o widget da casca em que o mouse está (o mais de dentro).
// O widget embaixo do mouse. Se o sistema não souber dizer (janela sem foco, modo sem tela),
// e a janela do app estiver ativa com o mouse dentro dela, pergunta pra própria janela.
QWidget* widgetUnder(const QPoint& global)
{
    if (QWidget* u = QApplication::widgetAt(global)) return u;
    QWidget* a = QApplication::activeWindow();
    if (!a || !a->isVisible() || !QRect(a->mapToGlobal(QPoint(0, 0)), a->size()).contains(global)) return nullptr;
    QWidget* c = a->childAt(a->mapFromGlobal(global));
    return c ? c : a;
}

QWidget* targetAt(const QPoint& global)
{
    for (QWidget* w = widgetUnder(global); w; w = w->parentWidget()) {
        const Kind k = kindOf(w);
        if (k == Panel || k == Bare || k == Self) return w;
        if (w->isWindow()) break;
    }
    return nullptr;
}

// A luzinha do mouse: some até a borda; nas barras finas ela se espreme pra caber nelas.
void paintGlow(QPainter& p, QWidget* w, bool bare)
{
    const QPoint at = w->mapFromGlobal(QCursor::pos());
    if (!w->rect().adjusted(-4, -4, 4, 4).contains(at)) return;
    double rx = kLightR, ry = kLightR;
    if (bare) {
        if (w->width() < 200) rx = qMin(rx, w->width() * 0.62);
        if (w->height() < 200) ry = qMin(ry, w->height() * 0.62);
    }
    QRadialGradient g(QPointF(0, 0), ry);
    g.setColorAt(0, withAlpha(g_look.lamp, 0.78));
    g.setColorAt(0.5, withAlpha(g_look.lamp, 0.30));
    g.setColorAt(1, withAlpha(g_look.lamp, 0));
    QBrush b(g);
    b.setTransform(QTransform().translate(at.x(), at.y()).scale(rx / ry, 1));
    p.save();
    p.setCompositionMode(QPainter::CompositionMode_Screen);
    p.fillRect(QRectF(at.x() - rx, at.y() - ry, rx * 2, ry * 2).intersected(QRectF(w->rect())), b);
    p.restore();
}

void forceTransparent(QWidget* w)
{
    if (w->property(kForced).isValid()) return;
    const QString orig = w->styleSheet();
    w->setProperty(kForced, orig);
    if (w->inherits("QMenu"))
        w->setStyleSheet(orig + QStringLiteral("\nQMenu { background: transparent; border: 1px solid rgba(255,255,255,0.04); }"));
    else if (!w->objectName().isEmpty())
        // o fundo do próprio popup sai do caminho da lâmpada (o de dentro, se tiver, fica)
        w->setStyleSheet(orig + QStringLiteral("\nQWidget#%1 { background: transparent; }").arg(w->objectName()));
    if (auto* view = w->findChild<QAbstractItemView*>()) {
        view->setProperty(kForced, view->styleSheet());
        view->setStyleSheet(view->styleSheet() + QStringLiteral("\nQAbstractItemView { background: transparent; border: 0; }"));
    }
}
void restoreSheet(QWidget* w)
{
    const QVariant v = w->property(kForced);
    if (!v.isValid()) return;
    w->setStyleSheet(v.toString());
    w->setProperty(kForced, QVariant());
    if (auto* view = w->findChild<QAbstractItemView*>()) {
        const QVariant vv = view->property(kForced);
        if (vv.isValid()) { view->setStyleSheet(vv.toString()); view->setProperty(kForced, QVariant()); }
    }
}

class Hub : public QObject {
public:
    static Hub* instance()
    {
        static Hub* h = new Hub;
        return h;
    }

    QList<QPointer<QWidget>> fullPanels;
    QList<QPointer<QWidget>> bares, surfaces;
    std::function<QRect()> editorZone;

    void lookChanged()
    {
        if (g_look.ink) m_poll.start();
        else { m_poll.stop(); m_target = nullptr; g_light = Light(); m_last = QPoint(); }
    }

    void recomputeSuspended()
    {
        bool any = false;
        for (const auto& w : std::as_const(fullPanels))
            if (w && w->isVisible() && !(g_look.ink && w->property("lampInkKeeps").toBool())) { any = true; break; }
        if (any == g_suspended) return;
        g_suspended = any;
        emit Notifier::instance()->suspendedChanged();
    }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        const QEvent::Type t = e->type();
        if (t == QEvent::Show || t == QEvent::Hide) {
            for (const auto& w : std::as_const(fullPanels)) {
                if (w != o) continue;
                // abrindo: a casca descansa antes da primeira pintura do painel (senão ele pisca em tinta);
                // fechando: espera a volta do evento, pra troca de um painel pelo outro não ligar e desligar à toa
                if (t == QEvent::Show) recomputeSuspended();
                else QTimer::singleShot(0, this, [this]() { recomputeSuspended(); });
                break;
            }
        }
        if (!o->isWidgetType()) return false;
        auto* w = static_cast<QWidget*>(o);
        if (t == QEvent::Show) {
            if (g_look.ink && kindOf(w) == Panel && w->isWindow()) forceTransparent(w);
            else if (!g_look.ink && w->property(kForced).isValid()) restoreSheet(w);
            return false;
        }
        if (t != QEvent::Paint || !g_look.ink) return false;
        const Kind k = kindOf(w);
        if (k == Panel) {
            QPainter p(w);
            paintPanel(p, w);
        } else if (k == Bare) {
            QPainter p(w);
            paintCursorLight(p, w);
        }
        return false;
    }

private:
    Hub()
    {
        qApp->installEventFilter(this);
        m_poll.setInterval(16);
        connect(&m_poll, &QTimer::timeout, this, [this]() { follow(); });
    }

    // A luzinha anda com o mouse: repinta só em volta de onde ela estava e de onde está.
    void follow()
    {
        const QPoint pos = QCursor::pos();
        if (pos == m_last) return;
        QWidget* t = targetAt(pos);
        const Kind k = t ? kindOf(t) : None;
        const bool inPanel = t && (k == Panel || k == Self);
        // a luz da página: na janela do app, fora de um painel e fora da coluna do texto
        QWidget* main = nullptr;
        for (const auto& w : std::as_const(surfaces)) if (w) { main = w->window(); break; }
        QWidget* under = widgetUnder(pos);
        const bool inMain = under && main && under->window() == main;
        const bool overText = editorZone && editorZone().contains(pos);
        const Light was = g_light;
        g_light.on = !inPanel && inMain && (k == Bare || !overText);
        g_light.pos = pos;
        touch(was);
        touch(g_light);

        auto around = [](QWidget* w, const QPoint& global) {
            const QPoint at = w->mapFromGlobal(global);
            return QRect(at.x() - kLightR - 2, at.y() - kLightR - 2, kLightR * 2 + 4, kLightR * 2 + 4);
        };
        QWidget* panel = inPanel ? t : nullptr;
        if (m_target && m_target != panel) m_target->update(around(m_target, m_last));
        if (panel) {
            QRect r = around(panel, pos);
            if (panel == m_target) r = r.united(around(panel, m_last));
            panel->update(r);
        }
        m_target = panel;
        m_last = pos;
    }

    // repinta, em cada pedaço que a luz atravessa, o círculo dela
    void touch(const Light& L)
    {
        if (!L.on) return;
        auto hit = [&](QWidget* w) {
            if (!w || !w->isVisible()) return;
            const QPoint at = w->mapFromGlobal(L.pos);
            const QRect r = QRect(at.x() - kLightR - 2, at.y() - kLightR - 2, kLightR * 2 + 4, kLightR * 2 + 4) & w->rect();
            if (!r.isEmpty()) w->update(r);
        };
        for (const auto& w : std::as_const(bares)) hit(w);
        for (const auto& w : std::as_const(surfaces)) hit(w);
    }

    QTimer m_poll;
    QPointer<QWidget> m_target;
    QPoint m_last;
};

} // namespace

Notifier* Notifier::instance()
{
    static Notifier* n = new Notifier;
    return n;
}

const Look& look() { return g_look; }

QColor Look::litAt(double x) const
{
    const double m = qMax(0.01, qMax(lamp.redF(), qMax(lamp.greenF(), lamp.blueF())));
    auto ch = [&](double d, double pp, double t) {
        return qBound(0, qRound(d + (pp - d) * (1.0 - std::exp(-x * t / m))), 255);
    };
    return QColor(ch(dark.red(), paper.red(), lamp.redF()), ch(dark.green(), paper.green(), lamp.greenF()),
                  ch(dark.blue(), paper.blue(), lamp.blueF()));
}

void setLook(const QString& look, const QColor& lamp, const QColor& paper, const QColor& inkColor, const QString& side,
             double cursorLight)
{
    Look l;
    l.ink = look == QLatin1String("tinta");
    l.glass = look == QLatin1String("vidro");
    l.lamp = lamp.isValid() ? lamp : QColor(0xff, 0xf1, 0xd9);
    l.paper = paper.isValid() ? paper : QColor(0xee, 0xe7, 0xd8);
    l.inkColor = inkColor.isValid() ? inkColor : QColor(0x2b, 0x22, 0x19);
    l.side = side;
    l.cursorLight = qBound(0.5, cursorLight > 0 ? cursorLight : 1.0, 3.0);
    kLightR = qRound(150 * l.cursorLight);
    l.dark = QColor(0x2b, 0x2b, 0x2d);
    // A folha acesa com a mesma curva da luz da página (luz.js): cada canal satura em 1 - e^(-x·cor),
    // então a lâmpada colorida clareia pro papel no miolo em vez de virar a cor pura.
    l.lit1 = l.litAt(2.3);
    l.lit2 = l.litAt(1.04);
    l.lit3 = l.litAt(0.41);
    g_look = l;
    Hub::instance()->lookChanged();
    // menus e listas que já existem e não vão ser mostrados de novo: repinta tudo
    for (QWidget* w : QApplication::topLevelWidgets()) w->update();
}

bool suspended() { return g_suspended; }

QWidget* openFullPanel()
{
    for (const auto& w : std::as_const(Hub::instance()->fullPanels))
        if (w && w->isVisible()) return w;
    return nullptr;
}

void watchFullPanel(QWidget* w)
{
    if (!w) return;
    Hub* h = Hub::instance();
    for (const auto& x : std::as_const(h->fullPanels)) if (x == w) return;
    h->fullPanels.append(w);
    h->recomputeSuspended();
}

void keepInkFor(QWidget* w)
{
    if (!w) return;
    w->setProperty("lampInkKeeps", true);
    Hub::instance()->recomputeSuspended();
}
void markPanel(QWidget* w) { if (w) { Hub::instance(); w->setProperty(kKind, int(Panel)); } }
void markDrawer(QWidget* w) { if (w) { markPanel(w); w->setProperty(kDrawer, true); } }
void markBare(QWidget* w)
{
    if (!w) return;
    Hub* h = Hub::instance();
    w->setProperty(kKind, int(Bare));
    h->bares.append(w);
}
void markSelf(QWidget* w) { if (w) { Hub::instance(); w->setProperty(kKind, int(Self)); } }
void addLightSurface(QWidget* w, int layer)
{
    if (!w) return;
    Hub::instance()->surfaces.append(w);
    w->setProperty(kLayer, layer);
}
void setEditorZone(std::function<QRect()> fn) { Hub::instance()->editorZone = std::move(fn); }

void paintCursorLight(QPainter& p, QWidget* w)
{
    if (!g_look.ink || !g_light.on) return;
    const QPoint at = w->mapFromGlobal(g_light.pos);
    const QRect box = QRect(at.x() - kLightR, at.y() - kLightR, kLightR * 2, kLightR * 2) & w->rect();
    if (box.isEmpty()) return;
    // Cada ponto da luz é pintado por um pedaço só (senão ela dobra e vira caixa clara):
    // quem está numa camada de cima fica com a parte dele, e este pinta só o resto.
    QRegion reg(box);
    const int mine = layerOf(w);
    Hub* h = Hub::instance();
    auto cut = [&](QWidget* q) {
        if (!q || q == w || !q->isVisible() || q->window() != w->window() || layerOf(q) <= mine) return;
        const QPoint o = q->mapTo(w->window(), QPoint(0, 0)) - w->mapTo(w->window(), QPoint(0, 0));
        const QRegion m = q->mask();
        reg -= (m.isEmpty() ? QRegion(q->rect()) : m).translated(o);
    };
    for (const auto& q : std::as_const(h->bares)) cut(q);
    for (const auto& q : std::as_const(h->surfaces)) cut(q);
    if (reg.isEmpty()) return;
    QRadialGradient g(QPointF(at), kLightR);
    g.setColorAt(0, withAlpha(g_look.lamp, 0.78));
    g.setColorAt(0.5, withAlpha(g_look.lamp, 0.30));
    g.setColorAt(1, withAlpha(g_look.lamp, 0));
    p.save();
    p.setClipRegion(reg, Qt::IntersectClip);
    p.setCompositionMode(QPainter::CompositionMode_Screen);
    p.fillRect(box, g);
    p.restore();
}
void markSkip(QWidget* w) { if (w) { Hub::instance(); w->setProperty(kKind, int(Skip)); } }

void paintPanel(QPainter& p, QWidget* w) { paintPanelRect(p, w, QRectF(w->rect())); }

void paintPanelRect(QPainter& p, QWidget* w, const QRectF& rIn)
{
    const Look& L = g_look;
    const QRectF r(0, 0, rIn.width(), rIn.height());   // desenha na origem do retângulo
    const double W = r.width(), H = r.height();
    if (W < 2 || H < 2) return;
    p.save();
    p.translate(rIn.topLeft());
    p.setRenderHint(QPainter::Antialiasing, true);
    // janela sem fundo transparente não tem canto redondo: pinta até a borda
    const bool roundOk = !w->isWindow() || w->testAttribute(Qt::WA_TranslucentBackground);
    const double rad = roundOk ? Theme::panelRadius() : 0;
    QPainterPath clip;
    clip.addRoundedRect(r, rad, rad);
    p.setClipPath(clip);
    p.fillRect(r, L.dark);

    const bool tiny = H < 100;
    const bool drawer = w->property(kDrawer).toBool();
    if (drawer) {
        // gavetas, Pensário e Referência: uma lampadinha discreta no topo, e a luz cai dela,
        // forte embaixo da lâmpada e apagando com a distância (a haste com presilha é só do editor)
        const double cx = W * 0.5, rx = W * 1.05;
        const double ry = qBound(170.0, H * 0.62, 560.0);
        const double cy = qMin(H * 0.42, ry * 0.72);
        const double sx = rx / ry;
        QRadialGradient g(QPointF(0, 0), ry, QPointF(0, 6 - cy));
        g.setColorAt(0, L.litAt(3.4));
        g.setColorAt(0.16, L.litAt(2.6));
        g.setColorAt(0.45, L.litAt(1.45));
        g.setColorAt(0.72, L.litAt(0.62));
        g.setColorAt(0.9, L.litAt(0.22));
        g.setColorAt(1, L.dark);
        QBrush b(g);
        b.setTransform(QTransform().translate(cx, cy).scale(sx, 1));
        p.fillRect(r, b);
        // a lampadinha: uma cápsula pequena presa na borda de cima, com a fenda acesa
        const QRectF body(cx - 16, -5, 32, 12);
        {
            QRadialGradient glow(QPointF(cx, 5), 38);
            glow.setColorAt(0, withAlpha(L.lamp, 0.42));
            glow.setColorAt(1, withAlpha(L.lamp, 0));
            p.fillRect(r, glow);
        }
        QLinearGradient bg(0, body.top(), 0, body.bottom());
        bg.setColorAt(0, QColor(0x7f, 0x7c, 0x78));
        bg.setColorAt(0.45, QColor(0xe9, 0xe6, 0xe1));
        bg.setColorAt(1, QColor(0x8e, 0x8b, 0x87));
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(body, 6, 6);
        const QRectF slot(cx - 10, 2, 20, 3.4);
        const QColor tint = QColor::fromRgbF(0.3 + 0.7 * L.lamp.redF(), 0.3 + 0.7 * L.lamp.greenF(), 0.3 + 0.7 * L.lamp.blueF());
        QLinearGradient sg(slot.left(), 0, slot.right(), 0);
        sg.setColorAt(0, tint);
        sg.setColorAt(0.5, Qt::white);
        sg.setColorAt(1, tint);
        p.setPen(QPen(QColor(0x5d, 0x5a, 0x56), 0.8));
        p.setBrush(sg);
        p.drawRoundedRect(slot, 1.7, 1.7);
    } else {
        // menus, listas de escolha e fichas: sem lâmpada nenhuma, só a folha acesa por cima,
        // mais forte no meio e sem apagar de todo nos cantos (o que está escrito ali tem que ler)
        const double cx = W * 0.5, cy = tiny ? H * 0.5 : H * 0.42;
        const double rx = W * (tiny ? 1.03 : 0.9);
        const double ry = tiny ? H * 1.4 : qBound(90.0, H * 0.62, 420.0);
        QRadialGradient g(QPointF(0, 0), ry);
        g.setColorAt(0, L.litAt(2.4));
        g.setColorAt(0.35, L.litAt(2.0));
        g.setColorAt(0.7, L.litAt(1.1));
        g.setColorAt(1, L.litAt(0.45));
        QBrush b(g);
        b.setTransform(QTransform().translate(cx, cy).scale(rx / ry, 1));
        p.fillRect(r, L.litAt(0.45));
        p.fillRect(r, b);
    }
    p.setPen(QPen(QColor(255, 255, 255, 9), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), rad, rad);
    // a luzinha do mouse, presa no recorte do painel
    p.translate(-rIn.topLeft());
    paintGlow(p, w, false);
    p.restore();
}

} // namespace LampChrome
