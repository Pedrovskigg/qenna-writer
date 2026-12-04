#include "CriadorGalaxy.h"

#include "TerritorioStore.h"
#include "WorldStore.h"
#include "carto/CartoStore.h"
#include "galaxy/GalaxyHab.h"
#include "galaxy/GalaxyPanel.h"
#include "galaxy/GalaxyStructures.h"

#include <QApplication>
#include <QCollator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QPointer>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QThreadPool>
#include <QTimer>

#include <algorithm>

using namespace galaxy;

namespace {
inline QString coreT(const char* s) { return QCoreApplication::translate("galaxy::Core", s); }
inline QString catT(const char* s) { return QCoreApplication::translate("galaxy::Catalog", s); }
inline uint32_t randSeed() { return QRandomGenerator::global()->generate(); }
inline int uidOf(const Body& b) { return b.uid ? b.uid : b.idx; }
const QStringList COLORS = { QStringLiteral("#7fb2e6"), QStringLiteral("#5fc7c0"), QStringLiteral("#79c98a"), QStringLiteral("#c4cf6d"), QStringLiteral("#e0b35e"), QStringLiteral("#e08a5e"), QStringLiteral("#d96f6f"), QStringLiteral("#c77fc4"), QStringLiteral("#9587de"), QStringLiteral("#a8b4c6"), QStringLiteral("#d8cdb8") };
// Cada tipo na distância em que faz sentido, a partir da zona habitável da estrela (a mesma conta da Criação Livre).
double orbitK(Type t)
{
    switch (t) {
    case Type::Lava: return 0.25; case Type::Quente: return 0.15; case Type::Toxico: return 0.6; case Type::Deserto: return 0.85; case Type::Arido: return 1.3;
    case Type::Gelado: return 2.2; case Type::Anao: return 4; case Type::Gigante: return 5; case Type::GeloG: return 12; case Type::Subnetuno: return 3; case Type::Forja: return 0.7;
    default: return 1;
    }
}
double orbitA(const System& s, Type t, int slot)
{
    const double mid = s.hasHz ? (s.hz[0] + s.hz[1]) / 2 : std::max(0.3, std::sqrt(std::max(s.L, 1e-4)));
    double a = mid * orbitK(t) * (1 + 0.12 * std::max(0, slot));
    for (int i = 0; i < 40; i++) {
        bool taken = false;
        for (const auto& b : s.bodies) if (b->body == BodyKind::Planeta && std::fabs(b->a - a) < a * 0.06) taken = true;
        if (!taken) break;
        a *= 1.12;
    }
    return a;
}
QString link(const QString& key, const QString& text) { return QStringLiteral("<a href=\"astro:%1\">%2</a>").arg(key, text.toHtmlEscaped()); }
} // namespace

GalaxyWorld::GalaxyWorld(QObject* parent) : QObject(parent)
{
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(700);
    connect(m_saveTimer, &QTimer::timeout, this, &GalaxyWorld::saveNow);
}
GalaxyWorld::~GalaxyWorld() { flush(); }

void GalaxyWorld::setProject(const QString& root, TerritorioStore* places, WorldStore* world)
{
    const bool same = root == m_root;
    if (!same) flush();
    for (const auto& c : m_conns) disconnect(c);
    m_conns.clear();
    m_places = places;
    m_world = world;
    if (places) m_conns << connect(places, &TerritorioStore::promoted, this, &GalaxyWorld::onPromoted);
    if (world) m_conns << connect(world, &WorldStore::changed, this, [this]() {
        // um campo escrito na ficha de um lugar provisório: ele passa a existir de verdade
        if (m_provisional.isEmpty() || !m_places) return;
        const QStringList owners = m_world->owners();
        for (const QString& id : m_provisional.keys())
            if (owners.contains(WorldStore::ownerKey(WorldStore::Kind::Place, id))) m_places->promote(id);
    });
    if (!same) {
        m_root = root;
        m_file.clear();
        m_doc.reset();
        m_rest = QJsonObject();
        m_provisional.clear();
        dropKeys();
        dropUndo();
        m_stamp = QDateTime();
        m_size = -1;
        m_loadToken++;
        m_loading = false;
        emit loadedChanged();
    }
    refresh();
}

void GalaxyWorld::refresh()
{
    QString file;
    if (!m_root.isEmpty()) {
        carto::Store st;
        st.setProjectRoot(m_root);
        st.loadManifest();
        const int i = st.indexOf(st.activeId());
        if (i >= 0 && st.maps()[i].kind == QLatin1String("galaxy")) file = st.absolutePath(st.maps()[i].id);
        if (!file.isEmpty() && !QFileInfo::exists(file)) file.clear();
    }
    if (file != m_file) {
        flush();
        m_file = file;
        m_doc.reset();
        dropUndo();
        dropKeys();
        m_loadToken++;
        m_loading = false;
        m_stamp = QDateTime();
        emit loadedChanged();
        if (!file.isEmpty()) load();
        return;
    }
    if (m_file.isEmpty() || m_loading) return;
    const QFileInfo fi(m_file);
    if (fi.lastModified() != m_stamp || fi.size() != m_size) load();
}
// Refazer a galáxia da receita leva uma fração de segundo: sai em segundo plano, e a de antes fica valendo até lá.
void GalaxyWorld::load()
{
    const QFileInfo fi(m_file);
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly)) return;
    m_stamp = fi.lastModified();
    m_size = fi.size();
    const QByteArray raw = f.readAll();
    m_saveTimer->stop();   // o disco manda: quem gravou por último foi o Mapa
    const int token = ++m_loadToken;
    m_loading = true;
    QPointer<GalaxyWorld> self(this);
    QThreadPool::globalInstance()->start([self, raw, token]() {
        const QJsonObject o = QJsonDocument::fromJson(raw).object();
        auto d = std::make_shared<std::unique_ptr<Doc>>(std::make_unique<Doc>());
        const bool ok = (*d)->fromJson(o);
        QMetaObject::invokeMethod(qApp, [self, d, ok, o, token]() {
            if (!self || token != self->m_loadToken) return;
            self->m_loading = false;
            if (!ok) return;
            self->take(std::move(*d), o);
            if (self) self->refresh();   // gravaram de novo enquanto lia
        }, Qt::QueuedConnection);
    });
}
void GalaxyWorld::take(std::unique_ptr<Doc> d, const QJsonObject& o)
{
    const uint32_t rev = m_doc ? m_doc->rev : 0;
    m_doc = std::move(d);
    m_doc->rev += rev + 1;   // os guardados de desenho precisam ver que mudou
    m_rest = QJsonObject();
    if (o.contains(QStringLiteral("ui"))) m_rest[QStringLiteral("ui")] = o[QStringLiteral("ui")];
    dropUndo();
    dropKeys();
    emit loadedChanged();
}
void GalaxyWorld::settle()
{
    if (!m_loading || !m_doc) return;
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QFileInfo fi(m_file);
    m_stamp = fi.lastModified();
    m_size = fi.size();
    m_loadToken++;
    m_loading = false;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    auto d = std::make_unique<Doc>();
    if (d->fromJson(o)) take(std::move(d), o);
}
void GalaxyWorld::flush() { if (m_saveTimer->isActive()) saveNow(); }
void GalaxyWorld::saveNow()
{
    m_saveTimer->stop();
    if (!m_doc || m_file.isEmpty()) return;
    const QFileInfo fi(m_file);
    if (!fi.exists()) return;   // o mapa foi apagado no Mapa: não ressuscita
    if (fi.lastModified() != m_stamp || fi.size() != m_size) {   // o Mapa gravou no meio: o disco manda
        qWarning("Criador: a galáxia mudou no disco antes de gravar; lendo de novo");
        load();
        return;
    }
    QJsonObject o = m_doc->toJson();
    for (auto it = m_rest.constBegin(); it != m_rest.constEnd(); ++it) o[it.key()] = it.value();
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    if (!f.commit()) return;
    const QFileInfo now(m_file);
    m_stamp = now.lastModified();
    m_size = now.size();
}
void GalaxyWorld::touch()
{
    if (!m_doc) return;
    m_doc->rev++;
    dropKeys();
    m_saveTimer->start();
    emit changed();
}

