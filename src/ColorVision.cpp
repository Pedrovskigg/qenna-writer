#include "ColorVision.h"

#include "Theme.h"

#include <QHash>
#include <functional>
#include <QRegularExpression>
#include <QSettings>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>

namespace ColorVision {

namespace {

constexpr const char* kKey = "a11y/colorVision";

Mode& current()
{
    static Mode m = []() {
        const int v = QSettings().value(QString::fromLatin1(kKey), 0).toInt();
        return (v >= Normal && v <= Tritan) ? Mode(v) : Normal;
    }();
    return m;
}

// Matiz alvo de cada papel, por modo (graus). Sucesso azul, perigo no
// vermelho/vermelhão, aviso amarelo, informação ciano: o par que mais se
// confundia passa de ~ΔE 10 pra ~ΔE 40 na simulação.
int targetHue(Mode m, Role r)
{
    switch (r) {
    case Success: return 235;
    case Warning: return 60;
    case Danger:  return m == Protan ? 20 : m == Deutan ? 0 : 345;
    case Info:    return m == Tritan ? 180 : 190;
    }
    return 0;
}

// As 8 cores da paleta de marcadores (MarkerPickPopup::kPalette), na mesma ordem.
const char* const kPalette[8] = {
    "#ffd54f", "#ff8a80", "#80d8ff", "#a5d6a7", "#ce93d8", "#ffab91", "#ef9a9a", "#80cbc4" };
// O que cada uma vira na tela, por modo. Todas únicas entre os três modos (a
// volta pra original não depende de saber em que modo o texto foi salvo) e
// com luminância > 0,25: o texto por cima continua preto.
const char* const kDisplay[3][8] = {
    /* protan */ { "#f8f8bf", "#f9c8d0", "#eebff8", "#88f288", "#f075b3", "#f1a57e", "#f0758a", "#8888f2" },
    /* deutan */ { "#f6f6ac", "#f8bff8", "#758af0", "#f0f075", "#e088f2", "#f0758b", "#f075b4", "#acf6c5" },
    /* tritan */ { "#e9f9c8", "#f07575", "#759ef0", "#9ef075", "#9e75f0", "#f8d2bf", "#f49ab8", "#75f0f0" },
};

int paletteIndex(QRgb rgb)
{
    for (int i = 0; i < 8; ++i)
        if (QColor(QLatin1String(kPalette[i])).rgb() == rgb) return i;
    return -1;
}

// cor trocada (de qualquer modo) → índice na paleta
const QHash<QRgb, int>& displayIndex()
{
    static const QHash<QRgb, int> h = []() {
        QHash<QRgb, int> out;
        for (int m = 0; m < 3; ++m)
            for (int i = 0; i < 8; ++i) out.insert(QColor(QLatin1String(kDisplay[m][i])).rgb(), i);
        return out;
    }();
    return h;
}

QString cssOf(const QColor& c, bool rgba)
{
    if (!rgba) return c.name();
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue())
        .arg(QString::number(c.alphaF(), 'f', 3));
}

// Troca as cores de fundo de um HTML do Qt: "background-color:#rrggbb".
QString mapBackgrounds(const QString& html, const std::function<QColor(const QColor&)>& fn)
{
    if (!html.contains(QLatin1String("background-color:#"))) return html;
    static const QRegularExpression re(QStringLiteral("background-color:(#[0-9a-fA-F]{6})"));
    QString out;
    out.reserve(html.size());
    qsizetype last = 0;
    auto it = re.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const QColor c(m.captured(1));
        const QColor n = fn(c);
        if (n.rgb() == c.rgb()) continue;
        out += QStringView(html).mid(last, m.capturedStart(1) - last);
        out += n.name();
        last = m.capturedEnd(1);
    }
    if (last == 0) return html;
    out += QStringView(html).mid(last);
    return out;
}

} // namespace

Notifier* notifier()
{
    static Notifier* n = new Notifier;
    return n;
}

Mode mode() { return current(); }

void setMode(Mode m)
{
    if (m == current()) return;
    current() = m;
    QSettings().setValue(QString::fromLatin1(kKey), int(m));
    emit notifier()->changed();
}

QString semantic(const QString& themeColor, Role role)
{
    const Mode m = current();
    if (m == Normal || themeColor.isEmpty()) return themeColor;
    const QColor c = Theme::toColor(themeColor);
    if (!c.isValid()) return themeColor;
    float h, s, l, a;
    c.getHslF(&h, &s, &l, &a);
    QColor out = QColor::fromHslF(targetHue(m, role) / 360.0f, qMax(s, 0.45f), l, a);
    return cssOf(out, themeColor.trimmed().startsWith(QLatin1String("rgba(")));
}

QColor markerOriginal(const QColor& shown)
{
    if (!shown.isValid()) return shown;
    const auto it = displayIndex().constFind(shown.rgb());
    if (it == displayIndex().constEnd()) return shown;
    return QColor(QLatin1String(kPalette[it.value()]));
}

QColor markerDisplay(const QColor& stored)
{
    const QColor orig = markerOriginal(stored);
    const Mode m = current();
    if (m == Normal) return orig;
    const int i = paletteIndex(orig.rgb());
    if (i < 0) return orig;   // cor personalizada: fica como a pessoa escolheu
    return QColor(QLatin1String(kDisplay[int(m) - 1][i]));
}

QString markerHtmlForDisplay(const QString& html)
{
    return mapBackgrounds(html, [](const QColor& c) { return markerDisplay(c); });
}

QString markerHtmlForStorage(const QString& html)
{
    return mapBackgrounds(html, [](const QColor& c) { return markerOriginal(c); });
}

void recolorMarkers(QTextDocument* doc)
{
    if (!doc) return;
    struct Fix { int from, to; QColor color; };
    QList<Fix> fixes;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid()) continue;
            const QTextCharFormat fmt = f.charFormat();
            if (fmt.background().style() == Qt::NoBrush) continue;
            const QColor now = fmt.background().color();
            const QColor want = markerDisplay(now);
            if (want.rgb() != now.rgb()) fixes.append({ f.position(), f.position() + f.length(), want });
        }
    }
    if (fixes.isEmpty()) return;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const Fix& fx : std::as_const(fixes)) {
        c.setPosition(fx.from);
        c.setPosition(fx.to, QTextCursor::KeepAnchor);
        QTextCharFormat fmt;
        fmt.setBackground(fx.color);
        c.mergeCharFormat(fmt);
    }
    c.endEditBlock();
}

} // namespace ColorVision
