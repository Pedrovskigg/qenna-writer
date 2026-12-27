#include "RealPanel.h"

#include "GeoData.h"
#include "MapView.h"
#include "TerritorioStore.h"
#include "Theme.h"
#include "carto/CartoIcons.h"

#include <QApplication>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QTimeZone>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace real {
namespace {

constexpr int kSideW = 340;


QColor alpha(const QColor& c, double a) { QColor o = c; o.setAlphaF(float(a)); return o; }

// o centro de um anel (média dos vértices: basta pra dizer em que estado ele cai)
QPointF centroid(const QPolygonF& r)
{
    QPointF s;
    for (const QPointF& p : r) s += p;
    return r.isEmpty() ? s : s / double(r.size());
}

struct ToolDef { const char* key; const char* icon; };
const ToolDef kTools[] = { { "explore", "hand" }, { "bring", "plus" }, { "draw", "pen" }, { "mark", "flag" }, { "rename", "names" } };

} // namespace

Panel::Panel(QWidget* parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    // Ctrl+Z / Ctrl+Y valem com o foco no mapa (clicar nele já dá o foco); no minimapa, não
    m_undoKey = new QShortcut(QKeySequence::Undo, this);
    m_undoKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(m_undoKey, &QShortcut::activated, this, [this]() { undo(); });
    m_redoKey = new QShortcut(QKeySequence::Redo, this);
    m_redoKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(m_redoKey, &QShortcut::activated, this, [this]() { redo(); });
    // (no Windows o Redo já é Ctrl+Y e Ctrl+Shift+Z: um atalho a mais deixaria os dois ambíguos)
    m_map = new MapView(this);
    m_map->setPrefsGroup(QStringLiteral("realmap"));
    m_map->setTextured(true);
    m_map->overlay = [this](QPainter& p) { paintOverlay(p); };
    m_map->overlayTop = [this](QPainter& p) { paintOverlayTop(p); };
    m_map->skipLabel = [this](int kind, int index) { return kind >= 0 && kind < 3 && m_ownLabels[kind].contains(index); };
    m_map->labelReserve = [this]() { return storyLabelRects(); };
    m_map->clickHook = [this](const QPoint& pos) { return click(pos); };
    m_map->doubleClickHook = [this](const QPoint& pos) { return doubleClick(pos); };
    m_map->contextHook = [this](const QPoint& pos, const QPoint& global) { return contextMenu(pos, global); };
    m_map->moveHook = [this](const QPoint& pos) { m_mouse = pos; if (!m_draft.isEmpty()) m_map->update(); };
    m_map->viewChanged = [this]() { scheduleViewSave(); };
    m_map->hoverLabel = [this](int state, int country) -> QString {
        const GeoData& geo = GeoData::instance();
        Hit h;
        h.state = state;
        h.country = country;
        const int it = itemOfReal(h);
        if (it >= 0) return nameOf(m_doc.items[it]);
        if (state >= 0 && state < geo.states().size()) return geo.states()[state].name;
        if (country >= 0 && country < geo.countries().size()) return geo.countries()[country].name;
        return QString();
    };
    m_map->installEventFilter(this);

    m_tools = new QFrame(this);
    m_tools->setProperty("cartoFloat", true);
    auto* tl = new QHBoxLayout(m_tools);
    tl->setContentsMargins(5, 5, 5, 5);
    tl->setSpacing(2);
    for (const ToolDef& d : kTools) {
        auto* b = new QToolButton(m_tools);
        b->setObjectName(QStringLiteral("realTool"));
        b->setProperty("tool", QString::fromLatin1(d.key));
        b->setProperty("ico", QString::fromLatin1(d.icon));
        b->setCheckable(true);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setIconSize(QSize(15, 15));
        connect(b, &QToolButton::clicked, this, [this, k = QString::fromLatin1(d.key)]() { setTool(k); });
        tl->addWidget(b);
        m_toolBtns << b;
    }
    m_toolBtns[0]->setText(tr("Explorar"));
    m_toolBtns[1]->setText(tr("Trazer lugar real"));
    m_toolBtns[2]->setText(tr("Desenhar território"));
    m_toolBtns[3]->setText(tr("Marcar lugar"));
    m_toolBtns[4]->setText(tr("Renomear"));
    for (QToolButton* b : m_toolBtns) b->setToolTip(b->text());   // sem espaço, a barra fica só nos ícones
    auto* sep = new QFrame(m_tools);
    sep->setObjectName(QStringLiteral("realSep"));
    sep->setFixedSize(1, 20);
    tl->addWidget(sep);
    m_globeBtn = new QToolButton(m_tools);
    m_globeBtn->setObjectName(QStringLiteral("realTool"));
    m_globeBtn->setCheckable(true);
    m_globeBtn->setText(tr("Globo"));
    m_globeBtn->setToolTip(tr("Alternar mapa plano / globo 3D"));
    m_globeBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_globeBtn->setCursor(Qt::PointingHandCursor);
    m_globeBtn->setFocusPolicy(Qt::NoFocus);
    m_globeBtn->setIconSize(QSize(15, 15));
    connect(m_globeBtn, &QToolButton::clicked, this, [this](bool on) { showGlobe(on); });
    tl->addWidget(m_globeBtn);

    m_tip = new QLabel(this);
    m_tip->setObjectName(QStringLiteral("realTip"));
    m_tip->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_menuBtn = new QToolButton(this);
    m_menuBtn->setObjectName(QStringLiteral("realMapName"));
    m_menuBtn->setCursor(Qt::PointingHandCursor);
    m_menuBtn->setFocusPolicy(Qt::NoFocus);
    m_menuBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_menuBtn, &QToolButton::clicked, this, [this]() {
        if (!fillMapMenu) return;
        QMenu menu(this);
        fillMapMenu(menu);
        menu.exec(m_menuBtn->mapToGlobal(QPoint(0, m_menuBtn->height() + 4)));
    });

    m_back = new QToolButton(this);
    m_back->setObjectName(QStringLiteral("realBack"));
    m_back->setCursor(Qt::PointingHandCursor);
    m_back->setFocusPolicy(Qt::NoFocus);
    m_back->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_back->hide();
    connect(m_back, &QToolButton::clicked, this, &Panel::backRequested);

    m_toast = new QLabel(this);
    m_toast->setObjectName(QStringLiteral("realToast"));
    m_toast->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_toast->hide();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);

    m_side = new QFrame(this);
    m_side->setObjectName(QStringLiteral("realSide"));
    auto* sl = new QVBoxLayout(m_side);
    sl->setContentsMargins(0, 0, 0, 0);
    m_scroll = new QScrollArea(m_side);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sl->addWidget(m_scroll);

    m_viewTimer = new QTimer(this);
    m_viewTimer->setSingleShot(true);
    m_viewTimer->setInterval(700);
    connect(m_viewTimer, &QTimer::timeout, this, [this]() {
        if (!isOpen()) return;
        m_doc.hasView = true;
        m_map->viewState(&m_doc.globe, &m_doc.va, &m_doc.vb, &m_doc.vc);
        save();
    });

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &Panel::applyTheme);
    applyTheme();
    setTool(QStringLiteral("explore"));
}

Panel::~Panel()
{
    flushView();
}

void Panel::flushView()
{
    if (!m_viewTimer->isActive()) return;
    m_viewTimer->stop();
    if (!isOpen()) return;
    m_doc.hasView = true;
    m_map->viewState(&m_doc.globe, &m_doc.va, &m_doc.vb, &m_doc.vc);
    save();
}

void Panel::setPlaces(TerritorioStore* places)
{
    if (m_places) disconnect(m_places, nullptr, this, nullptr);
    m_places = places;
    if (m_places) connect(m_places, &TerritorioStore::changed, this, [this]() { renderDossier(); m_map->update(); });
}