// ---------------------------------------------------------------- o que é cada chave

GalaxyWorld::Kind GalaxyWorld::kindOf(const QString& k) const
{
    if (k.isEmpty()) return Kind::None;
    if (k == QLatin1String("GAL")) return Kind::Galaxy;
    switch (k[0].unicode()) {
    case 'R': return Kind::Region;
    case 'S': return Kind::System;
    case 'P': return Kind::Planet;
    case 'M': return Kind::Moon;
    case 'G': return Kind::Place;
    case 'B': return Kind::Build;
    default: return Kind::None;
    }
}
bool GalaxyWorld::exists(const QString& k) const
{
    if (!m_doc || kindOf(k) == Kind::None) return false;
    const Ref o = m_doc->resolve(k);
    if (!o) return false;
    if (o.kind == RefKind::System) return !o.sys->isCore && !m_doc->isSolo(*o.sys);
    return true;
}
bool GalaxyWorld::isGhost(const QString& k) const { return m_doc && m_doc->ghosts.contains(k); }
QString GalaxyWorld::label(const QString& k) const
{
    if (!m_doc) return QString();
    if (k == openSpace()) return tr("Espaço aberto");
    const QString n = m_doc->labelOf(k);
    return n.isEmpty() ? tr("Sem nome") : n;
}
QString GalaxyWorld::kindName(const QString& k) const
{
    switch (kindOf(k)) {
    case Kind::Galaxy: return tr("Galáxia"); case Kind::Region: return tr("Território"); case Kind::System: return tr("Sistema"); case Kind::Planet: return tr("Planeta");
    case Kind::Moon: return tr("Lua"); case Kind::Place: return tr("Lugar"); case Kind::Build: return tr("Construção"); default: return QString();
    }
}
QString GalaxyWorld::subtitle(const QString& k) const
{
    if (!m_doc) return QString();
    QStringList s;
    const Ref o = m_doc->resolve(k);
    switch (o.kind) {
    case RefKind::System: s << starName(k); break;
    case RefKind::Planet: case RefKind::Moon: {
        const Body* b = o.kind == RefKind::Moon ? o.moon : o.body;
        s << coreT(typeLabel(b->type));
        break;
    }
    case RefKind::Group: if (!o.group->form.isEmpty()) s << o.group->form; break;
    case RefKind::Build: if (const StructDef* d = structOf(o.build->type)) s << catT(d->name); break;
    default: break;
    }
    if (m_doc->capitals.contains(k)) s << (s.isEmpty() ? tr("Capital") : tr("capital"));
    return s.join(QStringLiteral(", "));
}
QString GalaxyWorld::starName(const QString& k) const
{
    const System* s = systemOf(k);
    if (!s || s->stars.empty()) return QString();
    return s->stars.size() > 1 ? coreT(starKindLabel(StarKind::Binaria)) : coreT(starKindLabel(s->stars[0].kind, s->stars[0].pulsar));
}
// a cor da luz de perto
static QColor starTint(const System& s)
{
    // as três do Lab, com a cor do Lab; o resto vem do mapa
    switch (s.stars[0].kind) {
    case StarKind::G: return QColor(255, 207, 90);
    case StarKind::K: return QColor(255, 154, 69);
    case StarKind::M: return QColor(240, 96, 63);
    default: break;
    }
    const auto c = sysColor(s);
    // a cor do mapa é puxada pro branco; a luz de perto pede mais cor
    QColor q(c[0], c[1], c[2]);
    float h, sat, v;
    q.getHsvF(&h, &sat, &v);
    return QColor::fromHsvF(std::max(0.f, h), std::min(1.f, sat * 1.9f), v);
}
QColor GalaxyWorld::starColor(const QString& k) const
{
    const System* s = systemOf(k);
    return !s || s->stars.empty() ? QColor(255, 207, 90) : starTint(*s);
}
QString GalaxyWorld::parentOf(const QString& k) const
{
    if (!m_doc) return QString();
    const QString p = m_doc->parentOf(k);
    return p == QLatin1String("GAL") ? QString() : p;
}
QStringList GalaxyWorld::pathOf(const QString& k) const
{
    QStringList out;
    QString c = k;
    for (int guard = 0; !c.isEmpty() && c != QLatin1String("GAL") && guard < 30; guard++) { out.prepend(c); c = parentOf(c); }
    out.prepend(QStringLiteral("GAL"));
    return out;
}
QString GalaxyWorld::ancestor(const QString& k, Kind t, bool self) const
{
    for (QString c = self ? k : parentOf(k); !c.isEmpty(); c = parentOf(c)) if (kindOf(c) == t) return c;
    return QString();
}
QString GalaxyWorld::worldOf(const QString& k) const
{
    const QString p = ancestor(k, Kind::Planet);
    return p.isEmpty() ? ancestor(k, Kind::Moon) : p;
}
QStringList GalaxyWorld::regions() const
{
    QStringList out;
    if (m_doc) for (const auto& r : m_doc->regions) out << r->key;
    return out;
}
QStringList GalaxyWorld::systems() const
{
    QStringList out;
    if (!m_doc) return out;
    for (const auto& s : m_doc->gal->systems) if (!s->isCore && !s->gone && !m_doc->isSolo(*s)) out << keyS(*s);
    return out;
}
// O que o autor tocou (nome, documento, lugar) vem primeiro; depois, por nome.
static void sortKeys(Doc& d, QStringList& keys)
{
    QCollator col;
    col.setNumericMode(true);
    QHash<QString, QPair<bool, QString>> m;
    for (const QString& k : keys) m.insert(k, { !d.touched(k), d.labelOf(k) });
    std::stable_sort(keys.begin(), keys.end(), [&](const QString& a, const QString& b) {
        const auto &x = m[a], &y = m[b];
        return x.first != y.first ? x.first < y.first : col.compare(x.second, y.second) < 0;
    });
}
QStringList GalaxyWorld::loose() const
{
    QStringList out;
    if (!m_doc) return out;
    for (const auto& s : m_doc->gal->systems) if (!s->isCore && !s->gone && !m_doc->isSolo(*s) && !m_doc->regionOfSys(*s)) out << keyS(*s);
    sortKeys(*m_doc, out);
    for (int id : m_doc->solo) {
        if (id < 0 || id >= int(m_doc->gal->systems.size())) continue;
        const System& s = *m_doc->gal->systems[size_t(id)];
        if (!m_doc->regionOfSys(s)) for (Body* p : planetsOf(s)) out << keyP(s, *p);
    }
    for (const auto& b : m_doc->builds) if (b->sys < 0) out << b->key;
    return out;
}
QStringList GalaxyWorld::looseMine() const
{
    if (!m_doc || m_doc->opts.free) return loose();
    std::vector<System*> list;
    for (const auto& y : m_doc->gal->systems) if (!m_doc->regionOfSys(*y)) list.push_back(y.get());
    QStringList out = storyWorlds(list);
    for (const auto& b : m_doc->builds) if (b->sys < 0) out << b->key;
    return out;
}
// ---- Navegador: a história

