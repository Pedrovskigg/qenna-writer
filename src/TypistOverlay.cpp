#include "TypistOverlay.h"

#include "EditorLayout.h"
#include "SpellEditor.h"
#include "Theme.h"
#include "TypistSound.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QtMath>

#include <cmath>

namespace {
constexpr int kStrikeMs = 120;    // a haste vai e volta
constexpr int kLeverMs = 420;     // a alavanca puxada
constexpr int kClickDownMs = 110; // tecla clicada fica afundada
constexpr double kLowerSecs = 0.32;
}

TypistOverlay::TypistOverlay(QScrollArea* scroll, QWidget* column, SpellEditor* editor)
    : QWidget(scroll->parentWidget() ? scroll->parentWidget() : scroll->viewport())
    , m_scroll(scroll)
    , m_column(column)
    , m_editor(editor)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setFocusPolicy(Qt::NoFocus);
    hide();
    m_clock.start();
    m_tick.setInterval(16);
    m_tick.setTimerType(Qt::PreciseTimer);
    connect(&m_tick, &QTimer::timeout, this, &TypistOverlay::tick);
    m_idle.setSingleShot(true);
    connect(&m_idle, &QTimer::timeout, this, [this]() { setLowered(true); });

    editor->installEventFilter(this);
    editor->viewport()->installEventFilter(this);
    // Outro capítulo na folha: o cabeçalho e a altura mudam, a reserva é refeita.
    connect(editor, &QTextEdit::textChanged, this, [this]() {
        if (!m_active) return;
        QPointer<TypistOverlay> self(this);
        QTimer::singleShot(0, this, [self]() { if (self) self->refreshInset(); });
    });
    scroll->viewport()->installEventFilter(this);
    column->installEventFilter(this);

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, [this]() {
        QTimer::singleShot(0, this, &TypistOverlay::sync);
    });
    connect(Typist::Notifier::instance(), &Typist::Notifier::lookChanged, this, [this]() {
        if (!m_active) { sync(); return; }
        // Trocou quem anda: a folha volta pro lugar e o carro recomeça.
        if (m_appliedShift != 0 && !paperMode()) {
            m_shift = 0;
            m_shiftT0 = -1;
            applyShift();
        }
        sync();
        rebuildMachine();
        m_restKey.clear();
        update();
    });
}

bool TypistOverlay::shouldRun() const
{
    return !m_suspended && Typist::active() && m_editor && m_scroll && m_column && m_editor->isVisible();
}

void TypistOverlay::setSuspended(bool on)
{
    if (m_suspended == on) return;
    m_suspended = on;
    sync();
}

bool TypistOverlay::paperMode() const
{
    const QString& m = Typist::look().mode;
    return m != QLatin1String("machine") && m != QLatin1String("head") && m_editor && !m_editor->isPageMode();
}

bool TypistOverlay::headMode() const { return Typist::look().mode == QLatin1String("head"); }

// No modo "Só a cabeça" o carro e o corpo ficam parados e o deslocamento vai
// todo pra cabeça (fita, vibrador, guia), que corre na linha até a letra.
double TypistOverlay::carriageDx() const { return headMode() ? 0.0 : m_shift; }
double TypistOverlay::bodyDx() const { return (paperMode() || headMode()) ? 0.0 : m_shift; }
double TypistOverlay::headX() const { return headMode() && m_rig.K > 0 ? m_shift / m_rig.K : 0.0; }

QPoint TypistOverlay::originInWindow() const { return mapTo(window(), QPoint(0, 0)); }

QRectF TypistOverlay::sheetInWindow() const
{
    QWidget* page = m_editor && m_editor->parentWidget() ? m_editor->parentWidget() : m_column.data();
    if (!page) return QRectF();
    return QRectF(page->mapTo(window(), QPoint(0, 0)), page->size());
}

double TypistOverlay::lowerDistance() const
{
    return m_rig.valid ? (m_rig.bottom() - m_rig.slotY()) * 0.72 : 0.0;
}

