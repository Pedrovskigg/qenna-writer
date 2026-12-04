#include "WorldStore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

namespace {

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }
QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

QJsonValue optInt(const std::optional<int>& v) { return v ? QJsonValue(*v) : QJsonValue(); }
std::optional<int> readOptInt(const QJsonValue& v)
{
    if (v.isDouble()) return v.toInt();
    return std::nullopt;
}

// Valor "vazio" apaga o campo: assim o JSON não acumula chaves mortas.
bool isEmptyValue(const QJsonValue& v)
{
    if (v.isNull() || v.isUndefined()) return true;
    if (v.isString()) return v.toString().isEmpty();
    if (v.isArray()) return v.toArray().isEmpty();
    if (v.isObject()) return v.toObject().isEmpty();
    return false;
}

QJsonObject nodeToJson(const WorldStore::ArticleNode& n)
{
    QJsonObject o{{"id", n.id}, {"name", n.name}};
    if (n.folder) o.insert("folder", true);
    if (n.secret) o.insert("secret", true);
    if (!n.html.isEmpty()) o.insert("html", n.html);
    if (n.updatedAt) o.insert("updatedAt", n.updatedAt);
    if (n.trashedAt) o.insert("trashedAt", n.trashedAt);
    if (!n.children.isEmpty()) {
        QJsonArray kids;
        for (const auto& c : n.children) kids.append(nodeToJson(c));
        o.insert("children", kids);
    }
    return o;
}

WorldStore::ArticleNode nodeFromJson(const QJsonObject& o)
{
    WorldStore::ArticleNode n;
    n.id = o.value("id").toString();
    n.name = o.value("name").toString();
    n.folder = o.value("folder").toBool();
    n.secret = o.value("secret").toBool();
    n.html = o.value("html").toString();
    n.updatedAt = qint64(o.value("updatedAt").toDouble());
    n.trashedAt = qint64(o.value("trashedAt").toDouble());
    for (const auto& c : o.value("children").toArray()) n.children.append(nodeFromJson(c.toObject()));
    if (n.id.isEmpty()) n.id = newId();
    return n;
}

WorldStore::ArticleNode* findNode(QList<WorldStore::ArticleNode>& list, const QString& id)
{
    for (auto& n : list) {
        if (n.id == id) return &n;
        if (auto* f = findNode(n.children, id)) return f;
    }
    return nullptr;
}

const WorldStore::ArticleNode* findNodeConst(const QList<WorldStore::ArticleNode>& list, const QString& id)
{
    for (const auto& n : list) {
        if (n.id == id) return &n;
        if (const auto* f = findNodeConst(n.children, id)) return f;
    }
    return nullptr;
}

QJsonObject calendarToJson(const WorldStore::Calendar& c)
{
    QJsonObject o;
    QJsonArray months, moons, eras;
    for (const auto& m : c.months) months.append(QJsonObject{{"name", m.name}, {"days", m.days}});
    for (const auto& m : c.moons) moons.append(QJsonObject{{"name", m.name}, {"period", m.period}, {"offset", m.offset}, {"color", m.color}});
    for (const auto& e : c.eras) eras.append(QJsonObject{{"name", e.name}, {"abbr", e.abbr}, {"startYear", e.startYear}});
    o.insert("months", months);
    o.insert("weekdays", QJsonArray::fromStringList(c.weekdays));
    o.insert("moons", moons);
    o.insert("eras", eras);
    if (c.extraDays > 0) {
        o.insert("extraDays", c.extraDays);
        o.insert("extraName", c.extraName);
    }
    return o;
}

