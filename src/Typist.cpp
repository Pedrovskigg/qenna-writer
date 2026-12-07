#include "Typist.h"

#include "PanelGlass.h"
#include "Theme.h"

#include <QCoreApplication>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QSettings>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

namespace Typist {

// ================================================================ Personalizar

bool Look::operator==(const Look& o) const
{
    return machine == o.machine && paper == o.paper && desk == o.desk && window == o.window && wall == o.wall && frame == o.frame && jitter == o.jitter
        && sound == o.sound && volume == o.volume && mode == o.mode && idle == o.idle;
}

namespace {

Look g_look;
bool g_loaded = false;

void loadLook()
{
    if (g_loaded) return;
    g_loaded = true;
    QSettings s;
    s.beginGroup(QStringLiteral("typist"));
    const Look def;
    g_look.machine = s.value(QStringLiteral("machine"), def.machine).toString();
    g_look.paper = s.value(QStringLiteral("paper"), def.paper).toString();
    g_look.desk = s.value(QStringLiteral("desk"), def.desk).toString();
    g_look.window = s.value(QStringLiteral("window"), def.window).toString();
    g_look.wall = s.value(QStringLiteral("wall"), def.wall).toString();
    g_look.frame = s.value(QStringLiteral("frame"), def.frame).toString();
    g_look.jitter = s.value(QStringLiteral("jitter"), def.jitter).toBool();
    g_look.sound = s.value(QStringLiteral("sound"), def.sound).toBool();
    g_look.volume = qBound(0, s.value(QStringLiteral("volume"), def.volume).toInt(), 100);
    g_look.mode = s.value(QStringLiteral("mode"), def.mode).toString();
    g_look.idle = s.value(QStringLiteral("idle"), def.idle).toInt();
    s.endGroup();
    if (!QColor(g_look.machine).isValid()) g_look.machine = def.machine;
    if (!QColor(g_look.paper).isValid()) g_look.paper = def.paper;
    if (g_look.mode != QLatin1String("machine") && g_look.mode != QLatin1String("head")) g_look.mode = def.mode;
    if (g_look.idle != 0 && g_look.idle != 3 && g_look.idle != 6) g_look.idle = def.idle;
}

void saveLook()
{
    QSettings s;
    s.beginGroup(QStringLiteral("typist"));
    s.setValue(QStringLiteral("machine"), g_look.machine);
    s.setValue(QStringLiteral("paper"), g_look.paper);
    s.setValue(QStringLiteral("desk"), g_look.desk);
    s.setValue(QStringLiteral("window"), g_look.window);
    s.setValue(QStringLiteral("wall"), g_look.wall);
    s.setValue(QStringLiteral("frame"), g_look.frame);
    s.setValue(QStringLiteral("jitter"), g_look.jitter);
    s.setValue(QStringLiteral("sound"), g_look.sound);
    s.setValue(QStringLiteral("volume"), g_look.volume);
    s.setValue(QStringLiteral("mode"), g_look.mode);
    s.setValue(QStringLiteral("idle"), g_look.idle);
    s.endGroup();
}


} // namespace

Look look()
{
    loadLook();
    return g_look;
}

void setLook(const Look& l)
{
    loadLook();
    if (l == g_look) return;
    g_look = l;
    saveLook();
    Theme::Manager::instance()->refreshTypistPage();
    emit Notifier::instance()->lookChanged();
}

void resetLook() { setLook(Look()); }

QString lookKey()
{
    const Look l = look();
    return l.machine + QLatin1Char('|') + l.paper + QLatin1Char('|') + l.desk + QLatin1Char('|') + l.window + QLatin1Char('|') + l.wall + QLatin1Char('|') + l.frame;
}

QList<Preset> machinePresets()
{
    return { { QStringLiteral("oxblood"), QCoreApplication::translate("Typist", "Bordô"), QStringLiteral("#96262e") },
             { QStringLiteral("sage"), QCoreApplication::translate("Typist", "Verde-sálvia"), QStringLiteral("#5c7c64") },
             { QStringLiteral("navy"), QCoreApplication::translate("Typist", "Azul-marinho"), QStringLiteral("#2a3c68") },
             { QStringLiteral("teal"), QCoreApplication::translate("Typist", "Turquesa"), QStringLiteral("#409492") },
             { QStringLiteral("mustard"), QCoreApplication::translate("Typist", "Mostarda"), QStringLiteral("#c4942c") },
             { QStringLiteral("rose"), QCoreApplication::translate("Typist", "Rosa"), QStringLiteral("#d47c8a") },
             { QStringLiteral("cream"), QCoreApplication::translate("Typist", "Creme"), QStringLiteral("#e0d2b6") },
             { QStringLiteral("graphite"), QCoreApplication::translate("Typist", "Grafite"), QStringLiteral("#2e2e32") } };
}

QList<Preset> paperPresets()
{
    return { { QStringLiteral("typing"), QCoreApplication::translate("Typist", "Datilografia"), QStringLiteral("#f3ecdc") },
             { QStringLiteral("white"), QCoreApplication::translate("Typist", "Branca"), QStringLiteral("#fbfaf6") },
             { QStringLiteral("aged"), QCoreApplication::translate("Typist", "Envelhecida"), QStringLiteral("#e9d8b2") },
             { QStringLiteral("kraft"), QCoreApplication::translate("Typist", "Kraft"), QStringLiteral("#cdb088") },
             { QStringLiteral("grey"), QCoreApplication::translate("Typist", "Cinza"), QStringLiteral("#e3e2de") },
             { QStringLiteral("blush"), QCoreApplication::translate("Typist", "Rosada"), QStringLiteral("#f2e1dc") } };
}

QList<Preset> deskPresets()
{
    return { { QStringLiteral("walnut"), QCoreApplication::translate("Typist", "Nogueira"), QStringLiteral("#603e28") },
             { QStringLiteral("oak"), QCoreApplication::translate("Typist", "Carvalho"), QStringLiteral("#b08052") },
             { QStringLiteral("ebony"), QCoreApplication::translate("Typist", "Ébano"), QStringLiteral("#2e241f") },
             { QStringLiteral("felt"), QCoreApplication::translate("Typist", "Feltro verde"), QStringLiteral("#2c5c3e") },
             { QStringLiteral("leather"), QCoreApplication::translate("Typist", "Couro vinho"), QStringLiteral("#601e22") },
             { QStringLiteral("concrete"), QCoreApplication::translate("Typist", "Concreto"), QStringLiteral("#7a7670") } };
}

QString presetName(const QList<Preset>& list, const QString& v)
{
    for (const Preset& p : list)
        if (p.id == v || p.color.compare(v, Qt::CaseInsensitive) == 0) return p.name;
    return QCoreApplication::translate("Typist", "personalizada");
}

bool active()
{
    return Theme::Manager::instance()->current().animScene == kScene;
}

bool jitterActive() { return active() && look().jitter; }

QColor inkFor(const QColor& paper)
{
    const double l = 0.299 * paper.redF() + 0.587 * paper.greenF() + 0.114 * paper.blueF();
    return l < 0.5 ? QColor(0xf1, 0xeb, 0xe0) : QColor(0x1e, 0x1c, 0x22);
}

Notifier* Notifier::instance()
{
    static Notifier* n = new Notifier;
    return n;
}

// ================================================================ câmera

namespace {

constexpr double kPA = 28.0 * M_PI / 180.0;
const double SN = std::sin(kPA), CS = std::cos(kPA);
constexpr double DIST = 1100, SY0 = 110, SZ0 = -4;

struct V3 {
    double x = 0, y = 0, z = 0;
};
inline V3 nrm(V3 v)
{
    const double l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 0 ? V3{ v.x / l, v.y / l, v.z / l } : V3{ 0, 0, 1 };
}
inline double dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
const V3 CAM{ 0, SY0 + DIST * SN, SZ0 - DIST * CS };
const V3 LIT = nrm({ -0.45, 0.85, -0.35 });
const V3 VWV = nrm({ 0, SN, -CS });
const V3 HV = nrm({ LIT.x + VWV.x, LIT.y + VWV.y, LIT.z + VWV.z });

bool facing(const V3& n, const V3& p) { return dot(n, { CAM.x - p.x, CAM.y - p.y, CAM.z - p.z }) > 0; }

struct Sh {
    double amb = 0.34, s = 0.5, p = 40, m = 1;
};
QColor shade(const QColor& c, V3 n, Sh o = {})
{
    const double dif = qMax(0.0, dot(n, LIT));
    const double sp = std::pow(qMax(0.0, dot(n, HV)), o.p) * o.s;
    auto ch = [&](int v) { return qBound(0, int(std::lround(v * (o.amb + 0.78 * dif) * o.m + 255 * sp)), 255); };
    return QColor(ch(c.red()), ch(c.green()), ch(c.blue()));
}
QColor mul(const QColor& c, double f)
{
    return QColor(qBound(0, int(c.red() * f), 255), qBound(0, int(c.green() * f), 255), qBound(0, int(c.blue() * f), 255));
}
QColor towardWhite(const QColor& c, double f)
{
    return QColor(int(c.red() + (255 - c.red()) * f), int(c.green() + (255 - c.green()) * f), int(c.blue() + (255 - c.blue()) * f));
}
QColor rgba(const char* hex, double a)
{
    QColor c(QString::fromLatin1(hex));
    c.setAlphaF(a);
    return c;
}

double hashf(double n)
{
    const double h = std::sin(n * 12.9898 + 4.1) * 43758.5453;
    return h - std::floor(h);
}

Rig g_live;

} // namespace

QPointF Rig::pr(double x, double y, double z) const
{
    const double dy = y - SY0, dz = z - SZ0;
    const double yc = dy * CS + dz * SN, zc = -dy * SN + dz * CS + DIST, f = K * DIST / zc;
    return { cx + x * f, py - yc * f };
}

double Rig::depth(double, double y, double z) const
{
    const double dy = y - SY0, dz = z - SZ0;
    return -dy * SN + dz * CS + DIST;
}

double Rig::ppx(double x, double y, double z) const { return K * DIST / depth(x, y, z); }

double Rig::slotY() const { return pr(0, 98.7, -5.1).y(); }

double Rig::bottom() const { return py + 410 * sc; }

Rig makeRig(double winW, double winH, double pageCx, double pageW, double areaBottom, double areaH, double pad, double cw)
{
    Rig r;
    r.winW = winW;
    r.winH = winH;
    r.cx = pageCx;
    r.pageW = qMax(200.0, pageW);
    r.pad = qMax(0.0, pad);
    r.cw = qMax(3.0, cw);
    r.cols = qMax(14, int((r.pageW - 2 * r.pad) / r.cw));
    // O tamanho aprovado no Lab ("tamanho perfeito"): a máquina é um pouco mais
    // larga que a folha, sem passar de 1,6× a altura da área. Folha muito larga
    // (o padrão do app é 960) conta como 760, senão a máquina engoliria a tela.
    const double basis = qMin(r.pageW, 760.0);
    double mW = qMax(basis + 120, qMin(basis * 1.7, winW * 1.35));
    mW = qMin(mW, areaH * 1.6);
    r.sc = mW / 1000.0;
    r.py = areaBottom - 410 * r.sc;
    r.K = 1;
    const double d1 = r.pr(0, 0, -201).y() - r.py;
    r.K = d1 > 0 ? (410 * r.sc - 6) / d1 : 2.3;
    r.valid = true;
    return r;
}

void setLiveRig(const Rig& r)
{
    auto same = [](double a, double b) { return qAbs(a - b) < 0.5; };
    if (g_live.valid == r.valid && same(g_live.winW, r.winW) && same(g_live.winH, r.winH) && same(g_live.cx, r.cx)
        && same(g_live.py, r.py) && same(g_live.pageW, r.pageW) && qAbs(g_live.K - r.K) < 1e-4)
        return;
    g_live = r;
    emit Notifier::instance()->rigChanged();
}

const Rig& liveRig() { return g_live; }

// ================================================================ teclado

namespace {

struct KeyDef {
    QString code, label;
    bool small = false;
    double x = 0, y = 0, z = 0;
};

// Fileiras do ABNT2 (com Ç), como no Lab.
const QVector<QPair<QString, QString>>& row(int r)
{
    static const QVector<QPair<QString, QString>> rows[4] = {
        { { "Digit1", "1" }, { "Digit2", "2" }, { "Digit3", "3" }, { "Digit4", "4" }, { "Digit5", "5" }, { "Digit6", "6" },
          { "Digit7", "7" }, { "Digit8", "8" }, { "Digit9", "9" }, { "Digit0", "0" }, { "Minus", "-" }, { "Equal", "=" } },
        { { "KeyQ", "Q" }, { "KeyW", "W" }, { "KeyE", "E" }, { "KeyR", "R" }, { "KeyT", "T" }, { "KeyY", "Y" },
          { "KeyU", "U" }, { "KeyI", "I" }, { "KeyO", "O" }, { "KeyP", "P" }, { "BracketLeft", QString(QChar(0x00B4)) }, { "BracketRight", "[" } },
        { { "KeyA", "A" }, { "KeyS", "S" }, { "KeyD", "D" }, { "KeyF", "F" }, { "KeyG", "G" }, { "KeyH", "H" },
          { "KeyJ", "J" }, { "KeyK", "K" }, { "KeyL", "L" }, { "Semicolon", QString(QChar(0x00C7)) }, { "Quote", "~" } },
        { { "KeyZ", "Z" }, { "KeyX", "X" }, { "KeyC", "C" }, { "KeyV", "V" }, { "KeyB", "B" }, { "KeyN", "N" },
          { "KeyM", "M" }, { "Comma", "," }, { "Period", "." }, { "Slash", ";" } },
    };
    return rows[r];
}

constexpr double KZ[4] = { -110, -131, -152, -173 }, KY[4] = { 76, 64, 52, 40 }, KXo[4] = { -6, 0, 5, 9 };
constexpr double KP = 19, KR = 8.2;
constexpr double BW = 180, TP = 0.34;
double hw(double z) { return z >= -100 ? BW : BW - (-100 - z) * TP; }
double wx(double z) { return hw(z) - 30; }
double slopeY(double z) { return 70 + (z + 100) * (48.0 / 90.0); }
double bankY(double z) { return slopeY(z) - 6; }

const QVector<KeyDef>& keyDefs()
{
    static QVector<KeyDef> keys;
    if (!keys.isEmpty()) return keys;
    for (int r = 0; r < 4; ++r) {
        const auto& rw = row(r);
        const double x0 = -(rw.size() - 1) / 2.0 * KP + KXo[r];
        for (int j = 0; j < rw.size(); ++j) keys.append({ rw[j].first, rw[j].second, false, x0 + j * KP, KY[r], KZ[r] });
        const double xe = x0 + rw.size() * KP;
        if (r == 0) keys.append({ QStringLiteral("Backspace"), QString(QChar(0x2190)), false, xe + 4, KY[r], KZ[r] });
        if (r == 1) {
            keys.append({ QStringLiteral("Tab"), QStringLiteral("TAB"), true, x0 - KP - 4, KY[r], KZ[r] });
            keys.append({ QStringLiteral("MarginRel"), QStringLiteral("MAR"), true, xe + 4, KY[r], KZ[r] });
        }
        if (r == 2) keys.append({ QStringLiteral("CapsLock"), QStringLiteral("LOCK"), true, x0 - KP - 4, KY[r], KZ[r] });
        if (r == 3) {
            keys.append({ QStringLiteral("ShiftLeft"), QString(QChar(0x21E7)), false, x0 - KP - 3, KY[r], KZ[r] });
            keys.append({ QStringLiteral("ShiftRight"), QString(QChar(0x21E7)), false, xe + 3, KY[r], KZ[r] });
        }
    }
    // De trás pra frente (a fileira de trás é pintada primeiro): a ordem acima já é essa.
    return keys;
}

// As 45 teclas de letra, na ordem das fileiras (o índice escolhe a haste).
const QStringList& letterCodes()
{
    static QStringList codes;
    if (codes.isEmpty())
        for (int r = 0; r < 4; ++r)
            for (const auto& k : row(r)) codes.append(k.first);
    return codes;
}

const QHash<QString, QString>& charToCode()
{
    static QHash<QString, QString> m;
    if (m.isEmpty())
        for (int r = 0; r < 4; ++r)
            for (const auto& k : row(r)) m.insert(k.second.toLower(), k.first);
    return m;
}

QVector<QPointF> ring(const Rig& R, double cx, double y, double cz, double r, double t0, double t1, int n, double rz = -1)
{
    if (rz < 0) rz = r;
    QVector<QPointF> p;
    p.reserve(n + 1);
    for (int i = 0; i <= n; ++i) {
        const double t = t0 + (t1 - t0) * i / n;
        p.append(R.pr(cx + r * std::cos(t), y, cz + rz * std::sin(t)));
    }
    return p;
}

QPolygonF poly(const QVector<QPointF>& v) { return QPolygonF(v); }
QPainterPath line(const QVector<QPointF>& v)
{
    QPainterPath path;
    if (v.isEmpty()) return path;
    path.moveTo(v.first());
    for (int i = 1; i < v.size(); ++i) path.lineTo(v[i]);
    return path;
}

// Uma moldura afim que deita o texto num plano do mundo (letras das teclas, decalque, plaquinha).
QTransform aff(const Rig& R, V3 o, V3 ex, V3 ey)
{
    const QPointF O = R.pr(o.x, o.y, o.z), X = R.pr(o.x + ex.x, o.y + ex.y, o.z + ex.z), Y = R.pr(o.x + ey.x, o.y + ey.y, o.z + ey.z);
    return QTransform(X.x() - O.x(), X.y() - O.y(), Y.x() - O.x(), Y.y() - O.y(), O.x(), O.y());
}

// Texto centrado no x = 0 de uma moldura em mm. size em mm; desenhado 10× maior e encolhido,
// porque fonte de 7 px não tem desenho bom.
void flatText(QPainter& p, const QTransform& frame, const QString& text, const QString& family, double sizeMm, int weight,
              double baseline, const QBrush& fill, double spacingMm = 0, const QPen& outline = Qt::NoPen)
{
    QFont f(family);
    f.setPixelSize(qMax(1, int(std::lround(sizeMm * 10))));
    f.setWeight(QFont::Weight(weight));
    if (spacingMm != 0) f.setLetterSpacing(QFont::AbsoluteSpacing, spacingMm * 10);
    const QFontMetricsF fm(f);
    const double w = fm.horizontalAdvance(text) - spacingMm * 10;
    QPainterPath path;
    path.addText(QPointF(-w / 2, baseline * 10), f, text);
    p.save();
    p.setTransform(QTransform::fromScale(0.1, 0.1) * frame, true);
    p.setPen(outline);
    p.setBrush(fill);
    p.drawPath(path);
    p.restore();
}

QLinearGradient hGrad(std::initializer_list<QPair<double, QColor>> stops)
{
    QLinearGradient g(0, 0, 1, 0);
    g.setCoordinateMode(QGradient::ObjectBoundingMode);
    for (const auto& s : stops) g.setColorAt(s.first, s.second);
    return g;
}
QLinearGradient vGrad(std::initializer_list<QPair<double, QColor>> stops)
{
    QLinearGradient g(0, 0, 0, 1);
    g.setCoordinateMode(QGradient::ObjectBoundingMode);
    for (const auto& s : stops) g.setColorAt(s.first, s.second);
    return g;
}
QRadialGradient rGrad(double cx, double cy, double r, std::initializer_list<QPair<double, QColor>> stops)
{
    QRadialGradient g(cx, cy, r);
    g.setCoordinateMode(QGradient::ObjectBoundingMode);
    for (const auto& s : stops) g.setColorAt(s.first, s.second);
    return g;
}

QPen pen(const QColor& c, double w, Qt::PenCapStyle cap = Qt::FlatCap, Qt::PenJoinStyle join = Qt::MiterJoin)
{
    QPen p(c, w);
    p.setCapStyle(cap);
    p.setJoinStyle(join);
    return p;
}

void fillPoly(QPainter& p, const QVector<QPointF>& v, const QBrush& b)
{
    p.setPen(Qt::NoPen);
    p.setBrush(b);
    p.drawPolygon(poly(v));
}
void strokePath(QPainter& p, const QPainterPath& path, const QPen& pn)
{
    p.setPen(pn);
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
}

const QColor CHR(206, 208, 212), RUB(30, 30, 34), BAK(38, 31, 34), STL(118, 120, 128);

// Desfoque em caixa sobre uma imagem pintada à parte (sombras).
QImage blurred(const QSize& size, double dpr, const std::function<void(QPainter&)>& paint, double radius)
{
    QImage img((QSizeF(size) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    {
        QPainter x(&img);
        x.setRenderHint(QPainter::Antialiasing, true);
        paint(x);
    }
    PanelGlass::boxBlur(img, qMax(1, int(std::lround(radius * dpr / 2.2))));
    return img;
}

} // namespace

// ================================================================ máquina

struct Machine::Impl {
    Rig R;
    QColor en;
    double dpr = 1;
    bool movingHead = false;
    QRectF bodyRect, carRect;
    QPixmap body, car;
    QPainterPath sil;

    struct KeyGeo {
        QVector<QPointF> lever, side, top, glass, hi;
        QTransform text;
    };
    struct Key {
        KeyDef def;
        KeyGeo up, dn;
    };
    QVector<Key> keys;
    struct SpaceGeo {
        QPainterPath arms;
        QVector<QPointF> top, front;
        QPainterPath hi;
    } spaceUp, spaceDn;
    struct Bar {
        V3 pv, rt;
        QPointF P0, R;
    };
    QVector<Bar> bars;
    QVector<QPointF> guide, vibRed, vibBlack;
    QPainterPath arc1, arc2, arc3;
    // carro
    QVector<QPointF> lever;
    QPointF leverBase, pd0, pd1, tagO;
    double tagS = 1;
    QRectF leverBox;

    void buildKeys();
    void buildBody();
    void buildCarriage();
    void paintRibbon(QPainter& p, double hx) const;
    void paintHead(QPainter& p, const Dyn& dy) const;
    KeyGeo keyGeo(const KeyDef& k, bool down) const;
    SpaceGeo spaceGeo(bool down) const;
    void paintKey(QPainter& p, const Key& k, bool down) const;
};

Machine::Machine() : d(std::make_unique<Impl>()) {}
Machine::~Machine() = default;

bool Machine::ready() const { return d->R.valid && !d->body.isNull(); }
const Rig& Machine::rig() const { return d->R; }

void Machine::setup(const Rig& rig, const QColor& enamel, double dpr, bool movingHead)
{
    d->R = rig;
    d->movingHead = movingHead;
    d->en = enamel.isValid() ? enamel : QColor(150, 38, 46);
    d->dpr = qMax(1.0, dpr);
    if (!rig.valid) {
        d->body = QPixmap();
        d->car = QPixmap();
        return;
    }
    d->buildKeys();
    d->buildBody();
    d->buildCarriage();
}

Machine::Impl::KeyGeo Machine::Impl::keyGeo(const KeyDef& k, bool down) const
{
    KeyGeo g;
    const double top = k.y - (down ? 3 : 0), r = KR;
    g.top = ring(R, k.x, top, k.z, r, 0, 2 * M_PI, 24);
    QVector<QPointF> F = ring(R, k.x, top, k.z, r, M_PI, 2 * M_PI, 12);
    QVector<QPointF> B = ring(R, k.x, top - 4.2, k.z, r, M_PI, 2 * M_PI, 12);
    std::reverse(B.begin(), B.end());
    g.side = F + B;
    g.glass = ring(R, k.x, top + 0.15, k.z, r * 0.76, 0, 2 * M_PI, 24);
    g.hi = ring(R, k.x, top + 0.25, k.z, r * 0.58, M_PI * 0.55, M_PI * 0.92, 6);
    const double ze = qMin(k.z + 19, -102.0);
    g.lever = { R.pr(k.x, top - 4.2, k.z), R.pr(k.x, top - 8.5, k.z + 1.5), R.pr(k.x, bankY(ze) + 2.2, ze) };
    g.text = aff(R, { k.x, top + 0.25, k.z }, { 1, 0, 0 }, { 0, 0, -1 });
    return g;
}

Machine::Impl::SpaceGeo Machine::Impl::spaceGeo(bool down) const
{
    SpaceGeo s;
    const double y = 32.5 - (down ? 2.5 : 0), z1 = -194, z2 = -187, x = 90;
    s.top = { R.pr(-x, y, z2), R.pr(x, y, z2), R.pr(x, y, z1), R.pr(-x, y, z1) };
    s.front = { R.pr(-x, y, z1), R.pr(x, y, z1), R.pr(x, y - 3.4, z1), R.pr(-x, y - 3.4, z1) };
    s.arms = line({ R.pr(-64, y - 3.4, -190), R.pr(-64, bankY(-180), -180) });
    s.arms.addPath(line({ R.pr(64, y - 3.4, -190), R.pr(64, bankY(-180), -180) }));
    s.hi = line({ R.pr(-x + 2, y, z1 + 0.4), R.pr(x - 2, y, z1 + 0.4) });
    return s;
}

void Machine::Impl::buildKeys()
{
    keys.clear();
    for (const KeyDef& k : keyDefs()) keys.append({ k, keyGeo(k, false), keyGeo(k, true) });
    spaceUp = spaceGeo(false);
    spaceDn = spaceGeo(true);
    bars.clear();
    const int N = letterCodes().size();
    for (int i = 0; i < N; ++i) {
        const double t = M_PI + 0.18 + (M_PI - 0.36) * i / (N - 1);
        const V3 pv{ 92 * std::cos(t), 93.5, -50 + 23 * std::sin(t) };
        const V3 rt{ pv.x * 0.5, pv.y + (97.5 - pv.y) * 0.5, pv.z + (-36 - pv.z) * 0.5 };
        bars.append({ pv, rt, R.pr(pv.x, pv.y, pv.z), R.pr(rt.x, rt.y, rt.z) });
    }
    guide.clear();
    for (const QPointF& q : { QPointF(-28, 96), QPointF(28, 96), QPointF(28, 100.5), QPointF(3, 100.5), QPointF(0, 102.6), QPointF(-3, 100.5), QPointF(-28, 100.5) })
        guide.append(R.pr(q.x(), q.y(), -7.8));
    vibBlack = { R.pr(-24, 104, -7), R.pr(24, 104, -7), R.pr(24, 107, -7), R.pr(-24, 107, -7) };
    vibRed = { R.pr(-24, 101, -7), R.pr(24, 101, -7), R.pr(24, 104, -7), R.pr(-24, 104, -7) };
    arc1 = line(ring(R, 0, 95.6, -50, 100, M_PI, 2 * M_PI, 40, 26));
    arc2 = line(ring(R, 0, 96.2, -50.6, 100, M_PI, 2 * M_PI, 40, 26));
    arc3 = line(ring(R, 0, 96.6, -51.2, 100, M_PI * 1.12, M_PI * 1.45, 14, 26));
}

void Machine::Impl::paintKey(QPainter& p, const Key& k, bool down) const
{
    const KeyGeo& g = down ? k.dn : k.up;
    const double K = R.K;
    const QPainterPath lv = line(g.lever);
    strokePath(p, lv, pen(QColor(0x14, 0x0c, 0x0e), 3.4 * K, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, lv, pen(QColor(0xa4, 0xa6, 0xaa), 2 * K, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, line(g.lever.mid(1)), pen(rgba("#ffffff", 0.35), 0.6 * K));
    fillPoly(p, g.side, hGrad({ { 0, QColor(0x55, 0x57, 0x5b) }, { 0.3, QColor(0xf0, 0xf1, 0xf2) }, { 0.55, QColor(0xa3, 0xa5, 0xa9) }, { 1, QColor(0x46, 0x48, 0x4c) } }));
    fillPoly(p, g.top, rGrad(0.38, 0.7, 0.75, { { 0, Qt::white }, { 0.5, QColor(0xcf, 0xd0, 0xd3) }, { 1, QColor(0x76, 0x78, 0x7c) } }));
    fillPoly(p, g.glass, rGrad(0.4, 0.72, 0.8, { { 0, QColor(0x3d, 0x3d, 0x43) }, { 0.6, QColor(0x15, 0x15, 0x19) }, { 1, QColor(0x05, 0x05, 0x06) } }));
    strokePath(p, line(g.hi), pen(rgba("#ffffff", 0.32), 0.9 * K, Qt::RoundCap));
    flatText(p, g.text, k.def.label, QStringLiteral("IBM Plex Mono"), k.def.small ? 4.3 : 7.2, QFont::Bold,
             k.def.small ? 1.6 : 2.6, QColor(0xef, 0xe6, 0xd2), k.def.small ? -0.2 : 0);
}

void Machine::Impl::buildBody()
{
    const double K = R.K;
    const QPointF a = R.pr(-215, 0, -225), b = R.pr(215, 0, -225), top = R.pr(0, 112, -52);
    bodyRect = QRectF(QPointF(qMin(a.x(), R.pr(-215, 0, 60).x()) - 30, top.y() - 30), QPointF(qMax(b.x(), R.pr(215, 0, 60).x()) + 30, R.bottom() + 40));
    body = QPixmap((bodyRect.size() * dpr).toSize());
    body.setDevicePixelRatio(dpr);
    body.fill(Qt::transparent);
    QPainter p(&body);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(-bodyRect.topLeft());

    // sombra na mesa e os pés
    {
        const QVector<QPointF> sh = { R.pr(-170, -1, -222), R.pr(170, -1, -222), R.pr(205, -1, -100), R.pr(200, -1, 46), R.pr(-200, -1, 46), R.pr(-205, -1, -100) };
        const QImage img = blurred(bodyRect.size().toSize(), dpr, [&](QPainter& x) {
            x.translate(-bodyRect.topLeft());
            fillPoly(x, sh, QColor(0, 0, 0, 158));
        }, 6 * K);
        p.drawImage(bodyRect.topLeft(), img);
        for (double x : { -128.0, 128.0 }) fillPoly(p, ring(R, x, -1.5, -194, 10, 0, 2 * M_PI, 16), QColor(0x0b, 0x06, 0x06));
    }

    // corpo: o perfil lateral puxado de -hw a hw, com as bordas mais escuras (o volume)
    static const double PROF[][2] = { { -4, 0 }, { -4, 78 }, { -5, 85 }, { -9, 90 }, { -15, 93.5 }, { -22, 95 }, { -80, 95 }, { -86, 94 },
                                      { -91, 91.5 }, { -95, 87 }, { -98, 80 }, { -100, 70 }, { -190, 22 }, { -194, 19.5 }, { -198, 16 }, { -200, 11 }, { -201, 0 } };
    constexpr int NP = int(sizeof(PROF) / sizeof(PROF[0]));
    for (int i = 0; i < NP - 1; ++i) {
        const double z1 = PROF[i][0], y1 = PROF[i][1], z2 = PROF[i + 1][0], y2 = PROF[i + 1][1];
        const V3 n = nrm({ 0, -(z2 - z1), y2 - y1 });
        if (!facing(n, { 0, (y1 + y2) / 2, (z1 + z2) / 2 })) continue;
        const QColor c = shade(en, n, { 0.34, 0.42, 28, 1 });
        const QVector<QPointF> pts = { R.pr(-hw(z1), y1, z1), R.pr(hw(z1), y1, z1), R.pr(hw(z2), y2, z2), R.pr(-hw(z2), y2, z2) };
        const double xl = (pts[0].x() + pts[3].x()) / 2, xr = (pts[1].x() + pts[2].x()) / 2;
        QLinearGradient g(xl, 0, xr, 0);
        const bool deck = z1 > -100;
        g.setColorAt(0, mul(c, deck ? 0.4 : 0.72));
        g.setColorAt(0.05, c);
        g.setColorAt(0.95, c);
        g.setColorAt(1, mul(c, deck ? 0.36 : 0.66));
        p.setPen(QPen(QBrush(g), 0.9));
        p.setBrush(g);
        p.drawPolygon(poly(pts));
    }
    // laterais chanfradas: aparecem porque o corpo fecha pra frente
    for (int sx : { -1, 1 }) {
        const V3 n = nrm({ double(sx), 0, -TP });
        const QColor c = shade(en, n, { 0.34, 0.3, 22, sx < 0 ? 1.0 : 0.8 });
        QVector<QPointF> pts, edge;
        for (int i = 0; i < NP; ++i)
            if (PROF[i][0] <= -100) {
                pts.append(R.pr(sx * hw(PROF[i][0]), PROF[i][1], PROF[i][0]));
                edge.append(R.pr(sx * hw(PROF[i][0]), PROF[i][1] + 0.2, PROF[i][0]));
            }
        pts.append(R.pr(sx * BW, 0, -100));
        const QPointF t0 = R.pr(sx * BW, 70, -100), t1 = R.pr(sx * hw(-201), 0, -201);
        QLinearGradient g(t0, t1);
        g.setColorAt(0, c);
        g.setColorAt(1, mul(c, 0.55));
        p.setPen(QPen(QBrush(g), 0.8));
        p.setBrush(g);
        p.drawPolygon(poly(pts));
        QColor e = towardWhite(en, 0.8);
        e.setAlphaF(sx < 0 ? 0.38 : 0.18);
        strokePath(p, line(edge), pen(e, 0.7 * K, Qt::FlatCap, Qt::RoundJoin));
    }
    // brilho da luminária no tampo
    {
        const QVector<QPointF> gl = ring(R, -60, 95.1, -48, 95, 0, 2 * M_PI, 30);
        QRadialGradient g(0.5, 0.5, 0.5);
        g.setCoordinateMode(QGradient::ObjectBoundingMode);
        g.setColorAt(0, rgba("#ffffff", 0.16));
        g.setColorAt(1, rgba("#ffffff", 0));
        fillPoly(p, gl, g);
    }
    // poço do teclado
    const double ZB = -101, ZF = -189, BX = wx(ZB), BF = wx(ZF);
    const QColor dk11 = mul(en, 0.11), dk22 = mul(en, 0.22), dk40 = mul(en, 0.4), dk20 = mul(en, 0.2);
    fillPoly(p, { R.pr(-BX, bankY(ZB), ZB), R.pr(BX, bankY(ZB), ZB), R.pr(BF, bankY(ZF), ZF), R.pr(-BF, bankY(ZF), ZF) },
             vGrad({ { 0, dk11 }, { 0.35, dk22 }, { 1, dk40 } }));
    fillPoly(p, { R.pr(-BX, bankY(ZB), ZB), R.pr(BX, bankY(ZB), ZB), R.pr(wx(-122), bankY(-122), -122), R.pr(-wx(-122), bankY(-122), -122) },
             vGrad({ { 0, QColor(0, 0, 0, 153) }, { 1, QColor(0, 0, 0, 0) } }));
    fillPoly(p, { R.pr(-BX, slopeY(ZB), ZB), R.pr(BX, slopeY(ZB), ZB), R.pr(BX, bankY(ZB), ZB), R.pr(-BX, bankY(ZB), ZB) }, shade(en, { 0, 0, -1 }, { 0.34, 0.1, 40, 0.42 }));
    fillPoly(p, { R.pr(-BX, slopeY(ZB), ZB), R.pr(-BX, bankY(ZB), ZB), R.pr(-BF, bankY(ZF), ZF), R.pr(-BF, slopeY(ZF), ZF) }, shade(en, { 1, 0, 0 }, { 0.34, 0.15, 40, 0.62 }));
    fillPoly(p, { R.pr(BX, slopeY(ZB), ZB), R.pr(BX, bankY(ZB), ZB), R.pr(BF, bankY(ZF), ZF), R.pr(BF, slopeY(ZF), ZF) }, dk20);

    // alavancas deitadas no fundo, em leque até o eixo
    QPainterPath flv, flh, slotHoles;
    for (const Key& k : keys) {
        const KeyDef& kd = k.def;
        if (kd.z + 19 < -102)
            slotHoles.addPolygon(poly({ R.pr(kd.x - 1.7, bankY(kd.z + 17) + 2.45, kd.z + 17), R.pr(kd.x + 1.7, bankY(kd.z + 17) + 2.45, kd.z + 17),
                                    R.pr(kd.x + 1.7, bankY(kd.z + 21) + 2.45, kd.z + 21), R.pr(kd.x - 1.7, bankY(kd.z + 21) + 2.45, kd.z + 21) }));
        const double za = kd.z + 19 < -102 ? kd.z + 19 : -102, xe = kd.x * 0.86;
        flv.addPath(line({ R.pr(kd.x, bankY(za) + 1.2, za), R.pr(xe, bankY(-106) + 1.6, -106) }));
        flh.addPath(line({ R.pr(kd.x - 0.5, bankY(za) + 1.7, za), R.pr(xe - 0.5, bankY(-106) + 2.1, -106) }));
    }
    strokePath(p, flv, pen(QColor(0x1d, 0x1e, 0x22), 2.4 * K, Qt::RoundCap));
    strokePath(p, flv, pen(QColor(0x55, 0x57, 0x5d), 1.4 * K, Qt::RoundCap));
    strokePath(p, flh, pen(rgba("#d6d8dc", 0.4), 0.4 * K));
    {
        const double zA = -106;
        strokePath(p, line({ R.pr(-wx(zA) + 3, bankY(zA) + 3, zA), R.pr(wx(zA) - 3, bankY(zA) + 3, zA) }), pen(QColor(0x2b, 0x2c, 0x30), 4.6 * K, Qt::RoundCap));
        strokePath(p, line({ R.pr(-wx(zA) + 3, bankY(zA) + 3.8, zA - 0.4), R.pr(wx(zA) - 3, bankY(zA) + 3.8, zA - 0.4) }), pen(QColor(0xc9, 0xcb, 0xcf), 1.6 * K, Qt::RoundCap));
    }
    for (int r = 1; r <= 3; ++r) {
        const double z0 = KZ[r] + 17, z1 = KZ[r] + 21, x = wx(z0) - 4, x1 = wx(z1) - 4, h = 2.4;
        fillPoly(p, { R.pr(-x, bankY(z0) + h, z0), R.pr(x, bankY(z0) + h, z0), R.pr(x1, bankY(z1) + h, z1), R.pr(-x1, bankY(z1) + h, z1) }, shade(STL, nrm({ 0, 1, 0.53 }), { 0.34, 0.5, 30, 1 }));
        fillPoly(p, { R.pr(-x, bankY(z0) + h, z0), R.pr(x, bankY(z0) + h, z0), R.pr(x, bankY(z0), z0), R.pr(-x, bankY(z0), z0) }, shade(STL, { 0, 0, -1 }, { 0.34, 0.2, 40, 0.7 }));
        strokePath(p, line({ R.pr(-x, bankY(z0) + h, z0), R.pr(x, bankY(z0) + h, z0) }), pen(rgba("#ffffff", 0.45), 0.35 * K));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x0c, 0x0b, 0x0d));
    p.drawPath(slotHoles);
    // sombra de cada tecla no fundo do poço
    {
        const QImage img = blurred(bodyRect.size().toSize(), dpr, [&](QPainter& x) {
            x.translate(-bodyRect.topLeft());
            x.setPen(Qt::NoPen);
            x.setBrush(QColor(0, 0, 0, 191));
            for (const Key& k : keys) x.drawPolygon(poly(ring(R, k.def.x + 2.5, bankY(k.def.z + 3) + 0.1, k.def.z + 3, 9.6, 0, 2 * M_PI, 18)));
            x.drawPolygon(poly({ R.pr(-86, bankY(-180) + 0.1, -180), R.pr(94, bankY(-180) + 0.1, -180), R.pr(94, bankY(-188) + 0.1, -188), R.pr(-86, bankY(-188) + 0.1, -188) }));
        }, 1.6 * K);
        p.drawImage(bodyRect.topLeft(), img);
    }
    {
        QColor l1 = towardWhite(en, 0.8), l2 = l1;
        l1.setAlphaF(0.35);
        l2.setAlphaF(0.18);
        strokePath(p, line({ R.pr(-BF, slopeY(ZF) + 0.2, ZF), R.pr(BF, slopeY(ZF) + 0.2, ZF) }), pen(l1, 0.7 * K));
        QPainterPath ls = line({ R.pr(-BX, slopeY(ZB) + 0.2, ZB), R.pr(-BF, slopeY(ZF) + 0.2, ZF) });
        ls.addPath(line({ R.pr(BX, slopeY(ZB) + 0.2, ZB), R.pr(BF, slopeY(ZF) + 0.2, ZF) }));
        strokePath(p, ls, pen(l2, 0.5 * K));
    }
    // frisos, filete dourado, decalque
    {
        QColor ts = dk20;
        ts.setAlphaF(0.7);
        strokePath(p, line({ R.pr(-178, 93.2, -88.4), R.pr(178, 93.2, -88.4) }), pen(ts, 1.2 * K));
        strokePath(p, line({ R.pr(-178, 94.4, -86.3), R.pr(178, 94.4, -86.3) }), pen(QColor(0xe7, 0xe8, 0xea), 1.8 * K, Qt::RoundCap));
        strokePath(p, line({ R.pr(-176, 84.6, -95.9), R.pr(176, 84.6, -95.9) }), pen(rgba("#d2a752", 0.85), 0.45 * K));
        auto fz = [](double y) { return -91 - (91.5 - y) * (4.0 / 4.5); };
        const double DY = 89.6;
        QPainterPath fil = line({ R.pr(-70, DY, fz(DY)), R.pr(-34, DY, fz(DY)) });
        fil.addPath(line({ R.pr(34, DY, fz(DY)), R.pr(70, DY, fz(DY)) }));
        strokePath(p, fil, pen(QColor(0xc9, 0x9a, 0x3e), 0.45 * K));
        for (double x : { -73.0, 73.0 })
            fillPoly(p, { R.pr(x - 2.2, DY, fz(DY)), R.pr(x, DY + 1.9, fz(DY + 1.9)), R.pr(x + 2.2, DY, fz(DY)), R.pr(x, DY - 1.9, fz(DY - 1.9)) }, QColor(0xd9, 0xb1, 0x5f));
        QLinearGradient gold(0, -7, 0, 0);
        gold.setColorAt(0, QColor(0xf8, 0xe2, 0xa4));
        gold.setColorAt(0.55, QColor(0xc9, 0x9a, 0x3e));
        gold.setColorAt(1, QColor(0xec, 0xcb, 0x7a));
        flatText(p, aff(R, { 1.6, DY, fz(DY) }, { 1, 0, 0 }, { 0, -0.747, -0.664 }), QStringLiteral("QENNA"), QStringLiteral("Cinzel"), 7.4, QFont::Bold,
                 2.7, QBrush(gold), 3.6, pen(QColor(0x5a, 0x3a, 0x0e), 2.0));
    }
    // a cesta das hastes
    fillPoly(p, ring(R, 0, 95.25, -50, 100, 0, 2 * M_PI, 48, 26), rGrad(0.5, 0.8, 0.8, { { 0, QColor(0x05, 0x01, 0x02) }, { 1, dk20 } }));
    // carretéis (sem o miolo, que gira)
    for (double cx : { -128.0, 128.0 }) {
        const double cz = -52, r = 24, y0 = 95, y1 = 102;
        QColor sh = mul(en, 0.12);
        sh.setAlphaF(0.55);
        fillPoly(p, ring(R, cx, y0 - 0.3, cz + 3, r + 2, 0, 2 * M_PI, 24), sh);
        QVector<QPointF> side = ring(R, cx, y1, cz, r, M_PI, 2 * M_PI, 16);
        QVector<QPointF> lo = ring(R, cx, y0, cz, r, M_PI, 2 * M_PI, 16);
        std::reverse(lo.begin(), lo.end());
        fillPoly(p, side + lo, hGrad({ { 0, QColor(0x4a, 0x4c, 0x50) }, { 0.3, QColor(0xe9, 0xea, 0xec) }, { 0.6, QColor(0x9a, 0x9c, 0xa0) }, { 1, QColor(0x3c, 0x3e, 0x42) } }));
        fillPoly(p, ring(R, cx, y1, cz, r, 0, 2 * M_PI, 30), rGrad(0.36, 0.7, 0.8, { { 0, Qt::white }, { 0.4, QColor(0xd6, 0xd7, 0xda) }, { 0.8, QColor(0x8a, 0x8c, 0x90) }, { 1, QColor(0x5a, 0x5c, 0x60) } }));
        QPainterPath rings = line(ring(R, cx, y1 + 0.05, cz, 17, 0, 2 * M_PI, 26));
        rings.addPath(line(ring(R, cx, y1 + 0.05, cz, 10.5, 0, 2 * M_PI, 20)));
        strokePath(p, rings, pen(QColor(0, 0, 0, 41), 0.5 * K));
    }
    // fita, postes (no modo "Só a cabeça" eles andam: paintHead)
    if (!movingHead) paintRibbon(p, 0);
    // hastes paradas
    {
        QPainterPath bl;
        for (const Bar& b : bars) bl.addPath(line({ b.P0, b.R }));
        strokePath(p, bl, pen(QColor(0xc9, 0xc5, 0xbb), 1.05 * K, Qt::RoundCap));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xeb, 0xe8, 0xdf));
        for (const Bar& b : bars) p.drawEllipse(b.R, 1.5 * K, 1.5 * K);
    }
    // plaquinha de latão
    {
        QLinearGradient brass(0, 0, 0, 1);
        brass.setCoordinateMode(QGradient::ObjectBoundingMode);
        brass.setColorAt(0, QColor(0xf0, 0xd3, 0x8c));
        brass.setColorAt(0.5, QColor(0xb8, 0x89, 0x3a));
        brass.setColorAt(1, QColor(0xe2, 0xbd, 0x6c));
        p.setPen(pen(QColor(0x6d, 0x4c, 0x17), 0.25 * K));
        p.setBrush(brass);
        p.drawPolygon(poly({ R.pr(-26, 9.6, -200.4), R.pr(26, 9.6, -200.4), R.pr(26, 2.4, -200.9), R.pr(-26, 2.4, -200.9) }));
        for (double x : { -22.0, 22.0 }) fillPoly(p, ring(R, x, 6, -201, 0.9, 0, 2 * M_PI, 8), QColor(0x6d, 0x4c, 0x17));
        flatText(p, aff(R, { 0, 6, -200.7 }, { 1, 0, 0 }, { 0, -1, 0 }), QStringLiteral("Nº 100"), QStringLiteral("Cinzel"), 4.3, QFont::Bold, 1.6,
                 QColor(0x3b, 0x2a, 0x0c), 0.5);
    }
    p.end();

    // silhueta: o casco convexo do corpo, do trilho e dos carretéis
    QVector<QPointF> pts;
    for (int i = 0; i < NP; ++i)
        for (int sx : { -1, 1 }) pts.append(R.pr(sx * hw(PROF[i][0]), PROF[i][1], PROF[i][0]));
    for (int sx : { -1, 1 }) pts.append(R.pr(sx * 152, 102, -52));
    std::sort(pts.begin(), pts.end(), [](const QPointF& a, const QPointF& b) { return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y()); });
    auto cross = [](const QPointF& o, const QPointF& a, const QPointF& b) { return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x()); };
    QVector<QPointF> hull(2 * pts.size());
    int k = 0;
    for (int i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    for (int i = pts.size() - 2, t = k + 1; i >= 0; --i) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    hull.resize(qMax(0, k - 1));
    sil = QPainterPath();
    sil.addPolygon(poly(hull));
    sil.closeSubpath();
}

void Machine::Impl::buildCarriage()
{
    const double K = R.K;
    const double half = R.pageW / K / 2, pad = R.pad / K, cw = R.cw / K, xr = half + 22, rw = half + 50;
    const QPointF tl = R.pr(-(xr + 95), 150, -14), br = R.pr(xr + 40, 84, 30);
    carRect = QRectF(QPointF(tl.x() - 20, tl.y() - 60), QPointF(br.x() + 20, R.pr(0, 86, 2).y() + 12));
    car = QPixmap((carRect.size() * dpr).toSize());
    car.setDevicePixelRatio(dpr);
    car.fill(Qt::transparent);
    QPainter p(&car);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(-carRect.topLeft());
    // trilho do carro, no esmalte
    fillPoly(p, { R.pr(-rw, 100, 2), R.pr(rw, 100, 2), R.pr(rw, 100, 30), R.pr(-rw, 100, 30) }, shade(en, { 0, 1, 0 }, { 0.34, 0.3, 40, 1 }));
    fillPoly(p, { R.pr(-rw, 100, 2), R.pr(rw, 100, 2), R.pr(rw, 86, 2), R.pr(-rw, 86, 2) }, shade(en, { 0, 0, -1 }, { 0.34, 0.2, 40, 1 }));
    strokePath(p, line({ R.pr(-rw + 2, 100, 2.2), R.pr(rw - 2, 100, 2.2) }), pen(rgba("#ffffff", 0.3), 0.6 * K));
    // cilindros ao longo do x: rolo, colares e botões frisados
    auto cyl = [&](double x0, double x1, double r, const QColor& col, Sh o, bool ridge) {
        const int n = ridge ? 28 : 16;
        for (int i = 0; i < n; ++i) {
            const double a0 = -1.4 + i * (4.2 / n), a1 = a0 + 4.2 / n, am = (a0 + a1) / 2;
            const V3 nm{ 0, std::sin(am), -std::cos(am) };
            if (!facing(nm, { (x0 + x1) / 2, 110 + r * std::sin(am), 12 - r * std::cos(am) })) continue;
            auto pt = [&](double x, double a) { return R.pr(x, 110 + r * std::sin(a), 12 - r * std::cos(a)); };
            Sh oo = o;
            oo.m = ridge && (i % 2) ? 0.62 : 1;
            const QColor c = shade(col, nm, oo);
            p.setPen(QPen(c, 0.6));
            p.setBrush(c);
            p.drawPolygon(poly({ pt(x0, a0), pt(x1, a0), pt(x1, a1), pt(x0, a1) }));
        }
    };
    cyl(-xr, xr, 16, RUB, { 0.5, 0.35, 18, 1 }, false);
    cyl(-xr - 5, -xr, 18.5, CHR, { 0.34, 0.6, 25, 1 }, false);
    cyl(xr, xr + 5, 18.5, CHR, { 0.34, 0.6, 25, 1 }, false);
    cyl(-xr - 31, -xr - 5, 20.5, BAK, { 0.5, 0.35, 20, 1 }, true);
    cyl(xr + 5, xr + 31, 20.5, BAK, { 0.5, 0.35, 20, 1 }, true);
    // régua de colunas, presa no carro
    const double sx = half + 14;
    p.setPen(pen(QColor(0x6a, 0x6c, 0x70), 0.25 * K));
    p.setBrush(QColor(0xd9, 0xda, 0xdd));
    p.drawPolygon(poly({ R.pr(-sx, 98.8, -5.1), R.pr(sx, 98.8, -5.1), R.pr(sx, 94.2, -7.4), R.pr(-sx, 94.2, -7.4) }));
    strokePath(p, line({ R.pr(-sx, 98.8, -5.1), R.pr(sx, 98.8, -5.1) }), pen(Qt::white, 0.35 * K));
    QPainterPath ticks;
    for (int i = 0; i <= R.cols; ++i) {
        const double x = -half + pad + i * cw, h = i % 10 == 0 ? 2.2 : i % 5 == 0 ? 1.6 : 1.05;
        ticks.addPath(line({ R.pr(x, 98.6, -5.2), R.pr(x, 98.6 - h, -5.2 - h * 0.5) }));
        if (i % 10 == 0 && i > 0)
            flatText(p, aff(R, { x, 95.2, -6.9 }, { 1, 0, 0 }, { 0, -0.9, -0.44 }), QString::number(i), QStringLiteral("IBM Plex Mono"), 2.7, QFont::Bold, 1,
                     QColor(0x2c, 0x2c, 0x2e));
    }
    strokePath(p, ticks, pen(QColor(0x2c, 0x2c, 0x2e), 0.22 * K));
    p.end();

    // alavanca de retorno e a etiqueta (desenhadas a cada quadro)
    lever = { R.pr(-xr - 14, 118, 8), R.pr(-xr - 24, 128, 2), R.pr(-xr - 42, 135, -6), R.pr(-xr - 66, 137, -11) };
    leverBase = lever.first();
    pd0 = R.pr(-xr - 66, 137, -11);
    pd1 = R.pr(-xr - 86, 137.6, -12);
    tagO = R.pr(-xr - 82, 136, -12);
    tagS = R.ppx(-xr - 82, 136, -12);
    QRectF box = QPolygonF(lever).boundingRect().united(QRectF(pd0, pd1).normalized());
    box = box.united(QRectF(tagO.x() - 9 * tagS, tagO.y(), 18 * tagS, 32 * tagS));
    leverBox = box.adjusted(-6 * K, -6 * K, 6 * K, 6 * K);
}

void Machine::Impl::paintRibbon(QPainter& p, double hx) const
{
    const double K = R.K;
    for (int sx : { -1, 1 }) {
        const V3 A{ sx * 106.0, 101, -46 }, B{ sx * 24.0 + hx, 104, -7.5 };
        strokePath(p, line({ R.pr(sx * 104, 95, -46), R.pr(sx * 104, 104.5, -46) }), pen(QColor(0x85, 0x87, 0x8b), 2.6 * K, Qt::RoundCap));
        fillPoly(p, { R.pr(A.x, A.y - 2.3, A.z), R.pr(B.x, B.y - 2.3, B.z), R.pr(B.x, B.y + 2.3, B.z), R.pr(A.x, A.y + 2.3, A.z) }, QColor(0x1b, 0x14, 0x16));
        strokePath(p, line({ R.pr(A.x, A.y - 1.2, A.z), R.pr(B.x, B.y - 1.2, B.z) }), pen(QColor(0x8f, 0x1b, 0x1b), 0.9 * K));
        strokePath(p, line({ R.pr(A.x, A.y + 2, A.z), R.pr(B.x, B.y + 2, B.z) }), pen(rgba("#ffffff", 0.14), 0.4 * K));
    }
    QPainterPath posts = line({ R.pr(-16 + hx, 89, -8.5), R.pr(-16 + hx, 100.2, -7.6) });
    posts.addPath(line({ R.pr(16 + hx, 89, -8.5), R.pr(16 + hx, 100.2, -7.6) }));
    strokePath(p, posts, pen(QColor(0x85, 0x87, 0x8b), 1.6 * K, Qt::RoundCap));
}

// Vibrador (sobe na batida) com a fita bicolor, e a guia por cima dele.
void Machine::Impl::paintHead(QPainter& p, const Dyn& dy) const
{
    const double K = R.K;
    const double hx = movingHead ? dy.headX : 0.0;
    if (movingHead) {
        // a fita vem dos carretéis até a cabeça, onde ela estiver
        paintRibbon(p, hx);
        // e um carrinho no trilho embaixo dela, que é quem anda
        QPainterPath rail = line({ R.pr(-150, 88.6, -9), R.pr(150, 88.6, -9) });
        strokePath(p, rail, pen(QColor(0x5a, 0x5c, 0x60), 1.4 * K, Qt::RoundCap));
        fillPoly(p, { R.pr(hx - 20, 87, -9.2), R.pr(hx + 20, 87, -9.2), R.pr(hx + 20, 90.5, -8.8), R.pr(hx - 20, 90.5, -8.8) },
                 hGrad({ { 0, QColor(0x4a, 0x4c, 0x50) }, { 0.35, QColor(0xe9, 0xea, 0xec) }, { 0.65, QColor(0x9a, 0x9c, 0xa0) }, { 1, QColor(0x3c, 0x3e, 0x42) } }));
    }
    QVector<QPointF> gd = guide, vb = vibBlack, vr = vibRed;
    if (movingHead && !qFuzzyIsNull(hx)) {
        gd.clear();
        for (const QPointF& q : { QPointF(-28, 96), QPointF(28, 96), QPointF(28, 100.5), QPointF(3, 100.5), QPointF(0, 102.6), QPointF(-3, 100.5), QPointF(-28, 100.5) })
            gd.append(R.pr(q.x() + hx, q.y(), -7.8));
        vb = { R.pr(hx - 24, 104, -7), R.pr(hx + 24, 104, -7), R.pr(hx + 24, 107, -7), R.pr(hx - 24, 107, -7) };
        vr = { R.pr(hx - 24, 101, -7), R.pr(hx + 24, 101, -7), R.pr(hx + 24, 104, -7), R.pr(hx - 24, 104, -7) };
    }
    p.save();
    p.translate(0, -4.2 * K * dy.vib);
    fillPoly(p, vb, QColor(0x1b, 0x14, 0x16));
    fillPoly(p, vr, QColor(0x8f, 0x1b, 0x1b));
    p.restore();
    p.setPen(pen(QColor(0x7d, 0x7f, 0x83), 0.25 * K));
    p.setBrush(QColor(0xd7, 0xd8, 0xdb));
    p.drawPolygon(poly(gd));
}

void Machine::paintHead(QPainter& p, const Dyn& dy) const
{
    if (!ready()) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    d->paintHead(p, dy);
    p.restore();
}

void Machine::paintBody(QPainter& p) const
{
    if (!ready()) return;
    p.drawPixmap(d->bodyRect.topLeft(), d->body);
}

void Machine::paintMoving(QPainter& p, const Dyn& dy) const
{
    if (!ready()) return;
    const Rig& R = d->R;
    const double K = R.K;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    // miolo dos carretéis
    for (double cx : { -128.0, 128.0 }) {
        const double cz = -52, y = 102.2;
        QPainterPath spokes;
        for (int i = 0; i < 3; ++i) {
            const double a = dy.spin * M_PI / 180 + i * 2 * M_PI / 3;
            spokes.addPath(line({ R.pr(cx + 5 * std::cos(a), y, cz + 5 * std::sin(a)), R.pr(cx + 14 * std::cos(a), y, cz + 14 * std::sin(a)) }));
        }
        strokePath(p, spokes, pen(QColor(0x3a, 0x3b, 0x3e), 1.7 * K, Qt::RoundCap));
        fillPoly(p, ring(R, cx, y + 0.1, cz, 4, 0, 2 * M_PI, 14), QColor(0x5a, 0x5c, 0x60));
        fillPoly(p, ring(R, cx, y + 0.2, cz, 1.6, 0, 2 * M_PI, 10), QColor(0xe6, 0xe7, 0xe9));
    }
    // vibrador e guia (no modo "Só a cabeça", junto com a fita, onde a cabeça estiver)
    if (!dy.skipHead) d->paintHead(p, dy);
    // a haste que bate: gira em volta do pivô num arco até o ponto de batida
    if (dy.bar >= 0 && dy.bar < d->bars.size() && dy.barT > 0) {
        const auto& b = d->bars[dy.bar];
        const double f = dy.barT;
        const V3 S{ d->movingHead ? dy.headX : 0.0, 107.5, -8.6 };
        V3 q{ b.rt.x + (S.x - b.rt.x) * f, b.rt.y + (S.y - b.rt.y) * f, b.rt.z + (S.z - b.rt.z) * f };
        q.y += std::sin(f * M_PI) * 9;
        const QPointF Q = R.pr(q.x, q.y, q.z);
        strokePath(p, line({ b.P0, Q }), pen(QColor(0xc9, 0xc5, 0xbb), (1.05 + f * 0.7) * K, Qt::RoundCap));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xeb, 0xe8, 0xdf));
        const double rr = (1.5 + f * 0.8) * K;
        p.drawEllipse(Q, rr, rr);
    }
    // o arco cromado na frente da cesta
    {
        QColor a = mul(d->en, 0.2);
        a.setAlphaF(0.6);
        strokePath(p, d->arc1, pen(a, 2.6 * K));
        strokePath(p, d->arc2, pen(QColor(0xdc, 0xdd, 0xe0), 1.9 * K, Qt::RoundCap));
        strokePath(p, d->arc3, pen(rgba("#ffffff", 0.7), 0.6 * K, Qt::RoundCap));
    }
    // teclas, de trás pra frente
    for (const auto& k : d->keys) d->paintKey(p, k, dy.down.contains(k.def.code));
    // barra de espaço
    {
        const auto& s = dy.down.contains(QStringLiteral("Space")) ? d->spaceDn : d->spaceUp;
        strokePath(p, s.arms, pen(QColor(0x85, 0x87, 0x8b), 2.4 * K, Qt::RoundCap));
        fillPoly(p, s.top, hGrad({ { 0, QColor(0x55, 0x57, 0x5b) }, { 0.3, QColor(0xf0, 0xf1, 0xf2) }, { 0.55, QColor(0xa3, 0xa5, 0xa9) }, { 1, QColor(0x46, 0x48, 0x4c) } }));
        fillPoly(p, s.front, shade(CHR, { 0, 0, -1 }, { 0.34, 0.5, 40, 0.8 }));
        strokePath(p, s.hi, pen(rgba("#ffffff", 0.6), 0.7 * K));
    }
    p.restore();
}

