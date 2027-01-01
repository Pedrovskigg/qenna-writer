#include "QuickCover.h"
#include "AppPaths.h"

#include "BackgroundOverlay.h"
#include "CoverRings.h"
#include "CoverUtils.h"
#include "Theme.h"

#include <QBuffer>
#include <QConicalGradient>
#include <QCoreApplication>
#include <QDir>
#include <QFontMetricsF>
#include <QHash>
#include <QImageReader>
#include <QJsonArray>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextBoundaryFinder>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace QuickCover {

namespace {

// Sombra e brilho: no Lab (canvas) desfoque e distância eram em px da tela,
// numa capa de ~470px; aqui são no espaço da capa (720). O fator mantém o
// tamanho que o Pe aprovou.
constexpr qreal kFx = 1.4;

QString tl(const char* s) { return QCoreApplication::translate("QuickCover", s); }

// Mesma procura do Theme: ao lado do exe (instalado) e depois a pasta de dev.
QString imagesDir()
{
    const QString prod = appAssetsDir() + QStringLiteral("/theme-images");
    if (QDir(prod).exists()) return prod;
#ifdef DEV_ASSETS_DIR
    const QString dev = QString::fromUtf8(DEV_ASSETS_DIR) + QStringLiteral("/theme-images");
    if (QDir(dev).exists()) return dev;
#endif
    return QString();
}

// Corta no meio pra proporção pedida e reduz pra size (miniaturas).
QImage coverCrop(const QImage& src, const QSize& size)
{
    if (src.isNull() || size.isEmpty()) return QImage();
    const qreal want = qreal(size.width()) / size.height();
    QRect r = src.rect();
    if (qreal(r.width()) / r.height() > want) {
        const int w = qRound(r.height() * want);
        r = QRect((r.width() - w) / 2, 0, w, r.height());
    } else {
        const int h = qRound(r.width() / want);
        r = QRect(0, (r.height() - h) / 2, r.width(), h);
    }
    return src.copy(r).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

QString photoKey(const Spec& s)
{
    if (s.image == QLatin1String("custom"))
        return s.customImage.isEmpty() ? QString() : QStringLiteral("custom:") + QString::number(qHash(s.customImage));
    return s.image;
}

// A foto inteira (sem cortar: zoom e foco cortam depois), reduzida só até
// cobrir a capa de exportação (1600×2400). Decodificar a cada repintura
// travaria o arraste; guarda as últimas usadas.
QImage rawPhoto(const Spec& s)
{
    static QHash<QString, QImage> cache;
    static QStringList order;
    const QString key = photoKey(s);
    if (key.isEmpty()) return QImage();
    auto it = cache.find(key);
    if (it != cache.end()) return it.value();

    QImage raw;
    if (s.image == QLatin1String("custom")) {
        raw = CoverUtils::pixmapFromDataUrl(s.customImage).toImage();
    } else {
        QImageReader reader(imagesDir() + QLatin1Char('/') + s.image);
        reader.setAutoTransform(true);
        const QSize full = reader.size();
        if (full.isValid()) {
            const qreal sc = qMax(1600.0 / full.width(), 2400.0 / full.height());
            if (sc < 1.0) reader.setScaledSize((QSizeF(full) * sc).toSize());
        }
        raw = reader.read();
    }
    if (!raw.isNull()) {
        const qreal sc = qMax(1600.0 / raw.width(), 2400.0 / raw.height());
        if (sc < 0.999) raw = raw.scaled((QSizeF(raw.size()) * sc).toSize(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        raw = raw.convertToFormat(QImage::Format_RGB32);
    }
    cache.insert(key, raw);
    order << key;
    while (order.size() > 4) cache.remove(order.takeFirst());
    return raw;
}

QColor colorFrom(const QJsonValue& v, const QColor& fallback)
{
    const QColor c(v.toString());
    return c.isValid() ? c : fallback;
}

QString colorName(const QColor& c)
{
    return c.alpha() < 255 ? c.name(QColor::HexArgb) : c.name();
}

bool isLight(const QColor& c)
{
    return (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000 > 140;
}

bool hasFamily(const QString& f) { return bundledFamilies().contains(f); }

// ── filtros da foto (os do CSS: cada um é uma matriz de cor, em sequência) ──
struct Op { float m[3][4]; };

Op ident()
{
    Op o{};
    o.m[0][0] = o.m[1][1] = o.m[2][2] = 1;
    return o;
}
Op opGray(float a)
{
    a = qBound(0.0f, a, 1.0f);
    const float k = 1 - a;
    Op o{};
    o.m[0][0] = 0.2126f + 0.7874f * k; o.m[0][1] = 0.7152f - 0.7152f * k; o.m[0][2] = 0.0722f - 0.0722f * k;
    o.m[1][0] = 0.2126f - 0.2126f * k; o.m[1][1] = 0.7152f + 0.2848f * k; o.m[1][2] = 0.0722f - 0.0722f * k;
    o.m[2][0] = 0.2126f - 0.2126f * k; o.m[2][1] = 0.7152f - 0.7152f * k; o.m[2][2] = 0.0722f + 0.9278f * k;
    return o;
}
Op opSepia(float a)
{
    a = qBound(0.0f, a, 1.0f);
    const float k = 1 - a;
    Op o{};
    o.m[0][0] = 0.393f + 0.607f * k; o.m[0][1] = 0.769f - 0.769f * k; o.m[0][2] = 0.189f - 0.189f * k;
    o.m[1][0] = 0.349f - 0.349f * k; o.m[1][1] = 0.686f + 0.314f * k; o.m[1][2] = 0.168f - 0.168f * k;
    o.m[2][0] = 0.272f - 0.272f * k; o.m[2][1] = 0.534f - 0.534f * k; o.m[2][2] = 0.131f + 0.869f * k;
    return o;
}
Op opSaturate(float s)
{
    Op o{};
    o.m[0][0] = 0.213f + 0.787f * s; o.m[0][1] = 0.715f - 0.715f * s; o.m[0][2] = 0.072f - 0.072f * s;
    o.m[1][0] = 0.213f - 0.213f * s; o.m[1][1] = 0.715f + 0.285f * s; o.m[1][2] = 0.072f - 0.072f * s;
    o.m[2][0] = 0.213f - 0.213f * s; o.m[2][1] = 0.715f - 0.715f * s; o.m[2][2] = 0.072f + 0.928f * s;
    return o;
}
Op opHue(float deg)
{
    const float a = qDegreesToRadians(deg), c = std::cos(a), s = std::sin(a);
    Op o{};
    o.m[0][0] = 0.213f + c * 0.787f - s * 0.213f; o.m[0][1] = 0.715f - c * 0.715f - s * 0.715f; o.m[0][2] = 0.072f - c * 0.072f + s * 0.928f;
    o.m[1][0] = 0.213f - c * 0.213f + s * 0.143f; o.m[1][1] = 0.715f + c * 0.285f + s * 0.140f; o.m[1][2] = 0.072f - c * 0.072f - s * 0.283f;
    o.m[2][0] = 0.213f - c * 0.213f - s * 0.787f; o.m[2][1] = 0.715f - c * 0.715f + s * 0.715f; o.m[2][2] = 0.072f + c * 0.928f + s * 0.072f;
    return o;
}
Op opInvert(float a)
{
    Op o{};
    for (int i = 0; i < 3; ++i) { o.m[i][i] = 1 - 2 * a; o.m[i][3] = a; }
    return o;
}
Op opBright(float b)
{
    Op o{};
    for (int i = 0; i < 3; ++i) o.m[i][i] = b;
    return o;
}
Op opContrast(float c)
{
    Op o{};
    for (int i = 0; i < 3; ++i) { o.m[i][i] = c; o.m[i][3] = 0.5f - 0.5f * c; }
    return o;
}

QVector<Op> filterOps(const QString& type, int b, int c, int s, int t)
{
    QVector<Op> ops;
    if (type == QLatin1String("bw")) ops << opGray(1);
    else if (type == QLatin1String("bw-warm")) ops << opGray(1) << opSepia(0.35f) << opBright(0.97f);
    else if (type == QLatin1String("sepia")) ops << opSepia(1);
    else if (type == QLatin1String("negative")) ops << opInvert(1);
    else if (type == QLatin1String("vintage")) ops << opSepia(0.45f) << opContrast(1.08f) << opBright(0.9f) << opSaturate(0.8f);
    else if (type == QLatin1String("fade")) ops << opContrast(0.78f) << opBright(1.12f) << opSaturate(0.65f);
    else if (type == QLatin1String("warm")) ops << opSaturate(1.3f) << opSepia(0.18f) << opBright(1.04f);
    else if (type == QLatin1String("cool")) ops << opSaturate(0.82f) << opHue(195) << opBright(1.04f);
    else if (type == QLatin1String("noir")) ops << opGray(1) << opContrast(1.45f) << opBright(0.78f);
    else if (type == QLatin1String("dramatic")) ops << opContrast(1.35f) << opSaturate(1.4f) << opBright(0.95f);
    if (b != 100) ops << opBright(b / 100.0f);
    if (c != 100) ops << opContrast(c / 100.0f);
    if (s != 100) ops << opSaturate(s / 100.0f);
    if (t > 0) ops << opSepia(qRound(t * 0.45) / 100.0f) << opSaturate((100 + qRound(t * 0.6)) / 100.0f);
    else if (t < 0) ops << opHue(qRound(-t * 1.8)) << opSaturate(qMax(0, 100 - qRound(-t * 0.4)) / 100.0f);
    return ops;
}

// ── texto ──
QStringList graphemes(const QString& s)
{
    QStringList out;
    QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, s);
    int prev = 0;
    while (f.toNextBoundary() != -1) {
        const int pos = f.position();
        if (pos > prev) out << s.mid(prev, pos - prev);
        prev = pos;
    }
    return out;
}

QStringList words(const QString& para)
{
    static const QRegularExpression ws(QStringLiteral("\\s+"));
    return para.trimmed().split(ws, Qt::SkipEmptyParts);
}

QFont fontFor(const Layer& l, qreal spacing)
{
    QFont f;
    if (l.isSymbol()) f.setFamilies(symbolFamilies());
    else f.setFamily(l.family.isEmpty() ? QStringLiteral("Playfair Display") : l.family);
    f.setPixelSize(qMax(4, qRound(l.fontSize)));
    f.setBold(l.bold);
    f.setItalic(l.italic);
    f.setHintingPreference(QFont::PreferNoHinting);
    f.setKerning(true);
    if (spacing != 0) f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
    return f;
}

QStringList wrapText(const QFontMetricsF& fm, const QString& text, qreal maxW)
{
    QStringList out;
    for (const QString& para : text.split(QLatin1Char('\n'))) {
        const QStringList ws = words(para);
        if (ws.isEmpty()) { out << QString(); continue; }
        QString line;
        for (const QString& w : ws) {
            const QString t = line.isEmpty() ? w : line + QLatin1Char(' ') + w;
            if (fm.horizontalAdvance(t) <= maxW) { line = t; continue; }
            if (!line.isEmpty()) out << line;
            line = w;
        }
        if (!line.isEmpty()) out << line;
    }
    return out;
}

struct TextLay {
    QVector<QPainterPath> runs;   // uma linha (ou uma letra, no curvo e no em pé)
    QVector<QRectF> runRects;
    QPainterPath all;
    QVector<QRectF> unders;
    QRectF box;
    bool vertical = false;
    qreal ax = 0, ay = 0;
};

TextLay layoutText(const Layer& l, const QString& shown)
{
    TextLay out;
    out.all.setFillRule(Qt::WindingFill);
    const qreal fs = qMax(4, qRound(l.fontSize));
    const qreal sp = l.isSymbol() ? 0 : l.letterSpacing;
    const qreal maxF = qBound(0.2, l.maxWidth, 0.95);
    const qreal ax = kW * qBound(0.0, l.x, 1.0), ay = kH * qBound(0.0, l.y, 1.0);
    out.ax = ax;
    out.ay = ay;
    QString text = shown;
    if (l.upper) text = QLocale(QLocale::Portuguese, QLocale::Brazil).toUpper(text);
    const QString align = l.align;

    const QFont f0 = fontFor(l, 0);
    const QFontMetricsF fm0(f0);
    // "top" do canvas: o topo do quadrado do em, não o da caixa da fonte
    const qreal emAsc = fs * fm0.ascent() / qMax(1.0, fm0.ascent() + fm0.descent());

    auto addRun = [&](const QPainterPath& pp, const QRectF& r) {
        QPainterPath p2 = pp;
        p2.setFillRule(Qt::WindingFill);
        out.runs << p2;
        out.runRects << r;
        out.all.addPath(p2);
    };

    if (l.vertical && !l.isSymbol()) {
        out.vertical = true;
        const qreal step = qMax(fs * 0.3, fs * 0.92 + sp), pitch = fs * l.lineHeight;
        QVector<QStringList> cols;
        for (const QString& para : text.split(QLatin1Char('\n'))) {
            QStringList g;
            const QStringList ws = words(para);
            for (int i = 0; i < ws.size(); ++i) {
                if (i) g << QStringLiteral(" ");
                g << graphemes(ws.at(i));
            }
            cols << g;
        }
        qreal colW = fs * 0.5;
        for (const QStringList& c : cols)
            for (const QString& g : c) colW = qMax(colW, fm0.horizontalAdvance(g));
        QVector<qreal> lens;
        for (const QStringList& c : cols) {
            qreal n = 0;
            for (int i = 0; i < c.size(); ++i)
                n += i == c.size() - 1 ? fs : (c.at(i) == QLatin1String(" ") ? step * 0.5 : step);
            lens << n;
        }
        const qreal bw = cols.isEmpty() ? 0 : (cols.size() - 1) * pitch + colW;
        qreal bh = 0;
        for (qreal n : lens) bh = qMax(bh, n);
        const qreal bx = ax - bw / 2;
        for (int ci = 0; ci < cols.size(); ++ci) {
            const qreal cx = bx + colW / 2 + ci * pitch;
            const qreal slack = bh - lens.at(ci);
            qreal y = ay + (align == QLatin1String("center") ? slack / 2 : align == QLatin1String("right") ? slack : 0);
            for (const QString& g : cols.at(ci)) {
                if (g == QLatin1String(" ")) { y += step * 0.5; continue; }
                const qreal gw = fm0.horizontalAdvance(g);
                QPainterPath pp;
                pp.addText(QPointF(cx - gw / 2, y + emAsc), f0, g);
                addRun(pp, QRectF(cx - gw / 2, y, gw, fs));
                y += step;
            }
        }
        out.box = QRectF(bx, ay, bw, bh);
        return out;
    }

    const QFont fsp = fontFor(l, sp);
    const QFontMetricsF fm(fsp);
    const qreal lh = qRound(fs * l.lineHeight);
    const QStringList lines = wrapText(fm, text, kW * maxF);
    const int curve = qBound(-100, l.curve, 100);

    if (curve != 0 && !l.isSymbol()) {
        const qreal span = (qAbs(curve) / 100.0) * (M_PI * 5.0 / 3.0);
        const qreal dir = curve > 0 ? 1 : -1;
        struct M { QStringList g; QVector<qreal> w; qreal len = 0; };
        QVector<M> ms;
        qreal maxL = 1;
        for (const QString& ln : lines) {
            M m;
            m.g = graphemes(ln);
            for (const QString& g : m.g) { const qreal w = fm0.horizontalAdvance(g); m.w << w; m.len += w; }
            m.len += sp * qMax(0, int(m.g.size()) - 1);
            maxL = qMax(maxL, m.len);
            ms << m;
        }
        const qreal R = maxL / span;
        qreal x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
        for (int i = 0; i < ms.size(); ++i) {
            const M& m = ms.at(i);
            const qreal midY = ay + i * lh + lh / 2, cy = midY + dir * R;
            qreal s = align == QLatin1String("left") ? -maxL / 2 : align == QLatin1String("right") ? maxL / 2 - m.len : -m.len / 2;
            for (int gi = 0; gi < m.g.size(); ++gi) {
                const qreal gw = m.w.at(gi);
                const qreal phi = (s + gw / 2) / R;
                s += gw + sp;
                if (m.g.at(gi).trimmed().isEmpty()) continue;
                const qreal px = ax + R * std::sin(phi), py = cy - dir * R * std::cos(phi);
                QTransform t;
                t.translate(px, py);
                t.rotateRadians(dir * phi);
                QPainterPath gp;
                gp.addText(QPointF(-gw / 2, -lh / 2 + emAsc), f0, m.g.at(gi));
                const QRectF rr = t.mapRect(QRectF(-gw / 2, -lh / 2, gw, lh));
                addRun(t.map(gp), rr);
                x0 = qMin(x0, rr.left()); x1 = qMax(x1, rr.right());
                y0 = qMin(y0, rr.top()); y1 = qMax(y1, rr.bottom());
            }
        }
        out.box = out.runs.isEmpty() ? QRectF(ax, ay, 0, 0) : QRectF(x0, y0, x1 - x0, y1 - y0);
        return out;
    }

    QVector<qreal> ws;
    qreal bw = 0;
    for (const QString& ln : lines) {
        const qreal w = ln.isEmpty() ? 0 : qMax(0.0, fm.horizontalAdvance(ln) - sp);
        ws << w;
        bw = qMax(bw, w);
    }
    const qreal bh = lh * lines.size();
    const qreal bx = align == QLatin1String("left") ? ax : align == QLatin1String("right") ? ax - bw : ax - bw / 2;
    for (int i = 0; i < lines.size(); ++i) {
        const QString& ln = lines.at(i);
        if (ln.isEmpty()) continue;
        const qreal w = ws.at(i);
        const qreal x = align == QLatin1String("left") ? ax : align == QLatin1String("right") ? ax - w : ax - w / 2;
        const qreal y = ay + i * lh;
        QPainterPath pp;
        pp.addText(QPointF(x, y + emAsc), fsp, ln);
        addRun(pp, QRectF(x, y, w, lh));
        if (l.underline) out.unders << QRectF(x, y + qRound(lh * 0.86), w, qMax(1, qRound(fs * 0.05)));
    }
    out.box = QRectF(bx, ay, bw, bh);
    return out;
}

// ── materiais ──
QColor shift(const QColor& c, qreal a)
{
    const int d = qRound(255 * a);
    return QColor(qBound(0, c.red() + d, 255), qBound(0, c.green() + d, 255), qBound(0, c.blue() + d, 255));
}

bool isMetal(const QString& b)
{
    return b == QLatin1String("gold") || b == QLatin1String("silver") || b == QLatin1String("copper") || b == QLatin1String("custom");
}

QGradientStops metalStops(const QString& b, const QColor& c)
{
    auto st = [](std::initializer_list<std::pair<qreal, const char*>> l) {
        QGradientStops s;
        for (const auto& p : l) s << QGradientStop(p.first, QColor(QLatin1String(p.second)));
        return s;
    };
    if (b == QLatin1String("gold"))
        return st({ {0, "#ffe066"}, {.25, "#ffd700"}, {.45, "#fffacd"}, {.6, "#daa520"}, {.8, "#b8860b"}, {1, "#ffd700"} });
    if (b == QLatin1String("silver"))
        return st({ {0, "#d0d0d0"}, {.25, "#f8f8f8"}, {.45, "#ffffff"}, {.6, "#b0b0b0"}, {.8, "#e0e0e0"}, {1, "#c8c8c8"} });
    if (b == QLatin1String("copper"))
        return st({ {0, "#c87941"}, {.25, "#e8a462"}, {.45, "#f5c89a"}, {.6, "#b56c36"}, {.8, "#8c4a22"}, {1, "#c87941"} });
    QColor base = c;
    base.setAlpha(255);
    return { QGradientStop(0, base), QGradientStop(0.4, shift(base, 0.55)), QGradientStop(0.7, base), QGradientStop(1, shift(base, -0.35)) };
}

QLinearGradient gradAcross(const QRectF& box, int angle, const QGradientStops& stops)
{
    const qreal a = qDegreesToRadians(qreal(angle));
    const qreal ux = std::sin(a), uy = std::cos(a);
    const qreal h = qAbs(ux) * box.width() / 2 + qAbs(uy) * box.height() / 2;
    const QPointF c = box.center();
    QLinearGradient g(c - QPointF(ux, uy) * h, c + QPointF(ux, uy) * h);
    g.setStops(stops);
    return g;
}

void bevelPasses(const QString& b, int strength, const std::function<void(const QColor&, qreal, qreal)>& draw)
{
    if (b == QLatin1String("none") || b.isEmpty()) return;
    const int off = qRound(strength * 0.45 + 0.5);
    const qreal al = qMin(1.0, strength * 0.08 + 0.25);
    auto rgba = [](int v, qreal a) { return QColor(v, v, v, qBound(0, qRound(a * 255), 255)); };
    if (b == QLatin1String("emboss")) {
        for (int p = off; p >= 1; --p) draw(rgba(255, al * p / off), -p, -p);
        for (int p = off; p >= 1; --p) draw(rgba(0, al * 1.2 * p / off), p, p);
    } else if (b == QLatin1String("engrave")) {
        for (int p = off; p >= 1; --p) draw(rgba(0, al * 1.3 * p / off), -p, -p);
        for (int p = off; p >= 1; --p) draw(rgba(255, al * 0.9 * p / off), p, p);
    } else if (isMetal(b)) {
        for (int p = off + 1; p >= 1; --p) draw(rgba(255, al * 0.8 * p / (off + 1)), -p, -p);
        for (int p = off + 1; p >= 1; --p) draw(rgba(0, al * p / (off + 1)), p, p);
    } else if (b == QLatin1String("laser")) {
        for (int p = off + 2; p >= 1; --p) {
            const QColor c = rgba(0, al * 1.5 * p / (off + 2));
            draw(c, -p, -p);
            draw(c, p, p);
        }
        draw(rgba(255, 0.9), -1, -1);
    }
}

// ── desfoque (sombra e brilho) ──
void blurAlpha(std::vector<uchar>& a, int w, int h, int r)
{
    if (r < 1) return;
    std::vector<uchar> line(qMax(w, h));
    const int win = 2 * r + 1;
    auto pass = [&](bool horiz) {
        const int n = horiz ? w : h, count = horiz ? h : w;
        for (int k = 0; k < count; ++k) {
            auto at = [&](int i) -> uchar& { return horiz ? a[size_t(k) * w + i] : a[size_t(i) * w + k]; };
            for (int i = 0; i < n; ++i) line[i] = at(i);
            int sum = 0;
            for (int i = -r; i <= r; ++i) sum += (i >= 0 && i < n) ? line[i] : 0;
            for (int i = 0; i < n; ++i) {
                at(i) = uchar(sum / win);
                const int out = i - r, in = i + r + 1;
                if (out >= 0) sum -= line[out];
                if (in < n) sum += line[in];
            }
        }
    };
    for (int i = 0; i < 3; ++i) { pass(true); pass(false); }
}

// Desenha a silhueta de src desfocada, na cor, deslocada. bounds e offset em
// unidades do painter (que pode estar girado: a máscara segue os eixos dele).
void drawBlurred(QPainter& p, const QRectF& bounds, qreal blur, const QColor& color, const QPointF& offset,
                 const std::function<void(QPainter&)>& src, int times = 1)
{
    if (color.alpha() == 0 || bounds.isEmpty()) return;
    const qreal dev = std::sqrt(qAbs(p.worldTransform().determinant()));
    if (dev <= 0) return;
    const qreal sigma = qMax(0.0, blur * kFx / 2.0);
    const qreal margin = sigma * 3 + 2;
    const QRectF area = bounds.adjusted(-margin, -margin, margin, margin);
    const qreal sDev = sigma * dev;
    const qreal ds = sDev > 4 ? qMax(0.08, 4.0 / sDev) : 1.0;
    qreal k = dev * ds;
    QSize sz(qCeil(area.width() * k), qCeil(area.height() * k));
    if (sz.width() > 3000 || sz.height() > 3000) {
        const qreal f = 3000.0 / qMax(sz.width(), sz.height());
        k *= f;
        sz = QSize(qCeil(area.width() * k), qCeil(area.height() * k));
    }
    if (sz.isEmpty()) return;
    QImage img(sz, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter q(&img);
        q.setRenderHint(QPainter::Antialiasing);
        q.scale(k, k);
        q.translate(-area.topLeft());
        src(q);
    }
    const int w = sz.width(), h = sz.height();
    std::vector<uchar> a(size_t(w) * h);
    for (int y = 0; y < h; ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < w; ++x) a[size_t(y) * w + x] = uchar(qAlpha(line[x]));
    }
    const qreal sMask = sigma * k;
    if (sMask > 0.3) blurAlpha(a, w, h, qMax(1, qRound(std::sqrt(sMask * sMask + 0.25) - 0.5)));
    const int cr = color.red(), cg = color.green(), cb = color.blue(), ca = color.alpha();
    for (int y = 0; y < h; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const int al = a[size_t(y) * w + x] * ca / 255;
            line[x] = qRgba(cr * al / 255, cg * al / 255, cb * al / 255, al);
        }
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int i = 0; i < times; ++i) p.drawImage(area.translated(offset), img);
    p.restore();
}

// distância da sombra: no canvas ela não gira com o texto
QPointF shadowOffset(const Layer& l)
{
    const QPointF o(l.shadowX * kFx, l.shadowY * kFx);
    if (!l.angle) return o;
    QTransform t;
    t.rotate(-l.angle);
    return t.map(o);
}

bool hasShadow(const Layer& l) { return l.shadowBlur > 0 || l.shadowX != 0 || l.shadowY != 0; }

void paintText(QPainter& p, const Layer& l, const TextLay& lay)
{
    if (lay.runs.isEmpty()) return;
    p.save();
    p.setOpacity(p.opacity() * qBound(0.0, l.opacity, 1.0));
    if (l.angle) {
        p.translate(lay.ax, lay.ay);
        p.rotate(l.angle);
        p.translate(-lay.ax, -lay.ay);
    }
    const QString& b = l.bevel;
    bevelPasses(b, l.bevelStrength, [&](const QColor& c, qreal dx, qreal dy) {
        p.fillPath(lay.all.translated(dx, dy), c);
    });
    const bool metal = isMetal(b);
    const QRectF& box = lay.box;
    QBrush paint;
    if (metal) {
        QLinearGradient g(0, box.top(), 0, box.top() + qMax(1.0, box.height()));
        g.setStops(metalStops(b, l.color));
        paint = g;
    } else if (l.gradient) {
        paint = gradAcross(box, l.gradientAngle, { QGradientStop(0, l.color), QGradientStop(1, l.color2) });
    } else {
        paint = l.color;
    }
    auto fill = [&](QPainter& q) {
        if (metal && lay.vertical) {
            for (int i = 0; i < lay.runs.size(); ++i) {
                const QRectF& r = lay.runRects.at(i);
                QLinearGradient g(0, r.top(), 0, r.bottom());
                g.setStops(metalStops(b, l.color));
                q.fillPath(lay.runs.at(i), g);
            }
        } else {
            q.fillPath(lay.all, paint);
        }
        for (const QRectF& u : lay.unders) q.fillRect(u, paint);
    };
    auto stroke = [&](QPainter& q) {
        QPen pen(l.strokeColor, l.strokeWidth);
        pen.setJoinStyle(Qt::RoundJoin);
        q.strokePath(lay.all, pen);
    };
    const qreal sw = l.strokeWidth;
    const QRectF bounds = lay.all.boundingRect().united(box).adjusted(-sw, -sw, sw, sw);
    if (l.glowSize > 0) {
        drawBlurred(p, bounds, l.glowSize, l.glowColor, QPointF(), fill);
        drawBlurred(p, bounds, l.glowSize, l.glowColor, QPointF(), fill);
    }
    if (hasShadow(l))
        drawBlurred(p, bounds, l.shadowBlur, l.shadowColor, shadowOffset(l), sw > 0 ? std::function<void(QPainter&)>(stroke) : fill);
    if (sw > 0) stroke(p);
    fill(p);
    p.restore();
}

QRectF shapeBox(const Layer& l)
{
    const qreal sw = kW * qBound(0.01, l.width, 1.2);
    const qreal sh = l.shape == QLatin1String("line") ? qMax(6.0, l.strokeWidth * 2) : kH * qBound(0.001, l.height, 1.2);
    return QRectF(kW * l.x - sw / 2, kH * l.y - sh / 2, sw, sh);
}

QPainterPath shapePath(const QString& sh, const QRectF& r, qreal radius)
{
    QPainterPath pp;
    if (sh == QLatin1String("circle")) {
        pp.addEllipse(r);
    } else if (sh == QLatin1String("triangle")) {
        pp.moveTo(r.center().x(), r.top());
        pp.lineTo(r.right(), r.bottom());
        pp.lineTo(r.left(), r.bottom());
        pp.closeSubpath();
    } else if (sh == QLatin1String("line")) {
        pp.moveTo(r.left(), r.center().y());
        pp.lineTo(r.right(), r.center().y());
    } else if (sh == QLatin1String("diamond")) {
        pp.moveTo(r.center().x(), r.top());
        pp.lineTo(r.right(), r.center().y());
        pp.lineTo(r.center().x(), r.bottom());
        pp.lineTo(r.left(), r.center().y());
        pp.closeSubpath();
    } else {
        const qreal rr = qMin(qAbs(radius), qMin(r.width() / 2, r.height() / 2));
        if (rr > 0) pp.addRoundedRect(r, rr, rr);
        else pp.addRect(r);
    }
    return pp;
}

void paintShape(QPainter& p, const Layer& l)
{
    const qreal cx = kW * l.x, cy = kH * l.y;
    const qreal sw = kW * qBound(0.01, l.width, 1.2), sh = kH * qBound(0.001, l.height, 1.2);
    const QRectF r(cx - sw / 2, cy - sh / 2, sw, sh);
    const bool line = l.shape == QLatin1String("line");
    const bool hollow = line || l.hollow;
    const QString& b = l.bevel;
    const qreal lw = l.strokeWidth;
    const QPainterPath path = shapePath(l.shape, r, l.cornerRadius);
    p.save();
    p.setOpacity(p.opacity() * qBound(0.0, l.opacity, 1.0));
    if (l.angle) {
        p.translate(cx, cy);
        p.rotate(l.angle);
        p.translate(-cx, -cy);
    }
    const qreal lineW = line ? qMax(1.0, lw > 0 ? lw : kH * l.height) : lw;
    auto strokePen = [&](const QBrush& br) {
        QPen pen(br, lineW);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::MiterJoin);
        return pen;
    };
    bevelPasses(b, l.bevelStrength, [&](const QColor& c, qreal dx, qreal dy) {
        if (hollow) p.strokePath(path.translated(dx, dy), strokePen(c));
        else p.fillPath(path.translated(dx, dy), c);
    });
    QLinearGradient mgrad(r.left(), r.top(), r.left(), r.bottom());
    mgrad.setStops(metalStops(b, l.color));
    const QRectF bounds = r.adjusted(-lineW, -lineW, lineW, lineW);
    auto effects = [&](const std::function<void(QPainter&)>& src) {
        if (l.glowSize > 0) drawBlurred(p, bounds, l.glowSize, l.glowColor, QPointF(), src);
        else if (hasShadow(l)) drawBlurred(p, bounds, l.shadowBlur, l.shadowColor, shadowOffset(l), src);
    };
    if (!hollow) {
        QBrush br;
        if (isMetal(b)) br = mgrad;
        else if (l.gradient) br = gradAcross(r, l.gradientAngle, { QGradientStop(0, l.color), QGradientStop(1, l.color2) });
        else br = l.color;
        auto fill = [&](QPainter& q) { q.fillPath(path, br); };
        effects(fill);
        fill(p);
    }
    if (lw > 0 || line) {
        const QBrush br = isMetal(b) && hollow ? QBrush(mgrad) : QBrush(line ? l.color : l.strokeColor);
        auto stroke = [&](QPainter& q) { q.strokePath(path, strokePen(br)); };
        if (hollow) effects(stroke);
        stroke(p);
    }
    p.restore();
}

QImage layerImage(const QString& src)
{
    static QHash<uint, QImage> cache;
    static QList<uint> order;
    if (src.isEmpty()) return QImage();
    const uint key = qHash(src);
    auto it = cache.find(key);
    if (it != cache.end()) return it.value();
    QImage img = CoverUtils::pixmapFromDataUrl(src).toImage();
    if (!img.isNull()) img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    cache.insert(key, img);
    order << key;
    while (order.size() > 12) cache.remove(order.takeFirst());
    return img;
}

QRectF imageBox(const Layer& l)
{
    const qreal dw = kW * l.width, dh = dw * l.aspect;
    return QRectF(kW * l.x - dw / 2, kH * l.y - dh / 2, dw, dh);
}

void paintImage(QPainter& p, const Layer& l)
{
    const QImage im = layerImage(l.src);
    if (im.isNull()) return;
    const qreal dw = kW * l.width, dh = dw * l.aspect;
    p.save();
    p.setOpacity(p.opacity() * qBound(0.0, l.opacity, 1.0));
    p.translate(kW * l.x, kH * l.y);
    if (l.angle) p.rotate(l.angle);
    p.scale(l.flipX ? -1 : 1, l.flipY ? -1 : 1);
    const QRectF r(-dw / 2, -dh / 2, dw, dh);
    auto draw = [&](QPainter& q) { q.setRenderHint(QPainter::SmoothPixmapTransform); q.drawImage(r, im); };
    if (l.glowSize > 0) {
        drawBlurred(p, r, l.glowSize, l.glowColor, QPointF(), draw);
    } else if (hasShadow(l)) {
        QPointF off = shadowOffset(l);
        off.rx() *= l.flipX ? -1 : 1;
        off.ry() *= l.flipY ? -1 : 1;
        drawBlurred(p, r, l.shadowBlur, l.shadowColor, off, draw);
    }
    draw(p);
    p.restore();
}

// ── anéis ──
qreal ringD(const Layer& l) { return kW * qBound(0.1, l.width, 1.6); }

QRectF ringBox(const Layer& l)
{
    const qreal d = ringD(l);
    return QRectF(kW * l.x - d / 2, kH * l.y - d / 2, d, d);
}

// O desenho do anel em branco, já girado e na escala pedida. As coordenadas
// são as da capa, com (0,0) no centro do anel.
struct RingMask { QImage img; QPointF origin; };

RingMask ringMask(const Layer& l, qreal k)
{
    static QHash<QString, RingMask> cache;
    static QStringList order;
    // anel pequeno: o mesmo desenho, reduzido (com traço de tamanho fixo ele
    // viraria um borrão)
    const qreal R = ringD(l) / 2, gen = qMax(R, 108.0), shrink = R / gen;
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6").arg(l.ring).arg(R, 0, 'f', 2)
                            .arg(l.ringWeight, 0, 'f', 3).arg(l.ringCount).arg(l.angle, 0, 'f', 1).arg(k, 0, 'f', 5);
    if (const auto it = cache.constFind(key); it != cache.constEnd()) return it.value();
    const CoverRings::Art art = CoverRings::art(l.ring, gen, l.ringWeight, l.ringCount);
    if (art.ops.isEmpty()) return {};
    QTransform t;
    t.rotate(l.angle);
    t.scale(shrink, shrink);
    QRectF area = t.mapRect(art.bounds).adjusted(-12, -12, 12, 12);
    // na capa grande de verdade só interessa o que cai nela
    const bool huge = ringD(l) * k > 900 && area.width() * k * area.height() * k > 5.0e6;
    if (huge) area &= QRectF(-kW * l.x, -kH * l.y, kW, kH).adjusted(-40, -40, 40, 40);
    const QSize sz(qCeil(area.width() * k), qCeil(area.height() * k));
    if (sz.isEmpty()) return {};
    RingMask m;
    m.origin = area.topLeft();
    m.img = QImage(sz, QImage::Format_ARGB32_Premultiplied);
    m.img.fill(Qt::transparent);
    QPainter q(&m.img);
    q.setRenderHint(QPainter::Antialiasing);
    q.scale(k, k);
    q.translate(-area.topLeft());
    q.setTransform(t, true);
    for (const CoverRings::Op& op : art.ops) {
        q.setCompositionMode(op.cut ? QPainter::CompositionMode_DestinationOut : QPainter::CompositionMode_SourceOver);
        QColor c(Qt::white);
        c.setAlphaF(op.cut ? 1.0 : op.alpha);
        if (op.stroke) q.strokePath(op.path, QPen(c, op.width, Qt::SolidLine, op.round ? Qt::RoundCap : Qt::FlatCap, Qt::RoundJoin));
        else q.fillPath(op.path, c);
    }
    q.end();
    if (!huge) {
        cache.insert(key, m);
        order << key;
        while (order.size() > 5) cache.remove(order.takeFirst());
    }
    return m;
}

// O metal dá a volta no anel, como luz numa aliança (nas outras camadas ele
// desce de cima pra baixo).
QBrush ringMetal(const QString& b, const QColor& c)
{
    QList<QColor> m;
    auto six = [&](std::initializer_list<const char*> l) { for (const char* h : l) m << QColor(QLatin1String(h)); };
    if (b == QLatin1String("gold")) six({ "#7d5310", "#ffe9a3", "#c58f1d", "#fff7d6", "#a8761a", "#f3cf6b" });
    else if (b == QLatin1String("silver")) six({ "#6f757c", "#ffffff", "#a9afb6", "#f6f8fa", "#838a92", "#e2e6ea" });
    else if (b == QLatin1String("copper")) six({ "#6d3414", "#ffd0a6", "#b0632f", "#ffe6cf", "#8a441d", "#e79f6b" });
    else {
        auto to = [&](int v, qreal f) {
            auto ch = [&](int x) { return qRound(x + (v - x) * f); };
            return QColor(ch(c.red()), ch(c.green()), ch(c.blue()));
        };
        m << to(0, .35) << to(255, .6) << to(0, 0) << to(255, .8) << to(0, .22) << to(255, .25);
    }
    QConicalGradient g(0, 0, 0.9 * 180.0 / M_PI);
    for (int i = 0; i <= 12; ++i) g.setColorAt(1.0 - i / 12.0, m.at(i % 6));
    return g;
}

// O anel pronto: cor, metal, relevo, o que some e o brilho ou a sombra. Só
// falta pôr no lugar.
RingMask ringSprite(const Layer& l, qreal k, const QPainterPath* gap)
{
    const RingMask m = ringMask(l, k);
    if (m.img.isNull()) return {};
    const qreal R = ringD(l) / 2;
    const QRectF area(m.origin, QSizeF(m.img.width() / k, m.img.height() / k));
    const QString& b = l.bevel;
    const bool metal = isMetal(b);

    auto tinted = [&](const QBrush& br) {
        QImage c = m.img;
        QPainter q(&c);
        q.setCompositionMode(QPainter::CompositionMode_SourceIn);
        q.scale(k, k);
        q.translate(-m.origin);
        q.fillRect(area.adjusted(-2, -2, 2, 2), br);
        return c;
    };
    QBrush paint = l.color;
    if (metal) paint = ringMetal(b, l.color);
    else if (l.gradient) paint = gradAcross(QRectF(-R, -R, 2 * R, 2 * R), l.gradientAngle, { QGradientStop(0, l.color), QGradientStop(1, l.color2) });

    QImage out = tinted(paint);
    if (b != QLatin1String("none") && !b.isEmpty()) {
        const QImage face = out, light = tinted(QColor(Qt::white)), dark = tinted(QColor(Qt::black));
        out.fill(Qt::transparent);
        QPainter q(&out);
        q.setRenderHint(QPainter::SmoothPixmapTransform);
        auto put = [&](const QImage& img, qreal d, qreal al) {
            // o 1.0001 obriga o Qt a respeitar deslocamento menor que um pixel
            q.setTransform(QTransform(1.0001, 0, 0, 1.0001, d * k, d * k));
            q.setOpacity(qBound(0.0, al, 1.0));
            q.drawImage(0, 0, img);
        };
        if (b == QLatin1String("laser")) {
            bevelPasses(b, l.bevelStrength, [&](const QColor& c, qreal dx, qreal) { put(c.red() > 128 ? light : dark, dx, c.alphaF()); });
        } else {
            const bool in = b == QLatin1String("engrave");
            for (int i = qCeil(l.bevelStrength * 0.36); i >= 1; --i) {
                put(in ? dark : light, -i * 0.8, metal ? 0.32 : 0.30);
                put(in ? light : dark, i * 0.9, in ? 0.30 : 0.42);
            }
        }
        q.resetTransform();
        q.setOpacity(1);
        q.drawImage(0, 0, face);
    }
    if (l.ringFade > 0 || gap) {
        QPainter q(&out);
        q.setRenderHint(QPainter::Antialiasing);
        q.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        q.scale(k, k);
        q.translate(-m.origin);
        if (l.ringFade > 0) {
            const qreal low = R * 1.08, top = low - 2.16 * R * l.ringFade;
            QLinearGradient g(0, top, 0, top + (low - top) * 0.62);
            g.setColorAt(0, QColor(0, 0, 0, 0));
            g.setColorAt(1, Qt::black);
            q.fillRect(QRectF(area.left() - 2, top, area.width() + 4, qMax(0.0, area.bottom() - top) + 4), g);
        }
        if (gap) {
            const QPainterPath& g = *gap;
            drawBlurred(q, g.boundingRect(), 26 / kFx, Qt::black, QPointF(), [&](QPainter& x) { x.fillPath(g, Qt::black); });
        }
    }

    const bool glow = l.glowSize > 0, shade = !glow && hasShadow(l);
    if (!glow && !shade) return { out, m.origin };
    const QPointF off(l.shadowX * kFx, l.shadowY * kFx);
    const qreal reach = (glow ? l.glowSize : l.shadowBlur) * kFx * 1.5 + 4 + (shade ? qMax(qAbs(off.x()), qAbs(off.y())) : 0);
    const int pad = qCeil(reach * k);
    RingMask s;
    s.origin = m.origin - QPointF(pad / k, pad / k);
    s.img = QImage(out.size() + QSize(2 * pad, 2 * pad), QImage::Format_ARGB32_Premultiplied);
    s.img.fill(Qt::transparent);
    QPainter q(&s.img);
    q.scale(k, k);
    q.translate(-s.origin);
    auto src = [&](QPainter& x) { x.setRenderHint(QPainter::SmoothPixmapTransform); x.drawImage(area, out); };
    if (glow) drawBlurred(q, area, l.glowSize, l.glowColor, QPointF(), src, 2);
    else drawBlurred(q, area, l.shadowBlur, l.shadowColor, off, src);
    q.resetTransform();
    q.drawImage(QPoint(pad, pad), out);
    return s;
}

void paintRing(QPainter& p, const Layer& l, const QPainterPath* gap)
{
    const qreal k = std::sqrt(qAbs(p.worldTransform().determinant()));
    if (k <= 0) return;
    const QPointF centre(kW * l.x, kH * l.y);
    QPainterPath local;
    if (gap) local = gap->translated(-centre);
    // Os últimos ficam guardados: arrastar o anel ou o título não o refaz. O
    // lugar na capa só entra na conta quando o anel abre espaço pro título ou
    // é tão grande que foi cortado na borda (ringMask).
    static QHash<QString, RingMask> cache;
    static QStringList order;
    QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|").arg(l.ring).arg(l.width, 0, 'f', 4).arg(l.ringWeight, 0, 'f', 3)
                      .arg(l.ringCount).arg(l.angle, 0, 'f', 1).arg(k, 0, 'f', 5)
                + QStringLiteral("%1|%2|%3|%4|%5|%6|%7|").arg(l.bevel).arg(l.bevelStrength).arg(l.color.name(QColor::HexArgb))
                      .arg(l.gradient ? l.color2.name(QColor::HexArgb) : QString()).arg(l.gradientAngle).arg(l.ringFade, 0, 'f', 3).arg(l.glowSize)
                + QStringLiteral("%1|%2|%3|%4|%5").arg(l.glowColor.name(QColor::HexArgb), l.shadowColor.name(QColor::HexArgb))
                      .arg(l.shadowBlur).arg(l.shadowX).arg(l.shadowY);
    if (gap) for (int i = 0; i < local.elementCount(); ++i)
        key += QStringLiteral("|%1,%2").arg(local.elementAt(i).x, 0, 'f', 2).arg(local.elementAt(i).y, 0, 'f', 2);
    const bool big = ringD(l) * k > 900;
    RingMask s = big ? RingMask() : cache.value(key);
    if (s.img.isNull()) {
        s = ringSprite(l, k, gap ? &local : nullptr);
        if (s.img.isNull()) return;
        if (!big) {
            cache.insert(key, s);
            order << key;
            while (order.size() > 5) cache.remove(order.takeFirst());
        }
    }
    p.save();
    p.setOpacity(p.opacity() * qBound(0.0, l.opacity, 1.0));
    const QPointF at = p.worldTransform().map(s.origin + centre);
    p.resetTransform();
    p.drawImage(QPoint(qRound(at.x()), qRound(at.y())), s.img);
    p.restore();
}

// O visual com que o anel chega (o aprovado no Lab).
void ringLook(Layer& l, const CoverRings::Ring& r)
{
    const CoverRings::Look& k = r.look;
    l.width = k.size;
    l.angle = 0;
    l.bevel = QLatin1String(k.finish);
    l.bevelStrength = 5;
    l.gradient = false;
    l.color = QColor(QLatin1String(k.color));
    l.glowSize = qRound(k.glow / kFx);
    l.glowColor = QColor(QLatin1String(k.glowColor));
    l.ringWeight = k.weight;
    l.ringFade = k.fade;
    l.ringGap = k.gap;
    l.opacity = k.opacity;
    l.shadowColor = QColor(0, 0, 0, 153);
    l.shadowBlur = k.shadow ? 9 : 0;
    l.shadowX = 0;
    l.shadowY = k.shadow ? 2 : 0;
}

bool sameLook(const Layer& a, const Layer& b)
{
    auto eq = [](qreal x, qreal y) { return qAbs(x - y) < 0.0005; };
    return eq(a.width, b.width) && eq(a.angle, b.angle) && a.bevel == b.bevel && a.bevelStrength == b.bevelStrength
        && a.gradient == b.gradient && a.color == b.color && eq(a.glowSize, b.glowSize) && a.glowColor == b.glowColor
        && eq(a.ringWeight, b.ringWeight) && eq(a.ringFade, b.ringFade) && a.ringGap == b.ringGap && eq(a.opacity, b.opacity)
        && a.shadowColor == b.shadowColor && eq(a.shadowBlur, b.shadowBlur) && eq(a.shadowX, b.shadowX) && eq(a.shadowY, b.shadowY);
}

Layer baseText(const Spec& s)
{
    Layer l;
    l.id = newId(s);
    l.kind = QStringLiteral("text");
    return l;
}

// Reinicia o visual de um texto, guardando quem ele é (e o que for pedido).
Layer resetLook(const Layer& from)
{
    Layer n;
    n.id = from.id;
    n.kind = from.kind;
    n.role = from.role;
    n.name = from.name;
    n.text = from.text;
    n.layout = from.layout;
    n.hidden = from.hidden;
    n.locked = from.locked;
    n.family = from.family;
    n.fontSize = from.fontSize;
    n.x = from.x;
    n.y = from.y;
    n.color = Qt::white;
    n.shadowColor = Qt::black;
    n.strokeColor = Qt::black;
    return n;
}

QString readStr(const QJsonObject& j, const char* k, const QString& def)
{
    const QJsonValue v = j.value(QLatin1String(k));
    return v.isString() ? v.toString() : def;
}
qreal readNum(const QJsonObject& j, const char* k, qreal def, qreal lo, qreal hi)
{
    const QJsonValue v = j.value(QLatin1String(k));
    return v.isDouble() ? qBound(lo, v.toDouble(), hi) : def;
}
bool readBool(const QJsonObject& j, const char* k, bool def)
{
    const QJsonValue v = j.value(QLatin1String(k));
    return v.isBool() ? v.toBool() : def;
}

} // namespace

