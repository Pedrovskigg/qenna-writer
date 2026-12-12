#include "MesaRecentes.h"

#include "IconUtils.h"
#include "Theme.h"

#include <QApplication>
#include <QDateTime>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QSet>
#include <QSettings>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QSvgRenderer>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// O idioma do app, que pode não ser o do Windows.
QLocale deskLocale()
{
    const QString code = QSettings().value(QStringLiteral("app/language")).toString();
    return code.isEmpty() ? QLocale() : QLocale(code);
}

enum { RowRole = Qt::UserRole + 1, WhenRole, SubRole, QuoteRole, KindRole };

QFont rowFont(const QWidget* w, qreal px, int weight = QFont::Normal)
{
    QFont f = w->font();
    f.setPixelSize(qRound(px));
    f.setWeight(QFont::Weight(weight));
    return f;
}

QFont quoteFont()
{
    QFont f(QStringLiteral("Alegreya"));
    f.setPixelSize(15);
    f.setItalic(true);
    return f;
}

QPixmap kindIcon(const QString& kind, qreal dpr)
{
    QPixmap pm(QSize(qRound(17 * dpr), qRound(17 * dpr)));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    static const QSet<QString> worldly = { QStringLiteral("fac"), QStringLiteral("esp"), QStringLiteral("rel"), QStringLiteral("lang") };
    const QString file = worldly.contains(kind) ? QStringLiteral("world") : kind == QStringLiteral("sequence") ? QStringLiteral("chapter") : kind;
    QSvgRenderer r(QStringLiteral(":/icons/mesa/%1.svg").arg(file));
    r.render(&p, QRectF(0, 0, 17, 17));
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(QRectF(0, 0, 17, 17), MesaRecentes::kindColor(kind));
    return pm;
}

// Texto em até duas linhas, com reticências na segunda. Devolve a altura.
qreal twoLines(QPainter* p, const QString& text, const QFont& f, const QRectF& box, const QColor& ink)
{
    const QFontMetricsF fm(f);
    const qreal lh = qCeil(fm.height() * 1.04);
    QTextLayout lay(text, f);
    QTextOption opt;
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    lay.setTextOption(opt);
    lay.beginLayout();
    int lines = 0;
    qreal y = box.top();
    while (lines < 2) {
        QTextLine ln = lay.createLine();
        if (!ln.isValid()) break;
        ln.setLineWidth(box.width());
        const int start = ln.textStart();
        if (p) {
            p->setFont(f);
            p->setPen(ink);
            const bool last = lines == 1 && start + ln.textLength() < text.size();
            const QString s = last ? fm.elidedText(text.mid(start), Qt::ElideRight, box.width())
                                   : text.mid(start, ln.textLength()).trimmed();
            p->drawText(QRectF(box.left(), y, box.width(), lh), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, s);
        }
        y += lh;
        ++lines;
    }
    lay.endLayout();
    return qMax(1, lines) * lh;
}

class RecentDelegate : public QStyledItemDelegate
{
public:
    explicit RecentDelegate(QListView* v) : QStyledItemDelegate(v), m_v(v) {}

