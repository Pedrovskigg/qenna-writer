#include "LampChrome.h"

#include "Theme.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCursor>
#include <cmath>
#include <QEvent>
#include <QImage>
#include <climits>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QPaintEvent>
#include <QPainterPath>
#include <QPointer>
#include <QRadialGradient>
#include <QTimer>
#include <QWidget>
#include <QHash>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

namespace LampChrome {

namespace {

enum Kind { None = 0, Panel = 1, Bare = 2, Skip = 3, Self = 4 };
const char* kKind = "lampChrome";
const char* kForced = "lampForcedSheet";
const char* kDrawer = "lampDrawer";   // painel de gaveta: ganha a lampadinha no topo
const char* kLayer = "lampLightLayer";
const char* kOwnLamp = "lampOwnSconce";   // janela solta com a arandela dela (a Referência)   // quem pinta a luz do mouse: fundo 0, barras 1, frente da folha 2

Look g_look;
bool g_suspended = false;
struct Light { bool on = false; QPoint pos; QPointer<QWidget> owner; };   // owner: a barra de cima, a única que ainda tem a luzinha
Light g_light;
int kLightR = 150;
QColor g_sheet;   // a folha apagada (setSheet)   // o raio da luz do mouse (o tema escolhe o tamanho: 150 x cursorLight)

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

// Uma arandela: haste curtinha (opcional), cápsula de metal e a fenda que acende com s.
// O brilho em volta (glow) vai por baixo da tinta; quem chama decide se pinta.
void drawFixture(QPainter& p, double x, double y, double s, bool stem, bool glow)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (glow && s > 0.02) {
        QRadialGradient gl(QPointF(x, y + 5), 70);
        gl.setColorAt(0, QColor(255, 244, 226, int(255 * 0.26)));
        gl.setColorAt(0.4, QColor(255, 244, 226, int(255 * 0.07)));
        gl.setColorAt(1, QColor(255, 244, 226, 0));
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        p.setOpacity(s);
        p.fillRect(QRectF(x - 70, y - 65, 140, 140), gl);
        p.setOpacity(1);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    if (stem) p.fillRect(QRectF(x - 1.5, y - 10, 3, 6), QColor(0x4e, 0x4c, 0x49));
    QLinearGradient c(0, y - 5, 0, y + 5);
    c.setColorAt(0, QColor(0x5f, 0x5d, 0x5a));
    c.setColorAt(0.45, QColor(0xa9, 0xa6, 0xa1));
    c.setColorAt(1, QColor(0x6a, 0x68, 0x64));
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(x - 24, y - 5, 48, 10), 5, 5);
    if (s > 0.02) {
        QRadialGradient g(QPointF(x, y + 3), 24);
        g.setColorAt(0, QColor(255, 246, 228, int(255 * 0.45 * s)));
        g.setColorAt(1, QColor(255, 246, 228, 0));
        p.fillRect(QRectF(x - 24, y - 21, 48, 48), g);
    }
    QLinearGradient slot(x - 17, 0, x + 17, 0);
    const QColor mid(qRound(185 + 70 * s), qRound(181 + 74 * s), qRound(174 + 81 * s));
    const QColor end(qRound(170 + 85 * s), qRound(166 + 80 * s), qRound(160 + 70 * s));
    slot.setColorAt(0, end);
    slot.setColorAt(0.5, mid);
    slot.setColorAt(1, end);
    p.setPen(QPen(QColor(0x5d, 0x5a, 0x56), 0.8));
    p.setBrush(slot);
    p.drawRoundedRect(QRectF(x - 17, y + 1, 34, 2.6), 1.3, 1.3);
    p.restore();
}

// A arandela da Referência, por cima de tudo o que está dentro dela (a busca, as listas).
class OwnFixture : public QWidget {
public:
    explicit OwnFixture(QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("lampOwnFixture"));
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setFocusPolicy(Qt::NoFocus);
        resize(56, 16);
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        drawFixture(p, width() / 2.0, height() / 2.0, 1, false, false);
    }
};

// Onde fica a lâmpada da janela solta: em cima da linha que separa o cabeçalho do resto
// (longe dos botões do cabeçalho e do campo de busca), no meio.
QPointF ownLampAt(QWidget* w)
{
    const QWidget* hdr = w->findChild<QWidget*>(QStringLiteral("refHeader"));
    const int y = (hdr && hdr->isVisible()) ? hdr->geometry().bottom() + 1 : 38;
    return QPointF(w->width() / 2.0, y);
}

