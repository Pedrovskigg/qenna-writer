#include "WorldArticles.h"

#include "ConstrutorStore.h"
#include "DocCache.h"
#include "DocPreview.h"
#include "ProjectModel.h"
#include "TerritorioStore.h"

#include <QCoreApplication>
#include <QDateTime>
#include <functional>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextDocumentFragment>
#include <QUuid>
#include <algorithm>

using K = WorldStore::Kind;

namespace {

QString tr(const char* s) { return QCoreApplication::translate("WorldArticles", s); }
const QString kMain = QStringLiteral("main");
const QString kVirtual = QStringLiteral("virtual");

bool split(const QString& owner, K* kind, QString* id) { return WorldStore::splitOwnerKey(owner, kind, id); }

WorldArticles::Node fromWorld(const WorldStore::ArticleNode& n)
{
    WorldArticles::Node out;
    out.id = QStringLiteral("w:") + n.id;
    out.name = n.name;
    out.folder = n.folder;
    out.secret = n.secret;
    for (const auto& c : n.children) if (!c.trashedAt) out.children.append(fromWorld(c));
    return out;
}

const TerritorioStore::Node* findPlaceNode(const QList<TerritorioStore::Node>& list, const QString& id)
{
    for (const auto& n : list) {
        if (n.id == id) return &n;
        if (const auto* f = findPlaceNode(n.children, id)) return f;
    }
    return nullptr;
}

bool findPath(const QList<WorldArticles::Node>& list, const QString& id, QStringList& acc)
{
    for (const auto& n : list) {
        if (n.id == id) return true;
        acc.append(n.name);
        if (findPath(n.children, id, acc)) return true;
        acc.removeLast();
    }
    return false;
}

const WorldArticles::Node* findIn(const QList<WorldArticles::Node>& list, const QString& id)
{
    for (const auto& n : list) {
        if (n.id == id) return &n;
        if (const auto* f = findIn(n.children, id)) return f;
    }
    return nullptr;
}

} // namespace

// ---------------------------------------------------------------- bandeiras (segredo, lixeira) dos textos de fora

QJsonObject WorldArticles::flags(const QString& owner) const
{
    const auto* w = m_cat->sources().world;
    return w ? w->field(owner, QStringLiteral("_artflags")).toObject() : QJsonObject();
}

void WorldArticles::setFlag(const QString& owner, const QString& art, const QString& key, const QJsonValue& v)
{
    auto* w = m_cat->sources().world;
    if (!w) return;
    QJsonObject all = flags(owner);
    QJsonObject f = all.value(art).toObject();
    if (v.isNull() || v.isUndefined() || v == QJsonValue(false)) f.remove(key); else f.insert(key, v);
    if (f.isEmpty()) all.remove(art); else all.insert(art, f);
    w->setField(owner, QStringLiteral("_artflags"), all);
}

// ---------------------------------------------------------------- árvore