// ── Spec ──
int Spec::indexOf(const QString& id) const
{
    for (int i = 0; i < layers.size(); ++i)
        if (layers.at(i).id == id) return i;
    return -1;
}
Layer* Spec::find(const QString& id)
{
    const int i = indexOf(id);
    return i < 0 ? nullptr : &layers[i];
}
const Layer* Spec::find(const QString& id) const
{
    const int i = indexOf(id);
    return i < 0 ? nullptr : &layers.at(i);
}

QString newId(const Spec& s)
{
    int n = 0;
    for (const Layer& l : s.layers) {
        if (!l.id.startsWith(QLatin1Char('l'))) continue;
        bool ok = false;
        const int v = l.id.mid(1).toInt(&ok);
        if (ok) n = qMax(n, v);
    }
    return QStringLiteral("l") + QString::number(n + 1);
}

Layer textLayer(const Spec& s)
{
    Layer l = baseText(s);
    l.role = QStringLiteral("extra");
    l.text = tl(QT_TRANSLATE_NOOP("QuickCover", "Texto"));
    l.family = hasFamily(QStringLiteral("Playfair Display")) ? QStringLiteral("Playfair Display") : QString();
    l.fontSize = 56;
    l.y = 0.45;
    l.color = QColor(QStringLiteral("#f6efe3"));
    return l;
}