WorldStore::Calendar calendarFromJson(const QJsonObject& o)
{
    WorldStore::Calendar c;
    for (const auto& v : o.value("months").toArray()) {
        const auto m = v.toObject();
        c.months.append({m.value("name").toString(), qMax(1, m.value("days").toInt(30))});
    }
    for (const auto& v : o.value("weekdays").toArray()) c.weekdays.append(v.toString());
    for (const auto& v : o.value("moons").toArray()) {
        const auto m = v.toObject();
        c.moons.append({m.value("name").toString(), qMax(2, m.value("period").toInt(29)), qMax(1, m.value("offset").toInt(1)), m.value("color").toString()});
    }
    for (const auto& v : o.value("eras").toArray()) {
        const auto e = v.toObject();
        c.eras.append({e.value("name").toString(), e.value("abbr").toString(), e.value("startYear").toInt()});
    }
    c.extraDays = qMax(0, o.value("extraDays").toInt());
    c.extraName = o.value("extraName").toString();
    return c;
}

bool sameCalendar(const WorldStore::Calendar& a, const WorldStore::Calendar& b)
{
    return calendarToJson(a) == calendarToJson(b);
}

} // namespace

// ---------------------------------------------------------------- tipos

QString WorldStore::kindId(Kind kind)
{
    switch (kind) {
    case Kind::Faction:   return QStringLiteral("fac");
    case Kind::Species:   return QStringLiteral("esp");
    case Kind::Religion:  return QStringLiteral("rel");
    case Kind::Language:  return QStringLiteral("lang");
    case Kind::Place:     return QStringLiteral("lugar");
    case Kind::Character: return QStringLiteral("pers");
    case Kind::Item:      return QStringLiteral("item");
    case Kind::Event:     return QStringLiteral("ev");
    case Kind::System:    return QStringLiteral("sis");
    }
    return {};
}

std::optional<WorldStore::Kind> WorldStore::kindFromId(const QString& id)
{
    static const QHash<QString, Kind> map{
        {"fac", Kind::Faction}, {"esp", Kind::Species}, {"rel", Kind::Religion}, {"lang", Kind::Language},
        {"lugar", Kind::Place}, {"pers", Kind::Character}, {"item", Kind::Item}, {"ev", Kind::Event}, {"sis", Kind::System}};
    const auto it = map.constFind(id);
    if (it == map.cend()) return std::nullopt;
    return *it;
}

bool WorldStore::isOwnKind(Kind kind)
{
    return kind == Kind::Faction || kind == Kind::Species || kind == Kind::Religion || kind == Kind::Language;
}

QString WorldStore::ownerKey(Kind kind, const QString& id)
{
    return kindId(kind) + QLatin1Char(':') + id;
}

bool WorldStore::splitOwnerKey(const QString& key, Kind* kind, QString* id)
{
    const int colon = key.indexOf(QLatin1Char(':'));
    if (colon <= 0) return false;
    const auto k = kindFromId(key.left(colon));
    if (!k) return false;
    if (kind) *kind = *k;
    if (id) *id = key.mid(colon + 1);
    return true;
}

// ---------------------------------------------------------------- ciclo de vida

WorldStore::WorldStore(QObject* parent)
    : QObject(parent)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(saveDelayMs());
    connect(&m_saveTimer, &QTimer::timeout, this, [this]() { save(); });
}

WorldStore::~WorldStore()
{
    flush();
}

void WorldStore::setProjectRoot(const QString& root)
{
    if (m_root == root) return;
    flush();
    m_root = root;
    clearAll();
}

void WorldStore::clearAll()
{
    m_saveTimer.stop();
    m_dirty = false;
    m_world = World{};
    m_entities.clear();
    m_fields.clear();
    m_secrets.clear();
    m_ownerArticles.clear();
    m_relations.clear();
}

QString WorldStore::sidecarPath() const
{
    if (m_root.isEmpty()) return {};
    return QDir::cleanPath(m_root + QStringLiteral("/world.json"));
}

QString WorldStore::imagesDir() const
{
    if (m_root.isEmpty()) return {};
    return QDir::cleanPath(m_root + QStringLiteral("/world-images"));
}