QList<WorldArticles::Node> WorldArticles::tree(const QString& owner) const
{
    QList<Node> out;
    K kind;
    QString id;
    if (!split(owner, &kind, &id)) return out;
    const auto& src = m_cat->sources();
    const QJsonObject fl = flags(owner);
    const auto trashed = [&fl](const QString& art) { return fl.value(art).toObject().value("trashedAt").toDouble() > 0; };
    const auto secretFlag = [&fl](const QString& art) { return fl.value(art).toObject().value("secret").toBool(); };

    if (kind == K::Place) {
        const auto* t = src.places ? src.places->territorio(id) : nullptr;
        if (!t) return out;
        Node main;
        main.id = kMain;
        main.name = tr("Visão geral");
        main.secret = secretFlag(kMain);
        out.append(main);
        std::function<Node(const TerritorioStore::Node&)> conv = [&](const TerritorioStore::Node& n) {
            Node o;
            o.id = QStringLiteral("p:") + n.id;
            o.name = n.name;
            o.folder = n.type == TerritorioStore::NodeType::Folder;
            o.secret = secretFlag(o.id);
            for (const auto& c : n.children) if (!trashed(QStringLiteral("p:") + c.id)) o.children.append(conv(c));
            return o;
        };
        for (const auto& n : t->nodes) if (!trashed(QStringLiteral("p:") + n.id)) out.append(conv(n));
        return out;
    }

    if (kind == K::System && src.systems && src.systems->system(id)) {
        // a "Visão geral" do sistema É o resumo do Construtor (fonte única)
        Node main;
        main.id = kMain;
        main.name = tr("Visão geral");
        main.secret = secretFlag(kMain);
        out.append(main);
    }

    if ((kind == K::Character || kind == K::Item) && src.project) {
        if (const DrawerItem* it = src.project->findDrawerItem(id)) {
            Node main;
            main.id = kMain;
            main.name = tr("Visão geral");
            main.secret = secretFlag(kMain);
            if (it->isSheet) {
                main.editable = false;
                main.note = tr("Este personagem usa uma ficha estruturada na gaveta. Ela continua lá; os artigos novos ficam aqui.");
            }
            out.append(main);
        }
    }

    if (src.world)
        for (const auto& n : src.world->ownerArticles(owner))
            if (!n.trashedAt) out.append(fromWorld(n));

    bool anyDoc = false;
    std::function<void(const QList<Node>&)> scan = [&](const QList<Node>& l) {
        for (const auto& n : l) { if (!n.folder) anyDoc = true; scan(n.children); }
    };
    scan(out);
    if (!anyDoc) {
        Node v;
        v.id = kVirtual;
        v.name = tr("Visão geral");
        out.prepend(v);
    }
    return out;
}

QString WorldArticles::firstArticle(const QString& owner) const
{
    std::function<QString(const QList<Node>&)> first = [&](const QList<Node>& l) -> QString {
        for (const auto& n : l) {
            if (!n.folder) return n.id;
            const QString c = first(n.children);
            if (!c.isEmpty()) return c;
        }
        return {};
    };
    return first(tree(owner));
}

QString WorldArticles::title(const QString& owner, const QString& art) const
{
    const auto t = tree(owner);
    const Node* n = findIn(t, art);
    return n ? n->name : QString();
}

QStringList WorldArticles::path(const QString& owner, const QString& art) const
{
    QStringList acc;
    findPath(tree(owner), art, acc);
    return acc;
}

bool WorldArticles::isFolder(const QString& owner, const QString& art) const
{
    const auto t = tree(owner);
    const Node* n = findIn(t, art);
    return n && n->folder;
}

QString WorldArticles::html(const QString& owner, const QString& art) const
{
    K kind;
    QString id;
    if (!split(owner, &kind, &id) || art == kVirtual) return {};
    const auto& src = m_cat->sources();
    if (art == kMain) {
        if (kind == K::Place) {
            const auto* t = src.places ? src.places->territorio(id) : nullptr;
            return t ? t->content : QString();
        }
        if (kind == K::System && src.systems) {
            const auto* sy = src.systems->system(id);
            return sy ? sy->content : QString();
        }
        if ((kind == K::Character || kind == K::Item) && src.project) {
            if (src.syncEditor) src.syncEditor();
            const DrawerItem* it = src.project->findDrawerItem(id);
            return it ? DocPreview::resolveDrawerItemHtml(it, src.elements, src.cache, src.root, false) : QString();
        }
        return {};
    }
    if (art.startsWith(QStringLiteral("p:"))) {
        const auto* t = src.places ? src.places->territorio(id) : nullptr;
        const auto* n = t ? findPlaceNode(t->nodes, art.mid(2)) : nullptr;
        return n ? n->content : QString();
    }
    if (art.startsWith(QStringLiteral("w:")) && src.world) {
        const auto* n = src.world->ownerArticle(owner, art.mid(2));
        return n ? n->html : QString();
    }
    return {};
}

bool WorldArticles::editable(const QString& owner, const QString& art, QString* note) const
{
    const auto t = tree(owner);
    const Node* n = findIn(t, art);
    if (!n) return false;
    if (note) *note = n->note;
    return n->editable && !n->folder;
}

