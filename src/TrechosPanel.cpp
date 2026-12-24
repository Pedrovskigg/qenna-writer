#include "TrechosPanel.h"

#include "MarkerStore.h"
#include "ProjectModel.h"
#include "Theme.h"
#include "TrechoStore.h"

#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSettings>
#include <QShowEvent>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <climits>

namespace {
constexpr int kPanelWidth = 380;
constexpr int kMinW = 300;
constexpr int kMinH = 300;
constexpr int kMargin = 12;
const QString kSizeW = QStringLiteral("ui/trechos/width");
const QString kSizeH = QStringLiteral("ui/trechos/height");

// As cores do Lab: incerto areia, reescrita azul, revisar âmbar.
QColor kindColor(const QString& kind)
{
    if (kind == QLatin1String("incerto")) return QColor(0xb9, 0xb2, 0xa5);
    if (kind == QLatin1String("reescrita")) return QColor(0x8f, 0xb3, 0xd9);
    if (kind == QLatin1String("revisar")) return QColor(0xe5, 0xb4, 0x5a);
    return QColor(Theme::textMuted());
}

QString kindIcon(const QString& kind)
{
    if (kind == QLatin1String("incerto")) return QStringLiteral(":/icons/trecho-incerto.svg");
    if (kind == QLatin1String("reescrita")) return QStringLiteral(":/icons/trecho-reescrever.svg");
    if (kind == QLatin1String("revisar")) return QStringLiteral(":/icons/trecho-revisar.svg");
    return QStringLiteral(":/icons/trechos-tudo.svg");
}

QPixmap tinted(const QString& path, const QColor& color, int size, qreal dpr)
{
    const QSize px(qRound(size * dpr), qRound(size * dpr));
    QPixmap src = QIcon(path).pixmap(px);
    QPixmap out(px);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.drawPixmap(0, 0, src);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(out.rect(), color);
    p.end();
    out.setDevicePixelRatio(dpr);
    return out;
}

QString clipped(QString t, int max)
{
    t.replace(QChar(0x2029), QChar(' '));
    t.replace(QChar(0x2028), QChar(' '));
    t = t.simplified();
    return t.size() > max ? t.left(max) + QStringLiteral("…") : t;
}
} // namespace

