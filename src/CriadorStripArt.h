#pragma once

// O que os dois arquivos da faixa (CriadorStrip.cpp e CriadorStripNear.cpp) usam pra desenhar.

#include "galaxy/GalaxyCore.h"

#include <QColor>
#include <QFontDatabase>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QString>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>

namespace strip {
inline const QColor HOT(0xf3, 0xb3, 0x9b), ACC(0xd9, 0x77, 0x57), INK(0xec, 0xe9, 0xe1);
inline QColor al(QColor c, double a) { c.setAlphaF(float(std::clamp(a, 0.0, 1.0))); return c; }
inline QColor cream(double a) { return al(QColor(236, 233, 225), a); }
inline QColor soft() { return cream(.86); }
inline double ease(double k) { return k < .5 ? 4 * k * k * k : 1 - std::pow(-2 * k + 2, 3) / 2; }
inline double cl01(double v) { return std::clamp(v, 0.0, 1.0); }
inline uint32_t hashOf(const QString& s)
{
    uint32_t h = 2166136261u;
    for (const QChar c : s) { h ^= c.unicode(); h *= 16777619u; }
    return h ^ (h >> 15);
}
inline galaxy::V3 unit(double x, double y, double z) { const double n = std::sqrt(x * x + y * y + z * z); return { x / n, y / n, z / n }; }
inline const QString& serifFamily()
{
    static const QString f = QFontDatabase::hasFamily(QStringLiteral("Alegreya")) ? QStringLiteral("Alegreya") : QStringLiteral("Georgia");
    return f;
}
double sizeOf(galaxy::Type t);

// um traço de SVG (o atributo d, numa caixa de 24), já colorido
inline QImage svgStroke(const char* d, double px, const QColor& c, double dpr)
{
    static QHash<QString, QImage> cache;
    const QString k = QStringLiteral("%1|%2|%3|%4").arg(QLatin1String(d)).arg(px).arg(c.rgba()).arg(dpr);
    const auto it = cache.constFind(k);
    if (it != cache.constEnd()) return it.value();
    QImage img((QSizeF(px, px) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" + c.name().toLatin1()
                           + "' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'><path d='" + QByteArray(d) + "'/></svg>";
    QSvgRenderer r(svg);
    { QPainter p(&img); r.render(&p); }
    img.setDevicePixelRatio(dpr);
    cache.insert(k, img);
    return img;
}
// ícones de traço, numa caixa de 24
enum class Glyph { Open, Close, Page, Edit, Brush };
inline void glyph(QPainter& p, Glyph g, const QPointF& topLeft, double px, const QColor& c)
{
    QPainterPath k;
    switch (g) {
    case Glyph::Open:
        k.moveTo(15, 3); k.lineTo(21, 3); k.lineTo(21, 9); k.moveTo(21, 3); k.lineTo(14, 10);
        k.moveTo(9, 21); k.lineTo(3, 21); k.lineTo(3, 15); k.moveTo(3, 21); k.lineTo(10, 14);
        break;
    case Glyph::Close:
        k.moveTo(9, 3); k.lineTo(9, 9); k.lineTo(3, 9); k.moveTo(3, 3); k.lineTo(9, 9);
        k.moveTo(15, 21); k.lineTo(15, 15); k.lineTo(21, 15); k.moveTo(21, 21); k.lineTo(15, 15);
        break;
    case Glyph::Page:
        k.moveTo(6, 3); k.lineTo(15, 3); k.lineTo(19, 7); k.lineTo(19, 21); k.lineTo(6, 21); k.closeSubpath();
        k.moveTo(9, 9); k.lineTo(15, 9); k.moveTo(9, 13); k.lineTo(15, 13); k.moveTo(9, 17); k.lineTo(13, 17);
        break;
    case Glyph::Edit:
        k.moveTo(4, 20); k.lineTo(5, 16); k.lineTo(16, 5); k.lineTo(19, 8); k.lineTo(8, 19); k.closeSubpath();
        k.moveTo(14, 7); k.lineTo(17, 10);
        break;
    case Glyph::Brush:
        k.moveTo(14.5, 4.5); k.lineTo(19.5, 9.5); k.lineTo(11, 18); k.lineTo(6, 13); k.closeSubpath();
        k.moveTo(6, 13); k.cubicTo(4, 13.6, 3.4, 15.3, 3.2, 17.4); k.cubicTo(3.1, 18.4, 3.9, 20, 5.2, 20); k.cubicTo(8, 20, 10.4, 20, 11, 18);
        break;
    }
    p.save();
    p.translate(topLeft);
    p.scale(px / 24, px / 24);
    p.setPen(QPen(c, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(k);
    p.restore();
}
} // namespace strip
