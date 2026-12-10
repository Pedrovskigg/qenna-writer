#include "GanchosPanel.h"
#include "GanchoFios.h"

#include "ProjectModel.h"
#include "Theme.h"

#include <QAction>
#include <QActionGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSettings>
#include <QShowEvent>
#include "GanchoDueStepper.h"
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {
constexpr int kPanelWidth = 520;
constexpr int kMinW = 400;
constexpr int kMinH = 320;
constexpr int kMargin = 12;
const QString kSizeW = QStringLiteral("ui/ganchos/width");
const QString kSizeH = QStringLiteral("ui/ganchos/height");

QString clipped(QString t, int max)
{
    t.replace(QChar(0x2029), QChar(' '));
    t = t.simplified();
    return t.size() > max ? t.left(max) + QStringLiteral("…") : t;
}
} // namespace

// ============================================================ painel

GanchosPanel::GanchosPanel(ProjectModel* model, GanchoStore* store, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_store(store)
{
    setObjectName(QStringLiteral("ganchosPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    buildUi();
    applyTheme();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &GanchosPanel::applyTheme);
    auto refreshIfOpen = [this]() { if (isVisible()) refresh(); };
    if (m_store) connect(m_store, &GanchoStore::changed, this, refreshIfOpen);
    if (m_model) {
        connect(m_model, &ProjectModel::chaptersChanged, this, refreshIfOpen);
        connect(m_model, &ProjectModel::manuscriptsChanged, this, refreshIfOpen);
        connect(m_model, &ProjectModel::activeManuscriptChanged, this, refreshIfOpen);
    }
    hide();
}

void GanchosPanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_header = new QWidget(this);
    m_header->setObjectName(QStringLiteral("gnHeader"));
    m_header->setFixedHeight(40);
    auto* hl = new QHBoxLayout(m_header);
    hl->setContentsMargins(14, 0, 8, 0);
    hl->setSpacing(6);
    m_title = new QLabel(tr("Ganchos"), m_header);
    m_title->setObjectName(QStringLiteral("gnTitle"));
    hl->addWidget(m_title);
    hl->addStretch(1);
    m_scopeBtn = new QToolButton(m_header);
    m_scopeBtn->setObjectName(QStringLiteral("gnScope"));
    m_scopeBtn->setCursor(Qt::PointingHandCursor);
    m_scopeBtn->setPopupMode(QToolButton::InstantPopup);
    m_scopeMenu = new QMenu(m_scopeBtn);
    connect(m_scopeMenu, &QMenu::aboutToShow, this, &GanchosPanel::rebuildScopeMenu);
    m_scopeBtn->setMenu(m_scopeMenu);
    m_scopeBtn->setVisible(false);
    hl->addWidget(m_scopeBtn);
    auto* tipsBtn = new QToolButton(m_header);
    tipsBtn->setObjectName(QStringLiteral("gnClose"));
    tipsBtn->setText(QStringLiteral("?"));
    tipsBtn->setCursor(Qt::PointingHandCursor);
    tipsBtn->setToolTip(tr("Passo a passo dos Ganchos"));
    tipsBtn->setFixedSize(28, 28);
    connect(tipsBtn, &QToolButton::clicked, this, &GanchosPanel::tipsRequested);
    hl->addWidget(tipsBtn);
    m_closeBtn = new QToolButton(m_header);
    m_closeBtn->setObjectName(QStringLiteral("gnClose"));
    m_closeBtn->setText(QStringLiteral("×"));
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setToolTip(tr("Fechar"));
    m_closeBtn->setFixedSize(28, 28);
    connect(m_closeBtn, &QToolButton::clicked, this, &GanchosPanel::closePanel);
    hl->addWidget(m_closeBtn);
    m_header->setToolTip(tr("Arraste pra mover · duplo clique volta pro lugar"));
    m_header->installEventFilter(this);
    m_title->installEventFilter(this);
    root->addWidget(m_header);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body = new QWidget(m_scroll);
    body->setObjectName(QStringLiteral("gnBody"));
    auto* bl = new QVBoxLayout(body);
    bl->setContentsMargins(14, 12, 14, 18);
    bl->setSpacing(10);

    m_summary = new QLabel(body);
    m_summary->setObjectName(QStringLiteral("gnSummary"));
    bl->addWidget(m_summary);

    m_empty = new QLabel(tr("Nenhum gancho ainda.\n\nSelecione um trecho que abre uma ponta na história "
                            "e use \"Marcar como gancho\" no menu de seleção. Quando escrever o trecho "
                            "que paga, selecione e use \"Cumprimento de gancho\"."), body);
    m_empty->setObjectName(QStringLiteral("gnEmpty"));
    m_empty->setWordWrap(true);
    bl->addWidget(m_empty);

    m_fios = new GanchoFios(body);
    m_fios->onClick = [this](const QString& id) {
        m_selected = id;
        m_deleteArmed = false;
        m_fios->setSelected(id);
        rebuildDetail();
    };
    bl->addWidget(m_fios);

    // legenda
    m_legend = new QWidget(body);
    auto* ll = new QHBoxLayout(m_legend);
    ll->setContentsMargins(4, 0, 0, 0);
    ll->setSpacing(16);
    for (int i = 0; i < 3; ++i) {
        auto* l = new QLabel(m_legend);
        l->setObjectName(QStringLiteral("gnLegend"));
        l->setTextFormat(Qt::RichText);
        m_legendLabels[i] = l;
        ll->addWidget(l);
    }
    ll->addStretch(1);
    bl->addWidget(m_legend);

    // detalhe do gancho escolhido
    m_detail = new QWidget(body);
    m_detail->setObjectName(QStringLiteral("gnDetail"));
    auto* dl = new QVBoxLayout(m_detail);
    dl->setContentsMargins(0, 10, 0, 0);
    dl->setSpacing(8);
    m_detailName = new QLineEdit(m_detail);
    m_detailName->setObjectName(QStringLiteral("gnName"));
    m_detailName->setToolTip(tr("Clique pra renomear"));
    connect(m_detailName, &QLineEdit::editingFinished, this, [this]() {
        if (!m_store || m_selected.isEmpty()) return;
        const QString n = m_detailName->text().trimmed();
        if (n.isEmpty()) {
            if (const auto* g = m_store->find(m_selected)) m_detailName->setText(g->name);
            return;
        }
        m_store->rename(m_selected, n);
    });
    dl->addWidget(m_detailName);

    auto* cards = new QHBoxLayout();
    cards->setSpacing(8);
    auto makeCard = [this](QLabel*& head, QLabel*& text) {
        auto* c = new QWidget(m_detail);
        c->setObjectName(QStringLiteral("gnCard"));
        c->setAttribute(Qt::WA_StyledBackground, true);
        auto* l = new QVBoxLayout(c);
        l->setContentsMargins(10, 8, 10, 9);
        l->setSpacing(3);
        head = new QLabel(c);
        head->setObjectName(QStringLiteral("gnCardHead"));
        head->setWordWrap(true);
        l->addWidget(head);
        text = new QLabel(c);
        text->setObjectName(QStringLiteral("gnCardText"));
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->addWidget(text);
        l->addStretch(1);
        return c;
    };
    cards->addWidget(makeCard(m_plantHead, m_plantText), 1);
    cards->addWidget(makeCard(m_payHead, m_payText), 1);
    dl->addLayout(cards);

    m_echoes = new QLabel(m_detail);
    m_echoes->setObjectName(QStringLiteral("gnEchoes"));
    m_echoes->setWordWrap(true);
    dl->addWidget(m_echoes);

    // Prazo (ideia do Pe): fechar em até N capítulos; vencido com o gancho
    // aberto, o Qenna avisa uma vez.
    m_dueRow = new QWidget(m_detail);
    auto* dr = new QHBoxLayout(m_dueRow);
    dr->setContentsMargins(0, 0, 0, 0);
    dr->setSpacing(8);
    auto* dueLabel = new QLabel(tr("Fechar em até"), m_dueRow);
    dueLabel->setObjectName(QStringLiteral("gnCardHead"));
    dr->addWidget(dueLabel);
    m_dueSpin = new GanchoDueStepper(m_dueRow);
    m_dueSpin->setToolTip(tr("Quantos capítulos depois do gancho ele deve fechar. Chegando lá com ele aberto, o Qenna avisa."));
    m_dueSpin->onChanged = [this](int n) {
        if (m_store && !m_selected.isEmpty()) m_store->setDueIn(m_selected, n);
    };
    dr->addWidget(m_dueSpin);
    m_dueNote = new QLabel(m_dueRow);
    m_dueNote->setObjectName(QStringLiteral("gnEchoes"));
    m_dueNote->setWordWrap(true);
    dr->addWidget(m_dueNote, 1);
    dl->addWidget(m_dueRow);

    auto* acts = new QHBoxLayout();
    acts->setSpacing(2);
    auto link = [this](const QString& t) {
        auto* b = new QPushButton(t, m_detail);
        b->setObjectName(QStringLiteral("gnLink"));
        b->setCursor(Qt::PointingHandCursor);
        b->setFlat(true);
        return b;
    };
    m_goPlant = link(tr("Ir ao gancho"));
    m_goPay = link(tr("Ir ao cumprimento"));
    m_toggleState = link(QString());
    m_delete = link(tr("Excluir"));
    m_delete->setObjectName(QStringLiteral("gnLinkDanger"));
    acts->addWidget(m_goPlant);
    acts->addWidget(m_goPay);
    acts->addWidget(m_toggleState);
    acts->addStretch(1);
    acts->addWidget(m_delete);
    dl->addLayout(acts);

    connect(m_goPlant, &QPushButton::clicked, this, [this]() {
        if (const auto* g = m_store ? m_store->find(m_selected) : nullptr) emit openPassageRequested(g->plant);
    });
    connect(m_goPay, &QPushButton::clicked, this, [this]() {
        if (const auto* g = m_store ? m_store->find(m_selected) : nullptr)
            if (g->pay.isValid()) emit openPassageRequested(g->pay);
    });
    connect(m_toggleState, &QPushButton::clicked, this, [this]() {
        const auto* g = m_store ? m_store->find(m_selected) : nullptr;
        if (!g) return;
        const QString id = g->id;
        if (g->state == GanchoStore::State::Open) m_store->setDecoy(id, true);
        else if (g->state == GanchoStore::State::Decoy) m_store->setDecoy(id, false);
        else m_store->reopen(id);
    });
    connect(m_delete, &QPushButton::clicked, this, [this]() {
        if (!m_store || m_selected.isEmpty()) return;
        // Dois cliques: o primeiro arma, o segundo exclui.
        if (!m_deleteArmed) {
            m_deleteArmed = true;
            m_delete->setText(tr("Clique de novo pra excluir"));
            QTimer::singleShot(3500, m_delete, [this]() {
                m_deleteArmed = false;
                if (m_delete) m_delete->setText(tr("Excluir"));
            });
            return;
        }
        m_deleteArmed = false;
        m_delete->setText(tr("Excluir"));
        const QString id = m_selected;
        m_selected.clear();
        m_store->remove(id);
    });

    bl->addWidget(m_detail);
    bl->addStretch(1);
    m_scroll->setWidget(body);
    root->addWidget(m_scroll, 1);

    const int edges[5] = { int(Qt::LeftEdge), int(Qt::RightEdge), int(Qt::BottomEdge),
                           int(Qt::LeftEdge | Qt::BottomEdge), int(Qt::RightEdge | Qt::BottomEdge) };
    const Qt::CursorShape cursors[5] = { Qt::SizeHorCursor, Qt::SizeHorCursor, Qt::SizeVerCursor,
                                         Qt::SizeBDiagCursor, Qt::SizeFDiagCursor };
    for (int i = 0; i < 5; ++i) {
        auto* g = new QWidget(this);
        g->setObjectName(QStringLiteral("gnGrip"));
        g->setCursor(cursors[i]);
        g->setProperty("gripEdges", edges[i]);
        g->installEventFilter(this);
        m_grips[i] = g;
    }
    if (parentWidget()) parentWidget()->installEventFilter(this);
}

// ---- eixo de capítulos ----

QVector<GanchosPanel::AxisChapter> GanchosPanel::axisChapters() const
{
    QVector<AxisChapter> out;
    if (!m_model) return out;
    const bool all = (m_scope == QLatin1String("*"));
    QString target = m_scope.isEmpty() ? m_model->activeManuscriptId() : m_scope;
    if (!all && target.isEmpty() && !m_model->manuscripts().isEmpty())
        target = m_model->manuscripts().first().id;
    for (const Manuscript& ms : m_model->manuscripts()) {
        if (!all && ms.id != target) continue;
        for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id)) {
            if (!ch) continue;
            const QString label = m_model->chapterDisplayLabel(*ch);
            AxisChapter a;
            a.id = ch->id;
            a.manuscriptId = ms.id;
            a.title = ch->title.isEmpty() ? label : QStringLiteral("%1 — %2").arg(label, ch->title);
            if (all && m_model->manuscripts().size() > 1)
                a.title = QStringLiteral("%1 · %2").arg(ms.title, a.title);
            out.append(a);
        }
    }
    return out;
}

