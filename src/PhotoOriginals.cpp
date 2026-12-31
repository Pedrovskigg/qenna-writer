#include "PhotoOriginals.h"

#include "ProjectImages.h"
#include "ProjectStorage.h"
#include "QuickCover.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

QString g_root;

// A original é guardada menor que a da câmera, mas nunca a ponto de o recorte
// escolhido perder qualidade em relação à foto pronta (640, ver ImageCropDialog).
constexpr int kKeepSide = 1600;
constexpr int kPhotoSide = 640;

QString folder() { return ProjectImages::imagesDir(g_root) + QStringLiteral("/originais/"); }

QString hashOf(const QByteArray& bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Md5).toHex().left(20));
}

QString recipePath(const QString& photoDataUrl) { return folder() + hashOf(photoDataUrl.toLatin1()) + QStringLiteral(".json"); }
QString undoPath(const QString& type) { return folder() + QStringLiteral("antes-de-todos-%1.json").arg(type); }
QString lastLookPath() { return folder() + QStringLiteral("ultimo-visual.json"); }

QJsonObject lookToJson(const PhotoLook& l)
{
    return {
        { QStringLiteral("filter"), l.filter },
        { QStringLiteral("brightness"), l.brightness },
        { QStringLiteral("contrast"), l.contrast },
        { QStringLiteral("saturation"), l.saturation },
        { QStringLiteral("temperature"), l.temperature },
    };
}

PhotoLook lookFromJson(const QJsonObject& o)
{
    PhotoLook l;
    const QString f = o.value(QStringLiteral("filter")).toString();
    for (const QuickCover::Choice& c : QuickCover::filters())
        if (c.key == f) l.filter = f;
    l.brightness  = qBound(40, o.value(QStringLiteral("brightness")).toInt(100), 160);
    l.contrast    = qBound(40, o.value(QStringLiteral("contrast")).toInt(100), 180);
    l.saturation  = qBound(0, o.value(QStringLiteral("saturation")).toInt(100), 200);
    l.temperature = qBound(-100, o.value(QStringLiteral("temperature")).toInt(0), 100);
    return l;
}

QJsonObject readJson(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool writeJson(const QString& path, const QJsonObject& o)
{
    return ProjectStorage::writeBinary(path, QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString storeOriginal(const QImage& original, const QRectF& crop)
{
    const int side = qMax(original.width(), original.height());
    const qreal cropSide = qMax<qreal>(1.0, crop.isEmpty() ? qMin(original.width(), original.height())
                                                           : crop.width() * original.width());
    const qreal scale = qMin(1.0, qMax(qreal(kKeepSide) / side, qreal(kPhotoSide) / cropSide));
    const QImage kept = scale < 1.0
        ? original.scaled((QSizeF(original.size()) * scale).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation)
        : original;
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    if (!kept.save(&buf, "JPEG", 90)) return QString();
    const QString name = hashOf(bytes) + QStringLiteral(".jpg");
    const QString path = folder() + name;
    if (QFile::exists(path) || ProjectStorage::writeBinary(path, bytes)) return name;
    return QString();
}

} // namespace

QImage PhotoLook::apply(const QImage& img) const
{
    return QuickCover::filtered(img, filter, brightness, contrast, saturation, temperature);
}

namespace PhotoOriginals {

void setProjectRoot(const QString& root) { g_root = root; }

bool find(const QString& photoDataUrl, QImage* original, PhotoRecipe* recipe)
{
    if (g_root.isEmpty() || photoDataUrl.isEmpty()) return false;
    const QJsonObject o = readJson(recipePath(photoDataUrl));
    const QString source = o.value(QStringLiteral("source")).toString();
    if (source.isEmpty() || source.contains(QLatin1Char('/')) || source.contains(QLatin1Char('\\'))) return false;
    const QImage img(folder() + source);
    if (img.isNull()) return false;
    PhotoRecipe r;
    r.source = source;
    const QJsonArray c = o.value(QStringLiteral("crop")).toArray();
    if (c.size() == 4)
        r.crop = QRectF(c.at(0).toDouble(), c.at(1).toDouble(), c.at(2).toDouble(), c.at(3).toDouble())
                     .intersected(QRectF(0, 0, 1, 1));
    r.look = lookFromJson(o.value(QStringLiteral("look")).toObject());
    if (original) *original = img;
    if (recipe) *recipe = r;
    return true;
}

bool remember(const QString& photoDataUrl, const QImage& original, PhotoRecipe recipe)
{
    if (g_root.isEmpty() || photoDataUrl.isEmpty() || original.isNull()) return false;
    if (recipe.source.isEmpty()) recipe.source = storeOriginal(original, recipe.crop);
    if (recipe.source.isEmpty()) return false;
    return writeJson(recipePath(photoDataUrl), {
        { QStringLiteral("source"), recipe.source },
        { QStringLiteral("crop"), QJsonArray{ recipe.crop.x(), recipe.crop.y(), recipe.crop.width(), recipe.crop.height() } },
        { QStringLiteral("look"), lookToJson(recipe.look) },
    });
}

PhotoLook lastLook()
{
    if (g_root.isEmpty()) return {};
    return lookFromJson(readJson(lastLookPath()));
}

void setLastLook(const PhotoLook& look)
{
    if (g_root.isEmpty() || look.isPlain() || look == lastLook()) return;
    writeJson(lastLookPath(), lookToJson(look));
}

QString keyOf(const QString& photoDataUrl) { return hashOf(photoDataUrl.toLatin1()); }

bool saveUndo(const QString& elementType, const QList<Swap>& swaps)
{
    if (g_root.isEmpty()) return false;
    QJsonArray a;
    for (const Swap& s : swaps)
        a.append(QJsonObject{ { QStringLiteral("id"), s.elementId }, { QStringLiteral("before"), s.before },
                              { QStringLiteral("after"), keyOf(s.after) } });
    return writeJson(undoPath(elementType), { { QStringLiteral("photos"), a } });
}

QList<Swap> undoFor(const QString& elementType)
{
    QList<Swap> out;
    if (g_root.isEmpty()) return out;
    const QJsonArray a = readJson(undoPath(elementType)).value(QStringLiteral("photos")).toArray();
    for (const QJsonValue& v : a) {
        const QJsonObject o = v.toObject();
        out << Swap{ o.value(QStringLiteral("id")).toString(), o.value(QStringLiteral("before")).toString(),
                     o.value(QStringLiteral("after")).toString() };
    }
    return out;
}

void clearUndo(const QString& elementType)
{
    if (!g_root.isEmpty()) QFile::remove(undoPath(elementType));
}

} // namespace PhotoOriginals