void TypistOverlay::deactivate()
{
    if (!m_active) {
        hide();
        return;
    }
    m_active = false;
    m_tick.stop();
    m_idle.stop();
    m_shift = m_shiftTo = 0;
    m_shiftT0 = -1;
    if (m_appliedShift != 0 && m_column) {
        m_selfMove = true;
        m_column->move(m_column->x() - m_appliedShift, m_column->y());
        m_selfMove = false;
        m_appliedShift = 0;
        if (m_sheetMoved) m_sheetMoved();
    }
    if (m_editor) m_editor->setTypistInset(0, -1);
    m_haveLast = false;
    m_lower = m_lowerTarget = 0;
    m_down.clear();
    m_release.clear();
    Typist::setLiveRig(Typist::Rig());
    if (m_shadowBottomFn) m_shadowBottomFn(-1);
    hide();
}

void TypistOverlay::pushShadowBottom()
{
    if (!m_shadowBottomFn || !m_rig.valid) return;
    m_shadowBottomFn(int(std::lround(m_rig.slotY() + m_lower * lowerDistance())));
}

void TypistOverlay::sync()
{
    if (!shouldRun()) {
        deactivate();
        return;
    }
    QWidget* vp = m_scroll->viewport();
    // Por cima da viewport (e da barra de rolagem de fora, que mora no mesmo
    // pai); os painéis flutuantes criados depois continuam por cima da máquina.
    const QRect g(vp->mapTo(parentWidget(), QPoint(0, 0)), vp->size());
    if (geometry() != g) setGeometry(g);
    const bool wasActive = m_active;
    m_active = true;
    if (!isVisible()) show();

    QWidget* win = window();
    const QRectF sheet = sheetInWindow();
    const QPoint vpWin = vp->mapTo(win, QPoint(0, 0));
    const double restLeft = sheet.left() - m_appliedShift;
    const QFontMetricsF fm(m_editor->currentFont());
    const double cw = fm.averageCharWidth() > 0 ? fm.averageCharWidth() : fm.horizontalAdvance(QLatin1Char('n'));
    const Typist::Rig r = Typist::makeRig(win->width(), win->height(), restLeft + sheet.width() / 2, sheet.width(),
                                          vpWin.y() + vp->height(), vp->height(), EditorLayout::horizontalMargin(), cw);
    m_rig = r;
    Typist::setLiveRig(r);
    rebuildMachine();
    pushShadowBottom();
    if (!wasActive) {
        // Acabou de entrar no tema: a máquina sobe e a linha vai pro rolo.
        m_lower = m_lowerTarget = 0;
        QTimer::singleShot(0, this, [this]() { afterKey(KeyInfo{ false, false, false, true, QString() }); });
    } else {
        refreshInset();
    }
    update();
}

void TypistOverlay::rebuildMachine()
{
    if (!m_rig.valid) return;
    const double dpr = devicePixelRatioF();
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8")
                            .arg(m_rig.winW).arg(m_rig.winH).arg(m_rig.cx, 0, 'f', 1).arg(m_rig.py, 0, 'f', 1)
                            .arg(m_rig.K, 0, 'f', 5).arg(m_rig.cols).arg(Typist::look().machine).arg(dpr, 0, 'f', 2)
                        + (headMode() ? QStringLiteral("|head") : QString());
    if (key == m_machineKey) return;
    m_machineKey = key;
    m_machine.setup(m_rig, QColor(Typist::look().machine), dpr, headMode());
    m_restKey.clear();
}

// ---------------------------------------------------------------- pintura

