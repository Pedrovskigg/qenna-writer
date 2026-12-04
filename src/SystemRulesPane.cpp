#include "SystemRulesPane.h"
#include "WorldContentEditor.h"

#include "ArticlePane.h"
#include "SystemKit.h"
#include "Theme.h"
#include "WorldArticles.h"
#include "WorldCatalog.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <functional>

using NT = ConstrutorStore::NodeType;

namespace {
const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }
QColor withAlpha(QColor c, qreal a) { c.setAlphaF(a); return c; }

QFont serif(int px, bool bold = false)
{
    QFont f(QStringLiteral("Georgia"));
    f.setPixelSize(px);
    f.setBold(bold);
    return f;
}

bool isEmptyHtml(const QString& html)
{
    if (html.trimmed().isEmpty()) return true;
    QTextDocument d;
    d.setHtml(html);
    return d.toPlainText().trimmed().isEmpty();
}
}

// ================================================================ texto da regra

// O editor dos artigos (menções, cartão, Ctrl+clique) com altura que acompanha
// o texto e a pergunta do modelo em itálico quando está vazio.
class RuleTextEdit : public ArticleEditor {
public:
    explicit RuleTextEdit(QWidget* parent) : ArticleEditor(parent)
    {
        setObjectName(QStringLiteral("srText"));
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        document()->setDocumentMargin(2);
        document()->setDefaultFont(serif(17));
        connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this]() { fit(); });
    }
    void setHint(const QString& h) { m_hint = h; fit(); viewport()->update(); }

protected:
    void resizeEvent(QResizeEvent* e) override { ArticleEditor::resizeEvent(e); fit(); }
    void paintEvent(QPaintEvent* e) override
    {
        ArticleEditor::paintEvent(e);
        if (!document()->isEmpty() || m_hint.isEmpty()) return;
        QPainter p(viewport());
        QFont f = serif(17);
        f.setItalic(true);
        p.setFont(f);
        p.setPen(withAlpha(tc(th().textMuted), .75));
        const qreal m = document()->documentMargin();
        p.drawText(QRectF(m, m, viewport()->width() - 2 * m, viewport()->height()), Qt::TextWordWrap, m_hint);
    }

private:
    void fit()
    {
        const qreal m = document()->documentMargin();
        int h = int(document()->documentLayout()->documentSize().height());
        if (document()->isEmpty() && !m_hint.isEmpty()) {
            QFont f = serif(17);
            f.setItalic(true);
            const QRect r = QFontMetrics(f).boundingRect(QRect(0, 0, qMax(40, viewport()->width() - int(2 * m)), 2000), Qt::TextWordWrap, m_hint);
            h = qMax(h, r.height() + int(2 * m));
        }
        const QMargins cm = contentsMargins();
        const int want = qMax(26, h + cm.top() + cm.bottom() + 2);
        if (height() != want) setFixedHeight(want);
    }
    QString m_hint;
};

// ================================================================ linha (regra ou cabeçalho de seção)

// Desenha o fundo (passar o mouse, segredo listrado, piscada) e põe a pílula
// de ações por cima, no canto direito, só com o mouse em cima ou o foco dentro.
class RuleRow : public QWidget {
public:
    explicit RuleRow(QWidget* parent, bool section) : QWidget(parent), m_section(section)
    {
        setAttribute(Qt::WA_Hover);
        connect(qApp, &QApplication::focusChanged, this, [this]() { syncActions(); });
    }
    void setActions(QFrame* f) { m_actions = f; f->setParent(this); f->hide(); placeActions(); }
    void setSecret(bool s) { m_secret = s; update(); }
    void setIndent(int px) { m_indent = px; }
    void flash()
    {
        auto* a = new QVariantAnimation(this);
        a->setStartValue(1.0);
        a->setEndValue(0.0);
        a->setDuration(1500);
        connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_flash = v.toReal(); update(); });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }

