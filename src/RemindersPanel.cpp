#include "RemindersPanel.h"

#include "RemindersStore.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QDateTime>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

namespace {
constexpr int kPanelWidth = 380;
constexpr int kMargin = 12;
constexpr int kMinH = 110;
constexpr int kHeaderH = 44;
constexpr qint64 kHour = 3600LL * 1000;
constexpr qint64 kDay = 24 * kHour;

const char* kIcoTrash = R"(<path d="M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"/>)";
const char* kIcoClock = R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 7.5V12l3 2"/>)";

QIcon strokeIcon(const char* body, const QColor& c, int px)
{
    const QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"%1\" "
                                       "stroke-width=\"1.7\" stroke-linecap=\"round\" stroke-linejoin=\"round\">%2</svg>")
                            .arg(c.name(), QString::fromUtf8(body));
    QSvgRenderer r(svg.toUtf8());
    QPixmap pm(QSize(px, px) * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    r.render(&p, QRectF(0, 0, px, px));
    return QIcon(pm);
}

QColor col(const QString& s) { return Theme::toColor(s); }

// A bolinha de marcar, desenhada aqui (a caixinha do Windows saía errada nos temas).
class Ring : public QAbstractButton {
public:
    Ring(bool done, bool ghost, QWidget* parent) : QAbstractButton(parent), m_done(done), m_ghost(ghost)
    {
        setFixedSize(22, 22);
        setCursor(ghost ? Qt::IBeamCursor : Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_Hover);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QColor ink = col(Theme::textPrimary()), mut = col(Theme::textMuted());
        const QRectF r(3.5, 3.5, 15, 15);
        if (m_ghost) {
            QPen pen(mut, 1.3, Qt::DashLine);
            p.setOpacity(0.55);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(r);
            return;
        }
        if (m_done) {
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            p.drawEllipse(r);
            const QColor mark = ink.lightness() > 128 ? QColor(0x1d, 0x1b, 0x19) : QColor(0xf4, 0xef, 0xe6);
            QPen pen(mark, 1.6);
            pen.setCapStyle(Qt::RoundCap);
            pen.setJoinStyle(Qt::RoundJoin);
            p.setPen(pen);
            QPainterPath ck;
            ck.moveTo(7.6, 11.2); ck.lineTo(10.2, 13.6); ck.lineTo(14.6, 8.6);
            p.drawPath(ck);
            return;
        }
        p.setPen(QPen(underMouse() ? ink : mut, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(r);
    }

private:
    bool m_done, m_ghost;
};

// O texto do lembrete: uma linha, cortada com reticências; riscado nos Feitos.
class TextCell : public QWidget {
public:
    TextCell(const QString& text, bool done, bool muted, QWidget* parent)
        : QWidget(parent), m_text(text), m_done(done), m_muted(muted)
    {
        setMinimumWidth(40);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setToolTip(text);
    }
    std::function<void()> onClick;
    QSize sizeHint() const override { return QSize(120, fontMetrics().height() + 6); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        QFont f = font();
        f.setStrikeOut(m_done);
        p.setFont(f);
        p.setPen(col(m_done || m_muted ? Theme::textMuted() : Theme::textPrimary()));
        const QString t = QFontMetrics(f).elidedText(m_text, Qt::ElideRight, width());
        p.drawText(rect(), Qt::AlignVCenter | Qt::AlignLeft, t);
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && onClick) { onClick(); return; }
        QWidget::mousePressEvent(e);
    }

private:
    QString m_text;
    bool m_done, m_muted;
};

// Linha que acende o ícone da lixeira só com o mouse em cima.
class HoverRow : public QWidget {
public:
    using QWidget::QWidget;
    std::function<void(bool)> onHover;

protected:
    void enterEvent(QEnterEvent* e) override { if (onHover) onHover(true); QWidget::enterEvent(e); }
    void leaveEvent(QEvent* e) override { if (onHover) onHover(false); QWidget::leaveEvent(e); }
};

QString weekdayShort(int dow)   // 1 = segunda ... 7 = domingo (Qt)
{
    switch (dow) {
    case 1: return RemindersPanel::tr("seg");
    case 2: return RemindersPanel::tr("ter");
    case 3: return RemindersPanel::tr("qua");
    case 4: return RemindersPanel::tr("qui");
    case 5: return RemindersPanel::tr("sex");
    case 6: return RemindersPanel::tr("sáb");
    default: return RemindersPanel::tr("dom");
    }
}

QString whenText(qint64 t)
{
    if (t <= 0) return {};
    const QDateTime dt = QDateTime::fromMSecsSinceEpoch(t);
    const QString hm = dt.toString(QStringLiteral("HH:mm"));
    const qint64 dd = QDate::currentDate().daysTo(dt.date());
    if (dd == 0) return RemindersPanel::tr("hoje, %1").arg(hm);
    if (dd == 1) return RemindersPanel::tr("amanhã, %1").arg(hm);
    if (dd > 1 && dd < 7) return weekdayShort(dt.date().dayOfWeek()) + QStringLiteral(", ") + hm;
    //: formato curto da data de um lembrete (dia/mês); em inglês, MM/dd
    return dt.toString(RemindersPanel::tr("dd/MM")) + QStringLiteral(", ") + hm;
}

qint64 atTime(int dayOffset, int minutes)
{
    QDateTime d(QDate::currentDate().addDays(dayOffset), QTime(minutes / 60, minutes % 60));
    return d.toMSecsSinceEpoch();
}
} // namespace

RemindersPanel::RemindersPanel(RemindersStore* store, QWidget* parent)
    : QWidget(parent)
    , m_store(store)
{
    setObjectName(QStringLiteral("remindersPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    buildUi();
    applyTheme();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &RemindersPanel::applyTheme);
    if (m_store) connect(m_store, &RemindersStore::changed, this, [this]() { if (isVisible()) refresh(); });
    if (parent) parent->installEventFilter(this);
    hide();
}

void RemindersPanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_header = new QWidget(this);
    m_header->setObjectName(QStringLiteral("rmHeader"));
    m_header->setFixedHeight(kHeaderH);
    auto* hl = new QHBoxLayout(m_header);
    hl->setContentsMargins(18, 0, 8, 0);
    hl->setSpacing(4);
    m_title = new QLabel(tr("Lembretes"), m_header);
    m_title->setObjectName(QStringLiteral("rmTitle"));
    hl->addWidget(m_title);
    hl->addStretch(1);
    // os três pontinhos: Feitos e Lixeira moram aqui (só aparecem quando chamados)
    m_moreBtn = new QToolButton(m_header);
    m_moreBtn->setObjectName(QStringLiteral("rmHeadBtn"));
    m_moreBtn->setText(QStringLiteral("···"));
    m_moreBtn->setCursor(Qt::PointingHandCursor);
    m_moreBtn->setToolTip(tr("Feitos e lixeira"));
    m_moreBtn->setFixedSize(28, 28);
    m_moreBtn->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(m_moreBtn);
    connect(menu, &QMenu::aboutToShow, this, [this, menu]() {
        menu->clear();
        const int nd = m_store ? int(m_store->completed().size()) : 0;
        const int nt = m_store ? int(m_store->trashed().size()) : 0;
        QAction* a = menu->addAction(tr("Feitos (%1)").arg(nd));
        a->setCheckable(true);
        a->setChecked(m_showDone);
        connect(a, &QAction::triggered, this, [this](bool on) { m_showDone = on; refresh(); });
        QAction* b = menu->addAction(tr("Lixeira (%1)").arg(nt));
        b->setCheckable(true);
        b->setChecked(m_showTrash);
        connect(b, &QAction::triggered, this, [this](bool on) { m_showTrash = on; refresh(); });
    });
    m_moreBtn->setMenu(menu);
    hl->addWidget(m_moreBtn);
    m_closeBtn = new QToolButton(m_header);
    m_closeBtn->setObjectName(QStringLiteral("rmHeadBtn"));
    m_closeBtn->setText(QStringLiteral("×"));
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setToolTip(tr("Fechar"));
    m_closeBtn->setFixedSize(28, 28);
    connect(m_closeBtn, &QToolButton::clicked, this, &RemindersPanel::closePanel);
    hl->addWidget(m_closeBtn);
    m_header->setToolTip(tr("Arraste pra mover · duplo clique volta pro lugar"));
    m_header->installEventFilter(this);
    m_title->installEventFilter(this);
    root->addWidget(m_header);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_body = new QWidget(m_scroll);
    m_body->setObjectName(QStringLiteral("rmBody"));
    m_list = new QVBoxLayout(m_body);
    m_list->setContentsMargins(0, 0, 0, 10);
    m_list->setSpacing(0);
    m_scroll->setWidget(m_body);
    root->addWidget(m_scroll, 1);

    // o Desfazer, embaixo (some sozinho)
    m_undoBar = new QFrame(this);
    m_undoBar->setObjectName(QStringLiteral("rmUndo"));
    auto* ul = new QHBoxLayout(m_undoBar);
    ul->setContentsMargins(18, 6, 10, 6);
    m_undoMsg = new QLabel(m_undoBar);
    m_undoMsg->setObjectName(QStringLiteral("rmUndoMsg"));
    ul->addWidget(m_undoMsg, 1);
    auto* undoBtn = new QToolButton(m_undoBar);
    undoBtn->setObjectName(QStringLiteral("rmLink"));
    undoBtn->setText(tr("Desfazer"));
    undoBtn->setCursor(Qt::PointingHandCursor);
    connect(undoBtn, &QToolButton::clicked, this, [this]() {
        auto fn = m_undo;
        m_undo = nullptr;
        m_undoBar->hide();
        if (fn) fn();
        fitHeight();
    });
    ul->addWidget(undoBtn);
    m_undoBar->hide();
    root->addWidget(m_undoBar);
    m_undoTimer = new QTimer(this);
    m_undoTimer->setSingleShot(true);
    m_undoTimer->setInterval(6000);
    connect(m_undoTimer, &QTimer::timeout, this, [this]() { m_undo = nullptr; m_undoBar->hide(); fitHeight(); });
}

void RemindersPanel::showUndo(const QString& message, std::function<void()> undo)
{
    m_undo = std::move(undo);
    m_undoMsg->setText(message);
    m_undoBar->show();
    m_undoTimer->start();
    fitHeight();
}

// ---- a lista ----

void RemindersPanel::refresh()
{
    // quem chama pode ser um botão da própria lista: refaz depois que o clique terminar
    if (m_rebuildQueued) return;
    m_rebuildQueued = true;
    QTimer::singleShot(0, this, [this]() { m_rebuildQueued = false; rebuildList(); });
}

void RemindersPanel::rebuildList()
{
    if (!m_list) return;
    const int scrollY = m_scroll->verticalScrollBar() ? m_scroll->verticalScrollBar()->value() : 0;
    while (QLayoutItem* it = m_list->takeAt(0)) {
        if (QWidget* w = it->widget()) { w->hide(); w->deleteLater(); }
        delete it;
    }
    m_list->addSpacing(2);
    if (m_store) {
        QVector<Reminder> act = m_store->active();
        std::stable_sort(act.begin(), act.end(), [](const Reminder& a, const Reminder& b) {
            if ((a.dueAt > 0) != (b.dueAt > 0)) return a.dueAt > 0;
            if (a.dueAt > 0) return a.dueAt < b.dueAt;
            return a.createdAt < b.createdAt;
        });
        for (const Reminder& r : act) {
            m_list->addWidget(makeRow(r.id, false, false));
            if (m_whenFor == r.id) m_list->addWidget(makeWhenPicker(r.id, r.dueAt));
        }
    }
    m_list->addWidget(makeNewRow());
    if (m_whenFor == QLatin1String("new")) m_list->addWidget(makeWhenPicker(QStringLiteral("new"), m_newDue));

    auto section = [this](const QString& title) {
        auto* l = new QLabel(title.toUpper(), m_body);
        l->setObjectName(QStringLiteral("rmSec"));
        m_list->addWidget(l);
    };
    auto empty = [this](const QString& text) {
        auto* l = new QLabel(text, m_body);
        l->setObjectName(QStringLiteral("rmEmpty"));
        m_list->addWidget(l);
    };
    if (m_showDone && m_store) {
        section(tr("Feitos"));
        QVector<Reminder> d = m_store->completed();
        std::sort(d.begin(), d.end(), [](const Reminder& a, const Reminder& b) { return a.completedAt > b.completedAt; });
        if (d.isEmpty()) empty(tr("Nada feito ainda."));
        for (const Reminder& r : d) m_list->addWidget(makeRow(r.id, true, false));
    }
    if (m_showTrash && m_store) {
        section(tr("Lixeira"));
        QVector<Reminder> t = m_store->trashed();
        std::sort(t.begin(), t.end(), [](const Reminder& a, const Reminder& b) { return a.trashedAt > b.trashedAt; });
        if (t.isEmpty()) empty(tr("Vazia."));
        for (const Reminder& r : t) m_list->addWidget(makeRow(r.id, false, true));
    }
    m_list->addStretch(1);
    // filho recém-posto num pai visível só aparece no próximo giro do laço, e escondido não conta
    // na altura da lista: mostra agora, senão o painel nasce baixo e com barra de rolagem
    for (int i = 0; i < m_list->count(); ++i)
        if (QWidget* w = m_list->itemAt(i)->widget()) w->show();
    m_list->activate();
    fitHeight();
    QTimer::singleShot(0, this, [this, scrollY]() { fitHeight(); if (m_scroll->verticalScrollBar()) m_scroll->verticalScrollBar()->setValue(scrollY); });
}

QWidget* RemindersPanel::makeRow(const QString& id, bool done, bool trashed)
{
    const Reminder* r = m_store ? m_store->findById(id) : nullptr;
    auto* row = new HoverRow(m_body);
    row->setObjectName(QStringLiteral("rmRow"));
    row->setAttribute(Qt::WA_StyledBackground, true);
    row->setAttribute(Qt::WA_Hover, true);
    auto* hl = new QHBoxLayout(row);
    hl->setContentsMargins(14, 4, 10, 4);
    hl->setSpacing(8);
    if (!r) return row;
    const QString text = r->text;
    const qint64 due = r->dueAt;

    if (trashed) {
        auto* cell = new TextCell(text, false, true, row);
        hl->addSpacing(4);
        hl->addWidget(cell, 1);
        auto* rest = new QToolButton(row);
        rest->setObjectName(QStringLiteral("rmLink"));
        rest->setText(tr("Restaurar"));
        rest->setCursor(Qt::PointingHandCursor);
        connect(rest, &QToolButton::clicked, this, [this, id]() { if (m_store) m_store->restore(id); });
        hl->addWidget(rest);
        return row;
    }

    auto* ring = new Ring(done, false, row);
    ring->setToolTip(done ? tr("Voltar pra fazer") : tr("Feito"));
    connect(ring, &QAbstractButton::clicked, this, [this, id, done, text]() {
        if (!m_store) return;
        if (done) { m_store->uncomplete(id); return; }
        if (m_whenFor == id) { m_whenFor.clear(); m_pickerOpen = false; }
        m_store->complete(id);
        showUndo(tr("Feito: %1").arg(QFontMetrics(m_undoMsg->font()).elidedText(text, Qt::ElideRight, 220)),
                 [this, id]() { if (m_store) m_store->uncomplete(id); });
    });
    hl->addWidget(ring);

    if (!done && m_editing == id) {
        auto* ed = new QLineEdit(text, row);
        ed->setObjectName(QStringLiteral("rmEdit"));
        hl->addWidget(ed, 1);
        auto finish = [this, ed, id](bool keep) {
            if (ed->property("rmDone").toBool()) return;
            ed->setProperty("rmDone", true);
            if (keep && m_store) m_store->setText(id, ed->text());
            m_editing.clear();
            refresh();
        };
        connect(ed, &QLineEdit::editingFinished, this, [finish]() { finish(true); });
        ed->installEventFilter(this);   // Esc desiste (eventFilter)
        QTimer::singleShot(0, ed, [ed]() { ed->setFocus(); ed->selectAll(); });
    } else {
        auto* cell = new TextCell(text, done, false, row);
        if (!done) {
            cell->setCursor(Qt::IBeamCursor);
            cell->onClick = [this, id]() { m_editing = id; refresh(); };
        }
        hl->addWidget(cell, 1);
    }

    if (!done && due > 0) {
        auto* tm = new QToolButton(row);
        tm->setObjectName(QStringLiteral("rmTime"));
        tm->setText(whenText(due));
        tm->setCursor(Qt::PointingHandCursor);
        tm->setToolTip(tr("Mudar a hora"));
        tm->setProperty("late", due < QDateTime::currentMSecsSinceEpoch());
        connect(tm, &QToolButton::clicked, this, [this, id, due]() {
            const bool same = m_whenFor == id;
            m_whenFor = same ? QString() : id;
            m_pickerOpen = false;
            const QDateTime dt = QDateTime::fromMSecsSinceEpoch(due);
            m_pickDay = int(qBound(qint64(0), QDate::currentDate().daysTo(dt.date()), qint64(6)));
            m_pickMin = dt.time().hour() * 60 + dt.time().minute();
            refresh();
        });
        hl->addWidget(tm);
    }

    // sem hora: o reloginho (como a lixeira, só com o mouse em cima)
    QToolButton* clock = nullptr;
    if (!done && due == 0) {
        clock = new QToolButton(row);
        clock->setObjectName(QStringLiteral("rmIcon"));
        clock->setFixedSize(24, 24);
        clock->setIconSize(QSize(15, 15));
        clock->setCursor(Qt::PointingHandCursor);
        clock->setToolTip(tr("Pôr uma hora"));
        connect(clock, &QToolButton::clicked, this, [this, id]() {
            m_whenFor = m_whenFor == id ? QString() : id;
            m_pickerOpen = false;
            m_pickDay = 0;
            m_pickMin = 21 * 60;
            refresh();
        });
        hl->addWidget(clock);
    }
    auto* bin = new QToolButton(row);
    bin->setObjectName(QStringLiteral("rmIcon"));
    bin->setFixedSize(24, 24);
    bin->setIconSize(QSize(15, 15));
    bin->setCursor(Qt::PointingHandCursor);
    bin->setToolTip(tr("Mandar pra lixeira"));
    connect(bin, &QToolButton::clicked, this, [this, id]() {
        if (!m_store) return;
        if (m_whenFor == id) { m_whenFor.clear(); m_pickerOpen = false; }
        if (m_editing == id) m_editing.clear();
        m_store->trash(id);
        showUndo(tr("Foi pra lixeira"), [this, id]() { if (m_store) m_store->restore(id); });
    });
    hl->addWidget(bin);
    const bool keepClock = m_whenFor == id;
    row->onHover = [bin, clock, keepClock](bool on) {
        const QColor c = col(Theme::textMuted());
        bin->setIcon(on ? strokeIcon(kIcoTrash, c, 15) : QIcon());
        if (clock) clock->setIcon(on || keepClock ? strokeIcon(kIcoClock, c, 15) : QIcon());
    };
    row->onHover(false);
    return row;
}

QWidget* RemindersPanel::makeNewRow()
{
    auto* row = new QWidget(m_body);
    row->setObjectName(QStringLiteral("rmNewRow"));
    auto* hl = new QHBoxLayout(row);
    hl->setContentsMargins(14, 4, 10, 4);
    hl->setSpacing(8);
    auto* ring = new Ring(false, true, row);
    hl->addWidget(ring);
    if (!m_newOpen) {
        auto* ghost = new QLabel(tr("Novo lembrete"), row);
        ghost->setObjectName(QStringLiteral("rmGhost"));
        ghost->setCursor(Qt::IBeamCursor);
        ghost->setMinimumHeight(26);
        ghost->setProperty("rmOpenNew", true);
        ghost->installEventFilter(this);
        ring->setProperty("rmOpenNew", true);
        connect(ring, &QAbstractButton::clicked, this, [this]() { m_newOpen = true; refresh(); });
        hl->addWidget(ghost, 1);
        return row;
    }
    auto* ed = new QLineEdit(m_newText, row);
    ed->setObjectName(QStringLiteral("rmNew"));
    ed->setPlaceholderText(tr("Lembrar de…"));
    ed->setProperty("rmNewEdit", true);
    ed->installEventFilter(this);
    connect(ed, &QLineEdit::textChanged, this, [this](const QString& t) { m_newText = t; });
    connect(ed, &QLineEdit::returnPressed, this, [this, ed]() {
        const QString t = ed->text().trimmed();
        if (t.isEmpty() || !m_store) return;
        const qint64 due = m_newDue;
        m_newText.clear();
        m_newDue = 0;
        if (m_whenFor == QLatin1String("new")) { m_whenFor.clear(); m_pickerOpen = false; }
        m_store->add(t, due, due > 0);   // o store avisa e a lista se refaz, com a linha nova aberta de novo
    });
    hl->addWidget(ed, 1);
    if (m_newDue > 0) {
        auto* tm = new QToolButton(row);
        tm->setObjectName(QStringLiteral("rmTime"));
        tm->setText(whenText(m_newDue));
        tm->setCursor(Qt::PointingHandCursor);
        connect(tm, &QToolButton::clicked, this, [this]() { m_whenFor = m_whenFor == QLatin1String("new") ? QString() : QStringLiteral("new"); m_pickerOpen = false; refresh(); });
        hl->addWidget(tm);
    }
    auto* clock = new QToolButton(row);
    clock->setObjectName(QStringLiteral("rmIcon"));
    clock->setFixedSize(24, 24);
    clock->setIconSize(QSize(15, 15));
    clock->setIcon(strokeIcon(kIcoClock, col(Theme::textMuted()), 15));
    clock->setCursor(Qt::PointingHandCursor);
    clock->setToolTip(tr("Quando"));
    connect(clock, &QToolButton::clicked, this, [this]() {
        m_whenFor = m_whenFor == QLatin1String("new") ? QString() : QStringLiteral("new");
        m_pickerOpen = false;
        m_pickDay = 0;
        m_pickMin = 21 * 60;
        refresh();
    });
    hl->addWidget(clock);
    if (isVisible() && m_editing.isEmpty())
        QTimer::singleShot(0, ed, [ed]() { ed->setFocus(); ed->setCursorPosition(ed->text().size()); });
    return row;
}

// As escolhas de hora, só quando chamadas: quatro rápidas e, em "Outro dia…", a semana e a hora.
QWidget* RemindersPanel::makeWhenPicker(const QString& id, qint64 current)
{
    auto* box = new QWidget(m_body);
    box->setObjectName(QStringLiteral("rmWhen"));
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(44, 2, 14, 10);
    v->setSpacing(8);

    auto apply = [this, id](qint64 due) {
        if (id == QLatin1String("new")) m_newDue = due;
        else if (m_store) m_store->setDue(id, due, due > 0);
        m_whenFor.clear();
        m_pickerOpen = false;
        refresh();
    };

    auto* pills = new QHBoxLayout();
    pills->setSpacing(6);
    struct Quick { QString label; std::function<qint64()> at; };
    const QList<Quick> quick = {
        { tr("Em 1 h"), []() {
              const qint64 step = 5 * 60 * 1000;
              return ((QDateTime::currentMSecsSinceEpoch() + kHour + step - 1) / step) * step; } },
        { tr("À noite"), []() {
              const qint64 t = atTime(0, 21 * 60);
              return t > QDateTime::currentMSecsSinceEpoch() ? t : atTime(1, 21 * 60); } },
        { tr("Amanhã"), []() { return atTime(1, 9 * 60); } },
    };
    for (const Quick& q : quick) {
        auto* b = new QPushButton(q.label, box);
        b->setObjectName(QStringLiteral("rmPill"));
        b->setCursor(Qt::PointingHandCursor);
        auto at = q.at;
        connect(b, &QPushButton::clicked, this, [apply, at]() { apply(at()); });
        pills->addWidget(b);
    }
    auto* other = new QPushButton(tr("Outro dia…"), box);
    other->setObjectName(QStringLiteral("rmPill"));
    other->setCheckable(true);
    other->setChecked(m_pickerOpen);
    other->setCursor(Qt::PointingHandCursor);
    connect(other, &QPushButton::clicked, this, [this]() { m_pickerOpen = !m_pickerOpen; refresh(); });
    pills->addWidget(other);
    pills->addStretch(1);
    v->addLayout(pills);

    if (m_pickerOpen) {
        auto* days = new QHBoxLayout();
        days->setSpacing(4);
        for (int i = 0; i < 7; ++i) {
            const QDate d = QDate::currentDate().addDays(i);
            const QString top = i == 0 ? tr("hoje") : weekdayShort(d.dayOfWeek());
            auto* b = new QPushButton(top + QLatin1Char('\n') + QString::number(d.day()), box);
            b->setObjectName(QStringLiteral("rmDay"));
            b->setCheckable(true);
            b->setChecked(m_pickDay == i);
            b->setCursor(Qt::PointingHandCursor);
            connect(b, &QPushButton::clicked, this, [this, i]() { m_pickDay = i; refresh(); });
            days->addWidget(b, 1);
        }
        v->addLayout(days);

        auto* stepper = new QWidget(box);
        stepper->setProperty("rmStepper", true);
        stepper->installEventFilter(this);
        auto* sl = new QHBoxLayout(stepper);
        sl->setContentsMargins(0, 0, 0, 0);
        sl->setSpacing(8);
        auto* minus = new QPushButton(QStringLiteral("−"), stepper);
        minus->setObjectName(QStringLiteral("rmStep"));
        minus->setFixedSize(28, 26);
        minus->setCursor(Qt::PointingHandCursor);
        auto* clock = new QLabel(QStringLiteral("%1:%2").arg(m_pickMin / 60, 2, 10, QLatin1Char('0')).arg(m_pickMin % 60, 2, 10, QLatin1Char('0')), stepper);
        clock->setObjectName(QStringLiteral("rmClock"));
        auto* plus = new QPushButton(QStringLiteral("+"), stepper);
        plus->setObjectName(QStringLiteral("rmStep"));
        plus->setFixedSize(28, 26);
        plus->setCursor(Qt::PointingHandCursor);
        auto step = [this](int n) { m_pickMin = ((m_pickMin + n) % 1440 + 1440) % 1440; refresh(); };
        connect(minus, &QPushButton::clicked, this, [step]() { step(-15); });
        connect(plus, &QPushButton::clicked, this, [step]() { step(15); });
        sl->addWidget(minus);
        sl->addWidget(clock);
        sl->addWidget(plus);
        sl->addStretch(1);
        auto* ok = new QPushButton(tr("Pronto"), stepper);
        ok->setObjectName(QStringLiteral("rmPill"));
        ok->setCheckable(true);
        ok->setChecked(true);
        ok->setCursor(Qt::PointingHandCursor);
        connect(ok, &QPushButton::clicked, this, [this, apply]() { apply(atTime(m_pickDay, m_pickMin)); });
        sl->addWidget(ok);
        stepper->setToolTip(tr("A roda do mouse também muda a hora"));
        v->addWidget(stepper);
    }
    if (current > 0) {
        auto* clear = new QToolButton(box);
        clear->setObjectName(QStringLiteral("rmLink"));
        clear->setText(tr("Tirar a hora"));
        clear->setCursor(Qt::PointingHandCursor);
        connect(clear, &QToolButton::clicked, this, [apply]() { apply(0); });
        auto* l = new QHBoxLayout();
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(clear);
        l->addStretch(1);
        v->addLayout(l);
    }
    return box;
}

void RemindersPanel::fitHeight()
{
    QWidget* p = parentWidget();
    if (!p || !m_body || !m_body->layout()) return;
    const int top = m_topInset + kMargin;
    const int avail = qMax(kMinH, p->height() - top - kMargin);
    int h = kHeaderH + m_body->layout()->sizeHint().height() + 2;
    if (m_undoBar && m_undoBar->isVisible()) h += m_undoBar->sizeHint().height();
    h = qBound(kMinH, h, avail);
    if (height() != h) resize(width() > 0 ? width() : kPanelWidth, h);
    if (m_userPlaced) clampToParent();
}

// ---- abrir, fechar, lugar ----

void RemindersPanel::togglePanel()
{
    if (isPanelOpen()) closePanel();
    else openPanel();
}

void RemindersPanel::openPanel()
{
    applyTheme();
    m_newOpen = false;
    m_whenFor.clear();
    m_pickerOpen = false;
    m_editing.clear();
    ancorRight();
    show();
    raise();
    rebuildList();
}

void RemindersPanel::closePanel()
{
    hide();
}

void RemindersPanel::ancorRight()
{
    QWidget* p = parentWidget();
    if (!p) return;
    if (width() != kPanelWidth) resize(kPanelWidth, qMax(height(), kMinH));
    fitHeight();
    if (m_userPlaced) { clampToParent(); m_positioned = true; return; }
    move(p->width() - width() - kMargin - m_rightInset, m_topInset + kMargin);
    m_positioned = true;
}

void RemindersPanel::clampToParent()
{
    QWidget* p = parentWidget();
    if (!p) return;
    move(qBound(0, x(), qMax(0, p->width() - width())), qBound(0, y(), qMax(0, p->height() - height())));
}

void RemindersPanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_positioned) ancorRight();
}