void TypistOverlay::paintEvent(QPaintEvent*)
{
    if (!m_active || !m_machine.ready() || !m_rig.valid) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.translate(-QPointF(originInWindow()));
    const qint64 now = m_clock.elapsed();
    const QRectF sheet = sheetInWindow();
    const double low = m_lower * lowerDistance();
    const double slot = m_rig.slotY() + low;

    // 1) A folha entra na máquina: abaixo da fenda, a mesa por cima do papel.
    if (sheet.bottom() > slot) {
        p.save();
        p.setClipRect(QRectF(sheet.left(), slot, sheet.width(), sheet.bottom() - slot + 2));
        Typist::paintDesk(p, m_rig, Typist::look(), now / 1000.0, false);
        p.restore();
    }

    // O que se mexe agora.
    Typist::Dyn d;
    for (auto it = m_down.cbegin(); it != m_down.cend(); ++it) d.down.append(it.key());
    for (auto it = m_release.cbegin(); it != m_release.cend(); ++it)
        if (it.value() > now && !d.down.contains(it.key())) d.down.append(it.key());
    if (m_strikeT0 >= 0) {
        const double t = double(now - m_strikeT0) / kStrikeMs;
        if (t < 1) {
            d.bar = m_bar;
            d.barT = t < 0.45 ? t / 0.45 : 1 - (t - 0.45) / 0.55;
            d.vib = d.barT;
        }
    }
    d.spin = m_spin;
    d.headX = headX();
    if (m_leverT0 >= 0) {
        const double t = double(now - m_leverT0) / kLeverMs;
        if (t < 1) d.lever = std::sin(t * M_PI);
    }
    if (m_tagT0 >= 0) {
        const double t = (now - m_tagT0) / 1000.0;
        if (t < 2.5) d.tag = m_tagAmp * std::exp(-2.6 * t) * std::sin(t * 13);
    }

    // 2) O carro: o rolo passa por trás da folha.
    {
        p.save();
        p.translate(carriageDx(), low);
        const double top = sheet.top() - low;
        const QRectF clip(sheet.left() - carriageDx(), top, sheet.width(), qMax(0.0, m_rig.slotY() - top));
        m_machine.paintCarriage(p, d, clip);
        p.restore();
    }

    // 3) O corpo e as teclas. Parada, a máquina sai de uma foto só.
    p.save();
    p.translate(bodyDx(), low);
    const bool still = d.down.isEmpty() && d.bar < 0;
    if (still) {
        const double dpr = devicePixelRatioF();
        const QString key = m_machineKey + QStringLiteral("|") + QString::number(qRound(m_spin * 10));
        if (m_restKey != key) {
            const QRectF b = m_machine.bounds().united(m_machine.silhouette().boundingRect().adjusted(-40, -60, 40, 30)).toAlignedRect();
            QPixmap pm(qMax(1, qCeil(b.width() * dpr)), qMax(1, qCeil(b.height() * dpr)));
            pm.setDevicePixelRatio(dpr);
            pm.fill(Qt::transparent);
            QPainter q(&pm);
            q.setRenderHint(QPainter::Antialiasing, true);
            q.setRenderHint(QPainter::SmoothPixmapTransform, true);
            q.translate(-b.topLeft());
            m_machine.paintBody(q);
            Typist::Dyn rest;
            rest.spin = m_spin;
            rest.skipHead = headMode();   // a cabeça anda: vai por cima da foto
            m_machine.paintMoving(q, rest);
            q.end();
            m_restCache = pm;
            m_restOrigin = b.topLeft();
            m_restKey = key;
        }
        p.drawPixmap(m_restOrigin, m_restCache);
        if (headMode()) m_machine.paintHead(p, d);
    } else {
        m_machine.paintBody(p);
        m_machine.paintMoving(p, d);
    }
    p.restore();
}

// ---------------------------------------------------------------- relógio

void TypistOverlay::ensureTicking()
{
    if (!m_tick.isActive()) {
        m_lastTick = m_clock.elapsed();
        m_tick.start();
    }
}