int GanchosPanel::axisIndex(const QString& chapterId) const
{
    for (int i = 0; i < m_axis.size(); ++i)
        if (m_axis.at(i).id == chapterId) return i;
    return -1;
}

int GanchosPanel::ordinalInManuscript(const QString& chapterId) const
{
    if (!m_model) return -1;
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) return -1;
    const QList<const Chapter*> list = m_model->orderedChaptersForManuscript(ch->manuscriptId);
    for (int i = 0; i < list.size(); ++i)
        if (list.at(i) && list.at(i)->id == chapterId) return i;
    return -1;
}

QString GanchosPanel::chapterTag(const GanchoStore::Passage& p) const
{
    const int i = ordinalInManuscript(p.chapterId);
    if (i < 0) return tr("capítulo apagado");
    QString tag = tr("cap. %1").arg(i + 1);
    if (m_model && m_model->manuscripts().size() > 1) {
        for (const Manuscript& ms : m_model->manuscripts())
            if (ms.id == p.manuscriptId && ms.id != m_model->activeManuscriptId())
                return QStringLiteral("%1, %2").arg(ms.title, tag);
    }
    return tag;
}

QString GanchosPanel::chapterLong(const GanchoStore::Passage& p) const
{
    const Chapter* ch = m_model ? m_model->findChapter(p.chapterId) : nullptr;
    if (!ch) return tr("Capítulo apagado");
    const QString label = m_model->chapterDisplayLabel(*ch);
    QString s = ch->title.isEmpty() ? label : QStringLiteral("%1 — %2").arg(label, ch->title);
    if (p.sourceType == QLatin1String("scene") && p.sceneIndex >= 0)
        s += QStringLiteral(" · ") + tr("cena %1").arg(p.sceneIndex + 1);
    return s;
}