bool Panel::openFile(const QString& path, const QString& mapName)
{
    Doc d;
    if (!d.load(path)) return false;
    if (path != m_path) { m_undo.clear(); m_redo.clear(); }
    m_path = path;
    m_mapName = mapName;
    m_doc = d;
    m_stamp = QFileInfo(path).lastModified();
    // lugar cuja ficha foi pra Lixeira fica guardado no arquivo, só escondido (live): se ele voltar, volta no mapa
    m_sel.clear();
    m_hasPeek = false;
    m_draft.clear();
    m_viewApplied = m_mode != Mode::Full;   // a vista gravada é a do Mapa; o Criador enquadra o lugar da ficha
    syncLabels();
    m_map->setScope(scopeRings(m_doc.scope), m_doc.scope.hideRest);
    setMapName(mapName);
    renderDossier();
    QTimer::singleShot(0, this, &Panel::fit);
    return true;
}

void Panel::closeMap()
{
    flushView();
    closeRename(false);
    m_undo.clear();
    m_redo.clear();
    m_path.clear();
    m_doc = Doc();
    m_sel.clear();
    m_hasPeek = false;
    m_draft.clear();
    syncLabels();
    m_map->setScope({}, false);
}

void Panel::reloadIfChanged()
{
    if (!isOpen() || QFileInfo(m_path).lastModified() == m_stamp) return;
    const QString keep = m_sel;
    Doc d;
    if (!d.load(m_path)) return;
    m_doc = d;
    m_stamp = QFileInfo(m_path).lastModified();
    syncLabels();
    m_map->setScope(scopeRings(m_doc.scope), m_doc.scope.hideRest);
    m_sel = m_doc.indexOfPlace(keep) >= 0 ? keep : QString();
    renderDossier();
    m_map->update();
}

void Panel::setMapName(const QString& name)
{
    m_mapName = name;
    m_menuBtn->setText(name + QStringLiteral("  ▾"));
    m_menuBtn->adjustSize();
    layoutOverlays();
}

void Panel::setBackButton(const QString& text)
{
    m_backText = text;
    m_back->setText(text);
    m_back->adjustSize();
    layoutOverlays();
}

void Panel::setMode(Mode mode)
{
    m_mode = mode;
    if (mode == Mode::Mini) {
        closeRename(false);
        m_draft.clear();
        m_hasPeek = false;
        if (m_tool != QLatin1String("explore")) setTool(QStringLiteral("explore"));
    }
    if (mode != Mode::Full) m_viewApplied = true;
    renderDossier();
    layoutOverlays();
    m_map->update();
}

void Panel::setCover(int leftPx)
{
    if (leftPx == m_cover) return;
    m_cover = leftPx;
    layoutOverlays();
}

void Panel::refreshMap() { if (m_map) m_map->update(); }

void Panel::highlight(const QString& placeId, bool fly, bool whole)
{
    const int i = m_doc.indexOfPlace(placeId);
    m_sel = i >= 0 ? placeId : QString();
    m_hasPeek = false;
    if (fly && isOpen()) {
        QRectF b = i >= 0 && !whole ? itemBounds(m_doc.items[i]) : scopeBounds(m_doc.scope);
        if (b.isNull()) b = QRectF(-180, -60, 360, 140);
        m_map->flyToBounds(b);
    }
    renderDossier();
    m_map->update();
}

void Panel::removePlace(const QString& placeId)
{
    const int i = m_doc.indexOfPlace(placeId);
    if (i >= 0) removeItem(i);
}

void Panel::showGlobe(bool on)
{
    m_map->setGlobeMode(on);
    if (m_mode == Mode::Full) { fit(); scheduleViewSave(); }
    else highlight(m_sel, true);
    syncTools();
}

bool Panel::globe() const
{
    bool g = true;
    m_map->viewState(&g, nullptr, nullptr, nullptr);
    return g;
}

bool Panel::live(const Item& it) const
{
    return !m_places || m_places->territorio(it.place);
}

void Panel::fit()
{
    if (!isOpen()) return;
    if (m_mode == Mode::Full && m_doc.hasView && !m_viewApplied) {
        m_map->setViewState(m_doc.globe, m_doc.va, m_doc.vb, m_doc.vc);
        m_viewApplied = true;   // só na abertura: trocar de globo depois enquadra de novo
        syncTools();
        return;
    }
    const int i = m_doc.indexOfPlace(m_sel);
    QRectF b = i >= 0 ? itemBounds(m_doc.items[i]) : scopeBounds(m_doc.scope);
    if (b.isNull()) {
        bool globe = true;
        m_map->viewState(&globe, nullptr, nullptr, nullptr);
        if (globe) m_map->setViewState(true, -40.0, 12.0, 1.0);
        else m_map->flyToBounds(QRectF(-180, -90, 360, 180));
    } else m_map->flyToBounds(b);
    syncTools();
}

// ---------------------------------------------------------------- o que tem embaixo do mouse

QString Panel::nameOf(const Item& it) const
{
    if (m_places) if (const auto* t = m_places->territorio(it.place)) if (!t->name.trimmed().isEmpty()) return t->name;
    return it.realName.isEmpty() ? tr("Sem nome") : it.realName;
}

QString Panel::kindLine(const Item& it) const { return Facts::kindLine(it); }

QString Panel::hitName(const Hit& h) const
{
    const GeoData& geo = GeoData::instance();
    if (h.place >= 0) return geo.places()[h.place].name;
    if (h.state >= 0) return geo.states()[h.state].name;
    if (h.country >= 0) return geo.countries()[h.country].name;
    return QString();
}

Panel::Hit Panel::hitAt(const QPoint& pos) const
{
    Hit h;
    const MapView::Pick pk = m_map->pickAt(pos);
    h.ll = pk.lonlat;
    h.onEarth = pk.onEarth;
    // os marcadores do mundo primeiro (o de cima ganha)
    for (int i = int(m_doc.items.size()) - 1; i >= 0; --i) {
        const Item& it = m_doc.items[i];
        if ((it.kind != QLatin1String("city") && it.kind != QLatin1String("point")) || !live(it)) continue;
        bool vis = false;
        const QPointF s = m_map->toScreen(it.at.x(), it.at.y(), &vis);
        if (vis && QLineF(s, QPointF(pos)).length() < 10.0) { h.item = i; return h; }
    }
    if (!pk.onEarth) return h;
    for (int i = int(m_doc.items.size()) - 1; i >= 0; --i)
        if (m_doc.items[i].kind == QLatin1String("terr") && live(m_doc.items[i]) && containsPoint({ m_doc.items[i].ring }, pk.lonlat)) { h.item = i; return h; }
    // só a cidade que tem o nome escrito no mapa, clicada no ponto: no zoom de país os pontinhos cobrem
    // o mapa e clicar no meio de um estado trazia uma cidade qualquer ali perto (Jaú no lugar de São Paulo)
    h.place = m_map->labeledCityAt(pos);
    // o estado vale quando o mapa já mostra os estados, ou quando o mundo é um país ou um estado
    const bool states = m_map->zoomRatio() >= 3.0 || m_doc.scope.type != QLatin1String("world");
    h.state = states ? pk.state : -1;
    h.country = pk.country;
    // a feição real que já é do mundo: a cidade, o estado ou o país
    Hit probe = h;
    int it = itemOfReal(probe);
    if (it < 0 && pk.state >= 0 && h.state < 0) { probe.state = pk.state; it = itemOfReal(probe); }
    if (it >= 0) h.item = it;
    return h;
}