Layer symbolLayer(const Spec& s, const QString& glyph)
{
    Layer l = baseText(s);
    l.role = QStringLiteral("symbol");
    l.text = glyph;
    l.fontSize = 90;
    l.y = 0.45;
    l.color = QColor(QStringLiteral("#f6efe3"));
    return l;
}

Layer shapeLayer(const Spec& s, const QString& shape)
{
    Layer l;
    l.id = newId(s);
    l.kind = QStringLiteral("shape");
    l.shape = shape;
    const bool line = shape == QLatin1String("line");
    l.width = line ? 0.4 : 0.3;
    l.height = line ? 0.004 : 0.2;
    l.color = QColor(line ? QStringLiteral("#f6efe3") : QStringLiteral("#d97757"));
    l.strokeColor = Qt::white;
    l.strokeWidth = line ? 4 : 0;
    l.y = 0.45;
    return l;
}

Layer ringLayer(const Spec& s, const QString& key)
{
    Layer l;
    l.id = newId(s);
    l.kind = QStringLiteral("ring");
    l.ring = key;
    if (const CoverRings::Ring* r = CoverRings::find(key)) {
        ringLook(l, *r);
        l.y = r->look.y;
        l.ringCount = r->count;
    }
    return l;
}

void setRing(Layer& l, const QString& key)
{
    const CoverRings::Ring* now = CoverRings::find(key);
    if (!now || l.ring == key) return;
    if (const CoverRings::Ring* was = CoverRings::find(l.ring)) {
        Layer fresh = l;
        ringLook(fresh, *was);
        if (sameLook(l, fresh)) {
            ringLook(l, *now);
            if (qAbs(l.x - 0.5) < 0.0005 && qAbs(l.y - was->look.y) < 0.0005) l.y = now->look.y;
        }
    }
    l.ring = key;
    l.ringCount = now->count;
}