const QSet<QString>& GalaxyWorld::story() const
{
    if (!m_storyOk && m_doc) { m_story = m_doc->story(); m_storyOk = true; }
    return m_story;
}
bool GalaxyWorld::isMine(const QString& k) const
{
    if (!nav()) return true;
    const Kind t = kindOf(k);
    return t != Kind::Planet && t != Kind::Moon && t != Kind::System ? true : story().contains(k);
}
QStringList GalaxyWorld::storyOf(const QString& sys) const
{
    QStringList out;
    const System* s = systemOf(sys);
    if (!s) return out;
    QStringList moons;
    for (Body* p : planetsOf(*s)) {
        const QString pk = keyP(*s, *p);
        if (isMine(pk)) { out << pk; continue; }
        for (const auto& m : p->moons) { const QString mk = keyM(*s, *p, *m); if (isMine(mk)) moons << mk; }
    }
    return out + moons;
}
// O sistema só vira galho com mais de um mundo da história nele, ou com alguma coisa dele mesmo.
QStringList GalaxyWorld::storyWorlds(const std::vector<System*>& list) const
{
    QSet<int> ids;
    for (const QString& k : story()) { bool ok = false; const int id = k.mid(1).section(QLatin1Char('.'), 0, 0).toInt(&ok); if (ok) ids.insert(id); }
    QStringList out;
    for (System* s : list) {
        if (s->isCore || !ids.contains(s->id) || (s->gone && !m_doc->isSolo(*s))) continue;
        const QString k = keyS(*s);
        const QStringList worlds = storyOf(k);
        if (!m_doc->isSolo(*s) && (worlds.size() > 1 || story().contains(k))) out << k;
        else out << worlds;
    }
    QCollator col;
    col.setNumericMode(true);
    QHash<QString, QString> n;
    for (const QString& k : out) n.insert(k, m_doc->labelOf(k));
    std::stable_sort(out.begin(), out.end(), [&](const QString& a, const QString& b) { return col.compare(n[a], n[b]) < 0; });
    return out;
}
QStringList GalaxyWorld::storyKids(const QString& k) const
{
    if (!nav()) return children(k);
    if (k == openSpace()) return looseMine();
    const Kind t = kindOf(k);
    const QStringList all = children(k);
    QStringList out;
    if (t == Kind::Region) {
        const Ref o = m_doc->resolve(k);
        std::vector<System*> list;
        if (o.region) for (int id : o.region->systems) if (id >= 0 && id < int(m_doc->gal->systems.size())) list.push_back(m_doc->gal->systems[size_t(id)].get());
        out = storyWorlds(list);
        for (const QString& c : all) if (kindOf(c) == Kind::Place) out << c;
        return out;
    }
    if (t == Kind::System) {
        out = storyOf(k);
        for (const QString& c : all) if (!isWorld(c)) out << c;
        return out;
    }
    for (const QString& c : all) if (isMine(c)) out << c;
    return out;
}
QString GalaxyWorld::flatSys(const QString& world) const
{
    if (!nav() || !isWorld(world) || !isMine(world)) return QString();
    const QString s = sysOf(world);
    if (s.isEmpty() || story().contains(s)) return QString();
    const QStringList w = storyOf(s);
    return w.size() == 1 && w[0] == world ? s : QString();
}
int GalaxyWorld::mapOnly(const QString& sys) const
{
    int n = 0;
    const System* s = systemOf(sys);
    if (s && nav()) for (Body* p : planetsOf(*s)) if (!isMine(keyP(*s, *p))) n++;
    return n;
}
int GalaxyWorld::sysCount(const QString& region) const
{
    const Ref o = m_doc ? m_doc->resolve(region) : Ref();
    int n = 0;
    if (o.region) for (int id : o.region->systems) {
        if (id < 0 || id >= int(m_doc->gal->systems.size())) continue;
        const System& s = *m_doc->gal->systems[size_t(id)];
        if (!s.isCore && !s.gone && !planetsOf(s).empty()) n++;
    }
    return n;
}
void GalaxyWorld::mirror(const Doc& live)
{
    if (!m_doc || !live.gal || live.gal->seed != m_doc->gal->seed) return;
    m_doc->proclaimed = live.proclaimed;
    m_doc->retired = live.retired;
    m_doc->userNames = live.userNames;
    m_doc->regions.clear();
    for (const auto& r : live.regions) m_doc->regions.push_back(std::make_unique<Region>(*r));
    m_doc->rev++;
    dropKeys();
    emit changed();
}
void GalaxyWorld::proclaim(const QString& key)
{
    settle();
    if (!nav() || !isWorld(key) || !exists(key)) return;
    const bool had = m_doc->proclaimed.contains(key), out = m_doc->retired.contains(key);
    m_doc->proclaimed.insert(key);
    m_doc->retired.remove(key);
    pushUndo(tr("%1 entrou na história.").arg(label(key)), [this, key, had, out] {
        if (!had) m_doc->proclaimed.remove(key);
        if (out) m_doc->retired.insert(key);
    });
    touch();
}
void GalaxyWorld::retire(const QString& key)
{
    settle();
    if (!nav() || !isMine(key) || !isWorld(key)) return;
    const bool had = m_doc->proclaimed.remove(key);
    m_doc->retired.insert(key);
    const QString what = tr("%1 saiu da história e continua no mapa. O que você escreveu fica guardado.").arg(label(key));
    const int id = pushUndo(what, [this, key, had] { m_doc->retired.remove(key); if (had) m_doc->proclaimed.insert(key); });
    touch();
    emit edited(what, id);
}
QStringList GalaxyWorld::children(const QString& k) const
{
    QStringList out;
    if (!m_doc) return out;
    if (k == openSpace()) return loose();
    const auto placesOf = [&](const QString& parent) { for (const auto& g : m_doc->groups) if (g->parent == parent && g->kind != QLatin1String("Social")) out << g->key; };
    const Ref o = m_doc->resolve(k);
    switch (o.kind) {
    case RefKind::Galaxy: out = regions(); placesOf(k); break;
    case RefKind::Region: {
        QList<int> ids = o.region->systems.values();
        std::sort(ids.begin(), ids.end());
        QStringList sys, worlds;
        for (int id : ids) {
            if (id < 0 || id >= int(m_doc->gal->systems.size())) continue;
            const System& s = *m_doc->gal->systems[size_t(id)];
            if (m_doc->isSolo(s)) for (Body* p : planetsOf(s)) worlds << keyP(s, *p);
            else if (!s.gone && !s.isCore) sys << keyS(s);
        }
        sortKeys(*m_doc, sys);
        out = sys + worlds;
        placesOf(k);
        break;
    }
    case RefKind::System:
        for (Body* p : planetsOf(*o.sys)) out << keyP(*o.sys, *p);
        for (const auto& b : m_doc->builds) if (b->sys == o.sys->id && b->host < 0) out << b->key;
        placesOf(k);
        break;
    case RefKind::Planet:
        for (const auto& m : o.body->moons) out << keyM(*o.sys, *o.body, *m);
        placesOf(k);
        for (const auto& b : m_doc->builds) if (b->sys == o.sys->id && b->host == uidOf(*o.body)) out << b->key;
        break;
    default: placesOf(k); break;
    }
    return out;
}
QStringList GalaxyWorld::search(const QString& text, int limit) const
{
    QStringList out;
    if (!m_doc) return out;
    const QString q = text.trimmed();
    const std::function<void(const QString&)> walk = [&](const QString& k) {
        if (out.size() >= limit) return;
        if (label(k).contains(q, Qt::CaseInsensitive)) out << k;
        for (const QString& c : storyKids(k)) walk(c);
    };
    for (const QString& k : regions()) walk(k);
    for (const QString& k : nav() ? looseMine() : loose()) walk(k);
    return out;
}
Body* GalaxyWorld::bodyOf(const QString& k) const
{
    if (!m_doc) return nullptr;
    const Ref o = m_doc->resolve(k);
    return o.kind == RefKind::Moon ? o.moon : o.kind == RefKind::Planet ? o.body : nullptr;
}
System* GalaxyWorld::systemOf(const QString& k) const
{
    if (!m_doc || k.isEmpty()) return nullptr;
    const Ref o = m_doc->resolve(k);
    if (o.sys) return o.sys;
    const QString up = parentOf(k);
    return up.isEmpty() ? nullptr : systemOf(up);
}
Build* GalaxyWorld::buildOf(const QString& k) const
{
    if (!m_doc) return nullptr;
    const Ref o = m_doc->resolve(k);
    return o.kind == RefKind::Build ? o.build : nullptr;
}
bool GalaxyWorld::position(const QString& k, double& x, double& y) const
{
    x = y = 0;
    if (!m_doc) return false;
    switch (kindOf(k)) {
    case Kind::Galaxy: return true;
    case Kind::Region: {
        const Ref o = m_doc->resolve(k);
        if (!o.region) return false;
        double w = 0;
        for (const auto& s : o.region->stamps) if (s[2] > 0) { x += s[0] * s[2]; y += s[1] * s[2]; w += s[2]; }
        if (w <= 0) for (int id : o.region->systems) if (id >= 0 && id < int(m_doc->gal->systems.size())) { const System& s = *m_doc->gal->systems[size_t(id)]; x += s.x; y += s.y; w++; }
        if (w <= 0) { x = y = 0; return false; }
        x /= w; y /= w;
        return true;
    }
    default: break;
    }
    if (const Build* b = buildOf(k); b && b->sys < 0) { x = b->deepX; y = b->deepY; return true; }
    if (const System* s = systemOf(k)) { x = s->x; y = s->y; return true; }
    const QString up = parentOf(k);
    return !up.isEmpty() && position(up, x, y);
}
QString GalaxyWorld::sentenceHtml(const QString& k) const
{
    if (!m_doc) return QString();
    if (k == QLatin1String("GAL")) {
        int worlds = 0;
        for (const auto& s : m_doc->gal->systems) if (!s->isCore && (!s->gone || m_doc->isSolo(*s))) worlds += int(planetsOf(*s).size());
        const auto n = [](int v, const QString& one, const QString& many) { return QStringLiteral("%1 %2").arg(v).arg(v == 1 ? one : many); };
        return tr("%1, %2 e %3.").arg(n(int(m_doc->regions.size()), tr("território"), tr("territórios")), n(int(systems().size()), tr("sistema"), tr("sistemas")), n(worlds, tr("mundo"), tr("mundos")));
    }
    const QString up = parentOf(k), reg = regionOf(k);
    if (kindOf(k) == Kind::Region) {
        for (const QString& c : m_doc->capitals) if (isWorld(c) && regionOf(c) == k) return tr("Capital em %1.").arg(link(c, label(c)));
        return QString();
    }
    if (up.isEmpty()) return tr("Espaço aberto, fora de qualquer território.");
    const Kind t = kindOf(k);
    QString s = t == Kind::Place ? tr("Fica em %1") : t == Kind::Build || t == Kind::Moon ? tr("Orbita %1") : tr("Em %1");
    s = s.arg(link(up, label(up)));
    if (!reg.isEmpty() && reg != up) s += QStringLiteral(", ") + link(reg, label(reg));
    return s + QLatin1Char('.');
}