// Canto redondo do Windows 11 na janela solta (não dá sombra nem canto de verdade sem ser translúcida).
void roundWindow(QWidget* top, bool on)
{
#ifdef Q_OS_WIN
    if (!top || !top->isWindow() || !top->testAttribute(Qt::WA_WState_Created)) return;
    const DWORD pref = on ? 2 /*DWMWCP_ROUND*/ : 0 /*DWMWCP_DEFAULT*/;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(top->winId()), 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &pref, sizeof(pref));
#else
    Q_UNUSED(top); Q_UNUSED(on);
#endif
}

void placeOwnFixture(QWidget* w)
{
    QWidget* f = w->findChild<QWidget*>(QStringLiteral("lampOwnFixture"), Qt::FindDirectChildrenOnly);
    if (!f) return;
    const bool on = g_look.ink && !g_suspended;
    f->setVisible(on);
    if (!on) return;
    const QPointF at = ownLampAt(w);
    f->move(qRound(at.x() - f->width() / 2.0), qRound(at.y() - f->height() / 2.0));
    f->raise();
}

void syncVeils();   // o véu das barras na folha escura (mais abaixo)

class Hub : public QObject {
public:
    static Hub* instance()
    {
        static Hub* h = new Hub;
        return h;
    }

    QList<QPointer<QWidget>> fullPanels;
    QList<QPointer<QWidget>> bares, surfaces, drawers;
    std::function<QRect()> editorZone;
    std::function<QRect()> textColumn;

    // Gaveta que pinta a própria folha: janela solta (Referência, Lembretes; atrás dela não tem a folha
    // do app) ou gaveta por cima da coluna do texto (Estatísticas; senão o texto aparece através dela).
    bool selfPainted(QWidget* d) const
    {
        QWidget* main = mainWindow();
        Q_UNUSED(main);
        // Toda gaveta pinta a própria folha (19/12): transparente, a luz da página passava por baixo dela,
        // e o lado pra onde a lâmpada aponta ficava com duas luzes.
        return true;
    }

    // As arandelas: onde estão (em coordenadas da janela do app) e até onde a luz delas vai.
    struct Sconce {
        double s = 0;          // 0 apagada, 1 acesa
        QPoint at;             // o centro da lâmpada
        int full = 0, zero = 0;   // a luz é inteira até "full" e acaba em "zero" (a beira da página)
        QRect box;             // o pedaço da janela que ela acende
        QImage light;          // a luz já pintada nesse pedaço (refeita quando a geometria muda)
        bool valid = false;
    };
    Sconce sc[2];              // 0 esquerda, 1 direita

    QWidget* mainWindow() const
    {
        for (const auto& w : surfaces) if (w) return w->window();
        return nullptr;
    }

    void lookChanged()
    {
        for (const auto& d : std::as_const(drawers)) if (d) setDrawerBare(d);
        if (g_look.ink) {
            m_poll.start();
            for (Sconce& a : sc) a.light = QImage();   // a folha ou a lâmpada podem ter mudado: a luz pronta refaz
            syncVeils();
        } else {
            syncVeils();
            m_poll.stop(); g_light = Light(); m_last = QPoint();
            for (Sconce& a : sc) { a.s = 0; a.valid = false; a.light = QImage(); }
        }
    }

    // Gaveta sem caixa na tinta: o fundo do QSS dela (papel, borda) não é pintado, e quem
    // aparece é a folha escura de trás com a luz da arandela. Fora da tinta volta ao que era.
    static void setDrawerBare(QWidget* w)
    {
        const char* kOrig = "lampDrawerNoBg";
        if (g_look.ink) {
            if (!w->property(kOrig).isValid()) w->setProperty(kOrig, w->testAttribute(Qt::WA_NoSystemBackground));
            w->setAttribute(Qt::WA_NoSystemBackground, true);
        } else if (w->property(kOrig).isValid()) {
            w->setAttribute(Qt::WA_NoSystemBackground, w->property(kOrig).toBool());
            w->setProperty(kOrig, QVariant());
        }
        if (w->property(kOwnLamp).toBool()) {
            placeOwnFixture(w);
            roundWindow(w->window(), g_look.ink);
            m_ownLight.remove(w);
        }
        w->update();
    }

