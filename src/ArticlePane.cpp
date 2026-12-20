#include "ArticlePane.h"

#include "CharacterSheetPanel.h"
#include "ProjectModel.h"
#include "WorldStore.h"

#include "MemoriesStore.h"
#include "SpellHighlighter.h"
#include "ConstrutorStore.h"
#include "SystemKit.h"
#include "SystemRulesPane.h"
#include "Theme.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <functional>
#include <QMouseEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

using K = WorldStore::Kind;

namespace {
const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }
QColor alpha(QColor c, qreal a) { c.setAlphaF(a); return c; }

// Cores das marcas (as mesmas do Lab): dourado, azul, lilás, rosa.
QColor markColor(const QString& kind)
{
    if (kind == QStringLiteral("bm")) return QColor(227, 181, 107);
    if (kind == QStringLiteral("cm")) return QColor(143, 179, 201);
    if (kind == QStringLiteral("mem")) return QColor(199, 163, 217);
    return QColor(217, 143, 165);
}
}

// ================================================================ editor

ArticleEditor::ArticleEditor(QWidget* parent) : QTextEdit(parent)
{
    setAcceptRichText(true);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
}

void ArticleEditor::applyMark(const QString& id, int start, int end)
{
    QTextCursor c(document());
    c.setPosition(qBound(0, start, document()->characterCount() - 1));
    c.setPosition(qBound(0, end, document()->characterCount() - 1), QTextCursor::KeepAnchor);
    QTextCharFormat f;
    f.setProperty(MarkProperty, id);
    c.mergeCharFormat(f);
}

void ArticleEditor::removeMark(const QString& id)
{
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            if (!fr.isValid() || fr.charFormat().property(MarkProperty).toString() != id) continue;
            QTextCursor c(document());
            c.setPosition(fr.position());
            c.setPosition(fr.position() + fr.length(), QTextCursor::KeepAnchor);
            QTextCharFormat f = fr.charFormat();
            f.clearProperty(MarkProperty);
            c.setCharFormat(f);
        }
    }
    refreshDecor();
}

QList<WorldArticles::Mark> ArticleEditor::collectMarks(const QString& art) const
{
    QHash<QString, WorldArticles::Mark> found;
    QStringList order;
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            if (!fr.isValid()) continue;
            const QString id = fr.charFormat().property(MarkProperty).toString();
            if (id.isEmpty()) continue;
            if (!found.contains(id)) {
                WorldArticles::Mark m;
                m.id = id;
                m.art = art;
                m.kind = m_kinds.value(id);
                m.start = fr.position();
                m.end = fr.position() + fr.length();
                found.insert(id, m);
                order << id;
            } else {
                auto& m = found[id];
                m.start = qMin(m.start, fr.position());
                m.end = qMax(m.end, fr.position() + fr.length());
            }
        }
    }
    QList<WorldArticles::Mark> out;
    for (const QString& id : order) {
        auto m = found.value(id);
        QTextCursor c(document());
        c.setPosition(m.start);
        c.setPosition(m.end, QTextCursor::KeepAnchor);
        m.text = c.selectedText().replace(QChar::ParagraphSeparator, QLatin1Char(' '));
        out.append(m);
    }
    return out;
}

QString ArticleEditor::markAt(int pos, QString* kind) const
{
    const QTextBlock b = document()->findBlock(pos);
    for (auto it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment fr = it.fragment();
        if (fr.isValid() && pos >= fr.position() && pos < fr.position() + fr.length()) {
            const QString id = fr.charFormat().property(MarkProperty).toString();
            if (kind) *kind = m_kinds.value(id);
            return id;
        }
    }
    return {};
}

QString ArticleEditor::mentionAt(int pos) const
{
    for (const auto& h : m_mentions) if (pos >= h.start && pos < h.start + h.length) return h.key;
    return {};
}

void ArticleEditor::refreshDecor()
{
    QList<ExtraSelection> sels;
    // marcas: varre os pedaços com a propriedade (anda junto quando o texto muda)
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            if (!fr.isValid()) continue;
            const QString id = fr.charFormat().property(MarkProperty).toString();
            if (id.isEmpty()) continue;
            const QString kind = m_kinds.value(id);
            ExtraSelection s;
            s.cursor = QTextCursor(document());
            s.cursor.setPosition(fr.position());
            s.cursor.setPosition(fr.position() + fr.length(), QTextCursor::KeepAnchor);
            const QColor c = markColor(kind);
            if (kind == QStringLiteral("mem")) {
                s.format.setUnderlineStyle(QTextCharFormat::DashUnderline);
                s.format.setUnderlineColor(c);
            } else {
                s.format.setBackground(alpha(c, kind == QStringLiteral("sec") ? .22 : .2));
                s.format.setUnderlineStyle(kind == QStringLiteral("cm") ? QTextCharFormat::DotLine : QTextCharFormat::SingleUnderline);
                s.format.setUnderlineColor(c);
            }
            sels.append(s);
        }
    }
    const QColor acc = alpha(tc(th().accentDefault), .75);
    for (const auto& h : m_mentions) {
        ExtraSelection s;
        s.cursor = QTextCursor(document());
        const int max = document()->characterCount() - 1;
        if (h.start + h.length > max) continue;
        s.cursor.setPosition(h.start);
        s.cursor.setPosition(h.start + h.length, QTextCursor::KeepAnchor);
        s.format.setUnderlineStyle(QTextCharFormat::SingleUnderline);
        s.format.setUnderlineColor(acc);
        sels.append(s);
    }
    setExtraSelections(sels);
}

void ArticleEditor::mouseMoveEvent(QMouseEvent* e)
{
    QTextEdit::mouseMoveEvent(e);
    if (e->buttons() != Qt::NoButton) return;
    const int pos = cursorForPosition(e->position().toPoint()).position();
    const QRect r = cursorRect(cursorForPosition(e->position().toPoint()));
    const QString key = (qAbs(r.center().y() - e->position().y()) < r.height()) ? mentionAt(pos) : QString();
    viewport()->setCursor(!key.isEmpty() && (e->modifiers() & Qt::ControlModifier) ? Qt::PointingHandCursor : Qt::IBeamCursor);
    if (key == m_hoverKey) return;
    m_hoverKey = key;
    if (key.isEmpty()) emit mentionLeft();
    else emit mentionHovered(key, e->globalPosition().toPoint());
}

void ArticleEditor::mouseReleaseEvent(QMouseEvent* e)
{
    QTextEdit::mouseReleaseEvent(e);
    const int pos = cursorForPosition(e->position().toPoint()).position();
    if ((e->modifiers() & Qt::ControlModifier) && !mentionAt(pos).isEmpty()) { emit mentionActivated(mentionAt(pos)); return; }
    if (textCursor().hasSelection()) { emit selectionReady(); return; }
    QString kind;
    const QString id = markAt(pos, &kind);
    if (!id.isEmpty() && kind == QStringLiteral("cm")) emit commentClicked(id);
}

void ArticleEditor::leaveEvent(QEvent* e)
{
    QTextEdit::leaveEvent(e);
    if (!m_hoverKey.isEmpty()) { m_hoverKey.clear(); emit mentionLeft(); }
}

void ArticleEditor::keyReleaseEvent(QKeyEvent* e)
{
    QTextEdit::keyReleaseEvent(e);
    if ((e->modifiers() & Qt::ShiftModifier) && textCursor().hasSelection()) emit selectionReady();
}

// ================================================================ coluna

ArticlePane::ArticlePane(WorldCatalog* catalog, WorldArticles* book, QWidget* parent)
    : QWidget(parent), m_cat(catalog), m_book(book)
{
    setObjectName(QStringLiteral("apPane"));
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(600);
    connect(m_saveTimer, &QTimer::timeout, this, &ArticlePane::saveNow);
    m_mentionTimer = new QTimer(this);
    m_mentionTimer->setSingleShot(true);
    m_mentionTimer->setInterval(900);
    connect(m_mentionTimer, &QTimer::timeout, this, &ArticlePane::updateMentions);
    m_cardTimer = new QTimer(this);
    m_cardTimer->setSingleShot(true);
    buildUi();
    applyTheme();
}

