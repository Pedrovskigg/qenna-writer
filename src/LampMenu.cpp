#include "LampMenu.h"

#include "LampChrome.h"
#include "PanelMotion.h"

#include <QApplication>
#include <QCursor>
#include <QEvent>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {
constexpr double kCell = 6.0;   // a luz é calculada numa grade de 6 px e esticada (é suave de todo jeito)

QColor withAlpha(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }

// a cor do filamento: a da lâmpada, com o canal mais forte no máximo
QColor filament()
{
    const QColor l = LampChrome::look().lamp;
    const double m = qMax(0.01, qMax(l.redF(), qMax(l.greenF(), l.blueF())));
    return QColor::fromRgbF(qMin(1.0, l.redF() / m), qMin(1.0, l.greenF() / m), qMin(1.0, l.blueF() / m));
}
} // namespace

LampMenuOverlay::LampMenuOverlay(QWidget* host)
    : QWidget(host), m_host(host)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setFocusPolicy(Qt::NoFocus);
    setGeometry(host->rect());
    host->installEventFilter(this);
    m_tick.setInterval(16);
    m_tick.setTimerType(Qt::PreciseTimer);
    connect(&m_tick, &QTimer::timeout, this, [this]() { tick(); });
    m_clock.start();
    hide();
}

void LampMenuOverlay::setRodX(int x)
{
    if (x == m_rodX) return;
    m_rodX = x;
    m_placed = false;
    if (isVisible()) rest(true);
}

void LampMenuOverlay::setStops(const QList<QWidget*>& stops)
{
    m_stops.clear();
    for (QWidget* w : stops) m_stops.append(w);
}

void LampMenuOverlay::setRestTarget(std::function<QRectF()> fn) { m_rest = std::move(fn); }

double LampMenuOverlay::scale() const
{
    return qBound(0.8, qMin(width() / 1440.0, height() / 900.0), 1.5);
}

QRect LampMenuOverlay::lightBox(const QPoint& at) const
{
    const int r = qRound(150 * LampChrome::look().cursorLight) + 3;
    return QRect(at.x() - r, at.y() - r, r * 2, r * 2);
}

void LampMenuOverlay::sync()
{
    const bool on = LampChrome::ink() && m_host->isVisible();
    if (on) {
        setGeometry(m_host->rect());
        m_lightDirty = true;
        if (!isVisible()) { show(); m_placed = false; }
        raise();
        if (!m_placed) rest(true);
        if (!m_tick.isActive()) { m_lastMs = m_clock.elapsed(); m_tick.start(); }
        update();
    } else {
        m_tick.stop();
        hide();
        m_light = QImage();
        m_mouseOn = false;
    }
}

void LampMenuOverlay::rest(bool instant)
{
    QRectF r = m_rest ? m_rest() : QRectF();
    if (r.isEmpty()) r = QRectF(m_rodX + 60, height() * 0.2, width() * 0.3, height() * 0.4);
    m_target = QRectF();
    aimAt(r);
    if (instant || !m_placed) {
        m_lamp = m_aim;
        m_placed = true;
        m_lightDirty = true;
        update();
    }
}

void LampMenuOverlay::point(const QRectF& r, bool instant)
{
    aimAt(r);
    if (instant) { m_lamp = m_aim; m_placed = true; m_lightDirty = true; update(); }
}

void LampMenuOverlay::aimAt(const QRectF& r)
{
    const double s = scale();
    const QPointF c = r.center();
    Aim a;
    a.x = m_rodX + 14 * s;
    a.y = qBound(70 * s, c.y(), qMax(70 * s, height() - 70 * s));
    a.a = std::atan2(c.y() - a.y, c.x() - a.x);
    m_aim = a;
}

// O alvo do mouse: o pedaço em que ele está (ver o cabeçalho). Retângulo nulo = não mexe.
QRectF LampMenuOverlay::aimFor(QWidget* under) const
{
    if (!under || under->window() != m_host) return {};
    const auto isStop = [this](QWidget* x) {
        if (x == m_host) return true;
        for (const auto& s : m_stops) if (s == x) return true;
        return false;
    };
    if (isStop(under)) return {};
    const double big = 0.10 * double(m_host->width()) * m_host->height();
    const auto area = [](QWidget* x) { return double(x->width()) * x->height(); };
    QWidget* c = under;
    while (!c->property("lampAim").isValid()) {
        QWidget* par = c->parentWidget();
        if (!par || isStop(par) || par->property("lampAim").isValid() || area(par) > big) break;
        c = par;
    }
    const QPoint o = c->mapTo(m_host, QPoint(0, 0));
    const QVariant v = c->property("lampAim");
    if (v.isValid()) {
        const QRectF r = v.toRectF();
        return r.isEmpty() ? QRectF() : r.translated(o);
    }
    if (area(c) > big) return {};
    return QRectF(QPointF(o), QSizeF(c->size()));
}