bool WorldStore::load()
{
    clearAll();
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;
    QFile f(path);
    if (!f.exists()) return true;              // projeto antigo: mundo vazio, sem criar arquivo
    if (!f.open(QIODevice::ReadOnly)) return false;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject root = doc.object();

    const QJsonObject w = root.value("world").toObject();
    m_world.name = w.value("name").toString();
    if (w.value("population").isDouble()) m_world.population = qint64(w.value("population").toDouble());
    m_world.refYear = w.value("refYear").toInt();
    m_world.calendar = calendarFromJson(w.value("calendar").toObject());

    for (const auto& v : root.value("entities").toArray()) {
        const QJsonObject o = v.toObject();
        const auto kind = kindFromId(o.value("kind").toString());
        if (!kind || !isOwnKind(*kind)) continue;
        Entity e;
        e.id = o.value("id").toString();
        if (e.id.isEmpty()) continue;
        e.kind = *kind;
        e.name = o.value("name").toString();
        e.subtitle = o.value("subtitle").toString();
        e.color = o.value("color").toString();
        e.imageFile = o.value("image").toString();
        e.createdAt = qint64(o.value("createdAt").toDouble());
        e.updatedAt = qint64(o.value("updatedAt").toDouble());
        e.trashedAt = qint64(o.value("trashedAt").toDouble());
        for (const auto& n : o.value("articles").toArray()) e.articles.append(nodeFromJson(n.toObject()));
        m_entities.append(e);
    }

    const QJsonObject fields = root.value("fields").toObject();
    for (auto it = fields.begin(); it != fields.end(); ++it)
        if (it.value().isObject() && !it.value().toObject().isEmpty()) m_fields.insert(it.key(), it.value().toObject());

    const QJsonObject secrets = root.value("secrets").toObject();
    for (auto it = secrets.begin(); it != secrets.end(); ++it) {
        QStringList keys;
        for (const auto& k : it.value().toArray()) keys.append(k.toString());
        if (!keys.isEmpty()) m_secrets.insert(it.key(), keys);
    }

    const QJsonObject ownerArts = root.value("ownerArticles").toObject();
    for (auto it = ownerArts.begin(); it != ownerArts.end(); ++it) {
        QList<ArticleNode> list;
        for (const auto& n : it.value().toArray()) list.append(nodeFromJson(n.toObject()));
        if (!list.isEmpty()) m_ownerArticles.insert(it.key(), list);
    }

    for (const auto& v : root.value("relations").toArray()) {
        const QJsonObject o = v.toObject();
        Relation r;
        r.id = o.value("id").toString();
        r.a = o.value("a").toString();
        r.b = o.value("b").toString();
        r.kind = o.value("kind").toString();
        r.name = o.value("name").toString();
        r.from = readOptInt(o.value("from"));
        r.to = readOptInt(o.value("to"));
        if (!r.id.isEmpty() && !r.a.isEmpty() && !r.b.isEmpty()) m_relations.append(r);
    }
    return true;
}

