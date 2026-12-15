#include "ScriptCanvas.h"

#include "PanelGlass.h"

#include <QConicalGradient>
#include <QFontMetricsF>
#include <QHash>
#include <QJSEngine>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPixmap>
#include <QRegularExpression>

#include <cmath>

namespace ScriptTheme {

namespace {

constexpr double kPi = 3.14159265358979323846;

double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// "rgba(10, 20, 30, .5)", "rgb(10 20 30 / 50%)", "hsla(200, 50%, 40%, .3)"
QColor parseFunctional(const QString& s)
{
    const int open = s.indexOf(QLatin1Char('('));
    const int close = s.lastIndexOf(QLatin1Char(')'));
    if (open < 0 || close < open) return {};
    const QString fn = s.left(open).trimmed().toLower();
    QString body = s.mid(open + 1, close - open - 1);
    body.replace(QLatin1Char('/'), QLatin1Char(' '));
    body.replace(QLatin1Char(','), QLatin1Char(' '));
    const QStringList parts = body.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() < 3) return {};
    auto num = [](const QString& p, double full, bool* pct) {
        QString t = p.trimmed();
        *pct = t.endsWith(QLatin1Char('%'));
        if (*pct) t.chop(1);
        if (t.endsWith(QLatin1String("deg"))) t.chop(3);
        bool ok = false;
        const double v = t.toDouble(&ok);
        if (!ok) return 0.0;
        return *pct ? v / 100.0 * full : v;
    };
    bool pct = false;
    double a = 1;
    if (parts.size() >= 4) a = clamp01(num(parts[3], 1.0, &pct));
    if (fn.startsWith(QLatin1String("rgb"))) {
        const double r = num(parts[0], 255, &pct), g = num(parts[1], 255, &pct), b = num(parts[2], 255, &pct);
        return QColor::fromRgbF(float(clamp01(r / 255)), float(clamp01(g / 255)), float(clamp01(b / 255)), float(a));
    }
    if (fn.startsWith(QLatin1String("hsl"))) {
        double h = num(parts[0], 360, &pct);
        h = std::fmod(std::fmod(h, 360.0) + 360.0, 360.0);
        const double sat = clamp01(num(parts[1], 1, &pct)), l = clamp01(num(parts[2], 1, &pct));
        return QColor::fromHslF(float(h / 360.0), float(sat), float(l), float(a));
    }
    return {};
}

QPainter::CompositionMode compositionFor(const QString& op, bool* ok)
{
    static const QHash<QString, QPainter::CompositionMode> map = {
        { QStringLiteral("source-over"), QPainter::CompositionMode_SourceOver },
        { QStringLiteral("source-in"), QPainter::CompositionMode_SourceIn },
        { QStringLiteral("source-out"), QPainter::CompositionMode_SourceOut },
        { QStringLiteral("source-atop"), QPainter::CompositionMode_SourceAtop },
        { QStringLiteral("destination-over"), QPainter::CompositionMode_DestinationOver },
        { QStringLiteral("destination-in"), QPainter::CompositionMode_DestinationIn },
        { QStringLiteral("destination-out"), QPainter::CompositionMode_DestinationOut },
        { QStringLiteral("destination-atop"), QPainter::CompositionMode_DestinationAtop },
        { QStringLiteral("lighter"), QPainter::CompositionMode_Plus },
        { QStringLiteral("copy"), QPainter::CompositionMode_Source },
        { QStringLiteral("xor"), QPainter::CompositionMode_Xor },
        { QStringLiteral("multiply"), QPainter::CompositionMode_Multiply },
        { QStringLiteral("screen"), QPainter::CompositionMode_Screen },
        { QStringLiteral("overlay"), QPainter::CompositionMode_Overlay },
        { QStringLiteral("darken"), QPainter::CompositionMode_Darken },
        { QStringLiteral("lighten"), QPainter::CompositionMode_Lighten },
        { QStringLiteral("color-dodge"), QPainter::CompositionMode_ColorDodge },
        { QStringLiteral("color-burn"), QPainter::CompositionMode_ColorBurn },
        { QStringLiteral("hard-light"), QPainter::CompositionMode_HardLight },
        { QStringLiteral("soft-light"), QPainter::CompositionMode_SoftLight },
        { QStringLiteral("difference"), QPainter::CompositionMode_Difference },
        { QStringLiteral("exclusion"), QPainter::CompositionMode_Exclusion },
    };
    auto it = map.constFind(op.trimmed().toLower());
    *ok = it != map.constEnd();
    return *ok ? it.value() : QPainter::CompositionMode_SourceOver;
}

// "italic bold 14px 'Courier Prime', monospace"
QFont parseFont(const QString& css, bool* ok)
{
    static QHash<QString, QFont> cache;
    auto it = cache.constFind(css);
    if (it != cache.constEnd()) { *ok = true; return it.value(); }
    static const QRegularExpression re(QStringLiteral("(\\d+(?:\\.\\d+)?)(px|pt)(?:\\s*/\\s*\\S+)?\\s+(.+)$"));
    const QRegularExpressionMatch m = re.match(css.trimmed());
    if (!m.hasMatch()) { *ok = false; return {}; }
    QFont f;
    const QString before = css.left(m.capturedStart(0)).toLower();
    QStringList fams;
    for (QString fam : m.captured(3).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        fam = fam.trimmed();
        if (fam.startsWith(QLatin1Char('"')) || fam.startsWith(QLatin1Char('\''))) fam = fam.mid(1, fam.size() - 2);
        if (fam == QLatin1String("serif")) fam = QStringLiteral("Georgia");
        else if (fam == QLatin1String("sans-serif")) fam = QStringLiteral("Segoe UI");
        else if (fam == QLatin1String("monospace")) fam = QStringLiteral("Consolas");
        fams << fam;
    }
    f.setFamilies(fams);
    const double size = m.captured(1).toDouble();
    if (m.captured(2) == QLatin1String("pt")) f.setPointSizeF(qMax(1.0, size));
    else f.setPixelSize(qMax(1, int(std::lround(size))));
    if (before.contains(QLatin1String("italic"))) f.setItalic(true);
    if (before.contains(QLatin1String("bold"))) f.setWeight(QFont::Bold);
    else {
        static const QRegularExpression w(QStringLiteral("\\b([1-9]00)\\b"));
        const auto wm = w.match(before);
        if (wm.hasMatch()) f.setWeight(QFont::Weight(wm.captured(1).toInt()));
    }
    f.setHintingPreference(QFont::PreferNoHinting);
    if (cache.size() > 200) cache.clear();
    cache.insert(css, f);
    *ok = true;
    return f;
}

} // namespace

