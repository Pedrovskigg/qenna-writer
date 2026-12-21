#include "A11y.h"

#include <functional>

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAccessible>
#include <QAccessibleWidget>
#include <QApplication>
#include <QBoxLayout>
#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QEvent>
#include <QFile>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QTextStream>
#include <QWidget>
#include <QFocusEvent>
#include <QPainter>
#include <QPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <QKeyEvent>

#include "Theme.h"

namespace {
const char* kAuto = "qennaA11yAuto";

// ---------------------------------------------------------------- contorno do foco
// Quem anda pelo app no Tab precisa ver onde está. Os botões do Qenna têm estilo próprio e quase nenhum
// desenha o foco, então um contorno só, por cima, segue o controle focado. Aparece quando o foco chegou
// pelo teclado e some no primeiro clique do mouse: quem usa mouse nunca vê.
class FocusRing : public QWidget {
public:
    explicit FocusRing(QWidget* win) : QWidget(win)
    {
        setObjectName(QStringLiteral("qennaFocusRing"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        m_poll.setInterval(120);   // rolagem e animação mudam o lugar sem avisar o controle
        QObject::connect(&m_poll, &QTimer::timeout, this, [this]() { sync(); });
    }
    void track(QWidget* t) { m_target = t; raise(); sync(); }
    void sync()
    {
        QWidget* t = m_target;
        if (!t || !t->isVisible() || !t->hasFocus() || t->window() != window()) { hide(); m_poll.stop(); return; }
        const QRect vis = t->visibleRegion().boundingRect();
        if (vis.isEmpty()) { hide(); return; }
        QRect r(t->mapTo(window(), vis.topLeft()), vis.size());
        r = r.adjusted(-3, -3, 3, 3).intersected(window()->rect());
        if (r != geometry()) setGeometry(r);
        if (isHidden()) { raise(); show(); }
        if (!m_poll.isActive()) m_poll.start();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor accent(Theme::accentDefault());
        if (!accent.isValid()) accent = palette().color(QPalette::Highlight);
        // Uma linha fina de contraste por fora: o contorno aparece até em tema da cor do destaque.
        const QColor edge = accent.lightnessF() > 0.55 ? QColor(0, 0, 0, 150) : QColor(255, 255, 255, 190);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(edge, 1));
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
        p.setPen(QPen(accent, 2));
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 5, 5);
    }

private:
    QPointer<QWidget> m_target;
    QTimer m_poll;
};

bool g_keyboardFocus = false;
// Hora do último Tab apertado de verdade. O Qt também diz "foco pelo Tab" quando uma janela de
// diálogo abre (o QDialog manda esse FocusIn sozinho), e o contorno acendia no Main Menu sem
// ninguém ter tocado no teclado. Agora só conta o Tab que veio de uma tecla.
QElapsedTimer g_lastTabKey;

bool wantsRing(QWidget* w)
{
    if (!w || w->objectName() == QLatin1String("qennaFocusRing")) return false;
    // Campos de texto já mostram o cursor piscando; as grades desenhadas (A11yItemSource) têm anel próprio.
    if (qobject_cast<QLineEdit*>(w) || qobject_cast<QTextEdit*>(w) || qobject_cast<QPlainTextEdit*>(w)
        || qobject_cast<QAbstractSpinBox*>(w) || dynamic_cast<A11yItemSource*>(w))
        return false;
    if (auto* box = qobject_cast<QComboBox*>(w); box && box->isEditable()) return false;
    // Telas inteiras (mapa, quadros, visualizações) com contorno na borda só fariam barulho.
    const QWidget* win = w->window();
    if (qint64(w->width()) * w->height() > qint64(win->width()) * win->height() * 2 / 5) return false;
    return true;
}

void updateRing(QWidget* focused)
{
    static QPointer<FocusRing> ring;
    if (!g_keyboardFocus || !wantsRing(focused)) { if (ring) ring->hide(); return; }
    QWidget* win = focused->window();
    if (!ring || ring->window() != win) {
        if (ring) ring->deleteLater();
        ring = new FocusRing(win);
    }
    ring->track(focused);
}

// "Salvar (Ctrl+S)" -> "Salvar"; "<b>Negrito</b><br>Ctrl+B" -> "Negrito". Só a primeira linha da dica:
// o resto costuma ser explicação longa, que continua indo como descrição.
QString cleanTip(const QString& raw)
{
    QString s = raw;
    if (Qt::mightBeRichText(s)) {
        s.replace(QRegularExpression(QStringLiteral("<br\s*/?>|</p>|</div>|</li>"), QRegularExpression::CaseInsensitiveOption),
                  QStringLiteral("\n"));
        s = QTextDocumentFragment::fromHtml(s).toPlainText();
    }
    s = s.trimmed();
    const int nl = s.indexOf(QLatin1Char('\n'));
    if (nl > 0) s = s.left(nl).trimmed();
    // atalho no fim: "(Ctrl+S)", "· Ctrl+Shift+F", "— F4"
    static const QRegularExpression shortcut(
        QStringLiteral("\s*(?:\((?:Ctrl|Alt|Shift|Meta|Cmd|F\d{1,2}|Esc|Tab|Enter|Del)[^)]*\)|[·—–-]\s*(?:Ctrl|Alt|Shift|Meta|Cmd|F\d{1,2})\S*)\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    s.remove(shortcut);
    if (s.endsWith(QLatin1Char('.')) && s.count(QLatin1Char('.')) == 1) s.chop(1);
    if (s.size() > 90) {
        // frase longa: corta na primeira pausa
        const int cut = s.indexOf(QRegularExpression(QStringLiteral("[.:;!?]\s")));
        if (cut > 8 && cut < 90) s = s.left(cut);
    }
    return s.trimmed();
}

// O rótulo que está do lado do campo na tela: o do QFormLayout, o QLabel que aponta pra ele (buddy)
// ou o QLabel logo antes dele no mesmo layout.
QString labelText(QLabel* l)
{
    if (!l || l->isHidden()) return {};
    QString t = l->text();
    if (Qt::mightBeRichText(t)) t = QTextDocumentFragment::fromHtml(t).toPlainText();
    t = t.remove(QLatin1Char('&')).trimmed();
    if (t.endsWith(QLatin1Char(':'))) t.chop(1);
    return t.size() <= 60 ? t : QString();
}
QString nearbyLabel(QWidget* w);
// O campo dentro de uma moldura sem rótulo próprio ("− 550 +"): vale o rótulo da moldura.
QString frameLabel(QWidget* w)
{
    QWidget* p = w->parentWidget();
    if (!p || !p->parentWidget()) return {};
    int inputs = 0;
    for (QWidget* k : p->findChildren<QWidget*>(Qt::FindDirectChildrenOnly))
        if (qobject_cast<QLineEdit*>(k) || qobject_cast<QAbstractSpinBox*>(k) || qobject_cast<QComboBox*>(k)
            || qobject_cast<QAbstractSlider*>(k) || qobject_cast<QTextEdit*>(k) || qobject_cast<QPlainTextEdit*>(k))
            ++inputs;
    return inputs == 1 ? nearbyLabel(p) : QString();
}
QString nearbyLabel(QWidget* w)
{
    QWidget* p = w->parentWidget();
    if (!p) return {};
    for (QLabel* l : p->findChildren<QLabel*>(Qt::FindDirectChildrenOnly))
        if (l->buddy() == w) return labelText(l);
    QLayout* lay = p->layout();
    if (!lay) return {};
    // o layout que contém o widget (pode estar aninhado)
    std::function<QLayout*(QLayout*)> owner = [&](QLayout* L) -> QLayout* {
        for (int i = 0; i < L->count(); ++i) {
            QLayoutItem* it = L->itemAt(i);
            if (it->widget() == w) return L;
            if (it->layout()) if (QLayout* r = owner(it->layout())) return r;
        }
        return nullptr;
    };
    QLayout* L = owner(lay);
    if (!L) return {};
    if (auto* form = qobject_cast<QFormLayout*>(L))
        if (auto* l = qobject_cast<QLabel*>(form->labelForField(w))) return labelText(l);
    if (auto* grid = qobject_cast<QGridLayout*>(L)) {
        int r, c, rs, cs;
        grid->getItemPosition(grid->indexOf(w), &r, &c, &rs, &cs);
        if (c > 0) if (QLayoutItem* it = grid->itemAtPosition(r, c - 1)) if (auto* l = qobject_cast<QLabel*>(it->widget())) return labelText(l);
        if (r > 0) if (QLayoutItem* it = grid->itemAtPosition(r - 1, c)) if (auto* l = qobject_cast<QLabel*>(it->widget())) return labelText(l);
        return {};
    }
    const int idx = L->indexOf(w);
    for (int i = idx - 1; i >= 0 && i >= idx - 2; --i) {
        QLayoutItem* it = L->itemAt(i);
        if (it->spacerItem()) continue;
        if (auto* l = qobject_cast<QLabel*>(it->widget())) return labelText(l);
        break;
    }
    return {};
}

bool wantsName(QWidget* w)
{
    return w->inherits("QLineEditIconButton") || qobject_cast<QAbstractButton*>(w) || qobject_cast<QLineEdit*>(w) || qobject_cast<QTextEdit*>(w)
        || qobject_cast<QPlainTextEdit*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QAbstractSpinBox*>(w)
        || qobject_cast<QAbstractSlider*>(w);
}

// Muitos botões são NoFocus pra um clique não tirar o cursor do texto. Só que quem usa leitor de tela anda
// pelo app com Tab, e NoFocus fica fora de alcance. TabFocus resolve as duas coisas: o clique continua sem
// roubar o foco e o Tab chega. Fora disso ficam as janelinhas que não devem roubar o foco ao aparecer
// (popup, dica, ferramenta flutuante), onde o primeiro botão viraria o foco da janela.
void reachByTab(QWidget* w)
{
    if (w->focusPolicy() != Qt::NoFocus) return;
    if (!(qobject_cast<QAbstractButton*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QAbstractSlider*>(w)
          || qobject_cast<QAbstractSpinBox*>(w)))
        return;
    if (w->inherits("QLineEditIconButton")) return;   // o "x" do campo: o Esc/limpar do próprio campo cobre
    QWidget* win = w->window();
    const Qt::WindowType type = win->windowType();
    if (type == Qt::Popup || type == Qt::ToolTip || type == Qt::Tool || type == Qt::SplashScreen
        || win->testAttribute(Qt::WA_ShowWithoutActivating))
        return;
    w->setFocusPolicy(Qt::TabFocus);
}

void applyName(QWidget* w)
{
    if (!wantsName(w)) return;
    if (!qEnvironmentVariableIsSet("QENNA_A11Y_NONAMER")) reachByTab(w);
    const bool autoSet = w->property(kAuto).toBool();
    if (!w->accessibleName().isEmpty() && !autoSet) return;   // nome dado no código: manda ele
    // Botão com texto visível: o Qt já anuncia o texto.
    if (auto* b = qobject_cast<QAbstractButton*>(w); b && !QString(b->text()).remove(QLatin1Char('&')).trimmed().isEmpty()) {
        if (autoSet) { w->setAccessibleName(QString()); w->setProperty(kAuto, false); }
        return;
    }
    const QString n = A11yNamer::derivedName(w);
    if (n.isEmpty() || n == w->accessibleName()) return;
    w->setAccessibleName(n);
    w->setProperty(kAuto, true);
}
} // namespace

A11yNamer::A11yNamer(QObject* parent) : QObject(parent) {}

void A11yNamer::install()
{
    static A11yNamer* filter = nullptr;
    if (filter) return;
    filter = new A11yNamer(qApp);
    qApp->installEventFilter(filter);
    A11y::installItemFactory();
}

QString A11yNamer::derivedName(QWidget* w)
{
    if (!w) return {};
    QString n;
    // o "x" de limpar que o Qt põe dentro do campo (setClearButtonEnabled)
    if (w->inherits("QLineEditIconButton")) return QCoreApplication::translate("A11y", "Limpar");
    // o campo de digitar de uma caixa editável: vale o nome da caixa
    if (auto* box = qobject_cast<QComboBox*>(w->parentWidget()); box && box->lineEdit() == w) {
        const QString own = box->accessibleName();
        return own.isEmpty() ? derivedName(box) : own;
    }
    if (auto* le = qobject_cast<QLineEdit*>(w)) n = le->placeholderText();
    else if (auto* te = qobject_cast<QTextEdit*>(w)) n = te->placeholderText();
    else if (auto* pe = qobject_cast<QPlainTextEdit*>(w)) n = pe->placeholderText();
    else if (auto* cb = qobject_cast<QComboBox*>(w); cb && cb->lineEdit()) n = cb->lineEdit()->placeholderText();
    QString near = nearbyLabel(w);
    if (near.isEmpty() && !qobject_cast<QAbstractButton*>(w)) near = frameLabel(w);
    if (!near.isEmpty()) return near;
    if (!n.trimmed().isEmpty()) return cleanTip(n).remove(QStringLiteral("…")).remove(QStringLiteral("...")).trimmed();
    if (!w->toolTip().isEmpty()) n = cleanTip(w->toolTip());
    if (n.isEmpty() && !w->accessibleDescription().isEmpty()) n = cleanTip(w->accessibleDescription());
    if (n.isEmpty() && !w->whatsThis().isEmpty()) n = cleanTip(w->whatsThis());
    return n;
}

bool A11yNamer::eventFilter(QObject* o, QEvent* e)
{
    switch (e->type()) {
    case QEvent::Polish:
    case QEvent::Show:
    case QEvent::ToolTipChange:
    case QEvent::LanguageChange:
    case QEvent::EnabledChange:
        if (o->isWidgetType()) applyName(static_cast<QWidget*>(o));
        break;
    case QEvent::FocusIn:
        if (o->isWidgetType()) {
            const Qt::FocusReason why = static_cast<QFocusEvent*>(e)->reason();
            if ((why == Qt::TabFocusReason || why == Qt::BacktabFocusReason)
                && g_lastTabKey.isValid() && g_lastTabKey.elapsed() < 1000)
                g_keyboardFocus = true;
            else if (why == Qt::MouseFocusReason) g_keyboardFocus = false;
            QPointer<QWidget> w = static_cast<QWidget*>(o);
            // depois do evento: o controle pode estar acabando de se posicionar
            QTimer::singleShot(0, qApp, [w]() { if (w && w->hasFocus()) updateRing(w); });
        }
        break;
    case QEvent::KeyPress: {
        const auto* k = static_cast<QKeyEvent*>(e);
        if ((k->key() == Qt::Key_Tab || k->key() == Qt::Key_Backtab)
            && !(k->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
            g_lastTabKey.start();
        break;
    }
    case QEvent::MouseButtonPress:
        if (g_keyboardFocus) { g_keyboardFocus = false; updateRing(nullptr); }
        break;
    default:
        break;
    }
    return false;
}

void A11yNamer::dumpUnnamed(const QString& file)
{
    static QSet<QString> seen;
    QFile f(file);
    if (!f.open(QIODevice::Append | QIODevice::Text)) return;
    QTextStream out(&f);
    // QENNA_A11Y_DUMP_ALL: inclui os escondidos (painéis já montados que ainda não abriram)
    const bool all = qEnvironmentVariableIsSet("QENNA_A11Y_DUMP_ALL");
    for (QWidget* top : QApplication::topLevelWidgets()) {
        if (!top->isVisible() && !all) continue;
        const auto kids = top->findChildren<QWidget*>();
        for (QWidget* w : kids) {
            if (!all && (!w->isVisibleTo(top) || !w->isVisible())) continue;
            QAccessibleInterface* ai = QAccessible::queryAccessibleInterface(w);
            if (!ai) continue;
            const QAccessible::Role r = ai->role();
            const bool control = r == QAccessible::Button || r == QAccessible::CheckBox || r == QAccessible::RadioButton
                || r == QAccessible::EditableText || r == QAccessible::ComboBox || r == QAccessible::SpinBox
                || r == QAccessible::Slider || r == QAccessible::PageTab || r == QAccessible::ButtonMenu
                || r == QAccessible::ButtonDropDown;
            if (!control) continue;
            if (!ai->text(QAccessible::Name).trimmed().isEmpty()) continue;
            if (all && !w->property("qennaA11yPolished").isValid()) {
                // escondido que nunca foi mostrado: o filtro ainda não passou por ele; aplica agora
                w->setProperty("qennaA11yPolished", true);
                if (!qEnvironmentVariableIsSet("QENNA_A11Y_NONAMER")) { applyName(w); if (!ai->text(QAccessible::Name).trimmed().isEmpty()) continue; }
            }
            QString chain;
            for (QWidget* p = w; p && p != top; p = p->parentWidget())
                chain.prepend(QStringLiteral("/%1%2").arg(QString::fromLatin1(p->metaObject()->className()),
                    p->objectName().isEmpty() ? QString() : QStringLiteral("#") + p->objectName()));
            const QString key = QString::fromLatin1(top->metaObject()->className()) + chain;
            if (seen.contains(key)) continue;
            seen.insert(key);
            out << int(r) << '\t' << top->metaObject()->className() << chain
                << '\t' << (w->isVisible() ? "visivel" : "escondido") << ' ' << w->width() << 'x' << w->height()
                << '@' << w->mapTo(top, QPoint(0, 0)).x() << ',' << w->mapTo(top, QPoint(0, 0)).y() << '\n';
        }
    }
}

// ---------------------------------------------------------------- itens desenhados

#include <QHash>
#include <QPointer>
#include <QVector>
#include <QWindow>

namespace {

A11yItemSource* sourceOf(QObject* o)
{
    return o && o->isWidgetType() ? dynamic_cast<A11yItemSource*>(o) : nullptr;
}

class ItemIface;
// Interfaces dos itens, por widget (o QAccessible guarda e devolve pelo Id).
QHash<QWidget*, QVector<QAccessible::Id>>& registry()
{
    static QHash<QWidget*, QVector<QAccessible::Id>> r;
    return r;
}

class ItemIface : public QAccessibleInterface, public QAccessibleActionInterface {
public:
    ItemIface(QWidget* w, int i) : m_w(w), m_i(i) {}
    bool isValid() const override { auto* s = src(); return s && m_i < s->a11yCount(); }
    QObject* object() const override { return nullptr; }
    QWindow* window() const override { return m_w ? m_w->window()->windowHandle() : nullptr; }
    QAccessibleInterface* focusChild() const override { return nullptr; }
    QAccessibleInterface* childAt(int, int) const override { return nullptr; }
    QAccessibleInterface* parent() const override { return m_w ? QAccessible::queryAccessibleInterface(m_w) : nullptr; }
    QAccessibleInterface* child(int) const override { return nullptr; }
    int childCount() const override { return 0; }
    int indexOfChild(const QAccessibleInterface*) const override { return -1; }
    QString text(QAccessible::Text t) const override
    {
        auto* s = src();
        if (!s || m_i >= s->a11yCount()) return {};
        if (t == QAccessible::Name) return s->a11yName(m_i);
        if (t == QAccessible::Description) return s->a11yDescription(m_i);
        return {};
    }
    void setText(QAccessible::Text, const QString&) override {}
    QRect rect() const override
    {
        auto* s = src();
        if (!s || m_i >= s->a11yCount()) return {};
        const QRect r = s->a11yRect(m_i);
        return QRect(m_w->mapToGlobal(r.topLeft()), r.size());
    }
    QAccessible::Role role() const override { auto* s = src(); return s ? s->a11yItemRole(m_i) : QAccessible::ListItem; }
    QAccessible::State state() const override
    {
        QAccessible::State st;
        auto* s = src();
        if (!s || m_i >= s->a11yCount()) { st.invalid = true; return st; }
        st.focusable = true;
        st.selectable = true;
        st.selected = s->a11ySelected(m_i);
        st.focused = m_w->hasFocus() && s->a11yFocus() == m_i;
        st.offscreen = !m_w->visibleRegion().intersects(s->a11yRect(m_i));
        return st;
    }
    void* interface_cast(QAccessible::InterfaceType t) override
    {
        return t == QAccessible::ActionInterface ? static_cast<QAccessibleActionInterface*>(this) : nullptr;
    }
    QStringList actionNames() const override { return { pressAction() }; }
    void doAction(const QString& a) override
    {
        if (auto* s = src(); s && a == pressAction() && m_i < s->a11yCount()) s->a11yActivate(m_i);
    }
    QStringList keyBindingsForAction(const QString&) const override { return {}; }

    int index() const { return m_i; }

private:
    A11yItemSource* src() const { return m_w ? sourceOf(m_w.data()) : nullptr; }
    QPointer<QWidget> m_w;
    int m_i;
};

QAccessibleInterface* itemIface(QWidget* w, int i)
{
    auto& ids = registry()[w];
    if (ids.isEmpty())
        QObject::connect(w, &QObject::destroyed, qApp, [w]() {
            const auto ids = registry().take(w);
            for (QAccessible::Id id : ids) if (id) QAccessible::deleteAccessibleInterface(id);
        });
    if (ids.size() <= i) ids.resize(i + 1, 0);
    if (!ids.at(i)) ids[i] = QAccessible::registerAccessibleInterface(new ItemIface(w, i));
    return QAccessible::accessibleInterface(ids.at(i));
}

class ItemsIface : public QAccessibleWidget {
public:
    explicit ItemsIface(QWidget* w) : QAccessibleWidget(w, sourceOf(w)->a11yRole()) {}
    int childCount() const override { return src() ? src()->a11yCount() : 0; }
    QAccessibleInterface* child(int i) const override
    {
        return (i >= 0 && i < childCount()) ? itemIface(widget(), i) : nullptr;
    }
    int indexOfChild(const QAccessibleInterface* c) const override
    {
        auto* it = dynamic_cast<const ItemIface*>(c);
        return it && it->parent() && it->parent()->object() == widget() ? it->index() : -1;
    }
    QAccessibleInterface* focusChild() const override
    {
        if (!widget()->hasFocus() || !src()) return nullptr;
        const int f = src()->a11yFocus();
        return f >= 0 && f < childCount() ? child(f) : nullptr;
    }
    QAccessibleInterface* childAt(int x, int y) const override
    {
        if (!src()) return nullptr;
        const QPoint p = widget()->mapFromGlobal(QPoint(x, y));
        for (int i = 0; i < childCount(); ++i)
            if (src()->a11yRect(i).contains(p)) return child(i);
        return nullptr;
    }

private:
    A11yItemSource* src() const { return sourceOf(widget()); }
};

QAccessibleInterface* itemFactory(const QString&, QObject* o)
{
    return sourceOf(o) ? new ItemsIface(static_cast<QWidget*>(o)) : nullptr;
}
} // namespace

void A11y::installItemFactory()
{
    static bool done = false;
    if (done) return;
    done = true;
    QAccessible::installFactory(itemFactory);
}

void A11y::itemFocused(QWidget* w, int index)
{
    if (!w || index < 0 || !QAccessible::isActive()) return;
    QAccessibleEvent sel(w, QAccessible::Selection);
    sel.setChild(index);
    QAccessible::updateAccessibility(&sel);
    if (w->hasFocus()) {
        QAccessibleEvent ev(w, QAccessible::Focus);
        ev.setChild(index);
        QAccessible::updateAccessibility(&ev);
    }
}

void A11y::itemsChanged(QWidget* w)
{
    if (!w) return;
    // Os itens mudaram de lugar ou de número: as interfaces antigas apontam pro índice, então descarta.
    const auto ids = registry().take(w);
    for (QAccessible::Id id : ids) if (id) QAccessible::deleteAccessibleInterface(id);
    if (QAccessible::isActive()) {
        QAccessibleEvent ev(w, QAccessible::ObjectReorder);
        QAccessible::updateAccessibility(&ev);
    }
}

// ---------------------------------------------------------------- leitor ligado + anúncio
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

bool A11y::screenReaderOn()
{
    if (qEnvironmentVariableIsSet("QENNA_A11Y_FORCE_SR")) return true;
#ifdef Q_OS_WIN
    BOOL on = FALSE;
    return SystemParametersInfoW(SPI_GETSCREENREADER, 0, &on, 0) && on;
#else
    return QAccessible::isActive();
#endif
}

void A11y::speechLog(const QString& line)
{
    const QString file = qEnvironmentVariable("QENNA_A11Y_SPEECH");
    if (file.isEmpty()) return;
    QFile f(file);
    if (f.open(QIODevice::Append | QIODevice::Text)) QTextStream(&f) << line << Qt::endl;
}

void A11y::announce(QWidget* w, const QString& text)
{
    if (!w || text.trimmed().isEmpty()) return;
    speechLog(QStringLiteral("ANUNCIO: ") + text);
    if (!QAccessible::isActive()) return;
    QAccessibleAnnouncementEvent ev(w, text);
    QAccessible::updateAccessibility(&ev);
}