    qreal whenWidth(const QModelIndex& ix) const
    {
        return QFontMetricsF(rowFont(m_v, 12)).horizontalAdvance(ix.data(WhenRole).toString());
    }
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& ix) const override
    {
        const int w = m_v->viewport()->width();
        if (ix.data(RowRole).toInt() < 0) return QSize(w, 29);
        const QFont f = ix.data(QuoteRole).toBool() ? quoteFont() : rowFont(m_v, 13);
        const qreal tw = w - 12 - 8 - 30 - 8 - whenWidth(ix) - 8;
        const qreal h = twoLines(nullptr, ix.data(Qt::DisplayRole).toString(), f, QRectF(0, 0, tw, 99), QColor());
        return QSize(w, qCeil(7 + h + 1 + QFontMetricsF(rowFont(m_v, 12)).height() + 7));
    }
    void paint(QPainter* p, const QStyleOptionViewItem& o, const QModelIndex& ix) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(o.rect).adjusted(6, 0, -6, 0);
        if (ix.data(RowRole).toInt() < 0) {
            p->setFont(rowFont(m_v, 12, QFont::DemiBold));
            p->setPen(Theme::toColor(Theme::textMuted()));
            p->drawText(r.adjusted(8, 8, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, ix.data(Qt::DisplayRole).toString());
            p->restore();
            return;
        }
        const bool key = m_v->hasFocus() && m_v->currentIndex() == ix;
        if ((o.state & QStyle::State_MouseOver) || key) {
            p->setPen(key ? QPen(Theme::toColor(Theme::accentDefault()), 1) : QPen(Qt::NoPen));
            p->setBrush(Theme::toColor(Theme::hoverOverlay()));
            p->drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), Theme::itemRadius(), Theme::itemRadius());
        }
        p->drawPixmap(QPointF(r.left() + 8, r.top() + 8), kindIcon(ix.data(KindRole).toString(), p->device()->devicePixelRatioF()));
        const qreal ww = whenWidth(ix);
        p->setFont(rowFont(m_v, 12));
        p->setPen(Theme::toColor(Theme::textMuted()));
        p->drawText(QRectF(r.right() - 8 - ww, r.top() + 7, ww + 2, 17), Qt::AlignRight | Qt::AlignVCenter, ix.data(WhenRole).toString());
        const bool quote = ix.data(QuoteRole).toBool();
        const QRectF box(r.left() + 38, r.top() + 7, r.width() - 38 - 8 - ww - 8, 99);
        const qreal h = twoLines(p, ix.data(Qt::DisplayRole).toString(), quote ? quoteFont() : rowFont(m_v, 13), box,
                                 Theme::toColor(Theme::textPrimary()));
        const QFont sf = rowFont(m_v, 12);
        p->setFont(sf);
        p->setPen(Theme::toColor(Theme::textMuted()));
        const QRectF sr(box.left(), box.top() + h + 1, r.right() - 8 - box.left(), QFontMetricsF(sf).height());
        p->drawText(sr, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetricsF(sf).elidedText(ix.data(SubRole).toString(), Qt::ElideRight, sr.width()));
        p->restore();
    }
private:
    QListView* m_v;
};

QString whenText(qint64 at)
{
    const qint64 min = (QDateTime::currentMSecsSinceEpoch() - at) / 60000;
    if (min < 1)  return MesaRecentes::tr("agora");
    if (min < 60) return MesaRecentes::tr("%1 min").arg(min);
    return deskLocale().toString(QDateTime::fromMSecsSinceEpoch(at).time(), QLocale::ShortFormat);
}

QString dayText(const QDate& d)
{
    const QDate today = QDate::currentDate();
    if (d >= today) return MesaRecentes::tr("Hoje");
    if (d == today.addDays(-1)) return MesaRecentes::tr("Ontem");
    if (d.year() == today.year())
        return deskLocale().toString(d, MesaRecentes::tr("dddd, d 'de' MMMM", "formato de data: quinta-feira, 10 de dezembro"));
    return deskLocale().toString(d, QLocale::LongFormat);
}

} // namespace

QString MesaRecentes::kindLabel(const QString& k)
{
    if (k == QStringLiteral("marker"))   return tr("Marcador");
    if (k == QStringLiteral("comment"))  return tr("Comentário");
    if (k == QStringLiteral("note"))     return tr("Nota do Pensário");
    if (k == QStringLiteral("memory"))   return tr("Trecho guardado");
    if (k == QStringLiteral("dialogue")) return tr("Diálogo");
    if (k == QStringLiteral("gancho"))   return tr("Gancho");
    if (k == QStringLiteral("reminder")) return tr("Lembrete");
    if (k == QStringLiteral("glossary")) return tr("Glossário");
    if (k == QStringLiteral("element"))  return tr("Ficha nova");
    if (k == QStringLiteral("event"))    return tr("Evento");
    if (k == QStringLiteral("lousa"))    return tr("Post-it");
    if (k == QStringLiteral("book"))     return tr("Livro novo");
    if (k == QStringLiteral("chapter"))  return tr("Capítulo novo");
    if (k == QStringLiteral("sequence")) return tr("Sequência nova");
    if (k == QStringLiteral("scene"))    return tr("Cena nova");
    if (k == QStringLiteral("doc"))      return tr("Documento novo");
    if (k == QStringLiteral("place"))    return tr("Lugar");
    if (k == QStringLiteral("system"))   return tr("Sistema");
    if (k == QStringLiteral("fac"))      return tr("Facção");
    if (k == QStringLiteral("esp"))      return tr("Espécie");
    if (k == QStringLiteral("rel"))      return tr("Religião");
    if (k == QStringLiteral("lang"))     return tr("Idioma");
    return QString();
}