// ============================================================ cor

QColor ScriptContext::parseColor(const QString& css)
{
    static QHash<QString, QColor> cache;
    auto it = cache.constFind(css);
    if (it != cache.constEnd()) return it.value();
    const QString s = css.trimmed();
    QColor c;
    if (s.startsWith(QLatin1Char('#'))) {
        // CSS: #rgba e #rrggbbaa têm o alfa no fim; o Qt lê #aarrggbb
        const QString h = s.mid(1);
        if (h.size() == 4 || h.size() == 8) {
            const int n = h.size() / 4;
            auto ch = [&](int i) {
                QString part = h.mid(i * n, n);
                if (n == 1) part += part;
                return part.toInt(nullptr, 16);
            };
            c = QColor(ch(0), ch(1), ch(2), ch(3));
        } else {
            c = QColor::fromString(s);
        }
    } else if (s.contains(QLatin1Char('('))) {
        c = parseFunctional(s);
    } else if (s.compare(QLatin1String("transparent"), Qt::CaseInsensitive) == 0) {
        c = QColor(0, 0, 0, 0);
    } else {
        c = QColor::fromString(s.toLower());
    }
    if (!c.isValid()) c = QColor(0, 0, 0, 0);
    if (cache.size() > 4000) cache.clear();
    cache.insert(css, c);
    return c;
}

// ============================================================ imagem e tela

ScriptSurface::ScriptSurface(QJSEngine* engine, int w, int h, QObject* parent)
    : QObject(parent), m_engine(engine),
      m_img(qBound(1, w, 8192), qBound(1, h, 8192), QImage::Format_ARGB32_Premultiplied)
{
    m_img.fill(Qt::transparent);
}

ScriptSurface::~ScriptSurface()
{
    if (m_ctx) m_ctx->finishImage();
}

QJSValue ScriptSurface::getContext(const QString& kind)
{
    if (kind != QLatin1String("2d")) return QJSValue(QJSValue::NullValue);
    if (!m_ctx) {
        m_ctx = new ScriptContext(m_engine, this);
        QJSEngine::setObjectOwnership(m_ctx, QJSEngine::CppOwnership);
        m_ctx->bindImage(&m_img);
    }
    // o mesmo QObject devolve sempre o mesmo invólucro; guardar o QJSValue aqui seguraria a tela viva pra sempre
    return m_engine->newQObject(m_ctx);
}

const QImage& ScriptSurface::image()
{
    if (m_ctx) m_ctx->finishImage();
    return m_img;
}

ScriptGradient::ScriptGradient(const QGradient& g, QObject* parent)
    : QObject(parent), m_g(g)
{
    m_g.setSpread(QGradient::PadSpread);
}

void ScriptGradient::addColorStop(double offset, const QString& color)
{
    m_g.setColorAt(clamp01(offset), ScriptContext::parseColor(color));
}