void Machine::paintCarriage(QPainter& p, const Dyn& dy, const QRectF& clipOut) const
{
    if (!ready()) return;
    const double K = d->R.K;
    p.save();
    if (!clipOut.isEmpty()) {
        QPainterPath keep;
        keep.addRect(d->carRect.united(clipOut).adjusted(-10, -10, 10, 10));
        QPainterPath hole;
        hole.addRect(clipOut);
        p.setClipPath(keep.subtracted(hole), Qt::IntersectClip);
    }
    p.drawPixmap(d->carRect.topLeft(), d->car);
    p.restore();

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(d->leverBase);
    p.rotate(-12 * dy.lever);
    p.translate(-d->leverBase);
    const QPainterPath lv = line(d->lever);
    strokePath(p, lv, pen(QColor(0x55, 0x57, 0x5b), 3.4 * K, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, lv, pen(QColor(0xe4, 0xe5, 0xe7), 2.2 * K, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, line({ d->pd0, d->pd1 }), pen(QColor(0x6a, 0x6c, 0x70), 6.4 * K, Qt::RoundCap));
    strokePath(p, line({ d->pd0, d->pd1 }), pen(QColor(0xe9, 0xea, 0xec), 4.6 * K, Qt::RoundCap));
    // a etiqueta "100", pendurada pelo barbante (em mm, desenhada na escala do ponto)
    p.translate(d->tagO);
    p.scale(d->tagS, d->tagS);
    p.rotate(dy.tag);
    strokePath(p, line({ QPointF(-1, 0), QPointF(0.6, 12) }), pen(QColor(0xcd, 0xb6, 0x8a), 0.45));
    p.setPen(pen(QColor(0x8a, 0x6a, 0x3e), 0.35));
    p.setBrush(QColor(0xc9, 0xa7, 0x74));
    p.drawPolygon(poly({ QPointF(-3.8, 10.6), QPointF(4.2, 10.6), QPointF(7.6, 14), QPointF(7.6, 31), QPointF(-7.6, 31), QPointF(-7.6, 14) }));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x2a, 0x18, 0x0f));
    p.drawEllipse(QPointF(0.2, 14.6), 1.2, 1.2);
    flatText(p, QTransform(), QStringLiteral("100"), QStringLiteral("Caveat"), 10, QFont::Medium, 26, QColor(0x4a, 0x2e, 0x12));
    p.restore();
}