int Panel::itemOfReal(const Hit& h) const
{
    const GeoData& geo = GeoData::instance();
    if (h.place >= 0 && h.place < geo.places().size()) {
        const GeoData::Place& pl = geo.places()[h.place];
        for (int i = 0; i < m_doc.items.size(); ++i) {
            const Item& it = m_doc.items[i];
            if (it.kind == QLatin1String("city") && live(it) && it.city == pl.name && it.cc == pl.countryCode
                && std::abs(it.at.x() - pl.lon) < 1e-3 && std::abs(it.at.y() - pl.lat) < 1e-3) return i;
        }
        return -1;
    }
    if (h.state >= 0 && h.state < geo.states().size()) {
        const GeoData::State& st = geo.states()[h.state];
        for (int i = 0; i < m_doc.items.size(); ++i)
            if (m_doc.items[i].kind == QLatin1String("state") && live(m_doc.items[i]) && m_doc.items[i].state == st.name && m_doc.items[i].country == st.country) return i;
    }
    if (h.country >= 0 && h.country < geo.countries().size()) {
        const QString en = geo.countries()[h.country].nameEn;
        for (int i = 0; i < m_doc.items.size(); ++i)
            if (m_doc.items[i].kind == QLatin1String("country") && live(m_doc.items[i]) && m_doc.items[i].country == en) return i;
    }
    return -1;
}

int Panel::addItem(Item it, const QString& name)
{
    if (!m_places) return -1;
    it.place = m_places->addTerritorio(name);
    if (!it.color.isValid()) it.color = m_doc.nextColor();
    m_doc.items.push_back(it);
    save();
    Step st;
    st.kind = Step::Add;
    st.item = it;
    st.index = int(m_doc.items.size()) - 1;
    record(st);
    emit changed();
    return int(m_doc.items.size()) - 1;
}

int Panel::bring(const Hit& h, bool* existed)
{
    if (existed) *existed = false;
    if (h.item >= 0) { if (existed) *existed = true; return h.item; }
    const int had = itemOfReal(h);
    if (had >= 0) { if (existed) *existed = true; return had; }
    const GeoData& geo = GeoData::instance();
    Item it;
    QString name;
    if (h.place >= 0) {
        const GeoData::Place& pl = geo.places()[h.place];
        it.kind = QStringLiteral("city");
        it.city = pl.name;
        it.cc = pl.countryCode;
        it.state = pl.state;
        for (const auto& c : geo.countries()) if (c.iso == pl.countryCode) { it.country = c.nameEn; break; }
        it.at = QPointF(pl.lon, pl.lat);
        name = pl.name;
    } else if (h.state >= 0) {
        const GeoData::State& st = geo.states()[h.state];
        it.kind = QStringLiteral("state");
        it.state = st.name;
        it.country = st.country;
        name = st.name;
    } else if (h.country >= 0) {
        const GeoData::Country& c = geo.countries()[h.country];
        it.kind = QStringLiteral("country");
        it.country = c.nameEn;
        name = c.name;
    } else return -1;
    it.realName = name;
    return addItem(it, name);
}

// ---------------------------------------------------------------- as ferramentas

void Panel::setTool(const QString& tool)
{
    m_tool = tool;
    m_draft.clear();
    closeRename(true);
    static const QHash<QString, const char*> tips = {
        { QStringLiteral("explore"), QT_TR_NOOP("Arraste pra andar, role pra dar zoom. Clique num lugar pra ver a ficha.") },
        { QStringLiteral("bring"), QT_TR_NOOP("Clique num estado, país ou cidade de verdade: ele entra no mundo com a borda real.") },
        { QStringLiteral("draw"), QT_TR_NOOP("Clique pra pôr cada ponta. Clique na primeira (ou dois cliques) pra fechar. Esc desiste.") },
        { QStringLiteral("mark"), QT_TR_NOOP("Clique onde fica o lugar inventado. O mapa descobre em que estado e perto de que cidade ele cai.") },
        { QStringLiteral("rename"), QT_TR_NOOP("Clique num lugar e dê o nome da sua história. O nome real fica guardado.") },
    };
    m_tip->setText(tr(tips.value(tool, tips.value(QStringLiteral("explore")))));
    m_tip->adjustSize();
    m_map->setCursor(tool == QLatin1String("explore") ? Qt::OpenHandCursor : Qt::CrossCursor);
    syncTools();
    layoutOverlays();
    m_map->update();
}

bool Panel::click(const QPoint& pos)
{
    setFocus();
    if (m_ren) closeRename(true);
    const Hit h = hitAt(pos);
    if (m_mode == Mode::Mini) {
        // o minimapa só escolhe: um lugar do mundo abre a ficha dele (o mesmo de novo volta o zoom pra ele)
        if (h.item < 0) return true;
        const QString place = m_doc.items[h.item].place;
        if (place == m_sel) highlight(place, true);
        else selectPlace(place, false);
        return true;
    }
    if (m_tool == QLatin1String("explore")) {
        if (h.item >= 0) { m_hasPeek = false; selectPlace(m_doc.items[h.item].place, false); }
        else if (h.onEarth && (h.place >= 0 || h.state >= 0 || h.country >= 0)) { m_peek = h; m_hasPeek = true; m_sel.clear(); renderDossier(); m_map->update(); }
        else { m_hasPeek = false; m_sel.clear(); renderDossier(); m_map->update(); }
        return true;
    }
    if (m_tool == QLatin1String("bring")) {
        bool existed = false;
        const int i = bring(h, &existed);
        if (i < 0) return true;
        m_hasPeek = false;
        selectPlace(m_doc.items[i].place, false);
        toast(existed ? tr("%1 já está no mundo.").arg(nameOf(m_doc.items[i])) : tr("%1 entrou no mundo.").arg(nameOf(m_doc.items[i])));
        return true;
    }
    if (m_tool == QLatin1String("mark")) {
        if (!h.onEarth) return true;
        Item it;
        it.kind = QStringLiteral("point");
        it.at = h.ll;
        // nasce com um nome que ajuda a achar na lista ("Lugar perto de Cabo Frio"); troca-se na hora ou depois
        const int near = nearestCity(h.ll, 50000);
        const int i = addItem(it, near >= 0 ? tr("Lugar perto de %1").arg(GeoData::instance().places()[near].name)
                                            : tr("Lugar sem nome"));
        if (i < 0) return true;
        m_hasPeek = false;
        selectPlace(m_doc.items[i].place, false);
        openRename(i, pos);
        return true;
    }
    if (m_tool == QLatin1String("rename")) {
        bool existed = false;
        const int i = bring(h, &existed);
        if (i < 0) return true;
        m_hasPeek = false;
        selectPlace(m_doc.items[i].place, false);
        openRename(i, pos);
        return true;
    }
    if (m_tool == QLatin1String("draw")) {
        if (!h.onEarth) return true;
        if (m_draft.size() >= 3) {
            bool vis = false;
            const QPointF f = m_map->toScreen(m_draft.first().x(), m_draft.first().y(), &vis);
            if (vis && QLineF(f, QPointF(pos)).length() < 10.0) { closeDraft(pos); return true; }
        }
        m_draft << h.ll;
        m_map->update();
        return true;
    }
    return false;
}

bool Panel::doubleClick(const QPoint& pos)
{
    if (m_tool != QLatin1String("draw")) return false;
    // o segundo clique do duplo já pôs uma ponta repetida
    if (m_draft.size() >= 2 && m_draft.last() == m_draft[m_draft.size() - 2]) m_draft.removeLast();
    closeDraft(pos);
    return true;
}

void Panel::closeDraft(const QPoint& at)
{
    QPolygonF d = m_draft;
    m_draft.clear();
    if (d.size() < 3) { m_map->update(); return; }
    Item it;
    it.kind = QStringLiteral("terr");
    it.ring = d;
    // o mesmo pro território: a cidade mais perto do meio dele
    QPointF mid;
    for (const QPointF& q : d) mid += q;
    mid /= qreal(d.size());
    const int near = nearestCity(mid, 50000);
    const int i = addItem(it, near >= 0 ? tr("Território perto de %1").arg(GeoData::instance().places()[near].name)
                                        : tr("Território sem nome"));
    if (i < 0) return;
    m_hasPeek = false;
    selectPlace(m_doc.items[i].place, false);
    openRename(i, at);
}

