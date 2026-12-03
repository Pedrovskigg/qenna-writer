#include "CriadorNearTools.h"

#include "CriadorGalaxy.h"
#include "CriadorStrip.h"
#include "CriadorStripArt.h"
#include "FlowLayout.h"
#include "galaxy/GalaxyGlobe.h"
#include "galaxy/GalaxyStructures.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace galaxy;
using namespace strip;
using GK = GalaxyWorld::Kind;

namespace {
const char* const FORMS[] = { "cidade", "roda", "estaleiro", "base", "cilindro", "telescopio", "forte", "posto", "farol", "frota", "portal", "halo", "anelOrbital" };
const char* const I_PEN = "M4 20l1-4L16 5l3 3L8 19zM14 7l3 3";
const char* const I_X = "M7 7l10 10M17 7L7 17";
const QColor MUTED(0xac, 0xa6, 0x9a), HOVER(0x36, 0x35, 0x31);
AstroSwatch::Ink darkInk() { return { MUTED, ACC, HOVER }; }
QString modelName(const char* f)
{
    const StructDef* d = structOf(f);
    return d ? QCoreApplication::translate("galaxy::Catalog", d->name) : QString();
}

// Uma linha da lista: o ícone, o nome, e o lápis e o ✕ que aparecem com o mouse em cima.
class ToolRow : public QWidget {
public:
    ToolRow(const QPixmap& icon, const QString& name, bool on, bool del, QWidget* parent) : QWidget(parent), m_icon(icon), m_name(name), m_on(on), m_del(del)
    {
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        setFixedHeight(36);
        setToolTip(name);
    }
    std::function<void()> pick, rename, drop;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool hov = underMouse();
        if (m_on || hov) { p.setPen(Qt::NoPen); p.setBrush(m_on ? al(ACC, .17) : HOVER); p.drawRoundedRect(rect(), 8, 8); }
        p.drawPixmap(QPointF(6, 6), m_icon);
        const int right = m_on || hov ? width() - (m_del ? 60 : 34) : width() - 8;
        QFont f = font();
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(INK);
        p.drawText(QRect(38, 0, right - 38, height()), Qt::AlignVCenter | Qt::AlignLeft, QFontMetrics(f).elidedText(m_name, Qt::ElideRight, right - 38));
        if (!(m_on || hov)) return;
        const double dpr = devicePixelRatioF();
        const QRect a = penRect(), b = xRect();
        p.drawImage(QRectF(a.center().x() - 7, a.center().y() - 7, 15, 15), svgStroke(I_PEN, 15, a.contains(m_at) ? HOT : MUTED, dpr));
        if (m_del) p.drawImage(QRectF(b.center().x() - 7, b.center().y() - 7, 15, 15), svgStroke(I_X, 15, b.contains(m_at) ? HOT : MUTED, dpr));
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        m_at = e->position().toPoint();
        setToolTip(penRect().contains(m_at) ? NearTools::tr("Renomear") : m_del && xRect().contains(m_at) ? NearTools::tr("Tirar") : m_name);
        update();
    }
    void leaveEvent(QEvent*) override { m_at = QPoint(-1, -1); update(); }
    void enterEvent(QEnterEvent*) override { update(); }
    void mousePressEvent(QMouseEvent* e) override { m_down = e->button() == Qt::LeftButton; }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        const QPoint at = e->position().toPoint();
        if (!m_down || !rect().contains(at)) return;
        m_down = false;
        const auto fn = penRect().contains(at) ? rename : m_del && xRect().contains(at) ? drop : pick;   // a cópia: a linha pode morrer dentro
        if (fn) fn();
    }
    void mouseDoubleClickEvent(QMouseEvent*) override { m_down = false; const auto fn = rename; if (fn) fn(); }

private:
    QRect penRect() const { return QRect(width() - (m_del ? 56 : 30), 4, 26, 28); }
    QRect xRect() const { return QRect(width() - 30, 4, 26, 28); }
    QPixmap m_icon;
    QString m_name;
    bool m_on, m_del, m_down = false;
    QPoint m_at { -1, -1 };
};
} // namespace

// ---------------------------------------------------------------- amostras