TrechosPanel::TrechosPanel(ProjectModel* model, TrechoStore* store, MarkerStore* markers, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_store(store)
    , m_markers(markers)
{
    setObjectName(QStringLiteral("trechosPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    buildUi();
    applyTheme();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &TrechosPanel::applyTheme);
    auto refreshIfOpen = [this]() { if (isVisible()) refresh(); };
    if (m_store) connect(m_store, &TrechoStore::changed, this, refreshIfOpen);
    if (m_markers) connect(m_markers, &MarkerStore::markersChanged, this, refreshIfOpen);
    if (m_model) {
        connect(m_model, &ProjectModel::chaptersChanged, this, refreshIfOpen);
        connect(m_model, &ProjectModel::manuscriptsChanged, this, refreshIfOpen);
    }
    hide();
}

void TrechosPanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_header = new QWidget(this);
    m_header->setObjectName(QStringLiteral("tsHeader"));
    auto* hv = new QVBoxLayout(m_header);
    hv->setContentsMargins(14, 8, 8, 8);
    hv->setSpacing(2);
    auto* hl = new QHBoxLayout;
    hl->setSpacing(6);
    m_title = new QLabel(tr("Trechos"), m_header);
    m_title->setObjectName(QStringLiteral("tsTitle"));
    hl->addWidget(m_title);
    hl->addStretch(1);
    auto* tipsBtn = new QToolButton(m_header);
    tipsBtn->setObjectName(QStringLiteral("tsClose"));
    tipsBtn->setText(QStringLiteral("?"));
    tipsBtn->setCursor(Qt::PointingHandCursor);
    tipsBtn->setToolTip(tr("Passo a passo dos Trechos"));
    tipsBtn->setFixedSize(28, 28);
    connect(tipsBtn, &QToolButton::clicked, this, &TrechosPanel::tipsRequested);
    hl->addWidget(tipsBtn);
    auto* closeBtn = new QToolButton(m_header);
    closeBtn->setObjectName(QStringLiteral("tsClose"));
    closeBtn->setText(QStringLiteral("×"));
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setToolTip(tr("Fechar"));
    closeBtn->setFixedSize(28, 28);
    connect(closeBtn, &QToolButton::clicked, this, &TrechosPanel::closePanel);
    hl->addWidget(closeBtn);
    hv->addLayout(hl);
    m_sub = new QLabel(tr("Tudo o que você marcou no livro, do capítulo aberto pros outros."), m_header);
    m_sub->setObjectName(QStringLiteral("tsSub"));
    m_sub->setWordWrap(true);
    hv->addWidget(m_sub);
    m_header->setToolTip(tr("Arraste pra mover · duplo clique volta pro lugar"));
    m_header->installEventFilter(this);
    m_title->installEventFilter(this);
    m_sub->installEventFilter(this);
    root->addWidget(m_header);

    m_tabsRow = new QWidget(this);
    m_tabsRow->setObjectName(QStringLiteral("tsTabs"));
    auto* tl = new QHBoxLayout(m_tabsRow);
    tl->setContentsMargins(6, 4, 6, 0);
    tl->setSpacing(0);
    const QString kinds[4] = { QString(), QStringLiteral("incerto"), QStringLiteral("reescrita"), QStringLiteral("revisar") };
    for (int i = 0; i < 4; ++i) {
        auto* b = new QToolButton(m_tabsRow);
        b->setObjectName(QStringLiteral("tsTab"));
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setCursor(Qt::PointingHandCursor);
        b->setCheckable(true);
        b->setAutoRaise(true);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setMinimumHeight(48);
        b->setProperty("kind", kinds[i]);
        connect(b, &QToolButton::clicked, this, [this, k = kinds[i]]() { m_filter = k; refresh(); });
        tl->addWidget(b);
        m_tabs[i] = b;
    }
    root->addWidget(m_tabsRow);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list = new QWidget(m_scroll);
    m_list->setObjectName(QStringLiteral("tsBody"));
    m_listLay = new QVBoxLayout(m_list);
    m_listLay->setContentsMargins(8, 6, 8, 18);
    m_listLay->setSpacing(1);
    m_scroll->setWidget(m_list);
    root->addWidget(m_scroll, 1);

    const int edges[5] = { int(Qt::LeftEdge), int(Qt::RightEdge), int(Qt::BottomEdge),
                           int(Qt::LeftEdge | Qt::BottomEdge), int(Qt::RightEdge | Qt::BottomEdge) };
    const Qt::CursorShape cursors[5] = { Qt::SizeHorCursor, Qt::SizeHorCursor, Qt::SizeVerCursor,
                                         Qt::SizeBDiagCursor, Qt::SizeFDiagCursor };
    for (int i = 0; i < 5; ++i) {
        auto* g = new QWidget(this);
        g->setObjectName(QStringLiteral("tsGrip"));
        g->setCursor(cursors[i]);
        g->setProperty("gripEdges", edges[i]);
        g->installEventFilter(this);
        m_grips[i] = g;
    }
    if (parentWidget()) parentWidget()->installEventFilter(this);
}

void TrechosPanel::setCurrentChapter(const QString& chapterId)
{
    if (m_currentChapter == chapterId) return;
    m_currentChapter = chapterId;
    if (isVisible()) refresh();
}

QVector<TrechosPanel::Item> TrechosPanel::collect() const
{
    QVector<Item> out;
    if (m_store) {
        for (const TrechoStore::Entry& e : m_store->visibleEntries()) {
            Item it;
            it.kind = e.type == TrechoStore::Type::Reescrita ? QStringLiteral("reescrita") : QStringLiteral("incerto");
            it.id = e.id;
            it.docKey = e.docKey;
            it.chapterId = TrechoStore::chapterIdOfKey(e.docKey);
            it.text = e.text;
            it.versions = e.versions.size();
            it.outOfCount = e.type == TrechoStore::Type::Incerto && !e.countWords;
            it.createdAt = e.createdAt;
            out.append(it);
        }
    }
    if (m_markers) {
        const auto& all = m_markers->allEntries();
        for (auto k = all.cbegin(); k != all.cend(); ++k) {
            const QString chapterId = TrechoStore::chapterIdOfKey(k.key());
            if (chapterId.isEmpty()) continue;   // marcadores fora dos capítulos (gavetas) ficam no Pensário
            for (const MarkerStore::Entry& m : k.value()) {
                if (!m.task) continue;
                Item it;
                it.kind = QStringLiteral("revisar");
                it.id = m.id;
                it.docKey = k.key();
                it.chapterId = chapterId;
                it.text = m.comment.trimmed().isEmpty() ? m.text : m.comment;
                it.done = m.done;
                it.createdAt = m.createdAt;
                out.append(it);
            }
        }
    }
    return out;
}

QString TrechosPanel::chapterTag(const QString& chapterId) const
{
    if (!m_model) return QString();
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) return tr("Capítulo apagado");
    const QString n = m_model->chapterNumberLabel(*ch);
    return n.isEmpty() ? m_model->chapterDisplayLabel(*ch) : tr("Cap. %1").arg(n);
}