bool WorldStore::save()
{
    m_saveTimer.stop();
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;

    QJsonObject w{{"name", m_world.name}, {"refYear", m_world.refYear}};
    if (m_world.population) w.insert("population", double(*m_world.population));
    if (!m_world.calendar.isEmpty()) w.insert("calendar", calendarToJson(m_world.calendar));

    QJsonArray entities;
    for (const Entity& e : m_entities) {
        QJsonObject o{{"id", e.id}, {"kind", kindId(e.kind)}, {"name", e.name},
                      {"createdAt", e.createdAt}, {"updatedAt", e.updatedAt}};
        if (!e.subtitle.isEmpty()) o.insert("subtitle", e.subtitle);
        if (!e.color.isEmpty()) o.insert("color", e.color);
        if (!e.imageFile.isEmpty()) o.insert("image", e.imageFile);
        if (e.trashedAt) o.insert("trashedAt", e.trashedAt);
        QJsonArray arts;
        for (const auto& n : e.articles) arts.append(nodeToJson(n));
        if (!arts.isEmpty()) o.insert("articles", arts);
        entities.append(o);
    }

    QJsonObject fields;
    for (auto it = m_fields.cbegin(); it != m_fields.cend(); ++it)
        if (!it.value().isEmpty()) fields.insert(it.key(), it.value());

    QJsonObject secrets;
    for (auto it = m_secrets.cbegin(); it != m_secrets.cend(); ++it)
        if (!it.value().isEmpty()) secrets.insert(it.key(), QJsonArray::fromStringList(it.value()));

    QJsonArray relations;
    for (const Relation& r : m_relations)
        relations.append(QJsonObject{{"id", r.id}, {"a", r.a}, {"b", r.b}, {"kind", r.kind},
                                     {"name", r.name}, {"from", optInt(r.from)}, {"to", optInt(r.to)}});

    QJsonObject ownerArts;
    for (auto it = m_ownerArticles.cbegin(); it != m_ownerArticles.cend(); ++it) {
        QJsonArray arts;
        for (const auto& n : it.value()) arts.append(nodeToJson(n));
        if (!arts.isEmpty()) ownerArts.insert(it.key(), arts);
    }

    const QJsonObject root{{"version", 1}, {"world", w}, {"entities", entities},
                           {"fields", fields}, {"secrets", secrets}, {"ownerArticles", ownerArts},
                           {"relations", relations}};

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!f.commit()) return false;
    m_dirty = false;
    return true;
}

bool WorldStore::flush()
{
    if (!m_dirty) return true;
    return save();
}

void WorldStore::touch()
{
    m_dirty = true;
    m_saveTimer.start();
    emit changed();
}

// ---------------------------------------------------------------- mundo

bool WorldStore::setWorldName(const QString& name)
{
    if (m_world.name == name) return false;
    m_world.name = name;
    touch();
    return true;
}

bool WorldStore::setWorldPopulation(std::optional<qint64> population)
{
    if (population && *population < 0) population = std::nullopt;
    if (m_world.population == population) return false;
    m_world.population = population;
    touch();
    return true;
}

bool WorldStore::setRefYear(int year)
{
    if (m_world.refYear == year) return false;
    m_world.refYear = year;
    touch();
    return true;
}

bool WorldStore::setCalendar(const Calendar& calendar)
{
    if (sameCalendar(m_world.calendar, calendar)) return false;
    m_world.calendar = calendar;
    touch();
    return true;
}

// ---------------------------------------------------------------- entidades

WorldStore::Entity* WorldStore::findEntity(const QString& id)
{
    for (auto& e : m_entities) if (e.id == id) return &e;
    return nullptr;
}

const WorldStore::Entity* WorldStore::entity(const QString& id) const
{
    for (const auto& e : m_entities) if (e.id == id) return &e;
    return nullptr;
}

QList<WorldStore::Entity> WorldStore::entities(Kind kind) const
{
    QList<Entity> out;
    for (const auto& e : m_entities) if (e.kind == kind && !e.trashedAt) out.append(e);
    return out;
}

QList<WorldStore::Entity> WorldStore::trashedEntities() const
{
    QList<Entity> out;
    for (const auto& e : m_entities) if (e.trashedAt) out.append(e);
    return out;
}

QString WorldStore::addEntity(Kind kind, const QString& name)
{
    if (!isOwnKind(kind)) return {};
    Entity e;
    e.id = newId();
    e.kind = kind;
    e.name = name;
    e.createdAt = e.updatedAt = nowMs();
    m_entities.append(e);
    touch();
    return e.id;
}