// ============================================================ contexto

ScriptContext::ScriptContext(QJSEngine* engine, QObject* parent)
    : QObject(parent), m_engine(engine)
{
    bool ok = false;
    m_st.qfont = parseFont(m_st.fontName, &ok);
    m_path.setFillRule(Qt::WindingFill);
}

ScriptContext::~ScriptContext()
{
    finishImage();
}

void ScriptContext::bind(QPainter* p)
{
    m_ext = p;
    m_base = p ? p->worldTransform() : QTransform();
    m_stack.clear();
    m_st = State();
    bool ok = false;
    m_st.qfont = parseFont(m_st.fontName, &ok);
    m_path = QPainterPath();
    m_path.setFillRule(Qt::WindingFill);
    m_hasPoint = false;
}

void ScriptContext::unbind()
{
    // o roteiro pode ter esquecido um save() aberto: o pincel de fora volta como veio
    if (m_ext) {
        while (!m_stack.isEmpty()) { m_stack.removeLast(); m_ext->restore(); }
        m_ext->setWorldTransform(m_base);
        m_ext->setOpacity(1);
        m_ext->setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    m_ext = nullptr;
}

void ScriptContext::bindImage(QImage* img)
{
    m_img = img;
}

QJSValue ScriptContext::canvas() const
{
    if (auto* s = qobject_cast<ScriptSurface*>(parent())) return m_engine->newQObject(s);
    return QJSValue(QJSValue::NullValue);
}

void ScriptContext::finishImage()
{
    if (m_own) {
        while (!m_stack.isEmpty()) { m_stack.removeLast(); m_own->restore(); }
        m_own->end();
        m_own.reset();
    }
}

QPainter* ScriptContext::painter()
{
    if (m_ext) return m_ext;
    if (!m_img) return nullptr;
    if (!m_own) {
        m_own = std::make_unique<QPainter>(m_img);
        m_own->setRenderHint(QPainter::Antialiasing, true);
        m_own->setRenderHint(QPainter::SmoothPixmapTransform, true);
        m_own->setRenderHint(QPainter::TextAntialiasing, true);
        m_base = QTransform();
        // a transformação e o estado continuam os do roteiro (o pincel pode ter sido fechado pra virar fonte)
        m_own->setWorldTransform(m_base);
        // os save() abertos não sobrevivem a um fechamento; o estado sim (fica em m_st)
        m_stack.clear();
    }
    return m_own.get();
}

QBrush ScriptContext::brushFor(const QJSValue& v, bool* ok) const
{
    *ok = true;
    if (v.isString()) {
        const QColor c = parseColor(v.toString());
        return QBrush(c);
    }
    if (v.isQObject()) {
        if (auto* g = qobject_cast<ScriptGradient*>(v.toQObject())) return QBrush(g->gradient());
    }
    *ok = false;
    return {};
}

void ScriptContext::setFillStyle(const QJSValue& v)
{
    bool ok = false;
    const QBrush b = brushFor(v, &ok);
    if (!ok) return;
    m_st.fill = b;
    m_st.fillValue = v;
}

void ScriptContext::setStrokeStyle(const QJSValue& v)
{
    bool ok = false;
    const QBrush b = brushFor(v, &ok);
    if (!ok) return;
    m_st.stroke = b;
    m_st.strokeValue = v;
}

QString ScriptContext::lineCap() const
{
    return m_st.cap == Qt::RoundCap ? QStringLiteral("round") : m_st.cap == Qt::SquareCap ? QStringLiteral("square") : QStringLiteral("butt");
}

void ScriptContext::setLineCap(const QString& c)
{
    if (c == QLatin1String("round")) m_st.cap = Qt::RoundCap;
    else if (c == QLatin1String("square")) m_st.cap = Qt::SquareCap;
    else if (c == QLatin1String("butt")) m_st.cap = Qt::FlatCap;
}

QString ScriptContext::lineJoin() const
{
    return m_st.join == Qt::RoundJoin ? QStringLiteral("round") : m_st.join == Qt::BevelJoin ? QStringLiteral("bevel") : QStringLiteral("miter");
}

void ScriptContext::setLineJoin(const QString& j)
{
    if (j == QLatin1String("round")) m_st.join = Qt::RoundJoin;
    else if (j == QLatin1String("bevel")) m_st.join = Qt::BevelJoin;
    else if (j == QLatin1String("miter")) m_st.join = Qt::MiterJoin;
}

void ScriptContext::setCompositeOp(const QString& op)
{
    bool ok = false;
    const auto mode = compositionFor(op, &ok);
    if (!ok) return;
    m_st.comp = mode;
    m_st.compName = op.trimmed().toLower();
}

void ScriptContext::setFont(const QString& css)
{
    bool ok = false;
    const QFont f = parseFont(css, &ok);
    if (!ok) return;
    m_st.qfont = f;
    m_st.fontName = css;
}

void ScriptContext::setFilter(const QString& f)
{
    const QString t = f.trimmed().toLower();
    if (t.isEmpty() || t == QLatin1String("none")) {
        m_st.blur = 0;
        m_st.filterName = QStringLiteral("none");
        return;
    }
    static const QRegularExpression re(QStringLiteral("^blur\\(\\s*(\\d+(?:\\.\\d+)?)\\s*(px)?\\s*\\)$"));
    const QRegularExpressionMatch m = re.match(t);
    if (!m.hasMatch()) return;   // como no navegador: filtro que não entende, ignora
    m_st.blur = qMin(200.0, m.captured(1).toDouble());
    m_st.filterName = t;
}

void ScriptContext::setLetterSpacing(const QString& sp)
{
    const QString t = sp.trimmed().toLower();
    QString num = t;
    if (num.endsWith(QLatin1String("px"))) num.chop(2);
    bool ok = false;
    const double v = num.toDouble(&ok);
    if (!ok || !std::isfinite(v)) return;
    m_st.spacing = qBound(-100.0, v, 100.0);
    m_st.spacingName = t;
}

QFont ScriptContext::textFont() const
{
    if (m_st.spacing == 0) return m_st.qfont;
    QFont f = m_st.qfont;
    f.setLetterSpacing(QFont::AbsoluteSpacing, m_st.spacing);
    return f;
}

void ScriptContext::throughBlur(const QRectF& bounds, const std::function<void()>& op)
{
    QPainter* p = painter();
    if (!p) return;
    QPaintDevice* dev = p->device();
    QSizeF logical;
    qreal dpr = 1;
    if (dev->devType() == QInternal::Image) {
        auto* im = static_cast<QImage*>(dev);
        logical = im->deviceIndependentSize();
        dpr = im->devicePixelRatio();
    } else if (dev->devType() == QInternal::Pixmap) {
        auto* pm = static_cast<QPixmap*>(dev);
        logical = pm->deviceIndependentSize();
        dpr = pm->devicePixelRatio();
    } else {
        logical = QSizeF(dev->width(), dev->height());
        dpr = dev->devicePixelRatioF();
    }
    // o desfoque segue a escala de agora (o roteiro mede em unidades da cena)
    const QTransform w = p->worldTransform();
    const double s = std::sqrt(std::abs(w.determinant()));
    // o boxBlur do app faz 3 passadas por eixo: raio r dá um gaussiano de desvio ~r
    const int r = qMax(1, int(std::lround(m_st.blur * s * dpr)));
    const double m = (2.0 * r + 2) / dpr;
    const QRect area = bounds.adjusted(-m, -m, m, m).intersected(QRectF(QPointF(0, 0), logical)).toAlignedRect();
    if (area.isEmpty()) return;
    QImage layer((QSizeF(area.size()) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    if (layer.isNull()) return;
    layer.setDevicePixelRatio(dpr);
    layer.fill(Qt::transparent);
    {
        QPainter lp(&layer);
        lp.setRenderHint(QPainter::Antialiasing, true);
        lp.setRenderHint(QPainter::SmoothPixmapTransform, true);
        lp.setRenderHint(QPainter::TextAntialiasing, true);
        const QTransform shift = QTransform::fromTranslate(-area.x(), -area.y());
        lp.setWorldTransform(w * shift);
        QPainter* savedExt = m_ext;
        const QTransform savedBase = m_base;
        const double savedAlpha = m_st.alpha;
        const QPainter::CompositionMode savedComp = m_st.comp;
        m_ext = &lp;
        m_base = m_base * shift;
        m_st.alpha = 1;
        m_st.comp = QPainter::CompositionMode_SourceOver;
        m_inLayer = true;
        op();
        m_inLayer = false;
        m_ext = savedExt;
        m_base = savedBase;
        m_st.alpha = savedAlpha;
        m_st.comp = savedComp;
    }
    PanelGlass::boxBlur(layer, r);
    p->save();
    p->setWorldTransform(QTransform());
    p->setOpacity(m_st.alpha);
    p->setCompositionMode(m_st.comp);
    p->drawImage(QPointF(area.topLeft()), layer);
    p->restore();
}

void ScriptContext::prep(QPainter* p) const
{
    p->setOpacity(m_st.alpha);
    p->setCompositionMode(m_st.comp);
    p->setRenderHint(QPainter::SmoothPixmapTransform, m_st.smooth);
    p->setRenderHint(QPainter::Antialiasing, true);
}

QPen ScriptContext::pen() const
{
    QPen pen(m_st.stroke, m_st.lineWidth, Qt::SolidLine, m_st.cap, m_st.join);
    pen.setMiterLimit(m_st.miter);
    if (!m_st.dash.isEmpty()) {
        // o Qt mede o tracejado em larguras de linha; o Canvas, em pixels
        QVector<qreal> d;
        for (qreal v : m_st.dash) d << qMax<qreal>(0.01, v / m_st.lineWidth);
        if (d.size() % 2) d += d;
        pen.setDashPattern(d);
        pen.setDashOffset(m_st.dashOffset / m_st.lineWidth);
    }
    return pen;
}

// ---- estado e transformação ----

void ScriptContext::save()
{
    QPainter* p = painter();
    if (!p || m_stack.size() > 256) return;
    m_stack.append(m_st);
    p->save();
}

void ScriptContext::restore()
{
    QPainter* p = painter();
    if (!p || m_stack.isEmpty()) return;
    m_st = m_stack.takeLast();
    p->restore();
}

void ScriptContext::translate(double x, double y) { if (QPainter* p = painter()) p->translate(x, y); }
void ScriptContext::rotate(double a) { if (QPainter* p = painter()) p->rotate(a * 180.0 / kPi); }
void ScriptContext::scale(double x, double y) { if (QPainter* p = painter()) p->scale(x, y); }

void ScriptContext::transform(double a, double b, double c, double d, double e, double f)
{
    if (QPainter* p = painter()) p->setWorldTransform(QTransform(a, b, c, d, e, f), true);
}

void ScriptContext::setTransform(double a, double b, double c, double d, double e, double f)
{
    if (QPainter* p = painter()) p->setWorldTransform(QTransform(a, b, c, d, e, f) * m_base);
}

void ScriptContext::resetTransform()
{
    if (QPainter* p = painter()) p->setWorldTransform(m_base);
}

// ---- caminho ----
// O caminho do Canvas fica nas coordenadas de quando cada ponto foi posto: o
// QPainterPath guarda já transformado pela matriz atual relativa à base.

void ScriptContext::beginPath()
{
    m_path = QPainterPath();
    m_path.setFillRule(Qt::WindingFill);
    m_hasPoint = false;
}

void ScriptContext::closePath()
{
    m_path.closeSubpath();
}

void ScriptContext::moveTo(double x, double y)
{
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    m_path.moveTo(t.map(QPointF(x, y)));
    m_hasPoint = true;
}

void ScriptContext::lineTo(double x, double y)
{
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    const QPointF pt = t.map(QPointF(x, y));
    if (!m_hasPoint) m_path.moveTo(pt);
    else m_path.lineTo(pt);
    m_hasPoint = true;
}

void ScriptContext::quadraticCurveTo(double cx, double cy, double x, double y)
{
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    if (!m_hasPoint) { m_path.moveTo(t.map(QPointF(cx, cy))); m_hasPoint = true; }
    m_path.quadTo(t.map(QPointF(cx, cy)), t.map(QPointF(x, y)));
}

void ScriptContext::bezierCurveTo(double c1x, double c1y, double c2x, double c2y, double x, double y)
{
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    if (!m_hasPoint) { m_path.moveTo(t.map(QPointF(c1x, c1y))); m_hasPoint = true; }
    m_path.cubicTo(t.map(QPointF(c1x, c1y)), t.map(QPointF(c2x, c2y)), t.map(QPointF(x, y)));
}

void ScriptContext::connectSub(const QPainterPath& sub)
{
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    const QPainterPath mapped = t.map(sub);
    if (!m_hasPoint) {
        m_path.addPath(mapped);
    } else {
        // Como no navegador: uma reta do ponto atual até o começo do arco, no mesmo
        // trecho. (O connectPath do Qt joga fora um moveTo no fim e emendaria o arco
        // no trecho anterior: moveTo + arc em série virava um polígono só.)
        for (int i = 0; i < mapped.elementCount(); ++i) {
            const QPainterPath::Element e = mapped.elementAt(i);
            if (e.type == QPainterPath::CurveToElement && i + 2 < mapped.elementCount()) {
                const QPainterPath::Element c2 = mapped.elementAt(i + 1), end = mapped.elementAt(i + 2);
                m_path.cubicTo(QPointF(e.x, e.y), QPointF(c2.x, c2.y), QPointF(end.x, end.y));
                i += 2;
            } else {
                m_path.lineTo(e.x, e.y);
            }
        }
    }
    m_hasPoint = true;
}

void ScriptContext::arc(double x, double y, double r, double a0, double a1, bool ccw)
{
    ellipse(x, y, r, r, 0, a0, a1, ccw);
}

void ScriptContext::ellipse(double x, double y, double rx, double ry, double rot, double a0, double a1, bool ccw)
{
    if (rx < 0 || ry < 0 || !std::isfinite(a0) || !std::isfinite(a1)) return;
    // Canvas: radianos no sentido do relógio (y pra baixo). Qt: graus, positivo = anti-horário.
    double sweep;
    if (!ccw) {
        sweep = a1 - a0;
        if (sweep >= 2 * kPi) sweep = 2 * kPi;
        else { sweep = std::fmod(sweep, 2 * kPi); if (sweep < 0) sweep += 2 * kPi; }
    } else {
        sweep = a0 - a1;
        if (sweep >= 2 * kPi) sweep = 2 * kPi;
        else { sweep = std::fmod(sweep, 2 * kPi); if (sweep < 0) sweep += 2 * kPi; }
        sweep = -sweep;
    }
    const QRectF box(-rx, -ry, 2 * rx, 2 * ry);
    QPainterPath sub;
    sub.arcMoveTo(box, -a0 * 180.0 / kPi);
    sub.arcTo(box, -a0 * 180.0 / kPi, -sweep * 180.0 / kPi);
    QTransform local;
    local.translate(x, y);
    local.rotate(rot * 180.0 / kPi);
    connectSub(local.map(sub));
}

void ScriptContext::rect(double x, double y, double w, double h)
{
    QPainterPath sub;
    sub.addRect(QRectF(x, y, w, h));
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    m_path.addPath(t.map(sub));
    m_path.moveTo(t.map(QPointF(x, y)));
    m_hasPoint = true;
}

void ScriptContext::roundRect(double x, double y, double w, double h, double r)
{
    QPainterPath sub;
    const double rr = qMin(qAbs(r), qMin(qAbs(w), qAbs(h)) / 2);
    sub.addRoundedRect(QRectF(x, y, w, h).normalized(), rr, rr);
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    m_path.addPath(t.map(sub));
    m_path.moveTo(t.map(QPointF(x, y)));
    m_hasPoint = true;
}

void ScriptContext::fill(const QString& rule)
{
    QPainter* p = painter();
    if (!p) return;
    if (m_st.blur > 0 && !m_inLayer) {
        throughBlur(m_base.mapRect(m_path.boundingRect()), [&]() { fill(rule); });
        return;
    }
    QPainterPath path = m_path;
    path.setFillRule(rule == QLatin1String("evenodd") ? Qt::OddEvenFill : Qt::WindingFill);
    p->save();
    prep(p);
    // o caminho já está nas coordenadas da base; o degradê, nas de agora
    const QTransform now = p->worldTransform();
    QBrush b = m_st.fill;
    if (b.gradient()) b.setTransform(now * m_base.inverted());
    p->setWorldTransform(m_base);
    p->fillPath(path, b);
    p->restore();
}

void ScriptContext::stroke()
{
    QPainter* p = painter();
    if (!p) return;
    if (m_st.blur > 0 && !m_inLayer) {
        const double lw = m_st.lineWidth * std::sqrt(std::abs(p->worldTransform().determinant())) + 2;
        throughBlur(m_base.mapRect(m_path.boundingRect()).adjusted(-lw, -lw, lw, lw), [&]() { stroke(); });
        return;
    }
    p->save();
    prep(p);
    // a espessura segue a transformação de agora: o caminho volta pras coordenadas atuais
    const QTransform now = p->worldTransform();
    const QTransform back = (now * m_base.inverted()).inverted();
    p->strokePath(back.map(m_path), pen());
    p->restore();
}

void ScriptContext::clip(const QString& rule)
{
    QPainter* p = painter();
    if (!p) return;
    QPainterPath path = m_path;
    path.setFillRule(rule == QLatin1String("evenodd") ? Qt::OddEvenFill : Qt::WindingFill);
    const QTransform now = p->worldTransform();
    p->setWorldTransform(m_base);
    p->setClipPath(path, p->hasClipping() ? Qt::IntersectClip : Qt::ReplaceClip);
    p->setWorldTransform(now);
}

bool ScriptContext::isPointInPath(double x, double y)
{
    QPainter* p = painter();
    const QTransform t = p ? p->worldTransform() * m_base.inverted() : QTransform();
    return m_path.contains(t.map(QPointF(x, y)));
}

// ---- retângulos e texto ----

void ScriptContext::fillRect(double x, double y, double w, double h)
{
    QPainter* p = painter();
    if (!p) return;
    if (m_st.blur > 0 && !m_inLayer) {
        throughBlur(p->worldTransform().mapRect(QRectF(x, y, w, h).normalized()), [&]() { fillRect(x, y, w, h); });
        return;
    }
    p->save();
    prep(p);
    p->fillRect(QRectF(x, y, w, h).normalized(), m_st.fill);
    p->restore();
}

void ScriptContext::strokeRect(double x, double y, double w, double h)
{
    QPainter* p = painter();
    if (!p) return;
    p->save();
    prep(p);
    p->setPen(pen());
    p->setBrush(Qt::NoBrush);
    p->drawRect(QRectF(x, y, w, h));
    p->restore();
}

void ScriptContext::clearRect(double x, double y, double w, double h)
{
    QPainter* p = painter();
    if (!p) return;
    p->save();
    p->setCompositionMode(QPainter::CompositionMode_Clear);
    p->fillRect(QRectF(x, y, w, h), Qt::black);
    p->restore();
}

QPointF ScriptContext::textOrigin(const QString& text, double x, double y, const QFontMetricsF& fm) const
{
    double dx = 0;
    const QString& a = m_st.align;
    if (a == QLatin1String("center")) dx = -fm.horizontalAdvance(text) / 2;
    else if (a == QLatin1String("right") || a == QLatin1String("end")) dx = -fm.horizontalAdvance(text);
    double dy = 0;
    const QString& b = m_st.baseline;
    if (b == QLatin1String("top") || b == QLatin1String("hanging")) dy = fm.ascent();
    else if (b == QLatin1String("middle")) dy = (fm.ascent() - fm.descent()) / 2;
    else if (b == QLatin1String("bottom") || b == QLatin1String("ideographic")) dy = -fm.descent();
    return QPointF(x + dx, y + dy);
}

void ScriptContext::fillText(const QString& text, double x, double y)
{
    QPainter* p = painter();
    if (!p || text.isEmpty()) return;
    const QFont font = textFont();
    const QFontMetricsF fm(font);
    QPainterPath path;
    path.addText(textOrigin(text, x, y, fm), font, text);
    if (m_st.blur > 0 && !m_inLayer) {
        throughBlur(p->worldTransform().mapRect(path.boundingRect()), [&]() { fillText(text, x, y); });
        return;
    }
    p->save();
    prep(p);
    p->fillPath(path, m_st.fill);
    p->restore();
}

void ScriptContext::strokeText(const QString& text, double x, double y)
{
    QPainter* p = painter();
    if (!p || text.isEmpty()) return;
    const QFont font = textFont();
    const QFontMetricsF fm(font);
    QPainterPath path;
    path.addText(textOrigin(text, x, y, fm), font, text);
    if (m_st.blur > 0 && !m_inLayer) {
        const double lw = m_st.lineWidth * std::sqrt(std::abs(p->worldTransform().determinant())) + 2;
        throughBlur(p->worldTransform().mapRect(path.boundingRect()).adjusted(-lw, -lw, lw, lw), [&]() { strokeText(text, x, y); });
        return;
    }
    p->save();
    prep(p);
    p->strokePath(path, pen());
    p->restore();
}

QJSValue ScriptContext::measureText(const QString& text)
{
    const QFontMetricsF fm(textFont());
    QJSValue o = m_engine->newObject();
    o.setProperty(QStringLiteral("width"), fm.horizontalAdvance(text));
    o.setProperty(QStringLiteral("actualBoundingBoxAscent"), fm.ascent());
    o.setProperty(QStringLiteral("actualBoundingBoxDescent"), fm.descent());
    return o;
}

void ScriptContext::setLineDash(const QJSValue& segments)
{
    m_st.dash.clear();
    const int n = qMin(64, segments.property(QStringLiteral("length")).toInt());
    for (int i = 0; i < n; ++i) {
        const double v = segments.property(quint32(i)).toNumber();
        if (!std::isfinite(v) || v < 0) { m_st.dash.clear(); return; }
        m_st.dash << v;
    }
    bool allZero = true;
    for (qreal v : m_st.dash) if (v > 0) allZero = false;
    if (allZero) m_st.dash.clear();
}

// ---- imagens ----

QImage ScriptContext::sourceImage(const QJSValue& v) const
{
    if (!v.isQObject()) return {};
    QObject* o = v.toQObject();
    if (auto* img = qobject_cast<ScriptImage*>(o)) return img->image();
    if (auto* s = qobject_cast<ScriptSurface*>(o)) {
        // Desenhar a tela nela mesma: uma cópia do que já está nela, sem fechar o pincel
        // (fechar aqui derrubaria o QPainter que está desenhando agora).
        if (m_img && s->target() == m_img) return m_img->copy();
        return s->image();
    }
    if (auto* c = qobject_cast<ScriptContext*>(o)) {
        if (c == this && m_img) return m_img->copy();
        if (auto* s = qobject_cast<ScriptSurface*>(c->parent())) return s->image();
    }
    return {};
}

void ScriptContext::drawImage(const QJSValue& img, double a, double b)
{
    const QImage src = sourceImage(img);
    if (src.isNull()) return;
    drawImage(img, 0, 0, src.width(), src.height(), a, b, src.width(), src.height());
}

void ScriptContext::drawImage(const QJSValue& img, double a, double b, double c, double d)
{
    const QImage src = sourceImage(img);
    if (src.isNull()) return;
    drawImage(img, 0, 0, src.width(), src.height(), a, b, c, d);
}

void ScriptContext::drawImage(const QJSValue& img, double sx, double sy, double sw, double sh,
                              double dx, double dy, double dw, double dh)
{
    QPainter* p = painter();
    if (!p) return;
    const QImage src = sourceImage(img);
    if (src.isNull() || dw == 0 || dh == 0) return;
    if (m_st.blur > 0 && !m_inLayer) {
        throughBlur(p->worldTransform().mapRect(QRectF(dx, dy, dw, dh).normalized()),
                    [&]() { drawImage(img, sx, sy, sw, sh, dx, dy, dw, dh); });
        return;
    }
    p->save();
    prep(p);
    p->drawImage(QRectF(dx, dy, dw, dh), src, QRectF(sx, sy, sw, sh));
    p->restore();
}

QJSValue ScriptContext::createLinearGradient(double x0, double y0, double x1, double y1)
{
    return m_engine->newQObject(new ScriptGradient(QLinearGradient(x0, y0, x1, y1)));
}

QJSValue ScriptContext::createRadialGradient(double x0, double y0, double r0, double x1, double y1, double r1)
{
    return m_engine->newQObject(new ScriptGradient(QRadialGradient(QPointF(x1, y1), qMax(0.001, r1), QPointF(x0, y0), qMax(0.0, r0))));
}

QJSValue ScriptContext::createConicGradient(double angle, double x, double y)
{
    // Canvas: começa no ângulo dado, no sentido do relógio. Qt: anti-horário a partir das 3h.
    return m_engine->newQObject(new ScriptGradient(QConicalGradient(QPointF(x, y), -angle * 180.0 / kPi)));
}

// ---- pixels crus ----

QJSValue ScriptContext::imageDataFrom(int w, int h, const QByteArray& rgba)
{
    QJSValue ctor = m_engine->globalObject().property(QStringLiteral("Uint8ClampedArray"));
    QJSValue data = rgba.isEmpty() ? ctor.callAsConstructor({ QJSValue(w * h * 4) })
                                   : ctor.callAsConstructor({ m_engine->toScriptValue(rgba) });
    QJSValue o = m_engine->newObject();
    o.setProperty(QStringLiteral("width"), w);
    o.setProperty(QStringLiteral("height"), h);
    o.setProperty(QStringLiteral("data"), data);
    return o;
}

QJSValue ScriptContext::createImageData(int w, int h)
{
    if (w < 1 || h < 1 || qint64(w) * h > 8192 * 8192) return QJSValue(QJSValue::NullValue);
    return imageDataFrom(w, h, QByteArray());
}

QJSValue ScriptContext::getImageData(int x, int y, int w, int h)
{
    if (!m_img || m_ext || w < 1 || h < 1 || qint64(w) * h > 8192 * 8192) return QJSValue(QJSValue::NullValue);
    finishImage();   // o que o pincel tem na mão vai pra imagem antes de ler
    QImage part(w, h, QImage::Format_RGBA8888);
    part.fill(Qt::transparent);
    {
        QPainter q(&part);
        q.setCompositionMode(QPainter::CompositionMode_Source);
        q.drawImage(QPoint(-x, -y), *m_img);
    }
    const QByteArray bytes(reinterpret_cast<const char*>(part.constBits()), int(part.sizeInBytes()));
    return imageDataFrom(w, h, bytes);
}

void ScriptContext::putImageData(const QJSValue& d, int x, int y)
{
    if (!m_img || m_ext || !d.isObject()) return;
    const int w = d.property(QStringLiteral("width")).toInt(), h = d.property(QStringLiteral("height")).toInt();
    if (w < 1 || h < 1) return;
    const QJSValue data = d.property(QStringLiteral("data"));
    const QByteArray buf = m_engine->fromScriptValue<QByteArray>(data.property(QStringLiteral("buffer")));
    const qint64 off = data.property(QStringLiteral("byteOffset")).toInt();
    if (off < 0 || buf.size() - off < qint64(w) * h * 4) return;
    const QImage src(reinterpret_cast<const uchar*>(buf.constData() + off), w, h, w * 4, QImage::Format_RGBA8888);
    QPainter* p = painter();
    if (!p) return;
    // como no navegador: sem transformação, sem alfa, sem composição
    p->save();
    p->setWorldTransform(QTransform());
    p->setClipping(false);
    p->setOpacity(1);
    p->setCompositionMode(QPainter::CompositionMode_Source);
    p->drawImage(QPoint(x, y), src.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    p->restore();
}

} // namespace ScriptTheme