QString TrechosPanel::whenText(qint64 ms) const
{
    if (ms <= 0) return QString();
    const QDate d = QDateTime::fromMSecsSinceEpoch(ms).date();
    const qint64 days = d.daysTo(QDate::currentDate());
    if (days <= 0) return tr("hoje");
    if (days == 1) return tr("ontem");
    if (days < 30) return tr("há %n dia(s)", nullptr, int(days));
    return QLocale().toString(d, QLocale::ShortFormat);
}

QWidget* TrechosPanel::makeRow(const Item& it, QWidget* parent)
{
    // Moldura e não botão: o QPushButton não cresce com o texto que mora dentro dele.
    auto* b = new QFrame(parent);
    b->setObjectName(QStringLiteral("tsItem"));
    b->setAttribute(Qt::WA_Hover, true);
    b->setAttribute(Qt::WA_StyledBackground, true);
    b->setCursor(Qt::PointingHandCursor);
    b->setProperty("trKind", it.kind);
    b->setProperty("trDocKey", it.docKey);
    b->setProperty("trId", it.id);
    b->installEventFilter(this);
    auto* h = new QHBoxLayout(b);
    h->setContentsMargins(8, 8, 8, 8);
    h->setSpacing(10);
    auto* icon = new QLabel(b);
    icon->setAttribute(Qt::WA_TransparentForMouseEvents);
    icon->setPixmap(tinted(kindIcon(it.kind), kindColor(it.kind), 16, devicePixelRatioF()));
    icon->setFixedSize(16, 16);
    h->addWidget(icon, 0, Qt::AlignTop);
    auto* col = new QVBoxLayout;
    col->setSpacing(3);
    auto* tx = new QLabel(clipped(it.text, 95), b);
    tx->setObjectName(it.done ? QStringLiteral("tsTextDone") : QStringLiteral("tsText"));
    tx->setWordWrap(true);
    tx->setAttribute(Qt::WA_TransparentForMouseEvents);
    QStringList meta;
    meta << chapterTag(it.chapterId);
    if (it.kind == QLatin1String("reescrita")) meta << tr("%n versões", nullptr, it.versions);
    if (it.outOfCount) meta << tr("fora da conta");
    if (it.done) meta << tr("feito");
    const QString when = whenText(it.createdAt);
    if (!when.isEmpty()) meta << when;
    auto* mt = new QLabel(meta.join(QStringLiteral(" · ")), b);
    mt->setObjectName(QStringLiteral("tsMeta"));
    mt->setAttribute(Qt::WA_TransparentForMouseEvents);
    col->addWidget(tx);
    col->addWidget(mt);
    h->addLayout(col, 1);
    return b;
}