void ArticlePane::buildUi()
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* col = new QWidget(this);
    m_col = col;
    // A lista de artigos fecha sozinha quando a pessoa volta pro texto (ou pra ficha):
    // abriu, escolheu, clicou pra escrever e ela sai da frente.
    qApp->installEventFilter(this);
    col->setObjectName(QStringLiteral("apCol"));
    auto* cl = new QVBoxLayout(col);
    cl->setContentsMargins(22, 10, 12, 10);
    cl->setSpacing(2);

    // barra fixa e pequena (pedido do Pe: "muito grande as opções. Menores.")
    m_toolbar = new QWidget(col);
    m_toolbar->setObjectName(QStringLiteral("apToolbar"));
    auto* tl = new QHBoxLayout(m_toolbar);
    tl->setContentsMargins(0, 6, 0, 4);
    tl->setSpacing(0);
    const auto fmtBtn = [&](const QString& cmd, const QString& text, const QString& tip) {
        auto* b = new QToolButton(m_toolbar);
        b->setObjectName(QStringLiteral("apFmt"));
        b->setText(text);
        b->setToolTip(tip);
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCursor(Qt::PointingHandCursor);
        QFont f(QStringLiteral("Georgia"));
        f.setPixelSize(12);
        f.setBold(cmd == QStringLiteral("bold"));
        f.setItalic(cmd == QStringLiteral("italic"));
        f.setUnderline(cmd == QStringLiteral("underline"));
        if (cmd == QStringLiteral("h")) { f = font(); f.setPixelSize(11); f.setBold(true); }
        b->setFont(f);
        connect(b, &QToolButton::clicked, this, [this, cmd]() { format(cmd); });
        m_fmtButtons.insert(cmd, b);
        tl->addWidget(b);
    };
    fmtBtn(QStringLiteral("bold"), QStringLiteral("B"), tr("Negrito"));
    fmtBtn(QStringLiteral("italic"), QStringLiteral("I"), tr("Itálico"));
    fmtBtn(QStringLiteral("underline"), QStringLiteral("U"), tr("Sublinhado"));
    auto* sep = new QFrame(m_toolbar);
    sep->setObjectName(QStringLiteral("apSep"));
    sep->setFixedSize(1, 12);
    tl->addSpacing(3);
    tl->addWidget(sep);
    tl->addSpacing(3);
    fmtBtn(QStringLiteral("h"), tr("Título"), tr("Título"));
    fmtBtn(QStringLiteral("list"), QString(), tr("Lista"));
    m_fmtButtons.value(QStringLiteral("list"))->setIcon(QIcon(WorldCatalog::icon(QStringLiteral("list"), tc(th().textMuted), 13, devicePixelRatioF())));
    tl->addStretch(1);
    cl->addWidget(m_toolbar);

    auto* head = new QWidget(col);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(6);
    m_crumb = new QLabel(head);
    m_crumb->setObjectName(QStringLiteral("apCrumb"));
    m_title = new QLineEdit(head);
    m_title->setObjectName(QStringLiteral("apTitle"));
    QFont tf(QStringLiteral("Georgia"));
    tf.setPixelSize(22);
    tf.setBold(true);
    m_title->setFont(tf);
    connect(m_title, &QLineEdit::editingFinished, this, [this]() {
        if (m_book->rename(m_owner, m_art, m_title->text().trimmed())) rebuildPanel();
    });
    m_secretBtn = new QToolButton(head);
    m_secretBtn->setObjectName(QStringLiteral("apSecret"));
    m_secretBtn->setCursor(Qt::PointingHandCursor);
    m_secretBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_secretBtn, &QToolButton::clicked, this, [this]() {
        const bool now = !m_book->isSecret(m_owner, m_art);
        if (m_art == QStringLiteral("virtual")) saveNow();
        m_book->setSecret(m_owner, m_art, now);
        loadArticle();
        rebuildPanel();
    });
    hl->addWidget(m_crumb);
    hl->addWidget(m_title, 1);
    hl->addWidget(m_secretBtn);
    cl->addWidget(head);

    m_readerBanner = new QLabel(tr("Vendo como o leitor vê. Segredos ficam de fora da bíblia exportada."), col);
    m_readerBanner->setObjectName(QStringLiteral("apReader"));
    m_readerBanner->setWordWrap(true);
    m_readerBanner->hide();
    cl->insertWidget(0, m_readerBanner);
    cl->insertWidget(0, makeSwitch(col));

    m_note = new QLabel(col);
    m_note->setObjectName(QStringLiteral("apNote"));
    m_note->setWordWrap(true);
    m_note->hide();
    cl->addWidget(m_note);

    m_editor = new ArticleEditor(col);
    m_editor->setObjectName(QStringLiteral("apEditor"));
    QFont ef(QStringLiteral("Georgia"));
    ef.setPixelSize(17);
    m_editor->document()->setDefaultFont(ef);
    m_editor->setPlaceholderText(tr("Escreva a lore aqui."));
    connect(m_editor, &QTextEdit::textChanged, this, [this]() {
        if (m_loading || m_reader) return;
        m_dirty = true;
        scheduleSave();
        m_mentionTimer->start();
        m_editor->refreshDecor();
    });
    connect(m_editor, &QTextEdit::cursorPositionChanged, this, [this]() {
        syncFormatButtons();
        if (!m_editor->textCursor().hasSelection()) hideSelectionMenu();
    });
    connect(m_editor, &ArticleEditor::selectionReady, this, &ArticlePane::showSelectionMenu);
    connect(m_editor, &ArticleEditor::commentClicked, this, [this](const QString& id) { m_commentIsNew = false; openCommentBox(id); });
    connect(m_editor, &ArticleEditor::mentionActivated, this, [this](const QString& key) { emit navigateRequested(key, {}); });
    connect(m_editor, &ArticleEditor::mentionHovered, this, &ArticlePane::hoverCard);
    connect(m_editor, &ArticleEditor::mentionLeft, this, &ArticlePane::leaveCard);
    connect(m_editor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() { hideSelectionMenu(); if (m_card) m_card->hide(); });
    cl->addWidget(m_editor, 1);
    root->addWidget(col, 1);

    m_panelBox = new QWidget(this);
    m_panelBox->setObjectName(QStringLiteral("apPanel"));
    m_panelBox->setFixedWidth(240);
    m_panelLayout = new QVBoxLayout(m_panelBox);
    m_panelLayout->setContentsMargins(10, 12, 8, 10);
    m_panelLayout->setSpacing(4);
    m_panelBox->hide();
    root->addWidget(m_panelBox);

    m_strip = new QWidget(this);
    m_strip->setObjectName(QStringLiteral("apStrip"));
    m_strip->setFixedWidth(40);
    m_stripLayout = new QVBoxLayout(m_strip);
    m_stripLayout->setContentsMargins(5, 12, 5, 10);
    m_stripLayout->setSpacing(4);
    root->addWidget(m_strip);

    // menu de seleção (preso dentro da coluna — a versão flutuante na tela sumia)
    m_selMenu = new QFrame(this);
    m_selMenu->setObjectName(QStringLiteral("apSelMenu"));
    auto* sl = new QHBoxLayout(m_selMenu);
    sl->setContentsMargins(3, 3, 3, 3);
    sl->setSpacing(1);
    const qreal dpr = devicePixelRatioF();
    const auto selBtn = [&](const QString& kind, const QString& icon, const QString& text) {
        auto* b = new QToolButton(m_selMenu);
        b->setObjectName(QStringLiteral("apSelBtn"));
        b->setText(text);
        b->setIcon(QIcon(WorldCatalog::icon(icon, markColor(kind), 14, dpr)));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [this, kind]() { markSelection(kind); });
        sl->addWidget(b);
        return b;
    };
    selBtn(QStringLiteral("bm"), QStringLiteral("bm"), tr("Marcador"));
    selBtn(QStringLiteral("cm"), QStringLiteral("cm"), tr("Comentário"));
    selBtn(QStringLiteral("mem"), QStringLiteral("mem"), tr("Memória"));
    m_secMenuBtn = selBtn(QStringLiteral("sec"), QStringLiteral("lock"), tr("Segredo"));
    m_selMenu->hide();

    m_toast = new QLabel(this);
    m_toast->setObjectName(QStringLiteral("apToast"));
    m_toast->hide();

    // Regras do sistema: ocupa a coluna inteira no lugar do artigo, da tira e do painel
    m_rules = new SystemRulesPane(m_cat, m_book, this);
    m_rules->setTopWidget(makeSwitch(m_rules));
    m_rules->hide();
    root->addWidget(m_rules, 1);
    connect(m_rules, &SystemRulesPane::navigateRequested, this, [this](const QString& key) { emit navigateRequested(key, {}); });
    connect(m_rules, &SystemRulesPane::mentionHovered, this, &ArticlePane::hoverCard);
    connect(m_rules, &SystemRulesPane::mentionLeft, this, &ArticlePane::leaveCard);
}