    // A luz da arandela da janela solta, pronta no tamanho dela (refeita quando muda de tamanho).
    static inline QHash<QWidget*, QImage> m_ownLight;

    void recomputeSuspended()
    {
        bool any = false;
        for (const auto& w : std::as_const(fullPanels))
            if (w && w->isVisible() && !(g_look.ink && w->property("lampInkKeeps").toBool())) { any = true; break; }
        if (any == g_suspended) return;
        g_suspended = any;
        syncVeils();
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
        if ((t == QEvent::Resize || t == QEvent::Show || t == QEvent::LayoutRequest) && w->property(kOwnLamp).toBool()) {
            placeOwnFixture(w);
            if (t == QEvent::Show) roundWindow(w->window(), g_look.ink);
            return false;
        }
        if (t == QEvent::Move && g_look.ink && w->isWindow()) {
            // janela solta com gaveta dentro (a Referência): a luz que cai nela muda de lugar
            for (const auto& d : std::as_const(drawers)) if (d && d->window() == w) d->update();
            return false;
        }
        if (t != QEvent::Paint || !g_look.ink) return false;
        const Kind k = kindOf(w);
        if (k == Panel) {
            if (w->property(kDrawer).toBool()) {   // gaveta sem caixa (setDrawerBare)
                if (selfPainted(w)) { QPainter p(w); paintDrawerSheet(p, w); }
                return false;
            }
            QPainter p(w);
            paintPanel(p, w);
        } else if (k == Bare) {
            QPainter p(w);
            paintSconces(p, w);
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

public:
    // As arandelas: acendem com o mouse do lado delas ou com gaveta aberta ali, e apagam devagar.
    void sconces(const QPoint& pos)
    {
        QWidget* main = mainWindow();
        const QRect zg = (main && editorZone && !g_suspended) ? editorZone() : QRect();
        double target[2] = { 0, 0 };
        Sconce geo[2];
        if (main && main->isVisible() && zg.isValid()) {
            const QRect z(main->mapFromGlobal(zg.topLeft()), zg.size());
            // as barras de pé dos lados (LeftBar e RightBar): a lâmpada fica entre elas e a página
            int leftEdge = 0, rightEdge = main->width(), top = 0;
            for (const auto& b : std::as_const(bares)) {
                if (!b || !b->isVisible() || b->window() != main || b->height() < 200) continue;
                const QRect r(b->mapTo(main, QPoint(0, 0)), b->size());
                if (r.right() < z.left()) leftEdge = qMax(leftEdge, r.right() + 1);
                else if (r.left() > z.right()) rightEdge = qMin(rightEdge, r.left());
            }
            for (const auto& f : std::as_const(surfaces))
                if (f && f->isVisible() && f->window() == main && layerOf(f) == 2) top = f->mapTo(main, QPoint(0, 0)).y();
            // as gavetas abertas de cada lado: a luz vai pelo menos até a beira delas
            int dRight = -1, dLeft = INT_MAX;
            for (const auto& d : std::as_const(drawers)) {
                if (!d || !d->isVisible() || d->width() < 40 || d->property(kOwnLamp).toBool()) continue;
                const QRect r(main->mapFromGlobal(d->mapToGlobal(QPoint(0, 0))), d->size());
                if (r.center().x() < z.center().x()) { dRight = qMax(dRight, r.right()); target[0] = 1; }
                else { dLeft = qMin(dLeft, r.left()); target[1] = 1; }
            }
            const QPoint m = main->mapFromGlobal(pos);
            QWidget* under = widgetUnder(pos);
            if (under && under->window() == main && main->rect().contains(m)) {
                if (m.x() < z.left() + 60) target[0] = 1;
                if (m.x() > z.right() - 65) target[1] = 1;
            }
            const int ly = top + 8;
            // a lâmpada fica no meio de onde a gaveta daquele lado costuma abrir, sem entrar na coluna do texto
            // (a coluna, não a zona: com a haste de lado a zona alarga e empurrava a arandela pra beira; 19/12)
            QRect col;
            if (textColumn) { const QRect cg = textColumn(); if (cg.isValid()) col = QRect(main->mapFromGlobal(cg.topLeft()), cg.size()); }
            const int colL = col.isValid() ? col.left() : z.left(), colR = col.isValid() ? col.right() : z.right();
            geo[0].at = QPoint(qBound(leftEdge + 40, leftEdge + 165, qMax(leftEdge + 40, colL - 40)), ly);
            geo[0].full = z.left() + 35;
            if (dRight >= 0) geo[0].full = qMax(geo[0].full, dRight - 10);
            geo[0].zero = geo[0].full + 60;
            geo[0].box = QRect(0, ly - 6, geo[0].zero + 1, main->height() - ly + 6);
            geo[1].at = QPoint(qBound(qMin(colR + 40, rightEdge - 40), rightEdge - 217, rightEdge - 40), ly);
            geo[1].full = z.right() - 35;
            if (dLeft != INT_MAX) geo[1].full = qMin(geo[1].full, dLeft + 10);
            geo[1].zero = geo[1].full - 50;
            geo[1].box = QRect(geo[1].zero, ly - 6, main->width() - geo[1].zero, main->height() - ly + 6);
            geo[0].valid = geo[1].valid = true;
        }
        bool dirty = false;
        for (int i = 0; i < 2; ++i) {
            Sconce& a = sc[i];
            if (geo[i].valid != a.valid || geo[i].at != a.at || geo[i].full != a.full || geo[i].box != a.box) {
                const double s = a.s;
                a = geo[i];
                a.s = s;
                a.light = QImage();
                dirty = true;
            }
            const double step = 0.07;
            const double t = a.valid ? target[i] : 0;
            const double n = a.s + qBound(-step, t - a.s, step);
            if (n != a.s) { a.s = n; dirty = true; }
        }
        if (!dirty) return;
        for (const auto& w : std::as_const(surfaces)) if (w) w->update();
        for (const auto& w : std::as_const(bares)) if (w && w->isVisible()) w->update();
        for (const auto& w : std::as_const(drawers)) if (w && w->isVisible()) w->update();
    }

    // A cor que a arandela soma na folha. No creme, a da lâmpada (a folha escura de trás clareia até o
    // papel aceso). Numa folha escura (20/12) a luz não clareia o papel além dele mesmo: soma a lâmpada
    // já tingida pelo papel, pra gaveta acender até a cor da folha acesa na página, e não virar laranja.
    static QColor sconceTint()
    {
        if (!g_look.darkPaper()) return g_look.lamp;
        const QColor& l = g_look.lamp; const QColor& pp = g_look.paper;
        auto ch = [](int a, int b) { return qBound(0, qRound(a * b / 255.0 * 1.25), 255); };
        return QColor(ch(l.red(), pp.red()), ch(l.green(), pp.green()), ch(l.blue(), pp.blue()));
    }

    // A luz de uma arandela no pedaço dela: forte embaixo da lâmpada, caindo até o pé sem apagar
    // de todo, nascendo logo abaixo dela e parando na beira da página (a conta do Lab, luz.py).
    static QImage buildLight(const Sconce& a, bool left)
    {
        if (a.box.isEmpty()) return QImage();
        QImage img(a.box.size(), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter q(&img);
        q.translate(-a.box.topLeft());
        const double R = 1600;
        QRadialGradient g(QPointF(0, 0), R);
        for (int i = 0; i <= 40; ++i) {
            const double f = double(i) / 40, pos = f * f;   // mais pontos perto da lâmpada, onde a luz muda rápido
            const double v = 0.28 + 0.6 * std::exp(-std::pow(R * pos / 200.0, 1.5));
            g.setColorAt(pos, withAlpha(sconceTint(), qMin(1.0, 0.92 * 1.15 * v)));   // +15% (pedido do Pe, 19/12)
        }
        QBrush b(g);
        b.setTransform(QTransform().translate(a.at.x(), a.at.y()).scale(1, 1 / 0.55));
        q.fillRect(a.box, b);
        q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        QLinearGradient v(0, a.at.y() - 4, 0, a.at.y() + 10);
        v.setColorAt(0, QColor(0, 0, 0, 0));
        v.setColorAt(0.5, QColor(0, 0, 0, 128));
        v.setColorAt(1, QColor(0, 0, 0, 255));
        q.fillRect(a.box, v);
        QLinearGradient h(a.full, 0, a.zero, 0);
        h.setColorAt(0, QColor(0, 0, 0, 255));
        h.setColorAt(0.5, QColor(0, 0, 0, 128));
        h.setColorAt(1, QColor(0, 0, 0, 0));
        q.fillRect(a.box, h);
        q.end();
        Q_UNUSED(left);
        return img;
    }

private:
    // A luzinha anda com o mouse: repinta só em volta de onde ela estava e de onde está.
    void follow()
    {
        const QPoint pos = QCursor::pos();
        sconces(pos);
        if (pos == m_last) return;
        // Com as arandelas (19/12), a luzinha do mouse só ficou na barra de cima: é o único lugar
        // aonde a luz delas não chega, e sem ela os botões dali somem no escuro.
        QWidget* t = targetAt(pos);
        const bool top = t && kindOf(t) == Bare && t->property("lampCursorKeeps").toBool();
        const Light was = g_light;
        g_light.on = top;
        g_light.pos = pos;
        g_light.owner = top ? t : nullptr;
        touch(was);
        touch(g_light);
        m_last = pos;
    }

    // repinta, em cada pedaço que a luz atravessa, o círculo dela
    void touch(const Light& L)
    {
        if (!L.on) return;
        auto hit = [&](QWidget* w) {
            if (!w || !w->isVisible() || w != L.owner) return;
            const QPoint at = w->mapFromGlobal(L.pos);
            const QRect r = QRect(at.x() - kLightR - 2, at.y() - kLightR - 2, kLightR * 2 + 4, kLightR * 2 + 4) & w->rect();
            if (!r.isEmpty()) w->update(r);
        };
        for (const auto& w : std::as_const(bares)) hit(w);
        for (const auto& w : std::as_const(surfaces)) hit(w);
    }

    QTimer m_poll;
    QPoint m_last;
};

} // namespace

Notifier* Notifier::instance()
{
    static Notifier* n = new Notifier;
    return n;
}

const Look& look() { return g_look; }

QColor Look::darkFor(const QColor& paper)
{
    if (!paper.isValid() || paper.lightness() >= 128) return QColor(0x2b, 0x2b, 0x2d);
    return QColor(qRound(paper.red() * 0.48), qRound(paper.green() * 0.48), qRound(paper.blue() * 0.5));
}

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
    l.dark = Look::darkFor(l.paper);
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
void markDrawer(QWidget* w)
{
    if (!w) return;
    markPanel(w);
    w->setProperty(kDrawer, true);
    Hub* h = Hub::instance();
    h->drawers.append(w);
    if (g_look.ink) Hub::setDrawerBare(w);
}
void markOwnLamp(QWidget* w)
{
    if (!w) return;
    w->setProperty(kOwnLamp, true);
    new OwnFixture(w);
    markDrawer(w);
    placeOwnFixture(w);
}
namespace {
// O véu das barras numa folha escura (20/12, o Pe: "as barras não estão respondendo igual respondem
// com a página creme. Os ícones ficam muito realçados"). No creme, a tinta é escura: no escuro ela some
// na folha apagada e a luz (do mouse, das arandelas) clareia o fundo atrás dela, que aparece. Na folha
// escura a tinta é clara e brilhava sempre. O véu fica por cima de tudo na barra e segura o claro
// (Darken: cada ponto fica com o menor dos dois): no escuro, no máximo a tinta na penumbra do quarto
// (a mesma do texto da página fora da luz); onde a luz bate, a tinta inteira. O fundo, mais escuro que
// isso, passa intacto.
class InkVeil : public QWidget {
public:
    explicit InkVeil(QWidget* bar) : QWidget(bar)
    {
        setObjectName(QStringLiteral("lampInkVeil"));
        setProperty(kKind, int(Skip));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        bar->installEventFilter(this);
        sync();
    }
    static bool wanted() { return g_look.ink && g_look.darkPaper() && !g_suspended; }
    void sync()
    {
        if (!wanted()) { if (isVisible()) hide(); return; }
        setGeometry(parentWidget()->rect());
        raise();
        if (!isVisible()) show();
        update();
    }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (o == parentWidget() && isVisible()) {
            const QEvent::Type t = e->type();
            if (t == QEvent::Resize) setGeometry(parentWidget()->rect());
            else if (t == QEvent::ChildAdded || t == QEvent::Show) QTimer::singleShot(0, this, [this]() { if (isVisible()) raise(); });
        }
        return false;
    }

    void paintEvent(QPaintEvent* ev) override
    {
        if (!wanted()) return;
        const QRect r = ev->rect() & rect();
        if (r.isEmpty()) return;
        const QColor ink = g_look.inkColor;
        // a penumbra do quarto: o quanto a folha apaga longe da luz (a folha apagada sobre a folha)
        auto shade = [&](int c, int sh, int pp) { return qBound(0, qRound(c * qMin(1.0, pp > 0 && sh >= 0 ? double(sh) / pp : 0.3)), 255); };
        const QColor sh = g_sheet.isValid() ? g_sheet : QColor(qRound(g_look.paper.red() * 0.3), qRound(g_look.paper.green() * 0.3), qRound(g_look.paper.blue() * 0.3));
        const QColor dim(shade(ink.red(), sh.red(), g_look.paper.red()), shade(ink.green(), sh.green(), g_look.paper.green()),
                         shade(ink.blue(), sh.blue(), g_look.paper.blue()));
        const qreal dpr = devicePixelRatioF();
        QImage cap((QSizeF(r.size()) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        cap.setDevicePixelRatio(dpr);
        cap.fill(dim);
        {
            QPainter q(&cap);
            q.setRenderHint(QPainter::Antialiasing, true);
            q.translate(-r.topLeft());
            // a luzinha do mouse (só na barra de cima)
            QWidget* bar = parentWidget();
            if (g_light.on && g_light.owner == bar) {
                const QPoint at = mapFromGlobal(g_light.pos);
                QRadialGradient g(QPointF(at), kLightR);
                g.setColorAt(0, ink);
                g.setColorAt(0.5, withAlpha(ink, 0.55));
                g.setColorAt(1, withAlpha(ink, 0));
                q.fillRect(r, g);
            }
            // as arandelas, com a mesma forma da luz delas
            Hub* h = Hub::instance();
            QWidget* main = h->mainWindow();
            if (main && window() == main) {
                const QPoint wo = mapTo(main, QPoint(0, 0));
                for (int i = 0; i < 2; ++i) {
                    Hub::Sconce& a = h->sc[i];
                    if (!a.valid || a.s < 0.004) continue;
                    const QRect inter = r.translated(wo) & a.box;
                    if (inter.isEmpty()) continue;
                    if (a.light.isNull()) a.light = Hub::buildLight(a, i == 0);
                    if (a.light.isNull()) continue;
                    QImage piece = a.light.copy(inter.translated(-a.box.topLeft()));
                    {
                        QPainter t(&piece);
                        t.setCompositionMode(QPainter::CompositionMode_SourceIn);
                        t.fillRect(piece.rect(), ink);
                    }
                    q.setOpacity(qMin(1.0, a.s * 1.1));
                    q.drawImage(inter.topLeft() - wo, piece);
                    q.setOpacity(1);
                }
            }
        }
        QPainter p(this);
        p.setCompositionMode(QPainter::CompositionMode_Darken);
        p.drawImage(r.topLeft(), cap);
    }
};
QList<QPointer<InkVeil>> g_veils;

void syncVeils()
{
    for (const auto& v : std::as_const(g_veils)) if (v) v->sync();
}
} // namespace

void markBare(QWidget* w)
{
    if (!w) return;
    Hub* h = Hub::instance();
    w->setProperty(kKind, int(Bare));
    h->bares.append(w);
    if (!w->property("lampHasVeil").toBool()) { w->setProperty("lampHasVeil", true); g_veils.append(new InkVeil(w)); }
}
void markSelf(QWidget* w) { if (w) { Hub::instance(); w->setProperty(kKind, int(Self)); } }
void addLightSurface(QWidget* w, int layer)
{
    if (!w) return;
    Hub::instance()->surfaces.append(w);
    w->setProperty(kLayer, layer);
}
void setEditorZone(std::function<QRect()> fn) { Hub::instance()->editorZone = std::move(fn); }

namespace {
// Cada ponto de uma luz é pintado por um pedaço só (senão ela dobra e vira caixa clara):
// quem está numa camada de cima fica com a parte dele, e este pinta só o resto.
QRegion ownPart(QWidget* w, const QRect& box)
{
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
    return reg;
}
} // namespace

// A folha escura com a luz das arandelas que cai bem ali (gaveta que pinta a própria folha).
void paintDrawerSheet(QPainter& p, QWidget* w)
{
    if (w->property(kOwnLamp).toBool()) {
        // B do Lab da Referência (19/12): ficha escura com a arandela dela, presa embaixo do cabeçalho.
        // A luz é a das arandelas do app (forte embaixo, caindo até o pé), e vaza um pouco pro cabeçalho.
        const QPointF at = ownLampAt(w);
        QImage& img = Hub::m_ownLight[w];
        if (img.size() != w->size() || img.text(QStringLiteral("y")) != QString::number(at.y())) {
            img = QImage(w->size(), QImage::Format_ARGB32_Premultiplied);
            img.setText(QStringLiteral("y"), QString::number(at.y()));
            img.fill(g_look.darkPaper() && g_sheet.isValid() ? g_sheet : QColor(0x2e, 0x2d, 0x2e));
            QImage light(w->size(), QImage::Format_ARGB32_Premultiplied);
            light.fill(Qt::transparent);
            QPainter q(&light);
            const double R = 1600;
            QRadialGradient g(QPointF(0, 0), R);
            for (int i = 0; i <= 40; ++i) {
                const double f = double(i) / 40, pos = f * f;
                const double v = 0.28 + 0.6 * std::exp(-std::pow(R * pos / 200.0, 1.5));
                g.setColorAt(pos, withAlpha(Hub::sconceTint(), qMin(1.0, 0.92 * 1.2 * v)));   // +20% (pedido do Pe, 19/12)
            }
            QBrush b(g);
            b.setTransform(QTransform().translate(at.x(), at.y()).scale(1, 1 / 0.55));
            q.fillRect(light.rect(), b);
            q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            QLinearGradient v(0, 0, 0, at.y() + 10);
            v.setColorAt(0, QColor(0, 0, 0, qRound(255 * (0.7 * std::exp(-at.y() / 60.0) + 0.18))));
            v.setColorAt(qBound(0.0, (at.y() - 4) / (at.y() + 10), 1.0), QColor(0, 0, 0, qRound(255 * 0.84)));
            v.setColorAt(1, QColor(0, 0, 0, 255));
            q.fillRect(light.rect(), v);
            q.end();
            QPainter c(&img);
            c.setCompositionMode(QPainter::CompositionMode_Screen);
            c.drawImage(0, 0, light);
        }
        p.drawImage(0, 0, img);
        drawFixture(p, at.x(), at.y(), 0, false, true);   // só o brilho em volta; a cápsula vem por cima (OwnFixture)
        p.save();
        p.setPen(QPen(QColor(255, 255, 255, 14), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(w->rect()).adjusted(0.5, 0.5, -0.5, -0.5));
        p.restore();
        return;
    }
    p.save();
    p.fillRect(w->rect(), g_sheet.isValid() ? g_sheet : QColor(0x34, 0x33, 0x34));   // a folha longe da lâmpada da página
    Hub* h = Hub::instance();
    QWidget* main = h->mainWindow();
    if (main && !g_suspended && w->window() != main) {
        // Janela solta (Referência, Lembretes): pode estar em qualquer lugar, até fora do app. Ganha a luz
        // da arandela do lado dela como se estivesse logo embaixo dela, senão o que está escrito some no escuro.
        const QPoint wo = main->mapFromGlobal(w->mapToGlobal(QPoint(0, 0)));
        const QRect zg = h->editorZone ? h->editorZone() : QRect();
        const int mid = zg.isValid() ? main->mapFromGlobal(zg.center()).x() : main->width() / 2;
        Hub::Sconce& a = h->sc[wo.x() + w->width() / 2 < mid ? 0 : 1];
        if (a.valid && a.s >= 0.004) {
            if (a.light.isNull()) a.light = Hub::buildLight(a, &a == &h->sc[0]);
            if (!a.light.isNull()) {
                const QRect b = a.box;
                const int sx = qMax(b.left(), qMin(wo.x(), b.right() + 1 - w->width()));
                const int sy = qMax(a.at.y() + 12, qMin(wo.y(), b.bottom() + 1 - w->height()));
                const QRect src = QRect(QPoint(sx, sy), w->size()) & b;
                p.setCompositionMode(QPainter::CompositionMode_Screen);
                p.setOpacity(a.s);
                p.drawImage(src.topLeft() - QPoint(sx, sy), a.light, src.translated(-b.topLeft()));
            }
        }
    } else if (main && !g_suspended) {
        const QPoint wo = main->mapFromGlobal(w->mapToGlobal(QPoint(0, 0)));
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        for (int i = 0; i < 2; ++i) {
            Hub::Sconce& a = h->sc[i];
            if (!a.valid || a.s < 0.004) continue;
            const QRect inter = QRect(wo, w->size()) & a.box;
            if (inter.isEmpty()) continue;
            if (a.light.isNull()) a.light = Hub::buildLight(a, i == 0);
            if (a.light.isNull()) continue;
            p.setOpacity(a.s);
            p.drawImage(inter.topLeft() - wo, a.light, QRect(inter.topLeft() - a.box.topLeft(), inter.size()));
        }
    }
    p.restore();
}

void setSheet(const QColor& c)
{
    if (c == g_sheet) return;
    g_sheet = c;
    Hub::m_ownLight.clear();   // a ficha da Referência numa folha escura tem a folha de fundo (20/12)
    for (const auto& v : std::as_const(g_veils)) if (v && v->isVisible()) v->update();   // a penumbra da tinta segue a Sombra
    for (const auto& d : std::as_const(Hub::instance()->drawers)) if (d) d->update();
}

void setTextColumn(std::function<QRect()> fn) { Hub::instance()->textColumn = std::move(fn); }

void paintSconces(QPainter& p, QWidget* w)
{
    if (!g_look.ink || g_suspended) return;
    Hub* h = Hub::instance();
    QWidget* main = h->mainWindow();
    if (!main || w->window() != main) return;
    const QPoint wo = w->mapTo(main, QPoint(0, 0));
    for (int i = 0; i < 2; ++i) {
        Hub::Sconce& a = h->sc[i];
        if (!a.valid || a.s < 0.004) continue;
        const QRect inter = QRect(wo, w->size()) & a.box;
        if (inter.isEmpty()) continue;
        const QRegion reg = ownPart(w, inter.translated(-wo));
        if (reg.isEmpty()) continue;
        if (a.light.isNull()) a.light = Hub::buildLight(a, i == 0);
        if (a.light.isNull()) continue;
        p.save();
        p.setClipRegion(reg, Qt::IntersectClip);
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        p.setOpacity(a.s);
        p.drawImage(inter.topLeft() - wo, a.light, QRect(inter.topLeft() - a.box.topLeft(), inter.size()));
        p.restore();
    }
}

// As duas arandelas: uma haste curtinha descendo da barra de cima e a cápsula de metal com a fenda,
// discretas (o Pe pediu menos chamativas no Lab); a fenda e um brilho pequeno acendem com a luz.
void paintSconceFixtures(QPainter& p, QWidget* w)
{
    if (!g_look.ink || g_suspended) return;
    Hub* h = Hub::instance();
    QWidget* main = h->mainWindow();
    if (!main || w->window() != main) return;
    const QPoint wo = w->mapTo(main, QPoint(0, 0));
    for (const Hub::Sconce& a : h->sc)
        if (a.valid) drawFixture(p, a.at.x() - wo.x(), a.at.y() - wo.y(), qBound(0.0, a.s, 1.0), true, true);
}

void paintCursorLight(QPainter& p, QWidget* w)
{
    if (!g_look.ink || !g_light.on || w != g_light.owner) return;
    const QPoint at = w->mapFromGlobal(g_light.pos);
    const QRect box = QRect(at.x() - kLightR, at.y() - kLightR, kLightR * 2, kLightR * 2) & w->rect();
    if (box.isEmpty()) return;
    const QRegion reg = ownPart(w, box);
    if (reg.isEmpty()) return;
    QRadialGradient g(QPointF(at), kLightR);
    const QColor tint = Hub::sconceTint();   // na folha escura, a lâmpada no papel (20/12)
    g.setColorAt(0, withAlpha(tint, 0.78));
    g.setColorAt(0.5, withAlpha(tint, 0.30));
    g.setColorAt(1, withAlpha(tint, 0));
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
    p.restore();
}

} // namespace LampChrome