AstroSwatch::AstroSwatch(const QPixmap& pm, const QString& text, bool on, const Ink& ink, QWidget* parent) : QAbstractButton(parent), m_pm(pm), m_on(on), m_ink(ink)
{
    setText(text);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
}
QSize AstroSwatch::sizeHint() const { return text().isEmpty() ? QSize(36, 36) : QSize(70, 92); }
void AstroSwatch::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF r = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
    if (m_on) { p.setPen(QPen(m_ink.accent, 1)); p.setBrush(al(m_ink.accent, .17)); p.drawRoundedRect(r, 9, 9); }
    else if (underMouse()) { p.setPen(Qt::NoPen); p.setBrush(m_ink.hover); p.drawRoundedRect(r, 9, 9); }
    if (text().isEmpty()) { p.drawPixmap(QRectF(r.center().x() - 14, r.center().y() - 14, 28, 28), m_pm, QRectF(m_pm.rect())); return; }
    p.drawPixmap(QRectF(r.center().x() - 23, 6, 46, 46), m_pm, QRectF(m_pm.rect()));
    QFont f = font();
    f.setPixelSize(12);
    p.setFont(f);
    p.setPen(m_on ? m_ink.accent : m_ink.text);
    p.drawText(QRectF(1, 54, width() - 2, height() - 54), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text());
}
QWidget* worldSwatches(GalaxyWorld* world, Globes* globes, const QString& key, const AstroSwatch::Ink& ink, QWidget* parent)
{
    auto* box = new QWidget(parent);
    auto* fl = new FlowLayout(box, 3);
    const Body* b = world->bodyOf(key);
    if (!b) return box;
    const bool moon = world->kindOf(key) == GK::Moon;
    for (const Type t : GalaxyWorld::worldTypes(moon)) {
        const Body* sample = GalaxyWorld::sampleBody(t);
        if (!sample) continue;
        auto* s = new AstroSwatch(QPixmap::fromImage(globes->ball(*sample, 28, parent->devicePixelRatioF())), QString(), b->type == t, ink, box);
        s->setFixedSize(36, 36);
        s->setToolTip(GalaxyWorld::typeName(t));
        // depois do clique: a troca refaz quem está em volta da amostra
        QObject::connect(s, &QAbstractButton::clicked, world, [world, key, t]() { QTimer::singleShot(0, world, [world, key, t]() { world->setType(key, t); }); });
        fl->addWidget(s);
    }
    if (!moon && !isArtificial(b->type)) {
        auto* r = new QToolButton(box);
        r->setObjectName(QStringLiteral("crSwText"));
        r->setText(NearTools::tr("Anéis"));
        r->setCheckable(true);
        r->setChecked(b->rings != nullptr);
        r->setCursor(Qt::PointingHandCursor);
        r->setFocusPolicy(Qt::NoFocus);
        r->setFixedHeight(36);
        r->setToolTip(b->rings ? NearTools::tr("Tirar os anéis") : NearTools::tr("Pôr anéis"));
        QObject::connect(r, &QAbstractButton::clicked, world, [world, key]() { QTimer::singleShot(0, world, [world, key]() { world->toggleRings(key); }); });
        fl->addWidget(r);
    }
    return box;
}

// ---------------------------------------------------------------- o painel