void LampMenuOverlay::look(QWidget* under, const QPoint& at)
{
    const QRectF r = aimFor(under);
    if (!r.isNull()) { m_target = r; aimAt(r); return; }
    const double s = scale(), gap = 24 * s;
    if (!m_target.isNull() && m_target.adjusted(-gap, -gap, gap, gap).contains(at)) return;
    m_target = QRectF();
    // em cima da haste não tem lado: fica no que já estava (senão ela girava a cada pixel)
    const double lampX = m_rodX + 14 * s, near = 40 * s;
    double x = at.x();
    if (std::abs(x - lampX) < near) x = lampX + (std::cos(m_aim.a) < 0 ? -near : near);
    aimAt(QRectF(x - 0.5, at.y() - 0.5, 1, 1));
}

void LampMenuOverlay::tick()
{
    if (!isVisible() || !m_host->isVisible() || m_host->isMinimized()) return;
    const qint64 now = m_clock.elapsed();
    const double dt = qBound(0.0, (now - m_lastMs) / 16.0, 4.0);
    m_lastMs = now;

    // o mouse: só pergunta quem está embaixo dele quando ele anda, ou de vez em quando
    // (o destaque pode ter trocado embaixo dele, ou outra janela ter aberto por cima)
    const QPoint g = QCursor::pos();
    if (g != m_lastGlobal || ++m_n % 8 == 0) {
        m_lastGlobal = g;
        QWidget* under = QApplication::widgetAt(g);
        const bool in = under && under->window() == m_host;
        const QPoint at = mapFromGlobal(g);
        // o mouse entrou ou saiu do menu (saindo, a lâmpada volta a descansar)
        if (in != m_mouseOn || (in && at != m_mouse)) {
            if (!in && m_mouseOn) rest(false);
            m_mouseOn = in;
            m_mouse = at;
        }
        // pra onde a lâmpada olha
        if (in) look(under, at);
    }

    // a lâmpada anda e vira até o alvo
    double da = m_aim.a - m_lamp.a;
    while (da > M_PI) da -= 2 * M_PI;
    while (da < -M_PI) da += 2 * M_PI;
    const double dx = m_aim.x - m_lamp.x, dy = m_aim.y - m_lamp.y;
    if (std::abs(dx) + std::abs(dy) > 0.3 || std::abs(da) > 0.002) {
        const double k = PanelMotion::enabled() ? 1.0 - std::pow(1.0 - 0.14, dt) : 1.0;
        m_lamp.x += dx * k;
        m_lamp.y += dy * k;
        m_lamp.a += da * k;
        m_lightDirty = true;
        update();
    }
}