int GanchosPanel::dueOrdinal(const GanchoStore::Gancho& g) const
{
    if (g.dueIn <= 0) return -1;
    const int i = ordinalInManuscript(g.plant.chapterId);
    return i < 0 ? -1 : i + g.dueIn;
}

bool GanchosPanel::isOverdue(const GanchoStore::Gancho& g) const
{
    if (g.state != GanchoStore::State::Open || !m_model) return false;
    const int d = dueOrdinal(g);
    if (d < 0) return false;
    const Chapter* ch = m_model->findChapter(g.plant.chapterId);
    if (!ch) return false;
    // o livro já tem o capítulo do prazo (ou passou dele)
    return int(m_model->orderedChaptersForManuscript(ch->manuscriptId).size()) - 1 >= d;
}

QString GanchosPanel::openStatusText(const GanchoStore::Gancho& g) const
{
    const int d = dueOrdinal(g);
    if (d < 0) return waitingText(g);
    // curto: cabe embaixo do nome no fio
    if (isOverdue(g)) return tr("prazo vencido (cap. %1)").arg(d + 1);
    return tr("prazo: cap. %1").arg(d + 1);
}

QString GanchosPanel::waitingText(const GanchoStore::Gancho& g) const
{
    // Conta até o último capítulo do livro onde o gancho foi plantado.
    const int i = ordinalInManuscript(g.plant.chapterId);
    if (i < 0 || !m_model) return tr("em aberto");
    const Chapter* ch = m_model->findChapter(g.plant.chapterId);
    const int last = ch ? int(m_model->orderedChaptersForManuscript(ch->manuscriptId).size()) - 1 : i;
    const int age = qMax(0, last - i);
    if (age == 0) return tr("aberto no último capítulo");
    return age == 1 ? tr("esperando há 1 capítulo") : tr("esperando há %1 capítulos").arg(age);
}

