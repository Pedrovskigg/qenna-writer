#include "LousaCardIO.h"

#include <QBuffer>
#include <QImage>
#include <QPainter>

namespace LousaCardIO {

CanvasCard fromJson(const QJsonObject& o)
{
    CanvasCard c;
    c.id      = o.value(QStringLiteral("id")).toString();
    c.type    = o.value(QStringLiteral("type")).toString(QStringLiteral("note"));
    c.x       = o.value(QStringLiteral("x")).toDouble();
    c.y       = o.value(QStringLiteral("y")).toDouble();
    c.width   = o.value(QStringLiteral("width")).toDouble(200);
    c.height  = o.value(QStringLiteral("height")).toDouble(160);
    c.title   = o.value(QStringLiteral("title")).toString();
    c.content = o.value(QStringLiteral("content")).toString();
    c.color   = QColor(o.value(QStringLiteral("color")).toString(QStringLiteral("#ffd060")));
    if (!c.color.isValid()) c.color = QColor(QStringLiteral("#ffd060"));
    c.description     = o.value(QStringLiteral("description")).toString();
    c.photoDataUrl    = o.value(QStringLiteral("photoDataUrl")).toString();
    c.linkedItemId    = o.value(QStringLiteral("linkedItemId")).toString();
    c.linkedDrawerKey = o.value(QStringLiteral("linkedDrawerName")).toString();
    c.fontSize        = o.value(QStringLiteral("fontSize")).toInt(0);
    c.bold            = o.value(QStringLiteral("bold")).toBool(false);
    c.italic          = o.value(QStringLiteral("italic")).toBool(false);
    c.rotation        = o.value(QStringLiteral("rotation")).toDouble(0.0);
    c.fontFamily      = o.value(QStringLiteral("fontFamily")).toString();
    c.wrapWidth       = o.value(QStringLiteral("wrapWidth")).toDouble(0.0);
    c.shape           = o.value(QStringLiteral("shape")).toString();
    c.fastener        = o.value(QStringLiteral("fastener")).toString();
    c.frame           = o.value(QStringLiteral("frame")).toString();
    c.flipX           = o.value(QStringLiteral("flipX")).toBool(false);
    c.flipY           = o.value(QStringLiteral("flipY")).toBool(false);
    c.outline         = o.value(QStringLiteral("outline")).toString();
    c.baseWidth       = o.value(QStringLiteral("baseWidth")).toDouble(0.0);
    c.z               = o.value(QStringLiteral("z")).toDouble(1.0);
    c.locked          = o.value(QStringLiteral("locked")).toBool(false);
    return c;
}

QJsonObject toJson(const CanvasCard& c)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"),              c.id);
    o.insert(QStringLiteral("type"),            c.type);
    o.insert(QStringLiteral("x"),               c.x);
    o.insert(QStringLiteral("y"),               c.y);
    o.insert(QStringLiteral("width"),           c.width);
    o.insert(QStringLiteral("height"),          c.height);
    o.insert(QStringLiteral("title"),           c.title);
    // Documento, capítulo e personagem: o texto vem do projeto ao abrir.
    const bool linked = c.type == QStringLiteral("doc") || c.type == QStringLiteral("chapter")
                     || c.type == QStringLiteral("character");
    o.insert(QStringLiteral("content"),         linked ? QString() : c.content);
    o.insert(QStringLiteral("color"),           c.color.name());
    o.insert(QStringLiteral("description"),   c.description);
    o.insert(QStringLiteral("photoDataUrl"), c.photoDataUrl);
    o.insert(QStringLiteral("linkedItemId"),    c.linkedItemId);
    o.insert(QStringLiteral("linkedDrawerName"), c.linkedDrawerKey);
    if (c.fontSize > 0) o.insert(QStringLiteral("fontSize"), c.fontSize);
    if (c.bold)         o.insert(QStringLiteral("bold"),   true);
    if (c.italic)       o.insert(QStringLiteral("italic"), true);
    if (!qFuzzyIsNull(c.rotation)) o.insert(QStringLiteral("rotation"), c.rotation);
    if (!c.fontFamily.isEmpty()) o.insert(QStringLiteral("fontFamily"), c.fontFamily);
    if (c.wrapWidth > 0) o.insert(QStringLiteral("wrapWidth"), c.wrapWidth);
    if (!c.shape.isEmpty())    o.insert(QStringLiteral("shape"), c.shape);
    if (!c.fastener.isEmpty()) o.insert(QStringLiteral("fastener"), c.fastener);
    if (!c.frame.isEmpty())    o.insert(QStringLiteral("frame"), c.frame);
    if (c.type == QStringLiteral("sticker")) {
        if (c.flipX) o.insert(QStringLiteral("flipX"), true);
        if (c.flipY) o.insert(QStringLiteral("flipY"), true);
        if (!c.outline.isEmpty()) o.insert(QStringLiteral("outline"), c.outline);
        o.insert(QStringLiteral("baseWidth"), c.baseWidth);
        o.insert(QStringLiteral("z"), c.z);
    }
    if (c.locked) o.insert(QStringLiteral("locked"), true);
    return o;
}

QString encodePhoto(const QImage& src, QSize* used)
{
    if (src.isNull()) return QString();
    QImage img = src;
    if (img.width() > 900 || img.height() > 900)
        img = img.scaled(900, 900, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (img.hasAlphaChannel()) {
        // JPEG não tem transparência: o que for transparente vira papel claro, não preto.
        QImage flat(img.size(), QImage::Format_RGB32);
        flat.fill(QColor(0xf3, 0xef, 0xe6));
        QPainter fp(&flat);
        fp.drawImage(0, 0, img);
        fp.end();
        img = flat;
    }
    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 82);
    if (used) *used = img.size();
    return QString::fromLatin1(ba.toBase64());
}

} // namespace LousaCardIO