void ArticlePane::hoverCard(const QString& key, const QPoint& gp)
{
    m_cardTimer->disconnect();
    connect(m_cardTimer, &QTimer::timeout, this, [this, key, gp]() { showCard(key, gp); });
    m_cardTimer->start(220);
}

void ArticlePane::leaveCard()
{
    m_cardTimer->disconnect();
    connect(m_cardTimer, &QTimer::timeout, this, [this]() { if (m_card && !m_card->underMouse()) m_card->hide(); });
    m_cardTimer->start(250);
}

QWidget* ArticlePane::makeSwitch(QWidget* parent)
{
    auto* w = new QWidget(parent);
    w->setObjectName(QStringLiteral("apSwitch"));
    auto* hl = new QHBoxLayout(w);
    hl->setContentsMargins(0, 2, 0, 10);
    hl->setSpacing(4);
    for (const bool rules : {true, false}) {
        auto* b = new QToolButton(w);
        b->setObjectName(QStringLiteral("apSw"));
        b->setProperty("rules", rules);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, [this, rules]() {
            if (m_owner.isEmpty()) return;
            if (rules) showRules();
            else {
                m_rules->flush();
                m_artMode.insert(m_owner, true);
                syncMode();
            }
        });
        hl->addWidget(b);
    }
    hl->addStretch(1);
    w->hide();
    m_switches << w;
    return w;
}

bool ArticlePane::rulesShown() const
{
    WorldStore::Kind k;
    if (m_owner.isEmpty() || !WorldStore::splitOwnerKey(m_owner, &k, nullptr) || k != WorldStore::Kind::System) return false;
    return !m_artMode.value(m_owner, false);
}

void ArticlePane::showRules(const QString& flashNodeId)
{
    if (m_owner.isEmpty()) return;
    flush();
    m_artMode.insert(m_owner, false);
    syncMode();
    if (!flashNodeId.isEmpty()) m_rules->flashRule(flashNodeId);
}

void ArticlePane::refreshSwitches()
{
    WorldStore::Kind k;
    QString id;
    const bool sys = !m_owner.isEmpty() && WorldStore::splitOwnerKey(m_owner, &k, &id) && k == WorldStore::Kind::System;
    const auto* st = m_cat->sources().systems;
    const auto* sy = sys && st ? st->system(id) : nullptr;
    const int nr = sy ? SystemKit::countRules(sy->nodes, m_reader) : 0;
    int docs = 0;
    std::function<void(const QList<WorldArticles::Node>&)> f = [&](const QList<WorldArticles::Node>& l) {
        for (const auto& n : l) { if (!n.folder && n.id != QStringLiteral("virtual") && !(m_reader && n.secret)) ++docs; f(n.children); }
    };
    if (sys) f(m_book->tree(m_owner));
    const bool rules = rulesShown();
    const qreal dpr = devicePixelRatioF();
    for (QWidget* w : m_switches) {
        w->setVisible(sys);
        for (auto* b : w->findChildren<QToolButton*>(QStringLiteral("apSw"))) {
            const bool r = b->property("rules").toBool();
            b->setChecked(r == rules);
            b->setText(QStringLiteral("%1  %2").arg(r ? tr("Regras") : tr("Artigos")).arg(r ? nr : qMax(docs, 1)));
            b->setIcon(QIcon(WorldCatalog::icon(r ? QStringLiteral("rules") : QStringLiteral("doc"), tc(r == rules ? th().textPrimary : th().textMuted), 15, dpr)));
        }
    }
}

void ArticlePane::syncMode()
{
    const bool rules = rulesShown();
    m_col->setVisible(!rules);
    m_strip->setVisible(!rules && !m_owner.isEmpty());
    if (rules) {
        m_panelBox->hide();
        hideSelectionMenu();
        if (m_commentBox) m_commentBox->hide();
        WorldStore::Kind k;
        QString id;
        WorldStore::splitOwnerKey(m_owner, &k, &id);
        if (m_rules->systemId() != id) m_rules->setSystem(id);
        else m_rules->externalChanged();
    } else {
        m_panelBox->setVisible(!m_panel.isEmpty() && !m_owner.isEmpty());
    }
    m_rules->setVisible(rules);
    refreshSwitches();
}

void ArticlePane::applyTheme()
{
    const auto& t = th();
    const QColor acc = tc(t.accentDefault);
    const QString accSoft = QStringLiteral("rgba(%1,%2,%3,0.18)").arg(acc.red()).arg(acc.green()).arg(acc.blue());
    setStyleSheet(QStringLiteral(
        "#apPane{background:%1;}"
        "#apToolbar{border-top:1px solid %4;}"
        "QToolButton#apFmt{background:transparent;border:0;border-radius:5px;color:%3;min-width:22px;max-height:22px;padding:0 4px;}"
        "QToolButton#apFmt:hover{background:%6;color:%2;} QToolButton#apFmt:checked{background:%7;color:%5;}"
        "#apSep{background:%4;}"
        "#apCrumb{color:%3;font-size:12px;}"
        "QLineEdit#apTitle{background:transparent;border:1px solid transparent;border-radius:6px;color:%2;padding:1px 5px;}"
        "QLineEdit#apTitle:hover{border-color:%4;} QLineEdit#apTitle:focus{border-color:%5;}"
        "QLineEdit#apTitle[readOnly=\"true\"]{border-color:transparent;}"
        "QToolButton#apSecret{background:transparent;border:0;border-radius:6px;color:%3;font-size:12px;font-weight:600;padding:3px 8px;}"
        "QToolButton#apSecret:hover{color:%2;} QToolButton#apSecret:checked{background:rgba(217,143,165,0.16);color:#f0c3cf;}"
        "#apNote{color:%3;font-size:13px;padding:4px 0;}"
        "#apReader{color:#f0c3cf;background:rgba(217,143,165,0.10);border:1px solid rgba(217,143,165,0.35);border-radius:8px;padding:6px 10px;font-size:13px;}"
        // padding:0px: a regra global `QTextEdit { padding: 80px 100px }` (Theme) vale aqui também,
        // porque o Criador é filho da janela principal; sem isso o artigo virava uma coluninha
        "QTextEdit#apEditor{background:transparent;color:%2;border:0;padding:0px;selection-background-color:%7;}"
        "#apPanel{border-left:1px solid %4;}"
        "#apPanelTitle{color:%3;font-size:12.5px;font-weight:600;padding:0 4px 6px;}"
        "#apStrip{border-left:1px solid %4;}"
        "QToolButton#apStripBtn{background:transparent;border:0;border-radius:8px;min-width:30px;min-height:30px;}"
        "QToolButton#apStripBtn:hover,QToolButton#apStripBtn:checked{background:%6;}"
        "#apBadge{background:%5;color:#1c1b19;border-radius:8px;font-size:10px;font-weight:700;padding:0 4px;}"
        "#apStripSep{background:%4;}"
        "QTreeWidget#apTree{background:transparent;border:0;color:%3;font-size:14px;outline:0;}"
        "QTreeWidget#apTree::item{padding:4px 2px;border-radius:6px;} QTreeWidget#apTree::item:hover{background:%6;color:%2;}"
        "QTreeWidget#apTree::item:selected{background:%7;color:%2;}"
        "QToolButton#apNew{background:%6;color:%2;border:0;border-radius:7px;padding:6px;font-size:12.5px;font-weight:600;}"
        "#apHint{color:%3;font-size:12px;}"
        "#apItem{border-radius:7px;} #apItem:hover{background:%6;}"
        "QLabel#apQuote{color:%2;font-family:Georgia;font-style:italic;font-size:14px;}"
        "QLabel#apItemNote{color:%3;font-size:13px;} QLabel#apItemArt{color:%3;font-size:11.5px;}"
        "QToolButton#apX{background:transparent;border:0;color:%3;} QToolButton#apX:hover{color:#e0604f;}"
        "#apSelMenu,#apCommentBox,#apCard{background:%8;border:1px solid %4;border-radius:10px;}"
        "QToolButton#apSelBtn{background:transparent;border:0;border-radius:6px;color:%2;font-size:12px;font-weight:600;padding:4px 8px;}"
        "QToolButton#apSelBtn:hover{background:%6;}"
        "QTextEdit#apCommentEdit{background:%1;border:1px solid %4;border-radius:7px;color:%2;font-size:14px;padding:4px 6px;}"
        "QToolButton#apBtn{background:%5;color:#1c1b19;border:0;border-radius:7px;padding:5px 12px;font-weight:700;}"
        "QToolButton#apLink{background:transparent;border:0;color:%5;font-weight:600;}"
        "#apToast{background:rgba(199,163,217,0.18);color:#ecdcf4;border:1px solid rgba(199,163,217,0.45);border-radius:8px;padding:4px 10px;font-size:12.5px;font-weight:600;}"
        "QToolButton#apSw{background:transparent;border:1px solid %4;border-radius:8px;color:%3;font-size:13px;font-weight:600;padding:5px 11px;}"
        "QToolButton#apSw:hover{color:%2;} QToolButton#apSw:checked{background:%7;border-color:rgba(217,119,87,0.45);color:%2;}"
        "#apCardName{color:%2;font-family:Georgia;font-weight:700;font-size:16px;} #apCardSub{color:%3;font-size:12px;} #apCardStatus{color:%3;font-size:13px;}")
        .arg(t.appBackground, t.textPrimary, t.textMuted, t.subtleBorder, t.accentDefault, t.hoverOverlay, accSoft,
             t.panelBackground));
    if (m_rules) { m_rules->applyTheme(); refreshSwitches(); }
}