bool RemindersPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        if (isVisible()) {
            if (m_userPlaced) { fitHeight(); clampToParent(); }
            else ancorRight();
        }
        return QWidget::eventFilter(watched, event);
    }
    // o "Novo lembrete" apagado: um clique vira linha de escrever
    if (watched->property("rmOpenNew").toBool() && event->type() == QEvent::MouseButtonPress) {
        m_newOpen = true;
        refresh();
        return true;
    }
    // a hora no "Outro dia…": a roda do mouse anda de 15 em 15 minutos
    if (watched->property("rmStepper").toBool() && event->type() == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(event);
        const int d = we->angleDelta().y();
        if (d != 0) {
            m_pickMin = ((m_pickMin + (d > 0 ? 15 : -15)) % 1440 + 1440) % 1440;
            refresh();
        }
        return true;
    }
    if (event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            // Esc na edição de um lembrete: desiste sem mudar
            if (auto* ed = qobject_cast<QLineEdit*>(watched); ed && ed->objectName() == QLatin1String("rmEdit")) {
                ed->setProperty("rmDone", true);
                m_editing.clear();
                refresh();
                return true;
            }
            // Esc na linha nova vazia: ela volta a ser "Novo lembrete"
            if (auto* ed = qobject_cast<QLineEdit*>(watched); ed && ed->property("rmNewEdit").toBool()) {
                if (ed->text().isEmpty()) {
                    m_newOpen = false;
                    if (m_whenFor == QLatin1String("new")) { m_whenFor.clear(); m_pickerOpen = false; }
                    m_newDue = 0;
                    refresh();
                } else {
                    ed->clear();
                }
                return true;
            }
        }
    }

    if (watched == m_header || watched == m_title) {
        auto* me = static_cast<QMouseEvent*>(event);
        switch (event->type()) {
        case QEvent::MouseButtonDblClick:
            if (me->button() == Qt::LeftButton) { m_dragging = false; m_userPlaced = false; ancorRight(); return true; }
            break;
        case QEvent::MouseButtonPress:
            if (me->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragStartGlobal = me->globalPosition().toPoint();
                m_dragStartPos = pos();
                return true;
            }
            break;
        case QEvent::MouseMove:
            if (m_dragging) {
                QPoint np = m_dragStartPos + (me->globalPosition().toPoint() - m_dragStartGlobal);
                if (QWidget* p = parentWidget()) {
                    np.setX(qBound(0, np.x(), qMax(0, p->width() - width())));
                    np.setY(qBound(0, np.y(), qMax(0, p->height() - height())));
                }
                if (np != pos()) { move(np); m_userPlaced = true; }
                return true;
            }
            break;
        case QEvent::MouseButtonRelease:
            m_dragging = false;
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void RemindersPanel::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(R"(
        #remindersPanel {
            background: %1;
            border: 1px solid %2;
            border-radius: @radius-panel;
        }
        #remindersPanel QScrollArea { background: transparent; border: none; }
        #remindersPanel QScrollArea > QWidget > QWidget { background: transparent; }
        #rmTitle { color: %3; font-size: 15px; font-weight: 600; }
        #rmHeadBtn {
            color: %4; border: none; background: transparent;
            font-size: 16px; border-radius: @radius-control;
        }
        #rmHeadBtn:hover { background: %7; color: %5; }
        #rmHeadBtn::menu-indicator { image: none; width: 0; }
        #rmRow { background: transparent; }
        #rmRow:hover { background: %9; }
        #rmTime {
            color: %4; background: transparent; border: none;
            font-size: 12px; padding: 2px 4px; border-radius: @radius-control;
        }
        #rmTime:hover { color: %3; background: %7; }
        #rmTime[late="true"] { color: {danger}; }
        #rmIcon { background: transparent; border: none; border-radius: @radius-control; }
        #rmIcon:hover { background: %7; }
        #rmGhost { color: %4; font-size: 13px; }
        #rmGhost:hover { color: %3; }
        #rmNew, #rmEdit {
            color: %3; background: transparent; border: none;
            border-bottom: 1px solid {line}; padding: 3px 0; font-size: 13px;
            selection-background-color: %8;
        }
        #rmNew:focus, #rmEdit:focus { border-bottom-color: %3; }
        #rmPill {
            color: %3; background: transparent; border: 1px solid {line};
            border-radius: 11px; padding: 3px 10px; font-size: 12px;
        }
        #rmPill:hover { border-color: %4; }
        #rmPill:checked { background: %3; color: {bg}; border-color: %3; }
        #rmDay {
            color: %3; background: transparent; border: 1px solid {line};
            border-radius: 8px; padding: 3px 0; font-size: 11px;
        }
        #rmDay:hover { border-color: %4; }
        #rmDay:checked { background: %3; color: {bg}; border-color: %3; }
        #rmStep {
            color: %3; background: transparent; border: 1px solid {line};
            border-radius: @radius-control; font-size: 14px;
        }
        #rmStep:hover { border-color: %4; background: %7; }
        #rmClock { color: %3; font-size: 15px; font-family: 'Cascadia Mono','Consolas',monospace; }
        #rmSec { color: %4; font-size: 10px; letter-spacing: 1px; padding: 12px 18px 3px 18px; }
        #rmEmpty { color: %4; font-size: 12px; padding: 2px 18px 6px 18px; }
        #rmLink {
            color: %4; background: transparent; border: none;
            border-radius: @radius-control; padding: 3px 6px; font-size: 12px;
        }
        #rmLink:hover { background: %7; color: %3; }
        #rmUndo { background: transparent; border-top: 1px solid {line}; }
        #rmUndoMsg { color: %3; font-size: 12px; }
    )"))
        .arg(Theme::panelBackground(), Theme::borderStrong(), Theme::textPrimary(), Theme::textMuted(),
             Theme::textBright(), Theme::inputBackground(), Theme::hoverStrong(), Theme::accentDefault(),
             Theme::hoverOverlay())
        // passou de 9 cores: o resto vai por nome (o %10 em diante caía na vaga errada)
        .replace(QStringLiteral("{danger}"), Theme::accentDanger())
        .replace(QStringLiteral("{line}"), Theme::subtleBorder())
        .replace(QStringLiteral("{bg}"), Theme::panelBackground()));
    if (isVisible()) refresh();
}
