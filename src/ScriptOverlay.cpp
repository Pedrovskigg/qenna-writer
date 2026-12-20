#include "ScriptOverlay.h"
#include "LampChrome.h"

#include "AnimBackground.h"
#include "EditorLayout.h"
#include "SpellEditor.h"
#include "Theme.h"
#include "Typist.h"

#include <QApplication>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>

#include <cmath>

ScriptOverlay::ScriptOverlay(QScrollArea* scroll, QWidget* column, SpellEditor* editor)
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
    connect(&m_tick, &QTimer::timeout, this, &ScriptOverlay::tick);
    m_wake.setSingleShot(true);
    connect(&m_wake, &QTimer::timeout, this, [this]() { ensureTicking(1); });
    editor->installEventFilter(this);
    editor->viewport()->installEventFilter(this);
    scroll->viewport()->installEventFilter(this);
    column->installEventFilter(this);
    connect(editor, &QTextEdit::cursorPositionChanged, this, [this]() {
        if (!m_active) return;
        pushLive();
        ScriptTheme::sendEvent(m_dir, QStringLiteral("caret"));
        ensureTicking(1);
    });
    connect(editor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        if (!m_active) return;
        pushLive();
        ScriptTheme::sendEvent(m_dir, QStringLiteral("scroll"));
        ensureTicking(1);
    });
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, [this]() {
        QTimer::singleShot(0, this, &ScriptOverlay::sync);
    });
    // o roteiro recarregou (ou parou num erro): a frente se refaz
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::reloaded, this, [this](const QString& dir) {
        if (m_active && dir == m_dir) QTimer::singleShot(0, this, [this]() {
            if (!m_active) return;
            pushLive();
            ScriptTheme::sendEvent(m_dir, QStringLiteral("start"));
            ensureTicking();
        });
    });
}

bool ScriptOverlay::shouldRun() const
{
    const Theme::MiraTheme& t = Theme::Manager::instance()->current();
    return !m_suspended && t.animScene == ScriptTheme::kScene && !t.scriptDir.isEmpty()
        && m_editor && m_scroll && m_column && m_editor->isVisible();
}

void ScriptOverlay::setSuspended(bool on)
{
    if (m_suspended == on) return;
    m_suspended = on;
    sync();
}

void ScriptOverlay::setCharacterSheet(bool on)
{
    if (m_characterSheet == on) return;
    m_characterSheet = on;
    if (!m_active || m_dir.isEmpty()) return;
    pushLive();
    ScriptTheme::sendEvent(m_dir, QStringLiteral("characterSheet"));
    ensureTicking(1);
    update();
}

double ScriptOverlay::unit() const
{
    return qMax(1, window()->height()) / AnimBg::kSceneH;
}

QRectF ScriptOverlay::sheetInWindow() const
{
    QWidget* page = m_editor && m_editor->parentWidget() ? m_editor->parentWidget() : m_column.data();
    if (!page) return QRectF();
    return QRectF(page->mapTo(window(), QPoint(0, 0)), page->size());
}

void ScriptOverlay::deactivate()
{
    if (m_active && !m_dir.isEmpty()) ScriptTheme::sendEvent(m_dir, QStringLiteral("stop"));
    if (m_holding && m_editor) m_editor->setTypistInset(0, -1);
    if (m_editor) m_editor->setHoldLine(-1);
    m_holding = false;
    m_sheetDx = 0;
    if (m_appliedShift != 0 && m_column) {
        m_selfMove = true;
        m_column->move(m_column->x() - m_appliedShift, m_column->y());
        m_selfMove = false;
        m_appliedShift = 0;
        if (m_sheetMoved) m_sheetMoved();
    }
    if (m_shadowBottom >= 0 && m_shadowBottomFn) m_shadowBottomFn(-1);
    m_shadowBottom = -1;
    setScrollbarHidden(false);
    m_mouseEaten = false;
    if (!m_dir.isEmpty()) {
        ScriptTheme::setLive(m_dir, ScriptTheme::Live{});
        ScriptTheme::setEditorHost(m_dir, ScriptTheme::EditorHost{});
    }
    m_dir.clear();
    m_active = false;
    m_tick.stop();
    m_wake.stop();
    hide();
}