// ---------------------------------------------------------------- dono e artigo

void ArticlePane::setReaderMode(bool on)
{
    if (m_reader == on) return;
    flush();
    m_reader = on;
    m_readerBanner->setVisible(on);
    hideSelectionMenu();
    if (m_commentBox) m_commentBox->hide();
    if (on && !m_owner.isEmpty() && m_book->isSecret(m_owner, m_art)) {
        // o artigo aberto é secreto: abre o primeiro que o leitor pode ver
        QString first;
        std::function<void(const QList<WorldArticles::Node>&)> f = [&](const QList<WorldArticles::Node>& l) {
            for (const auto& n : l) { if (!first.isEmpty()) return; if (!n.folder && !n.secret) first = n.id; if (!n.secret) f(n.children); }
        };
        f(m_book->tree(m_owner));
        m_art = first;
    }
    loadArticle();
    rebuildStrip();
    rebuildPanel();
    m_rules->setReaderMode(on);
    syncMode();
}

void ArticlePane::setOwner(const QString& ownerKey)
{
    flush();
    hideSelectionMenu();
    if (m_commentBox) m_commentBox->hide();
    m_owner = ownerKey;
    m_targetFolder.clear();
    m_book->invalidateNames();
    m_art = ownerKey.isEmpty() ? QString() : m_book->firstArticle(ownerKey);
    loadArticle();
    rebuildStrip();
    rebuildPanel();
    if (!rulesShown()) m_rules->setSystem(QString());
    syncMode();
}

void ArticlePane::openArticle(const QString& art)
{
    if (art.isEmpty() || art == m_art) return;
    if (m_book->isFolder(m_owner, art)) { m_targetFolder = art; rebuildPanel(); return; }
    flush();
    m_art = art;
    loadArticle();
    rebuildPanel();
}

QString ArticlePane::sheetItemFor(const QString& owner, const QString& art) const
{
    if (art != QStringLiteral("main")) return {};
    WorldStore::Kind kind;
    QString id;
    if (!WorldStore::splitOwnerKey(owner, &kind, &id)) return {};
    if (kind != WorldStore::Kind::Character && kind != WorldStore::Kind::Item) return {};
    const ProjectModel* pm = m_cat->sources().project;
    const DrawerItem* it = pm ? pm->findDrawerItem(id) : nullptr;
    return it && it->isSheet ? id : QString();
}

void ArticlePane::loadArticle()
{
    m_loading = true;
    if (!m_spell && m_cat->sources().spell)
        m_spell = new SpellHighlighter(m_editor->document(), m_cat->sources().spell, m_editor);
    const QString html = m_owner.isEmpty() ? QString() : m_book->html(m_owner, m_art);
    m_editor->setHtml(html);
    // Ficha estruturada: no "Visão geral" a coluna mostra a própria ficha da gaveta (no modo
    // leitor continua o texto corrido, que esconde segredos).
    const QString sheetItem = m_reader ? QString() : sheetItemFor(m_owner, m_art);
    if (!sheetItem.isEmpty()) {
        const auto& src = m_cat->sources();
        if (!m_sheet && src.project) {
            m_sheet = new CharacterSheetPanel(src.project, src.elements, m_col);
            m_sheet->setContentFont(QFont(QStringLiteral("Georgia")));
            m_sheet->setFitWidth(true);
            m_sheet->setOpaquePaper(true);
            if (auto* cl = qobject_cast<QVBoxLayout*>(m_col->layout())) cl->insertWidget(cl->indexOf(m_editor) + 1, m_sheet, 1);
            connect(m_sheet, &CharacterSheetPanel::edited, this, [this]() {
                if (m_cat->sources().saveProject) m_cat->sources().saveProject();
            });
        }
        if (m_sheet && m_sheet->currentItemId() != sheetItem) m_sheet->openItem(sheetItem);
    }
    const bool sheetOn = m_sheet && !sheetItem.isEmpty();
    if (m_sheet) m_sheet->setVisible(sheetOn);
    m_editor->setVisible(!sheetOn);
    QHash<QString, QString> kinds;
    const QString plain = m_editor->toPlainText();
    for (const auto& m : m_book->marksOf(m_owner, m_art)) {
        int s = m.start, e = m.end;
        // O texto pode ter mudado por fora (o documento da gaveta é editado no editor principal):
        // se o trecho não está mais na posição, procura de novo.
        if (plain.mid(s, e - s).simplified() != m.text.simplified()) {
            const int at = m.text.isEmpty() ? -1 : plain.indexOf(m.text);
            if (at < 0) continue;
            s = at;
            e = at + m.text.size();
        }
        m_editor->applyMark(m.id, s, e);
        kinds.insert(m.id, m.kind);
    }
    m_editor->setMarkKinds(kinds);
    if (m_reader) {
        // tira os trechos secretos do que aparece (só leitura: nada disso é gravado)
        QList<WorldArticles::Mark> secrets;
        for (const auto& mk : m_editor->collectMarks(m_art)) if (kinds.value(mk.id) == QStringLiteral("sec")) secrets.append(mk);
        std::sort(secrets.begin(), secrets.end(), [](const auto& x, const auto& y) { return x.start > y.start; });
        for (const auto& mk : secrets) {
            QTextCursor c(m_editor->document());
            c.setPosition(mk.start);
            c.setPosition(mk.end, QTextCursor::KeepAnchor);
            c.removeSelectedText();
        }
    }
    QString note;
    const bool canEdit = !m_owner.isEmpty() && m_book->editable(m_owner, m_art, &note);
    m_editor->setReadOnly(m_reader || (!canEdit && m_art != QStringLiteral("virtual")));
    m_note->setText(note);
    m_note->setVisible(!note.isEmpty() && !sheetOn);
    const QStringList path = m_book->path(m_owner, m_art);
    m_crumb->setText(path.isEmpty() ? QString() : path.join(QStringLiteral(" › ")) + QStringLiteral(" ›"));
    m_crumb->setVisible(!path.isEmpty());
    m_title->setText(m_book->title(m_owner, m_art));
    m_title->setCursorPosition(0);
    const bool renamable = m_art.startsWith(QStringLiteral("w:")) || m_art.startsWith(QStringLiteral("p:"));
    m_title->setReadOnly(!renamable);
    m_title->setToolTip(renamable ? tr("Clique pra renomear") : QString());
    const bool secret = m_book->isSecret(m_owner, m_art);
    m_secretBtn->setCheckable(true);
    m_secretBtn->setChecked(secret);
    m_secretBtn->setText(secret ? tr("Secreto") : tr("Segredo"));
    m_secretBtn->setIcon(QIcon(WorldCatalog::icon(QStringLiteral("lock"), secret ? QColor("#f0c3cf") : tc(th().textMuted), 12, devicePixelRatioF())));
    m_secretBtn->setToolTip(secret ? tr("Artigo secreto: fica fora das exportações") : tr("Marcar o artigo inteiro como segredo"));
    m_secretBtn->setVisible(!m_owner.isEmpty() && !m_reader);
    m_toolbar->setEnabled(canEdit || m_art == QStringLiteral("virtual"));
    m_toolbar->setVisible(!m_reader && !sheetOn);
    m_title->setReadOnly(m_reader || m_title->isReadOnly());
    m_loading = false;
    m_dirty = false;
    updateMentions();
    syncFormatButtons();
}