void TypistOverlay::tick()
{
    if (!m_active) {
        m_tick.stop();
        return;
    }
    const qint64 now = m_clock.elapsed();
    const double dt = qBound(0.0, (now - m_lastTick) / 1000.0, 0.1);
    m_lastTick = now;
    bool busy = false;

    if (m_shiftT0 >= 0) {
        const double dur = qMax(160.0, kLeverMs * qMin(1.0, qAbs(m_shiftTo - m_shiftFrom) / qMax(1.0, m_rig.pageW * 0.75)));
        const double t = qMin(1.0, (now - m_shiftT0) / dur);
        const double e = 1 - std::pow(1 - t, 3);
        m_shift = m_shiftFrom + (m_shiftTo - m_shiftFrom) * e;
        if (t >= 1) m_shiftT0 = -1;
        else busy = true;
        applyShift();
    }
    if (!qFuzzyCompare(m_lower + 1, m_lowerTarget + 1)) {
        const double step = dt / kLowerSecs;
        m_lower = m_lowerTarget > m_lower ? qMin(m_lowerTarget, m_lower + step) : qMax(m_lowerTarget, m_lower - step);
        pushShadowBottom();
        busy = true;
    }
    if (m_strikeT0 >= 0 && now - m_strikeT0 < kStrikeMs + 20) busy = true;
    if (m_leverT0 >= 0 && now - m_leverT0 < kLeverMs + 20) busy = true;
    if (m_tagT0 >= 0 && now - m_tagT0 < 2500) busy = true;
    for (auto it = m_release.begin(); it != m_release.end();) {
        if (it.value() <= now) it = m_release.erase(it);
        else { busy = true; ++it; }
    }
    update();
    if (!busy) m_tick.stop();
}

// ---------------------------------------------------------------- o carro

void TypistOverlay::setShiftTarget(double target, bool animate)
{
    m_shiftTo = target;
    if (animate && qAbs(target - m_shift) > 1) {
        m_shiftFrom = m_shift;
        m_shiftT0 = m_clock.elapsed();
        ensureTicking();
    } else {
        m_shiftT0 = -1;
        m_shift = target;
        applyShift();
    }
}

void TypistOverlay::applyShift()
{
    if (!m_column) return;
    // No modo máquina (e no modo de página) a folha não anda: só a máquina.
    const int want = paperMode() ? qRound(m_shift) : 0;
    if (want != m_appliedShift) {
        m_selfMove = true;
        m_column->move(m_column->x() + (want - m_appliedShift), m_column->y());
        m_selfMove = false;
        m_appliedShift = want;
        if (m_sheetMoved) m_sheetMoved();
    }
    update();
}

// A linha do cursor na altura do rolo: o papel entra por baixo (documento
// curto ganha respiro em cima) e o texto de baixo some dentro da máquina.
void TypistOverlay::placePaper(bool scroll)
{
    SpellEditor* e = m_editor;
    if (!e || e->isPageMode() || !m_rig.valid) return;
    const QPoint edWin = e->mapTo(window(), QPoint(0, 0));
    const QFontMetricsF fm(e->currentFont());
    const double T = m_rig.py - edWin.y() + fm.descent() + 1;
    const int h = e->height();
    const int vm = EditorLayout::verticalMargin();
    // O que fica entre a borda do editor e a área de texto além das nossas
    // margens (o respiro da folha no QSS): medido, não suposto.
    const QRect vg = e->viewport()->geometry();
    const int curBottom = e->typistBottom() >= 0 ? e->typistBottom() : vm;
    const int padTop = qMax(0, vg.top() - (vm + e->typistTop()));
    const int padBottom = qMax(0, (h - vg.bottom() - 1) - curBottom);
    const int top0 = vm + padTop;          // onde o texto começa sem respiro extra
    if (T < top0 + fm.height() * 2.5 || T > h) {
        e->setTypistInset(0, -1);
        return;
    }
    const QRect cr = e->cursorRect();
    const int sv = e->verticalScrollBar()->value();
    // Antes do texto montar o cursor vem sem altura: conta pelo menos uma linha
    // (senão a área de escrita ficaria com altura zero).
    const double lineH = qMax<double>(fm.lineSpacing(), cr.height());
    const double D = qMax<double>(cr.bottom() + 1 + sv, e->document()->documentMargin() + lineH);
    const int extra = qBound(0, int(T - top0 - D), qMax(0, int(T - top0 - lineH - 4)));
    const int B = qMax(0, h - int(std::lround(T)) - padBottom);
    if (m_lowerTarget >= 0.5) {
        // Recuada ela ainda cobre o pé da folha: a reserva embaixo encolhe só o
        // que ela desceu (antes soltava tudo e o fim do texto ficava atrás dela,
        // sem ter como rolar até ele). O respiro de cima fica: o papel não pula.
        e->setTypistInset(e->typistTop(), qMax(0, B - int(std::lround(lowerDistance()))));
        return;
    }
    e->setTypistInset(extra, B);
    if (!scroll) return;
    const int vpH = e->viewport()->height();
    const int want = qMax(0, int(std::lround(D)) - vpH);
    e->verticalScrollBar()->setValue(want);
    // a faixa da rolagem pode chegar atrasada (relayout): confere de novo
    QPointer<SpellEditor> guard(e);
    QTimer::singleShot(0, this, [guard, want]() {
        if (guard && guard->verticalScrollBar()->value() != want) guard->verticalScrollBar()->setValue(want);
    });
}