QColor MesaRecentes::kindColor(const QString& k)
{
    if (k == QStringLiteral("marker"))   return QColor(0xe0, 0xa9, 0x3a);
    if (k == QStringLiteral("comment"))  return QColor(0x5a, 0xa8, 0x89);
    if (k == QStringLiteral("note"))     return QColor(0xd9, 0x77, 0x57);
    if (k == QStringLiteral("memory"))   return QColor(0x8f, 0xa3, 0xc4);
    if (k == QStringLiteral("dialogue")) return QColor(0xb4, 0x9c, 0xf3);
    if (k == QStringLiteral("gancho"))   return QColor(0xd9, 0x73, 0x7a);
    if (k == QStringLiteral("reminder")) return QColor(0xd9, 0xa4, 0x41);
    if (k == QStringLiteral("glossary")) return QColor(0x7f, 0xa8, 0x6b);
    if (k == QStringLiteral("event"))    return QColor(0x5f, 0xa3, 0xc4);
    if (k == QStringLiteral("lousa"))    return QColor(0xc9, 0xa6, 0x5a);
    if (k == QStringLiteral("book") || k == QStringLiteral("chapter") || k == QStringLiteral("sequence"))
        return QColor(0xd9, 0x8a, 0x5b);
    if (k == QStringLiteral("scene"))    return QColor(0xcf, 0xa5, 0x74);
    if (k == QStringLiteral("doc"))      return QColor(0x93, 0xa1, 0xb8);
    if (k == QStringLiteral("place") || k == QStringLiteral("system") || k == QStringLiteral("fac")
        || k == QStringLiteral("esp") || k == QStringLiteral("rel") || k == QStringLiteral("lang"))
        return QColor(0x5f, 0xb0, 0xa8);
    return QColor(0xc9, 0x8f, 0xb8);
}