NearTools::NearTools(GalaxyWorld* world, Globes* globes, StripView* view) : QWidget(view), m_world(world), m_globes(globes), m_strip(view)
{
    setObjectName(QStringLiteral("crNearTools"));
    setAttribute(Qt::WA_NoMousePropagation);
    setCursor(Qt::ArrowCursor);
    setStyleSheet(QStringLiteral(
        "#crNearTools QWidget{background:transparent;color:#ece9e1;}"
        "#crNearTools QLabel{border:0;padding:0;}"
        "#crNearTools QLabel#ntTitle{font-size:16px;font-weight:600;}"
        "#crNearTools QLabel#ntSub{font-size:14px;font-weight:600;color:#d97757;}"
        "#crNearTools QLabel#ntNote{font-size:13px;color:#aca69a;}"
        "#crNearTools QToolButton#ntClose{border:0;color:#aca69a;font-size:15px;padding:2px 6px;} #crNearTools QToolButton#ntClose:hover{color:#f3b39b;}"
        "#crNearTools QPushButton#ntBtn{background:#363531;border:1px solid rgba(236,233,225,0.18);border-radius:8px;padding:6px 12px;font-size:14px;color:#ece9e1;}"
        "#crNearTools QPushButton#ntBtn:hover{border-color:#d97757;}"
        "#crNearTools QPushButton#ntAdd{background:transparent;border:1px dashed rgba(236,233,225,0.28);border-radius:9px;padding:6px 12px;font-size:14px;color:#aca69a;}"
        "#crNearTools QPushButton#ntAdd:hover{border-color:#d97757;color:#ece9e1;} #crNearTools QPushButton#ntAdd:checked{border-color:#d97757;color:#d97757;}"
        "#crNearTools QToolButton#crSwText{border:1px solid rgba(236,233,225,0.18);border-radius:9px;padding:0 10px;font-size:13px;color:#ece9e1;}"
        "#crNearTools QToolButton#crSwText:hover{background:#363531;} #crNearTools QToolButton#crSwText:checked{border-color:#d97757;background:rgba(217,119,87,0.17);}"
        "#crNearTools QLineEdit#ntName{background:#1c1b19;border:1px solid #d97757;border-radius:6px;color:#ffffff;font-size:15px;padding:2px 5px;selection-background-color:rgba(217,119,87,0.45);selection-color:#ffffff;}"
        "#crNearTools QScrollArea{border:0;}"
        "#crNearTools QScrollBar:vertical{background:transparent;width:8px;margin:0;} #crNearTools QScrollBar::handle:vertical{background:rgba(236,233,225,0.22);border-radius:3px;min-height:24px;margin:0 1px;}"
        "#crNearTools QScrollBar::add-line,#crNearTools QScrollBar::sub-line{height:0;} #crNearTools QScrollBar::add-page,#crNearTools QScrollBar::sub-page{background:transparent;}"
        "#crNearTools QSlider{min-height:22px;}"
        "#crNearTools QSlider::groove:horizontal{height:4px;background:rgba(236,233,225,0.18);border-radius:2px;}"
        "#crNearTools QSlider::sub-page:horizontal{background:#d97757;border-radius:2px;}"
        "#crNearTools QSlider::handle:horizontal{background:#ece9e1;border:0;width:14px;height:14px;margin:-5px 0;border-radius:7px;}"));
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(1, 8, 3, 8);
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    v->addWidget(m_scroll);
    view->installEventFilter(this);
    hide();
}
void NearTools::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(236, 233, 225, 46), 1));
    p.setBrush(QColor(30, 30, 29, 251));
    p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 14, 14);
}
QString NearTools::signature(const QString& sel) const
{
    const QString w = m_strip->mainWorld(), s = m_strip->sysShown();
    QStringList q { m_strip->tool(), m_strip->place(), sel, w, s, m_ren };
    const auto look = [&](const QString& k) {
        const Body* b = m_world->bodyOf(k);
        const Build* d = m_world->buildOf(k);
        q << k << m_world->label(k)
          << (b ? QStringLiteral("%1:%2:%3:%4").arg(int(b->type)).arg(b->look.seed).arg(b->texRev).arg(b->rings != nullptr) : d ? QString::fromStdString(d->type) : QString());
    };
    if (!w.isEmpty()) { look(w); for (const QString& k : m_world->children(w)) look(k); }
    else if (!s.isEmpty()) { q << m_world->starName(s) << m_world->label(s); for (const QString& k : m_world->children(s)) look(k); }
    return q.join(QLatin1Char('\x1f'));
}
void NearTools::sync(const QString& sel)
{
    if (!m_strip->toolsShown()) {
        if (!isHidden()) { endRename(true); m_world->commit(); hide(); }
        m_sel = sel;
        m_sig.clear();
        return;
    }
    m_sel = sel;
    if (signature(sel) != m_sig) { rebuild(sel); m_sig = signature(sel); }
    place();
    if (isHidden()) { show(); raise(); }
}
void NearTools::place()
{
    if (!m_in) return;
    const int W = 270, room = qMax(140, m_strip->height() - 256);
    m_in->layout()->activate();
    const int want = qMax(m_in->layout()->totalHeightForWidth(W - 4), m_in->layout()->totalMinimumSize().height());
    setGeometry(122, 180, W, qMin(room, want + 18));
}
bool NearTools::eventFilter(QObject* o, QEvent* e)
{
    if (o == m_strip && e->type() == QEvent::Resize && !isHidden()) place();
    if (m_edit && o == m_edit) {
        if (e->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) { e->accept(); return true; }
        if (e->type() == QEvent::KeyPress) {
            const int k = static_cast<QKeyEvent*>(e)->key();
            if (k == Qt::Key_Escape) { endRename(false); return true; }
            if (k == Qt::Key_Return || k == Qt::Key_Enter) { endRename(true); return true; }
        }
        if (e->type() == QEvent::FocusOut && static_cast<QFocusEvent*>(e)->reason() != Qt::PopupFocusReason) {
            // guarda já, e refaz depois que o clique que tirou o foco chegar onde ia
            const QString key = m_ren, t = m_edit->text().trimmed();
            m_edit->removeEventFilter(this);
            m_edit = nullptr;
            m_ren.clear();
            if (!t.isEmpty() && t != m_world->label(key)) emit renamed(key, t);
            QTimer::singleShot(120, this, [this]() { if (!isHidden()) sync(m_sel); });
            return false;
        }
    }
    return QWidget::eventFilter(o, e);
}
bool NearTools::lists(const QString& key) const
{
    const QString t = m_strip->tool();
    switch (m_world->kindOf(key)) {
    case GK::Moon: return t == QLatin1String("luas");
    case GK::Build: return t == QLatin1String("obras");
    case GK::Place: return t == QLatin1String("lugares");
    case GK::Planet: return t == QLatin1String("mundos");
    default: return false;
    }
}
void NearTools::startRename(const QString& key)
{
    if (isHidden()) return;
    if (!m_ren.isEmpty()) endRename(true);
    m_ren = key;
    m_sig.clear();
    sync(m_sel);
}
void NearTools::endRename(bool keep)
{
    if (m_ren.isEmpty()) return;
    const QString key = m_ren;
    QString t;
    if (m_edit) {
        t = m_edit->text().trimmed();
        m_edit->removeEventFilter(this);
        m_edit = nullptr;
    }
    m_ren.clear();
    m_strip->setFocus();
    if (keep && !t.isEmpty() && t != m_world->label(key)) emit renamed(key, t);
    QTimer::singleShot(0, this, [this]() { if (!isHidden()) sync(m_sel); });
}