void Panel::selectPlace(const QString& placeId, bool fly)
{
    const int i = m_doc.indexOfPlace(placeId);
    m_sel = i >= 0 ? placeId : QString();
    m_hasPeek = false;
    if (i >= 0 && fly) m_map->flyToBounds(itemBounds(m_doc.items[i]));
    renderDossier();
    m_map->update();
    if (i >= 0) emit placeSelected(placeId);
}

// ---------------------------------------------------------------- renomear

void Panel::openRename(int item, QPoint at)
{
    closeRename(false);
    if (item < 0 || item >= m_doc.items.size()) return;
    m_renItem = item;
    const Item& it = m_doc.items[item];
    m_ren = new QFrame(this);
    m_ren->setProperty("cartoFloat", true);
    auto* l = new QVBoxLayout(m_ren);
    l->setContentsMargins(12, 10, 12, 10);
    l->setSpacing(6);
    auto* cap = new QLabel(tr("NOME NA HISTÓRIA"), m_ren);
    cap->setObjectName(QStringLiteral("cartoCaption"));
    l->addWidget(cap);
    m_renEdit = new QLineEdit(nameOf(it), m_ren);
    m_renEdit->setObjectName(QStringLiteral("cartoField"));
    m_renEdit->setMinimumWidth(220);
    m_renEdit->installEventFilter(this);
    l->addWidget(m_renEdit);
    auto* n = new QLabel(it.isReal() ? tr("Nome real: %1 (fica guardado)").arg(it.realName) : tr("Enter guarda, Esc cancela"), m_ren);
    n->setObjectName(QStringLiteral("cartoNote"));
    l->addWidget(n);
    m_ren->setStyleSheet(styleSheet());
    m_ren->adjustSize();
    const QPoint p = m_map->mapTo(this, at) + QPoint(12, 12);
    m_ren->move(std::clamp(p.x(), 8, std::max(8, m_map->width() - m_ren->width() - 8)),
                std::clamp(p.y(), 8, std::max(8, height() - m_ren->height() - 8)));
    m_ren->show();
    m_ren->raise();
    m_renEdit->setFocus();
    m_renEdit->selectAll();
}

void Panel::closeRename(bool keep)
{
    if (!m_ren) return;
    QFrame* box = m_ren;
    m_ren = nullptr;
    const int item = m_renItem;
    const QString text = m_renEdit ? m_renEdit->text() : QString();
    m_renItem = -1;
    m_renEdit = nullptr;
    box->hide();
    box->deleteLater();
    if (keep) renameItem(item, text);
    setFocus();
}

void Panel::renameItem(int item, const QString& name)
{
    if (!m_places || item < 0 || item >= m_doc.items.size()) return;
    const Item& it = m_doc.items[item];
    QString n = name.trimmed();
    if (n.isEmpty()) n = it.isReal() ? it.realName : nameOf(it);   // em branco: o real volta; inventado fica como estava
    if (n == nameOf(it)) return;
    Step st;
    st.kind = Step::Rename;
    st.item = it;
    st.before = nameOf(it);
    st.after = n;
    record(st);
    m_places->updateTerritorio(it.place, n);
    if (it.isReal()) toast(n == it.realName ? tr("Voltou ao nome real.") : tr("Renomeado. O nome real continua guardado."));
    emit changed();
    renderDossier();
    m_map->update();
}

void Panel::removeItem(int item)
{
    if (item < 0 || item >= m_doc.items.size()) return;
    const QString name = nameOf(m_doc.items[item]);
    if (m_doc.items[item].place == m_sel) m_sel.clear();
    Step st;
    st.kind = Step::Remove;
    st.item = m_doc.items[item];
    st.index = item;
    record(st);
    m_doc.items.removeAt(item);
    save();
    emit changed();
    renderDossier();
    m_map->update();
    toast(tr("%1 saiu do mapa. A ficha continua no Criador.").arg(name));
}

// ---------------------------------------------------------------- botão direito num lugar

bool Panel::contextMenu(const QPoint& pos, const QPoint& global)
{
    if (m_mode == Mode::Mini || !isOpen() || !m_draft.isEmpty()) return false;
    const Hit h = hitAt(pos);
    if (h.item < 0) return false;
    const QString place = m_doc.items[h.item].place;
    if (m_sel != place) selectPlace(place, false);
    QMenu menu(this);
    menu.addAction(tr("Renomear"), this, [this, place, pos]() {
        const int i = m_doc.indexOfPlace(place);
        if (i >= 0) openRename(i, pos);
    });
    if (m_mode == Mode::Full && openPlace) menu.addAction(tr("Abrir a ficha"), this, [this, place]() { openPlace(place); });
    menu.addSeparator();
    menu.addAction(tr("Tirar do mapa"), this, [this, place]() { removePlace(place); });
    menu.addAction(tr("Mandar pra lixeira"), this, [this, place]() { trashPlace(place); });
    menu.exec(global);
    return true;
}

void Panel::trashPlace(const QString& placeId)
{
    if (!m_places || !m_places->territorio(placeId)) return;
    const int i = m_doc.indexOfPlace(placeId);
    const QString name = m_places->territorio(placeId)->name;
    Step st;
    st.kind = Step::Trash;
    if (i >= 0) { st.item = m_doc.items[i]; st.index = i; } else st.item.place = placeId;
    record(st);
    if (m_sel == placeId) m_sel.clear();
    // o lugar continua no arquivo do mapa, só escondido: se voltar da Lixeira, volta no mapa
    m_places->trashTerritorio(placeId);
    syncLabels();
    emit changed();
    renderDossier();
    m_map->update();
    toast(tr("%1 foi pra lixeira. Ctrl+Z traz de volta (ou o botão Lixeira, no Criador).").arg(name));
}

// ---------------------------------------------------------------- desfazer e refazer

void Panel::record(Step st)
{
    if (m_replaying) return;
    // marcar e o renomear de logo depois são um gesto só: desfazer a criação já leva o nome junto
    if (st.kind == Step::Rename && !m_undo.empty() && m_undo.back().kind == Step::Add && m_undo.back().item.place == st.item.place)
        return;
    m_undo.push_back(std::move(st));
    if (m_undo.size() > 100) m_undo.erase(m_undo.begin());
    m_redo.clear();
}