protected:
    bool event(QEvent* e) override
    {
        if (e->type() == QEvent::HoverEnter || e->type() == QEvent::HoverLeave) { syncActions(); update(); }
        return QWidget::event(e);
    }
    void resizeEvent(QResizeEvent* e) override { QWidget::resizeEvent(e); placeActions(); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(m_indent, 0, 0, 0);
        QPainterPath clip;
        clip.addRoundedRect(r, 8, 8);
        if (m_section) {
            p.setPen(QPen(tc(th().subtleBorder), 1));
            p.drawLine(QPointF(r.left(), r.bottom() - .5), QPointF(r.right(), r.bottom() - .5));
            return;
        }
        if (underMouse()) p.fillPath(clip, withAlpha(tc(th().textPrimary), .03));
        if (m_secret) {
            // listras rosadas, como o "segredo" do resto do Criador
            p.save();
            p.setClipPath(clip);
            p.setPen(QPen(QColor(217, 143, 165, 26), 6));
            for (qreal x = r.left() - r.height(); x < r.right(); x += 12) p.drawLine(QPointF(x, r.bottom()), QPointF(x + r.height(), r.top()));
            p.restore();
        }
        if (m_flash > 0) p.fillPath(clip, withAlpha(tc(th().accentDefault), .22 * m_flash));
    }

private:
    void placeActions()
    {
        if (!m_actions) return;
        m_actions->adjustSize();
        m_actions->move(width() - m_actions->width() - 4, 0);
        m_actions->raise();
    }
    void syncActions()
    {
        if (!m_actions) return;
        QWidget* f = QApplication::focusWidget();
        const bool on = underMouse() || (f && isAncestorOf(f) && !m_actions->isAncestorOf(f));
        if (on != m_actions->isVisible()) { m_actions->setVisible(on); placeActions(); }
    }
    QFrame* m_actions = nullptr;
    bool m_section = false;
    bool m_secret = false;
    int m_indent = 0;
    qreal m_flash = 0;
};

// ================================================================ painel

SystemRulesPane::SystemRulesPane(WorldCatalog* catalog, WorldArticles* book, QWidget* parent)
    : QWidget(parent), m_cat(catalog), m_book(book)
{
    setObjectName(QStringLiteral("srPane"));
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(600);
    connect(m_saveTimer, &QTimer::timeout, this, &SystemRulesPane::saveNow);
    m_mentionTimer = new QTimer(this);
    m_mentionTimer->setSingleShot(true);
    m_mentionTimer->setInterval(900);
    connect(m_mentionTimer, &QTimer::timeout, this, [this]() {
        const QString self = WorldStore::ownerKey(WorldStore::Kind::System, m_sys);
        for (auto it = m_texts.cbegin(); it != m_texts.cend(); ++it)
            if (it.value()) it.value()->setMentions(m_book->findNames(it.value()->toPlainText(), self));
    });

    m_outer = new QVBoxLayout(this);
    m_outer->setContentsMargins(22, 10, 14, 0);
    m_outer->setSpacing(0);
    m_fixed = new QWidget(this);
    auto* fx = new QVBoxLayout(m_fixed);
    fx->setContentsMargins(0, 0, 6, 0);
    fx->setSpacing(6);
    m_outer->addWidget(m_fixed);
    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("srScroll"));
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_outer->addWidget(m_scroll, 1);
    applyTheme();
}

ConstrutorStore* SystemRulesPane::store() const { return m_cat->sources().systems; }

void SystemRulesPane::setTopWidget(QWidget* w)
{
    m_top = w;
    m_outer->insertWidget(0, w);
}

void SystemRulesPane::setSystem(const QString& systemId)
{
    flush();
    if (systemId != m_sys) { m_openQuotes.clear(); m_trashedId.clear(); }
    m_sys = systemId;
    rebuild();
    m_scroll->verticalScrollBar()->setValue(0);
}

void SystemRulesPane::setReaderMode(bool on)
{
    if (m_reader == on) return;
    flush();
    m_reader = on;
    rebuild();
}

void SystemRulesPane::flush()
{
    if (!m_dirty.isEmpty()) saveNow();
}

void SystemRulesPane::markDirty(const QString& nodeId)
{
    m_dirty.insert(nodeId);
    m_saveTimer->start();
}

void SystemRulesPane::saveNow()
{
    m_saveTimer->stop();
    ConstrutorStore* st = store();
    const QSet<QString> dirty = m_dirty;
    m_dirty.clear();
    const auto* sy = st ? st->system(m_sys) : nullptr;
    if (!sy) return;
    for (const QString& id : dirty) {
        const auto* n = ConstrutorStore::findNodeIn(sy->nodes, id);
        if (!n) continue;
        const QString name = m_names.value(id) ? m_names.value(id)->text() : n->name;
        QString html = n->content;
        if (auto* t = m_texts.value(id).data()) html = t->document()->toPlainText().trimmed().isEmpty() ? QString() : t->toHtml();
        if (name == n->name && html == n->content) continue;
        m_lastHtml.insert(id, html);
        m_lastName.insert(id, name);
        st->updateNode(m_sys, id, name, html);
        sy = st->system(m_sys);   // updateNode pode ter mexido na lista
        if (!sy) return;
    }
}