QPainterPath Machine::silhouette() const { return d->sil; }
QRectF Machine::bounds() const { return d->bodyRect; }

QString Machine::keyAt(const QPointF& pt) const
{
    // da frente pra trás: a tecla da frente cobre a de trás
    for (int i = d->keys.size() - 1; i >= 0; --i)
        if (poly(d->keys[i].up.top).containsPoint(pt, Qt::OddEvenFill)) return d->keys[i].def.code;
    if (poly(d->spaceUp.top).containsPoint(pt, Qt::OddEvenFill) || poly(d->spaceUp.front).containsPoint(pt, Qt::OddEvenFill)) return QStringLiteral("Space");
    return QString();
}

QRectF Machine::leverRect() const { return d->leverBox; }

int Machine::barFor(const QString& code) const
{
    const int k = letterCodes().indexOf(code);
    const int n = d->bars.size();
    if (n == 0) return -1;
    return ((k < 0 ? int(qHash(code) % 45) : k) * 19) % n;
}

QString Machine::codeForChar(QChar ch)
{
    if (ch == QLatin1Char(' ')) return QStringLiteral("Space");
    const QString lo = QString(ch).toLower();
    const auto& m = charToCode();
    if (m.contains(lo)) return m.value(lo);
    const QString base = lo.normalized(QString::NormalizationForm_D).left(1);
    if (m.contains(base)) return m.value(base);
    const QStringList& codes = letterCodes();
    return codes.at(int(hashf(ch.unicode()) * codes.size()) % codes.size());
}