void ArticlePane::externalChanged()
{
    m_book->invalidateNames();
    if (m_owner.isEmpty()) return;
    if (!m_editor->hasFocus() && !m_dirty && m_book->html(m_owner, m_art) != m_editor->toHtml()) {
        // Só recarrega o texto se ninguém está digitando aqui.
        const QString currentArt = m_art;
        const auto t = m_book->tree(m_owner);
        bool exists = false;
        std::function<void(const QList<WorldArticles::Node>&)> f = [&](const QList<WorldArticles::Node>& l) {
            for (const auto& n : l) { if (n.id == currentArt) exists = true; f(n.children); }
        };
        f(t);
        if (!exists) m_art = m_book->firstArticle(m_owner);
        loadArticle();
    } else {
        updateMentions();
    }
    rebuildStrip();
    rebuildPanel();
    syncMode();
}

// ---------------------------------------------------------------- gravação

void ArticlePane::scheduleSave() { if (!m_reader) m_saveTimer->start(); }

void ArticlePane::flush()
{
    if (m_dirty) saveNow();
    if (m_rules) m_rules->flush();
}

void ArticlePane::saveNow()
{
    m_saveTimer->stop();
    if (m_owner.isEmpty() || !m_dirty) return;
    m_dirty = false;
    const QString html = m_editor->document()->isEmpty() ? QString() : m_editor->toHtml();
    const QString before = m_art;
    m_art = m_book->setHtml(m_owner, m_art, html);
    // Posições das marcas andaram junto com o texto: grava de novo, mantendo nota e memória.
    QHash<QString, WorldArticles::Mark> old;
    for (const auto& m : m_book->marksOf(m_owner, before)) old.insert(m.id, m);
    QList<WorldArticles::Mark> now;
    for (auto m : m_editor->collectMarks(m_art)) {
        const auto o = old.value(m.id);
        m.kind = o.kind.isEmpty() ? m.kind : o.kind;
        m.note = o.note;
        m.memId = o.memId;
        now.append(m);
    }
    if (before != m_art) m_book->setMarksOf(m_owner, before, {});
    m_book->setMarksOf(m_owner, m_art, now);
    if (before != m_art) rebuildPanel();
    rebuildStrip();
}

void ArticlePane::updateMentions()
{
    if (m_owner.isEmpty()) { m_editor->setMentions({}); return; }
    m_editor->setMentions(m_book->findNames(m_editor->toPlainText(), m_owner));
}

// ---------------------------------------------------------------- formatação

void ArticlePane::format(const QString& cmd)
{
    if (m_editor->isReadOnly()) return;
    m_editor->setFocus();
    QTextCursor c = m_editor->textCursor();
    if (cmd == QStringLiteral("bold") || cmd == QStringLiteral("italic") || cmd == QStringLiteral("underline")) {
        const QTextCharFormat cur = c.charFormat();
        QTextCharFormat f;
        if (cmd == QStringLiteral("bold")) f.setFontWeight(cur.fontWeight() >= QFont::Bold ? QFont::Normal : QFont::Bold);
        if (cmd == QStringLiteral("italic")) f.setFontItalic(!cur.fontItalic());
        if (cmd == QStringLiteral("underline")) f.setFontUnderline(!cur.fontUnderline());
        m_editor->mergeCurrentCharFormat(f);
    } else if (cmd == QStringLiteral("h")) {
        QTextBlockFormat bf = c.blockFormat();
        const bool on = bf.headingLevel() == 3;
        bf.setHeadingLevel(on ? 0 : 3);
        c.beginEditBlock();
        c.setBlockFormat(bf);
        QTextCursor b(c.block());
        b.movePosition(QTextCursor::StartOfBlock);
        b.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        QTextCharFormat cf;
        cf.setFontWeight(on ? QFont::Normal : QFont::Bold);
        cf.setFontPointSize(on ? m_editor->document()->defaultFont().pointSizeF() > 0 ? m_editor->document()->defaultFont().pointSizeF() : 13 : 16);
        b.mergeCharFormat(cf);
        c.endEditBlock();
    } else if (cmd == QStringLiteral("list")) {
        c.beginEditBlock();
        if (QTextList* l = c.currentList()) {
            QTextBlockFormat bf = c.blockFormat();
            l->remove(c.block());
            bf.setIndent(0);
            c.setBlockFormat(bf);
        } else {
            c.createList(QTextListFormat::ListDisc);
        }
        c.endEditBlock();
    }
    syncFormatButtons();
}

void ArticlePane::syncFormatButtons()
{
    const QTextCursor c = m_editor->textCursor();
    const QTextCharFormat f = c.charFormat();
    if (auto* b = m_fmtButtons.value(QStringLiteral("bold"))) b->setChecked(f.fontWeight() >= QFont::Bold && c.blockFormat().headingLevel() == 0);
    if (auto* b = m_fmtButtons.value(QStringLiteral("italic"))) b->setChecked(f.fontItalic());
    if (auto* b = m_fmtButtons.value(QStringLiteral("underline"))) b->setChecked(f.fontUnderline());
    if (auto* b = m_fmtButtons.value(QStringLiteral("h"))) b->setChecked(c.blockFormat().headingLevel() == 3);
    if (auto* b = m_fmtButtons.value(QStringLiteral("list"))) b->setChecked(c.currentList() != nullptr);
}

// ---------------------------------------------------------------- tira e painel

