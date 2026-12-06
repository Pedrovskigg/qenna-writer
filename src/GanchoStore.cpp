#include "GanchoStore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

namespace {

QString stateId(GanchoStore::State s)
{
    switch (s) {
    case GanchoStore::State::Paid:  return QStringLiteral("paid");
    case GanchoStore::State::Decoy: return QStringLiteral("decoy");
    case GanchoStore::State::Open:  break;
    }
    return QStringLiteral("open");
}

GanchoStore::State stateFromId(const QString& id)
{
    if (id == QLatin1String("paid")) return GanchoStore::State::Paid;
    if (id == QLatin1String("decoy")) return GanchoStore::State::Decoy;
    return GanchoStore::State::Open;
}

QJsonObject passageToJson(const GanchoStore::Passage& p)
{
    QJsonObject o;
    o.insert(QStringLiteral("text"), p.text);
    o.insert(QStringLiteral("sourceType"), p.sourceType);
    o.insert(QStringLiteral("manuscriptId"), p.manuscriptId);
    o.insert(QStringLiteral("chapterId"), p.chapterId);
    if (p.sceneIndex >= 0) o.insert(QStringLiteral("sceneIndex"), p.sceneIndex);
    if (p.at > 0) o.insert(QStringLiteral("at"), p.at);
    return o;
}

GanchoStore::Passage passageFromJson(const QJsonObject& o)
{
    GanchoStore::Passage p;
    p.text = o.value(QStringLiteral("text")).toString();
    p.sourceType = o.value(QStringLiteral("sourceType")).toString();
    p.manuscriptId = o.value(QStringLiteral("manuscriptId")).toString();
    p.chapterId = o.value(QStringLiteral("chapterId")).toString();
    p.sceneIndex = o.value(QStringLiteral("sceneIndex")).toInt(-1);
    p.at = o.value(QStringLiteral("at")).toVariant().toLongLong();
    return p;
}

GanchoStore::Passage stamped(GanchoStore::Passage p)
{
    if (p.at <= 0) p.at = QDateTime::currentMSecsSinceEpoch();
    return p;
}

} // namespace

GanchoStore::GanchoStore(QObject* parent)
    : QObject(parent)
{
}

void GanchoStore::setProjectRoot(const QString& root)
{
    if (m_root == root) return;
    m_root = root;
    m_ganchos.clear();
}

QString GanchoStore::sidecarPath() const
{
    if (m_root.isEmpty()) return QString();
    return QDir::cleanPath(m_root + QStringLiteral("/ganchos.json"));
}

bool GanchoStore::load()
{
    m_ganchos.clear();
    const QString path = sidecarPath();
    if (path.isEmpty()) { emit changed(); return false; }
    QFile f(path);
    if (!f.exists()) { emit changed(); return true; }
    if (!f.open(QIODevice::ReadOnly)) { emit changed(); return false; }
    const QByteArray data = f.readAll();
    f.close();

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        // Arquivo ilegível (queda de luz no meio da gravação, edição à mão):
        // guarda de lado em vez de gravar a lista vazia por cima dele.
        const QString aside = path + QStringLiteral(".ilegivel-")
            + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
        QFile::rename(path, aside);
        emit changed();
        return false;
    }

    for (const QJsonValue& v : doc.object().value(QStringLiteral("ganchos")).toArray()) {
        const QJsonObject o = v.toObject();
        Gancho g;
        g.id = o.value(QStringLiteral("id")).toString();
        if (g.id.isEmpty()) continue;
        g.name = o.value(QStringLiteral("name")).toString();
        g.state = stateFromId(o.value(QStringLiteral("state")).toString());
        g.plant = passageFromJson(o.value(QStringLiteral("plant")).toObject());
        g.pay = passageFromJson(o.value(QStringLiteral("pay")).toObject());
        for (const QJsonValue& e : o.value(QStringLiteral("echoes")).toArray())
            g.echoes.append(passageFromJson(e.toObject()));
        g.createdAt = o.value(QStringLiteral("createdAt")).toVariant().toLongLong();
        g.dueIn = qMax(0, o.value(QStringLiteral("dueIn")).toInt(0));
        g.warned = o.value(QStringLiteral("warned")).toBool(false);
        // Cumprido sem trecho de cumprimento não se sustenta: volta pra aberto.
        if (g.state == State::Paid && !g.pay.isValid()) g.state = State::Open;
        m_ganchos.append(g);
    }
    emit changed();
    return true;
}

