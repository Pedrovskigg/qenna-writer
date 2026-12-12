#include "RecentesFeed.h"

#include "ConstrutorStore.h"
#include "ElementsStore.h"
#include "GanchoStore.h"
#include "GlossaryStore.h"
#include "MarkerStore.h"
#include "MemoriesStore.h"
#include "NotesStore.h"
#include "ProjectModel.h"
#include "RemindersStore.h"
#include "TerritorioStore.h"
#include "WorldStore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTimer>

#include <algorithm>

namespace {
constexpr int kLogLimit = 200;

QString oneLine(const QString& text, int max = 240)
{
    QString s = text;
    s.replace(QChar(0x2029), QLatin1Char(' '));
    s = s.simplified();
    return s.size() > max ? s.left(max).trimmed() + QChar(0x2026) : s;
}
}

RecentesFeed::RecentesFeed(QObject* parent)
    : QObject(parent)
{
    m_touch = new QTimer(this);
    m_touch->setSingleShot(true);
    m_touch->setInterval(150);
    connect(m_touch, &QTimer::timeout, this, &RecentesFeed::changed);
    m_save = new QTimer(this);
    m_save->setSingleShot(true);
    m_save->setInterval(800);
    connect(m_save, &QTimer::timeout, this, &RecentesFeed::flush);
    // Espera a ação terminar: uma quebra nova num capítulo corrido cria duas cenas,
    // e abrir um projeto avisa tudo antes de dizer que carregou.
    m_sync = new QTimer(this);
    m_sync->setSingleShot(true);
    m_sync->setInterval(0);
    connect(m_sync, &QTimer::timeout, this, &RecentesFeed::syncProject);
}

void RecentesFeed::connectStores()
{
    if (markers)   connect(markers,   &MarkerStore::markersChanged, this, &RecentesFeed::touch);
    if (notes)     connect(notes,     &NotesStore::notesChanged,    this, &RecentesFeed::touch);
    if (memories)  connect(memories,  &MemoriesStore::changed,      this, &RecentesFeed::touch);
    if (ganchos)   connect(ganchos,   &GanchoStore::changed,        this, &RecentesFeed::touch);
    if (reminders) connect(reminders, &RemindersStore::changed,     this, &RecentesFeed::touch);
    if (glossary)  connect(glossary,  &GlossaryStore::changed,      this, &RecentesFeed::touch);
    if (elements)  connect(elements,  &ElementsStore::changed,      this, &RecentesFeed::touch);
    if (places)    connect(places,    &TerritorioStore::changed,    this, &RecentesFeed::touch);
    if (systems)   connect(systems,   &ConstrutorStore::changed,    this, &RecentesFeed::touch);
    if (world)     connect(world,     &WorldStore::changed,         this, &RecentesFeed::touch);
    if (project) {
        auto later = [this]() { m_sync->start(); };
        connect(project, &ProjectModel::manuscriptsChanged, this, later);
        connect(project, &ProjectModel::chaptersChanged,    this, later);
        connect(project, &ProjectModel::drawersChanged,     this, later);
        connect(project, &ProjectModel::loaded,             this, [this]() { if (m_ready) { baseline(); touch(); } });
    }
}

void RecentesFeed::touch() { m_touch->start(); }

void RecentesFeed::setProjectRoot(const QString& root)
{
    flush();
    m_root = root;
    m_log.clear();
    m_ready = false;
    load();
    if (!root.isEmpty()) { baseline(); m_ready = true; }
    touch();
}

void RecentesFeed::baseline()
{
    m_sync->stop();
    m_known.clear();
    if (!project) return;
    for (const Manuscript& m : project->manuscripts()) m_known.insert(QStringLiteral("book:") + m.id);
    for (const Chapter& c : project->chapters()) {
        m_known.insert(QStringLiteral("chapter:") + c.id);
        for (const Scene& sc : c.scenes) m_known.insert(QStringLiteral("scene:") + sc.id);
    }
    for (const Drawer& d : project->drawers())
        for (const DrawerItem& it : d.items) m_known.insert(QStringLiteral("doc:") + it.id);
}