Layer imageLayer(const Spec& s, const QString& dataUrl, qreal aspect, const QString& name)
{
    Layer l;
    l.id = newId(s);
    l.kind = QStringLiteral("image");
    l.name = name;
    l.src = dataUrl;
    l.aspect = aspect > 0 ? aspect : 1.0;
    l.width = 0.4;
    return l;
}

Spec defaults(const QString& family)
{
    Spec s;
    const QString titleFam = hasFamily(QStringLiteral("Playfair Display")) ? QStringLiteral("Playfair Display") : family;
    const QString authorFam = hasFamily(QStringLiteral("Cinzel")) ? QStringLiteral("Cinzel") : family;
    Layer title = baseText(s);
    title.role = QStringLiteral("title");
    title.family = titleFam;
    title.fontSize = 104;
    title.bold = true;
    title.lineHeight = 1.0;
    title.y = 0.62;
    title.color = QColor(QStringLiteral("#f6efe3"));
    title.shadowBlur = 18;
    s.layers << title;
    Layer rule = shapeLayer(s, QStringLiteral("rect"));
    rule.id = QStringLiteral("tpl_default_0");   // enfeite do padrão: um modelo novo o troca pelos dele
    rule.y = 0.812;
    rule.width = 0.16;
    rule.height = 0.003;
    rule.color = QColor(QStringLiteral("#d97757"));
    s.layers << rule;
    Layer author = baseText(s);
    author.role = QStringLiteral("author");
    author.family = authorFam;
    author.fontSize = 34;
    author.letterSpacing = 8;
    author.upper = true;
    author.y = 0.84;
    author.color = QColor(QStringLiteral("#f6efe3"));
    s.layers << author;
    return s;
}