void ArticlePane::rebuildStrip()
{
    while (QLayoutItem* it = m_stripLayout->takeAt(0)) {
        if (it->widget()) { it->widget()->hide(); it->widget()->deleteLater(); }
        delete it;
    }
    m_strip->setVisible(!m_owner.isEmpty());
    if (m_owner.isEmpty()) return;
    const qreal dpr = devicePixelRatioF();
    const auto marks = m_book->marks(m_owner);
    const auto count = [&marks](const QString& k) { int n = 0; for (const auto& m : marks) if (m.kind == k) ++n; return n; };
    int docs = 0;
    std::function<void(const QList<WorldArticles::Node>&)> f = [&](const QList<WorldArticles::Node>& l) {
        for (const auto& n : l) { if (!n.folder && n.id != QStringLiteral("virtual")) ++docs; f(n.children); }
    };
    f(m_book->tree(m_owner));
    const auto btn = [&](const QString& icon, const QString& tip, int badge, const QString& panel, std::function<void()> act) {
        auto* b = new QToolButton(m_strip);
        b->setObjectName(QStringLiteral("apStripBtn"));
        const bool on = !panel.isEmpty() && m_panel == panel;
        b->setIcon(QIcon(WorldCatalog::icon(icon, on ? tc(th().accentDefault) : tc(th().textMuted), 17, dpr)));
        b->setIconSize(QSize(17, 17));
        b->setToolTip(tip);
        b->setCheckable(!panel.isEmpty());
        b->setChecked(on);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [act]() { act(); });
        if (badge > 0) {
            auto* l = new QLabel(QString::number(badge), b);
            l->setObjectName(QStringLiteral("apBadge"));
            l->adjustSize();
            l->move(30 - l->width() + 4, -2);
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        m_stripLayout->addWidget(b, 0, Qt::AlignHCenter);
    };
    btn(QStringLiteral("tree"), tr("Artigos e pastas"), docs > 1 ? docs : 0, QStringLiteral("tree"), [this]() { setPanel(QStringLiteral("tree")); });
    btn(QStringLiteral("docplus"), tr("Novo artigo"), 0, {}, [this]() {
        flush();
        const QString id = m_book->add(m_owner, m_targetFolder, false, tr("Novo artigo"));
        if (id.isEmpty()) return;
        m_art = id;
        m_renaming = id;
        m_panel = QStringLiteral("tree");
        loadArticle();
        rebuildStrip();
        rebuildPanel();
    });
    btn(QStringLiteral("folderplus"), tr("Nova pasta"), 0, {}, [this]() {
        const QString id = m_book->add(m_owner, m_targetFolder, true, tr("Nova pasta"));
        if (id.isEmpty()) return;
        m_targetFolder = id;
        m_renaming = id;
        m_panel = QStringLiteral("tree");
        rebuildStrip();
        rebuildPanel();
    });
    auto* sep = new QFrame(m_strip);
    sep->setObjectName(QStringLiteral("apStripSep"));
    sep->setFixedSize(18, 1);
    m_stripLayout->addSpacing(4);
    m_stripLayout->addWidget(sep, 0, Qt::AlignHCenter);
    m_stripLayout->addSpacing(4);
    btn(QStringLiteral("bm"), tr("Marcadores"), count(QStringLiteral("bm")), QStringLiteral("bm"), [this]() { setPanel(QStringLiteral("bm")); });
    btn(QStringLiteral("cm"), tr("Comentários"), count(QStringLiteral("cm")), QStringLiteral("cm"), [this]() { setPanel(QStringLiteral("cm")); });
    btn(QStringLiteral("mem"), tr("Memórias (Pensário)"), count(QStringLiteral("mem")), QStringLiteral("mem"), [this]() { setPanel(QStringLiteral("mem")); });
    m_stripLayout->addStretch(1);
}

void ArticlePane::setPanel(const QString& panel)
{
    m_panel = m_panel == panel ? QString() : panel;
    rebuildStrip();
    rebuildPanel();
}

void ArticlePane::rebuildPanel()
{
    while (QLayoutItem* it = m_panelLayout->takeAt(0)) {
        if (it->widget()) { it->widget()->hide(); it->widget()->deleteLater(); }
        delete it;
    }
    m_panelBox->setVisible(!m_panel.isEmpty() && !m_owner.isEmpty());
    // Com a árvore ou as listas abertas, o texto não pode ficar espremido.
    setMinimumWidth(m_panelBox->isVisibleTo(this) ? 640 : 360);
    if (m_panel.isEmpty() || m_owner.isEmpty()) return;
    const qreal dpr = devicePixelRatioF();
    const QString ownerName = m_cat->nameByKey(m_owner);
    auto* title = new QLabel(m_panelBox);
    title->setObjectName(QStringLiteral("apPanelTitle"));
    title->setWordWrap(true);
    m_panelLayout->addWidget(title);

    if (m_panel == QStringLiteral("tree")) {
        title->setText(tr("Artigos de %1").arg(ownerName));
        auto* tree = new QTreeWidget(m_panelBox);
        tree->setObjectName(QStringLiteral("apTree"));
        tree->setHeaderHidden(true);
        tree->setIndentation(14);
        tree->setRootIsDecorated(true);
        tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
        QTreeWidgetItem* toEdit = nullptr;
        std::function<void(const QList<WorldArticles::Node>&, QTreeWidgetItem*)> add = [&](const QList<WorldArticles::Node>& list, QTreeWidgetItem* parent) {
            for (const auto& n : list) {
                if (m_reader && n.secret) continue;
                auto* it = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
                it->setText(0, n.name);
                it->setData(0, Qt::UserRole, n.id);
                it->setIcon(0, QIcon(WorldCatalog::icon(n.folder ? QStringLiteral("folder") : (n.secret ? QStringLiteral("lock") : QStringLiteral("doc")),
                                                        n.secret ? QColor("#d98fa5") : tc(th().textMuted), 15, dpr)));
                const bool renamable = n.id.startsWith(QStringLiteral("w:")) || n.id.startsWith(QStringLiteral("p:"));
                if (renamable) it->setFlags(it->flags() | Qt::ItemIsEditable);
                if (n.id == m_art) it->setSelected(true);
                if (n.id == m_targetFolder) { QFont f = it->font(0); f.setBold(true); it->setFont(0, f); }
                if (n.id == m_renaming) toEdit = it;
                add(n.children, it);
                if (n.folder) it->setExpanded(true);
            }
        };
        add(m_book->tree(m_owner), nullptr);
        connect(tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* it) {
            const QString id = it->data(0, Qt::UserRole).toString();
            if (m_book->isFolder(m_owner, id)) {
                m_targetFolder = m_targetFolder == id ? QString() : id;
                QTimer::singleShot(0, this, [this]() { rebuildPanel(); });
            } else {
                QTimer::singleShot(0, this, [this, id]() { openArticle(id); });
            }
        });
        connect(tree, &QTreeWidget::itemDoubleClicked, tree, [tree](QTreeWidgetItem* it) {
            if (it->flags() & Qt::ItemIsEditable) tree->editItem(it, 0);
        });
        connect(tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* it) {
            const QString id = it->data(0, Qt::UserRole).toString();
            if (m_book->rename(m_owner, id, it->text(0).trimmed()) && id == m_art) m_title->setText(it->text(0).trimmed());
        });
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(tree, &QTreeWidget::customContextMenuRequested, this, [this, tree](const QPoint& p) {
            QTreeWidgetItem* it = tree->itemAt(p);
            if (!it) return;
            const QString id = it->data(0, Qt::UserRole).toString();
            if (!m_book->canTrash(m_owner, id)) return;
            QMenu menu(tree);
            menu.addAction(tr("Mandar pra lixeira"), this, [this, id]() {
                flush();
                m_book->trash(m_owner, id);
                if (id == m_art) { m_art = m_book->firstArticle(m_owner); loadArticle(); }
                rebuildStrip();
                rebuildPanel();
            });
            menu.exec(tree->viewport()->mapToGlobal(p));
        });
        m_panelLayout->addWidget(tree, 1);
        if (toEdit) {
            tree->setCurrentItem(toEdit);
            QTimer::singleShot(0, tree, [tree, toEdit]() { tree->editItem(toEdit, 0); });
            m_renaming.clear();
        }
        auto* row = new QWidget(m_panelBox);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 6, 0, 0);
        rl->setSpacing(4);
        auto* na = new QToolButton(row);
        na->setObjectName(QStringLiteral("apNew"));
        na->setText(tr("+ Artigo"));
        na->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto* nf = new QToolButton(row);
        nf->setObjectName(QStringLiteral("apNew"));
        nf->setText(tr("+ Pasta"));
        nf->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(na, &QToolButton::clicked, this, [this]() {
            flush();
            const QString id = m_book->add(m_owner, m_targetFolder, false, tr("Novo artigo"));
            if (id.isEmpty()) return;
            m_art = id; m_renaming = id; loadArticle(); rebuildStrip(); rebuildPanel();
        });
        connect(nf, &QToolButton::clicked, this, [this]() {
            const QString id = m_book->add(m_owner, m_targetFolder, true, tr("Nova pasta"));
            if (id.isEmpty()) return;
            m_targetFolder = id; m_renaming = id; rebuildStrip(); rebuildPanel();
        });
        rl->addWidget(na);
        rl->addWidget(nf);
        m_panelLayout->addWidget(row);
        auto* hint = new QLabel(m_targetFolder.isEmpty() ? tr("Novos itens entram na raiz. Dois cliques renomeiam; o botão direito manda pra lixeira.")
                                                         : tr("Novos itens entram em “%1”. Dois cliques renomeiam.").arg(m_book->title(m_owner, m_targetFolder)),
                                m_panelBox);
        hint->setObjectName(QStringLiteral("apHint"));
        hint->setWordWrap(true);
        m_panelLayout->addWidget(hint);
        return;
    }

    const QString kind = m_panel;
    title->setText((kind == QStringLiteral("bm") ? tr("Marcadores de %1") : kind == QStringLiteral("cm") ? tr("Comentários de %1") : tr("Memórias de %1")).arg(ownerName));
    int n = 0;
    for (const auto& m : m_book->marks(m_owner)) {
        if (m.kind != kind) continue;
        if (m_reader && m_book->isSecret(m_owner, m.art)) continue;
        ++n;
        auto* item = new QWidget(m_panelBox);
        item->setObjectName(QStringLiteral("apItem"));
        item->setAttribute(Qt::WA_StyledBackground);
        auto* il = new QHBoxLayout(item);
        il->setContentsMargins(6, 5, 2, 5);
        il->setSpacing(2);
        auto* texts = new QWidget(item);
        auto* tl = new QVBoxLayout(texts);
        tl->setContentsMargins(0, 0, 0, 0);
        tl->setSpacing(2);
        QString q = m.text;
        if (q.size() > 90) q = q.left(88) + QStringLiteral("…");
        auto* quote = new QLabel(QStringLiteral("“%1”").arg(q), texts);
        quote->setObjectName(QStringLiteral("apQuote"));
        quote->setWordWrap(true);
        tl->addWidget(quote);
        if (!m.note.isEmpty()) {
            auto* note = new QLabel(m.note, texts);
            note->setObjectName(QStringLiteral("apItemNote"));
            note->setWordWrap(true);
            tl->addWidget(note);
        }
        auto* art = new QLabel(m_book->title(m_owner, m.art), texts);
        art->setObjectName(QStringLiteral("apItemArt"));
        tl->addWidget(art);
        il->addWidget(texts, 1);
        texts->setCursor(Qt::PointingHandCursor);
        texts->installEventFilter(this);
        texts->setProperty("jumpArt", m.art);
        texts->setProperty("jumpMark", m.id);
        auto* x = new QToolButton(item);
        x->setObjectName(QStringLiteral("apX"));
        x->setText(QStringLiteral("×"));
        x->setToolTip(kind == QStringLiteral("mem") ? tr("Tira a marca. A memória continua no Pensário.") : tr("Tirar a marca"));
        const QString id = m.id, artId = m.art;
        connect(x, &QToolButton::clicked, this, [this, id, artId]() {
            flush();
            m_book->removeMark(m_owner, id);
            if (artId == m_art) { m_editor->removeMark(id); }
            rebuildStrip();
            rebuildPanel();
        });
        il->addWidget(x, 0, Qt::AlignTop);
        m_panelLayout->addWidget(item);
    }
    if (n == 0) {
        auto* empty = new QLabel(kind == QStringLiteral("mem") ? tr("Selecione um trecho do artigo e escolha Memória. Ela vai pro Pensário.")
                                                                : kind == QStringLiteral("bm") ? tr("Selecione um trecho do artigo e escolha Marcador.")
                                                                                               : tr("Selecione um trecho do artigo e escolha Comentário."),
                                 m_panelBox);
        empty->setObjectName(QStringLiteral("apHint"));
        empty->setWordWrap(true);
        m_panelLayout->addWidget(empty);
    }
    if (kind == QStringLiteral("mem") && m_cat->sources().memories) {
        auto* total = new QLabel(tr("%1 memórias no Pensário do projeto.").arg(m_cat->sources().memories->projectMemories().size()), m_panelBox);
        total->setObjectName(QStringLiteral("apHint"));
        m_panelLayout->addWidget(total);
    }
    m_panelLayout->addStretch(1);
}