void ScriptOverlay::sync()
{
    if (!shouldRun()) { deactivate(); return; }
    const QString dir = Theme::Manager::instance()->current().scriptDir;
    bool started = false;
    if (dir != m_dir) {
        if (!m_dir.isEmpty()) deactivate();
        m_dir = dir;
        started = true;
        QPointer<ScriptOverlay> self(this);
        ScriptTheme::EditorHost host;
        host.active = true;
        host.lineAt = [self](double y, double below, bool scroll, bool keepTop) { if (self) self->lineAt(y, below, scroll, keepTop); };
        host.release = [self]() {
            if (!self || !self->m_editor) return;
            self->m_editor->setTypistInset(0, -1);
            self->m_editor->setHoldLine(-1);
            self->m_holding = false;
        };
        host.holdLine = [self](double y, bool scroll) { if (self) self->holdLine(y, scroll); };
        host.repaint = [self]() { if (self) { self->m_wantPaint = true; self->ensureTicking(); } };
        host.moveSheet = [self](double dx) { if (self) self->moveSheet(dx); };
        host.shadowBottom = [self](double y) { if (self) self->setShadowBottom(y); };
        // apertar e escrever só depois que a chamada do roteiro acabar (a tecla volta pra ele)
        host.press = [self](const QString& code) {
            if (self) QTimer::singleShot(0, self, [self, code]() { if (self) self->press(code); });
        };
        host.type = [self](const QString& text) {
            if (self) QTimer::singleShot(0, self, [self, text]() { if (self) self->typeText(text); });
        };
        host.scrollTo = [self](double y) {
            if (!self || !self->m_editor) return;
            auto* sb = self->m_editor->verticalScrollBar();
            sb->setValue(qBound(sb->minimum(), int(std::lround(y * self->unit())), sb->maximum()));
        };
        host.scrollbar = [self](bool on) { if (self) self->setScrollbarHidden(!on); };
        host.wake = [self](double secs) {
            if (!self) return;
            self->m_wake.start(qMax(1, int(std::lround(secs * 1000))));
        };
        ScriptTheme::setEditorHost(m_dir, host);
    }
    QWidget* vp = m_scroll->viewport();
    const QRect g(vp->mapTo(parentWidget(), QPoint(0, 0)), vp->size());
    if (geometry() != g) setGeometry(g);
    m_active = true;
    if (!isVisible()) show();
    pushLive();
    if (started) {
        // a mesa pode ainda não ter montado a instância dela: o motor avisa de novo quando montar
        QPointer<ScriptOverlay> self(this);
        QTimer::singleShot(0, this, [self]() {
            if (!self || !self->m_active) return;
            self->pushLive();
            ScriptTheme::sendEvent(self->m_dir, QStringLiteral("start"));
            self->ensureTicking();
        });
    } else {
        ScriptTheme::sendEvent(m_dir, QStringLiteral("layout"));
    }
    ensureTicking();
}

void ScriptOverlay::pushLive()
{
    if (!m_editor || m_dir.isEmpty()) return;
    const double u = unit();
    auto toScene = [u](const QRectF& r) { return QRectF(r.x() / u, r.y() / u, r.width() / u, r.height() / u); };
    QWidget* win = window();
    ScriptTheme::Live l;
    l.valid = true;
    l.scale = u;
    l.sheet = toScene(sheetInWindow());
    if (m_scroll) l.view = toScene(QRectF(m_scroll->viewport()->mapTo(win, QPoint(0, 0)), m_scroll->viewport()->size()));
    const QPoint vpWin = m_editor->viewport()->mapTo(win, QPoint(0, 0));
    l.text = toScene(QRectF(vpWin, m_editor->viewport()->size()));
    l.editor = toScene(QRectF(m_editor->mapTo(win, QPoint(0, 0)), m_editor->size()));
    const QRect cr = m_editor->cursorRect();
    l.caret = QRectF((vpWin.x() + cr.x()) / u, (vpWin.y() + cr.y()) / u, qMax(1, cr.width()) / u, cr.height() / u);
    l.caretDocY = (cr.top() + m_editor->verticalScrollBar()->value()) / u;
    const QFontMetricsF fm(m_editor->currentFont());
    l.lineHeight = fm.lineSpacing() / u;
    l.charWidth = (fm.averageCharWidth() > 0 ? fm.averageCharWidth() : fm.horizontalAdvance(QLatin1Char('n'))) / u;
    l.margin = EditorLayout::horizontalMargin() / u;
    l.sheetShift = m_appliedShift / u;
    l.pageMode = m_editor->isPageMode();
    l.characterSheet = m_characterSheet;
    {
        const QScrollBar* sb = m_editor->verticalScrollBar();
        l.scrollPos = sb->value() / u;
        l.scrollMax = sb->maximum() / u;
        l.scrollPage = sb->pageStep() / u;
    }
    ScriptTheme::setLive(m_dir, l);
}