void TypistOverlay::setLowered(bool on)
{
    if (!m_active) return;
    const double target = on ? 1.0 : 0.0;
    if (qFuzzyCompare(m_lowerTarget + 1, target + 1)) return;
    m_lowerTarget = target;
    // A máquina desce e devolve o texto que ela não cobre mais.
    if (on) placePaper(false);
    ensureTicking();
}

void TypistOverlay::refreshInset()
{
    if (!m_active || !m_editor || m_editor->isPageMode()) return;
    // Só a reserva: rolar aqui tiraria o texto do lugar a cada relayout.
    placePaper(false);
}

// ---------------------------------------------------------------- teclado

void TypistOverlay::onKeyPress(int key, Qt::KeyboardModifiers mods, const QString& text)
{
    if (!m_active) return;
    const qint64 now = m_clock.elapsed();
    if (key == Qt::Key_Shift) {
        m_down.insert(QStringLiteral("ShiftLeft"), now);
        update();
        return;
    }
    if (key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta || key == Qt::Key_AltGr || key == Qt::Key_CapsLock
        || (key == Qt::Key_unknown && text.isEmpty()))
        return;
    KeyInfo k;
    const bool ctrl = (mods & Qt::ControlModifier) && !(mods & Qt::AltModifier);
    if (ctrl) {
        k.silent = true;
    } else {
        k.code = Typist::Machine::codeForKey(key, text);
        if (key == Qt::Key_Backspace || key == Qt::Key_Delete) {
            k.back = true;
            k.code = QStringLiteral("Backspace");
            TypistSound::instance()->back();
        } else if (!text.isEmpty() && text.at(0).isPrint()) {
            if (text.at(0) == QLatin1Char(' ')) {
                k.space = true;
                TypistSound::instance()->space();
            } else {
                k.typed = true;
                TypistSound::instance()->key();
            }
        }
    }
    if (!k.code.isEmpty()) m_down.insert(k.code, now);
    setLowered(false);
    if (Typist::look().idle > 0) m_idle.start(Typist::look().idle * 1000);
    else m_idle.stop();
    QPointer<TypistOverlay> self(this);
    QTimer::singleShot(0, this, [self, k]() { if (self) self->afterKey(k); });
    ensureTicking();
}