QString SystemRulesPane::signature() const
{
    const auto* st = store();
    const auto* sy = st ? st->system(m_sys) : nullptr;
    if (!sy) return QStringLiteral("-");
    QString s = QStringLiteral("%1|%2|%3|%4|").arg(m_sys, m_reader ? "r" : "w", m_openQuotes, m_trashedId);
    std::function<void(const QList<ConstrutorStore::Node>&, int)> walk = [&](const QList<ConstrutorStore::Node>& list, int d) {
        for (const auto& n : list) {
            int quotes = 0;
            for (const auto& m : sy->mentions) if (m.nodeId == n.id) ++quotes;
            s += QStringLiteral("%1:%2:%3:%4:%5;").arg(n.id).arg(int(n.type)).arg(d).arg(n.secret ? 1 : 0).arg(quotes);
            walk(n.children, d + 1);
        }
    };
    walk(sy->nodes, 0);
    s += sy->name;
    return s;
}

void SystemRulesPane::externalChanged()
{
    if (signature() != m_sig) {
        flush();
        rebuild();
    } else {
        refreshTexts();
    }
}

void SystemRulesPane::refreshTexts()
{
    const auto* st = store();
    const auto* sy = st ? st->system(m_sys) : nullptr;
    if (!sy) return;
    const QString self = WorldStore::ownerKey(WorldStore::Kind::System, m_sys);
    for (auto it = m_texts.cbegin(); it != m_texts.cend(); ++it) {
        RuleTextEdit* t = it.value();
        const auto* n = ConstrutorStore::findNodeIn(sy->nodes, it.key());
        if (!t || !n) continue;
        if (!t->hasFocus() && !m_dirty.contains(it.key()) && n->content != m_lastHtml.value(it.key())) {
            const QSignalBlocker b(t);
            t->setHtml(n->content);
            m_lastHtml.insert(it.key(), n->content);
        }
        t->setMentions(m_book->findNames(t->toPlainText(), self));
    }
    for (auto it = m_names.cbegin(); it != m_names.cend(); ++it) {
        QLineEdit* e = it.value();
        const auto* n = ConstrutorStore::findNodeIn(sy->nodes, it.key());
        if (!e || !n) continue;
        if (!e->hasFocus() && !m_dirty.contains(it.key()) && n->name != m_lastName.value(it.key())) {
            e->setText(n->name);
            m_lastName.insert(it.key(), n->name);
        }
    }
}

// ---------------------------------------------------------------- montagem

QWidget* SystemRulesPane::buildSectionHead(QWidget* parent, const ConstrutorStore::Node& s, const QHash<QString, QString>& no, int depth)
{
    auto* row = new RuleRow(parent, true);
    const int indent = depth ? 30 * qMin(depth, 2) + 40 : 0;
    row->setIndent(indent);
    auto* hl = new QHBoxLayout(row);
    hl->setContentsMargins(indent, depth ? 8 : 2, 0, 5);
    hl->setSpacing(8);
    auto* rom = new QLabel(no.value(s.id), row);
    rom->setObjectName(QStringLiteral("srRoman"));
    rom->setMinimumWidth(24);
    auto* name = new QLineEdit(s.name, row);
    name->setObjectName(QStringLiteral("srSecName"));
    name->setFont(serif(depth ? 16 : 19, true));
    name->setPlaceholderText(tr("Nome da seção"));
    name->setReadOnly(m_reader);
    const QString id = s.id;
    connect(name, &QLineEdit::textEdited, this, [this, id]() { markDirty(id); });
    connect(name, &QLineEdit::returnPressed, name, [name]() { name->clearFocus(); });
    m_names.insert(id, name);
    m_lastName.insert(id, s.name);
    hl->addWidget(rom);
    hl->addWidget(name, 1);
    if (!m_reader) {
        auto* acts = new QFrame;
        acts->setObjectName(QStringLiteral("srActs"));
        auto* al = new QHBoxLayout(acts);
        al->setContentsMargins(2, 2, 2, 2);
        al->setSpacing(1);
        const auto btn = [&](const QString& text, const QString& tip, std::function<void()> fn) {
            auto* b = new QToolButton(acts);
            b->setObjectName(QStringLiteral("srAct"));
            b->setText(text);
            b->setToolTip(tip);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QToolButton::clicked, this, [fn]() { QTimer::singleShot(0, fn); });
            al->addWidget(b);
            return b;
        };
        btn(tr("+ regra"), tr("Nova regra no fim desta seção"), [this, id]() { add(QStringLiteral("sec"), id); });
        btn(QStringLiteral("↑"), tr("Subir"), [this, id]() { move(id, -1); });
        btn(QStringLiteral("↓"), tr("Descer"), [this, id]() { move(id, 1); });
        btn(QStringLiteral("×"), tr("Apagar a seção e as regras dela (vão pra lixeira)"), [this, id]() { trash(id); })->setProperty("danger", true);
        row->setActions(acts);
    }
    m_rows.insert(id, row);
    // o Construtor antigo tinha texto embaixo de toda seção: quem escreveu continua vendo e editando
    const bool hasBody = !s.content.trimmed().isEmpty()
        && (!QTextDocumentFragment::fromHtml(s.content).toPlainText().trimmed().isEmpty() || s.content.contains(QLatin1String("<img")));
    if (!hasBody)
        return row;
    auto* box = new QWidget(parent);
    auto* bl = new QVBoxLayout(box);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(0);
    bl->addWidget(row);
    auto* text = makeText(box, s, QString());
    auto* tw = new QWidget(box);
    auto* tl = new QHBoxLayout(tw);
    tl->setContentsMargins(indent + 32, 0, 6, 4);
    tl->addWidget(text);
    bl->addWidget(tw);
    connect(name, &QLineEdit::returnPressed, text, [text]() { text->setFocus(); });
    return box;
}