// ---- montagem ----

void GanchosPanel::refresh()
{
    if (!m_store) return;
    m_axis = axisChapters();
    const bool multi = m_model && m_model->manuscripts().size() > 1;
    m_scopeBtn->setVisible(multi);
    if (multi) {
        QString label = tr("Este livro");
        if (m_scope == QLatin1String("*")) label = tr("Obra inteira");
        else if (!m_scope.isEmpty())
            for (const Manuscript& ms : m_model->manuscripts())
                if (ms.id == m_scope) label = ms.title;
        m_scopeBtn->setText(label + QStringLiteral("  ▾"));
    }

    QVector<GanchoFios::Row> open, paid, decoy;
    int nOpen = 0, nPaid = 0, nDecoy = 0;
    for (const GanchoStore::Gancho& g : m_store->ganchos()) {
        GanchoFios::Row r;
        r.id = g.id;
        r.name = g.name.isEmpty() ? clipped(g.plant.text, 40) : g.name;
        r.state = g.state;
        r.plant = axisIndex(g.plant.chapterId);
        if (g.state == GanchoStore::State::Paid) {
            r.pay = axisIndex(g.pay.chapterId);
            // cumprido depois do escopo (num livro seguinte da saga)
            r.payOutside = r.pay < 0 && r.plant >= 0;
            for (const auto& e : g.echoes) r.echoes.append(axisIndex(e.chapterId));
        }
        const bool inScope = r.plant >= 0 || r.pay >= 0;
        if (!inScope) continue;
        switch (g.state) {
        case GanchoStore::State::Open: {
            r.sub = openStatusText(g);
            r.overdue = isOverdue(g);
            const int d = dueOrdinal(g);
            if (d >= 0) {
                // a coluna do prazo no eixo atual (mesmo livro do gancho)
                const Chapter* pc = m_model ? m_model->findChapter(g.plant.chapterId) : nullptr;
                const QList<const Chapter*> list = pc ? m_model->orderedChaptersForManuscript(pc->manuscriptId)
                                                      : QList<const Chapter*>();
                if (d < list.size() && list.at(d)) r.due = axisIndex(list.at(d)->id);
            }
            open.append(r); ++nOpen; break;
        }
        case GanchoStore::State::Paid:
            r.sub = tr("cumprido no %1").arg(chapterTag(g.pay)); paid.append(r); ++nPaid; break;
        case GanchoStore::State::Decoy:
            r.sub = tr("pista falsa"); decoy.append(r); ++nDecoy; break;
        }
    }
    auto byPlant = [](const GanchoFios::Row& a, const GanchoFios::Row& b) { return a.plant < b.plant; };
    std::stable_sort(open.begin(), open.end(), byPlant);
    std::stable_sort(paid.begin(), paid.end(), byPlant);
    std::stable_sort(decoy.begin(), decoy.end(), byPlant);
    QVector<GanchoFios::Row> rows = open + paid + decoy;

    const bool any = !rows.isEmpty();
    if (!any) m_selected.clear();
    else {
        bool found = false;
        for (const auto& r : rows) if (r.id == m_selected) found = true;
        if (!found) m_selected = rows.first().id;
    }

    QStringList parts;
    parts << (nOpen == 1 ? tr("1 em aberto") : tr("%1 em aberto").arg(nOpen));
    parts << (nPaid == 1 ? tr("1 cumprido") : tr("%1 cumpridos").arg(nPaid));
    if (nDecoy) parts << (nDecoy == 1 ? tr("1 pista falsa") : tr("%1 pistas falsas").arg(nDecoy));
    m_summary->setText(parts.join(QStringLiteral(" · ")));
    m_summary->setVisible(any);
    m_empty->setVisible(!any);
    m_fios->setVisible(any);
    m_legend->setVisible(any);
    m_detail->setVisible(any);

    QStringList titles;
    for (const AxisChapter& a : std::as_const(m_axis)) titles << a.title;
    m_fios->setLabels(tr("capítulo"), tr("fim"));
    m_fios->setData(rows, titles, m_selected);
    updateLegend();
    rebuildDetail();
}