// A linha que se escreve fica na altura y (cena); embaixo dela, `below` de reserva.
// Mesma conta do Penina Typist (TypistOverlay::placePaper), aberta pra qualquer roteiro.
void ScriptOverlay::lineAt(double y, double below, bool scroll, bool keepTop)
{
    SpellEditor* e = m_editor;
    if (!e || e->isPageMode() || !m_active) return;
    const double u = unit();
    const QPoint edWin = e->mapTo(window(), QPoint(0, 0));
    const QFontMetricsF fm(e->currentFont());
    const double T = y * u - edWin.y() + fm.descent() + 1;
    const int h = e->height();
    const int vm = EditorLayout::verticalMargin();
    const QRect vg = e->viewport()->geometry();
    const int curBottom = e->typistBottom() >= 0 ? e->typistBottom() : vm;
    const int padTop = qMax(0, vg.top() - (vm + e->typistTop()));
    const int padBottom = qMax(0, (h - vg.bottom() - 1) - curBottom);
    const int top0 = vm + padTop;
    if (T < top0 + fm.height() * 2.5 || T > h) {
        e->setTypistInset(0, -1);
        m_holding = false;
        return;
    }
    const QRect cr = e->cursorRect();
    const int sv = e->verticalScrollBar()->value();
    const double lineH = qMax<double>(fm.lineSpacing(), cr.height());
    const double D = qMax<double>(cr.bottom() + 1 + sv, e->document()->documentMargin() + lineH);
    const int extra = qBound(0, int(T - top0 - D), qMax(0, int(T - top0 - lineH - 4)));
    const int B = below >= 0 ? qMax(0, int(std::lround(below * u)) - padBottom) : qMax(0, h - int(std::lround(T)) - padBottom);
    // keepTop: só a reserva de baixo muda (a máquina desceu; o papel não pula)
    e->setTypistInset(keepTop && m_holding ? e->typistTop() : extra, B);
    m_holding = true;
    if (!scroll) return;
    const int vpH = e->viewport()->height();
    const int want = qMax(0, int(std::lround(D)) - vpH);
    e->verticalScrollBar()->setValue(want);
    QPointer<SpellEditor> guard(e);
    QTimer::singleShot(0, this, [guard, want]() {
        if (guard && guard->verticalScrollBar()->value() != want) guard->verticalScrollBar()->setValue(want);
    });
}

// A linha que se escreve fica na altura y (cena, a base das letras) sem a folha encurtar:
// o editor estica a rolagem como no modo máquina de escrever (Luz de cabeceira, 18/12: com a
// folha cortada na linha, o texto de baixo sumia e a primeira rodada da roda pulava o texto).
void ScriptOverlay::holdLine(double y, bool scroll)
{
    SpellEditor* e = m_editor;
    if (!e || e->isPageMode() || !m_active) return;
    if (m_holding) { e->setTypistInset(0, -1); m_holding = false; }
    const double u = unit();
    const QPoint vpWin = e->viewport()->mapTo(window(), QPoint(0, 0));
    const QFontMetricsF fm(e->currentFont());
    const QRect cr = e->cursorRect();
    const double h = qMax<double>(fm.height(), cr.height());
    const int vy = int(std::lround(y * u - vpWin.y() + fm.descent() - h / 2));
    if (vy < h || vy > e->viewport()->height()) { e->setHoldLine(-1); return; }
    e->setHoldLine(vy);
    if (scroll) e->centerHeldLine(false);
}

// ---------------------------------------------------------------- a folha anda

void ScriptOverlay::moveSheet(double dx)
{
    if (!m_active) return;
    m_sheetDx = dx;
    applyShift();
}

void ScriptOverlay::applyShift()
{
    if (!m_column) return;
    const int want = int(std::lround(m_sheetDx * unit()));
    if (want == m_appliedShift) return;
    m_selfMove = true;
    m_column->move(m_column->x() + (want - m_appliedShift), m_column->y());
    m_selfMove = false;
    m_appliedShift = want;
    if (m_sheetMoved) m_sheetMoved();
    pushLive();
}

void ScriptOverlay::setScrollbarHidden(bool hidden)
{
    if (hidden == m_scrollbarHidden) return;
    m_scrollbarHidden = hidden;
    if (m_scrollbarFn) m_scrollbarFn(hidden);
}

void ScriptOverlay::setShadowBottom(double y)
{
    if (!m_active) return;
    const int px = y < 0 ? -1 : int(std::lround(y * unit()));
    if (px == m_shadowBottom) return;
    m_shadowBottom = px;
    if (m_shadowBottomFn) m_shadowBottomFn(px);
}