// Os mesmos números e as mesmas palavras da ficha do Mapa (Caderno).
QList<QPair<QString, QString>> GalaxyWorld::tech(const QString& k) const
{
    QList<QPair<QString, QString>> r;
    if (!m_doc) return r;
    const auto T = [](const char* s) { return QCoreApplication::translate("galaxy::Caderno", s); };
    const auto add = [&](const QString& a, const QString& b) { if (!b.isEmpty()) r.append({ a, b }); };
    const Ref o = m_doc->resolve(k);
    if (o.kind == RefKind::Planet || o.kind == RefKind::Moon) {
        const bool moon = o.kind == RefKind::Moon;
        const Body& b = moon ? *o.moon : *o.body;
        add(tr("Tipo"), coreT(typeLabel(b.type)));
        const HabInfo h = habInfo(b, o.sys, moon ? o.body : nullptr);
        if (h.cls > 0) add(tr("Classe"), habLabel(h.cls));
        if (moon) {
            add(T("Raio"), QStringLiteral("%1 km").arg(nf(b.radiusKm, 0)));
            add(T("Gravidade"), QStringLiteral("%1 g").arg(nf(b.gravity, b.gravity < 0.1 ? 3 : 2)));
            if (b.temp != 0) add(T("Temperatura média"), celsius(b.temp));
            if (!b.atm.empty() || b.air > 0) add(T("Atmosfera"), atmText(b));
            add(T("Distância do planeta"), QStringLiteral("%1 km").arg(nf(std::round(b.dist / 100) * 100)));
            add(T("Uma volta"), periodText(b.P));
            add(T("Rotação"), T("Travada: mostra sempre a mesma face"));
        } else {
            add(T("Massa"), QStringLiteral("%1 M⊕").arg(sig(b.mass)));
            add(T("Raio"), QStringLiteral("%1 km (%2 R⊕)").arg(nf(std::round(b.radius * 6371 / 10) * 10), sig(b.radius)));
            if (b.people != 0) add(T("População"), fmtCount(b.people));
            add(T("Gravidade"), QStringLiteral("%1 g").arg(nf(b.gravity, 2)));
            add(T("Densidade"), QStringLiteral("%1 g/cm³").arg(nf(b.density, 1)));
            add(T("Temperatura média"), celsius(b.temp));
            add(T("Atmosfera"), atmText(b));
            if (b.look.vegKeyV != Veg::None) add(T("Vegetação"), coreT(vegLabel(b.look.vegKeyV)));
            add(T("Distância da estrela"), QStringLiteral("%1 UA").arg(sig(b.a)));
            add(T("Excentricidade"), nf(b.e, 3));
            add(T("Ano"), periodText(b.P));
            add(T("Dia"), b.locked ? T("Igual ao ano") : periodText(b.dayH / 24));
            add(T("Inclinação do eixo"), QStringLiteral("%1°").arg(nf(b.tilt, 0)));
        }
    } else if (o.kind == RefKind::System && !o.sys->stars.empty()) {
        const Star& st = o.sys->stars[0];
        add(T("Espectro"), QString::fromStdString(st.spec));
        if (st.temp != 0) add(T("Temperatura"), QStringLiteral("%1 K").arg(nf(std::round(st.temp))));
        add(T("Massa"), QStringLiteral("%1 M☉").arg(sig(st.mass)));
        if (o.sys->hasHz) add(T("Zona habitável"), T("%1 a %2 UA").arg(sig(o.sys->hz[0]), sig(o.sys->hz[1])));
    }
    return r;
}
QString GalaxyWorld::techSummary(const QString& k) const
{
    if (!m_doc) return QString();
    const Ref o = m_doc->resolve(k);
    if (o.kind == RefKind::System) return starName(k);
    const Body* b = bodyOf(k);
    if (!b) return QString();
    QStringList s { coreT(typeLabel(b->type)), QStringLiteral("%1 g").arg(nf(b->gravity, b->gravity < 0.1 ? 3 : 2)) };
    if (b->temp != 0) s << celsius(b->temp);
    return s.join(QStringLiteral(" · "));
}