void GanchosPanel::rebuildDetail()
{
    const GanchoStore::Gancho* g = (m_store && !m_selected.isEmpty()) ? m_store->find(m_selected) : nullptr;
    if (!g) return;
    if (!m_detailName->hasFocus()) m_detailName->setText(g->name);
    m_plantHead->setText(tr("Gancho · %1").arg(chapterLong(g->plant)));
    m_plantText->setText(clipped(g->plant.text, 320));
    switch (g->state) {
    case GanchoStore::State::Paid:
        m_payHead->setText(tr("Cumprimento · %1").arg(chapterLong(g->pay)));
        m_payText->setText(clipped(g->pay.text, 320));
        m_toggleState->setText(tr("Reabrir"));
        break;
    case GanchoStore::State::Open:
        m_payHead->setText(tr("Ainda em aberto"));
        m_payText->setText(waitingText(*g) + QStringLiteral("."));
        m_toggleState->setText(tr("É pista falsa"));
        break;
    case GanchoStore::State::Decoy:
        m_payHead->setText(tr("Pista falsa"));
        m_payText->setText(tr("Plantado pra enganar, de propósito. Não conta como ponta solta."));
        m_toggleState->setText(tr("Não é pista falsa"));
        break;
    }
    m_goPay->setVisible(g->state == GanchoStore::State::Paid);
    // prazo: editável no aberto; no cumprido, diz se fechou dentro dele
    m_dueRow->setVisible(g->state != GanchoStore::State::Decoy);
    m_dueSpin->setVisible(g->state == GanchoStore::State::Open);
    m_dueSpin->setValue(g->dueIn);   // só mostra, não regrava
    QString note;
    const int d = dueOrdinal(*g);
    if (g->state == GanchoStore::State::Open) {
        if (d >= 0) note = isOverdue(*g) ? tr("Passou do prazo: era até o cap. %1.").arg(d + 1)
                                         : tr("Até o cap. %1.").arg(d + 1);
    } else if (g->state == GanchoStore::State::Paid && d >= 0) {
        const Chapter* pc = m_model ? m_model->findChapter(g->pay.chapterId) : nullptr;
        const Chapter* plc = m_model ? m_model->findChapter(g->plant.chapterId) : nullptr;
        const int payAt = (pc && plc && pc->manuscriptId == plc->manuscriptId) ? ordinalInManuscript(g->pay.chapterId) : -1;
        if (payAt >= 0)
            note = payAt <= d ? tr("Cumprido dentro do prazo (até o cap. %1).").arg(d + 1)
                              : tr("Cumprido %1 depois do prazo (era até o cap. %2).")
                                    .arg(payAt - d == 1 ? tr("1 capítulo") : tr("%1 capítulos").arg(payAt - d))
                                    .arg(d + 1);
    }
    m_dueNote->setText(note);
    if (g->state == GanchoStore::State::Paid) m_dueRow->setVisible(!note.isEmpty());
    QStringList echoes;
    for (const auto& e : g->echoes) echoes << chapterTag(e);
    m_echoes->setText(tr("Ecos: %1").arg(echoes.join(QStringLiteral(", "))));
    m_echoes->setVisible(!echoes.isEmpty());
    if (!m_deleteArmed) m_delete->setText(tr("Excluir"));
}

