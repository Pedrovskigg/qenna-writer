#include "RecentesFeed.h"

#include "DialogueStore.h"
#include "ElementsStore.h"
#include "GanchoStore.h"
#include "GlossaryStore.h"
#include "MarkerStore.h"
#include "MemoriesStore.h"
#include "NotesStore.h"
#include "RemindersStore.h"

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
}

void RecentesFeed::connectStores()
{
    if (markers)   connect(markers,   &MarkerStore::markersChanged, this, &RecentesFeed::touch);
    if (notes)     connect(notes,     &NotesStore::notesChanged,    this, &RecentesFeed::touch);
    if (memories)  connect(memories,  &MemoriesStore::changed,      this, &RecentesFeed::touch);
    if (dialogues) connect(dialogues, &DialogueStore::changed,      this, &RecentesFeed::touch);
    if (ganchos)   connect(ganchos,   &GanchoStore::changed,        this, &RecentesFeed::touch);
    if (reminders) connect(reminders, &RemindersStore::changed,     this, &RecentesFeed::touch);
    if (glossary)  connect(glossary,  &GlossaryStore::changed,      this, &RecentesFeed::touch);
    if (elements)  connect(elements,  &ElementsStore::changed,      this, &RecentesFeed::syncElements);
}

void RecentesFeed::touch() { m_touch->start(); }

void RecentesFeed::setProjectRoot(const QString& root)
{
    flush();
    m_root = root;
    m_log.clear();
    m_knownElements.clear();
    m_elementsReady = false;
    load();
    // As fichas que já existem são a linha de partida: só conta como nova a que
    // nascer daqui pra frente.
    if (elements && !root.isEmpty()) {
        for (const Element& e : elements->elements()) m_knownElements.insert(e.id);
        m_elementsReady = true;
    }
    touch();
}

void RecentesFeed::syncElements()
{
    if (!elements || !m_elementsReady) return;
    QSet<QString> now;
    QVector<Element> fresh;
    for (const Element& e : elements->elements()) {
        now.insert(e.id);
        if (!m_knownElements.contains(e.id)) fresh.append(e);
    }
    // Muitas de uma vez = o arquivo foi recarregado ou importado, não é trabalho de agora.
    if (fresh.size() <= 4)
        for (const Element& e : fresh) log({ QStringLiteral("element"), e.id, e.type, e.name, 0 });
    m_knownElements = now;
    touch();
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
    if (dialogues)
        for (const DialogueStore::Dialogue& d : dialogues->dialogues()) {
            // As falas que o motor acha sozinho são centenas: aqui só as que a
            // pessoa guardou à mão.
            if (!d.isManual()) continue;
            QString who = d.extraLabel;
            if (!d.characterId.isEmpty() && elements)
                if (const Element* e = elements->findElement(d.characterId)) who = e->name;
            add(QStringLiteral("dialogue"), d.id, QString(), d.spokenText(),
                who.isEmpty() ? d.sourceLabel : QStringLiteral("%1, %2").arg(who, d.sourceLabel), d.createdAt, true);
        }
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
    for (const Entry& e : m_log) {
        if (e.kind == QStringLiteral("element")) {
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