RuleTextEdit* SystemRulesPane::makeText(QWidget* parent, const ConstrutorStore::Node& n, const QString& hint)
{
    const QString id = n.id;
    auto* text = new RuleTextEdit(parent);
    // imagem colada no Construtor antigo vem como data:image dentro do texto
    WorldContentEditor::installImageHandler(text->document(), text);
    text->setHtml(n.content);
    text->setHint(m_reader ? QString() : hint);
    text->setReadOnly(m_reader);
    text->setMentions(m_book->findNames(text->toPlainText(), WorldStore::ownerKey(WorldStore::Kind::System, m_sys)));
    connect(text, &QTextEdit::textChanged, this, [this, id, text]() {
        if (m_reader) return;
        markDirty(id);
        m_mentionTimer->start();
        text->refreshDecor();
    });
    connect(text, &ArticleEditor::mentionActivated, this, &SystemRulesPane::navigateRequested);
    connect(text, &ArticleEditor::mentionHovered, this, &SystemRulesPane::mentionHovered);
    connect(text, &ArticleEditor::mentionLeft, this, &SystemRulesPane::mentionLeft);
    m_texts.insert(id, text);
    m_lastHtml.insert(id, n.content);
    return text;
}

QWidget* SystemRulesPane::buildRule(QWidget* parent, const ConstrutorStore::Node& r, const QHash<QString, QString>& no, int depth)
{
    const auto* sy = store()->system(m_sys);
    auto* row = new RuleRow(parent, false);
    const int indent = 30 * qMin(depth, 2);
    row->setIndent(indent);
    row->setSecret(r.secret);
    auto* grid = new QHBoxLayout(row);
    grid->setContentsMargins(indent, 6, 6, 6);
    grid->setSpacing(8);
    auto* num = new QLabel(no.value(r.id), row);
    num->setObjectName(QStringLiteral("srNo"));
    num->setFixedWidth(62);
    num->setAlignment(Qt::AlignRight | Qt::AlignTop);
    num->setContentsMargins(0, 5, 0, 0);
    grid->addWidget(num, 0, Qt::AlignTop);
    auto* col = new QWidget(row);
    auto* cl = new QVBoxLayout(col);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(0);
    const QString id = r.id;
    auto* name = new QLineEdit(r.name, col);
    name->setObjectName(QStringLiteral("srName"));
    name->setFont(serif(17, true));
    name->setPlaceholderText(depth ? tr("Sem título") : tr("Título da regra"));
    name->setReadOnly(m_reader);
    connect(name, &QLineEdit::textEdited, this, [this, id]() { markDirty(id); });
    m_names.insert(id, name);
    m_lastName.insert(id, r.name);
    cl->addWidget(name);
    auto* text = makeText(col, r, r.hint.isEmpty() ? tr("Escreva a regra.") : r.hint);
    connect(name, &QLineEdit::returnPressed, text, [text]() {
        text->setFocus();
        QTextCursor c = text->textCursor();
        c.movePosition(QTextCursor::End);
        text->setTextCursor(c);
    });
    cl->addWidget(text);

    QList<ConstrutorStore::Mention> quotes;
    for (const auto& m : sy->mentions) if (m.nodeId == id) quotes << m;
    if (!quotes.isEmpty()) {
        const bool open = m_openQuotes == id;
        auto* qb = new QToolButton(col);
        qb->setObjectName(QStringLiteral("srQuotesBtn"));
        qb->setCursor(Qt::PointingHandCursor);
        qb->setText((quotes.size() == 1 ? tr("1 trecho no manuscrito") : tr("%1 trechos no manuscrito").arg(quotes.size()))
                    + (open ? QStringLiteral(" ▴") : QStringLiteral(" ▾")));
        connect(qb, &QToolButton::clicked, this, [this, id]() {
            m_openQuotes = m_openQuotes == id ? QString() : id;
            QTimer::singleShot(0, this, [this]() { rebuild(); });
        });
        cl->addWidget(qb, 0, Qt::AlignLeft);
        if (open) {
            auto* box = new QFrame(col);
            box->setObjectName(QStringLiteral("srQuotes"));
            auto* bl = new QVBoxLayout(box);
            bl->setContentsMargins(12, 2, 0, 2);
            bl->setSpacing(6);
            for (const auto& m : quotes) {
                auto* q = new QLabel(QStringLiteral("“%1”").arg(m.text.toHtmlEscaped())
                                         + (m.sourceLabel.isEmpty() ? QString() : QStringLiteral("<br><span style='font-family:sans-serif;font-style:normal;font-size:12px;color:%1'>%2</span>")
                                                                                     .arg(th().textMuted, m.sourceLabel.toHtmlEscaped())),
                                     box);
                q->setObjectName(QStringLiteral("srQuote"));
                q->setWordWrap(true);
                q->setTextFormat(Qt::RichText);
                bl->addWidget(q);
            }
            cl->addWidget(box);
        }
    }
    grid->addWidget(col, 1);

    if (!m_reader) {
        auto* acts = new QFrame;
        acts->setObjectName(QStringLiteral("srActs"));
        auto* al = new QHBoxLayout(acts);
        al->setContentsMargins(2, 2, 2, 2);
        al->setSpacing(1);
        const auto btn = [&](const QString& text, const QString& tip, std::function<void()> fn) {
            auto* b = new QToolButton(acts);
            b->setObjectName(QStringLiteral("srAct"));
            b->setText(text);
            b->setToolTip(tip);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QToolButton::clicked, this, [fn]() { QTimer::singleShot(0, fn); });
            al->addWidget(b);
            return b;
        };
        btn(tr("+ abaixo"), tr("Nova regra logo abaixo"), [this, id]() { add(QStringLiteral("after"), id); });
        if (depth < 2) btn(tr("+ dentro"), tr("Sub-regra dentro desta"), [this, id]() { add(QStringLiteral("in"), id); });
        btn(QStringLiteral("↑"), tr("Subir"), [this, id]() { move(id, -1); });
        btn(QStringLiteral("↓"), tr("Descer"), [this, id]() { move(id, 1); });
        auto* lock = btn(QString(), r.secret ? tr("Segredo: fica fora das exportações") : tr("Marcar como segredo"), [this, id]() { toggleSecret(id); });
        lock->setIcon(QIcon(WorldCatalog::icon(QStringLiteral("lock"), r.secret ? QColor("#d98fa5") : tc(th().textMuted), 12, devicePixelRatioF())));
        btn(QStringLiteral("×"), tr("Apagar (vai pra lixeira)"), [this, id]() { trash(id); })->setProperty("danger", true);
        row->setActions(acts);
    }
    m_rows.insert(id, row);
    return row;
}