void GanchosPanel::updateLegend()
{
    const QString red = Theme::toColor(Theme::accentDanger()).name();
    const QString grey = Theme::toColor(Theme::textMuted()).name();
    const QString keys[3] = { tr("cumprido"), tr("ponta solta"), tr("pista falsa") };
    const QString marks[3] = { QStringLiteral("━━●"), QStringLiteral("╍╍ ∿"), QStringLiteral("┈┈┈") };
    const QString cols[3] = { red, red, grey };
    for (int i = 0; i < 3; ++i)
        if (m_legendLabels[i])
            m_legendLabels[i]->setText(QStringLiteral("<span style=\"color:%1\">%2</span>&nbsp; %3")
                                           .arg(cols[i], marks[i], keys[i].toHtmlEscaped()));
}

void GanchosPanel::focusGancho(const QString& id)
{
    m_selected = id;
    if (isVisible()) refresh();
}

void GanchosPanel::rebuildScopeMenu()
{
    m_scopeMenu->clear();
    if (!m_model) return;
    auto* grp = new QActionGroup(m_scopeMenu);
    auto add = [&](const QString& text, const QString& value) {
        QAction* a = m_scopeMenu->addAction(text);
        a->setCheckable(true);
        a->setChecked(m_scope == value);
        grp->addAction(a);
        connect(a, &QAction::triggered, this, [this, value]() { m_scope = value; refresh(); });
    };
    add(tr("Este livro (o aberto)"), QString());
    add(tr("Obra inteira"), QStringLiteral("*"));
    m_scopeMenu->addSeparator();
    for (const Manuscript& ms : m_model->manuscripts())
        add(ms.title.isEmpty() ? tr("(sem título)") : ms.title, ms.id);
}

// ---- abrir, fechar, lugar ----

void GanchosPanel::togglePanel()
{
    if (isPanelOpen()) closePanel();
    else openPanel();
}

void GanchosPanel::openPanel()
{
    applyTheme();
    refresh();
    ancorRight();
    show();
    raise();
}