void Panel::applyStep(Step& st, bool undoing)
{
    const QString place = st.item.place;
    const auto takeOff = [this, &place]() {
        const int i = m_doc.indexOfPlace(place);
        if (i < 0) return;
        if (m_sel == place) m_sel.clear();
        m_doc.items.removeAt(i);
    };
    const auto putBack = [this, &st, &place]() {
        if (m_doc.indexOfPlace(place) >= 0) return;
        m_doc.items.insert(qBound(0, st.index, int(m_doc.items.size())), st.item);
        m_sel = place;
    };
    const QString name = m_places && m_places->territorio(place) ? m_places->territorio(place)->name
                                                                 : (st.hadTerr ? st.terr.name : st.item.realName);
    if (st.kind == Step::Rename) {
        if (m_places) m_places->updateTerritorio(place, undoing ? st.before : st.after);
        m_sel = place;
        toast(undoing ? tr("Desfeito: voltou a se chamar %1.").arg(st.before) : tr("Refeito: %1.").arg(st.after));
        return;
    }
    if (st.kind == Step::Trash) {
        if (m_places) {
            if (undoing) m_places->restoreTerritorio(place);
            else m_places->trashTerritorio(place);
        }
        m_sel = undoing ? place : QString();
        syncLabels();
        toast(undoing ? tr("Desfeito: %1 voltou da lixeira.").arg(name) : tr("%1 foi pra lixeira de novo.").arg(name));
        return;
    }
    const bool removes = (st.kind == Step::Add) == undoing;   // desfazer criar = tirar; desfazer tirar = pôr de volta
    if (removes) {
        takeOff();
        if (st.kind == Step::Add && m_places) {
            // a ficha só sai junto se ainda está em branco e ninguém aponta pra ela; senão fica no Criador
            const auto* t = m_places->territorio(place);
            bool blank = t && t->content.trimmed().isEmpty() && t->profile.isEmpty() && t->customFields.isEmpty()
                      && t->avatarDataUrl.isEmpty() && t->nodes.isEmpty() && t->mentions.isEmpty() && t->tags.isEmpty();
            if (blank) for (const auto& l : m_places->links()) if (l.fromTerritorioId == place || l.toTerritorioId == place) { blank = false; break; }
            if (blank && placeInUse && placeInUse(place)) blank = false;
            st.hadTerr = blank;
            if (blank) {
                st.terr = *t;
                m_places->removeTerritorio(place);
                toast(tr("Desfeito: %1 saiu do mundo.").arg(name));
            } else if (t) {
                toast(tr("Desfeito: %1 saiu do mapa. A ficha já tinha coisa, então continua no Criador.").arg(name));
            }
        } else {
            toast(tr("%1 saiu do mapa de novo.").arg(name));
        }
    } else {
        if (st.kind == Step::Add && st.hadTerr && m_places && !m_places->territorio(place)) m_places->insertTerritorio(st.terr);
        putBack();
        toast(undoing ? tr("Desfeito: %1 voltou pro mapa.").arg(name) : tr("Refeito: %1 voltou pro mundo.").arg(name));
    }
    save();
}

bool Panel::undo()
{
    if (m_mode == Mode::Mini || !isOpen()) return false;
    if (m_ren) { closeRename(false); return true; }
    // desenhando: tira a última ponta
    if (!m_draft.isEmpty()) { m_draft.removeLast(); m_map->update(); return true; }
    if (m_undo.empty()) { toast(tr("Nada pra desfazer.")); return false; }
    Step st = std::move(m_undo.back());
    m_undo.pop_back();
    m_replaying = true;
    applyStep(st, true);
    m_replaying = false;
    m_redo.push_back(std::move(st));
    emit changed();
    if (!m_sel.isEmpty()) emit placeSelected(m_sel);
    renderDossier();
    m_map->update();
    return true;
}

bool Panel::redo()
{
    if (m_mode == Mode::Mini || !isOpen()) return false;
    if (m_redo.empty()) { toast(tr("Nada pra refazer.")); return false; }
    Step st = std::move(m_redo.back());
    m_redo.pop_back();
    m_replaying = true;
    applyStep(st, false);
    m_replaying = false;
    m_undo.push_back(std::move(st));
    emit changed();
    if (!m_sel.isEmpty()) emit placeSelected(m_sel);
    renderDossier();
    m_map->update();
    return true;
}

// ---------------------------------------------------------------- desenho

// Onde os nomes da história vão ficar na tela: o mapa não escreve cidade por cima deles.
QVector<QRectF> Panel::storyLabelRects() const
{
    QVector<QRectF> out;
    QFont f = font();
    f.setPixelSize(12);
    f.setBold(true);
    const QFontMetricsF fm(f);
    for (const Item& it : m_doc.items) {
        if (!live(it)) continue;
        const QString t = nameOf(it);
        if (it.isArea()) {
            const QRectF b = itemBounds(it);
            const QPointF c = it.kind == QLatin1String("terr") ? centroid(it.ring) : b.center();
            bool vis = false;
            const QPointF s = m_map->toScreen(c.x(), c.y(), &vis);
            if (!vis) continue;
            bool v1 = false, v2 = false;
            const QPointF a = m_map->toScreen(b.left(), b.center().y(), &v1), z = m_map->toScreen(b.right(), b.center().y(), &v2);
            if (v1 && v2 && std::abs(z.x() - a.x()) < fm.horizontalAdvance(t) * 0.6) continue;
            const double w = fm.horizontalAdvance(t);
            out.append(QRectF(s.x() - w / 2.0 - 4, s.y() + fm.ascent() / 2.5 - fm.ascent() - 3, w + 8, fm.height() + 6));
        } else if (it.kind == QLatin1String("city") || it.kind == QLatin1String("point")) {
            bool vis = false;
            const QPointF s = m_map->toScreen(it.at.x(), it.at.y(), &vis);
            if (!vis) continue;
            const double top = it.kind == QLatin1String("point") ? s.y() - 22 : s.y() - 8;
            out.append(QRectF(s.x() - 10, top, fm.horizontalAdvance(t) + 24, s.y() + fm.height() - top + 2));
        }
    }
    return out;
}

void Panel::paintOverlay(QPainter& p)
{
    p.setRenderHint(QPainter::Antialiasing, true);
    // a feição espiada (ainda não é do mundo)
    if (m_hasPeek && m_peek.item < 0) {
        const GeoData& geo = GeoData::instance();
        QVector<QPolygonF> rings;
        if (m_peek.place < 0 && m_peek.state >= 0) rings = geo.states()[m_peek.state].rings;
        else if (m_peek.place < 0 && m_peek.country >= 0) rings = geo.countries()[m_peek.country].rings;
        QPainterPath path;
        for (const QPolygonF& r : rings) { const QPolygonF s = m_map->screenRing(r); if (s.size() >= 3) path.addPolygon(s); }
        p.setBrush(QColor(255, 255, 255, 36));
        p.setPen(QPen(QColor(255, 255, 255, 190), 1.5));
        p.drawPath(path);
    }
    // as áreas: as reais primeiro (são grandes, tinta leve), os territórios desenhados por cima
    for (int pass = 0; pass < 2; ++pass) {
        for (const Item& it : m_doc.items) {
            if (!it.isArea() || !live(it) || (it.kind == QLatin1String("terr")) != (pass == 1)) continue;
            QPainterPath path;
            path.setFillRule(Qt::OddEvenFill);
            for (const QPolygonF& r : itemRings(it)) { const QPolygonF s = m_map->screenRing(r); if (s.size() >= 3) path.addPolygon(s); }
            if (path.isEmpty()) continue;
            const bool sel = it.place == m_sel, terr = pass == 1;
            if (m_paint.on) {
                // pintado por dado da ficha: a cor do valor (duas viram listras); sem o dado, cinza; o escolhido, contorno claro
                const auto v = m_paint.places.value(it.place, { {}, 1.0 });
                const QList<QColor>& cs = v.first;
                const double k = v.second;
                const QPen edge = sel ? QPen(QColor(252, 248, 238), 2.6) : cs.isEmpty() ? QPen(QColor(236, 233, 225, 90), 1.2) : QPen(alpha(cs.first(), .95 * k), 2.0);
                if (cs.isEmpty()) p.setBrush(m_paint.dimRest ? QColor(58, 56, 52, 128) : QColor(0, 0, 0, 0));
                else p.setBrush(alpha(cs.first(), .5 * k));
                p.setPen(cs.size() > 1 ? QPen(Qt::NoPen) : edge);
                if (cs.size() > 1) {
                    p.save();
                    p.setClipPath(path, Qt::IntersectClip);
                    const QRectF b = path.boundingRect().intersected(QRectF(rect()));
                    const double w = 13 * M_SQRT2;
                    const int n = int(cs.size());
                    p.setPen(Qt::NoPen);
                    for (int i = int(std::floor((b.left() + b.top()) / w)); i * w < b.right() + b.bottom(); ++i) {
                        const double a = i * w, y0 = b.top(), y1 = b.bottom();
                        p.setBrush(alpha(cs[((i % n) + n) % n], .5 * k));
                        p.drawPolygon(QPolygonF({ { a - y0, y0 }, { a + w - y0, y0 }, { a + w - y1, y1 }, { a - y1, y1 } }));
                    }
                    p.restore();
                    p.setBrush(Qt::NoBrush);
                    p.setPen(edge);
                }
                p.drawPath(path);
                continue;
            }
            p.setBrush(alpha(it.color, terr ? (sel ? .5 : .38) : (sel ? .2 : .12)));
            p.setPen(QPen(alpha(it.color, sel ? 1.0 : .85), terr ? (sel ? 2.6 : 2.0) : (sel ? 2.4 : 1.6)));
            p.drawPath(path);
        }
    }
}