QString WorldArticles::setHtml(const QString& owner, const QString& art, const QString& html)
{
    K kind;
    QString id;
    if (!split(owner, &kind, &id)) return art;
    const auto& src = m_cat->sources();
    m_plainCache.remove(owner + QLatin1Char('|') + art);
    if (art == kVirtual) {
        if (!src.world) return art;
        const QString nid = src.world->addOwnerArticle(owner, {}, false, tr("Visão geral"));
        if (nid.isEmpty()) return art;
        src.world->setOwnerArticleHtml(owner, nid, html);
        return QStringLiteral("w:") + nid;
    }
    if (art == kMain) {
        if (kind == K::Place && src.places) {
            src.places->updateTerritorioContent(id, html);
        } else if (kind == K::System && src.systems) {
            src.systems->updateSystemContent(id, html);
        } else if ((kind == K::Character || kind == K::Item) && src.cache) {
            // Mesmo caminho do Explorar do Mapa: descarrega o editor, grava no cache, avisa.
            if (src.syncEditor) src.syncEditor();
            src.cache->set(DocCache::itemKey(id), html, true);
            if (src.itemEdited) src.itemEdited(id);
        }
        return art;
    }
    if (art.startsWith(QStringLiteral("p:")) && src.places) {
        const auto* t = src.places->territorio(id);
        const auto* n = t ? findPlaceNode(t->nodes, art.mid(2)) : nullptr;
        if (n) src.places->updateNode(id, n->id, n->name, html);
        return art;
    }
    if (art.startsWith(QStringLiteral("w:")) && src.world) src.world->setOwnerArticleHtml(owner, art.mid(2), html);
    return art;
}

QString WorldArticles::add(const QString& owner, const QString& parentFolder, bool folder, const QString& name)
{
    K kind;
    QString id;
    if (!split(owner, &kind, &id)) return {};
    const auto& src = m_cat->sources();
    if (kind == K::Place && src.places) {
        const QString parent = parentFolder.startsWith(QStringLiteral("p:")) ? parentFolder.mid(2) : QString();
        const QString nid = src.places->addNode(id, parent, folder ? TerritorioStore::NodeType::Folder : TerritorioStore::NodeType::Doc, name);
        return nid.isEmpty() ? QString() : QStringLiteral("p:") + nid;
    }
    if (!src.world) return {};
    const QString parent = parentFolder.startsWith(QStringLiteral("w:")) ? parentFolder.mid(2) : QString();
    const QString nid = src.world->addOwnerArticle(owner, parent, folder, name);
    return nid.isEmpty() ? QString() : QStringLiteral("w:") + nid;
}

bool WorldArticles::rename(const QString& owner, const QString& art, const QString& name)
{
    K kind;
    QString id;
    if (!split(owner, &kind, &id) || name.trimmed().isEmpty()) return false;
    const auto& src = m_cat->sources();
    if (art.startsWith(QStringLiteral("p:")) && src.places) {
        const auto* t = src.places->territorio(id);
        const auto* n = t ? findPlaceNode(t->nodes, art.mid(2)) : nullptr;
        return n && src.places->updateNode(id, n->id, name, n->content);
    }
    if (art.startsWith(QStringLiteral("w:")) && src.world) return src.world->renameOwnerArticle(owner, art.mid(2), name);
    return false;   // "Visão geral" do dono não muda de nome
}

bool WorldArticles::isSecret(const QString& owner, const QString& art) const
{
    const auto t = tree(owner);
    const Node* n = findIn(t, art);
    return n && n->secret;
}

bool WorldArticles::setSecret(const QString& owner, const QString& art, bool secret)
{
    auto* w = m_cat->sources().world;
    if (!w) return false;
    if (art.startsWith(QStringLiteral("w:"))) return w->setOwnerArticleSecret(owner, art.mid(2), secret);
    if (art == kVirtual) return false;
    setFlag(owner, art, QStringLiteral("secret"), secret);
    return true;
}