// ---------------------------------------------------------------- a ponte com as fichas

QString GalaxyWorld::placeOf(const QString& key, bool provisional)
{
    if (!m_doc || !m_places || !exists(key)) return QString();
    const QString have = m_doc->placeIds.value(key);
    if (!have.isEmpty() && m_places->territorio(have)) return have;
    for (auto it = m_provisional.constBegin(); it != m_provisional.constEnd(); ++it)
        if (it.value() == key && m_places->territorio(it.key())) return it.key();
    // um Lugar com o mesmo nome é ele (como no Mapa), desde que o nome seja do autor e o Lugar não seja de outro astro
    const Kind t = kindOf(key);
    const QString name = label(key).trimmed();
    if (t == Kind::Galaxy || t == Kind::Region || t == Kind::Place || m_doc->userNames.contains(key))
        for (const auto& p : m_places->territorios()) {
            if (p.name.trimmed().compare(name, Qt::CaseInsensitive) != 0) continue;
            const QString owner = m_doc->placeIds.key(p.id);
            if (!owner.isEmpty() && owner != key && exists(owner)) continue;
            m_doc->placeIds.insert(key, p.id);
            dropKeys();
            m_saveTimer->start();
            return p.id;
        }
    if (!provisional) return QString();
    const QString id = m_places->addProvisional(name);
    m_provisional.insert(id, key);
    return id;
}
void GalaxyWorld::onPromoted(const QString& placeId)
{
    const QString key = m_provisional.take(placeId);
    if (key.isEmpty() || !m_doc) return;
    m_doc->placeIds.insert(key, placeId);
    dropKeys();
    m_saveTimer->start();
}
QString GalaxyWorld::keyOfPlace(const QString& placeId) const
{
    if (!m_doc || placeId.isEmpty()) return QString();
    const QString prov = m_provisional.value(placeId);
    if (!prov.isEmpty()) return exists(prov) ? prov : QString();
    const auto c = m_keyCache.constFind(placeId);
    if (c != m_keyCache.constEnd()) return c.value();
    QString found;
    for (auto it = m_doc->placeIds.constBegin(); it != m_doc->placeIds.constEnd() && found.isEmpty(); ++it)
        if (it.value() == placeId && exists(it.key())) found = it.key();
    const auto* t = found.isEmpty() && m_places ? m_places->territorio(placeId) : nullptr;
    if (t) {
        const QString name = t->name.trimmed();
        const auto same = [&](const QString& other) { return other.trimmed().compare(name, Qt::CaseInsensitive) == 0; };
        const auto freeKey = [&](const QString& k) { const QString o = m_doc->placeIds.value(k); return o.isEmpty() || !m_places->territorio(o); };
        for (const auto& r : m_doc->regions) if (found.isEmpty() && same(r->name) && freeKey(r->key)) found = r->key;
        for (const auto& g : m_doc->groups) if (found.isEmpty() && same(g->name) && freeKey(g->key)) found = g->key;
        if (found.isEmpty())
            for (auto it = m_doc->userNames.constBegin(); it != m_doc->userNames.constEnd() && found.isEmpty(); ++it)
                if (same(it.value()) && freeKey(it.key()) && exists(it.key())) found = it.key();
    }
    m_keyCache.insert(placeId, found);
    return found;
}

// ---------------------------------------------------------------- mexer

