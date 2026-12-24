#include "TrechoPopup.h"

#include "Theme.h"

#include <QEnterEvent>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayoutItem>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>

namespace {
constexpr int kWidth = 260;
constexpr int kCloseDelayMs = 280;
constexpr int kGap = 8;
}

TrechoPopup::TrechoPopup(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("trechoPopup"));
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setAttribute(Qt::WA_Hover, true);
    setFocusPolicy(Qt::NoFocus);
    setProperty("qennaNoRestore", true);
    setFixedWidth(kWidth);

    m_root = new QVBoxLayout(this);
    m_root->setContentsMargins(6, 6, 6, 6);
    m_root->setSpacing(1);

    auto* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(18);
    shadow->setColor(QColor(0, 0, 0, 150));
    shadow->setOffset(0, 3);
    setGraphicsEffect(shadow);

    m_closeTimer = new QTimer(this);
    m_closeTimer->setSingleShot(true);
    m_closeTimer->setInterval(kCloseDelayMs);
    connect(m_closeTimer, &QTimer::timeout, this, [this]() { hide(); m_id.clear(); });

    applyTheme();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &TrechoPopup::applyTheme);
    hide();
}

void TrechoPopup::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(R"(
        QFrame#trechoPopup { background: %1; border: 1px solid %2; border-radius: @radius-panel; }
        QLabel#tpHead { color: %4; font-size: 11px; padding: 4px 8px 4px 8px; }
        QLabel#tpNote { color: %4; font-size: 11px; padding: 2px 8px 6px 8px; }
        QFrame#tpSep { background: %2; max-height: 1px; min-height: 1px; margin: 4px 4px; }
        QPushButton#tpRow {
            color: %3; background: transparent; border: none; border-radius: @radius-control;
            text-align: left; padding: 7px 8px; font-size: 13px;
        }
        QPushButton#tpRow:hover { background: %5; }
        QPushButton#tpChip {
            color: %3; background: transparent; border: 1px solid %6; border-radius: 12px;
            padding: 4px 10px; font-size: 12px;
        }
        QPushButton#tpChip:hover { background: %5; }
        QPushButton#tpChip[on="true"] { color: %7; border-color: %7; }
        QLabel#tpSwitch { color: %4; font-size: 12px; }
    )")).arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textPrimary(), Theme::textMuted(),
             Theme::hoverOverlay(), Theme::subtleBorder(), Theme::accentDefault()));
}

void TrechoPopup::clear()
{
    while (QLayoutItem* it = m_root->takeAt(0)) {
        if (QWidget* w = it->widget()) { w->hide(); w->deleteLater(); }
        if (QLayout* l = it->layout()) {
            while (QLayoutItem* c = l->takeAt(0)) { if (c->widget()) { c->widget()->hide(); c->widget()->deleteLater(); } delete c; }
        }
        delete it;
    }
}

void TrechoPopup::addHead(const QString& text)
{
    auto* l = new QLabel(text, this);
    l->setObjectName(QStringLiteral("tpHead"));
    m_root->addWidget(l);
}

void TrechoPopup::addNote(const QString& text)
{
    auto* l = new QLabel(text, this);
    l->setObjectName(QStringLiteral("tpNote"));
    l->setWordWrap(true);
    m_root->addWidget(l);
}

void TrechoPopup::addSeparator()
{
    auto* f = new QFrame(this);
    f->setObjectName(QStringLiteral("tpSep"));
    m_root->addWidget(f);
}

void TrechoPopup::addRow(const QString& text, Action a, int arg, bool toggle, bool on)
{
    auto* b = new QPushButton(this);
    b->setObjectName(QStringLiteral("tpRow"));
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    if (toggle) {
        auto* h = new QHBoxLayout(b);
        h->setContentsMargins(8, 0, 10, 0);
        auto* t = new QLabel(text, b);
        t->setAttribute(Qt::WA_TransparentForMouseEvents);
        t->setStyleSheet(QStringLiteral("color: %1; font-size: 13px;").arg(Theme::textPrimary()));
        auto* sw = new QLabel(on ? tr("Sim") : tr("Não"), b);
        sw->setObjectName(QStringLiteral("tpSwitch"));
        sw->setAttribute(Qt::WA_TransparentForMouseEvents);
        if (on) sw->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(Theme::accentDefault()));
        h->addWidget(t);
        h->addStretch(1);
        h->addWidget(sw);
        b->setMinimumHeight(32);
    } else {
        b->setText(text);
    }
    connect(b, &QPushButton::clicked, this, [this, a, arg]() {
        const QString id = m_id;
        if (a != ToggleCount && a != SwitchVersion) { hide(); m_id.clear(); }
        emit actionRequested(id, a, arg);
    });
    m_root->addWidget(b);
}

