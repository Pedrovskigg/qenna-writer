#include "GalaxyProclaim.h"

#include "GalaxyDoc.h"
#include "GalaxyGlobe.h"
#include "GalaxyHab.h"

#include "../FlowLayout.h"
#include "../Theme.h"
#include "../carto/CartoIcons.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>

namespace galaxy {

namespace {
// o tamanho da bolinha de cada tipo, como no Lab
int ballPx(Type t)
{
    switch (t) {
    case Type::Gigante: return 40;
    case Type::Quente: return 38;
    case Type::GeloG: return 34;
    case Type::Subnetuno: return 30;
    case Type::Oceano: case Type::Temperado: case Type::Ecumeno: return 27;
    case Type::Toxico: return 26;
    case Type::Deserto: case Type::Gelado: return 25;
    case Type::Anao: return 18;
    default: return 24;
    }
}
constexpr int NAME_W = 140, PAD = 12, ROW_PAD = 8, CELL = 52, SLOT = 50, MOON = 18;
QString serif() { return QFontDatabase::hasFamily(QStringLiteral("Alegreya")) ? QStringLiteral("Alegreya") : QStringLiteral("Georgia"); }
QString worldLine(const Body& b, const System& s, const Body* host)
{
    QString out = QCoreApplication::translate("galaxy::Core", typeLabel(b.type));
    const int cls = habInfo(b, &s, host).cls;
    if (cls > 0) out += QStringLiteral(" · ") + habLabel(cls);
    return out;
}
} // namespace

// ---------------------------------------------------------------- a gaveta

Proclaim::Proclaim(Globes* globes, QWidget* parent) : QFrame(parent), m_globes(globes)
{
    setObjectName(QStringLiteral("gmProclaim"));
    setAttribute(Qt::WA_StyledBackground);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto* head = new QWidget(this);
    auto* hl = new QVBoxLayout(head);
    hl->setContentsMargins(20, 16, 20, 10);
    hl->setSpacing(4);
    auto* top = new QHBoxLayout;
    top->setSpacing(10);
    m_title = new QLabel(head);
    m_title->setObjectName(QStringLiteral("gmProTitle"));
    m_title->setWordWrap(true);
    top->addWidget(m_title, 1);
    m_x = new QToolButton(head);
    m_x->setObjectName(QStringLiteral("cartoBtn"));
    m_x->setFixedSize(28, 28);
    m_x->setIconSize(QSize(16, 16));
    m_x->setCursor(Qt::PointingHandCursor);
    m_x->setFocusPolicy(Qt::NoFocus);
    m_x->setToolTip(tr("Fechar"));
    connect(m_x, &QToolButton::clicked, this, [this]() { if (later) later(); });
    top->addWidget(m_x, 0, Qt::AlignTop);
    hl->addLayout(top);
    m_sub = new QLabel(head);
    m_sub->setObjectName(QStringLiteral("gmProSub"));
    m_sub->setWordWrap(true);
    hl->addWidget(m_sub);
    v->addWidget(head);

    m_tools = new QWidget(this);
    auto* tl = new QHBoxLayout(m_tools);
    tl->setContentsMargins(20, 0, 20, 10);
    tl->setSpacing(4);
    m_search = new QLineEdit(m_tools);
    m_search->setObjectName(QStringLiteral("cartoField"));
    m_search->setPlaceholderText(tr("Buscar"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(90);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& t) { m_query = t; m_list->rebuild(); });
    connect(m_search, &QLineEdit::returnPressed, m_search, [this]() { m_search->clearFocus(); });
    tl->addWidget(m_search, 1);
    tl->addSpacing(4);
    const QString names[3] = { tr("Todos"), tr("Classe I e II"), tr("Com luas") };
    for (int i = 0; i < 3; i++) {
        auto* b = new QToolButton(m_tools);
        b->setObjectName(QStringLiteral("cartoSeg"));
        b->setText(names[i]);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, [this, i]() { setFilter(i); });
        m_segs << b;
        tl->addWidget(b);
    }
    v->addWidget(m_tools);