bool ArticlePane::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress && m_panel == QStringLiteral("tree") && m_col && watched->isWidgetType()) {
        auto* w = static_cast<QWidget*>(watched);
        if ((w == m_col || m_col->isAncestorOf(w)) && w->window() == window()) {
            QTimer::singleShot(0, this, [this]() {
                if (m_panel != QStringLiteral("tree")) return;
                m_panel.clear();
                rebuildStrip();
                rebuildPanel();
            });
        }
    }
    if (event->type() == QEvent::MouseButtonRelease && watched->property("jumpMark").isValid()) {
        const QString art = watched->property("jumpArt").toString();
        const QString mark = watched->property("jumpMark").toString();
        QTimer::singleShot(0, this, [this, art, mark]() {
            if (art != m_art) { flush(); m_art = art; loadArticle(); }
            for (const auto& m : m_editor->collectMarks(m_art)) if (m.id == mark) {
                QTextCursor c(m_editor->document());
                c.setPosition(m.start);
                c.setPosition(m.end, QTextCursor::KeepAnchor);
                m_editor->setTextCursor(c);
                m_editor->ensureCursorVisible();
                m_editor->setFocus();
            }
        });
        return true;
    }
    if (event->type() == QEvent::Leave && watched == m_card) m_card->hide();
    return QWidget::eventFilter(watched, event);
}

// ---------------------------------------------------------------- menu de seleção, comentário, cartão

void ArticlePane::showSelectionMenu()
{
    if (m_editor->isReadOnly() && m_art != QStringLiteral("virtual")) return;
    const QTextCursor c = m_editor->textCursor();
    if (!c.hasSelection()) return;
    QString kind;
    m_editor->markAt(c.selectionStart(), &kind);
    m_secMenuBtn->setText(kind == QStringLiteral("sec") ? tr("Tirar segredo") : tr("Segredo"));
    m_selMenu->adjustSize();
    QTextCursor s(m_editor->document());
    s.setPosition(c.selectionStart());
    const QRect r = m_editor->cursorRect(s);
    QPoint p = m_editor->viewport()->mapTo(this, r.topLeft());
    int x = qBound(4, p.x(), width() - m_selMenu->width() - 4);
    int y = p.y() - m_selMenu->height() - 6;
    if (y < 0) y = p.y() + r.height() + 6;
    m_selMenu->move(x, y);
    m_selMenu->show();
    m_selMenu->raise();
}

void ArticlePane::hideSelectionMenu()
{
    if (m_selMenu && !m_selMenu->underMouse()) m_selMenu->hide();
}