QWidget* NearTools::row(const QString& key, bool del, bool on, const QString& text)
{
    const QPixmap icon = m_strip->pixmapOf(key, 24);
    if (m_ren == key) {
        auto* w = new QWidget(m_in);
        w->setFixedHeight(36);
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(6, 2, 4, 2);
        h->setSpacing(8);
        auto* ic = new QLabel(w);
        ic->setPixmap(icon);
        ic->setFixedSize(24, 24);
        h->addWidget(ic);
        m_edit = new QLineEdit(text.isNull() ? m_world->label(key) : text, w);
        m_edit->setObjectName(QStringLiteral("ntName"));
        m_edit->setMaxLength(80);
        m_edit->installEventFilter(this);
        h->addWidget(m_edit, 1);
        return w;
    }
    auto* r = new ToolRow(icon, m_world->label(key), on, del, m_in);
    // o refazer do painel vem depois do clique: a linha não morre dentro dele
    const auto later = [this](std::function<void()> fn) { QTimer::singleShot(0, this, fn); };
    r->pick = [this, key, later]() { later([this, key]() { emit picked(key); }); };
    r->rename = [this, key, later]() { later([this, key]() { startRename(key); }); };
    r->drop = [this, key, later]() { later([this, key]() { emit removeAsked(key); }); };
    return r;
}
QWidget* NearTools::sizeRow(const QString& key)
{
    auto* w = new QWidget(m_in);
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 8, 0, 0);
    v->setSpacing(2);
    auto* l = new QLabel(w);
    l->setObjectName(QStringLiteral("ntNote"));
    const auto show = [l](int val) { l->setText(NearTools::tr("Tamanho: %1%").arg(val)); };
    auto* s = new QSlider(Qt::Horizontal, w);
    s->setObjectName(QStringLiteral("ntSize"));
    s->setRange(50, 260);
    s->setSingleStep(5);
    s->setPageStep(20);
    s->setValue(int(std::lround(m_world->sizeOf(key) * 100)));
    show(s->value());
    v->addWidget(l);
    v->addWidget(s);
    auto* idle = new QTimer(s);
    idle->setSingleShot(true);
    idle->setInterval(500);
    connect(idle, &QTimer::timeout, m_world, &GalaxyWorld::commit);
    connect(s, &QSlider::valueChanged, this, [this, key, show, idle, s](int val) {
        show(val);
        m_world->beginLiveOnce(key);
        m_world->liveSize(key, val / 100.0);
        m_strip->update();
        if (!s->isSliderDown()) idle->start();   // rodinha e teclado: grava quando parar
    });
    connect(s, &QSlider::sliderReleased, m_world, [this, idle]() { idle->stop(); m_world->commit(); });
    return w;
}