void GanchosPanel::closePanel()
{
    hide();
}

void GanchosPanel::ancorRight()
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

void GanchosPanel::clampToParent()
{
    QWidget* p = parentWidget();
    if (!p) return;
    const int w = qMin(width(), p->width());
    const int h = qMin(height(), p->height());
    if (w != width() || h != height()) resize(w, h);
    move(qBound(0, x(), qMax(0, p->width() - w)), qBound(0, y(), qMax(0, p->height() - h)));
}

void GanchosPanel::resetPlacement()
{
    m_userPlaced = false;
    QSettings qs;
    qs.remove(kSizeW);
    qs.remove(kSizeH);
    ancorRight();
}

void GanchosPanel::layoutGrips()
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

void GanchosPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutGrips();
}

void GanchosPanel::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_positioned) ancorRight();
}

bool GanchosPanel::eventFilter(QObject* watched, QEvent* event)
{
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

    if (watched == m_header || watched == m_title) {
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

void GanchosPanel::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(R"(
        #ganchosPanel {
            background: %1;
            border: 1px solid %2;
            border-radius: @radius-panel;
        }
        #ganchosPanel QScrollArea { background: transparent; border: none; }
        #ganchosPanel QScrollArea > QWidget > QWidget { background: transparent; }
        #gnHeader { border-bottom: 1px solid %2; }
        #gnTitle { color: %3; font-size: 15px; font-weight: 600; }
        #gnClose {
            color: %4; border: none; background: transparent;
            font-size: 16px; border-radius: @radius-control;
        }
        #gnClose:hover { background: %7; color: %5; }
        #gnScope {
            color: %4; background: transparent;
            border: 1px solid %9; border-radius: @radius-control;
            padding: 3px 8px; font-size: 11px;
        }
        #gnScope:hover { background: %7; color: %3; }
        #gnScope::menu-indicator { image: none; width: 0; }
        #gnSummary { color: %4; font-size: 12px; }
        #gnEmpty { color: %4; font-size: 13px; padding: 8px 2px; }
        #gnLegend { color: %4; font-size: 11px; }
        #gnGrip { background: transparent; }
        #gnName {
            color: %3; background: transparent;
            border: 1px solid transparent; border-radius: @radius-control;
            font-family: 'Lora','Crimson Text',serif;
            font-size: 17px; font-weight: 600; padding: 2px 4px;
        }
        #gnName:hover { border-color: %9; }
        #gnName:focus { border-color: %8; background: %6; }
        #gnCard { background: %6; border: 1px solid %9; border-radius: @radius-panel; }
        #gnCardHead { color: %4; font-size: 11px; }
        #gnCardText {
            color: %3; font-size: 13px; font-style: italic;
            font-family: 'Lora','Crimson Text',serif;
        }
        #gnEchoes { color: %4; font-size: 12px; }
        #dueStep {
            color: %3; background: %6; border: 1px solid %9;
            border-radius: @radius-control; font-size: 14px; font-weight: 600;
        }
        #dueStep:hover { border-color: %8; }
        #dueStep:pressed { background: %7; }
        #dueStep:disabled { color: %4; }
        #dueValue { color: %3; font-size: 12px; }
        #gnLink, #gnLinkDanger {
            color: %8; background: transparent; border: none;
            border-radius: @radius-control; padding: 4px 8px; font-size: 12px;
        }
        #gnLink:hover, #gnLinkDanger:hover { background: %7; }
        #gnLinkDanger { color: %10; }
    )"))
        .arg(Theme::panelBackground(), Theme::borderStrong(), Theme::textPrimary(), Theme::textMuted(),
             Theme::textBright(), Theme::inputBackground(), Theme::hoverStrong(), Theme::accentDefault(),
             Theme::subtleBorder())
        .arg(Theme::accentDanger()));
    if (m_fios) m_fios->update();
    updateLegend();
}

// Dicas dos Ganchos (Tutorial Lab 2): a lista (ou o vazio) e o título.
QList<QWidget*> GanchosPanel::tipParts(const QString& part) const
{
    QList<QWidget*> out;
    if (part == QLatin1String("list")) out << ((m_empty && m_empty->isVisible()) ? static_cast<QWidget*>(m_empty) : static_cast<QWidget*>(m_scroll));
    else if (part == QLatin1String("header")) out << m_header;
    out.removeAll(nullptr);
    return out;
}