bool WorldStore::renameEntity(const QString& id, const QString& name)
{
    auto* e = findEntity(id);
    if (!e || e->name == name) return false;
    e->name = name;
    e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::setEntitySubtitle(const QString& id, const QString& subtitle)
{
    auto* e = findEntity(id);
    if (!e || e->subtitle == subtitle) return false;
    e->subtitle = subtitle;
    e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::setEntityColor(const QString& id, const QString& color)
{
    auto* e = findEntity(id);
    if (!e || e->color == color) return false;
    e->color = color;
    e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::setEntityImage(const QString& id, const QByteArray& encoded, const QString& ext)
{
    auto* e = findEntity(id);
    if (!e || encoded.isEmpty() || imagesDir().isEmpty()) return false;
    QDir().mkpath(imagesDir());
    // Nome novo a cada troca: a imagem antiga fica no disco (nada se apaga de
    // vez) e nenhum cache de imagem mostra a versão velha com o nome igual.
    const QString file = e->id + QLatin1Char('-') + QString::number(nowMs(), 36) + QLatin1Char('.') + ext;
    QSaveFile f(imagesDir() + QLatin1Char('/') + file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(encoded);
    if (!f.commit()) return false;
    e->imageFile = file;
    e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::clearEntityImage(const QString& id)
{
    auto* e = findEntity(id);
    if (!e || e->imageFile.isEmpty()) return false;
    e->imageFile.clear();
    e->updatedAt = nowMs();
    touch();
    return true;
}

QString WorldStore::entityImagePath(const QString& id) const
{
    const auto* e = entity(id);
    if (!e || e->imageFile.isEmpty() || imagesDir().isEmpty()) return {};
    return imagesDir() + QLatin1Char('/') + e->imageFile;
}

bool WorldStore::setOwnerImage(const QString& owner, const QByteArray& encoded, const QString& ext)
{
    if (owner.isEmpty() || encoded.isEmpty() || imagesDir().isEmpty()) return false;
    QDir().mkpath(imagesDir());
    QString safe = owner;
    safe.replace(QLatin1Char(':'), QLatin1Char('-'));
    const QString file = safe + QLatin1Char('-') + QString::number(nowMs(), 36) + QLatin1Char('.') + ext;
    QSaveFile f(imagesDir() + QLatin1Char('/') + file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(encoded);
    if (!f.commit()) return false;
    return setField(owner, QStringLiteral("_image"), file);
}

QString WorldStore::ownerImagePath(const QString& owner) const
{
    const QString file = field(owner, QStringLiteral("_image")).toString();
    if (file.isEmpty() || imagesDir().isEmpty()) return {};
    return imagesDir() + QLatin1Char('/') + file;
}

bool WorldStore::trashEntity(const QString& id)
{
    auto* e = findEntity(id);
    if (!e || e->trashedAt) return false;
    e->trashedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::restoreEntity(const QString& id)
{
    auto* e = findEntity(id);
    if (!e || !e->trashedAt) return false;
    e->trashedAt = 0;
    e->updatedAt = nowMs();
    touch();
    return true;
}

// ---------------------------------------------------------------- artigos

QString WorldStore::addArticle(const QString& entityId, const QString& parentId, bool folder, const QString& name)
{
    auto* e = findEntity(entityId);
    if (!e) return {};
    ArticleNode n;
    n.id = newId();
    n.name = name;
    n.folder = folder;
    n.updatedAt = nowMs();
    if (parentId.isEmpty()) {
        e->articles.append(n);
    } else {
        auto* p = findNode(e->articles, parentId);
        if (!p || !p->folder) return {};
        p->children.append(n);
    }
    e->updatedAt = n.updatedAt;
    touch();
    return n.id;
}

bool WorldStore::renameArticle(const QString& entityId, const QString& nodeId, const QString& name)
{
    auto* e = findEntity(entityId);
    auto* n = e ? findNode(e->articles, nodeId) : nullptr;
    if (!n || n->name == name) return false;
    n->name = name;
    n->updatedAt = e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::setArticleHtml(const QString& entityId, const QString& nodeId, const QString& html)
{
    auto* e = findEntity(entityId);
    auto* n = e ? findNode(e->articles, nodeId) : nullptr;
    if (!n || n->folder || n->html == html) return false;
    n->html = html;
    n->updatedAt = e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::setArticleSecret(const QString& entityId, const QString& nodeId, bool secret)
{
    auto* e = findEntity(entityId);
    auto* n = e ? findNode(e->articles, nodeId) : nullptr;
    if (!n || n->secret == secret) return false;
    n->secret = secret;
    n->updatedAt = e->updatedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::trashArticle(const QString& entityId, const QString& nodeId)
{
    auto* e = findEntity(entityId);
    auto* n = e ? findNode(e->articles, nodeId) : nullptr;
    if (!n || n->trashedAt) return false;
    n->trashedAt = nowMs();
    touch();
    return true;
}

bool WorldStore::restoreArticle(const QString& entityId, const QString& nodeId)
{
    auto* e = findEntity(entityId);
    auto* n = e ? findNode(e->articles, nodeId) : nullptr;
    if (!n || !n->trashedAt) return false;
    n->trashedAt = 0;
    n->updatedAt = nowMs();
    touch();
    return true;
}

const WorldStore::ArticleNode* WorldStore::article(const QString& entityId, const QString& nodeId) const
{
    const auto* e = entity(entityId);
    return e ? findNodeConst(e->articles, nodeId) : nullptr;
}

// ---------------------------------------------------------------- campos

QJsonValue WorldStore::field(const QString& owner, const QString& key) const
{
    const auto it = m_fields.constFind(owner);
    if (it == m_fields.cend()) return {};
    return it->value(key);
}

bool WorldStore::setField(const QString& owner, const QString& key, const QJsonValue& value)
{
    if (owner.isEmpty() || key.isEmpty() || !splitOwnerKey(owner, nullptr, nullptr)) return false;
    QJsonObject obj = m_fields.value(owner);
    if (isEmptyValue(value)) {
        if (!obj.contains(key)) return false;
        obj.remove(key);
    } else {
        if (obj.value(key) == value) return false;
        obj.insert(key, value);
    }
    if (obj.isEmpty()) m_fields.remove(owner); else m_fields.insert(owner, obj);
    touch();
    return true;
}

bool WorldStore::isSecret(const QString& owner, const QString& key) const
{
    return m_secrets.value(owner).contains(key);
}

bool WorldStore::setSecret(const QString& owner, const QString& key, bool secret)
{
    if (owner.isEmpty() || key.isEmpty()) return false;
    QStringList keys = m_secrets.value(owner);
    if (keys.contains(key) == secret) return false;
    if (secret) keys.append(key); else keys.removeAll(key);
    if (keys.isEmpty()) m_secrets.remove(owner); else m_secrets.insert(owner, keys);
    touch();
    return true;
}

// ---------------------------------------------------------------- relações

QList<WorldStore::Relation> WorldStore::relationsOf(const QString& factionId) const
{
    QList<Relation> out;
    for (const auto& r : m_relations) if (r.a == factionId || r.b == factionId) out.append(r);
    return out;
}

QString WorldStore::addRelation(const Relation& relation)
{
    if (relation.a.isEmpty() || relation.b.isEmpty() || relation.a == relation.b) return {};
    Relation r = relation;
    r.id = newId();
    m_relations.append(r);
    touch();
    return r.id;
}

bool WorldStore::updateRelation(const Relation& relation)
{
    for (auto& r : m_relations) if (r.id == relation.id) {
        if (r.a == relation.a && r.b == relation.b && r.kind == relation.kind && r.name == relation.name
            && r.from == relation.from && r.to == relation.to) return false;
        r = relation;
        touch();
        return true;
    }
    return false;
}

bool WorldStore::removeRelation(const QString& id)
{
    for (int i = 0; i < m_relations.size(); ++i) if (m_relations[i].id == id) {
        m_relations.removeAt(i);
        touch();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- artigos por dono

QList<WorldStore::ArticleNode>* WorldStore::articleList(const QString& owner, bool create)
{
    Kind kind;
    QString id;
    if (!splitOwnerKey(owner, &kind, &id)) return nullptr;
    if (isOwnKind(kind)) {
        Entity* e = findEntity(id);
        return e ? &e->articles : nullptr;
    }
    if (!create && !m_ownerArticles.contains(owner)) return nullptr;
    return &m_ownerArticles[owner];
}

void WorldStore::touchOwner(const QString& owner)
{
    Kind kind;
    QString id;
    if (splitOwnerKey(owner, &kind, &id) && isOwnKind(kind))
        if (Entity* e = findEntity(id)) e->updatedAt = nowMs();
    touch();
}

QList<WorldStore::ArticleNode> WorldStore::ownerArticles(const QString& owner) const
{
    Kind kind;
    QString id;
    if (!splitOwnerKey(owner, &kind, &id)) return {};
    if (isOwnKind(kind)) {
        const Entity* e = entity(id);
        return e ? e->articles : QList<ArticleNode>{};
    }
    return m_ownerArticles.value(owner);
}

const WorldStore::ArticleNode* WorldStore::ownerArticle(const QString& owner, const QString& nodeId) const
{
    Kind kind;
    QString id;
    if (!splitOwnerKey(owner, &kind, &id)) return nullptr;
    if (isOwnKind(kind)) return article(id, nodeId);
    const auto it = m_ownerArticles.constFind(owner);
    return it == m_ownerArticles.cend() ? nullptr : findNodeConst(*it, nodeId);
}

QString WorldStore::addOwnerArticle(const QString& owner, const QString& parentId, bool folder, const QString& name)
{
    QList<ArticleNode>* list = articleList(owner, true);
    if (!list) return {};
    ArticleNode n;
    n.id = newId();
    n.name = name;
    n.folder = folder;
    n.updatedAt = nowMs();
    if (parentId.isEmpty()) {
        list->append(n);
    } else {
        ArticleNode* p = findNode(*list, parentId);
        if (!p || !p->folder) return {};
        p->children.append(n);
    }
    touchOwner(owner);
    return n.id;
}

bool WorldStore::renameOwnerArticle(const QString& owner, const QString& nodeId, const QString& name)
{
    QList<ArticleNode>* list = articleList(owner, false);
    ArticleNode* n = list ? findNode(*list, nodeId) : nullptr;
    if (!n || n->name == name) return false;
    n->name = name;
    n->updatedAt = nowMs();
    touchOwner(owner);
    return true;
}

bool WorldStore::setOwnerArticleHtml(const QString& owner, const QString& nodeId, const QString& html)
{
    QList<ArticleNode>* list = articleList(owner, false);
    ArticleNode* n = list ? findNode(*list, nodeId) : nullptr;
    if (!n || n->folder || n->html == html) return false;
    n->html = html;
    n->updatedAt = nowMs();
    touchOwner(owner);
    return true;
}

bool WorldStore::setOwnerArticleSecret(const QString& owner, const QString& nodeId, bool secret)
{
    QList<ArticleNode>* list = articleList(owner, false);
    ArticleNode* n = list ? findNode(*list, nodeId) : nullptr;
    if (!n || n->secret == secret) return false;
    n->secret = secret;
    n->updatedAt = nowMs();
    touchOwner(owner);
    return true;
}

bool WorldStore::trashOwnerArticle(const QString& owner, const QString& nodeId)
{
    QList<ArticleNode>* list = articleList(owner, false);
    ArticleNode* n = list ? findNode(*list, nodeId) : nullptr;
    if (!n || n->trashedAt) return false;
    n->trashedAt = nowMs();
    touchOwner(owner);
    return true;
}

bool WorldStore::restoreOwnerArticle(const QString& owner, const QString& nodeId)
{
    QList<ArticleNode>* list = articleList(owner, false);
    ArticleNode* n = list ? findNode(*list, nodeId) : nullptr;
    if (!n || !n->trashedAt) return false;
    n->trashedAt = 0;
    n->updatedAt = nowMs();
    touchOwner(owner);
    return true;
}