MesaRecentes::MesaRecentes(RecentesFeed* feed, QWidget* parent)
    : QFrame(parent), m_feed(feed)
{
    setObjectName(QStringLiteral("mesaRecentes"));
    setAttribute(Qt::WA_StyledBackground, true);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(1, 1, 1, 1);
    v->setSpacing(0);

    auto* head = new QHBoxLayout;
    head->setContentsMargins(14, 10, 9, 6);
    m_title = new QLabel(tr("Recentes"), this);
    m_title->setObjectName(QStringLiteral("mesaRecTitle"));
    m_count = new QLabel(this);
    m_count->setObjectName(QStringLiteral("mesaRecCount"));
    head->addWidget(m_title);
    head->addStretch(1);
    head->addWidget(m_count, 0, Qt::AlignVCenter);
    m_hide = new QToolButton(this);
    m_hide->setObjectName(QStringLiteral("mesaRecHide"));
    m_hide->setFixedSize(26, 26);
    m_hide->setIconSize(QSize(17, 17));
    m_hide->setCursor(Qt::PointingHandCursor);
    m_hide->setToolTip(tr("Recolher os Recentes"));
    m_hide->setAccessibleName(tr("Recolher os Recentes"));
    connect(m_hide, &QToolButton::clicked, this, &MesaRecentes::closeRequested);
    head->addSpacing(4);
    head->addWidget(m_hide, 0, Qt::AlignVCenter);
    v->addLayout(head);

    auto* row = new QHBoxLayout;
    row->setContentsMargins(8, 0, 8, 8);
    row->setSpacing(0);
    const QList<QPair<QString, QString>> filters = {
        { QString(), tr("Tudo") }, { QStringLiteral("new"), tr("Novos", "filtro dos Recentes: o que foi criado") },
        { QStringLiteral("mark"), tr("Marcações", "filtro dos Recentes: marcadores e comentários") }, { QStringLiteral("note"), tr("Notas") } };
    for (const auto& f : filters) {
        auto* b = new QToolButton(this);
        b->setObjectName(QStringLiteral("mesaRecFilter"));
        b->setText(f.second);
        b->setCheckable(true);
        b->setChecked(f.first == m_filter);
        b->setCursor(Qt::PointingHandCursor);
        const QString key = f.first;
        connect(b, &QToolButton::clicked, this, [this, b, key]() {
            for (QToolButton* o : std::as_const(m_filters)) o->setChecked(o == b);
            m_filter = key;
            rebuild();
        });
        if (!m_filters.isEmpty()) row->addStretch(1);
        row->addWidget(b);
        m_filters << b;
    }
    v->addLayout(row);

    auto* line = new QFrame(this);
    line->setObjectName(QStringLiteral("mesaRecLine"));
    line->setFixedHeight(1);
    v->addWidget(line);

    m_empty = new QLabel(this);
    m_empty->setObjectName(QStringLiteral("mesaRecEmpty"));
    m_empty->setWordWrap(true);
    m_empty->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_empty->hide();
    v->addWidget(m_empty);

    m_model = new QStandardItemModel(this);
    m_list = new QListView(this);
    m_list->setObjectName(QStringLiteral("mesaRecList"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new RecentDelegate(m_list));
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->verticalScrollBar()->setSingleStep(18);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setMouseTracking(true);
    m_list->viewport()->setAttribute(Qt::WA_Hover);
    m_list->setAccessibleName(tr("Recentes"));
    m_list->installEventFilter(this);
    m_list->viewport()->installEventFilter(this);
    v->addWidget(m_list, 1);

    m_clock = new QTimer(this);
    m_clock->setInterval(60000);
    connect(m_clock, &QTimer::timeout, this, [this]() { if (isVisible()) rebuild(); });
    m_clock->start();
    connect(m_feed, &RecentesFeed::changed, this, [this]() {
        m_stale = true;
        if (isVisible()) refresh();
    });
    applyTheme();
}

void MesaRecentes::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#mesaRecentes { background: %1; border: 1px solid %2; border-radius: @radius-panel; }"
        "QLabel#mesaRecTitle { background: transparent; color: %4; font-family: 'Lora'; font-size: 17px; font-weight: 600; }"
        "QLabel#mesaRecCount { background: transparent; color: %3; font-size: 12px; }"
        "QLabel#mesaRecEmpty { background: transparent; color: %3; font-size: 13px; padding: 22px 16px; }"
        "QToolButton#mesaRecFilter { background: transparent; border: none; border-radius: 12px; color: %3;"
        "  font-size: 12px; padding: 4px 6px; }"
        "QToolButton#mesaRecFilter:hover { background: %5; }"
        "QToolButton#mesaRecFilter:checked { background: %6; color: %7; font-weight: 600; }"
        "QToolButton#mesaRecHide { background: transparent; border: none; border-radius: 6px; }"
        "QToolButton#mesaRecHide:hover { background: %5; }"
        "QFrame#mesaRecLine { background: %2; border: none; }"
        "QListView#mesaRecList { background: transparent; border: none; outline: none; }"
    ).arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textMuted(),
          Theme::textBright(), Theme::hoverOverlay(), Theme::pressedOverlay(), Theme::accentDefault())));
    m_hide->setIcon(IconUtils::loadToolbarIcon(QStringLiteral(":/icons/panel-right.svg"), QColor(Theme::textMuted()),
                                               QColor(Theme::textBright()), QColor(Theme::accentDefault())));
    m_list->viewport()->update();
}

void MesaRecentes::refresh()
{
    if (!m_stale) return;
    m_stale = false;
    m_items = m_feed->items();
    rebuild();
}

void MesaRecentes::showEvent(QShowEvent* e)
{
    QFrame::showEvent(e);
    refresh();
}