    m_list = new ProclaimList(this);
    v->addWidget(m_list, 1);

    m_tray = new QFrame(this);
    m_tray->setObjectName(QStringLiteral("gmProTray"));
    auto* yl = new QVBoxLayout(m_tray);
    yl->setContentsMargins(16, 12, 16, 14);
    yl->setSpacing(10);
    m_chipScroll = new QScrollArea(m_tray);
    m_chipScroll->setObjectName(QStringLiteral("gmScroll"));
    m_chipScroll->setWidgetResizable(true);
    m_chipScroll->setFrameShape(QFrame::NoFrame);
    m_chipScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    yl->addWidget(m_chipScroll);
    m_askBox = new QToolButton(m_tray);
    m_askBox->setObjectName(QStringLiteral("cartoCheck"));
    m_askBox->setText(tr("Perguntar a cada pincelada"));
    m_askBox->setCheckable(true);
    m_askBox->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_askBox->setCursor(Qt::PointingHandCursor);
    m_askBox->setFocusPolicy(Qt::NoFocus);
    connect(m_askBox, &QToolButton::clicked, this, [this](bool on) { syncAsk(); if (askChanged) askChanged(on); });
    yl->addWidget(m_askBox);
    auto* bl = new QHBoxLayout;
    bl->setSpacing(10);
    m_laterBtn = new QPushButton(tr("Agora não"), m_tray);
    m_laterBtn->setObjectName(QStringLiteral("gmProLater"));
    m_go = new QPushButton(m_tray);
    m_go->setObjectName(QStringLiteral("cartoGo"));
    for (QPushButton* b : { m_laterBtn, m_go }) { b->setCursor(Qt::PointingHandCursor); b->setFocusPolicy(Qt::NoFocus); b->setMinimumHeight(38); bl->addWidget(b, 1); }
    connect(m_laterBtn, &QPushButton::clicked, this, [this]() { if (later) later(); });
    connect(m_go, &QPushButton::clicked, this, [this]() {
        if (m_marks.isEmpty() || !accepted) return;
        setFocus();
        const auto list = m_marks;
        QTimer::singleShot(0, this, [this, list]() { if (accepted) accepted(list); });
    });
    yl->addLayout(bl);
    v->addWidget(m_tray);
    connect(m_globes, &Globes::ready, this, [this]() { if (m_doc && isVisible()) m_list->dropImages(); });
    hide();
}
void Proclaim::applyTheme()
{
    const QColor muted = Theme::toColor(Theme::textMuted()), a = Theme::toColor(Theme::accentDefault());
    m_x->setIcon(carto::icon(QStringLiteral("close"), muted, a, 16));
    m_list->restyle();
    syncAsk();
    if (m_doc) rebuildTray();
}
void Proclaim::setAsk(bool on) { m_askBox->setChecked(on); syncAsk(); }
void Proclaim::syncAsk()
{
    m_askBox->setIcon(carto::icon(m_askBox->isChecked() ? QStringLiteral("check") : QStringLiteral("box"), Theme::toColor(Theme::textMuted()), Theme::toColor(Theme::accentDefault())));
}
void Proclaim::setFilter(int f)
{
    m_filter = f;
    for (int i = 0; i < m_segs.size(); i++) m_segs[i]->setChecked(i == f);
    m_list->rebuild();
}
bool Proclaim::inMarks(const QString& key) const { for (const auto& m : m_marks) if (m.first == key) return true; return false; }
QSet<int> Proclaim::marked() const
{
    QSet<int> out;
    if (m_doc) for (const auto& m : m_marks) if (const Ref o = m_doc->resolve(m.first); o.sys) out.insert(o.sys->id);
    return out;
}
void Proclaim::open(Doc* d, const Ask& ask, bool add)
{
    const bool more = m_doc == d && add && m_ask.region == ask.region && m_ask.title.isEmpty() && !m_ask.region.isEmpty();
    const bool on = m_doc == d;
    if (more) {   // outra pincelada no mesmo território: os novos entram por cima
        QList<int> all = ask.systems;
        for (int id : m_ask.systems) if (!all.contains(id)) all << id;
        m_ask.systems = all;
    } else {
        m_ask = ask;
        if (!on) m_marks.clear();   // marca feita e ainda não proclamada não se perde numa pincelada em outro território
        QSignalBlocker b(m_search);
        m_search->clear();
        m_query.clear();
    }
    m_doc = d;
    m_story = d->story();
    if (!more) setFilter(0);
    m_list->verticalScrollBar()->setValue(0);
    m_tools->setVisible(!m_ask.solo);
    m_askBox->setVisible(!m_ask.region.isEmpty());
    rebuildHead();
    m_list->rebuild();
    rebuildTray();
}
void Proclaim::shut()
{
    m_doc = nullptr;
    m_marks.clear();
    m_ask = Ask();
    hide();
    m_list->rebuild();
}
void Proclaim::recheck()
{
    if (!m_doc) return;
    m_story = m_doc->story();
    if (!m_ask.region.isEmpty()) {
        const Ref o = m_doc->resolve(m_ask.region);
        QList<int> left;
        for (int id : m_ask.systems) if (o.region && o.region->systems.contains(id)) left << id;
        m_ask.systems = left;
    }
    const auto was = m_marks;
    m_marks.clear();
    for (const auto& m : was) if (!m_story.contains(m.first) && m_doc->resolve(m.first)) m_marks << m;
    rebuildHead();
    m_list->rebuild();
    if (m_marks.size() != was.size()) rebuildTray();
}
void Proclaim::rebuildHead()
{
    const int n = int(m_ask.systems.size());
    const Ref o = m_doc->resolve(m_ask.region);
    const QString name = o.region ? o.region->name : QString();
    m_title->setText(!m_ask.title.isEmpty() ? m_ask.title : n == 1 ? tr("1 sistema entrou em %1").arg(name) : tr("%1 sistemas entraram em %2").arg(n).arg(name));
    m_sub->setText(tr("Clique nos mundos que fazem parte da história.") + QLatin1Char(' ')
                   + (m_ask.region.isEmpty() ? tr("O resto continua só no mapa.") : tr("O resto continua no território, só no mapa.")));
}
void Proclaim::mark(const QString& key)
{
    if (m_story.contains(key)) { if (already) already(key); return; }
    for (int i = 0; i < m_marks.size(); i++) {
        if (m_marks[i].first != key) continue;
        m_marks.removeAt(i);
        rebuildTray();
        return;
    }
    m_marks << qMakePair(key, m_doc->labelOf(key));
    rebuildTray();
    QTimer::singleShot(0, this, [this]() { m_chipScroll->verticalScrollBar()->setValue(m_chipScroll->verticalScrollBar()->maximum()); });
}
void Proclaim::rebuildTray()
{
    const QColor muted = Theme::toColor(Theme::textMuted()), a = Theme::toColor(Theme::accentDefault());
    auto* body = new QWidget;
    body->setObjectName(QStringLiteral("gmScrollBody"));
    auto* fl = new FlowLayout(body, 6);
    const int W = std::max(240, width() - 32);
    for (const auto& m : m_marks) {
        const Ref o = m_doc->resolve(m.first);
        const Body* b = o.kind == RefKind::Moon ? o.moon : o.body;
        auto* c = new QFrame(body);
        c->setObjectName(QStringLiteral("gmProChip"));
        c->setFixedHeight(32);
        auto* h = new QHBoxLayout(c);
        h->setContentsMargins(6, 0, 4, 0);
        h->setSpacing(6);
        auto* pic = new QLabel(c);
        pic->setFixedSize(22, 22);
        if (b) pic->setPixmap(QPixmap::fromImage(m_globes->ball(*b, 22, devicePixelRatioF())));
        auto* ed = new QLineEdit(m.second, c);
        ed->setObjectName(QStringLiteral("gmProName"));
        ed->setToolTip(tr("O nome dele na história"));
        const QString key = m.first;
        const auto fit = [ed]() { ed->setFixedWidth(std::clamp(ed->fontMetrics().horizontalAdvance(ed->text()) + 14, 90, 190)); };
        ed->ensurePolished();
        fit();
        connect(ed, &QLineEdit::textChanged, ed, [this, key, fit](const QString& t) { for (auto& q : m_marks) if (q.first == key) q.second = t; fit(); });
        connect(ed, &QLineEdit::returnPressed, ed, [ed]() { ed->clearFocus(); });
        auto* x = new QToolButton(c);
        x->setObjectName(QStringLiteral("cartoBtn"));
        x->setFixedSize(22, 22);
        x->setIconSize(QSize(12, 12));
        x->setIcon(carto::icon(QStringLiteral("close"), muted, a, 12));
        x->setCursor(Qt::PointingHandCursor);
        x->setFocusPolicy(Qt::NoFocus);
        x->setToolTip(tr("Tirar %1").arg(m.second));
        connect(x, &QToolButton::clicked, this, [this, key]() { QTimer::singleShot(0, this, [this, key]() { if (m_doc && inMarks(key)) mark(key); }); });
        h->addWidget(pic); h->addWidget(ed); h->addWidget(x);
        fl->addWidget(c);
    }
    m_chipScroll->setWidget(body);
    m_chips = body;
    m_chipScroll->setVisible(!m_marks.isEmpty());
    if (!m_marks.isEmpty()) { body->ensurePolished(); m_chipScroll->setFixedHeight(std::min(130, fl->heightForWidth(W))); }
    m_go->setText(m_marks.isEmpty() ? tr("Proclamar") : tr("Proclamar %1").arg(m_marks.size()));
    m_go->setEnabled(!m_marks.isEmpty());
    m_list->viewport()->update();
    if (marksChanged) marksChanged();
}