void TypistOverlay::afterKey(const KeyInfo& k)
{
    if (!m_active || !m_editor || !m_machine.ready()) return;
    SpellEditor* e = m_editor;
    const qint64 now = m_clock.elapsed();
    QRect cr = e->cursorRect();
    const double lh = qMax(4, cr.height());
    const double lineY = cr.top() + e->verticalScrollBar()->value();
    const double x = cr.left();
    const double vpW = e->viewport()->width();
    bool ret = false;
    if (m_haveLast && !k.silent && lineY > m_lastLineY + lh * 0.5) ret = true;
    if (k.typed) {
        m_bar = m_machine.barFor(k.code);
        m_strikeT0 = now;
        m_spin += 9;
    } else if (k.space || k.back) {
        m_spin += k.back ? -5 : 5;
    }
    const double bellX = vpW - 4 - 7 * m_rig.cw;
    if (!ret && m_haveLast && (k.typed || k.space) && qAbs(lineY - m_lastLineY) < lh * 0.5 && m_lastX < bellX && x >= bellX) {
        TypistSound::instance()->bell();
        m_tagT0 = now;
        m_tagAmp = 10;
    }
    if (ret) {
        TypistSound::instance()->carriageReturn(m_lastX < vpW * 0.35);
        m_leverT0 = now;
        m_tagT0 = now;
        m_tagAmp = 17;
    }
    const bool bigJump = m_haveLast && qAbs(lineY - m_lastLineY) > lh * 0.5;
    m_haveLast = true;
    m_lastLineY = lineY;
    m_lastX = x;

    if (m_lowerTarget < 0.5) placePaper();

    // O carro: a próxima letra cai no ponto de batida.
    cr = e->cursorRect();
    const QPoint cWin = e->viewport()->mapTo(window(), cr.topLeft());
    const double restX = cWin.x() - m_appliedShift;
    const double strike = restX + m_rig.cw * 0.5;
    const double target = paperMode() ? (m_rig.cx - strike) : (strike - m_rig.cx);
    setShiftTarget(target, ret || bigJump || qAbs(target - m_shift) > 4 * m_rig.cw);
    ensureTicking();
    update();
}

// ---------------------------------------------------------------- mouse

void TypistOverlay::sendKey(const QString& code)
{
    if (!m_editor) return;
    m_editor->setFocus(Qt::MouseFocusReason);
    int key = Qt::Key_unknown;
    QString text;
    if (code == QLatin1String("Enter")) {
        key = Qt::Key_Return;
        text = QStringLiteral("\r");
    } else if (code == QLatin1String("Backspace")) {
        key = Qt::Key_Backspace;
    } else if (code == QLatin1String("Tab")) {
        key = Qt::Key_Tab;
        text = QStringLiteral("\t");
    } else {
        text = Typist::Machine::textForCode(code);
        if (text.isEmpty()) {
            // Shift, Lock, MAR: só afundam
            m_release.insert(code, m_clock.elapsed() + kClickDownMs);
            ensureTicking();
            update();
            return;
        }
        const QChar up = text.at(0).toUpper();
        key = up.unicode() < 128 ? int(up.unicode()) : int(Qt::Key_unknown);
        if (text == QLatin1String(" ")) key = Qt::Key_Space;
    }
    if (code != QLatin1String("Enter")) m_release.insert(code, m_clock.elapsed() + kClickDownMs);
    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, text);
    QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, text);
    QApplication::sendEvent(m_editor, &press);
    QApplication::sendEvent(m_editor, &release);
}

bool TypistOverlay::handleMouse(QWidget* w, QEvent* ev)
{
    const auto t = ev->type();
    if (t == QEvent::Wheel) {
        setLowered(true);
        return false;
    }
    if (t != QEvent::MouseButtonPress && t != QEvent::MouseButtonDblClick && t != QEvent::MouseMove && t != QEvent::MouseButtonRelease)
        return false;
    auto* me = static_cast<QMouseEvent*>(ev);
    if (t == QEvent::MouseMove || t == QEvent::MouseButtonRelease) {
        const bool eaten = m_mouseEaten;
        if (t == QEvent::MouseButtonRelease) m_mouseEaten = false;
        return eaten;
    }
    if (!m_machine.ready() || me->button() != Qt::LeftButton) return false;
    const QPointF win = QPointF(w->mapTo(window(), QPoint(0, 0))) + me->position();
    const double low = m_lower * lowerDistance();
    const QPointF onCar = win - QPointF(carriageDx(), low);
    const QPointF onBody = win - QPointF(bodyDx(), low);
    if (m_machine.leverRect().contains(onCar)) {
        m_mouseEaten = true;
        sendKey(QStringLiteral("Enter"));
        return true;
    }
    if (!m_machine.silhouette().contains(onBody)) return false;
    m_mouseEaten = true;
    const QString code = m_machine.keyAt(onBody);
    if (!code.isEmpty()) sendKey(code);
    return true;
}