QString Machine::textForCode(const QString& code)
{
    if (code == QLatin1String("Space")) return QStringLiteral(" ");
    for (int r = 0; r < 4; ++r)
        for (const auto& k : row(r))
            if (k.first == code) return k.second.toLower();
    return QString();
}

QString Machine::codeForKey(int qtKey, const QString& text)
{
    switch (qtKey) {
    case Qt::Key_Backspace: return QStringLiteral("Backspace");
    case Qt::Key_Tab: return QStringLiteral("Tab");
    case Qt::Key_CapsLock: return QStringLiteral("CapsLock");
    case Qt::Key_Shift: return QStringLiteral("ShiftLeft");
    case Qt::Key_Space: return QStringLiteral("Space");
    default: break;
    }
    if (!text.isEmpty() && text.at(0).isPrint()) return codeForChar(text.at(0));
    return QString();
}

// ================================================================ mesa

namespace {

// ================================================================ ambiente
// Refeito em 07/12/2026 (Lab typist-ambiente, concepts/typist-ambiente). O Pe
// achava a parede, a janela e a mesa "meio off": a mesa parecia um assoalho
// (tábuas correndo pro fundo, emendas convergindo) e a janela era um adesivo
// 2D numa cena 3D. Agora tudo usa a câmera da máquina: a mesa é o plano y=0 e
// encosta na parede (z=WZ); as tábuas correm de lado a lado, com veio de anéis
// de tronco; a janela tem a espessura da parede (vão), guarnição, peitoril com
// testeira e caixilho com baguetes; a luz é a mesma luminária (frente,
// esquerda, alta), então o lado direito do vão acende e o esquerdo fica na
// sombra. A câmera olha 28° pra baixo: só ~16 cm de parede aparecem acima da
// mesa, por isso as peças da janela são finas e o peitoril fica baixo.

struct DeskCfg {
    QColor top;
    bool planks = true;
    QColor mat;         // inválida = sem forro
    bool stitch = false;
};

DeskCfg deskCfg(const QString& v)
{
    const QColor walnut(96, 62, 40);
    if (v == QLatin1String("oak")) return { QColor(176, 128, 82), true, QColor(), false };
    if (v == QLatin1String("ebony")) return { QColor(46, 36, 31), true, QColor(), false };
    if (v == QLatin1String("felt")) return { walnut, true, QColor(44, 92, 62), false };
    if (v == QLatin1String("leather")) return { walnut, true, QColor(96, 30, 34), true };
    if (v == QLatin1String("concrete")) return { QColor(122, 118, 112), false, QColor(), false };
    const QColor c(v);
    if (v.startsWith(QLatin1Char('#')) && c.isValid()) return { c, true, QColor(), false };
    return { walnut, true, QColor(), false };
}

constexpr double WZ = 440, SASH = 40, SILL = 18, ST = 11, NOSE = 20, CAS = 40, CASD = 9, RAIL = 18, STILE = 24, MUL = 9;
constexpr double TR = 1.4;   // texels por mm das texturas

QColor wallBase(const QString& w)
{
    if (w == QLatin1String("green")) return QColor(60, 88, 72);
    if (w == QLatin1String("panel")) return QColor(112, 74, 48);
    if (w == QLatin1String("brick")) return QColor(146, 72, 50);
    return QColor(150, 128, 104);
}

// ---- ruído
inline double ih(int x, int y, int s)
{
    quint32 h = quint32(x) * 374761393u + quint32(y) * 668265263u + quint32(s) * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return h / 4294967296.0;
}
double vn(double x, double y, int s)
{
    const double fx = std::floor(x), fy = std::floor(y);
    const int xi = int(fx), yi = int(fy);
    const double xf = x - fx, yf = y - fy, u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    const double a = ih(xi, yi, s), b = ih(xi + 1, yi, s), c = ih(xi, yi + 1, s), d = ih(xi + 1, yi + 1, s);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
double fbm(double x, double y, int o, int s)
{
    double t = 0, a = 0.5, f = 1, n = 0;
    for (int i = 0; i < o; ++i) {
        t += a * vn(x * f, y * f, s + i * 17);
        n += a;
        a *= 0.5;
        f *= 2.03;
    }
    return t / n;
}

// ---- tábuas: o miolo do tronco corre quase paralelo à tábua, um pouco
// inclinado; onde ele chega perto da superfície os anéis fecham em "catedral"
struct Board {
    double a, b, vp, d0, al, uo, fr, tone;
    int s;
};
QVector<Board> mkBoards(double v0, double v1, double wMin, double wVar, int seed)
{
    QVector<Board> B;
    double v = v0;
    for (int i = 0; v < v1; ++i) {
        const double bw = wMin + ih(i, 1, seed) * wVar;
        B.append({ v, v + bw, v + bw * (0.25 + ih(i, 2, seed) * 0.5), 5 + ih(i, 3, seed) * 36,
                   (ih(i, 4, seed) < 0.5 ? -1 : 1) * (0.012 + ih(i, 5, seed) * 0.045), (ih(i, 6, seed) - 0.5) * 1100,
                   1 / (2.6 + ih(i, 7, seed) * 2.2), 0.86 + ih(i, 8, seed) * 0.28, seed * 100 + i * 31 });
        v += bw;
    }
    return B;
}
// o tom e o lenho tardio (0..1) num ponto: u ao longo da tábua, v atravessando
std::pair<double, double> woodK(double u, double v, const Board& b)
{
    const double dv = v - b.vp, dp = b.d0 + b.al * (u - b.uo);
    const double R = std::sqrt(dv * dv + dp * dp) + 5 * (fbm(u / 220, v / 38, 3, b.s) - 0.5) + 1.2 * (vn(u / 30, v / 6, b.s + 5) - 0.5);
    const double f = R * b.fr - std::floor(R * b.fr);
    const double late = f > 0.58 ? std::pow((f - 0.58) / 0.42, 1.6) : 0;
    const double fig = 0.9 + 0.2 * fbm(u / 300, v / 70, 2, b.s + 9);
    const double pore = vn(u / 9, v / 1.3, b.s + 3) > 0.8 ? 0.84 : 1;
    return { b.tone * fig * pore, late };
}

inline QRgb rgbK(const QColor& c, double kr, double kg, double kb)
{
    return qRgb(qBound(0, int(c.red() * kr), 255), qBound(0, int(c.green() * kg), 255), qBound(0, int(c.blue() * kb), 255));
}

// Uma textura e as metades dela (cada nível com metade da altura): a mesa vista
// de longe espreme muitas linhas da textura numa linha da tela, e sem a média o
// veio vira chuvisco.
using Mip = QVector<QImage>;
Mip mipOf(const QImage& img)
{
    Mip m{ img };
    while (m.last().height() > 2 && m.size() < 8)
        m.append(m.last().scaled(m.last().width(), m.last().height() / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    return m;
}
const Mip& cachedTex(const QString& key, const std::function<QImage()>& make)
{
    static QHash<QString, Mip> cache;
    auto it = cache.find(key);
    if (it != cache.end()) return it.value();
    if (cache.size() > 5) cache.clear();
    return cache.insert(key, mipOf(make())).value();
}

const Mip& deskTex(const DeskCfg& c, double xR, double z0)
{
    const QString key = QStringLiteral("d|%1|%2|%3|%4").arg(c.planks).arg(c.top.name()).arg(xR).arg(z0);
    return cachedTex(key, [&]() {
        const int w = qCeil(2 * xR * TR), h = qCeil((WZ - z0) * TR);
        QImage img(w, h, QImage::Format_RGB32);
        const QColor base = c.top;
        if (!c.planks) {
            // cimento queimado: manchas largas da desempenadeira, quase sem grão
            for (int r = 0; r < h; ++r) {
                auto* ln = reinterpret_cast<QRgb*>(img.scanLine(r));
                const double z = z0 + r / TR;
                for (int col = 0; col < w; ++col) {
                    const double x = -xR + col / TR;
                    double k = 0.88 + 0.2 * fbm(x / 420, z / 300, 4, 3) + 0.06 * (fbm(x / 60, z / 60, 3, 4) - 0.5) + 0.018 * (vn(x / 2.5, z / 2.5, 9) - 0.5);
                    if (vn(x / 3, z / 3, 21) > 0.95) k *= 0.9;
                    ln[col] = rgbK(base, k, k, k);
                }
            }
            return img;
        }
        const QVector<Board> B = mkBoards(z0 - 10, WZ + 10, 120, 85, 7);
        int bi = 0;
        for (int r = 0; r < h; ++r) {
            auto* ln = reinterpret_cast<QRgb*>(img.scanLine(r));
            const double z = z0 + r / TR;
            while (bi + 1 < B.size() && z >= B[bi].b) ++bi;
            const Board& b = B[bi];
            const double e = qMin(z - b.a, b.b - z), seam = e < 1.4 ? 0.45 + 0.55 * std::pow(qMax(0.0, e) / 1.4, 1.5) : 1;
            for (int col = 0; col < w; ++col) {
                const double x = -xR + col / TR;
                const auto [k, late] = woodK(x, z, b);
                ln[col] = rgbK(base, k * (1.18 - 0.6 * late) * seam, k * (1.18 - 0.66 * late) * seam, k * (1.18 - 0.7 * late) * seam);
            }
        }
        return img;
    });
}

const Mip& wallTex(const QString& kind, double xR, double yR)
{
    const QString key = QStringLiteral("w|%1|%2|%3").arg(kind).arg(xR).arg(yR);
    return cachedTex(key, [&]() {
        const int w = qCeil(2 * xR * TR), h = qCeil(yR * TR);
        QImage img(w, h, QImage::Format_RGB32);
        const QColor base = wallBase(kind);
        const double PW = 92;
        const bool panel = kind == QLatin1String("panel"), brick = kind == QLatin1String("brick");
        const QVector<Board> B = panel ? mkBoards(-xR - PW, xR + PW, PW, 0, 11) : QVector<Board>();
        // a linha 0 da textura é o pé da parede (y=0)
        for (int r = 0; r < h; ++r) {
            auto* ln = reinterpret_cast<QRgb*>(img.scanLine(r));
            const double y = r / TR;
            for (int col = 0; col < w; ++col) {
                const double x = -xR + col / TR;
                if (panel) {
                    const int i = qBound(0, int(std::floor((x + xR + PW) / PW)), int(B.size()) - 1);
                    const Board& b = B[i];
                    const double u = x - b.a;
                    const auto [k, late] = woodK(y, x, b);
                    const double g = u < 2.2 ? 0.36 : u < 4.6 ? 1.2 : u > PW - 3.5 ? 0.7 : 1;
                    ln[col] = rgbK(base, k * (1.1 - 0.4 * late) * g, k * (1.1 - 0.46 * late) * g, k * (1.1 - 0.48 * late) * g);
                } else if (brick) {
                    const double CH = 75;
                    const int n = int(std::floor(y / CH));
                    const double yy = y - n * CH, xx = x + (n & 1) * 112.5 + 4000;
                    const int m = int(std::floor(xx / 225));
                    const double u = xx - m * 225;
                    if (yy < 10 || u < 10) {
                        // junta funda: o tijolo de cima e o da esquerda fazem sombra nela
                        const double sh = yy < 10 ? (yy > 6 ? 0.5 : 0.86) : (u < 3.2 ? 0.6 : 0.88), k = (0.8 + 0.12 * vn(x / 3, y / 3, 4)) * sh;
                        ln[col] = qRgb(qBound(0, int(166 * k), 255), qBound(0, int(156 * k), 255), qBound(0, int(142 * k), 255));
                        continue;
                    }
                    const double tone = 0.78 + ih(n, m, 3) * 0.34, hue = ih(n, m, 5) - 0.5;
                    double k = tone * (0.9 + 0.16 * fbm(x / 40, y / 25, 3, n * 7 + m)) * (0.94 + 0.12 * vn(x / 1.8, y / 1.8, 8));
                    if (yy > CH - 2.5) k *= 1.14;
                    else if (yy < 13) k *= 0.84;
                    if (u > 222) k *= 0.86;
                    else if (u < 12.5) k *= 1.08;
                    ln[col] = rgbK(base, k * (1 + 0.16 * hue), k, k * (1 - 0.16 * hue));
                } else {
                    const double k = 0.86 + 0.18 * fbm(x / 110, y / 110, 4, 1) + 0.07 * (fbm(x / 12, y / 12, 2, 2) - 0.5) + 0.05 * (vn(x / 1.3, y / 1.3, 5) - 0.5);
                    ln[col] = rgbK(base, k, k, k);
                }
            }
        }
        return img;
    });
}

// Plano inverso: que profundidade (mesa) ou altura (parede) cai numa linha da tela.
template <typename F>
double solveDec(F fn, double target, double lo, double hi)
{
    for (int i = 0; i < 42; ++i) {
        const double m = (lo + hi) / 2;
        if (fn(m) > target) lo = m;
        else hi = m;
    }
    return (lo + hi) / 2;
}
double zOnDesk(const Rig& R, double sy) { return solveDec([&](double z) { return R.pr(0, 0, z).y(); }, sy, -900, WZ); }
double yOnWall(const Rig& R, double sy) { return solveDec([&](double y) { return R.pr(0, y, WZ).y(); }, sy, -60, 900); }

// Uma linha da tela = uma faixa do plano numa profundidade só: cada linha
// recebe a fatia certa da textura na escala certa (perspectiva exata).
// map(topo, base da linha) -> { linha A, linha B da textura, x0, largura }.
void drawRows(QPainter& p, double dpr, double y0, double y1, const Mip& mip,
              const std::function<std::array<double, 4>(double, double)>& map)
{
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::Antialiasing, false);
    const int a = qMax(0, int(std::floor(y0 * dpr))), b = int(std::ceil(y1 * dpr));
    for (int i = a; i < b; ++i) {
        const auto m = map(i / dpr, (i + 1) / dpr);
        const double span = std::abs(m[1] - m[0]);
        int lv = 0;
        while (lv + 1 < mip.size() && span / double(1 << lv) > 2.0) ++lv;
        const QImage& img = mip[lv];
        const double sc = double(img.height()) / mip[0].height();
        double r0 = qMin(m[0], m[1]) * sc, r1 = qMax(m[0], m[1]) * sc;
        r0 = qBound(0.0, r0, double(img.height() - 1));
        r1 = qBound(r0, r1, double(img.height()));
        if (r1 - r0 < 1) {
            const double c = std::floor((r0 + r1) / 2);
            r0 = qBound(0.0, c, double(img.height() - 1));
            r1 = r0 + 1;
        }
        p.drawImage(QRectF(m[2], i / dpr, m[3], 1.05 / dpr), img, QRectF(0, r0, img.width(), r1 - r0));
    }
    p.restore();
}

QPolygonF quad(const Rig& R, std::array<V3, 4> v)
{
    QPolygonF q;
    for (const V3& a : v) q << R.pr(a.x, a.y, a.z);
    return q;
}

// cor de uma face plana pela luz da luminária, mais fraca à direita da tela
QColor faceC(const Rig& R, const QColor& c, V3 n, double sx, double m = 1, double s = 0.05)
{
    const double fall = 1 - 0.32 * qBound(0.0, sx / R.winW, 1.0);
    return shade(c, n, { 0.36, s, 16, m * fall });
}

struct Sky {
    QColor top, bot, refl;
};
Sky skyFor(const QString& kind)
{
    if (kind == QLatin1String("day")) return { QColor(0x6f, 0xa6, 0xd6), QColor(0xd2, 0xe4, 0xee), QColor(176, 204, 226) };
    if (kind == QLatin1String("rain")) return { QColor(0x19, 0x21, 0x2b), QColor(0x36, 0x41, 0x4f), QColor(96, 110, 130) };
    return { QColor(0x08, 0x10, 0x26), QColor(0x1a, 0x27, 0x47), QColor(70, 92, 140) };
}

struct Lcg {
    qint64 s;
    double operator()()
    {
        s = (s * 16807) % 2147483647;
        return double(s) / 2147483647.0;
    }
};

void dropAt(QPainter& x, double dx, double dy, double rr)
{
    x.setPen(Qt::NoPen);
    x.setBrush(QColor(0, 0, 0, 56));
    x.drawEllipse(QPointF(dx, dy + rr * 0.28), rr, rr * 1.05);
    x.setBrush(QColor(190, 205, 225, 77));
    x.drawEllipse(QPointF(dx, dy), rr * 0.92, rr);
    x.setBrush(QColor(255, 255, 255, 97));
    const double hr = qMax(0.35, rr * 0.22);
    x.drawEllipse(QPointF(dx - rr * 0.32, dy - rr * 0.38), hr, hr);
}

const QImage& noiseTile()
{
    static QImage img;
    if (!img.isNull()) return img;
    img = QImage(160, 160, QImage::Format_ARGB32_Premultiplied);
    QRandomGenerator g(7);
    for (int y = 0; y < img.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const int a = int(g.bounded(77));
            line[x] = qRgba(0, 0, 0, a);
        }
    }
    return img;
}

void paintMug(QPainter& p, const Rig& R, double mx, double mz)
{
    const double r = 38, h = 92;
    const QColor CER(226, 218, 204);
    // sombra
    {
        QPainterPath sp;
        sp.addPolygon(poly(ring(R, mx + 16, 0, mz + 20, r + 6, 0, 2 * M_PI, 24)));
        const QRectF bb = sp.boundingRect().adjusted(-30, -30, 30, 30);
        const double dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
        const QImage img = blurred(bb.size().toSize(), dpr, [&](QPainter& x) {
            x.translate(-bb.topLeft());
            x.setPen(Qt::NoPen);
            x.setBrush(QColor(0, 0, 0, 140));
            x.drawPath(sp);
        }, 4 * R.K);
        p.drawImage(bb.topLeft(), img);
    }
    const double hw0 = R.ppx(mx - r, h - 40, mz);
    // alça em C, do lado da luz
    QVector<QPointF> hp;
    for (int i = 0; i <= 16; ++i) {
        const double t = M_PI * i / 16;
        hp.append(R.pr(mx - r + 3 - 23 * std::sin(t) * (1 + 0.12 * std::sin(t * 2)), h - 18 - 25 * (1 - std::cos(t)), mz - 2 * std::sin(t)));
    }
    // A asa na mesma luz do corpo: a luz vem da frente, pela esquerda, e a
    // sombra cai pra trás, à direita (06/12, o Pe riscou a seta). Então o lado
    // de fora da asa (virado pra esquerda) acende e o de dentro (virado pra
    // caneca) fica na sombra. Antes ela era chapada e com contorno escuro em
    // volta toda, como desenho animado.
    auto shifted = [&](double dx) {
        QVector<QPointF> v = hp;
        for (QPointF& q : v) q.rx() += dx * hw0;
        return v;
    };
    strokePath(p, line(shifted(1.3)), pen(mul(CER, 0.5), 8.5 * hw0, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, line(hp), pen(mul(CER, 0.74), 8 * hw0, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, line(shifted(-1.4)), pen(mul(CER, 0.9), 4.4 * hw0, Qt::RoundCap, Qt::RoundJoin));
    strokePath(p, line(shifted(-2.2)), pen(mul(CER, 1.02), 1.5 * hw0, Qt::RoundCap, Qt::RoundJoin));
    QVector<QPointF> side = ring(R, mx, h, mz, r, M_PI, 2 * M_PI, 20);
    QVector<QPointF> lo = ring(R, mx, 0, mz, r, M_PI, 2 * M_PI, 20);
    std::reverse(lo.begin(), lo.end());
    const QPointF L0 = R.pr(mx - r, 0, mz), R0 = R.pr(mx + r, 0, mz);
    QLinearGradient g(L0.x(), 0, R0.x(), 0);
    g.setColorAt(0, mul(CER, 0.78));
    g.setColorAt(0.22, mul(CER, 1.08));
    g.setColorAt(0.5, mul(CER, 0.86));
    g.setColorAt(1, mul(CER, 0.42));
    fillPoly(p, side + lo, g);
    {
        // a beirada: acesa à esquerda, apagando pra direita, como o corpo
        QLinearGradient rim(L0.x(), 0, R0.x(), 0);
        rim.setColorAt(0, mul(CER, 0.92));
        rim.setColorAt(0.3, mul(CER, 1.04));
        rim.setColorAt(1, mul(CER, 0.66));
        fillPoly(p, ring(R, mx, h, mz, r, 0, 2 * M_PI, 32), rim);
    }
    fillPoly(p, ring(R, mx, h, mz, r - 3.5, 0, 2 * M_PI, 32), mul(CER, 0.62));
    // O café fica abaixo da borda: recortado pela abertura da caneca, a
    // beirada da frente esconde um pedaço dele e a parede de dentro aparece
    // atrás (sem o recorte, a frente do café descia por cima da beirada e ele
    // parecia um disco apoiado na caneca, 06/12).
    {
        QPainterPath mouth;
        mouth.addPolygon(poly(ring(R, mx, h, mz, r - 3.5, 0, 2 * M_PI, 48)));
        mouth.closeSubpath();
        p.save();
        p.setClipPath(mouth, Qt::IntersectClip);
        // parede de dentro: a da esquerda fica na sombra da própria borda e a
        // da direita, virada pra luz, acende
        QLinearGradient wall(L0.x(), 0, R0.x(), 0);
        wall.setColorAt(0, mul(CER, 0.36));
        wall.setColorAt(0.55, mul(CER, 0.55));
        wall.setColorAt(1, mul(CER, 0.8));
        fillPoly(p, ring(R, mx, h + 1, mz, r - 3.5, 0, 2 * M_PI, 40), wall);
        fillPoly(p, ring(R, mx, h - 11, mz, r - 3.8, 0, 2 * M_PI, 40),
                 rGrad(0.42, 0.4, 0.7, { { 0, QColor(0x6b, 0x40, 0x26) }, { 0.6, QColor(0x3a, 0x1f, 0x10) }, { 1, QColor(0x1c, 0x0e, 0x06) } }));
        p.restore();
    }
    // (06/12: saíram o reflexo marrom no café e o brilho branco da borda,
    // que caíam no meio do café como dois riscos soltos; o Pe achou o bug.
    // O brilho do café fica só no degradê de cima.)
}

struct DeskCache {
    QString key;
    QImage room;        // parede, janela (vidro transparente), mesa e café
    QImage sky;         // lá fora, sem o que se mexe
    double gb = 0, gr = 0;
    bool win = false;
};

// Lá fora: o prédio da frente e a cidade (você olha pra baixo, então vê os
// andares e os telhados), a lua na noite limpa, morros no dia.
void buildSky(DeskCache& dc, const Rig& R, const QString& kind, double dpr)
{
    dc.sky = QImage();
    if (!dc.win) return;
    const double W = R.winW, gb = std::ceil(dc.gb) + 2, vis = qMax(40.0, dc.gr - 44), hz = dc.gr;
    const Sky sk = skyFor(kind);
    dc.sky = QImage(QSize(qCeil(W * dpr), qCeil(gb * dpr)), QImage::Format_ARGB32_Premultiplied);
    dc.sky.setDevicePixelRatio(dpr);
    QPainter x(&dc.sky);
    x.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient g(0, 0, 0, gb);
    g.setColorAt(0, sk.top);
    g.setColorAt(1, sk.bot);
    x.fillRect(QRectF(0, 0, W, gb), g);
    Lcg rnd{ 11 };
    x.setPen(Qt::NoPen);
    if (kind == QLatin1String("day")) {
        auto ridge = [&](const QColor& c, double h0, double amp, double scale, int seed, double step) {
            QPainterPath path(QPointF(0, gb));
            for (double i = 0; i <= W + step; i += step) path.lineTo(i, hz - vis * h0 + vis * amp * fbm(i / scale, seed * 0.5, 3, seed));
            path.lineTo(W, gb);
            path.closeSubpath();
            x.setBrush(c);
            x.drawPath(path);
        };
        ridge(QColor(0x9f, 0xb8, 0xc6), 0.62, 0.18, 260, 5, 8);
        ridge(QColor(0x86, 0xa3, 0xa8), 0.44, 0.16, 150, 8, 6);
        const QColor tc[3] = { QColor(0x6f, 0x8f, 0x72), QColor(0x5a, 0x7a, 0x5c), QColor(0x46, 0x65, 0x4a) };
        for (int k = 0; k < 3; ++k) {
            x.setBrush(tc[k]);
            const double base = hz - vis * (0.28 - k * 0.1);
            for (double i = -20; i < W + 20; i += 10 + rnd() * 14) {
                const double rr = (10 + rnd() * 16) * (1 + k * 0.35);
                x.drawEllipse(QPointF(i, base + rnd() * 8), rr, rr);
            }
            x.fillRect(QRectF(0, base + 8, W, gb), tc[k]);
        }
        QLinearGradient hz2(0, 0, 0, gb);
        hz2.setColorAt(0, QColor(255, 255, 255, 0));
        hz2.setColorAt(1, QColor(230, 240, 245, 46));
        x.fillRect(QRectF(0, 0, W, gb), hz2);
        return;
    }
    if (kind == QLatin1String("night")) {
        for (int i = 0; i < 160; ++i) {
            const double sx = rnd() * W, sy = rnd() * (hz - vis * 0.45), rr = 0.4 + rnd() * 0.9;
            x.setBrush(QColor(255, 250, 235, int(255 * (0.3 + rnd() * 0.6))));
            x.drawEllipse(QPointF(sx, sy), rr, rr);
        }
        const QPointF moon(W * 0.85, qMax(64.0, hz - vis * 0.78));
        QRadialGradient halo(moon, 64);
        halo.setColorAt(0, QColor(255, 246, 222, 71));
        halo.setColorAt(1, QColor(255, 246, 222, 0));
        x.fillRect(QRectF(moon.x() - 64, moon.y() - 64, 128, 128), halo);
        x.setBrush(QColor(0xf3, 0xec, 0xd8));
        x.drawEllipse(moon, 13, 13);
        x.setBrush(QColor(205, 196, 172, 140));
        x.drawEllipse(moon + QPointF(4, -3), 3.4, 3.4);
        x.drawEllipse(moon + QPointF(-5, 4), 2.4, 2.4);
    }
    {
        // brilho da cidade acima dos telhados
        QLinearGradient cg(0, hz - vis * 0.7, 0, hz);
        cg.setColorAt(0, QColor(255, 150, 80, 0));
        cg.setColorAt(1, kind == QLatin1String("rain") ? QColor(255, 170, 110, 41) : QColor(255, 150, 80, 31));
        x.fillRect(QRectF(0, 0, W, gb), cg);
    }
    // duas fileiras de prédios: a de trás mais clara (névoa), a da frente
    // escura com janelas acesas; na chuva, tudo desfocado
    auto city = [&](QPainter& c) {
        c.setPen(Qt::NoPen);
        struct Row { double hgt; QColor c1, c2; double lit; };
        const Row rows[2] = { { 0.62, QColor(0x18, 0x22, 0x3a), QColor(0x2a, 0x31, 0x48), 0.06 },
                              { 0.4, QColor(0x0b, 0x0f, 0x1b), QColor(0x11, 0x16, 0x2a), 0.2 } };
        for (int layer = 0; layer < 2; ++layer) {
            const Row& rw = rows[layer];
            double px = -30;
            while (px < W + 30) {
                const double bw = 40 + rnd() * (layer ? 120 : 80), bh = vis * (rw.hgt * (0.55 + rnd() * 0.6)), bt = hz - bh;
                const QColor bc = rnd() < 0.5 ? rw.c1 : rw.c2;
                c.fillRect(QRectF(px, bt, bw, gb - bt), bc);
                if (rnd() < 0.3) c.fillRect(QRectF(px + bw * 0.2, bt - 6 - rnd() * 8, bw * 0.18, 14), bc);
                const double cw = layer ? 7 : 5, chh = layer ? 9 : 7;
                for (double wy = bt + 5; wy < gb; wy += chh + 4)
                    for (double wx = px + 4; wx < px + bw - cw - 2; wx += cw + 4) {
                        if (rnd() < rw.lit) {
                            const bool warm = rnd() < 0.8;
                            const QColor wc = warm ? QColor(255, int(190 + rnd() * 40), int(110 + rnd() * 40), int(255 * (0.45 + rnd() * 0.45)))
                                                   : QColor(170, 200, 255, int(255 * (0.3 + rnd() * 0.3)));
                            c.fillRect(QRectF(wx, wy, cw, chh), wc);
                        }
                    }
                px += bw + (layer ? rnd() * 6 : rnd() * 14);
            }
        }
    };
    if (kind == QLatin1String("rain")) {
        x.drawImage(QPointF(0, 0), blurred(QSize(qCeil(W), qCeil(gb)), dpr, city, 2.6));
        for (int i = 0; i < 46; ++i) {
            const double bx = rnd() * W, by = hz - rnd() * vis * 0.35, rr = 5 + rnd() * 12;
            const QColor cc = rnd() < 0.7 ? QColor(255, 190, 120) : QColor(150, 190, 255);
            QColor c0 = cc, c1 = cc, c2 = cc;
            c0.setAlphaF(0.5);
            c1.setAlphaF(0.18);
            c2.setAlphaF(0);
            QRadialGradient b(QPointF(bx, by), rr);
            b.setColorAt(0, c0);
            b.setColorAt(0.6, c1);
            b.setColorAt(1, c2);
            x.fillRect(QRectF(bx - rr, by - rr, rr * 2, rr * 2), b);
        }
        x.fillRect(QRectF(0, 0, W, gb), QColor(70, 80, 96, 71));
        // gotas paradas no vidro
        const int n = int(std::lround(W * vis / 900));
        for (int i = 0; i < n; ++i) {
            const double dx = rnd() * W, dy = rnd() * gb, rr = 0.7 + std::pow(rnd(), 2) * 2.8;
            dropAt(x, dx, dy, rr);
        }
    } else {
        city(x);
    }
}

void buildDeskCache(DeskCache& dc, const Rig& R, const Look& l, double dpr, bool)
{
    const DeskCfg c = deskCfg(l.desk);
    const double W = R.winW, H = R.winH;
    const double bk = R.pr(0, 0, WZ).y();
    const double yTop = yOnWall(R, -30) + 30;
    const double fWall = R.ppx(0, 0, WZ);
    // as texturas cobrem a tela com folga, em degraus (não refaz a cada pixel de redimensionamento)
    const double xR = std::ceil((qMax(R.cx, W - R.cx) / fWall + 120) / 150) * 150;
    const bool win = l.window != QLatin1String("none") && !l.window.isEmpty();
    const double XO = qBound(240.0, (W - R.cx) / R.ppx(0, SILL, WZ) * 0.8, 1200.0);
    const double zS = WZ + SASH, BX = XO + CAS + 22;
    const QColor PAINT = l.frame == QLatin1String("paint") ? QColor(196, 184, 162) : QColor(96, 64, 42);
    const QColor base = wallBase(l.wall);
    dc.win = win;
    dc.gb = R.pr(0, SILL, WZ).y();
    dc.gr = R.pr(0, SILL + RAIL, zS).y();

    dc.room = QImage(QSize(qMax(1, qCeil(W * dpr)), qMax(1, qCeil(H * dpr))), QImage::Format_ARGB32_Premultiplied);
    dc.room.setDevicePixelRatio(dpr);
    dc.room.fill(Qt::transparent);
    QPainter p(&dc.room);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 1. parede
    {
        const Mip& wt = wallTex(l.wall, xR, std::ceil((yTop + 60) / 100) * 100);
        drawRows(p, dpr, 0, bk + 1, wt, [&](double sa, double sb) -> std::array<double, 4> {
            const double ya = yOnWall(R, sa), yb = yOnWall(R, sb), f = R.ppx(0, (ya + yb) / 2, WZ);
            return { ya * TR, yb * TR, R.cx - xR * f, 2 * xR * f };
        });
        p.save();
        p.setCompositionMode(QPainter::CompositionMode_Multiply);
        QRadialGradient g(W * 0.14, -H * 0.3, qMax(W, H) * 1.05);
        g.setColorAt(0, QColor(255, 228, 190));
        g.setColorAt(0.42, QColor(190, 164, 136));
        g.setColorAt(1, QColor(78, 70, 66));
        p.fillRect(QRectF(0, 0, W, bk + 2), g);
        p.restore();
        QLinearGradient ao(0, bk - 30, 0, bk);
        ao.setColorAt(0, QColor(0, 0, 0, 0));
        ao.setColorAt(1, QColor(0, 0, 0, 128));
        p.fillRect(QRectF(0, bk - 30, W, 30), ao);
    }
    // 2. a mesa
    {
        const double z0 = std::floor((zOnDesk(R, H + 4) - 40) / 150) * 150;
        const Mip& dt = deskTex(c, xR, z0);
        drawRows(p, dpr, bk, H, dt, [&](double sa, double sb) -> std::array<double, 4> {
            const double za = zOnDesk(R, sa), zb = zOnDesk(R, sb), f = R.ppx(0, 0, (za + zb) / 2);
            return { (za - z0) * TR, (zb - z0) * TR, R.cx - xR * f, 2 * xR * f };
        });
    }
    if (c.mat.isValid()) {
        const double mx = 340, z0 = -330, z1 = 250;
        const QVector<QPointF> q = { R.pr(-mx, 0.6, z1), R.pr(mx, 0.6, z1), R.pr(mx, 0.6, z0), R.pr(-mx, 0.6, z0) };
        {
            QPainterPath sp;
            sp.addPolygon(poly({ R.pr(-mx + 6, 0, z1 - 2), R.pr(mx + 10, 0, z1 - 2), R.pr(mx + 10, 0, z0 - 6), R.pr(-mx + 6, 0, z0 - 6) }));
            const QImage img = blurred(QSize(qCeil(W), qCeil(H)), dpr, [&](QPainter& x) {
                x.setPen(Qt::NoPen);
                x.setBrush(QColor(0, 0, 0, 115));
                x.drawPath(sp);
            }, 4 * R.K);
            p.drawImage(QPointF(0, 0), img);
        }
        fillPoly(p, q, c.mat);
        p.save();
        p.setOpacity(0.7);
        fillPoly(p, q, QBrush(noiseTile()));
        p.restore();
        QColor e = mul(c.mat, 1.5);
        e.setAlphaF(0.5);
        strokePath(p, line({ R.pr(-mx, 0.6, z1), R.pr(mx, 0.6, z1) }), pen(e, 1 * R.K));
        if (c.stitch) {
            const double i = 9;
            QPen sp = pen(rgba("#d9b27a", 0.55), 0.5 * R.K);
            sp.setDashPattern({ 2.2 / 0.5, 1.6 / 0.5 });
            p.setPen(sp);
            p.setBrush(Qt::NoBrush);
            p.drawPolygon(poly({ R.pr(-mx + i, 0.7, z1 - i), R.pr(mx - i, 0.7, z1 - i), R.pr(mx - i, 0.7, z0 + i), R.pr(-mx + i, 0.7, z0 + i) }));
        }
    }
    {
        p.save();
        p.setCompositionMode(QPainter::CompositionMode_Multiply);
        QRadialGradient g(W * 0.2, bk + (H - bk) * 0.62, qMax(W, H) * 0.9);
        g.setColorAt(0, QColor(255, 240, 218));
        g.setColorAt(0.5, QColor(208, 188, 166));
        g.setColorAt(1, QColor(112, 102, 96));
        p.fillRect(QRectF(0, bk, W, H - bk), g);
        QLinearGradient back(0, bk, 0, bk + (H - bk) * 0.32);
        back.setColorAt(0, QColor(140, 132, 128));
        back.setColorAt(1, QColor(255, 255, 255));
        p.fillRect(QRectF(0, bk, W, (H - bk) * 0.32), back);
        p.restore();
        // brilho quente da luminária no verniz
        p.save();
        p.setCompositionMode(QPainter::CompositionMode_Screen);
        QRadialGradient glow(W * 0.17, bk + (H - bk) * 0.5, W * 0.38);
        glow.setColorAt(0, QColor(255, 170, 90, 31));
        glow.setColorAt(1, QColor(255, 170, 90, 0));
        p.fillRect(QRectF(0, bk, W, H - bk), glow);
        // a janela refletida no verniz, no fundo da mesa
        if (win && !c.mat.isValid()) {
            const double xl = R.pr(-XO, 0, WZ).x(), xr = R.pr(XO, 0, WZ).x(), hh = (H - bk) * 0.2;
            QImage o(QSize(qCeil(W * dpr), qMax(1, qCeil(hh * dpr))), QImage::Format_ARGB32_Premultiplied);
            o.setDevicePixelRatio(dpr);
            o.fill(Qt::transparent);
            {
                QPainter x(&o);
                QColor r0 = skyFor(l.window).refl, r1 = r0;
                r0.setAlphaF(c.planks ? 0.26 : 0.16);
                r1.setAlphaF(0);
                QLinearGradient v(0, 0, 0, hh);
                v.setColorAt(0, r0);
                v.setColorAt(1, r1);
                x.fillRect(QRectF(0, 0, W, hh), v);
                x.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                QLinearGradient hg(xl, 0, xr, 0);
                hg.setColorAt(0, QColor(0, 0, 0, 0));
                hg.setColorAt(0.06, QColor(0, 0, 0, 255));
                hg.setColorAt(0.94, QColor(0, 0, 0, 255));
                hg.setColorAt(1, QColor(0, 0, 0, 0));
                x.fillRect(QRectF(0, 0, W, hh), hg);
            }
            p.drawImage(QPointF(0, bk), o);
        }
        p.restore();
        QLinearGradient cs(0, bk, 0, bk + 9);
        cs.setColorAt(0, QColor(0, 0, 0, 140));
        cs.setColorAt(1, QColor(0, 0, 0, 0));
        p.fillRect(QRectF(0, bk, W, 9), cs);
        strokePath(p, line({ QPointF(0, bk + 0.5), QPointF(W, bk + 0.5) }), pen(c.planks ? QColor(255, 226, 190, 41) : QColor(255, 255, 255, 26), 1));
    }
    // 3. a janela
    if (win) {
        {
            // sombra do peitoril na parede, logo abaixo dele
            const double nb = R.pr(0, SILL - ST, WZ).y(), xl = R.pr(-BX, SILL - ST, WZ).x(), xr = R.pr(BX, SILL - ST, WZ).x();
            QLinearGradient g(0, nb, 0, nb + 22);
            g.setColorAt(0, QColor(0, 0, 0, 140));
            g.setColorAt(1, QColor(0, 0, 0, 0));
            p.fillRect(QRectF(xl + 4, nb, xr - xl - 8, qMax(0.0, qMin(22.0, bk - nb))), g);
        }
        // o vão
        p.save();
        p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        fillPoly(p, quad(R, { V3{ -XO, SILL, WZ }, V3{ XO, SILL, WZ }, V3{ XO, yTop, WZ }, V3{ -XO, yTop, WZ } }), QColor(0, 0, 0));
        p.restore();
        {
            // o quarto refletido de leve no vidro: quente do lado da luminária
            QLinearGradient g(0, 0, W, 0);
            g.setColorAt(0, QColor(255, 196, 130, 26));
            g.setColorAt(0.45, QColor(255, 196, 130, 0));
            g.setColorAt(1, QColor(255, 220, 190, 9));
            fillPoly(p, quad(R, { V3{ -XO, SILL, zS }, V3{ XO, SILL, zS }, V3{ XO, yTop, zS }, V3{ -XO, yTop, zS } }), g);
        }
        // caixilho: travessa de baixo, baguetes, montantes
        const double yR = SILL + RAIL, xm = STILE * 0.7, xg = (xm + XO - STILE) / 2, yH = yR + 290;
        fillPoly(p, quad(R, { V3{ -XO, yR, zS }, V3{ XO, yR, zS }, V3{ XO, yR, zS + 14 }, V3{ -XO, yR, zS + 14 } }), faceC(R, PAINT, { 0, 1, 0 }, W * 0.3, 0.9));
        for (int sd : { -1, 1 }) {
            const double x = sd * xg, sx = R.pr(x, yR, zS).x();
            const double xs = x - sd * MUL / 2;
            fillPoly(p, quad(R, { V3{ xs, yR, zS }, V3{ xs, yTop, zS }, V3{ xs, yTop, zS + 12 }, V3{ xs, yR, zS + 12 } }), faceC(R, PAINT, { double(-sd), 0, 0 }, sx, 0.85));
            fillPoly(p, quad(R, { V3{ x - MUL / 2, yR, zS }, V3{ x + MUL / 2, yR, zS }, V3{ x + MUL / 2, yTop, zS }, V3{ x - MUL / 2, yTop, zS } }), faceC(R, PAINT, { 0, 0, -1 }, sx, 0.9));
            const double xi = sd * (XO - STILE);
            fillPoly(p, quad(R, { V3{ xi, yR, zS }, V3{ xi, yTop, zS }, V3{ xi, yTop, zS + 14 }, V3{ xi, yR, zS + 14 } }), faceC(R, PAINT, { double(-sd), 0, 0 }, sx, 0.85));
            fillPoly(p, quad(R, { V3{ sd * XO, SILL, zS }, V3{ xi, SILL, zS }, V3{ xi, yTop, zS }, V3{ sd * XO, yTop, zS } }), faceC(R, PAINT, { 0, 0, -1 }, sx, sd < 0 ? 0.78 : 0.92));
        }
        fillPoly(p, quad(R, { V3{ -xm, yR, zS }, V3{ xm, yR, zS }, V3{ xm, yTop, zS }, V3{ -xm, yTop, zS } }), faceC(R, PAINT, { 0, 0, -1 }, W / 2, 0.9));
        if (yH < yTop) {
            fillPoly(p, quad(R, { V3{ -XO, yH + MUL, zS }, V3{ XO, yH + MUL, zS }, V3{ XO, yH + MUL, zS + 12 }, V3{ -XO, yH + MUL, zS + 12 } }), faceC(R, PAINT, { 0, 1, 0 }, W * 0.3, 0.9));
            fillPoly(p, quad(R, { V3{ -XO, yH, zS }, V3{ XO, yH, zS }, V3{ XO, yH + MUL, zS }, V3{ -XO, yH + MUL, zS } }), faceC(R, PAINT, { 0, 0, -1 }, W * 0.3, 0.9));
        }
        {
            const QPolygonF q = quad(R, { V3{ -XO, SILL, zS }, V3{ XO, SILL, zS }, V3{ XO, yR, zS }, V3{ -XO, yR, zS } });
            QLinearGradient g(q[0].x(), 0, q[1].x(), 0);
            g.setColorAt(0, faceC(R, PAINT, { 0, 0, -1 }, 0, 0.82));
            g.setColorAt(1, faceC(R, PAINT, { 0, 0, -1 }, W, 0.92));
            fillPoly(p, q, g);
        }
        {
            // o fundo do peitoril, dentro do vão
            const QPolygonF q = quad(R, { V3{ -XO, SILL, WZ }, V3{ XO, SILL, WZ }, V3{ XO, SILL, zS }, V3{ -XO, SILL, zS } });
            QLinearGradient g(0, q[2].y(), 0, q[0].y());
            g.setColorAt(0, faceC(R, PAINT, { 0, 1, 0 }, W * 0.3, 0.7));
            g.setColorAt(1, faceC(R, PAINT, { 0, 1, 0 }, W * 0.3, 0.95));
            fillPoly(p, q, g);
        }
        // as laterais do vão (a espessura da parede): a da esquerda na sombra, a da direita acesa
        const QColor rev = l.wall == QLatin1String("panel") ? PAINT : base;
        for (int sd : { -1, 1 }) {
            const QPolygonF q = quad(R, { V3{ sd * XO, SILL, WZ }, V3{ sd * XO, SILL, zS }, V3{ sd * XO, yTop, zS }, V3{ sd * XO, yTop, WZ } });
            QLinearGradient g(q[0].x(), 0, q[1].x(), 0);
            g.setColorAt(0, faceC(R, rev, { double(-sd), 0, 0 }, q[0].x(), 1));
            g.setColorAt(1, faceC(R, rev, { double(-sd), 0, 0 }, q[0].x(), 0.62));
            fillPoly(p, q, g);
        }
        // guarnição em volta do vão: o retorno, a frente e um filete
        for (int sd : { -1, 1 }) {
            const double sx = R.pr(sd * XO, yTop, WZ).x();
            fillPoly(p, quad(R, { V3{ sd * XO, SILL, WZ - CASD }, V3{ sd * XO, SILL, WZ }, V3{ sd * XO, yTop, WZ }, V3{ sd * XO, yTop, WZ - CASD } }), faceC(R, PAINT, { double(-sd), 0, 0 }, sx));
            fillPoly(p, quad(R, { V3{ sd * XO, SILL, WZ - CASD }, V3{ sd * (XO + CAS), SILL, WZ - CASD }, V3{ sd * (XO + CAS), yTop, WZ - CASD }, V3{ sd * XO, yTop, WZ - CASD } }),
                     faceC(R, PAINT, { 0, 0, -1 }, sx));
            const double xq = sd * (XO + CAS * 0.42);
            strokePath(p, line({ R.pr(xq, SILL, WZ - CASD), R.pr(xq, yTop, WZ - CASD) }), pen(QColor(0, 0, 0, 41), 1.4));
            strokePath(p, line({ R.pr(xq + 2, SILL, WZ - CASD), R.pr(xq + 2, yTop, WZ - CASD) }), pen(QColor(255, 240, 220, 31), 1));
            if (sd > 0) {
                // a guarnição da direita joga sombra na parede (a luz vem da esquerda)
                const double e = R.pr(XO + CAS, yTop, WZ).x();
                QLinearGradient g(e, 0, e + 16, 0);
                g.setColorAt(0, QColor(0, 0, 0, 97));
                g.setColorAt(1, QColor(0, 0, 0, 0));
                p.fillRect(QRectF(e, 0, 16, R.pr(XO + CAS, SILL, WZ).y()), g);
            }
        }
        // peitoril: o tampo saindo da parede e a testeira
        {
            const QPolygonF top = quad(R, { V3{ -BX, SILL, WZ - NOSE }, V3{ BX, SILL, WZ - NOSE }, V3{ BX, SILL, WZ }, V3{ -BX, SILL, WZ } });
            QLinearGradient g(0, 0, W, 0);
            g.setColorAt(0, faceC(R, PAINT, { 0, 1, 0 }, 0, 1, 0.12));
            g.setColorAt(1, faceC(R, PAINT, { 0, 1, 0 }, W, 1, 0.12));
            fillPoly(p, top, g);
            const QPolygonF nose = quad(R, { V3{ -BX, SILL - ST, WZ - NOSE }, V3{ BX, SILL - ST, WZ - NOSE }, V3{ BX, SILL, WZ - NOSE }, V3{ -BX, SILL, WZ - NOSE } });
            QLinearGradient n(0, 0, W, 0);
            n.setColorAt(0, faceC(R, PAINT, { 0, 0, -1 }, 0, 0.95));
            n.setColorAt(1, faceC(R, PAINT, { 0, 0, -1 }, W, 0.95));
            fillPoly(p, nose, n);
            strokePath(p, line({ R.pr(-BX, SILL - 0.5, WZ - NOSE), R.pr(BX, SILL - 0.5, WZ - NOSE) }), pen(QColor(255, 244, 226, 115), 1.2));
            strokePath(p, line({ R.pr(-BX, SILL - ST, WZ - NOSE), R.pr(BX, SILL - ST, WZ - NOSE) }), pen(QColor(0, 0, 0, 89), 1));
        }
    }
    paintMug(p, R, -262, 105);
    p.end();
    buildSky(dc, R, l.window, dpr);
}

DeskCache& cacheFor(bool preview)
{
    static DeskCache live, prev;
    return preview ? prev : live;
}

// O que se mexe lá fora: estrelas piscando, nuvens, chuva caindo e gotas que
// escorrem no vidro (param e descem de novo). Tudo calculado pelo tempo, sem
// guardar estado entre quadros.
void paintOutside(QPainter& x, const DeskCache& dc, const Rig& R, const QString& kind, double t)
{
    if (!dc.win || dc.sky.isNull()) return;
    const double W = R.winW, gb = dc.gb + 2;
    x.drawImage(QPointF(0, 0), dc.sky);
    x.save();
    x.setRenderHint(QPainter::Antialiasing, true);
    x.setPen(Qt::NoPen);
    if (kind == QLatin1String("night")) {
        Lcg r{ 3 };
        for (int i = 0; i < 26; ++i) {
            const double sx = r() * W, sy = r() * dc.gr * 0.5;
            const double a = qMax(0.0, std::sin(t * (0.7 + (i % 5) * 0.3) + i)) * 0.7;
            x.setBrush(QColor(255, 250, 235, int(255 * a)));
            x.drawEllipse(QPointF(sx, sy), 0.9, 0.9);
        }
    } else if (kind == QLatin1String("day")) {
        x.setBrush(QColor(255, 255, 255, 107));
        for (int i = 0; i < 6; ++i) {
            const double cx = std::fmod(i * 397 + t * (5 + i * 1.3), W + 300) - 150, cy = dc.gr * (0.12 + 0.09 * (i % 3));
            for (int k = 0; k < 5; ++k)
                x.drawEllipse(QPointF(cx + (k - 2) * 20, cy + std::sin(k * 1.7) * 4), 28 - std::abs(k - 2) * 6, 12 - std::abs(k - 2) * 2);
        }
    } else if (kind == QLatin1String("rain")) {
        Lcg r{ 5 };
        QPainterPath streaks;
        const int n = int(W / 14);
        for (int i = 0; i < n; ++i) {
            const double sx = r() * W, sp = 420 + r() * 260, len = 12 + r() * 14;
            const double sy = std::fmod(r() * 997 + t * sp, gb + 40) - 20;
            streaks.moveTo(sx, sy);
            streaks.lineTo(sx - 3, sy + len);
        }
        x.strokePath(streaks, pen(QColor(200, 215, 235, 31), 1));
        // gotas escorrendo: a velocidade vai a zero de tempos em tempos
        Lcg d{ 17 };
        const int nd = qMax(6, int(W / 70));
        const double travel = gb + 40;
        for (int i = 0; i < nd; ++i) {
            const double x0 = d() * W, rr = 1.6 + d() * 1.8, P = 2.5 + d() * 3, ph = d() * 20, v = 18 + d() * 22;
            auto prog = [&](double tt) {
                const double u = tt + ph;
                return (u - std::sin(2 * M_PI * u / P) * P / (2 * M_PI)) * v;
            };
            auto pos = [&](double tt) { return std::fmod(prog(tt), travel) - 20; };
            const double y = pos(t);
            const qint64 cyc = qint64(std::floor(prog(t) / travel));
            Lcg jx{ cyc * 7 + i + 1 };
            const double dx = x0 + (jx() - 0.5) * 60;
            QPainterPath trail;
            bool first = true;
            for (int k = 12; k >= 0; --k) {
                const double yy = pos(t - k * 0.06);
                if (yy > y) continue;
                const QPointF q(dx + std::sin(yy * 0.09) * 1.2, yy);
                if (first) {
                    trail.moveTo(q);
                    first = false;
                } else {
                    trail.lineTo(q);
                }
            }
            if (!first) x.strokePath(trail, pen(QColor(200, 214, 232, 41), rr * 0.7, Qt::RoundCap, Qt::RoundJoin));
            dropAt(x, dx + std::sin(y * 0.09) * 1.2, y, rr);
        }
    }
    x.restore();
}

void paintSteam(QPainter& p, const Rig& R, double mx, double mz, double t)
{
    const double h = 92, hw0 = R.ppx(mx - 38, h - 40, mz);
    const QPointF top = R.pr(mx, h, mz);
    static const double xs[3][2] = { { -8, 5 }, { 4, 5 }, { 13, 4 } };
    for (int i = 0; i < 3; ++i) {
        double ph = std::fmod(t + i * 1.4, 4.2) / 4.2;
        double op = ph < 0.25 ? ph / 0.25 * 0.22 : ph < 0.7 ? 0.22 - (ph - 0.25) / 0.45 * 0.12 : 0.1 * (1 - (ph - 0.7) / 0.3);
        p.save();
        p.translate(top.x() + 4 * ph * hw0, top.y() - 6 * hw0 + (6 - 32 * ph) * hw0);
        p.scale(hw0 * (0.9 + 0.25 * ph), hw0 * (0.8 + 0.45 * ph));
        const double x = xs[i][0];
        QPainterPath s;
        s.moveTo(x, 0);
        s.cubicTo(x - 6, -14, x + 6, -22, x, -36);
        s.cubicTo(x - 4, -46, x + 4, -54, x, -62);
        p.setPen(pen(QColor(255, 255, 255, int(255 * op)), xs[i][1], Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(s);
        p.restore();
    }
}

} // namespace

void paintDesk(QPainter& p, const Rig& R, const Look& l, double time, bool preview)
{
    if (!R.valid) return;
    const double dpr = qMax(1.0, qAbs(p.deviceTransform().m11()));
    DeskCache& dc = cacheFor(preview);
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9")
                            .arg(R.winW).arg(R.winH).arg(R.cx).arg(R.py).arg(R.K)
                            .arg(l.desk + QLatin1Char('|') + l.wall + QLatin1Char('|') + l.frame)
                            .arg(l.window).arg(dpr, 0, 'f', 2).arg(preview);
    if (dc.key != key) {
        buildDeskCache(dc, R, l, dpr, preview);
        dc.key = key;
    }
    paintOutside(p, dc, R, l.window, time);
    p.drawImage(QPointF(0, 0), dc.room);
    paintSteam(p, R, -262, 105, time);
}

} // namespace Typist