// ---------------------------------------------------------------- as linhas

ProclaimList::ProclaimList(Proclaim* p) : QAbstractScrollArea(p), m_p(p)
{
    setObjectName(QStringLiteral("gmScroll"));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewport()->setMouseTracking(true);
    viewport()->setAutoFillBackground(false);
    setFocusPolicy(Qt::NoFocus);
}
QPointF ProclaimList::at(const QPointF& p) const { return p + QPointF(0, verticalScrollBar()->value()); }
int ProclaimList::rowAt(const QPointF& p) const
{
    const QPointF q = at(p);
    for (size_t i = 0; i < m_rows.size(); i++) if (q.y() >= m_rows[i].y && q.y() < m_rows[i].y + m_rows[i].h) return int(i);
    return -1;
}
int ProclaimList::itemAt(const QPointF& p) const
{
    const QPointF q = at(p);
    for (size_t i = 0; i < m_items.size(); i++) {
        const QRectF& b = m_items[i].box;
        if (std::hypot(q.x() - b.center().x(), q.y() - b.center().y()) <= b.width() / 2 + 1) return int(i);
    }
    return -1;
}
void ProclaimList::rebuild()
{
    m_systems.clear();
    Doc* d = m_p->m_doc;
    if (d) {
        const QString q = m_p->m_query.trimmed();
        for (int id : m_p->m_ask.systems) {
            if (id < 0 || id >= int(d->gal->systems.size())) continue;
            System* s = d->gal->systems[size_t(id)].get();
            if (s->gone || s->isCore) continue;
            bool name = q.isEmpty() || d->labelOf(keyS(*s)).contains(q, Qt::CaseInsensitive), good = false, moons = false;
            for (Body* b : planetsOf(*s)) {
                if (!name && d->labelOf(keyP(*s, *b)).contains(q, Qt::CaseInsensitive)) name = true;
                const int c = habInfo(*b, s, nullptr).cls;
                good |= c > 0 && c <= 2;
                for (const auto& m : b->moons) {
                    moons = true;
                    if (!name && d->labelOf(keyM(*s, *b, *m)).contains(q, Qt::CaseInsensitive)) name = true;
                    const int mc = habInfo(*m, s, b).cls;
                    good |= mc > 0 && mc <= 2;
                }
            }
            if (name && (m_p->m_filter == 0 || (m_p->m_filter == 1 ? good : moons))) m_systems.push_back(s);
        }
    }
    m_hover = m_hoverRow = -1;
    layoutRows();
    viewport()->update();
}
void ProclaimList::layoutRows()
{
    m_rows.clear();
    m_items.clear();
    Doc* d = m_p->m_doc;
    double y = 4;
    const double x0 = PAD + ROW_PAD + NAME_W, W = viewport()->width() - PAD - 4;
    const int perLine = std::max(1, int((W - x0 + 4) / (CELL + 4)));
    if (d) for (System* s : m_systems) {
        const std::vector<Body*> ps = planetsOf(*s);
        const double top = y + ROW_PAD;
        double cy = top, lineH = 0;
        int col = 0, moons = 0;
        for (Body* b : ps) {
            if (col == perLine) { col = 0; cy += lineH + 4; lineH = 0; }
            const double cx = x0 + col * (CELL + 4) + CELL / 2.0;
            const int px = ballPx(b->type), n = int(b->moons.size());
            const int cls = habInfo(*b, s, nullptr).cls;
            const bool dim = m_p->m_filter == 1 ? !(cls > 0 && cls <= 2) : m_p->m_filter == 2 && !n;
            const double D = px + 10;
            m_items.push_back({ keyP(*s, *b), b, s, QRectF(cx - D / 2, cy + SLOT / 2.0 - D / 2, D, D), px, false, dim });
            for (int k = 0; k < n; k++) {
                const Body* m = b->moons[size_t(k)].get();
                const int line = k / 3, inLine = std::min(3, n - line * 3);
                const double mx = cx + (k % 3 - (inLine - 1) / 2.0) * MOON, my = cy + SLOT + 1 + line * MOON + MOON / 2.0;
                const int mc = habInfo(*m, s, b).cls;
                m_items.push_back({ keyM(*s, *b, *m), m, s, QRectF(mx - 8.5, my - 8.5, 17, 17), 12, true, m_p->m_filter == 1 && !(mc > 0 && mc <= 2) });
            }
            moons += n;
            lineH = std::max(lineH, SLOT + (n ? 1.0 + (n + 2) / 3 * MOON : 0.0));
            col++;
        }
        const double h = std::max(44.0, cy + lineH - top) + ROW_PAD * 2;
        const int np = int(ps.size());
        QString sub = np == 1 ? Proclaim::tr("1 mundo") : Proclaim::tr("%1 mundos").arg(np);
        if (moons) sub += QStringLiteral(", ") + (moons == 1 ? Proclaim::tr("1 lua") : Proclaim::tr("%1 luas").arg(moons));
        m_rows.push_back({ s, y, h, d->labelOf(keyS(*s)), sub });
        y += h + 1;
    }
    verticalScrollBar()->setRange(0, std::max(0, int(y + 14) - viewport()->height()));
    verticalScrollBar()->setPageStep(viewport()->height());
    verticalScrollBar()->setSingleStep(40);
}
void ProclaimList::resizeEvent(QResizeEvent*) { layoutRows(); }
void ProclaimList::paintEvent(QPaintEvent*)
{
    QPainter p(viewport());
    Doc* d = m_p->m_doc;
    if (!d) return;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QColor ink = Theme::toColor(Theme::textPrimary()), muted = Theme::toColor(Theme::textMuted()), acc = Theme::toColor(Theme::accentDefault());
    const auto al = [](QColor c, double a) { c.setAlphaF(float(a)); return c; };
    const double dpr = devicePixelRatioF(), W = viewport()->width(), H = viewport()->height(), v = verticalScrollBar()->value();
    QFont fb = font(), fs = font();
    fb.setPixelSize(14); fb.setWeight(QFont::DemiBold);
    fs.setPixelSize(12); fs.setWeight(QFont::Normal);
    const QFontMetricsF mb(fb);
    p.translate(0, -v);
    const int hoverItem = m_hover;
    for (size_t i = 0; i < m_rows.size(); i++) {
        const Row& r = m_rows[i];
        if (r.y + r.h < v || r.y > v + H) continue;
        const bool on = int(i) == m_hoverRow;
        if (on) { p.setPen(Qt::NoPen); p.setBrush(al(ink, .05)); p.drawRoundedRect(QRectF(PAD, r.y, W - PAD * 2 + 6, r.h), 10, 10); }
        p.setPen(al(ink, .07));
        p.drawLine(QPointF(PAD + 4, r.y + r.h + .5), QPointF(W - PAD, r.y + r.h + .5));
        const double my = r.y + r.h / 2;
        const auto c = sysColor(*r.sys);
        p.drawImage(QRectF(PAD + ROW_PAD - 3, my - 11, 22, 22), m_p->m_globes->starBall(QColor(c[0], c[1], c[2]), 22, dpr));
        const double tx = PAD + ROW_PAD + 24, tw = NAME_W - 34;
        p.setFont(fb);
        p.setPen(on && m_hover < 0 ? acc : ink);
        p.drawText(QRectF(tx, my - 19, tw, 19), Qt::AlignVCenter | Qt::AlignLeft, mb.elidedText(r.name, Qt::ElideRight, tw));
        p.setFont(fs);
        p.setPen(muted);
        p.drawText(QRectF(tx, my, tw + 4, 17), Qt::AlignVCenter | Qt::AlignLeft, QFontMetricsF(fs).elidedText(r.sub, Qt::ElideRight, tw + 4));
    }
    // cada bolinha nova custa a textura dela: as que não couberem no tempo do quadro vêm no próximo
    QElapsedTimer t;
    t.start();
    bool more = false;
    for (size_t i = 0; i < m_items.size(); i++) {
        const Item& it = m_items[i];
        if (it.box.bottom() < v - 4 || it.box.top() > v + H + 4) continue;
        const bool did = m_p->m_story.contains(it.key), mk = m_p->inMarks(it.key), hv = int(i) == hoverItem;
        p.setOpacity(it.dim && !mk ? .22 : 1);
        const double pw = it.moon ? 1.5 : 2;
        p.setPen(mk ? QPen(acc, pw) : did ? QPen(al(ink, .7), pw) : hv ? QPen(al(ink, .45), pw) : QPen(Qt::NoPen));
        p.setBrush(mk ? al(acc, .22) : al(ink, .07));
        p.drawEllipse(it.box.adjusted(pw / 2, pw / 2, -pw / 2, -pw / 2));
        const QString ik = it.key + QLatin1Char('|') + QString::number(it.px);
        auto img = m_img.constFind(ik);
        if (img == m_img.constEnd()) {
            if (t.elapsed() < 14) img = m_img.insert(ik, m_p->m_globes->ball(*it.body, it.px, dpr));
            else more = true;
        }
        const QPointF c = it.box.center();
        if (img != m_img.constEnd()) p.drawImage(QRectF(c.x() - it.px / 2.0, c.y() - it.px / 2.0, it.px, it.px), img.value());
        if (mk || did) {
            const double R = it.moon ? 5.5 : 8;
            const QPointF k(it.box.right() - R + (it.moon ? 3 : 4), it.box.top() + R - (it.moon ? 3 : 5));
            p.setOpacity(1);
            const QColor back = mk ? acc : al(ink, .85);
            p.setPen(Qt::NoPen);
            p.setBrush(back);
            p.drawEllipse(k, R, R);
            p.setPen(QPen(mk ? Theme::readableTextOn(acc) : Theme::toColor(Theme::panelBackground()), it.moon ? 1.3 : 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const double q = R / 8;
            p.drawPolyline(QPolygonF({ k + QPointF(-3.4, .2) * q, k + QPointF(-1, 2.8) * q, k + QPointF(3.4, -2.6) * q }));
        }
        p.setOpacity(1);
    }
    if (m_rows.empty()) {
        p.setFont(fb);
        p.setPen(muted);
        p.drawText(QRectF(20, v + 30, W - 40, 50), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_p->m_ask.region.isEmpty() ? Proclaim::tr("Nenhum mundo assim por aqui.") : Proclaim::tr("Nenhum mundo assim neste território."));
    }
    if (more) QTimer::singleShot(0, viewport(), qOverload<>(&QWidget::update));
}
void ProclaimList::mousePressEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    const int i = itemAt(e->position());
    if (i >= 0) { const QString k = m_items[size_t(i)].key; m_p->mark(k); return; }
    const int r = rowAt(e->position());
    if (r >= 0 && e->position().x() < PAD + ROW_PAD + NAME_W && m_p->center) m_p->center(m_rows[size_t(r)].sys->id);
}
void ProclaimList::mouseMoveEvent(QMouseEvent* e)
{
    const int i = itemAt(e->position()), r = rowAt(e->position());
    viewport()->setCursor(i >= 0 || (r >= 0 && e->position().x() < PAD + ROW_PAD + NAME_W) ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (i == m_hover && r == m_hoverRow) return;
    const bool rowChanged = r != m_hoverRow;
    m_hover = i;
    m_hoverRow = r;
    viewport()->update();
    if (rowChanged && m_p->hovered) m_p->hovered(r >= 0 ? m_rows[size_t(r)].sys->id : -1);
}
void ProclaimList::leaveEvent(QEvent* e)
{
    QAbstractScrollArea::leaveEvent(e);
    m_hover = m_hoverRow = -1;
    viewport()->update();
    if (m_p->hovered) m_p->hovered(-1);
}
bool ProclaimList::viewportEvent(QEvent* e)
{
    if (e->type() == QEvent::Leave) leaveEvent(e);
    if (e->type() == QEvent::ToolTip && m_p->m_doc) {
        const auto* h = static_cast<QHelpEvent*>(e);
        const int i = itemAt(h->pos()), r = rowAt(h->pos());
        if (i >= 0) {
            const Item& it = m_items[size_t(i)];
            const Ref o = m_p->m_doc->resolve(it.key);
            QString s = m_p->m_doc->labelOf(it.key) + QStringLiteral(" · ") + worldLine(*it.body, *it.sys, it.moon ? o.body : nullptr);
            if (m_p->m_story.contains(it.key)) s += QStringLiteral(" · ") + Proclaim::tr("já está na história");
            QToolTip::showText(h->globalPos(), s, viewport());
        } else if (r >= 0 && h->pos().x() < PAD + ROW_PAD + NAME_W) {
            const System* s = m_rows[size_t(r)].sys;
            const QString star = s->stars.empty() ? QString() : QCoreApplication::translate("galaxy::Core", starKindLabel(s->stars[0].kind, s->stars[0].pulsar));
            QToolTip::showText(h->globalPos(), Proclaim::tr("%1 · %2. Clique para centrar no mapa").arg(m_rows[size_t(r)].name, star), viewport());
        } else QToolTip::hideText();
        return true;
    }
    return QAbstractScrollArea::viewportEvent(e);
}

} // namespace galaxy