void GalaxyWorld::rename(const QString& k, const QString& name)
{
    settle();
    if (!m_doc || !exists(k)) return;
    const QString n = name.trimmed();
    const Ref o = m_doc->resolve(k);
    if (n.isEmpty() || n == m_doc->labelOf(k)) return;
    if (o.kind == RefKind::Region) o.region->name = n;
    else if (o.kind == RefKind::Group) o.group->name = n;
    else m_doc->userNames.insert(k, n);
    // a ficha tem o mesmo nome
    const QString pid = m_doc->placeIds.value(k);
    touch();
    if (!m_places) return;
    if (!pid.isEmpty() && m_places->territorio(pid)) { m_places->updateTerritorio(pid, n); return; }
    for (auto it = m_provisional.constBegin(); it != m_provisional.constEnd(); ++it) if (it.value() == k) m_places->renameProvisional(it.key(), n);
}
QString GalaxyWorld::uniqueName(const QString& base) const
{
    QSet<QString> taken;
    for (const QString& n : m_doc->userNames) taken.insert(n);
    for (const auto& g : m_doc->groups) taken.insert(g->name);
    for (const auto& r : m_doc->regions) taken.insert(r->name);
    if (!taken.contains(base)) return base;
    for (int i = 2;; i++) if (!taken.contains(QStringLiteral("%1 %2").arg(base).arg(i))) return QStringLiteral("%1 %2").arg(base).arg(i);
}
QString GalaxyWorld::createRegion()
{
    settle();
    if (!m_doc) return QString();
    const QString key = m_doc->newRegion(uniqueName(tr("Território novo")), COLORS[int(m_doc->regions.size() * 7) % COLORS.size()], {})->key;
    touch();
    return key;
}
QString GalaxyWorld::createSystem(const QString& parent)
{
    settle();
    if (!m_doc) return QString();
    Region* r = kindOf(parent) == Kind::Region ? m_doc->resolve(parent).region : nullptr;
    const uint32_t seed = randSeed();
    double x = 0, y = 0;
    m_doc->freeSpot(r, x, y, seed);
    const StarKind kinds[3] = { StarKind::G, StarKind::K, StarKind::M };
    System* s = m_doc->addHandSystem(x, y, kinds[seed % 3], seed);
    if (r) r->systems.insert(s->id);
    const QString key = keyS(*s);
    m_doc->userNames.insert(key, uniqueName(tr("Sistema novo")));
    touch();
    return key;
}
QString GalaxyWorld::createPlanet(const QString& parent)
{
    settle();
    if (!m_doc) return QString();
    const uint32_t seed = randSeed();
    System* s = kindOf(parent) == Kind::System ? systemOf(parent) : nullptr;
    if (!s) {
        Region* r = kindOf(parent) == Kind::Region ? m_doc->resolve(parent).region : nullptr;
        double x = 0, y = 0;
        m_doc->freeSpot(r, x, y, seed);
        s = m_doc->addHandSystem(x, y, StarKind::G, seed ^ 0x5bd1e995u);
        m_doc->solo.insert(s->id);
        s->gone = true;
        if (r) r->systems.insert(s->id);
    }
    const Type kinds[7] = { Type::Temperado, Type::Oceano, Type::Deserto, Type::Arido, Type::Gelado, Type::Toxico, Type::Lava };
    const Type t = kinds[seed % 7];
    Body* p = addPlanet(*s, t, orbitA(*s, t, int(planetsOf(*s).size())), seed);
    p->moons.clear();   // o gerador dá luas de brinde; aqui só existe o que o autor cria
    freshUid(QString(), *s, p, nullptr);
    s->edited = true;
    m_doc->layoutSystem(*s);
    m_doc->place(*s);
    const QString key = keyP(*s, *p);
    m_doc->userNames.insert(key, uniqueName(tr("Planeta novo")));
    pushUndo(tr("%1 nasceu.").arg(label(key)), [this, key] { take(key); });
    touch();
    return key;
}
QString GalaxyWorld::createMoon(const QString& planet)
{
    settle();
    if (!m_doc) return QString();
    const Ref o = m_doc->resolve(planet);
    if (o.kind != RefKind::Planet) return QString();
    const uint32_t seed = randSeed();
    const Type kinds[4] = { Type::Temperada, Type::Rochosa, Type::Gelada, Type::Vulcanica };
    Body* m = addMoon(*o.sys, *o.body, kinds[seed % 4], seed);
    freshUid(planet, *o.sys, o.body, m);
    o.sys->edited = true;
    m_doc->layoutSystem(*o.sys);
    m_doc->place(*o.sys);
    const QString key = keyM(*o.sys, *o.body, *m);
    m_doc->userNames.insert(key, uniqueName(tr("Lua nova")));
    pushUndo(tr("%1 nasceu.").arg(label(key)), [this, key] { take(key); });
    touch();
    return key;
}
QString GalaxyWorld::createPlace(const QString& parent)
{
    settle();
    if (!m_doc || !exists(parent)) return QString();
    const QString key = m_doc->newGroup(parent, uniqueName(tr("Lugar novo")), QStringLiteral("Lugar"))->key;
    pushUndo(tr("%1 nasceu.").arg(label(key)), [this, key] { take(key); });
    touch();
    return key;
}
QString GalaxyWorld::createBuild(const QString& parent, const std::string& type)
{
    settle();
    if (!m_doc) return QString();
    const Ref o = m_doc->resolve(parent);
    const StructDef* def = structOf(type);
    if (!def || !o.sys) return QString();
    auto b = std::make_unique<Build>();
    b->key = QStringLiteral("B%1").arg(m_doc->seq++);
    b->type = type; b->seed = randSeed(); b->scale = 1; b->size = def->sizes ? QStringLiteral("m") : QString();
    b->rot0 = (randSeed() % 6283) / 1000.0;
    b->sys = o.sys->id;
    const double simT = m_doc->simT;
    if (o.kind == RefKind::Planet) {
        b->host = uidOf(*o.body);
        int n = 0;
        for (const auto& x : m_doc->builds) if (x->sys == b->sys && x->host == b->host) n++;
        b->rp = 1.9 + 0.35 * n;
        b->w = SPEED_MOON / (1 + b->rp * 0.3);
        const double ang = (randSeed() % 6283) / 1000.0;
        b->a0 = type == "elevador" ? ang - simT * 0.02 : ang - b->w * simT;
    } else {
        b->host = -1;
        b->rr = def->mega && type != "mundoAnel" ? 0 : 0.55 + 0.08 * double(m_doc->buildsIn(*o.sys).size() % 5);
        if (!def->mega) { b->w = SPEED_PLANET * 0.6; b->a0 = (randSeed() % 6283) / 1000.0 - b->w * simT; }
    }
    const QString key = b->key;
    m_doc->addBuild(std::move(b));
    m_doc->userNames.insert(key, uniqueName(tr("%1 de %2").arg(catT(def->pre), label(parent))));
    pushUndo(tr("%1 nasceu.").arg(label(key)), [this, key] { take(key); });
    touch();
    return key;
}
// Tirar não apaga a ficha: o Lugar continua no projeto, em "Outros lugares". E dá pra desfazer.
int GalaxyWorld::remove(const QString& k)
{
    settle();
    if (!m_doc || !exists(k) || kindOf(k) == Kind::Galaxy) return 0;
    const QString name = label(k);
    const auto back = take(k);
    if (!back) return 0;
    const int id = pushUndo(tr("%1 saiu da galáxia.").arg(name), back);
    touch();
    return id;
}
std::function<void()> GalaxyWorld::take(const QString& k)
{
    if (!m_doc || !exists(k)) return nullptr;
    Doc* d = m_doc.get();
    m_spent.insert(k);
    const Ref o = d->resolve(k);
    std::function<void()> back;
    switch (o.kind) {
    case RefKind::Build: {
        auto held = std::make_shared<std::unique_ptr<Build>>(d->dropBuild(o.build));
        back = [d, held] { d->addBuild(std::move(*held)); };
        break;
    }
    case RefKind::Planet: {
        System* s = o.sys;
        Body* p = o.body;
        struct Held { std::unique_ptr<Body> body; std::vector<std::unique_ptr<Build>> hosted; };
        auto held = std::make_shared<Held>();
        std::vector<Build*> raw;
        for (Build* b : d->buildsIn(*s)) if (b->host == uidOf(*p)) raw.push_back(b);
        for (Build* b : raw) held->hosted.push_back(d->dropBuild(b));
        held->body = removeBody(*s, p);
        s->edited = true;
        d->layoutSystem(*s);
        back = [d, s, held] { restoreBody(*s, std::move(held->body), nullptr); for (auto& b : held->hosted) d->addBuild(std::move(b)); held->hosted.clear(); d->layoutSystem(*s); };
        break;
    }
    case RefKind::Moon: {
        System* s = o.sys;
        Body* p = o.body;
        auto held = std::make_shared<std::unique_ptr<Body>>(removeBody(*s, o.moon));
        s->edited = true;
        d->layoutSystem(*s);
        back = [d, s, p, held] { restoreBody(*s, std::move(*held), p); d->layoutSystem(*s); };
        break;
    }
    case RefKind::System: {
        System* s = o.sys;
        s->gone = true;
        d->layoutSystems();
        back = [d, s] { s->gone = false; d->layoutSystems(); };
        break;
    }
    case RefKind::Region: {
        size_t i = 0;
        for (; i < d->regions.size(); i++) if (d->regions[i]->key == k) break;
        auto held = std::make_shared<std::unique_ptr<Region>>(std::move(d->regions[i]));
        d->regions.erase(d->regions.begin() + long(i));
        back = [d, held, i] { d->regions.insert(d->regions.begin() + long(std::min(i, d->regions.size())), std::move(*held)); };
        break;
    }
    case RefKind::Group: {
        size_t i = 0;
        for (; i < d->groups.size(); i++) if (d->groups[i]->key == k) break;
        auto held = std::make_shared<std::unique_ptr<Group>>(std::move(d->groups[i]));
        d->groups.erase(d->groups.begin() + long(i));
        back = [d, held, i] { d->groups.insert(d->groups.begin() + long(std::min(i, d->groups.size())), std::move(*held)); };
        break;
    }
    default: return nullptr;
    }
    return back;
}

// Uma chave que já foi de alguém (mesmo que tenha saído) não volta: senão a lua nova herdaria a ficha da que saiu.
void GalaxyWorld::freshUid(const QString& hostKey, System& s, Body* planet, Body* moon)
{
    const auto taken = [&](const QString& k) {
        if (m_spent.contains(k) || m_doc->userNames.contains(k) || m_doc->placeIds.contains(k) || m_doc->casa.contains(k) || m_doc->proclaimed.contains(k) || m_doc->retired.contains(k) || m_doc->capitals.contains(k) || m_doc->fichas.contains(k)) return true;
        for (const auto& g : m_doc->groups) if (g->parent == k) return true;
        for (const auto& x : m_doc->docs) if (x->owner == k) return true;
        return false;
    };
    Q_UNUSED(hostKey);
    if (moon) while (taken(keyM(s, *planet, *moon))) moon->uid++;
    else while (taken(keyP(s, *planet))) planet->uid++;
}

// ---------------------------------------------------------------- desfazer