bool TypistOverlay::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == m_column) {
        if (ev->type() == QEvent::Move && !m_selfMove) {
            // A rolagem recentralizou a coluna: o carro volta a valer a partir daí.
            m_appliedShift = 0;
            if (m_active && qRound(m_shift) != 0 && paperMode()) {
                QPointer<TypistOverlay> self(this);
                QTimer::singleShot(0, this, [self]() { if (self) self->applyShift(); });
            }
        }
        return false;
    }
    if (obj == m_editor) {
        switch (ev->type()) {
        case QEvent::KeyPress: {
            auto* ke = static_cast<QKeyEvent*>(ev);
            if (m_active && !ke->isAutoRepeat()) onKeyPress(ke->key(), ke->modifiers(), ke->text());
            else if (m_active) {
                // segurar a tecla repete a batida, sem afundar de novo
                QPointer<TypistOverlay> self(this);
                KeyInfo k;
                const QString tx = ke->text();
                k.back = ke->key() == Qt::Key_Backspace || ke->key() == Qt::Key_Delete;
                k.space = tx == QLatin1String(" ");
                k.typed = !k.back && !k.space && !tx.isEmpty() && tx.at(0).isPrint() && !(ke->modifiers() & Qt::ControlModifier);
                k.code = Typist::Machine::codeForKey(ke->key(), tx);
                if (k.typed) TypistSound::instance()->key();
                else if (k.back) TypistSound::instance()->back();
                else if (k.space) TypistSound::instance()->space();
                QTimer::singleShot(0, this, [self, k]() { if (self) self->afterKey(k); });
            }
            break;
        }
        case QEvent::KeyRelease: {
            auto* ke = static_cast<QKeyEvent*>(ev);
            if (!ke->isAutoRepeat() && m_active) {
                QString code = ke->key() == Qt::Key_Shift ? QStringLiteral("ShiftLeft")
                               : (ke->key() == Qt::Key_Backspace || ke->key() == Qt::Key_Delete) ? QStringLiteral("Backspace")
                                                                                                   : Typist::Machine::codeForKey(ke->key(), ke->text());
                if (code.isEmpty() || !m_down.contains(code)) {
                    // A soltura nem sempre traz o texto (tecla morta, AltGr): solta a mais antiga.
                    if (!m_down.isEmpty() && code.isEmpty()) {
                        auto oldest = m_down.begin();
                        for (auto it = m_down.begin(); it != m_down.end(); ++it)
                            if (it.value() < oldest.value()) oldest = it;
                        code = oldest.key();
                    }
                }
                if (m_down.remove(code)) {
                    ensureTicking();
                    update();
                }
            }
            break;
        }
        case QEvent::FocusOut:
            if (!m_down.isEmpty()) {
                m_down.clear();
                update();
            }
            break;
        case QEvent::Resize:
            if (m_active) {
                QPointer<TypistOverlay> self(this);
                QTimer::singleShot(0, this, [self]() { if (self) self->refreshInset(); });
            }
            break;
        case QEvent::Show:
        case QEvent::Hide:
            QTimer::singleShot(0, this, &TypistOverlay::sync);
            break;
        default:
            break;
        }
        return false;
    }
    if (m_active && m_editor && obj == m_editor->viewport()) return handleMouse(m_editor->viewport(), ev);
    if (m_scroll && obj == m_scroll->viewport()) {
        if (ev->type() == QEvent::Resize) QTimer::singleShot(0, this, &TypistOverlay::sync);
        else if (m_active) return handleMouse(m_scroll->viewport(), ev);
    }
    return false;
}