// ---------------------------------------------------------------- teclas de mentira

void ScriptOverlay::press(const QString& code)
{
    if (!m_editor || !m_active) return;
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
    } else if (code == QLatin1String("Space")) {
        key = Qt::Key_Space;
        text = QStringLiteral(" ");
    } else {
        text = Typist::Machine::textForCode(code);
        if (text.isEmpty()) return;
        const QChar up = text.at(0).toUpper();
        key = up.unicode() < 128 ? int(up.unicode()) : int(Qt::Key_unknown);
    }
    QKeyEvent pressEv(QEvent::KeyPress, key, Qt::NoModifier, text);
    QKeyEvent releaseEv(QEvent::KeyRelease, key, Qt::NoModifier, text);
    QApplication::sendEvent(m_editor, &pressEv);
    QApplication::sendEvent(m_editor, &releaseEv);
}

void ScriptOverlay::typeText(const QString& text)
{
    if (!m_editor || !m_active) return;
    m_editor->setFocus(Qt::MouseFocusReason);
    for (const QChar ch : text) {
        if (ch == QLatin1Char('\n') || ch == QLatin1Char('\r')) { press(QStringLiteral("Enter")); continue; }
        if (!ch.isPrint() && ch != QLatin1Char('\t')) continue;
        const QChar up = ch.toUpper();
        const int key = ch == QLatin1Char(' ') ? int(Qt::Key_Space) : ch == QLatin1Char('\t') ? int(Qt::Key_Tab)
                        : up.unicode() < 128 ? int(up.unicode()) : int(Qt::Key_unknown);
        QKeyEvent pressEv(QEvent::KeyPress, key, Qt::NoModifier, QString(ch));
        QKeyEvent releaseEv(QEvent::KeyRelease, key, Qt::NoModifier, QString(ch));
        QApplication::sendEvent(m_editor, &pressEv);
        QApplication::sendEvent(m_editor, &releaseEv);
    }
}

// ---------------------------------------------------------------- relógio da frente

void ScriptOverlay::ensureTicking(int frames)
{
    if (!m_active) return;
    m_frames = qMax(m_frames, frames);
    if (!m_tick.isActive()) {
        m_lastTick = m_clock.elapsed();
        m_tick.start();
    }
    // Frente quieta (Luz de cabeceira): repintar a frente repinta junto o editor inteiro por
    // baixo dela; só quando o roteiro pediu, não a cada tecla.
    if (!ScriptTheme::quietFront(m_dir) || m_wantPaint) { m_wantPaint = false; update(); }
}

void ScriptOverlay::tick()
{
    if (!m_active) { m_tick.stop(); return; }
    const qint64 now = m_clock.elapsed();
    const double dt = qBound(0.0, (now - m_lastTick) / 1000.0, 0.1);
    m_lastTick = now;
    const bool busy = ScriptTheme::tickFront(m_dir, dt);
    if (busy || m_wantPaint || !ScriptTheme::quietFront(m_dir)) { m_wantPaint = false; update(); }
    if (m_frames > 0) --m_frames;
    if (!busy && m_frames <= 0) m_tick.stop();
}

void ScriptOverlay::paintEvent(QPaintEvent*)
{
    if (!m_active || m_dir.isEmpty()) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.translate(-QPointF(mapTo(window(), QPoint(0, 0))));
    const double u = unit();
    p.scale(u, u);
    ScriptTheme::paintFront(m_dir, p);
    // a luzinha do mouse fora do texto (a Luz na página inteira): por cima da frente, senão a sombra dela apaga
    p.resetTransform();
    LampChrome::paintSconces(p, this);
    LampChrome::paintSconceFixtures(p, this);
    LampChrome::paintCursorLight(p, this);
}

// ---------------------------------------------------------------- mouse