// ── JSON ──
QJsonObject toJson(const Spec& s)
{
    QJsonObject o;
    o.insert(QStringLiteral("v"), 2);
    o.insert(QStringLiteral("image"), s.image);
    if (!s.customImage.isEmpty()) o.insert(QStringLiteral("customImage"), s.customImage);
    o.insert(QStringLiteral("bg"), s.bg.name());
    o.insert(QStringLiteral("focusX"), s.focusX);
    o.insert(QStringLiteral("focusY"), s.focusY);
    o.insert(QStringLiteral("zoom"), s.zoom);
    o.insert(QStringLiteral("filter"), s.filter);
    o.insert(QStringLiteral("brightness"), s.brightness);
    o.insert(QStringLiteral("contrast"), s.contrast);
    o.insert(QStringLiteral("saturation"), s.saturation);
    o.insert(QStringLiteral("temperature"), s.temperature);
    o.insert(QStringLiteral("fadeType"), s.fadeType);
    o.insert(QStringLiteral("fadeColor"), s.fadeColor.name());
    o.insert(QStringLiteral("fadeOpacity"), s.fadeOpacity);
    o.insert(QStringLiteral("fadeSize"), s.fadeSize);
    o.insert(QStringLiteral("grain"), s.grain);
    o.insert(QStringLiteral("grainSize"), s.grainSize);
    o.insert(QStringLiteral("border"), s.border);
    o.insert(QStringLiteral("borderColor"), colorName(s.borderColor));
    o.insert(QStringLiteral("borderWidth"), s.borderWidth);
    o.insert(QStringLiteral("borderInset"), s.borderInset);
    QJsonArray arr;
    for (const Layer& l : s.layers) {
        QJsonObject j;
        j.insert(QStringLiteral("id"), l.id);
        j.insert(QStringLiteral("kind"), l.kind);
        if (!l.name.isEmpty()) j.insert(QStringLiteral("name"), l.name);
        j.insert(QStringLiteral("x"), l.x);
        j.insert(QStringLiteral("y"), l.y);
        j.insert(QStringLiteral("angle"), l.angle);
        j.insert(QStringLiteral("opacity"), l.opacity);
        if (l.hidden) j.insert(QStringLiteral("hidden"), true);
        if (l.locked) j.insert(QStringLiteral("locked"), true);
        j.insert(QStringLiteral("shadowColor"), colorName(l.shadowColor));
        j.insert(QStringLiteral("shadowBlur"), l.shadowBlur);
        j.insert(QStringLiteral("shadowX"), l.shadowX);
        j.insert(QStringLiteral("shadowY"), l.shadowY);
        j.insert(QStringLiteral("glowColor"), colorName(l.glowColor));
        j.insert(QStringLiteral("glowSize"), l.glowSize);
        if (l.isImage()) {
            j.insert(QStringLiteral("src"), l.src);
            j.insert(QStringLiteral("width"), l.width);
            j.insert(QStringLiteral("aspect"), l.aspect);
            j.insert(QStringLiteral("flipX"), l.flipX);
            j.insert(QStringLiteral("flipY"), l.flipY);
        } else {
            j.insert(QStringLiteral("color"), colorName(l.color));
            j.insert(QStringLiteral("gradient"), l.gradient);
            j.insert(QStringLiteral("color2"), colorName(l.color2));
            j.insert(QStringLiteral("gradientAngle"), l.gradientAngle);
            j.insert(QStringLiteral("bevel"), l.bevel);
            j.insert(QStringLiteral("bevelStrength"), l.bevelStrength);
            j.insert(QStringLiteral("strokeColor"), colorName(l.strokeColor));
            j.insert(QStringLiteral("strokeWidth"), l.strokeWidth);
        }
        if (l.isText()) {
            j.insert(QStringLiteral("role"), l.role);
            if (l.isProjectField()) { if (!l.layout.isEmpty()) j.insert(QStringLiteral("layout"), l.layout); }
            else j.insert(QStringLiteral("text"), l.text);
            j.insert(QStringLiteral("family"), l.family);
            j.insert(QStringLiteral("fontSize"), l.fontSize);
            j.insert(QStringLiteral("bold"), l.bold);
            j.insert(QStringLiteral("italic"), l.italic);
            j.insert(QStringLiteral("underline"), l.underline);
            j.insert(QStringLiteral("upper"), l.upper);
            j.insert(QStringLiteral("vertical"), l.vertical);
            j.insert(QStringLiteral("lineHeight"), l.lineHeight);
            j.insert(QStringLiteral("letterSpacing"), l.letterSpacing);
            j.insert(QStringLiteral("curve"), l.curve);
            j.insert(QStringLiteral("align"), l.align);
            j.insert(QStringLiteral("maxWidth"), l.maxWidth);
        }
        if (l.isShape()) {
            j.insert(QStringLiteral("shape"), l.shape);
            j.insert(QStringLiteral("width"), l.width);
            j.insert(QStringLiteral("height"), l.height);
            j.insert(QStringLiteral("hollow"), l.hollow);
            j.insert(QStringLiteral("cornerRadius"), l.cornerRadius);
        }
        if (l.isRing()) {
            j.insert(QStringLiteral("ring"), l.ring);
            j.insert(QStringLiteral("width"), l.width);
            j.insert(QStringLiteral("ringWeight"), l.ringWeight);
            j.insert(QStringLiteral("ringCount"), l.ringCount);
            j.insert(QStringLiteral("ringFade"), l.ringFade);
            j.insert(QStringLiteral("ringGap"), l.ringGap);
        }
        arr.append(j);
    }
    o.insert(QStringLiteral("layers"), arr);
    return o;
}