void TrechoPopup::showIncerto(const QString& id, bool countWords, const QRect& anchorGlobal)
{
    clear();
    m_id = id;
    addHead(tr("Não sei se fica"));
    addRow(tr("Ler a cena sem este trecho"), ReadWithout);
    addRow(tr("Contar nas palavras"), ToggleCount, 0, true, countWords);
    addSeparator();
    addRow(tr("Fica: tirar a marca"), Keep);
    addRow(tr("Sai: tirar do texto"), Cut);
    applyTheme();
    place(anchorGlobal);
    cancelClose();
    show();
}

void TrechoPopup::showReescrita(const QString& id, int versions, int current, const QRect& anchorGlobal)
{
    clear();
    m_id = id;
    addHead(tr("Em reescrita"));
    auto* chips = new QWidget(this);
    auto* flow = new QHBoxLayout(chips);
    flow->setContentsMargins(6, 2, 6, 6);
    flow->setSpacing(5);
    // até 4 pílulas por linha (regra do app): passa disso, vira "‹ 3 de 6 ›"
    if (versions <= 3) {
        for (int i = 0; i < versions; ++i) {
            auto* c = new QPushButton(i == 0 ? tr("Original") : tr("Versão %1").arg(i + 1), chips);
            c->setObjectName(QStringLiteral("tpChip"));
            c->setProperty("on", i == current);
            c->setCursor(Qt::PointingHandCursor);
            c->setFocusPolicy(Qt::NoFocus);
            connect(c, &QPushButton::clicked, this, [this, i]() { emit actionRequested(m_id, SwitchVersion, i); });
            flow->addWidget(c);
        }
    } else {
        auto* prev = new QPushButton(QStringLiteral("‹"), chips);
        auto* label = new QLabel(current == 0 ? tr("Original") : tr("Versão %1 de %2").arg(current + 1).arg(versions), chips);
        auto* next = new QPushButton(QStringLiteral("›"), chips);
        for (QPushButton* b : { prev, next }) {
            b->setObjectName(QStringLiteral("tpChip"));
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
        }
        label->setObjectName(QStringLiteral("tpSwitch"));
        connect(prev, &QPushButton::clicked, this, [this, current, versions]() {
            emit actionRequested(m_id, SwitchVersion, (current + versions - 1) % versions); });
        connect(next, &QPushButton::clicked, this, [this, current, versions]() {
            emit actionRequested(m_id, SwitchVersion, (current + 1) % versions); });
        flow->addWidget(prev);
        flow->addWidget(label, 1, Qt::AlignCenter);
        flow->addWidget(next);
    }
    if (versions <= 3) {
        auto* add = new QPushButton(tr("+ Nova"), chips);
        add->setObjectName(QStringLiteral("tpChip"));
        add->setCursor(Qt::PointingHandCursor);
        add->setFocusPolicy(Qt::NoFocus);
        connect(add, &QPushButton::clicked, this, [this]() {
            const QString id = m_id; hide(); m_id.clear(); emit actionRequested(id, NewVersion, 0); });
        flow->addWidget(add);
    }
    flow->addStretch(1);
    m_root->addWidget(chips);
    addNote(tr("As outras versões ficam guardadas."));
    if (versions > 3) addRow(tr("+ Nova versão"), NewVersion);
    addSeparator();
    addRow(tr("Ficar com esta versão"), PickVersion);
    applyTheme();
    place(anchorGlobal);
    cancelClose();
    show();
}

void TrechoPopup::place(const QRect& a)
{
    adjustSize();
    const QSize ps = size();
    QPoint pos(a.left(), a.bottom() + kGap);
    if (const QScreen* screen = QGuiApplication::screenAt(a.center())) {
        const QRect avail = screen->availableGeometry();
        if (pos.y() + ps.height() > avail.bottom()) pos.setY(a.top() - ps.height() - kGap);
        pos.setX(qBound(avail.left() + 4, pos.x(), avail.right() - ps.width() - 4));
    }
    move(pos);
}

void TrechoPopup::scheduleClose()
{
    if (isVisible()) m_closeTimer->start();
}

void TrechoPopup::cancelClose()
{
    m_closeTimer->stop();
}

void TrechoPopup::enterEvent(QEnterEvent* event)
{
    cancelClose();
    QFrame::enterEvent(event);
}

void TrechoPopup::leaveEvent(QEvent* event)
{
    scheduleClose();
    QFrame::leaveEvent(event);
}