bool GanchoStore::save() const
{
    const QString path = sidecarPath();
    if (path.isEmpty()) return false;

    QJsonArray arr;
    for (const Gancho& g : m_ganchos) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), g.id);
        o.insert(QStringLiteral("name"), g.name);
        o.insert(QStringLiteral("state"), stateId(g.state));
        o.insert(QStringLiteral("plant"), passageToJson(g.plant));
        if (g.pay.isValid()) o.insert(QStringLiteral("pay"), passageToJson(g.pay));
        if (!g.echoes.isEmpty()) {
            QJsonArray ea;
            for (const Passage& e : g.echoes) ea.append(passageToJson(e));
            o.insert(QStringLiteral("echoes"), ea);
        }
        if (g.createdAt > 0) o.insert(QStringLiteral("createdAt"), g.createdAt);
        if (g.dueIn > 0) o.insert(QStringLiteral("dueIn"), g.dueIn);
        if (g.warned) o.insert(QStringLiteral("warned"), true);
        arr.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("ganchos"), arr);

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

const GanchoStore::Gancho* GanchoStore::find(const QString& id) const
{
    for (const Gancho& g : m_ganchos)
        if (g.id == id) return &g;
    return nullptr;
}

GanchoStore::Gancho* GanchoStore::findMutable(const QString& id)
{
    for (Gancho& g : m_ganchos)
        if (g.id == id) return &g;
    return nullptr;
}

void GanchoStore::commit()
{
    save();
    emit changed();
}

QString GanchoStore::add(const QString& name, const Passage& plant, int dueIn)
{
    if (!plant.isValid()) return QString();
    Gancho g;
    g.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    g.name = name.trimmed();
    g.plant = stamped(plant);
    g.createdAt = g.plant.at;
    g.dueIn = qMax(0, dueIn);
    m_ganchos.append(g);
    commit();
    return g.id;
}

bool GanchoStore::fulfill(const QString& id, const Passage& pay)
{
    Gancho* g = findMutable(id);
    if (!g || !pay.isValid()) return false;
    g->pay = stamped(pay);
    g->state = State::Paid;
    commit();
    return true;
}

bool GanchoStore::addEcho(const QString& id, const Passage& echo)
{
    Gancho* g = findMutable(id);
    if (!g || !echo.isValid() || g->state != State::Paid) return false;
    g->echoes.append(stamped(echo));
    commit();
    return true;
}

bool GanchoStore::setDecoy(const QString& id, bool decoy)
{
    Gancho* g = findMutable(id);
    if (!g) return false;
    if (decoy) {
        if (g->state == State::Decoy) return false;
        g->state = State::Decoy;
        g->pay = Passage();
        g->echoes.clear();
    } else {
        if (g->state != State::Decoy) return false;
        g->state = State::Open;
    }
    commit();
    return true;
}

bool GanchoStore::reopen(const QString& id)
{
    Gancho* g = findMutable(id);
    if (!g || g->state == State::Open) return false;
    g->state = State::Open;
    g->pay = Passage();
    g->echoes.clear();
    g->warned = false;
    commit();
    return true;
}

bool GanchoStore::setDueIn(const QString& id, int chapters)
{
    Gancho* g = findMutable(id);
    chapters = qMax(0, chapters);
    if (!g || g->dueIn == chapters) return false;
    g->dueIn = chapters;
    g->warned = false;
    commit();
    return true;
}

bool GanchoStore::markWarned(const QString& id)
{
    Gancho* g = findMutable(id);
    if (!g || g->warned) return false;
    g->warned = true;
    commit();
    return true;
}

bool GanchoStore::rename(const QString& id, const QString& name)
{
    Gancho* g = findMutable(id);
    const QString n = name.trimmed();
    if (!g || n.isEmpty() || g->name == n) return false;
    g->name = n;
    commit();
    return true;
}

bool GanchoStore::remove(const QString& id)
{
    for (int i = 0; i < m_ganchos.size(); ++i) {
        if (m_ganchos.at(i).id != id) continue;
        m_ganchos.removeAt(i);
        commit();
        return true;
    }
    return false;
}

int GanchoStore::replaceInTexts(const QVector<QPair<QString, QString>>& terms)
{
    if (terms.isEmpty() || m_ganchos.isEmpty()) return 0;
    QVector<QPair<QRegularExpression, QString>> compiled;
    for (const auto& t : terms) {
        if (t.first.isEmpty() || t.first == t.second) continue;
        compiled.append({ QRegularExpression(
                              QStringLiteral("(?<![\\p{L}\\p{N}_])%1(?![\\p{L}\\p{N}_])")
                                  .arg(QRegularExpression::escape(t.first)),
                              QRegularExpression::UseUnicodePropertiesOption),
                          t.second });
    }
    if (compiled.isEmpty()) return 0;

    int touched = 0;
    auto fix = [&](QString& s) {
        const QString before = s;
        for (const auto& c : compiled) s.replace(c.first, c.second);
        return s != before;
    };
    for (Gancho& g : m_ganchos) {
        bool any = fix(g.plant.text);
        any = fix(g.pay.text) || any;
        for (Passage& e : g.echoes) any = fix(e.text) || any;
        if (any) ++touched;
    }
    if (touched > 0) commit();
    return touched;
}

int GanchoStore::openCount() const
{
    int n = 0;
    for (const Gancho& g : m_ganchos)
        if (g.state == State::Open) ++n;
    return n;
}