namespace {

// Capa rápida de antes de 06/12/2026: só textos, centro da caixa como
// posição, tamanhos na capa de 240×360 e uma sombra macia automática.
QVector<Layer> migrateTexts(const QJsonArray& texts, const QString& fallbackFamily, Spec& s)
{
    QVector<Layer> out;
    for (const QJsonValue& v : texts) {
        const QJsonObject j = v.toObject();
        Layer l = baseText(s);
        l.id = QStringLiteral("l") + QString::number(out.size() + 1);
        l.role = j.value(QStringLiteral("role")).toString(QStringLiteral("extra"));
        if (l.role != QLatin1String("title") && l.role != QLatin1String("author")) l.role = QStringLiteral("extra");
        l.text = j.value(QStringLiteral("text")).toString();
        l.layout = j.value(QStringLiteral("layout")).toString();
        l.family = j.value(QStringLiteral("family")).toString(fallbackFamily);
        const qreal size = qBound(6.0, j.value(QStringLiteral("size")).toDouble(24), 96.0);
        l.fontSize = qRound(size * 3);
        l.bold = j.value(QStringLiteral("bold")).toBool();
        l.italic = j.value(QStringLiteral("italic")).toBool();
        l.underline = j.value(QStringLiteral("underline")).toBool();
        l.upper = j.value(QStringLiteral("upper")).toBool();
        l.color = colorFrom(j.value(QStringLiteral("color")), QColor(QStringLiteral("#f6efe3")));
        l.letterSpacing = j.value(QStringLiteral("spacing")).toDouble() * l.fontSize;
        l.maxWidth = 196.0 / 240.0;
        const QFont f = fontFor(l, 0);
        const QFontMetricsF fm(f);
        l.lineHeight = qBound(0.8, fm.lineSpacing() / qMax(1.0, l.fontSize), 1.6);
        const QString shown = l.isProjectField() ? l.layout : l.text;
        const int lines = qMax(1, int(shown.count(QLatin1Char('\n'))) + 1);
        const qreal h = qRound(l.fontSize * l.lineHeight) * lines;
        l.x = qBound(0.0, j.value(QStringLiteral("x")).toDouble(0.5), 1.0);
        l.y = qBound(0.0, j.value(QStringLiteral("y")).toDouble(0.5) - h / 2 / kH, 1.0);
        l.shadowColor = isLight(l.color) ? QColor(0, 0, 0, 150) : QColor(255, 255, 255, 110);
        l.shadowBlur = 6;
        l.shadowY = 2;
        out << l;
    }
    return out;
}

} // namespace

Spec fromJson(const QJsonObject& o, const QString& fallbackFamily)
{
    Spec s = defaults(fallbackFamily);
    if (o.isEmpty()) return s;
    s.image = o.value(QStringLiteral("image")).toString();
    s.customImage = o.value(QStringLiteral("customImage")).toString();
    s.bg = colorFrom(o.value(QStringLiteral("bg")), s.bg);
    s.focusX = readNum(o, "focusX", 0.5, 0, 1);
    s.focusY = readNum(o, "focusY", 0.5, 0, 1);
    s.zoom = readNum(o, "zoom", 1, 1, 3);
    s.filter = readStr(o, "filter", QStringLiteral("none"));
    s.brightness = qRound(readNum(o, "brightness", 100, 40, 160));
    s.contrast = qRound(readNum(o, "contrast", 100, 40, 180));
    s.saturation = qRound(readNum(o, "saturation", 100, 0, 200));
    s.temperature = qRound(readNum(o, "temperature", 0, -100, 100));
    s.fadeType = qBound(0, o.value(QStringLiteral("fadeType")).toInt(s.fadeType), 4);
    s.fadeColor = colorFrom(o.value(QStringLiteral("fadeColor")), s.fadeColor);
    s.fadeOpacity = qBound(0, o.value(QStringLiteral("fadeOpacity")).toInt(s.fadeOpacity), 100);
    s.fadeSize = qBound(5, o.value(QStringLiteral("fadeSize")).toInt(s.fadeSize), 100);
    s.grain = qBound(0, o.value(QStringLiteral("grain")).toInt(s.grain), 100);
    s.grainSize = qBound(1, o.value(QStringLiteral("grainSize")).toInt(s.grainSize), 12);
    s.border = readBool(o, "border", false);
    s.borderColor = colorFrom(o.value(QStringLiteral("borderColor")), s.borderColor);
    s.borderWidth = readNum(o, "borderWidth", 6, 1, 30);
    s.borderInset = readNum(o, "borderInset", 22, 0, 80);

    if (!o.contains(QStringLiteral("layers"))) {
        const QJsonArray texts = o.value(QStringLiteral("texts")).toArray();
        if (!texts.isEmpty()) s.layers = migrateTexts(texts, fallbackFamily, s);
        return s;
    }
    s.layers.clear();
    const QJsonArray arr = o.value(QStringLiteral("layers")).toArray();
    for (const QJsonValue& v : arr) {
        const QJsonObject j = v.toObject();
        Layer l;
        l.id = readStr(j, "id", QString());
        if (l.id.isEmpty() || s.indexOf(l.id) >= 0) l.id = newId(s);
        l.kind = readStr(j, "kind", QStringLiteral("text"));
        if (l.kind != QLatin1String("shape") && l.kind != QLatin1String("image") && l.kind != QLatin1String("ring")) l.kind = QStringLiteral("text");
        l.name = readStr(j, "name", QString());
        l.x = readNum(j, "x", 0.5, -0.5, 1.5);
        l.y = readNum(j, "y", 0.5, -0.5, 1.5);
        l.angle = readNum(j, "angle", 0, -180, 180);
        l.opacity = readNum(j, "opacity", 1, 0, 1);
        l.hidden = readBool(j, "hidden", false);
        l.locked = readBool(j, "locked", false);
        l.shadowColor = colorFrom(j.value(QStringLiteral("shadowColor")), l.shadowColor);
        l.shadowBlur = readNum(j, "shadowBlur", 0, 0, 60);
        l.shadowX = readNum(j, "shadowX", 0, -30, 30);
        l.shadowY = readNum(j, "shadowY", 0, -30, 30);
        l.glowColor = colorFrom(j.value(QStringLiteral("glowColor")), l.glowColor);
        l.glowSize = readNum(j, "glowSize", 0, 0, 60);
        l.color = colorFrom(j.value(QStringLiteral("color")), l.color);
        l.gradient = readBool(j, "gradient", false);
        l.color2 = colorFrom(j.value(QStringLiteral("color2")), l.color2);
        l.gradientAngle = qRound(readNum(j, "gradientAngle", 0, 0, 360));
        l.bevel = readStr(j, "bevel", QStringLiteral("none"));
        l.bevelStrength = qRound(readNum(j, "bevelStrength", 5, 1, 10));
        l.strokeColor = colorFrom(j.value(QStringLiteral("strokeColor")), l.strokeColor);
        l.strokeWidth = readNum(j, "strokeWidth", 0, 0, 30);
        if (l.isText()) {
            l.role = readStr(j, "role", QStringLiteral("extra"));
            l.text = readStr(j, "text", QString());
            l.layout = readStr(j, "layout", QString());
            l.family = readStr(j, "family", fallbackFamily);
            l.fontSize = readNum(j, "fontSize", 56, 8, 400);
            l.bold = readBool(j, "bold", false);
            l.italic = readBool(j, "italic", false);
            l.underline = readBool(j, "underline", false);
            l.upper = readBool(j, "upper", false);
            l.vertical = readBool(j, "vertical", false);
            l.lineHeight = readNum(j, "lineHeight", 1.1, 0.6, 2.5);
            l.letterSpacing = readNum(j, "letterSpacing", 0, -20, 60);
            l.curve = qRound(readNum(j, "curve", 0, -100, 100));
            l.align = readStr(j, "align", QStringLiteral("center"));
            l.maxWidth = readNum(j, "maxWidth", 0.82, 0.2, 0.95);
        } else if (l.isShape()) {
            l.shape = readStr(j, "shape", QStringLiteral("rect"));
            l.width = readNum(j, "width", 0.4, 0.01, 1.2);
            l.height = readNum(j, "height", 0.006, 0.001, 1.2);
            l.hollow = readBool(j, "hollow", false);
            l.cornerRadius = readNum(j, "cornerRadius", 0, 0, 120);
        } else if (l.isRing()) {
            l.ring = readStr(j, "ring", QString());
            const CoverRings::Ring* r = CoverRings::find(l.ring);
            l.width = readNum(j, "width", 0.9, 0.1, 1.6);
            l.ringWeight = readNum(j, "ringWeight", 1, 0.3, 3);
            l.ringCount = qRound(r ? readNum(j, "ringCount", r->count, r->min, r->max) : readNum(j, "ringCount", 12, 0, 220));
            l.ringFade = readNum(j, "ringFade", 0, 0, 0.9);
            l.ringGap = readBool(j, "ringGap", false);
        } else {
            l.src = readStr(j, "src", QString());
            l.width = readNum(j, "width", 0.4, 0.02, 1.5);
            l.aspect = readNum(j, "aspect", 1, 0.01, 100);
            l.flipX = readBool(j, "flipX", false);
            l.flipY = readBool(j, "flipY", false);
        }
        s.layers << l;
    }
    return s;
}

// ── desenho ──
QString layerText(const Layer& l, const QString& title, const QString& author)
{
    if (l.role == QLatin1String("title")) return shownText(l, title);
    if (l.role == QLatin1String("author")) return shownText(l, author);
    return l.text;
}

QRectF layerBox(const Layer& l, const QString& title, const QString& author)
{
    if (l.isText()) return layoutText(l, layerText(l, title, author)).box;
    if (l.isShape()) return shapeBox(l);
    if (l.isRing()) return ringBox(l);
    return imageBox(l);
}

QPointF pivot(const Layer& l)
{
    if (l.isText()) return QPointF(kW * qBound(0.0, l.x, 1.0), kH * qBound(0.0, l.y, 1.0));
    return QPointF(kW * l.x, kH * l.y);
}

void paintLayer(QPainter& p, const Layer& l, const QString& title, const QString& author, const QPainterPath* ringGap)
{
    if (l.isText()) {
        const QString t = layerText(l, title, author);
        if (t.trimmed().isEmpty()) return;
        paintText(p, l, layoutText(l, t));
    } else if (l.isShape()) {
        paintShape(p, l);
    } else if (l.isRing()) {
        paintRing(p, l, l.ringGap ? ringGap : nullptr);
    } else {
        paintImage(p, l);
    }
}

QImage filtered(const QImage& src, const QString& type, int brightness, int contrast, int saturation, int temperature)
{
    const QVector<Op> ops = filterOps(type, brightness, contrast, saturation, temperature);
    if (ops.isEmpty() || src.isNull()) return src;
    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int n = ops.size();
    for (int y = 0; y < img.height(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            float c[3] = { qRed(line[x]) / 255.0f, qGreen(line[x]) / 255.0f, qBlue(line[x]) / 255.0f };
            for (int i = 0; i < n; ++i) {
                const Op& o = ops.at(i);
                float r[3];
                for (int k = 0; k < 3; ++k)
                    r[k] = qBound(0.0f, o.m[k][0] * c[0] + o.m[k][1] * c[1] + o.m[k][2] * c[2] + o.m[k][3], 1.0f);
                c[0] = r[0]; c[1] = r[1]; c[2] = r[2];
            }
            line[x] = qRgba(qRound(c[0] * 255), qRound(c[1] * 255), qRound(c[2] * 255), qAlpha(line[x]));
        }
    }
    return img;
}