int GalaxyWorld::pushUndo(const QString& what, std::function<void()> back)
{
    if (m_undo.size() >= 60) m_undo.erase(m_undo.begin());
    m_undo.push_back({ ++m_undoId, what, std::move(back) });
    return m_undoId;
}
QString GalaxyWorld::undo()
{
    settle();
    if (!m_doc || m_undo.empty()) return QString();
    const Step s = m_undo.back();
    m_undo.pop_back();
    s.back();
    touch();
    return s.what;
}
bool GalaxyWorld::undoStep(int id)
{
    if (!m_doc) return false;
    for (size_t i = 0; i < m_undo.size(); i++) {
        if (m_undo[i].id != id) continue;
        const Step s = m_undo[i];
        m_undo.erase(m_undo.begin() + long(i));
        s.back();
        touch();
        return true;
    }
    return false;
}
// Guarda a cara e a física de um mundo. Quem devolve procura pela chave: o mundo pode ter saído e voltado.
std::function<void()> GalaxyWorld::bodyBack(const QString& key) const
{
    const Body* b = bodyOf(key);
    if (!b) return nullptr;
    struct Shot { Type type; Cls cls; double mass, radius, gravity, density, albedo, teq, temp, people; int air, habSet; std::string atm; bool water; Hz hz; Look look; std::unique_ptr<Rings> rings; };
    auto s = std::make_shared<Shot>();
    s->type = b->type; s->cls = b->cls; s->mass = b->mass; s->radius = b->radius; s->gravity = b->gravity; s->density = b->density; s->albedo = b->albedo;
    s->teq = b->teq; s->temp = b->temp; s->people = b->people; s->air = b->air; s->habSet = b->habSet; s->atm = b->atm; s->water = b->water; s->hz = b->hz; s->look = b->look;
    if (b->rings) s->rings = std::make_unique<Rings>(*b->rings);
    return [this, key, s] {
        Body* q = bodyOf(key);
        if (!q) return;
        q->type = s->type; q->cls = s->cls; q->mass = s->mass; q->radius = s->radius; q->gravity = s->gravity; q->density = s->density; q->albedo = s->albedo;
        q->teq = s->teq; q->temp = s->temp; q->people = s->people; q->air = s->air; q->habSet = s->habSet; q->atm = s->atm; q->water = s->water; q->hz = s->hz; q->look = s->look;
        if (s->rings) q->rings = std::make_unique<Rings>(*s->rings);
        else q->rings.reset();
        q->texRev++;
        if (System* y = systemOf(key)) m_doc->layoutSystem(*y);
    };
}
std::function<void()> GalaxyWorld::orbitsBack(System* s) const
{
    if (!s) return nullptr;
    const int id = s->id;
    QHash<QString, double> was;
    QHash<QString, Casa> cs;
    for (Body* p : planetsOf(*s)) { const QString k = keyP(*s, *p); was.insert(k, p->a); cs.insert(k, m_doc->casa.value(k)); }
    return [this, id, was, cs] {
        System& y = *m_doc->gal->systems[size_t(id)];
        for (Body* p : planetsOf(y)) {
            const QString k = keyP(y, *p);
            if (was.contains(k)) p->a = was.value(k);
            if (cs.contains(k)) m_doc->casa.insert(k, cs.value(k));
        }
        reorder(y);
        refreshSystem(y);
        m_doc->layoutSystem(y);
    };
}

// ---------------------------------------------------------------- as ferramentas