void NearTools::rebuild(const QString& sel)
{
    const QString t = m_strip->tool(), w = m_strip->mainWorld(), s = m_strip->sysShown();
    const int keep = m_in && m_in->property("tool").toString() == t ? m_scroll->verticalScrollBar()->value() : 0;
    // refeito no meio de um nome: o que já foi digitado continua
    QString typed;
    int cursor = -1;
    if (m_edit) {
        if (m_in->property("ren").toString() == m_ren) { typed = m_edit->text(); cursor = m_edit->cursorPosition(); if (typed.isNull()) typed = QStringLiteral(""); }
        m_edit->removeEventFilter(this);
        m_edit = nullptr;
    }
    if (QWidget* old = m_scroll->takeWidget()) { old->hide(); old->deleteLater(); }
    m_in = new QWidget;
    m_in->setProperty("tool", t);
    m_in->setProperty("ren", m_ren);
    auto* v = new QVBoxLayout(m_in);
    v->setContentsMargins(13, 6, 13, 6);
    v->setSpacing(0);
    const auto title = [&](const QString& text) {
        auto* h = new QHBoxLayout;
        h->setContentsMargins(0, 0, 0, 6);
        auto* l = new QLabel(text, m_in);
        l->setObjectName(QStringLiteral("ntTitle"));
        l->setTextFormat(Qt::PlainText);
        l->setWordWrap(true);
        h->addWidget(l, 1);
        auto* x = new QToolButton(m_in);
        x->setObjectName(QStringLiteral("ntClose"));
        x->setText(QStringLiteral("✕"));
        x->setToolTip(tr("Fechar"));
        x->setCursor(Qt::PointingHandCursor);
        x->setFocusPolicy(Qt::NoFocus);
        connect(x, &QToolButton::clicked, this, [this]() { QTimer::singleShot(0, this, [this]() { m_strip->setTool(QString()); }); });
        h->addWidget(x, 0, Qt::AlignTop);
        v->addLayout(h);
    };
    const auto sub = [&](const QString& text) {
        auto* l = new QLabel(text, m_in);
        l->setObjectName(QStringLiteral("ntSub"));
        l->setTextFormat(Qt::PlainText);
        l->setWordWrap(true);
        l->setContentsMargins(0, 12, 0, 4);
        v->addWidget(l);
    };
    const auto note = [&](const QString& text) {
        auto* l = new QLabel(text, m_in);
        l->setObjectName(QStringLiteral("ntNote"));
        l->setTextFormat(Qt::PlainText);
        l->setWordWrap(true);
        l->setContentsMargins(0, 10, 0, 0);
        v->addWidget(l);
    };
    const auto button = [&](const QString& text, const char* name, std::function<void()> fn) {
        auto* h = new QHBoxLayout;
        h->setContentsMargins(0, 8, 0, 0);
        auto* b = new QPushButton(text, m_in);
        b->setObjectName(QString::fromLatin1(name));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, [this, fn]() { QTimer::singleShot(0, this, fn); });
        h->addWidget(b);
        h->addStretch(1);
        v->addLayout(h);
        return b;
    };
    const auto kidsOf = [&](const QString& k, GK kind) {
        QStringList out;
        for (const QString& c : m_world->children(k)) if (m_world->kindOf(c) == kind) out << c;
        return out;
    };
    const auto rows = [&](const QStringList& keys, bool del) { for (const QString& k : keys) v->addWidget(row(k, del, k == sel, typed)); };

    if (t == QLatin1String("tipo") && !w.isEmpty()) {
        const QString b = m_world->isWorld(sel) ? sel : w;
        title(tr("Aparência de %1").arg(m_world->label(b)));
        v->addWidget(worldSwatches(m_world, m_globes, b, darkInk(), m_in));
        button(tr("Outra cara"), "ntBtn", [this, b]() { m_world->newFace(b); });
        note(tr("Mesmo tipo, outro desenho: continentes, nuvens e cores novos."));
    } else if (t == QLatin1String("luas") && !w.isEmpty()) {
        title(tr("Luas"));
        rows(kidsOf(w, GK::Moon), true);
        button(tr("+ Lua"), "ntAdd", [this, w]() { emit addAsked(int(GK::Moon), w); });
        if (m_world->kindOf(sel) == GK::Moon && sel != w) {
            sub(m_world->label(sel));
            v->addWidget(worldSwatches(m_world, m_globes, sel, darkInk(), m_in));
            v->addWidget(sizeRow(sel));
            button(tr("Ver esta lua de perto"), "ntBtn", [this, sel]() { emit focusAsked(sel); });
        }
        note(tr("Arraste a lua pra mudar a órbita."));
    } else if (t == QLatin1String("obras") && !w.isEmpty()) {
        const bool cur = m_world->kindOf(sel) == GK::Build;
        title(tr("Construções"));
        rows(kidsOf(w, GK::Build), true);
        if (cur) v->addWidget(sizeRow(sel));
        sub(cur ? tr("Modelo") : tr("Escolha e clique na órbita"));
        auto* grid = new QGridLayout;
        grid->setSpacing(4);
        const Build* have = cur ? m_world->buildOf(sel) : nullptr;
        int i = 0;
        for (const char* f : FORMS) {
            const QString form = QString::fromLatin1(f);
            auto* c = new AstroSwatch(QPixmap::fromImage(m_globes->model(f, 91, 46, devicePixelRatioF())), modelName(f), m_strip->place() == form || (have && have->type == f), darkInk(), m_in);
            c->setFixedHeight(92);
            c->setToolTip(modelName(f));
            connect(c, &QAbstractButton::clicked, this, [this, form, cur, sel]() {
                QTimer::singleShot(0, this, [this, form, cur, sel]() {
                    if (cur) m_world->setModel(sel, form.toStdString());
                    else m_strip->setPlace(m_strip->place() == form ? QString() : form);
                });
            });
            grid->addWidget(c, i / 3, i % 3);
            i++;
        }
        for (int c = 0; c < 3; c++) grid->setColumnStretch(c, 1);
        v->addLayout(grid);
        if (cur) button(tr("Pôr outra"), "ntBtn", [this, w]() { emit picked(w); });
        note(tr("Arraste uma construção pra mudar a órbita."));
    } else if (t == QLatin1String("lugares") && !w.isEmpty()) {
        title(tr("Lugares"));
        rows(kidsOf(w, GK::Place), true);
        const bool arm = m_strip->place() == QLatin1String("lugar");
        auto* b = button(arm ? tr("Clique no mundo…") : tr("+ Lugar no mundo"), "ntAdd", [this, arm]() { m_strip->setPlace(arm ? QString() : QStringLiteral("lugar")); });
        b->setCheckable(true);
        b->setChecked(arm);
        note(tr("Arraste o alfinete pra mudar de lugar."));
    } else if (t == QLatin1String("estrela") && !s.isEmpty()) {
        title(tr("Estrela de %1").arg(m_world->label(s)));
        auto* box = new QWidget(m_in);
        auto* fl = new FlowLayout(box, 3);
        const System* y = m_world->systemOf(s);
        for (const StarKind k : GalaxyWorld::starKinds()) {
            const bool on = y && y->stars.size() == 1 && y->stars[0].kind == k;
            auto* b = new AstroSwatch(QPixmap::fromImage(m_globes->starBall(GalaxyWorld::kindColor(k), 28, devicePixelRatioF())), QString(), on, darkInk(), box);
            b->setFixedSize(36, 36);
            b->setToolTip(GalaxyWorld::starKindName(k));
            connect(b, &QAbstractButton::clicked, this, [this, s, k]() { QTimer::singleShot(0, this, [this, s, k]() { m_world->setStar(s, k); }); });
            fl->addWidget(b);
        }
        v->addWidget(box);
        note(tr("%1. Muda a luz e a temperatura de todos os mundos.").arg(m_world->starName(s)));
    } else if (t == QLatin1String("mundos") && !s.isEmpty()) {
        title(tr("Planetas"));
        rows(kidsOf(s, GK::Planet), false);
        button(tr("+ Planeta"), "ntAdd", [this, s]() { emit addAsked(int(GK::Planet), s); });
        note(tr("Arraste um planeta pra trocar a ordem das órbitas."));
    }
    v->addStretch(1);
    m_scroll->setWidget(m_in);
    m_in->show();
    place();
    layout()->activate();
    m_scroll->verticalScrollBar()->setValue(keep);
    if (m_edit) {
        QPointer<QLineEdit> ed = m_edit;
        const auto grab = [this, ed, cursor]() {
            if (!ed || ed != m_edit) return;
            if (!ed->hasFocus()) ed->setFocus();
            m_scroll->ensureWidgetVisible(ed, 0, 20);
        };
        m_edit->setFocus();
        if (cursor < 0) m_edit->selectAll();
        else m_edit->setCursorPosition(cursor);
        QTimer::singleShot(0, this, grab);   // se quem chamou ainda estava mostrando o painel
    }
}