QImage photo(const Spec& s, const QSize& size)
{
    const QImage raw = rawPhoto(s);
    if (raw.isNull() || size.isEmpty()) return QImage();
    static QHash<QString, QImage> cache;
    static QStringList order;
    const QString key = QStringLiteral("%1|%2x%3|%4|%5|%6|%7|%8|%9|%10|%11")
        .arg(photoKey(s)).arg(size.width()).arg(size.height())
        .arg(s.focusX, 0, 'f', 4).arg(s.focusY, 0, 'f', 4).arg(s.zoom, 0, 'f', 4)
        .arg(s.filter).arg(s.brightness).arg(s.contrast).arg(s.saturation).arg(s.temperature);
    auto it = cache.find(key);
    if (it != cache.end()) return it.value();

    const qreal W = size.width(), H = size.height();
    const qreal r = qreal(raw.width()) / raw.height(), fr = W / H;
    qreal dw, dh;
    if (r > fr) { dh = H; dw = H * r; } else { dw = W; dh = W / r; }
    dw *= s.zoom;
    dh *= s.zoom;
    const QImage scaled = raw.scaled(qMax(1, qRound(dw)), qMax(1, qRound(dh)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage out(size, QImage::Format_RGB32);
    out.fill(s.bg);
    {
        QPainter p(&out);
        p.drawImage(QPointF(qRound((W - dw) * s.focusX), qRound((H - dh) * s.focusY)), scaled);
    }
    out = filtered(out, s.filter, s.brightness, s.contrast, s.saturation, s.temperature);
    cache.insert(key, out);
    order << key;
    while (order.size() > 6) cache.remove(order.takeFirst());
    return out;
}

QImage render(const Spec& s, const QSize& size, bool withText,
              const QString& title, const QString& author, const QString& skipId)
{
    QImage out(size, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    if (size.isEmpty()) return out;
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::TextAntialiasing);

    // 1) foto ou cor
    const QImage ph = photo(s, size);
    if (!ph.isNull()) {
        p.drawImage(QPointF(0, 0), ph);
    } else {
        QLinearGradient g(0, 0, size.width() * 0.4, size.height());
        g.setColorAt(0, s.bg);
        g.setColorAt(1, s.bg.darker(200));
        p.fillRect(QRect(QPoint(0, 0), size), g);
    }

    // daqui pra frente, no espaço da capa
    p.scale(size.width() / kW, size.height() / kH);
    const QRectF cover(0, 0, kW, kH);

    // 2) degradê: o mesmo pintor do fundo dos temas
    Theme::MiraTheme t;
    t.bgOverlayType = s.fadeType;
    t.bgOverlayColor = s.fadeColor.name();
    t.bgOverlayOpacity = s.fadeOpacity;
    t.bgOverlaySize = s.fadeSize;
    t.bgGrain = 0;
    BackgroundOverlay::paint(p, cover, t);

    // 3) moldura
    if (s.border) {
        const qreal i = s.borderInset + s.borderWidth / 2;
        p.setPen(QPen(s.borderColor, s.borderWidth, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(i, i, kW - 2 * i, kH - 2 * i));
    }

    // onde o anel abre espaço pro título: a caixa dele, com uma folga. Sem os
    // textos (a textura do menu) o anel fica inteiro.
    QPainterPath gap;
    for (const Layer& l : s.layers) {
        if (!withText || l.role != QLatin1String("title") || !l.isText() || l.hidden) continue;
        if (layerText(l, title, author).trimmed().isEmpty()) continue;
        QPainterPath box;
        box.addRect(layerBox(l, title, author).adjusted(-16, -1.6, 16, 0));
        const QPointF c = pivot(l);
        QTransform t;
        t.translate(c.x(), c.y());
        t.rotate(l.angle);
        t.translate(-c.x(), -c.y());
        gap = t.map(box);
        break;
    }

    // 4) camadas, de baixo pra cima
    for (const Layer& l : s.layers) {
        if (l.hidden || l.id == skipId) continue;
        if (!withText && l.isText() && !l.isSymbol()) continue;
        paintLayer(p, l, title, author, gap.isEmpty() ? nullptr : &gap);
    }

    // 5) grão por cima de tudo (como no Cover)
    if (s.grain > 0) {
        t.bgOverlayType = 0;
        t.bgGrain = s.grain;
        t.bgGrainSize = s.grainSize;
        BackgroundOverlay::paint(p, cover, t);
    }
    return out;
}

// ── cores da foto e contraste ──
QList<QColor> photoPalette(const Spec& s)
{
    const QImage im = photo(s, QSize(48, 72));
    if (im.isNull()) return {};
    struct B { double r = 0, g = 0, b = 0; int n = 0; };
    QHash<int, B> bk;
    for (int y = 0; y < im.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x) {
            const QRgb c = line[x];
            const int key = ((qRed(c) >> 4) << 8) | ((qGreen(c) >> 4) << 4) | (qBlue(c) >> 4);
            B& b = bk[key];
            b.r += qRed(c); b.g += qGreen(c); b.b += qBlue(c); ++b.n;
        }
    }
    struct C { double r, g, b; int n; };
    QVector<C> cols;
    for (const B& b : std::as_const(bk)) cols << C{ b.r / b.n, b.g / b.n, b.b / b.n, b.n };
    std::sort(cols.begin(), cols.end(), [](const C& a, const C& b) { return a.n > b.n; });
    auto dist = [](const C& a, const C& b) { return std::hypot(a.r - b.r, (a.g - b.g) * 1.2, a.b - b.b); };
    QVector<C> picked;
    for (const C& c : cols) {
        if (picked.size() >= 6) break;
        bool far = true;
        for (const C& p : picked) if (dist(p, c) <= 52) { far = false; break; }
        if (far) picked << c;
    }
    auto lum = [](const C& c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; };
    QVector<C> sorted;
    for (const C& c : cols) if (c.n > 2) sorted << c;
    std::sort(sorted.begin(), sorted.end(), [&](const C& a, const C& b) { return lum(a) < lum(b); });
    if (!sorted.isEmpty()) {
        for (const C& ex : { sorted.last(), sorted.first() }) {
            bool far = true;
            for (const C& p : picked) if (dist(p, ex) <= 30) { far = false; break; }
            if (far) picked << ex;
        }
    }
    QList<QColor> out;
    for (int i = 0; i < picked.size() && i < 8; ++i)
        out << QColor(qRound(picked.at(i).r), qRound(picked.at(i).g), qRound(picked.at(i).b));
    return out;
}

qreal contrastRatio(const Spec& s, const Layer& l, const QString& title, const QString& author)
{
    if (!l.isText() || isMetal(l.bevel) || l.strokeWidth > 1.5 || l.hidden) return 0;
    if (l.color.alpha() < 40) return 0;
    const QRectF b = layerBox(l, title, author);
    if (b.width() < 2) return 0;
    const QSize sz(180, 270);
    const QImage bg = render(s, sz, true, title, author, l.id);
    const qreal k = sz.width() / kW;
    const QRect r = QRectF(b.x() * k, b.y() * k, b.width() * k, b.height() * k).toAlignedRect().intersected(bg.rect());
    if (r.isEmpty()) return 0;
    auto lin = [](double v) { v /= 255.0; return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    double sum = 0;
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(bg.constScanLine(y));
        for (int x = r.left(); x <= r.right(); ++x) {
            const QRgb c = line[x];
            sum += 0.2126 * lin(qRed(c)) + 0.7152 * lin(qGreen(c)) + 0.0722 * lin(qBlue(c));
            ++n;
        }
    }
    if (!n) return 0;
    const double bgL = sum / n;
    const double tL = 0.2126 * lin(l.color.red()) + 0.7152 * lin(l.color.green()) + 0.0722 * lin(l.color.blue());
    return (qMax(bgL, tL) + 0.05) / (qMin(bgL, tL) + 0.05);
}

// ── modelos e estilos ──
namespace {

const char* const kTemplateNames[] = {
    QT_TRANSLATE_NOOP("QuickCover", "Thriller"),
    QT_TRANSLATE_NOOP("QuickCover", "Romance"),
    QT_TRANSLATE_NOOP("QuickCover", "Fantasia"),
    QT_TRANSLATE_NOOP("QuickCover", "Literário"),
    QT_TRANSLATE_NOOP("QuickCover", "Ficção científica"),
    QT_TRANSLATE_NOOP("QuickCover", "Terror"),
    QT_TRANSLATE_NOOP("QuickCover", "Minimalista"),
    QT_TRANSLATE_NOOP("QuickCover", "Título de lado"),
};

const char* const kStyleNames[] = {
    QT_TRANSLATE_NOOP("QuickCover", "Dourado em arco"),
    QT_TRANSLATE_NOOP("QuickCover", "Entalhado na pedra"),
    QT_TRANSLATE_NOOP("QuickCover", "Relevo clássico"),
    QT_TRANSLATE_NOOP("QuickCover", "Neon"),
    QT_TRANSLATE_NOOP("QuickCover", "Thriller"),
    QT_TRANSLATE_NOOP("QuickCover", "Romance"),
    QT_TRANSLATE_NOOP("QuickCover", "Prata fria"),
    QT_TRANSLATE_NOOP("QuickCover", "Gótico"),
    QT_TRANSLATE_NOOP("QuickCover", "Máquina de escrever"),
    QT_TRANSLATE_NOOP("QuickCover", "Só o contorno"),
    QT_TRANSLATE_NOOP("QuickCover", "Cobre medieval"),
    QT_TRANSLATE_NOOP("QuickCover", "Degradê de pôr do sol"),
};

QColor hex(const char* h) { return QColor(QLatin1String(h)); }

} // namespace

int templateCount() { return int(std::size(kTemplateNames)); }
QString templateName(int i) { return i >= 0 && i < templateCount() ? tl(kTemplateNames[i]) : QString(); }

Spec applyTemplate(const Spec& in, int i)
{
    Spec s = in;
    // os detalhes do modelo anterior saem; o que a pessoa pôs fica
    for (int k = s.layers.size() - 1; k >= 0; --k)
        if (s.layers.at(k).id.startsWith(QLatin1String("tpl_"))) s.layers.removeAt(k);
    Layer* ti = nullptr;
    Layer* au = nullptr;
    for (Layer& l : s.layers) {
        if (!ti && l.role == QLatin1String("title")) ti = &l;
        if (!au && l.role == QLatin1String("author")) au = &l;
    }
    Layer dummyT, dummyA;
    Layer& T = ti ? *ti : dummyT;
    Layer& A = au ? *au : dummyA;
    T = resetLook(T);
    A = resetLook(A);
    auto fade = [&](int type, const char* color, int op, int size, int grain) {
        s.fadeType = type;
        s.fadeColor = hex(color);
        s.fadeOpacity = op;
        s.fadeSize = size;
        s.grain = grain;
    };
    auto place = [](Layer& l, qreal x, qreal y, qreal mw, const char* fam, qreal fs) {
        l.x = x; l.y = y; l.maxWidth = mw; l.family = QLatin1String(fam); l.fontSize = fs;
    };
    QVector<Layer> acc;
    auto accent = [&](const char* shape, qreal x, qreal y, qreal w, qreal h, const char* color, qreal sw = 0) {
        Layer a;
        a.kind = QStringLiteral("shape");
        a.shape = QLatin1String(shape);
        a.x = x; a.y = y; a.width = w; a.height = h;
        a.color = hex(color);
        a.strokeColor = Qt::white;
        a.strokeWidth = sw;
        acc << a;
    };
    const char* key = "x";
    switch (i) {
    case 0:
        key = "thriller";
        fade(Theme::OverlayBoth, "#000000", 85, 42, 18);
        place(T, .5, .6, .9, "Bebas Neue", 150); T.upper = true; T.lineHeight = .88; T.letterSpacing = 2; T.shadowBlur = 24;
        place(A, .5, .07, .9, "Oswald", 36); A.upper = true; A.letterSpacing = 12;
        accent("rect", .5, .57, .2, .006, "#e11d48");
        break;
    case 1:
        key = "romance";
        fade(Theme::OverlayBottom, "#3b0a1e", 70, 50, 0);
        place(T, .5, .64, .9, "Great Vibes", 118); T.lineHeight = 1; T.color = hex("#fff1f2"); T.shadowBlur = 16; T.shadowColor = hex("#4c0519");
        place(A, .5, .9, .8, "Cormorant Garamond", 34); A.upper = true; A.letterSpacing = 10; A.color = hex("#ffe4e6");
        break;
    case 2:
        key = "fantasy";
        fade(Theme::OverlayVignette, "#05030a", 85, 55, 12);
        place(T, .5, .07, .9, "Cinzel", 84); T.bold = true; T.curve = 28; T.lineHeight = 1.05; T.bevel = QStringLiteral("gold"); T.bevelStrength = 4; T.shadowBlur = 18;
        place(A, .5, .9, .8, "Cinzel", 34); A.letterSpacing = 6; A.color = hex("#f5e6c8"); A.shadowBlur = 10;
        break;
    case 3:
        key = "literary";
        fade(Theme::OverlayNone, "#000000", 70, 45, 22);
        place(T, .5, .12, .72, "EB Garamond", 74); T.italic = true; T.lineHeight = 1.15; T.shadowBlur = 8;
        place(A, .5, .31, .7, "EB Garamond", 30); A.upper = true; A.letterSpacing = 8;
        accent("line", .5, .287, .12, .002, "#ffffff", 2);
        break;
    case 4:
        key = "scifi";
        fade(Theme::OverlayTop, "#020617", 85, 45, 0);
        place(T, .5, .08, .92, "Orbitron", 72); T.bold = true; T.upper = true; T.letterSpacing = 10; T.color = hex("#e0f2fe"); T.glowSize = 22; T.glowColor = hex("#22d3ee");
        place(A, .5, .92, .9, "Orbitron", 28); A.upper = true; A.letterSpacing = 14; A.color = hex("#a5f3fc");
        break;
    case 5:
        key = "horror";
        fade(Theme::OverlayVignette, "#000000", 95, 70, 40);
        place(T, .5, .68, .92, "Creepster", 128); T.lineHeight = .95; T.color = hex("#dc2626"); T.shadowBlur = 20; T.shadowY = 6;
        place(A, .5, .07, .9, "Special Elite", 34); A.upper = true; A.letterSpacing = 6; A.color = hex("#e5e5e5");
        break;
    case 6:
        key = "minimal";
        fade(Theme::OverlayBottom, "#000000", 60, 55, 0);
        place(T, .08, .64, .84, "Space Grotesk", 92); T.align = QStringLiteral("left"); T.bold = true; T.lineHeight = .95; T.letterSpacing = -2;
        place(A, .08, .9, .8, "Space Grotesk", 30); A.align = QStringLiteral("left"); A.color = QColor(255, 255, 255, 204);
        accent("rect", .13, .615, .1, .005, "#ffffff");
        break;
    case 7:
        key = "vertical";
        fade(Theme::OverlayVignette, "#000000", 60, 50, 10);
        place(T, .14, .08, .84, "Playfair Display", 76); T.vertical = true; T.align = QStringLiteral("left"); T.bold = true; T.upper = true; T.lineHeight = 1.05; T.shadowBlur = 14;
        place(A, .62, .92, .6, "Playfair Display", 32); A.italic = true;
        break;
    default:
        return s;
    }
    for (int k = 0; k < acc.size(); ++k) {
        acc[k].id = QStringLiteral("tpl_%1_%2").arg(QLatin1String(key)).arg(k);
        acc[k].name = tl(QT_TRANSLATE_NOOP("QuickCover", "Detalhe do modelo"));
    }
    // o detalhe entra logo acima do fundo
    s.layers = acc + s.layers;
    return s;
}

int styleCount() { return int(std::size(kStyleNames)); }
QString styleName(int i) { return i >= 0 && i < styleCount() ? tl(kStyleNames[i]) : QString(); }

void applyStyle(Layer& l, int i)
{
    const Layer keep = l;
    Layer n = resetLook(l);
    n.maxWidth = keep.maxWidth;
    n.align = keep.align;
    n.angle = keep.angle;
    switch (i) {
    case 0: n.family = QStringLiteral("Cinzel"); n.bold = true; n.curve = 26; n.bevel = QStringLiteral("gold"); n.bevelStrength = 4; n.shadowBlur = 18; n.upper = true; n.letterSpacing = 2; break;
    case 1: n.family = QStringLiteral("Cinzel"); n.bold = true; n.bevel = QStringLiteral("engrave"); n.bevelStrength = 6; n.color = hex("#d9d2c5"); break;
    case 2: n.family = QStringLiteral("Playfair Display"); n.bold = true; n.bevel = QStringLiteral("emboss"); n.bevelStrength = 5; n.color = hex("#f6efe3"); n.shadowBlur = 10; break;
    case 3: n.family = QStringLiteral("Orbitron"); n.bold = true; n.upper = true; n.letterSpacing = 8; n.color = hex("#e0f2fe"); n.glowSize = 22; n.glowColor = hex("#22d3ee"); break;
    case 4: n.family = QStringLiteral("Bebas Neue"); n.upper = true; n.lineHeight = .88; n.letterSpacing = 2; n.shadowBlur = 24; break;
    case 5: n.family = QStringLiteral("Great Vibes"); n.color = hex("#fff1f2"); n.shadowBlur = 16; n.shadowColor = hex("#4c0519"); break;
    case 6: n.family = QStringLiteral("Cormorant Garamond"); n.bold = true; n.upper = true; n.letterSpacing = 10; n.bevel = QStringLiteral("silver"); n.bevelStrength = 3; break;
    case 7: n.family = QStringLiteral("UnifrakturMaguntia"); n.color = hex("#e8d8b8"); n.strokeWidth = 1.5; n.shadowBlur = 10; break;
    case 8: n.family = QStringLiteral("Special Elite"); n.letterSpacing = 2; n.color = hex("#f1ead8"); n.shadowBlur = 4; break;
    case 9: n.family = QStringLiteral("Anton"); n.upper = true; n.letterSpacing = 3; n.color = QColor(255, 255, 255, 0); n.strokeWidth = 2.5; n.strokeColor = Qt::white; break;
    case 10: n.family = QStringLiteral("Uncial Antiqua"); n.bevel = QStringLiteral("copper"); n.bevelStrength = 4; n.shadowBlur = 12; break;
    case 11: n.family = QStringLiteral("Abril Fatface"); n.gradient = true; n.color = hex("#ffd27a"); n.color2 = hex("#d9466f"); n.gradientAngle = 0; n.shadowBlur = 12; break;
    default: return;
    }
    l = n;
}

// ── listas ──
QList<Choice> finishes()
{
    return {
        { QStringLiteral("none"), tl(QT_TRANSLATE_NOOP("QuickCover", "Nenhum")) }, { QStringLiteral("emboss"), tl(QT_TRANSLATE_NOOP("QuickCover", "Relevo")) },
        { QStringLiteral("engrave"), tl(QT_TRANSLATE_NOOP("QuickCover", "Entalhe")) }, { QStringLiteral("laser"), tl(QT_TRANSLATE_NOOP("QuickCover", "Laser")) },
        { QStringLiteral("gold"), tl(QT_TRANSLATE_NOOP("QuickCover", "Ouro")) }, { QStringLiteral("silver"), tl(QT_TRANSLATE_NOOP("QuickCover", "Prata")) },
        { QStringLiteral("copper"), tl(QT_TRANSLATE_NOOP("QuickCover", "Cobre")) }, { QStringLiteral("custom"), tl(QT_TRANSLATE_NOOP("QuickCover", "Metal na cor")) },
    };
}

QList<Choice> filters()
{
    return {
        { QStringLiteral("none"), tl(QT_TRANSLATE_NOOP("QuickCover", "Original")) }, { QStringLiteral("bw"), tl(QT_TRANSLATE_NOOP("QuickCover", "P&B")) },
        { QStringLiteral("bw-warm"), tl(QT_TRANSLATE_NOOP("QuickCover", "P&B quente")) }, { QStringLiteral("sepia"), tl(QT_TRANSLATE_NOOP("QuickCover", "Sépia")) },
        { QStringLiteral("vintage"), tl(QT_TRANSLATE_NOOP("QuickCover", "Vintage")) }, { QStringLiteral("fade"), tl(QT_TRANSLATE_NOOP("QuickCover", "Desbotado")) },
        { QStringLiteral("warm"), tl(QT_TRANSLATE_NOOP("QuickCover", "Quente")) }, { QStringLiteral("cool"), tl(QT_TRANSLATE_NOOP("QuickCover", "Frio")) },
        { QStringLiteral("noir"), tl(QT_TRANSLATE_NOOP("QuickCover", "Noir")) }, { QStringLiteral("dramatic"), tl(QT_TRANSLATE_NOOP("QuickCover", "Dramático")) },
        { QStringLiteral("negative"), tl(QT_TRANSLATE_NOOP("QuickCover", "Negativo")) },
    };
}

QList<Choice> shapes()
{
    return {
        { QStringLiteral("rect"), tl(QT_TRANSLATE_NOOP("QuickCover", "Retângulo")) }, { QStringLiteral("circle"), tl(QT_TRANSLATE_NOOP("QuickCover", "Círculo")) },
        { QStringLiteral("triangle"), tl(QT_TRANSLATE_NOOP("QuickCover", "Triângulo")) }, { QStringLiteral("diamond"), tl(QT_TRANSLATE_NOOP("QuickCover", "Losango")) },
        { QStringLiteral("line"), tl(QT_TRANSLATE_NOOP("QuickCover", "Linha")) },
    };
}

QString symbolGlyphs()
{
    return QString::fromUtf8(
        "★☆✦✧✩✪✫✬✭✮✯✰●○◉◎◈◐◑▲△▼▽◆◇♦⬡⬢✕✖✚✛✜✝✞✟✠†‡→←↑↓↗↘⇒⇐➔➜➤✿❀❁✽✾❋❊❈❇❆❅❃⚜☽☾☀☁⚡❄☄⊕⊗⊙⚔"
        "🗡🛡⚙⚛ΩΔΣΦΨΛΘΞαβγπ§¶№«»‹›—…⸻⁂※⌘⌛⏳♠♣♥♢♤♧♡☩☨☦☥☧☬☫✡☪☮☯⚓⚖⚗⚘⚚⚝⚹⚸☤⚕");
}

QStringList symbolFamilies()
{
    return { QStringLiteral("Segoe UI Symbol"), QStringLiteral("Noto Sans Symbols 2"), QStringLiteral("Noto Sans Symbols"),
             QStringLiteral("Segoe UI Emoji"), QStringLiteral("Apple Symbols"), QStringLiteral("DejaVu Sans") };
}

// ── o resto ──
QString flatLine(const QString& s)
{
    QString out = s;
    out.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return out.simplified();
}

QString shownText(const Layer& l, const QString& field)
{
    if (!l.isProjectField()) return l.text;
    if (!l.layout.isEmpty() && flatLine(l.layout) == field.simplified()) return l.layout;
    return field;
}

QString toDataUrl(const QImage& img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.convertToFormat(QImage::Format_RGB32).save(&buf, "JPEG", CoverUtils::kJpegQuality);
    return QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(bytes.toBase64());
}

namespace { QStringList& familiesStore() { static QStringList f; return f; } }
void setBundledFamilies(const QStringList& families) { familiesStore() = families; }
QStringList bundledFamilies() { return familiesStore(); }

QStringList imageNames()
{
    const QString dir = imagesDir();
    if (dir.isEmpty()) return {};
    return QDir(dir).entryList({ QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
                                 QStringLiteral("*.png"), QStringLiteral("*.webp") },
                               QDir::Files, QDir::Name | QDir::IgnoreCase);
}

QPixmap thumbnail(const QString& name, const QSize& size)
{
    static QHash<QString, QPixmap> cache;
    const QString key = name + QLatin1Char('@') + QString::number(size.width()) + QLatin1Char('x') + QString::number(size.height());
    auto it = cache.find(key);
    if (it != cache.end()) return it.value();
    QImageReader reader(imagesDir() + QLatin1Char('/') + name);
    reader.setAutoTransform(true);
    // decodifica já pequeno (o JPEG reduz na leitura): ~200 fotos de 1920px
    // abrindo inteiras travariam a gaveta
    const QSize full = reader.size();
    if (full.isValid()) {
        const qreal scale = qMax(qreal(size.width() * 2) / full.width(), qreal(size.height() * 2) / full.height());
        if (scale < 1.0) reader.setScaledSize((QSizeF(full) * scale).toSize());
    }
    const QPixmap pm = QPixmap::fromImage(coverCrop(reader.read(), size));
    cache.insert(key, pm);
    return pm;
}

} // namespace QuickCover