void ArticlePane::markSelection(const QString& kind)
{
    m_selMenu->hide();
    QTextCursor c = m_editor->textCursor();
    if (!c.hasSelection()) return;
    const int start = c.selectionStart(), end = c.selectionEnd();
    QString existingKind;
    const QString existing = m_editor->markAt(start, &existingKind);
    if (kind == QStringLiteral("sec") && existingKind == QStringLiteral("sec")) {
        flush();
        m_book->removeMark(m_owner, existing);
        m_editor->removeMark(existing);
        m_toast->setText(tr("Deixou de ser segredo"));
    } else {
        if (m_art == QStringLiteral("virtual")) { m_dirty = true; saveNow(); }
        WorldArticles::Mark m;
        m.id = WorldArticles::newMarkId();
        m.kind = kind;
        m.art = m_art;
        m.start = start;
        m.end = end;
        m.text = c.selectedText().replace(QChar::ParagraphSeparator, QLatin1Char(' ')).simplified();
        if (kind == QStringLiteral("mem")) {
            if (auto* mem = m_cat->sources().memories) {
                MemoriesStore::Memory memo;
                memo.text = m.text;
                memo.targetType = QStringLiteral("project");
                memo.sourceType = QStringLiteral("world");
                memo.sourceLabel = tr("Criador de Mundos · %1 › %2").arg(m_cat->nameByKey(m_owner), m_book->title(m_owner, m_art));
                memo.itemId = m_owner;
                m.memId = mem->add(memo);
            }
            m_toast->setText(tr("Guardado no Pensário"));
        } else {
            m_toast->setText(kind == QStringLiteral("bm") ? tr("Marcador criado") : kind == QStringLiteral("sec") ? tr("Marcado como segredo") : QString());
        }
        m_book->addMark(m_owner, m);
        QHash<QString, QString> kinds;
        for (const auto& mk : m_book->marksOf(m_owner, m_art)) kinds.insert(mk.id, mk.kind);
        m_loading = true;
        m_editor->applyMark(m.id, start, end);
        m_loading = false;
        m_editor->setMarkKinds(kinds);
        c.clearSelection();
        m_editor->setTextCursor(c);
        if (kind == QStringLiteral("cm")) { m_commentIsNew = true; openCommentBox(m.id); }
    }
    rebuildStrip();
    rebuildPanel();
    if (!m_toast->text().isEmpty()) {
        m_toast->adjustSize();
        m_toast->move(width() - m_toast->width() - 56, 8);
        m_toast->show();
        m_toast->raise();
        QTimer::singleShot(1800, m_toast, &QWidget::hide);
    }
}

void ArticlePane::openCommentBox(const QString& markId)
{
    WorldArticles::Mark mark;
    bool found = false;
    for (const auto& m : m_book->marks(m_owner)) if (m.id == markId) { mark = m; found = true; }
    if (!found) return;
    if (!m_commentBox) {
        m_commentBox = new QFrame(this);
        m_commentBox->setObjectName(QStringLiteral("apCommentBox"));
        m_commentBox->setFixedWidth(300);
    }
    if (m_commentBox->layout()) {
        QLayout* old = m_commentBox->layout();
        while (QLayoutItem* it = old->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
        delete old;
    }
    m_commentId = markId;
    auto* vl = new QVBoxLayout(m_commentBox);
    vl->setContentsMargins(10, 10, 10, 10);
    vl->setSpacing(6);
    auto* q = new QLabel(QStringLiteral("“%1”").arg(mark.text.left(60)), m_commentBox);
    q->setObjectName(QStringLiteral("apQuote"));
    vl->addWidget(q);
    m_commentEdit = new QTextEdit(m_commentBox);
    m_commentEdit->setObjectName(QStringLiteral("apCommentEdit"));
    m_commentEdit->setAcceptRichText(false);
    m_commentEdit->setPlainText(mark.note);
    m_commentEdit->setPlaceholderText(tr("Seu comentário"));
    m_commentEdit->setFixedHeight(72);
    vl->addWidget(m_commentEdit);
    auto* row = new QWidget(m_commentBox);
    auto* rl = new QHBoxLayout(row);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(8);
    const auto removeMark = [this]() {
        flush();
        m_book->removeMark(m_owner, m_commentId);
        m_editor->removeMark(m_commentId);
    };
    if (!m_commentIsNew) {
        auto* del = new QToolButton(row);
        del->setObjectName(QStringLiteral("apLink"));
        del->setText(tr("Excluir"));
        connect(del, &QToolButton::clicked, this, [this, removeMark]() { removeMark(); m_commentBox->hide(); rebuildStrip(); rebuildPanel(); });
        rl->addWidget(del);
    }
    rl->addStretch(1);
    auto* cancel = new QToolButton(row);
    cancel->setObjectName(QStringLiteral("apLink"));
    cancel->setText(tr("Cancelar"));
    connect(cancel, &QToolButton::clicked, this, [this, removeMark]() {
        if (m_commentIsNew) removeMark();
        m_commentBox->hide();
        rebuildStrip();
        rebuildPanel();
    });
    auto* save = new QToolButton(row);
    save->setObjectName(QStringLiteral("apBtn"));
    save->setText(tr("Salvar"));
    connect(save, &QToolButton::clicked, this, [this, removeMark]() {
        const QString note = m_commentEdit->toPlainText().trimmed();
        if (note.isEmpty() && m_commentIsNew) removeMark();
        else m_book->setMarkNote(m_owner, m_commentId, note);
        m_commentBox->hide();
        rebuildStrip();
        rebuildPanel();
    });
    rl->addWidget(cancel);
    rl->addWidget(save);
    vl->addWidget(row);
    m_commentBox->adjustSize();
    QTextCursor s(m_editor->document());
    s.setPosition(qMin(mark.end, m_editor->document()->characterCount() - 1));
    const QRect r = m_editor->cursorRect(s);
    const QPoint p = m_editor->viewport()->mapTo(this, r.bottomLeft());
    m_commentBox->move(qBound(4, p.x() - 80, width() - m_commentBox->width() - 4), qMin(p.y() + 8, height() - m_commentBox->height() - 4));
    m_commentBox->show();
    m_commentBox->raise();
    m_commentEdit->setFocus();
}

void ArticlePane::showCard(const QString& key, const QPoint& globalPos)
{
    const auto e = m_cat->entryByKey(key);
    if (!e) return;
    if (!m_card) {
        m_card = new QFrame(this);
        m_card->setObjectName(QStringLiteral("apCard"));
        m_card->setFixedWidth(280);
        m_card->installEventFilter(this);
    }
    if (m_card->layout()) {
        QLayout* old = m_card->layout();
        while (QLayoutItem* it = old->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
        delete old;
    }
    auto* vl = new QVBoxLayout(m_card);
    vl->setContentsMargins(12, 10, 12, 10);
    vl->setSpacing(6);
    auto* head = new QWidget(m_card);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(10);
    auto* av = new QLabel(head);
    av->setPixmap(m_cat->portrait(*e, 36, devicePixelRatioF(), m_year));
    hl->addWidget(av);
    auto* names = new QWidget(head);
    auto* nl = new QVBoxLayout(names);
    nl->setContentsMargins(0, 0, 0, 0);
    nl->setSpacing(0);
    auto* n = new QLabel(e->name, names);
    n->setObjectName(QStringLiteral("apCardName"));
    auto* s = new QLabel(WorldCatalog::kindSingular(e->kind) + (e->subtitle.isEmpty() ? QString() : QStringLiteral(" · ") + e->subtitle), names);
    s->setObjectName(QStringLiteral("apCardSub"));
    nl->addWidget(n);
    nl->addWidget(s);
    hl->addWidget(names, 1);
    vl->addWidget(head);
    const QString status = m_cat->statusHtml(*e, m_year);
    if (!status.isEmpty()) {
        auto* st = new QLabel(m_card);
        st->setObjectName(QStringLiteral("apCardStatus"));
        st->setWordWrap(true);
        st->setTextFormat(Qt::RichText);
        st->setText(QStringLiteral("<style>a{color:%1;}</style>").arg(th().textPrimary) + status);
        connect(st, &QLabel::linkActivated, this, [this](const QString& href) {
            if (href.startsWith(QStringLiteral("go:"))) { m_card->hide(); emit navigateRequested(href.mid(3), {}); }
        });
        vl->addWidget(st);
    }
    auto* open = new QToolButton(m_card);
    open->setObjectName(QStringLiteral("apLink"));
    open->setText(tr("Abrir ficha →"));
    open->setCursor(Qt::PointingHandCursor);
    connect(open, &QToolButton::clicked, this, [this, key]() { m_card->hide(); emit navigateRequested(key, {}); });
    vl->addWidget(open, 0, Qt::AlignLeft);
    m_card->adjustSize();
    const QPoint p = mapFromGlobal(globalPos);
    m_card->move(qBound(4, p.x() - 20, width() - m_card->width() - 4), qMin(p.y() + 18, height() - m_card->height() - 4));
    m_card->show();
    m_card->raise();
}

void ArticlePane::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    hideSelectionMenu();
}