void SystemRulesPane::rebuild()
{
    m_names.clear();
    m_texts.clear();
    m_rows.clear();
    m_lastHtml.clear();
    m_lastName.clear();
    const int keep = m_scroll->verticalScrollBar()->value();
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("srPage"));
    auto* vl = new QVBoxLayout(page);
    vl->setContentsMargins(0, 0, 6, 24);
    vl->setSpacing(0);
    const auto* st = store();
    const auto* sy = st ? st->system(m_sys) : nullptr;
    m_sig = signature();
    if (!sy) {
        while (QLayoutItem* it = m_fixed->layout()->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
        m_fixed->hide();
        vl->addStretch(1);
        QWidget* old = m_scroll->takeWidget();
        m_scroll->setWidget(page);
        if (old) old->deleteLater();
        return;
    }
    while (QLayoutItem* it = m_fixed->layout()->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
    if (m_reader) {
        auto* rb = new QLabel(tr("Vendo como o leitor vê. Regras secretas ficam de fora."), m_fixed);
        rb->setObjectName(QStringLiteral("srReader"));
        rb->setWordWrap(true);
        m_fixed->layout()->addWidget(rb);
    }
    auto* head = new QWidget(page);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 4);
    auto* title = new QLabel(tr("Regras de %1").arg(sy->name), head);
    title->setObjectName(QStringLiteral("srTitle"));
    title->setFont(serif(22, true));
    title->setWordWrap(true);
    const int nr = SystemKit::countRules(sy->nodes, m_reader), ns = SystemKit::countSections(sy->nodes);
    auto* count = new QLabel((nr == 1 ? tr("1 regra") : tr("%1 regras").arg(nr)) + QStringLiteral(" ")
                                 + (ns == 1 ? tr("em 1 seção") : tr("em %1 seções").arg(ns)),
                             head);
    count->setObjectName(QStringLiteral("srCount"));
    hl->addWidget(title, 1);
    hl->addWidget(count, 0, Qt::AlignBottom);
    vl->addWidget(head);

    if (!m_trashedId.isEmpty() && !m_reader) {
        auto* bar = new QFrame(m_fixed);
        bar->setObjectName(QStringLiteral("srTrash"));
        auto* bl = new QHBoxLayout(bar);
        bl->setContentsMargins(10, 6, 10, 6);
        bl->setSpacing(8);
        auto* ic = new QLabel(bar);
        ic->setPixmap(WorldCatalog::icon(QStringLiteral("doc"), tc(th().textMuted), 14, devicePixelRatioF()));
        auto* msg = new QLabel(tr("“%1” foi pra lixeira.").arg(m_trashedName), bar);
        msg->setObjectName(QStringLiteral("srTrashMsg"));
        auto* undo = new QToolButton(bar);
        undo->setObjectName(QStringLiteral("srLink"));
        undo->setText(tr("Desfazer"));
        undo->setCursor(Qt::PointingHandCursor);
        connect(undo, &QToolButton::clicked, this, [this]() { QTimer::singleShot(0, this, [this]() { undoTrash(); }); });
        bl->addWidget(ic);
        bl->addWidget(msg);
        bl->addWidget(undo);
        bl->addStretch(1);
        m_fixed->layout()->addWidget(bar);
    }
    m_fixed->setVisible(m_fixed->layout()->count() > 0);
    if (m_fixed->isVisible()) m_fixed->layout()->setContentsMargins(0, 0, 6, 8);

    const auto no = SystemKit::numbering(sy->nodes);
    std::function<void(QVBoxLayout*, QWidget*, const QList<ConstrutorStore::Node>&, int)> rules =
        [&](QVBoxLayout* into, QWidget* host, const QList<ConstrutorStore::Node>& list, int depth) {
            for (const auto& r : list) {
                if (m_reader && r.secret) continue;
                if (r.type == NT::Section) {          // seção filha (Construtor antigo)
                    into->addWidget(buildSectionHead(host, r, no, depth + 1));
                    rules(into, host, r.children, depth);
                    continue;
                }
                into->addWidget(buildRule(host, r, no, depth));
                rules(into, host, r.children, depth + 1);
            }
        };
    bool any = false;
    for (const auto& n : sy->nodes) {
        if (m_reader && n.secret) continue;
        any = true;
        if (n.type == NT::Section) {
            vl->addSpacing(18);
            vl->addWidget(buildSectionHead(page, n, no));
            vl->addSpacing(6);
            rules(vl, page, n.children, 0);
        } else {
            vl->addWidget(buildRule(page, n, no, 0));
            rules(vl, page, n.children, 1);
        }
    }
    if (!any) {
        auto* empty = new QLabel(tr("Nenhuma regra ainda."), page);
        empty->setObjectName(QStringLiteral("srEmpty"));
        vl->addSpacing(10);
        vl->addWidget(empty);
    }
    if (!m_reader) {
        auto* addRow = new QWidget(page);
        auto* al = new QHBoxLayout(addRow);
        al->setContentsMargins(0, 16, 0, 0);
        al->setSpacing(6);
        const auto addBtn = [&](const QString& text, const QString& how) {
            auto* b = new QToolButton(addRow);
            b->setObjectName(QStringLiteral("srAdd"));
            b->setText(text);
            b->setCursor(Qt::PointingHandCursor);
            connect(b, &QToolButton::clicked, this, [this, how]() { QTimer::singleShot(0, this, [this, how]() { add(how, QString()); }); });
            al->addWidget(b);
        };
        addBtn(tr("+ Regra"), QStringLiteral("end"));
        addBtn(tr("+ Seção"), QStringLiteral("newsec"));
        al->addStretch(1);
        vl->addWidget(addRow);
    }
    vl->addStretch(1);

    QWidget* old = m_scroll->takeWidget();
    m_scroll->setWidget(page);
    if (old) old->deleteLater();
    m_scroll->verticalScrollBar()->setValue(keep);

    if (!m_focusId.isEmpty()) {
        const QString fid = m_focusId;
        m_focusId.clear();
        QTimer::singleShot(0, this, [this, fid]() {
            if (QLineEdit* e = m_names.value(fid)) {
                e->setFocus();
                e->selectAll();
                if (QWidget* row = m_rows.value(fid)) m_scroll->ensureWidgetVisible(row, 0, 60);
            }
        });
    }
    if (!m_flashId.isEmpty()) {
        const QString fid = m_flashId;
        m_flashId.clear();
        QTimer::singleShot(30, this, [this, fid]() {
            QWidget* row = m_rows.value(fid);
            if (!row) return;
            const int y = row->mapTo(m_scroll->widget(), QPoint(0, 0)).y();
            m_scroll->verticalScrollBar()->setValue(qMax(0, y - m_scroll->viewport()->height() / 2 + row->height() / 2));
            static_cast<RuleRow*>(row)->flash();
        });
    }
}