void RecentesFeed::syncProject()
{
    if (!project || !m_ready) return;
    QVector<Entry> books, chapters, scenes, docs;
    auto fresh = [this](const QString& kind, const QString& id) {
        const QString key = kind + QLatin1Char(':') + id;
        if (id.isEmpty() || m_known.contains(key)) return false;
        m_known.insert(key);
        // Já está no diário: voltou da Lixeira, não nasceu de novo.
        return std::none_of(m_log.cbegin(), m_log.cend(), [&](const Entry& x) { return x.kind == kind && x.id == id; });
    };
    const QString kBook = QStringLiteral("book"), kChapter = QStringLiteral("chapter"),
                  kScene = QStringLiteral("scene"), kDoc = QStringLiteral("doc");
    for (const Manuscript& m : project->manuscripts())
        if (fresh(kBook, m.id)) books.append({ kBook, m.id, QString(), m.title, 0 });
    for (const Chapter& c : project->chapters()) {
        const bool born = !m_known.contains(kChapter + QLatin1Char(':') + c.id);
        if (fresh(kChapter, c.id)) chapters.append({ kChapter, c.id, QString(), c.title, 0 });
        const bool hadScenes = std::any_of(c.scenes.cbegin(), c.scenes.cend(), [&](const Scene& sc) {
            return m_known.contains(kScene + QLatin1Char(':') + sc.id);
        });
        for (int i = 0; i < c.scenes.size(); ++i) {
            const Scene& sc = c.scenes.at(i);
            if (!fresh(kScene, sc.id)) continue;
            // Capítulo que chegou já dividido (importado) conta só como capítulo. E a
            // primeira cena de um capítulo corrido é o texto que já estava lá.
            if (born || (!hadScenes && i == 0)) continue;
            scenes.append({ kScene, sc.id, c.id, sc.title, 0 });
        }
    }
    for (const Drawer& d : project->drawers())
        for (const DrawerItem& it : d.items)
            if (fresh(kDoc, it.id) && !it.isChapter) docs.append({ kDoc, it.id, QString(), it.title, 0 });
    // Muitos de uma vez = importação, não é trabalho de agora.
    for (const auto* list : { &books, &chapters, &scenes, &docs })
        if (list->size() <= 4)
            for (const Entry& e : *list) log(e);
    touch();   // nome trocado, coisa apagada ou de volta
}

void RecentesFeed::log(const Entry& in)
{
    if (m_root.isEmpty() || in.id.isEmpty()) return;
    Entry e = in;
    e.at = QDateTime::currentMSecsSinceEpoch();
    m_log.erase(std::remove_if(m_log.begin(), m_log.end(), [&](const Entry& x) {
        return x.kind == e.kind && x.id == e.id;
    }), m_log.end());
    m_log.prepend(e);
    if (m_log.size() > kLogLimit) m_log.resize(kLogLimit);
    scheduleSave();
    touch();
}

void RecentesFeed::logEvent(const QString& id, const QString& title)
{
    log({ QStringLiteral("event"), id, QString(), title, 0 });
}

void RecentesFeed::logLousa(const QString& id, const QString& board, const QString& text)
{
    log({ QStringLiteral("lousa"), id, board, text, 0 });
}

void RecentesFeed::refreshLogged(const QString& kind, const QString& board,
                                 const std::function<QString(const QString&)>& textOf)
{
    bool any = false;
    for (int i = m_log.size() - 1; i >= 0; --i) {
        Entry& e = m_log[i];
        if (e.kind != kind || e.docKey != board) continue;
        const QString t = textOf(e.id);
        if (t.isNull()) { m_log.removeAt(i); any = true; continue; }
        if (t != e.text) { e.text = t; any = true; }
    }
    if (any) { scheduleSave(); touch(); }
}

void RecentesFeed::scheduleSave()
{
    m_dirty = true;
    m_save->start();
}

void RecentesFeed::load()
{
    if (m_root.isEmpty()) return;
    QFile f(QDir::cleanPath(m_root + QStringLiteral("/recentes.json")));
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    for (const auto& v : root.value(QStringLiteral("entries")).toArray()) {
        const QJsonObject o = v.toObject();
        Entry e;
        e.kind   = o.value(QStringLiteral("kind")).toString();
        e.id     = o.value(QStringLiteral("id")).toString();
        e.docKey = o.value(QStringLiteral("ref")).toString();
        e.text   = o.value(QStringLiteral("text")).toString();
        e.at     = o.value(QStringLiteral("at")).toVariant().toLongLong();
        if (!e.kind.isEmpty() && !e.id.isEmpty() && e.at > 0) m_log.append(e);
    }
}