// A luz da lâmpada, a mesma conta do Lab: forte dentro do cone, apagando com a distância, e um
// respiro em volta dela (o reflexo na folha). O resultado é o quanto o papel acende (litAt / papel):
// multiplicado por cima do menu, o papel vai do escuro à cor da lâmpada e a tinta junto.
void LampMenuOverlay::buildLight()
{
    const LampChrome::Look& L = LampChrome::look();
    const double s = scale();
    const int gw = qMax(2, int(std::ceil(width() / kCell)) + 1), gh = qMax(2, int(std::ceil(height() / kCell)) + 1);
    QImage small(gw, gh, QImage::Format_RGB32);
    // a curva por canal, de 0 a 12,8 de exposição, em passos finos (com 1/40 a luz saía em anéis)
    constexpr int kLut = 4096;
    static QRgb lut[kLut];
    static QColor lutLamp, lutPaper;
    if (lutLamp != L.lamp || lutPaper != L.paper) {
        lutLamp = L.lamp;
        lutPaper = L.paper;
        for (int i = 0; i < kLut; ++i) {
            const QColor c = L.litAt(i / 320.0);
            const auto ch = [](int v, int p) { return qBound(0, qRound(255.0 * v / qMax(1, p)), 255); };
            lut[i] = qRgb(ch(c.red(), L.paper.red()), ch(c.green(), L.paper.green()), ch(c.blue(), L.paper.blue()));
        }
    }
    const double ax = std::cos(m_lamp.a), ay = std::sin(m_lamp.a);
    const double far = 300 * s, near = 150 * s;
    for (int gy = 0; gy < gh; ++gy) {
        QRgb* line = reinterpret_cast<QRgb*>(small.scanLine(gy));
        const double py = gy * kCell - m_lamp.y;
        for (int gx = 0; gx < gw; ++gx) {
            const double px = gx * kCell - m_lamp.x;
            const double d = std::hypot(px, py) + 1;
            const double cosA = qBound(-1.0, (px * ax + py * ay) / d, 1.0);
            const double ang = std::acos(cosA);
            const double cone = ang < 0.5 ? 1.0 : ang > 1.05 ? 0.0 : 1.0 - (ang - 0.5) / 0.55;
            const double q = d / near;
            const double e = 0.03 + 6.2 * cone * cone * std::exp(-d / far) + 0.55 / (1 + q * q);
            line[gx] = lut[qBound(0, qRound(e * 320), kLut - 1)];
        }
    }
    const qreal dpr = devicePixelRatioF();
    // cada ponto da grade é o canto da célula: estica a grade inteira e corta no tamanho da tela
    const QSize full(qRound((gw - 1) * kCell * dpr), qRound((gh - 1) * kCell * dpr));
    m_light = small.scaled(full + QSize(qRound(kCell * dpr), qRound(kCell * dpr)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                  .copy(qRound(kCell * dpr / 2), qRound(kCell * dpr / 2), qRound(width() * dpr), qRound(height() * dpr));
    m_light.setDevicePixelRatio(dpr);
    m_lightDirty = false;
}

void LampMenuOverlay::paintEvent(QPaintEvent*)
{
    if (!LampChrome::ink()) return;
    if (m_lightDirty || m_light.isNull() || m_light.deviceIndependentSize().toSize() != size()) buildLight();
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Multiply);
    p.drawImage(QPointF(0, 0), m_light);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double s = scale();
    const QColor fil = filament();

    // a haste, em pé de ponta a ponta
    {
        const QRectF rod(m_rodX - 2, 0, 4, height());
        QLinearGradient g(rod.left(), 0, rod.right(), 0);
        g.setColorAt(0, QColor(0x6f, 0x6c, 0x68));
        g.setColorAt(0.45, QColor(0xe7, 0xe4, 0xdf));
        g.setColorAt(1, QColor(0x8a, 0x87, 0x83));
        p.fillRect(rod, g);
    }
    // o brilho em volta da lâmpada
    {
        const QPointF c(m_lamp.x + std::cos(m_lamp.a) * 10 * s, m_lamp.y + std::sin(m_lamp.a) * 10 * s);
        const double r = 60 * s / 0.7;
        QRadialGradient g(c, r);
        g.setColorAt(0, withAlpha(fil, 0.5));
        g.setColorAt(0.7, withAlpha(fil, 0));
        p.save();
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        p.fillRect(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), g);
        p.restore();
    }
    // a lâmpada: a cápsula de metal com a fenda acesa virada pro alvo
    {
        p.save();
        p.translate(m_lamp.x, m_lamp.y);
        p.rotate(qRadiansToDegrees(m_lamp.a));
        p.scale(s, s);
        const QRectF body(-12, -43, 24, 86);
        p.setPen(Qt::NoPen);
        for (int i = 3; i >= 1; --i) {   // sombra curta embaixo
            p.setBrush(QColor(0, 0, 0, 34));
            p.drawRoundedRect(body.adjusted(-i, -i + 2, i, i + 2), 12 + i, 12 + i);
        }
        QLinearGradient bg(body.left(), 0, body.right(), 0);
        bg.setColorAt(0, QColor(0x7f, 0x7c, 0x78));
        bg.setColorAt(0.45, QColor(0xeb, 0xe8, 0xe3));
        bg.setColorAt(1, QColor(0x8e, 0x8b, 0x87));
        p.setBrush(bg);
        p.drawRoundedRect(body, 12, 12);
        const QRectF slot(3, -31, 6, 62);
        {
            QRadialGradient glow(slot.center(), 26);
            glow.setColorAt(0, withAlpha(fil, 0.55));
            glow.setColorAt(1, withAlpha(fil, 0));
            p.setBrush(glow);
            p.drawEllipse(QRectF(slot.center().x() - 14, slot.top() - 10, 28, slot.height() + 20));
        }
        QLinearGradient sg(0, slot.top(), 0, slot.bottom());
        sg.setColorAt(0, fil);
        sg.setColorAt(0.5, Qt::white);
        sg.setColorAt(1, fil);
        p.setPen(QPen(QColor(0x5d, 0x5a, 0x56), 1));
        p.setBrush(sg);
        p.drawRoundedRect(slot, 3, 3);
        p.restore();
    }
    // a luzinha do mouse saiu (19/12, pedido do Pe): com as arandelas ela deixou de existir no resto do app,
    // e aqui quem acende é a lâmpada, que vira pro item embaixo do mouse
}

bool LampMenuOverlay::eventFilter(QObject* o, QEvent* e)
{
    if (o == m_host) {
        switch (e->type()) {
        case QEvent::Resize:
            setGeometry(m_host->rect());
            m_lightDirty = true;
            if (isVisible()) rest(true);
            break;
        case QEvent::Show:
            m_placed = false;
            QTimer::singleShot(0, this, [this]() { sync(); });
            break;
        case QEvent::Hide:
            m_tick.stop();
            break;
        case QEvent::ChildAdded:
            // quem nasce depois (uma vista nova) não pode ficar por cima da luz
            if (isVisible()) QTimer::singleShot(0, this, [this]() { raise(); });
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(o, e);
}