void SystemRulesPane::flashRule(const QString& nodeId)
{
    m_flashId = nodeId;
    rebuild();
}

// ---------------------------------------------------------------- ações

namespace {
// Lista que contém o nó, índice nela e o pai (vazio = raiz)
bool locateNode(const QList<ConstrutorStore::Node>& list, const QString& id, const QString& parent,
                const QList<ConstrutorStore::Node>** outList, int* outIndex, QString* outParent)
{
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].id == id) { *outList = &list; *outIndex = i; *outParent = parent; return true; }
        if (locateNode(list[i].children, id, list[i].id, outList, outIndex, outParent)) return true;
    }
    return false;
}
}

void SystemRulesPane::add(const QString& how, const QString& nodeId)
{
    ConstrutorStore* st = store();
    if (!st || m_reader) return;
    saveNow();
    const auto* sy = st->system(m_sys);
    if (!sy) return;
    QString nid;
    if (how == QStringLiteral("newsec")) {
        const QString sec = st->addNode(m_sys, QString(), NT::Section, QString());
        if (sec.isEmpty()) return;
        st->addNode(m_sys, sec, NT::Rule, QString());
        nid = sec;
    } else if (how == QStringLiteral("end")) {
        QString last;
        for (const auto& n : sy->nodes) if (n.type == NT::Section) last = n.id;
        nid = st->addNode(m_sys, last, NT::Rule, QString());
    } else if (how == QStringLiteral("in") || how == QStringLiteral("sec")) {
        nid = st->addNode(m_sys, nodeId, NT::Rule, QString());
    } else {   // "after"
        const QList<ConstrutorStore::Node>* list = nullptr;
        int index = -1;
        QString parent;
        if (!locateNode(sy->nodes, nodeId, QString(), &list, &index, &parent)) return;
        nid = st->addNode(m_sys, parent, NT::Rule, QString(), index + 1);
    }
    m_trashedId.clear();
    m_focusId = nid;
    rebuild();
}