void TrechosPanel::refresh()
{
    const QVector<Item> items = collect();
    const QString kinds[4] = { QString(), QStringLiteral("incerto"), QStringLiteral("reescrita"), QStringLiteral("revisar") };
    const QString names[4] = { tr("Tudo"), tr("Incerto"), tr("Reescrita"), tr("Revisar") };
    for (int i = 0; i < 4; ++i) {
        int n = 0;
        for (const Item& it : items) if (kinds[i].isEmpty() || it.kind == kinds[i]) ++n;
        m_tabs[i]->setText(QStringLiteral("%1 · %2").arg(names[i]).arg(n));
        const bool on = m_filter == kinds[i];
        m_tabs[i]->setChecked(on);
        const QColor c = on ? (kinds[i].isEmpty() ? QColor(Theme::textPrimary()) : kindColor(kinds[i]))
                            : QColor(Theme::textMuted());
        m_tabs[i]->setIcon(QIcon(tinted(kindIcon(kinds[i]), c, 16, devicePixelRatioF())));
        m_tabs[i]->setIconSize(QSize(16, 16));
        m_tabs[i]->setStyleSheet(on ? QStringLiteral("QToolButton#tsTab { border-bottom-color: %1; color: %2; }")
                                          .arg((kinds[i].isEmpty() ? QColor(Theme::accentDefault()) : kindColor(kinds[i])).name(),
                                               Theme::textPrimary())
                                    : QString());
    }

    while (QLayoutItem* li = m_listLay->takeAt(0)) {
        if (QWidget* w = li->widget()) { w->hide(); w->deleteLater(); }
        delete li;
    }

    QVector<Item> here, other;
    for (const Item& it : items) {
        if (!m_filter.isEmpty() && it.kind != m_filter) continue;
        (it.chapterId == m_currentChapter && !m_currentChapter.isEmpty() ? here : other).append(it);
    }
    // Ordem do livro (e, no mesmo capítulo, a mais antiga primeiro).
    QHash<QString, int> order;
    if (m_model) {
        int i = 0;
        for (const Chapter& ch : m_model->chapters()) order.insert(ch.id, i++);
    }
    auto byBook = [&order](const Item& a, const Item& b) {
        const int oa = order.value(a.chapterId, INT_MAX), ob = order.value(b.chapterId, INT_MAX);
        if (oa != ob) return oa < ob;
        return a.createdAt < b.createdAt;
    };
    std::stable_sort(here.begin(), here.end(), byBook);
    std::stable_sort(other.begin(), other.end(), byBook);

    auto group = [this](const QString& title) {
        auto* g = new QLabel(title, m_list);
        g->setObjectName(QStringLiteral("tsGroup"));
        m_listLay->addWidget(g);
    };
    if (!here.isEmpty()) {
        group(tr("Neste capítulo"));
        for (const Item& it : here) m_listLay->addWidget(makeRow(it, m_list));
    }
    if (!other.isEmpty()) {
        group(here.isEmpty() ? tr("No livro") : tr("No resto do livro"));
        for (const Item& it : other) m_listLay->addWidget(makeRow(it, m_list));
    }
    if (here.isEmpty() && other.isEmpty()) {
        auto* e = new QLabel(items.isEmpty()
                                 ? tr("Nada marcado ainda. Selecione um trecho no texto e use <b>Não sei se fica</b>, <b>Reescrever</b> ou <b>Revisar depois</b>, no fim do menu da seleção.")
                                 : tr("Nada marcado com esse filtro."),
                             m_list);
        e->setObjectName(QStringLiteral("tsEmpty"));
        e->setWordWrap(true);
        m_listLay->addWidget(e);
    }
    m_listLay->addStretch(1);
}

void TrechosPanel::togglePanel()
{
    if (isPanelOpen()) closePanel();
    else openPanel();
}

void TrechosPanel::openPanel()
{
    applyTheme();
    refresh();
    ancorRight();
    show();
    raise();
}

void TrechosPanel::closePanel()
{
    hide();
}

void TrechosPanel::ancorRight()
{
    QWidget* p = parentWidget();
    if (!p) return;
    if (m_userPlaced) { clampToParent(); m_positioned = true; return; }
    const int top = m_topInset + kMargin;
    const int avail = qMax(200, p->height() - top - kMargin);
    const int maxW = qMax(kMinW, p->width() - 2 * kMargin - m_rightInset);
    QSettings qs;
    const int savedW = qs.value(kSizeW, 0).toInt();
    const int savedH = qs.value(kSizeH, 0).toInt();
    const int w = savedW > 0 ? qBound(kMinW, savedW, maxW) : qMin(kPanelWidth, maxW);
    const int h = savedH > 0 ? qBound(qMin(kMinH, avail), savedH, avail) : avail;
    resize(w, h);
    move(p->width() - width() - kMargin - m_rightInset, top);
    m_positioned = true;
}

void TrechosPanel::clampToParent()
{
    QWidget* p = parentWidget();
    if (!p) return;
    const int w = qMin(width(), p->width());
    const int h = qMin(height(), p->height());
    if (w != width() || h != height()) resize(w, h);
    move(qBound(0, x(), qMax(0, p->width() - w)), qBound(0, y(), qMax(0, p->height() - h)));
}

void TrechosPanel::resetPlacement()
{
    m_userPlaced = false;
    QSettings qs;
    qs.remove(kSizeW);
    qs.remove(kSizeH);
    ancorRight();
}

void TrechosPanel::layoutGrips()
{
    if (!m_grips[0]) return;
    const int w = width(), h = height();
    constexpr int t = 6, thin = 3, c = 14;
    m_grips[0]->setGeometry(0, 0, t, h - c);
    m_grips[1]->setGeometry(w - thin, 0, thin, h - c);
    m_grips[2]->setGeometry(c, h - t, w - 2 * c, t);
    m_grips[3]->setGeometry(0, h - c, c, c);
    m_grips[4]->setGeometry(w - c, h - c, c, c);
    for (QWidget* g : m_grips) g->raise();
}

void TrechosPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutGrips();
}

void TrechosPanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_positioned) ancorRight();
}