bool WorldArticles::canTrash(const QString& owner, const QString& art) const
{
    Q_UNUSED(owner);
    return art.startsWith(QStringLiteral("w:")) || art.startsWith(QStringLiteral("p:"));
}

bool WorldArticles::trash(const QString& owner, const QString& art)
{
    auto* w = m_cat->sources().world;
    if (!w || !canTrash(owner, art)) return false;
    if (art.startsWith(QStringLiteral("w:"))) return w->trashOwnerArticle(owner, art.mid(2));
    // Nó do território: fica guardado no territorios.json, só some da lista (lixeira obrigatória).
    setFlag(owner, art, QStringLiteral("trashedAt"), double(QDateTime::currentMSecsSinceEpoch()));
    return true;
}

// ---------------------------------------------------------------- marcas

QString WorldArticles::newMarkId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

QList<WorldArticles::Mark> WorldArticles::marks(const QString& owner) const
{
    QList<Mark> out;
    const auto* w = m_cat->sources().world;
    if (!w) return out;
    for (const auto& v : w->field(owner, QStringLiteral("_marks")).toArray()) {
        const QJsonObject o = v.toObject();
        Mark m;
        m.id = o.value("id").toString();
        m.kind = o.value("kind").toString();
        m.art = o.value("art").toString();
        m.start = o.value("start").toInt();
        m.end = o.value("end").toInt();
        m.text = o.value("text").toString();
        m.note = o.value("note").toString();
        m.memId = o.value("memId").toString();
        if (!m.id.isEmpty()) out.append(m);
    }
    return out;
}

QList<WorldArticles::Mark> WorldArticles::marksOf(const QString& owner, const QString& art) const
{
    QList<Mark> out;
    for (const auto& m : marks(owner)) if (m.art == art) out.append(m);
    return out;
}

namespace {
QJsonArray marksToJson(const QList<WorldArticles::Mark>& list)
{
    QJsonArray a;
    for (const auto& m : list) {
        QJsonObject o{{"id", m.id}, {"kind", m.kind}, {"art", m.art}, {"start", m.start}, {"end", m.end}, {"text", m.text}};
        if (!m.note.isEmpty()) o.insert("note", m.note);
        if (!m.memId.isEmpty()) o.insert("memId", m.memId);
        a.append(o);
    }
    return a;
}
}

void WorldArticles::setMarksOf(const QString& owner, const QString& art, const QList<Mark>& list)
{
    auto* w = m_cat->sources().world;
    if (!w) return;
    QList<Mark> all;
    for (const auto& m : marks(owner)) if (m.art != art) all.append(m);
    all.append(list);
    w->setField(owner, QStringLiteral("_marks"), marksToJson(all));
}

QString WorldArticles::addMark(const QString& owner, Mark mark)
{
    auto* w = m_cat->sources().world;
    if (!w) return {};
    if (mark.id.isEmpty()) mark.id = newMarkId();
    QList<Mark> all = marks(owner);
    all.append(mark);
    w->setField(owner, QStringLiteral("_marks"), marksToJson(all));
    return mark.id;
}

bool WorldArticles::removeMark(const QString& owner, const QString& id)
{
    auto* w = m_cat->sources().world;
    if (!w) return false;
    QList<Mark> all = marks(owner);
    const int before = all.size();
    all.erase(std::remove_if(all.begin(), all.end(), [&id](const Mark& m) { return m.id == id; }), all.end());
    if (all.size() == before) return false;
    w->setField(owner, QStringLiteral("_marks"), marksToJson(all));
    return true;
}