void SystemRulesPane::move(const QString& nodeId, int delta)
{
    ConstrutorStore* st = store();
    if (!st) return;
    saveNow();
    if (!st->moveNode(m_sys, nodeId, delta)) return;
    m_flashId = nodeId;
    rebuild();
}

void SystemRulesPane::toggleSecret(const QString& nodeId)
{
    ConstrutorStore* st = store();
    const auto* sy = st ? st->system(m_sys) : nullptr;
    const auto* n = sy ? ConstrutorStore::findNodeIn(sy->nodes, nodeId) : nullptr;
    if (!n) return;
    saveNow();
    st->setNodeSecret(m_sys, nodeId, !n->secret);
    rebuild();
}

void SystemRulesPane::trash(const QString& nodeId)
{
    ConstrutorStore* st = store();
    const auto* sy = st ? st->system(m_sys) : nullptr;
    const auto* n = sy ? ConstrutorStore::findNodeIn(sy->nodes, nodeId) : nullptr;
    if (!n) return;
    saveNow();
    sy = st->system(m_sys);
    n = sy ? ConstrutorStore::findNodeIn(sy->nodes, nodeId) : nullptr;
    if (!n) return;
    m_trashedName = !n->name.trimmed().isEmpty() ? n->name : (n->type == NT::Section ? tr("Seção sem nome") : tr("Regra sem título"));
    m_dirty.remove(nodeId);
    if (!st->removeNode(m_sys, nodeId)) return;
    m_trashedId = nodeId;
    rebuild();
}

