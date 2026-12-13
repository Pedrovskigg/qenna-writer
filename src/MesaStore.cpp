#include "MesaStore.h"

#include "LousaCardIO.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace {

QJsonObject itemToJson(const MesaItem& m)
{
    QJsonObject o = LousaCardIO::toJson(m.card);
    o.insert(QStringLiteral("fx"), m.fx);
    o.insert(QStringLiteral("fy"), m.fy);
    if (m.origin.isValid()) {
        QJsonObject f;
        f.insert(QStringLiteral("kind"), m.origin.kind);
        f.insert(QStringLiteral("id"), m.origin.id);
        f.insert(QStringLiteral("docKey"), m.origin.docKey);
        f.insert(QStringLiteral("text"), m.origin.text);
        f.insert(QStringLiteral("where"), m.origin.where);
        o.insert(QStringLiteral("from"), f);
    }
    if (m.layer > 0) o.insert(QStringLiteral("layer"), m.layer);
    if (m.trashedAt > 0) o.insert(QStringLiteral("trashedAt"), m.trashedAt);
    return o;
}

MesaItem itemFromJson(const QJsonObject& o, bool everywhere)
{
    MesaItem m;
    m.card = LousaCardIO::fromJson(o);
    m.fx = o.value(QStringLiteral("fx")).toDouble(0.1);
    m.fy = o.value(QStringLiteral("fy")).toDouble(0.1);
    m.everywhere = everywhere;
    m.layer = o.value(QStringLiteral("layer")).toInt();
    m.trashedAt = o.value(QStringLiteral("trashedAt")).toVariant().toLongLong();
    const QJsonObject f = o.value(QStringLiteral("from")).toObject();
    if (!f.isEmpty()) {
        m.origin.kind   = f.value(QStringLiteral("kind")).toString();
        m.origin.id     = f.value(QStringLiteral("id")).toString();
        m.origin.docKey = f.value(QStringLiteral("docKey")).toString();
        m.origin.text   = f.value(QStringLiteral("text")).toString();
        m.origin.where  = f.value(QStringLiteral("where")).toString();
    }
    return m;
}

bool sameItem(const MesaItem& a, const MesaItem& b)
{
    const CanvasCard& x = a.card;
    const CanvasCard& y = b.card;
    return x.id == y.id && a.everywhere == b.everywhere && a.trashedAt == b.trashedAt
        && qAbs(a.fx - b.fx) < 1e-6 && qAbs(a.fy - b.fy) < 1e-6
        && x.type == y.type && x.title == y.title && x.description == y.description
        && x.color == y.color && x.shape == y.shape && x.fastener == y.fastener && x.frame == y.frame
        && qAbs(x.width - y.width) < 0.01 && qAbs(x.height - y.height) < 0.01
        && x.content == y.content
        // giro, adesivo e texto solto (13/12)
        && qAbs(x.rotation - y.rotation) < 0.01 && x.flipX == y.flipX && x.flipY == y.flipY
        && x.outline == y.outline && x.locked == y.locked   // z não: a ordem do monte é a da lista
        && x.fontSize == y.fontSize && x.bold == y.bold && x.italic == y.italic
        && x.fontFamily == y.fontFamily && qAbs(x.wrapWidth - y.wrapWidth) < 0.01;
}

bool sameList(const QVector<MesaItem>& a, const QVector<MesaItem>& b)
{
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i)
        if (!sameItem(a[i], b[i])) return false;
    return true;
}

} // namespace

bool MesaState::sameAs(const MesaState& o) const
{
    return sameList(items, o.items) && sameList(trash, o.trash);
}

void MesaStore::setProjectRoot(const QString& root)
{
    m_root = root;
    m_rawProject.clear();
    m_rawGlobal.clear();
}

QString MesaStore::projectPath() const
{
    return m_root.isEmpty() ? QString() : QDir::cleanPath(m_root + QStringLiteral("/mesa.json"));
}

QString MesaStore::globalPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir::cleanPath(dir + QStringLiteral("/mesa-global.json"));
}

bool MesaStore::readFile(const QString& path, bool everywhere, MesaState* out, QByteArray* raw)
{
    raw->clear();
    if (path.isEmpty()) return true;
    QFile f(path);
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray data = f.readAll();
    f.close();
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        // Arquivo quebrado (queda de luz no meio da gravação): guarda uma cópia
        // antes que a próxima gravação passe por cima dele.
        if (!data.isEmpty())
            QFile::copy(path, path + QStringLiteral(".quebrado-")
                              + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
        return true;
    }
    const QJsonObject root = doc.object();
    for (const auto& v : root.value(QStringLiteral("notes")).toArray()) {
        const MesaItem m = itemFromJson(v.toObject(), everywhere);
        if (!m.card.id.isEmpty()) out->items.append(m);
    }
    for (const auto& v : root.value(QStringLiteral("trash")).toArray()) {
        const MesaItem m = itemFromJson(v.toObject(), everywhere);
        if (!m.card.id.isEmpty()) out->trash.append(m);
    }
    *raw = data;
    return true;
}

void MesaStore::writeFile(const QString& path, const MesaState& state, bool everywhere, QByteArray* raw)
{
    if (path.isEmpty()) return;
    QJsonArray notes, trash;
    for (const MesaItem& m : state.items)
        if (m.everywhere == everywhere) notes.append(itemToJson(m));
    for (const MesaItem& m : state.trash)
        if (m.everywhere == everywhere) trash.append(itemToJson(m));
    if (notes.isEmpty() && trash.isEmpty() && raw->isEmpty() && !QFileInfo::exists(path)) return;
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("notes"), notes);
    root.insert(QStringLiteral("trash"), trash);
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (data == *raw) return;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write(data);
    if (f.commit()) *raw = data;
}

MesaState MesaStore::load()
{
    MesaState st;
    m_projectOk = readFile(projectPath(), false, &st, &m_rawProject);
    m_globalOk = readFile(globalPath(), true, &st, &m_rawGlobal);
    std::stable_sort(st.items.begin(), st.items.end(),
                     [](const MesaItem& a, const MesaItem& b) { return a.layer < b.layer; });
    return st;
}

void MesaStore::save(const MesaState& in)
{
    if (m_root.isEmpty()) return;
    MesaState state = in;
    for (int i = 0; i < state.items.size(); ++i) state.items[i].layer = i + 1;
    if (m_projectOk) writeFile(projectPath(), state, false, &m_rawProject);
    if (m_globalOk) writeFile(globalPath(), state, true, &m_rawGlobal);
}