void RecentesFeed::flush()
{
    m_save->stop();
    if (!m_dirty || m_root.isEmpty()) return;
    m_dirty = false;
    QJsonArray arr;
    for (const Entry& e : m_log) {
        QJsonObject o;
        o.insert(QStringLiteral("kind"), e.kind);
        o.insert(QStringLiteral("id"), e.id);
        if (!e.docKey.isEmpty()) o.insert(QStringLiteral("ref"), e.docKey);
        o.insert(QStringLiteral("text"), oneLine(e.text));
        o.insert(QStringLiteral("at"), e.at);
        arr.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("entries"), arr);
    QSaveFile f(QDir::cleanPath(m_root + QStringLiteral("/recentes.json")));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    f.commit();
}

QVector<RecentItem> RecentesFeed::items(int limit) const
{
    QVector<RecentItem> out;
    auto add = [&out](const QString& kind, const QString& id, const QString& docKey, const QString& text,
                      const QString& where, qint64 at, bool quote = false) {
        if (at <= 0) return;   // marcador de antes de o app gravar a data
        RecentItem r;
        r.kind = kind; r.id = id; r.docKey = docKey;
        r.text = oneLine(text); r.where = where; r.at = at; r.quote = quote;
        out.append(r);
    };

    if (markers) {
        const auto& all = markers->allEntries();
        for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
            const QString where = docLabel ? docLabel(it.key()) : QString();
            for (const MarkerStore::Entry& e : it.value()) {
                if (e.comment.trimmed().isEmpty())
                    add(QStringLiteral("marker"), e.id, it.key(), e.text, where, e.createdAt, true);
                else
                    add(QStringLiteral("comment"), e.id, it.key(), e.comment, where, e.createdAt);
            }
        }
    }
    if (notes)
        for (const NotesStore::Note& n : notes->notes()) {
            const QString t = n.title.trimmed().isEmpty() ? n.text
                            : n.text.trimmed().isEmpty() ? n.title : n.title.trimmed() + QStringLiteral(": ") + n.text;
            add(QStringLiteral("note"), n.id, QString(), t, tr("Pensário"), qMax(n.createdAt, n.updatedAt));
        }
    if (memories)
        for (const MemoriesStore::Memory& m : memories->memories())
            add(QStringLiteral("memory"), m.id, QString(), m.name.trimmed().isEmpty() ? m.text : m.name,
                m.sourceLabel, m.createdAt, m.name.trimmed().isEmpty());
    // Os diálogos ficam de fora (pedido do Pe, 12/12/2026): enchiam a lista e
    // afogavam o resto. Eles têm o painel deles.
    if (ganchos)
        for (const GanchoStore::Gancho& g : ganchos->ganchos())
            add(QStringLiteral("gancho"), g.id, QString(), g.name.trimmed().isEmpty() ? g.plant.text : g.name,
                chapterLabel ? chapterLabel(g.plant.chapterId) : QString(), qMax(g.createdAt, g.pay.at));
    if (reminders)
        for (const Reminder& r : reminders->all())
            add(QStringLiteral("reminder"), r.id, QString(), r.text,
                r.completedAt > 0 ? tr("Concluído") : tr("Em aberto"), qMax(r.createdAt, r.completedAt));
    if (glossary)
        for (const GlossaryStore::Entry& g : glossary->entries())
            add(QStringLiteral("glossary"), g.id, QString(),
                g.definition.trimmed().isEmpty() ? g.term : g.term + QStringLiteral(": ") + g.definition,
                tr("Glossário"), g.addedAt);
    // Criador de Mundos: tudo lá já tem data.
    const QString criador = tr("Criador de Mundos");
    auto named = [](const QString& n) { return n.trimmed().isEmpty() ? tr("Sem nome") : n; };
    if (places)
        for (const auto& t : places->territorios())
            add(QStringLiteral("place"), t.id, QString(), named(t.name), criador, t.createdAt);
    if (systems)
        for (const auto& y : systems->systems())
            add(QStringLiteral("system"), y.id, QString(), named(y.name), criador, y.createdAt);
    if (world)
        for (const auto kind : { WorldStore::Kind::Faction, WorldStore::Kind::Species,
                                 WorldStore::Kind::Religion, WorldStore::Kind::Language })
            for (const auto& w : world->entities(kind))
                add(WorldStore::kindId(kind), w.id, QString(), named(w.name), criador, w.createdAt);

    // Documento que é ficha sai como ficha; o diário antigo guardava a ficha em si.
    struct DocAt { const DrawerItem* item; const Drawer* drawer; };
    QHash<QString, DocAt> docs;
    QSet<QString> sheetsShown;
    if (project)
        for (const Drawer& d : project->drawers())
            for (const DrawerItem& it : d.items) docs.insert(it.id, { &it, &d });
    for (const Entry& e : m_log)
        if (e.kind == QStringLiteral("doc") && docs.contains(e.id)) sheetsShown.insert(docs.value(e.id).item->elementId);

    for (const Entry& e : m_log) {
        if (e.kind == QStringLiteral("doc")) {
            const auto it = docs.constFind(e.id);
            if (it == docs.constEnd()) continue;
            const bool sheet = !it->item->elementType.isEmpty() || !it->item->elementId.isEmpty();
            add(sheet ? QStringLiteral("element") : e.kind, sheet && !it->item->elementId.isEmpty() ? it->item->elementId : e.id,
                QString(), it->item->title.trimmed().isEmpty() ? tr("Documento sem título") : it->item->title,
                it->drawer->title, e.at);
        } else if (e.kind == QStringLiteral("book")) {
            const Manuscript* m = project ? project->findManuscript(e.id) : nullptr;
            if (m) add(e.kind, e.id, QString(), project->manuscriptEffectiveTitle(e.id), QString(), e.at);
        } else if (e.kind == QStringLiteral("chapter")) {
            const Chapter* c = project ? project->findChapter(e.id) : nullptr;
            if (!c) continue;
            const QString label = project->chapterDisplayLabel(*c);
            const bool titled = !c->title.trimmed().isEmpty();
            add(project->isScreenplay() ? QStringLiteral("sequence") : e.kind, e.id, QString(), titled ? c->title : label,
                titled ? label : project->manuscriptEffectiveTitle(c->manuscriptId), e.at);
        } else if (e.kind == QStringLiteral("scene")) {
            if (!project) continue;
            for (const Chapter& c : project->chapters())
                for (int i = 0; i < c.scenes.size(); ++i)
                    if (c.scenes.at(i).id == e.id)
                        add(e.kind, e.id, QString(), c.scenes.at(i).title.trimmed().isEmpty() ? tr("Cena %1").arg(i + 1) : c.scenes.at(i).title,
                            c.title.trimmed().isEmpty() ? project->chapterDisplayLabel(c) : c.title, e.at);
        } else if (e.kind == QStringLiteral("element")) {
            if (sheetsShown.contains(e.id)) continue;
            const Element* el = elements ? elements->findElement(e.id) : nullptr;
            if (!el) continue;   // ficha apagada
            const QString where = el->type == QStringLiteral("character") ? tr("Personagens")
                                : el->type == QStringLiteral("setting") ? tr("Cenários")
                                : el->type == QStringLiteral("object")  ? tr("Objetos") : tr("Fichas");
            add(e.kind, e.id, QString(), el->name, where, e.at);
        } else if (e.kind == QStringLiteral("event")) {
            add(e.kind, e.id, QString(), e.text.trimmed().isEmpty() ? tr("Evento sem título") : e.text, tr("Timeline"), e.at);
        } else if (e.kind == QStringLiteral("lousa")) {
            add(e.kind, e.id, e.docKey, e.text.trimmed().isEmpty() ? tr("Post-it em branco") : e.text, tr("Lousa"), e.at);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const RecentItem& a, const RecentItem& b) { return a.at > b.at; });
    if (limit > 0 && out.size() > limit) out.resize(limit);
    return out;
}