void SystemRulesPane::undoTrash()
{
    ConstrutorStore* st = store();
    if (!st || m_trashedId.isEmpty()) return;
    const QString id = m_trashedId;
    m_trashedId.clear();
    if (st->restoreNode(m_sys, id)) m_flashId = id;
    rebuild();
}

// ---------------------------------------------------------------- tema

void SystemRulesPane::applyTheme()
{
    const auto& t = th();
    const QColor acc = tc(t.accentDefault);
    const QString accSoft = QStringLiteral("rgba(%1,%2,%3,0.18)").arg(acc.red()).arg(acc.green()).arg(acc.blue());
    setStyleSheet(QStringLiteral(
        "#srPane,#srPage{background:transparent;}"
        "QScrollArea#srScroll{background:transparent;border:0;} QScrollArea#srScroll>QWidget>QWidget{background:transparent;}"
        "#srTitle{color:%2;} #srCount{color:%3;font-size:12.5px;}"
        "#srRoman{color:%5;font-weight:700;font-size:14px;}"
        "QLineEdit#srSecName,QLineEdit#srName{background:transparent;border:1px solid transparent;border-radius:6px;color:%2;padding:1px 4px;}"
        "QLineEdit#srSecName:hover,QLineEdit#srName:hover{border-color:%4;}"
        "QLineEdit#srSecName:focus,QLineEdit#srName:focus{border-color:%5;background:%1;}"
        "QLineEdit#srSecName[readOnly=\"true\"],QLineEdit#srName[readOnly=\"true\"]{border-color:transparent;background:transparent;}"
        "#srNo{color:%3;font-weight:700;font-size:13px;}"
        // padding:0px: a regra global `QTextEdit { padding: 80px 100px }` do Theme vale aqui também
        "QTextEdit#srText{background:transparent;color:%2;border:0;border-left:2px solid transparent;padding:0px 6px 0px 4px;selection-background-color:%7;}"
        "QTextEdit#srText:focus{border-left-color:%5;}"
        "#srActs{background:%8;border:1px solid %4;border-radius:8px;}"
        "QToolButton#srAct{background:transparent;border:0;border-radius:5px;color:%3;font-size:12px;font-weight:600;padding:3px 5px;}"
        "QToolButton#srAct:hover{background:%6;color:%2;} QToolButton#srAct[danger=\"true\"]:hover{color:#e0604f;}"
        "QToolButton#srQuotesBtn{background:transparent;border:0;color:%5;font-size:12px;font-weight:600;padding:2px 0 0 4px;}"
        "QToolButton#srQuotesBtn:hover{text-decoration:underline;}"
        "#srQuotes{border:0;border-left:2px solid rgba(217,119,87,0.45);margin:4px 0 2px 4px;}"
        "QLabel#srQuote{color:%3;font-family:Georgia;font-style:italic;font-size:15px;}"
        "QToolButton#srAdd{background:%6;border:0;border-radius:8px;color:%2;font-size:13px;font-weight:600;padding:7px 12px;}"
        "QToolButton#srAdd:hover{background:%7;}"
        "#srTrash{background:%6;border-radius:8px;} #srTrashMsg{color:%3;font-size:13px;}"
        "QToolButton#srLink{background:transparent;border:0;color:%5;font-weight:600;font-size:13px;}"
        "#srReader{color:#f0c3cf;background:rgba(217,143,165,0.10);border:1px solid rgba(217,143,165,0.35);border-radius:8px;padding:6px 10px;font-size:13px;}"
        "#srEmpty{color:%3;font-size:14px;}")
        .arg(t.appBackground, t.textPrimary, t.textMuted, t.subtleBorder, t.accentDefault, t.hoverOverlay, accSoft, t.panelBackground));
    if (!m_sys.isEmpty()) rebuild();
}