bool WorldArticles::setMarkNote(const QString& owner, const QString& id, const QString& note)
{
    auto* w = m_cat->sources().world;
    if (!w) return false;
    QList<Mark> all = marks(owner);
    for (auto& m : all) if (m.id == id) {
        if (m.note == note) return false;
        m.note = note;
        w->setField(owner, QStringLiteral("_marks"), marksToJson(all));
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- menções

void WorldArticles::ensureNames() const
{
    if (!m_namesDirty) return;
    m_namesDirty = false;
    m_nameToKey.clear();
    QHash<QString, int> firsts;
    QList<WorldCatalog::Entry> all;
    for (K k : WorldCatalog::railKinds()) all.append(m_cat->entries(k));
    for (const auto& e : all)
        if (e.kind == K::Character) firsts[e.name.section(QLatin1Char(' '), 0, 0)]++;
    for (const auto& e : all) {
        if (e.name.trimmed().size() < 3) continue;
        m_nameToKey.insert(e.name.trimmed(), e.key());
        if (e.kind == K::Character) {
            const QString f = e.name.section(QLatin1Char(' '), 0, 0);
            if (f.size() >= 3 && firsts.value(f) == 1 && !m_nameToKey.contains(f)) m_nameToKey.insert(f, e.key());
        }
    }
    QStringList names = m_nameToKey.keys();
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) { return a.size() > b.size(); });
    QStringList parts;
    for (const QString& n : names) parts << QRegularExpression::escape(n);
    m_namesRx = parts.isEmpty() ? QRegularExpression()
                                : QRegularExpression(QStringLiteral("(?<![\\p{L}\\p{N}])(%1)(?![\\p{L}\\p{N}])").arg(parts.join(QLatin1Char('|'))),
                                                     QRegularExpression::UseUnicodePropertiesOption);
}

QList<WorldArticles::NameHit> WorldArticles::findNames(const QString& plain, const QString& selfKey) const
{
    ensureNames();
    QList<NameHit> out;
    if (!m_namesRx.isValid() || m_namesRx.pattern().isEmpty()) return out;
    auto it = m_namesRx.globalMatch(plain);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString key = m_nameToKey.value(m.captured(1));
        if (key.isEmpty() || key == selfKey) continue;
        out.append({int(m.capturedStart(1)), int(m.capturedLength(1)), key});
    }
    return out;
}

QString WorldArticles::plainOf(const QString& owner, const QString& art) const
{
    const QString h = html(owner, art);
    const QString key = owner + QLatin1Char('|') + art;
    const QString cacheKey = key + QLatin1Char('#') + QString::number(qHash(h));
    auto it = m_plainCache.constFind(cacheKey);
    if (it != m_plainCache.cend()) return *it;
    const QString plain = h.isEmpty() ? QString() : QTextDocumentFragment::fromHtml(h).toPlainText();
    m_plainCache.insert(cacheKey, plain);
    return plain;
}

QList<WorldArticles::Mention> WorldArticles::mentionsTo(const QString& key, bool hideSecrets) const
{
    QList<Mention> out;
    QList<WorldCatalog::Entry> all;
    for (K k : WorldCatalog::railKinds()) all.append(m_cat->entries(k));
    for (const auto& e : all) {
        const QString owner = e.key();
        if (owner == key) continue;
        const QList<Mark> secrets = [&]() { QList<Mark> s; for (const auto& m : marks(owner)) if (m.kind == QStringLiteral("sec")) s << m; return s; }();
        std::function<void(const QList<Node>&)> walk = [&](const QList<Node>& list) {
            for (const auto& n : list) {
                if (n.folder) { walk(n.children); continue; }
                if (n.id == kVirtual) continue;
                if (hideSecrets && n.secret) continue;
                const QString plain = plainOf(owner, n.id);
                bool hit = false, onlySecret = true;
                for (const auto& h : findNames(plain, owner)) {
                    if (h.key != key) continue;
                    hit = true;
                    bool inSecret = n.secret;
                    for (const auto& s : secrets) if (s.art == n.id && h.start >= s.start && h.start < s.end) inSecret = true;
                    if (!inSecret) onlySecret = false;
                }
                if (!hit || (hideSecrets && onlySecret)) continue;
                out.append({owner, n.id, n.name, onlySecret});
            }
        };
        walk(tree(owner));
    }
    return out;
}