bool ScriptOverlay::handleMouse(QWidget* w, QEvent* ev)
{
    const auto t = ev->type();
    const double u = unit();
    ScriptTheme::Pointer pe;
    QPointF pos;
    if (t == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(ev);
        pos = we->position();
        pe.type = QStringLiteral("wheel");
        pe.dx = we->angleDelta().x() / 120.0;
        pe.dy = we->angleDelta().y() / 120.0;
    } else if (t == QEvent::MouseButtonPress || t == QEvent::MouseButtonDblClick || t == QEvent::MouseMove || t == QEvent::MouseButtonRelease) {
        auto* me = static_cast<QMouseEvent*>(ev);
        // sem clique preso, passar o mouse por cima não é da conta do roteiro
        if ((t == QEvent::MouseMove || t == QEvent::MouseButtonRelease) && !m_mouseEaten) return false;
        pos = me->position();
        pe.type = t == QEvent::MouseButtonPress ? QStringLiteral("down")
                  : t == QEvent::MouseButtonDblClick ? QStringLiteral("dbl")
                  : t == QEvent::MouseMove ? QStringLiteral("move") : QStringLiteral("up");
        pe.button = me->button() == Qt::RightButton ? 2 : me->button() == Qt::MiddleButton ? 1 : 0;
    } else {
        return false;
    }
    const QPointF win = QPointF(w->mapTo(window(), QPoint(0, 0))) + pos;
    pe.x = win.x() / u;
    pe.y = win.y() / u;
    pushLive();
    const bool took = ScriptTheme::sendPointer(m_dir, pe);
    ensureTicking(1);
    if (t == QEvent::Wheel) return took;
    if (t == QEvent::MouseButtonPress || t == QEvent::MouseButtonDblClick) {
        m_mouseEaten = took;
        return took;
    }
    const bool eaten = m_mouseEaten;
    if (t == QEvent::MouseButtonRelease) m_mouseEaten = false;
    return eaten;
}

bool ScriptOverlay::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == m_column) {
        if (ev->type() == QEvent::Move && !m_selfMove && m_appliedShift != 0) {
            // a rolagem recentralizou a coluna: o deslocamento vale a partir daí
            m_appliedShift = 0;
            if (m_active) {
                QPointer<ScriptOverlay> self(this);
                QTimer::singleShot(0, this, [self]() { if (self) self->applyShift(); });
            }
        }
        if (!m_selfMove && (ev->type() == QEvent::Resize || ev->type() == QEvent::Move)) QTimer::singleShot(0, this, &ScriptOverlay::sync);
        return false;
    }
    if (obj == m_editor) {
        switch (ev->type()) {
        case QEvent::KeyPress:
        case QEvent::KeyRelease: {
            if (!m_active) break;
            auto* k = static_cast<QKeyEvent*>(ev);
            const bool up = ev->type() == QEvent::KeyRelease;
            if (up && k->isAutoRepeat()) break;
            ScriptTheme::Key key;
            key.text = k->text();
            key.code = (k->key() == Qt::Key_Backspace || k->key() == Qt::Key_Delete) ? QStringLiteral("Backspace")
                       : (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter)  ? QStringLiteral("Enter")
                                                                                     : Typist::Machine::codeForKey(k->key(), k->text());
            const Qt::KeyboardModifiers m = k->modifiers();
            key.ctrl = m & Qt::ControlModifier;
            key.shift = m & Qt::ShiftModifier;
            key.alt = m & Qt::AltModifier;
            key.repeat = k->isAutoRepeat();
            if (k->key() == Qt::Key_Backspace || k->key() == Qt::Key_Delete) key.kind = QStringLiteral("back");
            else if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) key.kind = QStringLiteral("enter");
            else if (k->key() == Qt::Key_Space) key.kind = QStringLiteral("space");
            else if (!key.ctrl && !key.text.isEmpty() && key.text.at(0).isPrint()) key.kind = QStringLiteral("char");
            else key.kind = QStringLiteral("other");
            // a tecla chega antes do texto mudar: o roteiro recebe já com o cursor novo
            QPointer<ScriptOverlay> self(this);
            QTimer::singleShot(0, this, [self, key, up]() {
                if (!self || !self->m_active) return;
                self->pushLive();
                if (up) ScriptTheme::sendKeyUp(self->m_dir, key);
                else ScriptTheme::sendKey(self->m_dir, key);
                self->ensureTicking();
            });
            break;
        }
        case QEvent::FocusOut:
            if (m_active) {
                ScriptTheme::sendEvent(m_dir, QStringLiteral("blur"));
                ensureTicking(1);
            }
            break;
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::Resize:
            QTimer::singleShot(0, this, &ScriptOverlay::sync);
            break;
        default:
            break;
        }
        return false;
    }
    if (m_active && m_editor && obj == m_editor->viewport()) return handleMouse(m_editor->viewport(), ev);
    if (m_scroll && obj == m_scroll->viewport()) {
        if (ev->type() == QEvent::Resize || ev->type() == QEvent::Move || ev->type() == QEvent::Show) {
            QTimer::singleShot(0, this, &ScriptOverlay::sync);
            return false;
        }
        if (m_active) return handleMouse(m_scroll->viewport(), ev);
    }
    return false;
}