void MesaRecentes::rebuild()
{
    const int scroll = m_list->verticalScrollBar()->value();
    m_model->clear();
    QDate day;
    int shown = 0;
    for (int i = 0; i < m_items.size(); ++i) {
        const RecentItem& r = m_items[i];
        // "Notas" inclui o trecho guardado, que também mora no Pensário.
        static const QSet<QString> born = {
            QStringLiteral("book"), QStringLiteral("chapter"), QStringLiteral("sequence"), QStringLiteral("scene"),
            QStringLiteral("doc"), QStringLiteral("element"), QStringLiteral("event"), QStringLiteral("place"),
            QStringLiteral("system"), QStringLiteral("fac"), QStringLiteral("esp"), QStringLiteral("rel"), QStringLiteral("lang") };
        const bool ok = m_filter.isEmpty()
                     || (m_filter == QStringLiteral("new")  && born.contains(r.kind))
                     || (m_filter == QStringLiteral("mark") && (r.kind == QStringLiteral("marker") || r.kind == QStringLiteral("comment")))
                     || (m_filter == QStringLiteral("note") && (r.kind == QStringLiteral("note") || r.kind == QStringLiteral("memory")));
        if (!ok) continue;
        const QDate d = QDateTime::fromMSecsSinceEpoch(r.at).date();
        if (d != day) {
            day = d;
            auto* h = new QStandardItem(dayText(d));
            h->setData(-1, RowRole);
            h->setFlags(Qt::NoItemFlags);
            m_model->appendRow(h);
        }
        auto* it = new QStandardItem(r.text);
        it->setData(i, RowRole);
        it->setData(whenText(r.at), WhenRole);
        const QString label = kindLabel(r.kind);
        const QString sub = r.where.isEmpty() || r.where == label ? label : QStringLiteral("%1 · %2").arg(label, r.where);
        it->setData(sub, SubRole);
        it->setData(r.quote, QuoteRole);
        it->setData(r.kind, KindRole);
        it->setData(QStringLiteral("%1. %2. %3").arg(r.text, sub, whenText(r.at)), Qt::AccessibleTextRole);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_model->appendRow(it);
        ++shown;
    }
    m_count->setText(shown == 1 ? tr("1 item") : tr("%1 itens").arg(shown));
    m_empty->setVisible(shown == 0);
    m_list->setVisible(shown > 0);
    if (shown == 0)
        m_empty->setText(m_items.isEmpty()
            ? tr("Capítulos, cenas, fichas, marcadores, notas e o resto do que você fizer neste projeto aparecem aqui, do mais novo pro mais antigo.")
            : tr("Nada desse tipo ainda."));
    m_list->verticalScrollBar()->setValue(scroll);
}

bool MesaRecentes::eventFilter(QObject* o, QEvent* e)
{
    auto itemAtRow = [this](int row) -> int {
        const QModelIndex ix = m_model->index(row, 0);
        return ix.isValid() ? ix.data(RowRole).toInt() : -1;
    };
    if (o == m_list && e->type() == QEvent::KeyPress) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            const int i = itemAtRow(m_list->currentIndex().row());
            if (i >= 0) emit openRequested(m_items[i]);
            return true;
        }
    }
    if (o != m_list->viewport()) return QFrame::eventFilter(o, e);
    switch (e->type()) {
    case QEvent::MouseButtonPress: {
        auto* me = static_cast<QMouseEvent*>(e);
        if (me->button() != Qt::LeftButton) return true;
        m_pressRow = m_list->indexAt(me->position().toPoint()).row();
        if (m_pressRow >= 0 && itemAtRow(m_pressRow) < 0) m_pressRow = -1;
        m_pressPos = me->globalPosition().toPoint();
        m_dragging = false;
        return true;
    }
    case QEvent::MouseMove: {
        auto* me = static_cast<QMouseEvent*>(e);
        if (!(me->buttons() & Qt::LeftButton)) {
            const int i = itemAtRow(m_list->indexAt(me->position().toPoint()).row());
            m_list->viewport()->setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            return false;
        }
        if (m_pressRow < 0) return true;
        const QPoint g = me->globalPosition().toPoint();
        if (!m_dragging && (g - m_pressPos).manhattanLength() >= 6) {
            m_dragging = true;
            m_list->viewport()->setCursor(Qt::ClosedHandCursor);
            emit dragBegan(m_items[itemAtRow(m_pressRow)], g);
        }
        if (m_dragging) emit dragMoved(g);
        return true;
    }
    case QEvent::MouseButtonRelease: {
        auto* me = static_cast<QMouseEvent*>(e);
        const int row = m_pressRow;
        m_pressRow = -1;
        m_list->viewport()->unsetCursor();
        if (m_dragging) {
            m_dragging = false;
            emit dragEnded(me->globalPosition().toPoint());
        } else if (row >= 0 && m_list->indexAt(me->position().toPoint()).row() == row) {
            const int i = itemAtRow(row);
            if (i >= 0) emit openRequested(m_items[i]);
        }
        return true;
    }
    default:
        break;
    }
    return QFrame::eventFilter(o, e);
}