// Os nomes, os alfinetes e o rascunho: por cima dos nomes e pontos do próprio mapa
void Panel::paintOverlayTop(QPainter& p)
{
    p.setRenderHint(QPainter::Antialiasing, true);
    // o nome das áreas do mundo, no meio delas
    QFont f = font();
    f.setPixelSize(12);
    f.setBold(true);
    p.setFont(f);
    const QFontMetricsF fm(f);
    auto halo = [&](const QPointF& at, const QString& t, const QColor& fg) {
        QPainterPath tp;
        tp.addText(at, f, t);
        p.setPen(QPen(QColor(10, 10, 12, 210), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(tp);
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(tp);
    };
    for (const Item& it : m_doc.items) {
        if (!it.isArea() || !live(it)) continue;
        const QRectF b = itemBounds(it);
        const QPointF c = it.kind == QLatin1String("terr") ? centroid(it.ring) : b.center();
        bool vis = false;
        const QPointF s = m_map->toScreen(c.x(), c.y(), &vis);
        if (!vis || !rect().contains(s.toPoint())) continue;
        // só quando a área cabe o nome na tela
        bool v1 = false, v2 = false;
        const QPointF a = m_map->toScreen(b.left(), b.center().y(), &v1), z = m_map->toScreen(b.right(), b.center().y(), &v2);
        const QString t = nameOf(it);
        if (v1 && v2 && std::abs(z.x() - a.x()) < fm.horizontalAdvance(t) * 0.6) continue;
        halo(QPointF(s.x() - fm.horizontalAdvance(t) / 2.0, s.y() + fm.ascent() / 2.5), t, QColor(250, 248, 242));
    }
    // os marcadores: cidades reais e lugares inventados
    for (const Item& it : m_doc.items) {
        if ((it.kind != QLatin1String("city") && it.kind != QLatin1String("point")) || !live(it)) continue;
        bool vis = false;
        const QPointF s = m_map->toScreen(it.at.x(), it.at.y(), &vis);
        if (!vis || !QRectF(rect()).adjusted(-20, -20, 20, 20).contains(s)) continue;
        const bool sel = it.place == m_sel;
        p.setPen(QPen(QColor(255, 255, 255, 235), sel ? 2.2 : 1.6));
        QColor dot = it.color;
        if (m_paint.on) {
            const auto v = m_paint.places.value(it.place, { {}, 1.0 });
            dot = v.first.isEmpty() ? QColor(120, 116, 108) : v.first.first();
        }
        p.setBrush(dot);
        if (it.kind == QLatin1String("point")) {
            // alfinete: gota com o furo
            QPainterPath pin;
            const double r = sel ? 7.0 : 6.0;
            pin.moveTo(s);
            pin.cubicTo(s + QPointF(-r * 1.1, -r * 1.3), s + QPointF(-r, -r * 2.9), s + QPointF(0, -r * 2.9));
            pin.cubicTo(s + QPointF(r, -r * 2.9), s + QPointF(r * 1.1, -r * 1.3), s);
            p.drawPath(pin);
            p.setBrush(QColor(255, 255, 255, 230));
            p.setPen(Qt::NoPen);
            p.drawEllipse(s + QPointF(0, -r * 1.95), r * 0.38, r * 0.38);
        } else {
            p.drawEllipse(s, sel ? 6.0 : 5.0, sel ? 6.0 : 5.0);
        }
        halo(s + QPointF(9, 4), nameOf(it), QColor(250, 248, 242));
    }
    // o território sendo desenhado
    if (!m_draft.isEmpty()) {
        QPolygonF pts;
        for (const QPointF& ll : m_draft) {
            bool vis = false;
            pts << m_map->toScreen(ll.x(), ll.y(), &vis);
        }
        const QColor ink = QColor(Theme::accentDefault());
        if (pts.size() >= 3) {
            p.setPen(Qt::NoPen);
            p.setBrush(alpha(ink, .18));
            p.drawPolygon(pts);
        }
        p.setPen(QPen(ink, 2.0, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(pts);
        p.drawLine(pts.last(), QPointF(m_mouse));
        p.setPen(QPen(Qt::white, 1.5));
        for (int i = 0; i < pts.size(); ++i) {
            p.setBrush(i == 0 ? ink : QColor(30, 30, 32));
            p.drawEllipse(pts[i], i == 0 ? 6.0 : 3.5, i == 0 ? 6.0 : 3.5);
        }
    }
}

// ---------------------------------------------------------------- a ficha ao lado

void Panel::renderDossier()
{
    syncPeekCard();
    if (m_mode != Mode::Full) return;   // fora do Mapa o dossiê é a ficha do Criador
    QWidget* body = new QWidget();
    body->setObjectName(QStringLiteral("realSideBody"));
    auto* v = new QVBoxLayout(body);
    v->setContentsMargins(20, 20, 20, 20);
    v->setSpacing(8);
    const auto label = [&](const QString& text, const QString& obj) {
        auto* l = new QLabel(text, body);
        l->setObjectName(obj);
        l->setWordWrap(true);
        l->setTextFormat(Qt::RichText);
        v->addWidget(l);
        return l;
    };
    const auto button = [&](const QString& text, bool primary) {
        auto* b = new QPushButton(text, body);
        b->setObjectName(primary ? QStringLiteral("cartoGo") : QStringLiteral("cartoSize"));
        b->setCursor(Qt::PointingHandCursor);
        v->addWidget(b);
        return b;
    };
    QGridLayout* grid = nullptr;
    const auto fact = [&](const QString& l, const QString& val, const QString& small = QString()) {
        if (val.isEmpty()) return;
        if (!grid) { grid = new QGridLayout(); grid->setHorizontalSpacing(14); grid->setVerticalSpacing(7); grid->setColumnStretch(1, 1); v->addLayout(grid); }
        const int r = grid->rowCount();
        auto* a = new QLabel(l, body);
        a->setObjectName(QStringLiteral("realFactL"));
        auto* b = new QLabel(small.isEmpty() ? val.toHtmlEscaped() : val.toHtmlEscaped() + QStringLiteral(" <span style=\"font-size:11px;opacity:.65;\">%1</span>").arg(small.toHtmlEscaped()), body);
        b->setObjectName(QStringLiteral("realFactV"));
        b->setWordWrap(true);
        b->setTextFormat(Qt::RichText);
        grid->addWidget(a, r, 0, Qt::AlignTop);
        grid->addWidget(b, r, 1, Qt::AlignTop);
    };
    const GeoData& geo = GeoData::instance();
    const int i = m_doc.indexOfPlace(m_sel);

    if (m_hasPeek && i < 0) {
        const QString n = hitName(m_peek);
        QString k;
        if (m_peek.place >= 0) k = tr("Cidade real · %1").arg(geo.places()[m_peek.place].state);
        else if (m_peek.state >= 0) k = tr("Estado real · %1").arg(countryDisplay(geo.states()[m_peek.state].country));
        else k = tr("País real");
        label(n.toHtmlEscaped(), QStringLiteral("realTitle"));
        label(k.toHtmlEscaped(), QStringLiteral("cartoNote"));
        v->addSpacing(6);
        label(tr("Ainda não faz parte do mundo."), QStringLiteral("realText"));
        auto* go = button(tr("Trazer pro mundo"), true);
        connect(go, &QPushButton::clicked, this, [this]() {
            bool existed = false;
            const int at = bring(m_peek, &existed);
            if (at < 0) return;
            m_hasPeek = false;
            selectPlace(m_doc.items[at].place, false);
            toast(tr("%1 entrou no mundo.").arg(nameOf(m_doc.items[at])));
        });
    } else if (i < 0) {
        const bool empty = std::none_of(m_doc.items.begin(), m_doc.items.end(), [this](const Item& o) { return live(o); });
        label(empty ? tr("Mundo vazio") : tr("Nada escolhido"), QStringLiteral("realTitle"));
        label(empty ? tr("Use \"Trazer lugar real\" pra trazer um país, um estado ou uma cidade de verdade, ou desenhe e marque o que a história inventa.")
                                    : tr("Clique num lugar do mapa pra ver a ficha."), QStringLiteral("cartoNote"));
    } else {
        const Item& it = m_doc.items[i];
        const QString name = nameOf(it);
        const bool renamed = it.isReal() && name != it.realName;
        label(name.toHtmlEscaped(), QStringLiteral("realTitle"));
        label(kindLine(it).toHtmlEscaped() + (renamed ? QStringLiteral("  ·  <span style=\"color:%1;\">%2</span>").arg(QColor(Theme::accentDefault()).name(), tr("real: %1").arg(it.realName).toHtmlEscaped()) : QString()),
              QStringLiteral("cartoNote"));
        v->addSpacing(8);
        label(tr("NA HISTÓRIA"), QStringLiteral("cartoCaption"));
        auto* nameEdit = new QLineEdit(name, body);
        nameEdit->setObjectName(QStringLiteral("cartoField"));
        connect(nameEdit, &QLineEdit::editingFinished, this, [this, nameEdit, place = it.place]() {
            const int at = m_doc.indexOfPlace(place);
            const QString t = nameEdit->text();
            QTimer::singleShot(0, this, [this, at, t]() { renameItem(at, t); });
        });
        v->addWidget(nameEdit);
        if (it.isReal()) {
            // o link na cor de destaque (o azul padrão do Qt some no fundo escuro)
            QString text = renamed ? tr("Nome real: %1 · <a href=\"reset\">voltar ao nome real</a>").arg(it.realName.toHtmlEscaped())
                                   : tr("Mesmo nome do mundo real. Mude se a história pedir.");
            text.replace(QStringLiteral("<a href=\"reset\">"), QStringLiteral("<a href=\"reset\" style=\"color:%1; text-decoration:none;\">").arg(Theme::accentDefault()));
            auto* orig = label(text, QStringLiteral("cartoNote"));
            connect(orig, &QLabel::linkActivated, this, [this, place = it.place]() {
                const int at = m_doc.indexOfPlace(place);
                if (at >= 0) QTimer::singleShot(0, this, [this, at]() { renameItem(at, m_doc.items[at].realName); });
            });
        }
        v->addSpacing(10);
        label(Facts::heading(it), QStringLiteral("cartoCaption"));
        for (const Fact& f : Facts::of(it, m_doc, [this](const Item& o) { return live(o) ? nameOf(o) : QString(); })) fact(f.label, f.value, f.small);
        v->addSpacing(14);
        if (openPlace) {
            auto* open = button(tr("Abrir a ficha"), true);
            connect(open, &QPushButton::clicked, this, [this, place = it.place]() { if (openPlace) openPlace(place); });
        }
        auto* fly = button(tr("Ver no mapa"), false);
        connect(fly, &QPushButton::clicked, this, [this, place = it.place]() { selectPlace(place, true); });
        auto* out = button(tr("Tirar do mapa"), false);
        out->setToolTip(tr("O lugar sai do mapa. A ficha dele continua no Criador, com tudo o que foi escrito."));
        connect(out, &QPushButton::clicked, this, [this, place = it.place]() {
            const int at = m_doc.indexOfPlace(place);
            QTimer::singleShot(0, this, [this, at]() { removeItem(at); });
        });
    }
    v->addStretch(1);
    QWidget* old = m_scroll->takeWidget();
    m_scroll->setWidget(body);
    m_sideBody = body;
    if (old) old->deleteLater();
}

// ---------------------------------------------------------------- casca

void Panel::toast(const QString& text)
{
    if (m_mode == Mode::Mini) return;
    m_toast->setText(text);
    m_toast->adjustSize();
    m_toast->move(m_cover + (m_map->width() - m_cover - m_toast->width()) / 2, height() - m_toast->height() - (m_mode == Mode::Desk ? 64 : 22));   // na Mesa, acima dos botões de baixo
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start(2200);
}

void Panel::save()
{
    syncLabels();
    if (!isOpen()) return;
    if (m_doc.save(m_path)) m_stamp = QFileInfo(m_path).lastModified();
}

void Panel::syncLabels()
{
    for (auto& set : m_ownLabels) set.clear();
    for (const Item& it : m_doc.items) {
        if (!live(it)) continue;
        int i = -1;
        if (it.kind == QLatin1String("country")) { if ((i = countryIndex(it.country)) >= 0) m_ownLabels[0].insert(i); }
        else if (it.kind == QLatin1String("state")) { if ((i = stateIndex(it.country, it.state)) >= 0) m_ownLabels[1].insert(i); }
        else if (it.kind == QLatin1String("city")) { if ((i = cityIndex(it.city, it.cc, it.at)) >= 0) m_ownLabels[2].insert(i); }
    }
    m_map->refreshScene();
}

void Panel::scheduleViewSave()
{
    if (isOpen() && m_mode == Mode::Full) m_viewTimer->start();
}

void Panel::syncTools()
{
    const QColor muted = Theme::toColor(Theme::textMuted()), acc = Theme::toColor(Theme::accentDefault());
    for (QToolButton* b : m_toolBtns) {
        const bool on = b->property("tool").toString() == m_tool;
        b->setChecked(on);
        b->setIcon(carto::icon(b->property("ico").toString(), on ? acc : muted, acc, 15));
    }
    bool globe = true;
    m_map->viewState(&globe, nullptr, nullptr, nullptr);
    m_globeBtn->setChecked(globe);
    m_globeBtn->setIcon(carto::icon(QStringLiteral("globe"), globe ? acc : muted, acc, 15));
}

void Panel::applyTheme()
{
    const QString acc = Theme::accentDefault();
    QColor accC(acc);
    QColor tint = accC; tint.setAlphaF(.16f);
    const QString tintCss = QStringLiteral("rgba(%1,%2,%3,%4)").arg(tint.red()).arg(tint.green()).arg(tint.blue()).arg(tint.alphaF());
    setStyleSheet(QStringLiteral(
        "QFrame[cartoFloat=\"true\"] { background: %1; border: 1px solid %2; border-radius: 10px; }"
        "QToolButton#realTool { background: transparent; border: none; border-radius: 7px; color: %3; font-size: 12px; padding: 6px 10px; }"
        "QToolButton#realTool:hover { background: %4; color: %5; }"
        "QToolButton#realTool:checked { background: %6; color: %7; }"
        "QFrame#realSep { background: %2; }"
        "QLabel#realTip { color: rgba(236,233,225,.9); font-size: 12px; background: rgba(10,12,16,.62); border-radius: 7px; padding: 3px 9px; }"
        "QLabel#realToast { background: rgba(20,20,22,.92); color: #f2efe8; border-radius: 8px; padding: 8px 14px; font-size: 12px; }"
        "QToolButton#realBack, QToolButton#realMapName { background: %1; border: 1px solid %2; border-radius: 8px; color: %5; font-size: 12px; padding: 6px 12px; }"
        "QToolButton#realBack:hover, QToolButton#realMapName:hover { border-color: %7; color: %7; }"
        "QFrame#realSide { background: %1; border: none; border-left: 1px solid %2; }"
        "QWidget#realSideBody { background: %1; }"
        "QScrollArea { background: transparent; border: none; }"
        "QLabel#realPeekTitle { color: %5; font-family: 'Alegreya', Georgia, serif; font-size: 18px; font-weight: 700; background: transparent; }"
        "QLabel#realTitle { color: %5; font-family: 'Alegreya', Georgia, serif; font-size: 26px; font-weight: 700; background: transparent; }"
        "QLabel#realText { color: %5; font-size: 13px; background: transparent; }"
        "QLabel#realFactL { color: %3; font-size: 12px; background: transparent; }"
        "QLabel#realFactV { color: %5; font-size: 13px; background: transparent; }"
        "QLabel#cartoCaption { color: %7; font-size: 10px; font-weight: 600; letter-spacing: 1px; background: transparent; }"
        "QLabel#cartoNote { color: %3; font-size: 11px; background: transparent; }"
        "QLabel#cartoNote a { color: %7; }"
        "QLineEdit#cartoField { background: %8; border: 1px solid %2; border-radius: 8px; color: %5; padding: 6px 9px; font-size: 13px; }"
        "QPushButton#cartoGo { background: %7; color: %9; border: none; border-radius: 9px; padding: 9px 0; font-size: 13px; font-weight: 700; }"
        "QPushButton#cartoSize { background: %8; border: 1px solid %2; border-radius: 8px; color: %5; font-size: 12px; padding: 8px 12px; }"
        "QPushButton#cartoSize:hover { border-color: %7; color: %7; }")
        .arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textMuted(), Theme::hoverOverlay(), Theme::textPrimary(),
             tintCss, acc, Theme::appBackground(), Theme::readableTextOn(QColor(acc)).name()));
    syncTools();
    QTimer::singleShot(0, this, &Panel::layoutOverlays);
}

void Panel::layoutOverlays()
{
    const bool full = m_mode == Mode::Full, tools = m_mode != Mode::Mini;
    const int sw = full ? std::min(kSideW, std::max(260, width() / 3)) : 0;
    m_map->setGeometry(0, 0, width() - sw, height());
    m_side->setVisible(full);
    if (full) m_side->setGeometry(width() - sw, 0, sw, height());
    const int x0 = m_cover + 14;
    m_tools->setVisible(tools);
    m_tip->setVisible(tools);
    if (tools) {
        // na Mesa do cartógrafo o mapa é mais estreito: sem espaço pros nomes, a barra fica só com os ícones
        const int room = m_map->width() - x0 - 14;
        const auto style = [this](Qt::ToolButtonStyle st) {
            for (QToolButton* b : m_toolBtns) b->setToolButtonStyle(st);
            m_globeBtn->setToolButtonStyle(st);
        };
        style(Qt::ToolButtonTextBesideIcon);
        m_tools->adjustSize();
        if (m_tools->width() > room) { style(Qt::ToolButtonIconOnly); m_tools->adjustSize(); }
        // a dica numa linha só quando cabe; senão, quebra na largura do mapa
        m_tip->setMinimumSize(0, 0);
        m_tip->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
        m_tip->setWordWrap(false);
        m_tip->adjustSize();
        if (m_tip->width() > room) {
            const int tw = std::max(200, room);
            m_tip->setWordWrap(true);
            m_tip->setFixedWidth(tw);
            m_tip->setFixedHeight(m_tip->heightForWidth(tw));
        }
        m_tools->adjustSize();
        m_tools->move(x0, 14);
        m_tools->raise();
        m_tip->move(x0, m_tools->y() + m_tools->height() + 8);
        m_tip->raise();
    }
    m_menuBtn->adjustSize();
    m_menuBtn->setVisible(full && bool(fillMapMenu));
    m_menuBtn->move(m_map->width() - m_menuBtn->width() - 14, 14);
    m_menuBtn->raise();
    m_back->setVisible(full && !m_backText.isEmpty());
    if (m_back->isVisible()) {
        m_back->adjustSize();
        m_back->move(14, height() - m_back->height() - 14);
        m_back->raise();
    }
    if (m_peekCard) {
        m_peekCard->adjustSize();
        m_peekCard->move(x0, (m_tip->isVisible() ? m_tip->geometry().bottom() : 14) + 10);
        m_peekCard->raise();
    }
    if (m_ren) m_ren->raise();
}

// Na Mesa (sem o dossiê do lado): a feição real clicada aparece num cartão embaixo das ferramentas
void Panel::syncPeekCard()
{
    const bool want = m_mode == Mode::Desk && m_hasPeek && m_peek.item < 0 && m_doc.indexOfPlace(m_sel) < 0;
    if (m_peekCard) { m_peekCard->hide(); m_peekCard->deleteLater(); m_peekCard = nullptr; }
    if (!want) return;
    const GeoData& geo = GeoData::instance();
    m_peekCard = new QFrame(this);
    m_peekCard->setProperty("cartoFloat", true);
    auto* v = new QVBoxLayout(m_peekCard);
    v->setContentsMargins(14, 12, 14, 12);
    v->setSpacing(4);
    auto* t = new QLabel(hitName(m_peek), m_peekCard);
    t->setObjectName(QStringLiteral("realPeekTitle"));
    v->addWidget(t);
    QString k;
    if (m_peek.place >= 0) k = tr("Cidade real · %1").arg(geo.places()[m_peek.place].state);
    else if (m_peek.state >= 0) k = tr("Estado real · %1").arg(countryDisplay(geo.states()[m_peek.state].country));
    else k = tr("País real");
    auto* kl = new QLabel(k + QStringLiteral(" · ") + tr("Ainda não faz parte do mundo."), m_peekCard);
    kl->setObjectName(QStringLiteral("cartoNote"));
    v->addWidget(kl);
    v->addSpacing(6);
    auto* go = new QPushButton(tr("Trazer pro mundo"), m_peekCard);
    go->setObjectName(QStringLiteral("cartoGo"));
    go->setCursor(Qt::PointingHandCursor);
    connect(go, &QPushButton::clicked, this, [this]() {
        bool existed = false;
        const int at = bring(m_peek, &existed);
        if (at < 0) return;
        m_hasPeek = false;
        QTimer::singleShot(0, this, [this, place = m_doc.items[at].place, name = nameOf(m_doc.items[at])]() {
            selectPlace(place, false);
            toast(tr("%1 entrou no mundo.").arg(name));
        });
    });
    v->addWidget(go);
    m_peekCard->show();
    layoutOverlays();
}

void Panel::resizeEvent(QResizeEvent*)
{
    layoutOverlays();
}

void Panel::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        if (m_ren) { closeRename(false); return; }
        if (!m_draft.isEmpty()) { m_draft.clear(); m_map->update(); return; }
        if (m_tool != QLatin1String("explore")) { setTool(QStringLiteral("explore")); return; }
    }
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && m_draft.size() >= 3) {
        closeDraft(m_map->mapFromGlobal(QCursor::pos()));
        return;
    }
    QWidget::keyPressEvent(e);
}

bool Panel::eventFilter(QObject* o, QEvent* e)
{
    if (m_renEdit && o == m_renEdit) {
        if (e->type() == QEvent::KeyPress) {
            auto* k = static_cast<QKeyEvent*>(e);
            if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) { QTimer::singleShot(0, this, [this]() { closeRename(true); }); return true; }
            if (k->key() == Qt::Key_Escape) { QTimer::singleShot(0, this, [this]() { closeRename(false); }); return true; }
        } else if (e->type() == QEvent::FocusOut) {
            QTimer::singleShot(0, this, [this]() { if (m_ren && !m_ren->isAncestorOf(QApplication::focusWidget())) closeRename(true); });
        }
    }
    if (o == m_map && e->type() == QEvent::KeyPress) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Escape || ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && !m_draft.isEmpty())) {
            keyPressEvent(k);
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}

} // namespace real