bool TrechosPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonRelease && watched->property("trId").isValid()) {
        if (static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            emit itemActivated(watched->property("trKind").toString(), watched->property("trDocKey").toString(),
                               watched->property("trId").toString());
            return true;
        }
    }
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        if (isVisible()) {
            if (m_userPlaced) clampToParent();
            else ancorRight();
        }
        return QWidget::eventFilter(watched, event);
    }

    if (auto* grip = qobject_cast<QWidget*>(watched); grip && grip->property("gripEdges").isValid()) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (event->type() == QEvent::MouseButtonPress && me->button() == Qt::LeftButton) {
            m_resizeEdges = grip->property("gripEdges").toInt();
            m_resizeStartGlobal = me->globalPosition().toPoint();
            m_resizeStartGeom = geometry();
            return true;
        }
        if (event->type() == QEvent::MouseMove && m_resizeEdges) {
            const QPoint d = me->globalPosition().toPoint() - m_resizeStartGlobal;
            QRect g = m_resizeStartGeom;
            const QRect bounds = parentWidget() ? parentWidget()->rect() : QRect(QPoint(0, 0), g.size());
            if (m_resizeEdges & Qt::LeftEdge)
                g.setLeft(qBound(bounds.left(), m_resizeStartGeom.left() + d.x(), m_resizeStartGeom.right() - kMinW + 1));
            if (m_resizeEdges & Qt::RightEdge)
                g.setRight(qBound(m_resizeStartGeom.left() + kMinW - 1, m_resizeStartGeom.right() + d.x(), bounds.right()));
            if (m_resizeEdges & Qt::BottomEdge)
                g.setBottom(qBound(m_resizeStartGeom.top() + kMinH - 1, m_resizeStartGeom.bottom() + d.y(), bounds.bottom()));
            setGeometry(g);
            m_userPlaced = true;
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease && m_resizeEdges) {
            QSettings qs;
            qs.setValue(kSizeW, width());
            if (m_resizeEdges & Qt::BottomEdge) qs.setValue(kSizeH, height());
            m_resizeEdges = 0;
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }

    if (watched == m_header || watched == m_title || watched == m_sub) {
        auto* me = static_cast<QMouseEvent*>(event);
        switch (event->type()) {
        case QEvent::MouseButtonDblClick:
            if (me->button() == Qt::LeftButton) { m_dragging = false; resetPlacement(); return true; }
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

void TrechosPanel::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(R"(
        #trechosPanel { background: %1; border: 1px solid %2; border-radius: @radius-panel; }
        #trechosPanel QScrollArea { background: transparent; border: none; }
        #trechosPanel QScrollArea > QWidget > QWidget { background: transparent; }
        #tsTitle { color: %3; font-size: 15px; font-weight: 600; }
        #tsSub { color: %4; font-size: 12px; }
        #tsClose { color: %4; border: none; background: transparent; font-size: 16px; border-radius: @radius-control; }
        #tsClose:hover { background: %6; color: %5; }
        #tsTabs { border-bottom: 1px solid %7; }
        QToolButton#tsTab {
            color: %4; background: transparent; border: none; border-bottom: 2px solid transparent;
            font-size: 11px; padding: 6px 2px 6px 2px;
        }
        QToolButton#tsTab:hover { color: %3; }
        #tsGroup { color: %4; font-size: 11px; font-weight: 500; margin: 10px 8px 2px 8px; }
        #tsEmpty { color: %4; font-size: 13px; padding: 18px 8px; }
        QFrame#tsItem { background: transparent; border: none; border-radius: 8px; }
        QFrame#tsItem:hover { background: %6; }
        #tsText { color: %3; font-size: 14px; font-family: 'Lora','Crimson Text',serif; }
        #tsTextDone { color: %4; font-size: 14px; font-family: 'Lora','Crimson Text',serif; text-decoration: line-through; }
        #tsMeta { color: %4; font-size: 11px; }
        #tsGrip { background: transparent; }
    )"))
        .arg(Theme::panelBackground(), Theme::borderStrong(), Theme::textPrimary(), Theme::textMuted(),
             Theme::textBright(), Theme::hoverStrong(), Theme::subtleBorder()));
    if (isVisible()) refresh();
}

QList<QWidget*> TrechosPanel::tipParts(const QString& part) const
{
    QList<QWidget*> out;
    if (part == QLatin1String("tabs")) out << m_tabsRow;
    else if (part == QLatin1String("list")) out << m_scroll;
    else if (part == QLatin1String("header")) out << m_header;
    out.removeAll(nullptr);
    return out;
}