const std::vector<Type>& GalaxyWorld::worldTypes(bool moon)
{
    // os dez do Lab na frente; depois o resto do que o Mapa sabe fazer
    static const std::vector<Type> P { Type::Temperado, Type::Oceano, Type::Deserto, Type::Arido, Type::Gelado, Type::Toxico, Type::Lava, Type::Gigante, Type::GeloG, Type::Ecumeno,
                                       Type::Anao, Type::Subnetuno, Type::Quente, Type::Forja, Type::Fortaleza, Type::Casco };
    static const std::vector<Type> M { Type::Temperada, Type::Rochosa, Type::Gelada, Type::Vulcanica };
    return moon ? M : P;
}
const std::vector<StarKind>& GalaxyWorld::starKinds()
{
    static const std::vector<StarKind> K { StarKind::G, StarKind::K, StarKind::M, StarKind::F, StarKind::A, StarKind::B, StarKind::O, StarKind::Gigante, StarKind::AnaBranca, StarKind::Neutrons, StarKind::BuracoNegro };
    return K;
}
const Body* GalaxyWorld::sampleBody(Type t)
{
    static QHash<int, std::shared_ptr<System>> shelf;
    auto& s = shelf[int(t)];
    const bool moon = t == Type::Rochosa || t == Type::Gelada || t == Type::Vulcanica || t == Type::Temperada;
    if (!s) {
        s = std::make_shared<System>();
        s->seed = 4242;
        s->stars = { starOf(StarKind::G, 1, 4242) };
        s->kind = StarKind::G;
        refreshSystem(*s);
        if (moon) { Body* host = addPlanet(*s, Type::Temperado, 1, 4242 ^ 77); host->moons.clear(); addMoon(*s, *host, t, 4242); }
        else { Body* b = addPlanet(*s, t, 1, 4242); b->rings.reset(); }
    }
    return moon ? s->bodies[0]->moons[0].get() : s->bodies[0].get();
}
QString GalaxyWorld::typeName(Type t) { return coreT(typeLabel(t)); }
QString GalaxyWorld::starKindName(StarKind k) { return coreT(starKindLabel(k)); }
QColor GalaxyWorld::kindColor(StarKind k)
{
    System s;
    s.stars = { starOf(k, 0, 4242) };
    s.kind = k;
    return starTint(s);
}
void GalaxyWorld::setType(const QString& key, Type t)
{
    settle();
    Body* b = bodyOf(key);
    System* s = systemOf(key);
    if (!b || !s || b->type == t) return;
    const auto back = bodyBack(key);
    galaxy::setType(*s, *b, t);
    if (isArtificial(t)) b->rings.reset();
    b->texRev++;
    s->edited = true;
    m_doc->layoutSystem(*s);
    const QString what = tr("%1 agora é %2.").arg(label(key), typeName(t).toLower());
    const int id = pushUndo(what, back);
    touch();
    emit edited(what, id);
}
void GalaxyWorld::toggleRings(const QString& key)
{
    settle();
    Body* b = bodyOf(key);
    System* s = systemOf(key);
    if (!b || !s || b->body == BodyKind::Lua) return;
    const auto back = bodyBack(key);
    galaxy::setRings(*b, !b->rings, randSeed());
    b->texRev++;
    s->edited = true;
    const QString what = b->rings ? tr("%1 ganhou anéis.").arg(label(key)) : tr("%1 ficou sem anéis.").arg(label(key));
    const int id = pushUndo(what, back);
    touch();
    emit edited(what, id);
}
void GalaxyWorld::newFace(const QString& key)
{
    settle();
    Body* b = bodyOf(key);
    System* s = systemOf(key);
    if (!b || !s) return;
    const auto back = bodyBack(key);
    regenLook(*s, *b, randSeed());
    b->texRev++;
    s->edited = true;
    const QString what = tr("%1 ganhou outra cara.").arg(label(key));
    const int id = pushUndo(what, back);
    touch();
    emit edited(what, id);
}
void GalaxyWorld::setStar(const QString& sysKey, StarKind k)
{
    settle();
    System* s = systemOf(sysKey);
    if (!s || s->stars.empty() || (s->stars.size() == 1 && s->stars[0].kind == k)) return;
    const std::vector<Star> was = s->stars;
    const StarKind wasK = s->kind;
    std::vector<std::function<void()>> worlds;
    for (Body* p : planetsOf(*s)) worlds.push_back(bodyBack(keyP(*s, *p)));
    s->stars = { starOf(k, 0, s->seed + randSeed() % 9973) };
    s->kind = k;
    refreshSystem(*s);
    s->edited = true;
    for (Body* p : planetsOf(*s)) if (isLiving(p->type)) { tuneTemperature(*p, p->temp); p->texRev++; }
    m_doc->layoutSystem(*s);
    const QString what = tr("A estrela de %1 agora é %2.").arg(label(sysKey), starName(sysKey).toLower());
    const int id = pushUndo(what, [this, s, was, wasK, worlds] {
        s->stars = was;
        s->kind = wasK;
        refreshSystem(*s);
        for (const auto& w : worlds) if (w) w();
        m_doc->layoutSystem(*s);
    });
    touch();
    emit edited(what, id);
}
void GalaxyWorld::setModel(const QString& key, const std::string& type)
{
    settle();
    Build* b = buildOf(key);
    const StructDef* def = structOf(type);
    if (!b || !def || b->type == type) return;
    const std::string was = b->type;
    const QString size = b->size;
    b->type = type;
    b->size = def->sizes ? (size.isEmpty() ? QStringLiteral("m") : size) : QString();
    const QString what = tr("%1 agora é %2.").arg(label(key), catT(def->name).toLower());
    const int id = pushUndo(what, [this, key, was, size] { if (Build* q = buildOf(key)) { q->type = was; q->size = size; } });
    touch();
    emit edited(what, id);
}
Casa GalaxyWorld::casaOf(const QString& key) const { return m_doc ? m_doc->casa.value(key) : Casa(); }
// O tamanho de uma construção é o mesmo do Mapa; o de uma lua é só do ver de perto (o de verdade está na ficha técnica).
double GalaxyWorld::sizeOf(const QString& key) const
{
    if (const Build* b = buildOf(key)) return b->scale;
    return casaOf(key).s;
}
void GalaxyWorld::beginLive(const QString& key)
{
    settle();
    commit();
    if (!m_doc) return;
    m_liveKey = key;
    m_liveMoved = false;
    if (kindOf(key) == Kind::Planet) { m_liveBack = orbitsBack(systemOf(key)); return; }
    const Casa was = casaOf(key);
    const double size = sizeOf(key);
    m_liveBack = [this, key, was, size] {
        m_doc->casa.insert(key, was);
        if (Build* b = buildOf(key)) b->scale = size;
    };
}
void GalaxyWorld::liveOrbit(const QString& key, double r, double a)
{
    if (!m_doc || key != m_liveKey) return;
    Casa& c = m_doc->casa[key];
    c.orb = true; c.r = r; c.a = a;
    m_liveMoved = true;
}
void GalaxyWorld::livePin(const QString& key, double lat, double lon)
{
    if (!m_doc || key != m_liveKey) return;
    Casa& c = m_doc->casa[key];
    c.pin = true; c.lat = lat; c.lon = lon;
    m_liveMoved = true;
}
void GalaxyWorld::liveSize(const QString& key, double s)
{
    if (!m_doc) return;
    if (key != m_liveKey) beginLive(key);
    if (Build* b = buildOf(key)) b->scale = s;
    else m_doc->casa[key].s = s;
    m_liveMoved = true;
}
void GalaxyWorld::liveSlot(const QString& planet, int index)
{
    System* s = systemOf(planet);
    Body* b = bodyOf(planet);
    if (!s || !b || planet != m_liveKey) return;
    std::vector<Body*> ps = planetsOf(*s);
    const auto it = std::find(ps.begin(), ps.end(), b);
    if (it == ps.end()) return;
    index = std::clamp(index, 0, int(ps.size()) - 1);
    if (int(it - ps.begin()) == index) return;
    std::vector<double> as;
    for (Body* p : ps) as.push_back(p->a);
    ps.erase(it);
    ps.insert(ps.begin() + index, b);
    for (size_t i = 0; i < ps.size(); i++) ps[i]->a = as[i];
    reorder(*s);
    refreshSystem(*s);
    m_doc->layoutSystem(*s);
    s->edited = true;
    m_liveMoved = true;
}
void GalaxyWorld::bornOrbit(const QString& key, double r, double a)
{
    settle();
    if (!m_doc) return;
    Casa& c = m_doc->casa[key];
    c.orb = true;
    c.r = r;
    c.a = a;
    touch();
}
void GalaxyWorld::bornPin(const QString& key, double lat, double lon)
{
    settle();
    if (!m_doc) return;
    Casa& c = m_doc->casa[key];
    c.pin = true;
    c.lat = lat;
    c.lon = lon;
    touch();
}
void GalaxyWorld::commit()
{
    if (m_liveKey.isEmpty()) return;
    const QString key = m_liveKey;
    const auto back = std::move(m_liveBack);
    const bool moved = m_liveMoved;
    m_liveKey.clear();
    m_liveBack = nullptr;
    m_liveMoved = false;
    if (!m_doc || !moved || !back) return;
    pushUndo(tr("%1 voltou ao que era.").arg(label(key)), back);
    touch();
}

// Os números da ficha técnica, curtos, e o ponto do globo em que a linha encosta.
QList<GalaxyWorld::Call> GalaxyWorld::plate(const QString& key, bool right) const
{
    QList<Call> out;
    if (!m_doc) return out;
    const Ref o = m_doc->resolve(key);
    if (o.kind != RefKind::Planet && o.kind != RefKind::Moon) return out;
    const bool moon = o.kind == RefKind::Moon;
    const Body& b = moon ? *o.moon : *o.body;
    const auto T = [](const char* s) { return QCoreApplication::translate("galaxy::Caderno", s); };
    if (!right) {
        if (b.temp != 0) out.append({ tr("Temperatura"), celsius(b.temp), QStringLiteral("lit"), {} });
        out.append({ T("Gravidade"), QStringLiteral("%1 g").arg(nf(b.gravity, b.gravity < 0.1 ? 3 : 2)), QStringLiteral("core"), {} });
        const HabInfo h = habInfo(b, o.sys, moon ? o.body : nullptr);
        if (h.cls > 0) out.append({ tr("Classe"), habLabel(h.cls), QStringLiteral("mid"), {} });
        if (!moon) out.append({ T("Dia"), b.locked ? T("Igual ao ano") : periodText(b.dayH / 24), QStringLiteral("eq"), {} });
        out.append({ T("População"), b.people != 0 ? fmtCount(b.people) : QString(), QStringLiteral("mid2"), QStringLiteral("pop") });
    } else {
        if (!moon) out.append({ tr("Eixo"), QStringLiteral("%1°").arg(nf(b.tilt, 0)), QStringLiteral("pole"), {} });
        out.append({ T("Raio"), QStringLiteral("%1 km").arg(moon ? nf(b.radiusKm, 0) : nf(std::round(b.radius * 6371 / 10) * 10)), QStringLiteral("edge"), {} });
        int n = 0;
        for (const QString& c : children(key)) {
            if (kindOf(c) != Kind::Place || n++ >= 3) continue;
            const Ref g = m_doc->resolve(c);
            out.append({ g.group && !g.group->form.isEmpty() ? g.group->form : kindName(c), label(c), QStringLiteral("!") + c, c });
        }
        out.append({ moon ? T("Uma volta") : T("Ano"), periodText(b.P), {}, {} });
        if (moon) out.append({ tr("Do planeta"), QStringLiteral("%1 km").arg(nf(std::round(b.dist / 100) * 100)), {}, {} });
        else if (!m_doc->isSolo(*o.sys)) out.append({ tr("Da estrela"), QStringLiteral("%1 UA").arg(sig(b.a)), {}, {} });
    }
    return out;
}
