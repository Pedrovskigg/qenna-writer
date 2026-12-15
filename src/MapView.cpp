#include "MapView.h"
#include <QContextMenuEvent>
#include <QKeyEvent>

#include "EarthRender.h"
#include "GeoData.h"
#include "MapPinsStore.h"
#include "Theme.h"

#include <QDateTime>
#include <QHash>
#include <QLineF>
#include <QLocale>
#include <QTimeZone>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPointer>
#include <QResizeEvent>
#include <QEasingCurve>
#include <QImage>
#include <QSettings>
#include <QTimer>
#include <QShowEvent>
#include <QVariantAnimation>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {
struct Continent { const char* name; double lon; double lat; };
const Continent kContinents[] = {
    { QT_TRANSLATE_NOOP("QObject", "América do Norte"), -100.0, 48.0 },
    { QT_TRANSLATE_NOOP("QObject", "América do Sul"),    -60.0, -12.0 },
    { QT_TRANSLATE_NOOP("QObject", "Europa"),             14.0,  52.0 },
    { QT_TRANSLATE_NOOP("QObject", "África"),             20.0,   2.0 },
    { QT_TRANSLATE_NOOP("QObject", "Ásia"),               90.0,  47.0 },
    { QT_TRANSLATE_NOOP("QObject", "Oceania"),           140.0, -25.0 },
    { QT_TRANSLATE_NOOP("QObject", "Antártida"),           0.0, -82.0 },
};

QString fmtNum(qint64 n)
{
    return QLocale(QLocale::Portuguese, QLocale::Brazil).toString(n);
}

// Interpola entre duas cores (t de 0 a 1) — pra derivar terra/fronteira do tema
// com contraste garantido.
QColor mix(const QColor& a, const QColor& b, double t)
{
    return QColor(int(a.red()   + (b.red()   - a.red())   * t),
                  int(a.green() + (b.green() - a.green()) * t),
                  int(a.blue()  + (b.blue()  - a.blue())  * t));
}

// Cor da terra por faixa climática (latitude). Mesma paleta do gradiente do mapa
// plano, pra que o globo combine com ele. No plano é um QLinearGradient vertical;
// no globo a latitude não é linear na tela, então colorimos por anel.
QColor climateColor(double lat)
{
    struct Stop { double lat; QColor c; };
    static const Stop stops[] = {
        {  90.0, QColor(0xc4, 0xcc, 0xd1) }, // polar (gelo)
        {  72.0, QColor(0xa6, 0xae, 0xa4) }, // tundra
        {  58.0, QColor(0x66, 0x7a, 0x5d) }, // boreal escuro
        {  44.0, QColor(0x84, 0x9b, 0x55) }, // temperado
        {  33.0, QColor(0xa3, 0x9a, 0x58) }, // estepe
        {  24.0, QColor(0xc2, 0xa6, 0x62) }, // árido / bege
        {  15.0, QColor(0x8d, 0x8c, 0x4a) }, // savana
        {   6.0, QColor(0x57, 0x88, 0x42) }, // tropical
        {   0.0, QColor(0x46, 0x78, 0x39) }, // equatorial escuro
        {  -6.0, QColor(0x57, 0x88, 0x42) },
        { -15.0, QColor(0x8d, 0x8c, 0x4a) },
        { -24.0, QColor(0xc2, 0xa6, 0x62) },
        { -33.0, QColor(0xa3, 0x9a, 0x58) },
        { -44.0, QColor(0x84, 0x9b, 0x55) },
        { -58.0, QColor(0x66, 0x7a, 0x5d) },
        { -72.0, QColor(0xa6, 0xae, 0xa4) },
        { -90.0, QColor(0xc4, 0xcc, 0xd1) },
    };
    const int n = int(std::size(stops));
    if (lat >= stops[0].lat)     return stops[0].c;
    if (lat <= stops[n - 1].lat) return stops[n - 1].c;
    for (int i = 0; i < n - 1; ++i) {
        if (lat <= stops[i].lat && lat >= stops[i + 1].lat) {
            const double t = (stops[i].lat - lat) / (stops[i].lat - stops[i + 1].lat);
            return mix(stops[i].c, stops[i + 1].c, t);
        }
    }
    return stops[0].c;
}

constexpr double kPi = 3.14159265358979323846;

// Distância em km entre dois pontos geográficos (Haversine).
double haversineKm(double lat1, double lon1, double lat2, double lon2)
{
    constexpr double R = 6371.0, D = kPi / 180.0;
    const double dLat = (lat2 - lat1) * D, dLon = (lon2 - lon1) * D;
    const double a = std::sin(dLat / 2) * std::sin(dLat / 2)
        + std::cos(lat1 * D) * std::cos(lat2 * D) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return R * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

// Offset UTC (segundos) de um ponto: usa o fuso da cidade mais próxima; se não
// houver cidade por perto (oceano), estima pela longitude.
int utcOffsetSec(double lon, double lat)
{
    const GeoData& geo = GeoData::instance();
    const GeoData::Place* best = nullptr;
    double bestD = 1e18;
    for (const GeoData::Place& p : geo.places()) {
        const double d = (p.lon - lon) * (p.lon - lon) + (p.lat - lat) * (p.lat - lat);
        if (d < bestD) { bestD = d; best = &p; }
    }
    if (best && bestD < 25.0 && !best->timezone.isEmpty()) {
        const QTimeZone tz(best->timezone.toUtf8());
        if (tz.isValid()) return tz.offsetFromUtc(QDateTime::currentDateTimeUtc());
    }
    return int(std::round(lon / 15.0)) * 3600;
}

QString continentName(const QString& code)
{
    if (code == QLatin1String("SA")) return QObject::tr("América do Sul");
    if (code == QLatin1String("NA")) return QObject::tr("América do Norte");
    if (code == QLatin1String("EU")) return QObject::tr("Europa");
    if (code == QLatin1String("AS")) return QObject::tr("Ásia");
    if (code == QLatin1String("AF")) return QObject::tr("África");
    if (code == QLatin1String("OC")) return QObject::tr("Oceania");
    if (code == QLatin1String("AN")) return QObject::tr("Antártida");
    return code;
}

QString languageNames(const QString& codes)
{
    static const QHash<QString, QString> names = {
        {"af",QObject::tr("Africâner")},{"sq",QObject::tr("Albanês")},{"am",QObject::tr("Amárico")},{"ar",QObject::tr("Árabe")},
        {"hy",QObject::tr("Armênio")},{"az",QObject::tr("Azerbaijano")},{"eu",QObject::tr("Basco")},{"be",QObject::tr("Bielorrusso")},
        {"bn",QObject::tr("Bengali")},{"bs",QObject::tr("Bósnio")},{"bg",QObject::tr("Búlgaro")},{"my",QObject::tr("Birmanês")},
        {"ca",QObject::tr("Catalão")},{"zh",QObject::tr("Chinês")},{"hr",QObject::tr("Croata")},{"cs",QObject::tr("Tcheco")},
        {"da",QObject::tr("Dinamarquês")},{"nl",QObject::tr("Holandês")},{"en",QObject::tr("Inglês")},{"et",QObject::tr("Estoniano")},
        {"fi",QObject::tr("Finlandês")},{"fr",QObject::tr("Francês")},{"gl",QObject::tr("Galego")},{"ka",QObject::tr("Georgiano")},
        {"de",QObject::tr("Alemão")},{"el",QObject::tr("Grego")},{"gu",QObject::tr("Guzerate")},{"ha",QObject::tr("Hauçá")},
        {"he",QObject::tr("Hebraico")},{"hi",QObject::tr("Híndi")},{"hu",QObject::tr("Húngaro")},{"is",QObject::tr("Islandês")},
        {"ig",QObject::tr("Igbo")},{"id",QObject::tr("Indonésio")},{"ga",QObject::tr("Irlandês")},{"it",QObject::tr("Italiano")},
        {"ja",QObject::tr("Japonês")},{"kk",QObject::tr("Cazaque")},{"km",QObject::tr("Khmer")},{"ko",QObject::tr("Coreano")},
        {"ku",QObject::tr("Curdo")},{"ky",QObject::tr("Quirguiz")},{"lo",QObject::tr("Laosiano")},{"lv",QObject::tr("Letão")},
        {"lt",QObject::tr("Lituano")},{"lb",QObject::tr("Luxemburguês")},{"mk",QObject::tr("Macedônio")},{"mg",QObject::tr("Malgaxe")},
        {"ms",QObject::tr("Malaio")},{"ml",QObject::tr("Malaiala")},{"mt",QObject::tr("Maltês")},{"mn",QObject::tr("Mongol")},
        {"ne",QObject::tr("Nepali")},{"no",QObject::tr("Norueguês")},{"nb",QObject::tr("Norueguês")},{"nn",QObject::tr("Norueguês")},
        {"fa",QObject::tr("Persa")},{"pl",QObject::tr("Polonês")},{"pt",QObject::tr("Português")},{"pa",QObject::tr("Panjabi")},
        {"ro",QObject::tr("Romeno")},{"ru",QObject::tr("Russo")},{"sr",QObject::tr("Sérvio")},{"si",QObject::tr("Cingalês")},
        {"sk",QObject::tr("Eslovaco")},{"sl",QObject::tr("Esloveno")},{"so",QObject::tr("Somali")},{"es",QObject::tr("Espanhol")},
        {"sw",QObject::tr("Suaíli")},{"sv",QObject::tr("Sueco")},{"tg",QObject::tr("Tadjique")},{"ta",QObject::tr("Tâmil")},
        {"te",QObject::tr("Télugo")},{"th",QObject::tr("Tailandês")},{"bo",QObject::tr("Tibetano")},{"ti",QObject::tr("Tigrínia")},
        {"tr",QObject::tr("Turco")},{"tk",QObject::tr("Turcomeno")},{"uk",QObject::tr("Ucraniano")},{"ur",QObject::tr("Urdu")},
        {"uz",QObject::tr("Uzbeque")},{"vi",QObject::tr("Vietnamita")},{"cy",QObject::tr("Galês")},{"yo",QObject::tr("Iorubá")},
        {"zu",QObject::tr("Zulu")},{"rw",QObject::tr("Quiniaruanda")},{"sn",QObject::tr("Shona")},{"xh",QObject::tr("Xhosa")},
        {"st",QObject::tr("Soto")},{"tn",QObject::tr("Tswana")},{"wo",QObject::tr("Uólofe")},{"ak",QObject::tr("Akan")},
        {"lg",QObject::tr("Luganda")},{"ny",QObject::tr("Chichewa")},{"dz",QObject::tr("Dzonga")},{"ps",QObject::tr("Pashto")},
    };
    QStringList out;
    const QStringList parts = codes.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (int i = 0; i < parts.size(); ++i) {
        const QString raw = parts.at(i);
        // Só o idioma principal (1º) e os oficiais regionais (com sufixo de país,
        // ex pt-BR, de-CH). Idiomas soltos (es, en, fr no Brasil) são ruído.
        if (i != 0 && !raw.contains(QLatin1Char('-'))) continue;
        const QString base = raw.section(QLatin1Char('-'), 0, 0).toLower();
        const QString nm = names.value(base);
        if (nm.isEmpty()) continue;          // desconhecido: omite (sem sigla)
        if (!out.contains(nm)) out << nm;
        if (out.size() >= 4) break;
    }
    return out.join(QStringLiteral(", "));
}

// ── Cache de geometria (desempenho) ─────────────────────────────────────────
// Os contornos e as cidades viram, uma vez só, pontos na esfera fixos na Terra.
// Girar o globo vira só uma rotação (seis multiplicações por ponto, sem seno
// nem cosseno), e cada anel guarda um "centro + raio" pra ser descartado de
// cara quando está atrás do globo ou fora da tela.
struct E3 { double x, y, z; };

E3 toE3(double lon, double lat)
{
    const double la = lat * kPi / 180.0, lo = lon * kPi / 180.0;
    const double c = std::cos(la);
    return E3{ c * std::cos(lo), c * std::sin(lo), std::sin(la) };
}

struct RingGeo {
    QVector<E3> v;      // vértices na esfera unitária
    E3 c{ 0, 0, 1 };    // centro (média normalizada)
    double chord = 2.0; // maior distância (corda) do centro a um vértice
    QRectF ll;          // caixa em lon/lat (mapa plano)
};

RingGeo makeRing(const QPolygonF& ring)
{
    RingGeo g;
    g.v.reserve(ring.size());
    double sx = 0, sy = 0, sz = 0;
    for (const QPointF& pt : ring) {
        const E3 e = toE3(pt.x(), pt.y());
        g.v.push_back(e);
        sx += e.x; sy += e.y; sz += e.z;
    }
    g.ll = ring.boundingRect();
    const double n = std::sqrt(sx * sx + sy * sy + sz * sz);
    if (n < 1e-9 || g.v.isEmpty()) return g; // anel enorme: nunca descarta
    g.c = E3{ sx / n, sy / n, sz / n };
    double m = 0.0;
    for (const E3& e : g.v) {
        const double dx = e.x - g.c.x, dy = e.y - g.c.y, dz = e.z - g.c.z;
        m = std::max(m, dx * dx + dy * dy + dz * dz);
    }
    g.chord = std::sqrt(m);
    return g;
}

struct GeoCache {
    QVector<QVector<RingGeo>> countries;
    QVector<QVector<RingGeo>> states;
    QVector<E3> places;
    QVector<int> byPop;    // índices de places, da mais populosa pra menor
    QVector<int> capitals; // capitais nacionais e estaduais
};

const GeoCache& geoCache()
{
    static const GeoCache cache = [] {
        GeoCache c;
        const GeoData& geo = GeoData::instance();
        c.countries.reserve(geo.countries().size());
        for (const GeoData::Country& co : geo.countries()) {
            QVector<RingGeo> rs;
            for (const QPolygonF& r : co.rings) rs.push_back(makeRing(r));
            c.countries.push_back(rs);
        }
        c.states.reserve(geo.states().size());
        for (const GeoData::State& st : geo.states()) {
            QVector<RingGeo> rs;
            for (const QPolygonF& r : st.rings) rs.push_back(makeRing(r));
            c.states.push_back(rs);
        }
        const QVector<GeoData::Place>& pl = geo.places();
        c.places.reserve(pl.size());
        c.byPop.reserve(pl.size());
        for (int i = 0; i < pl.size(); ++i) {
            c.places.push_back(toE3(pl.at(i).lon, pl.at(i).lat));
            c.byPop.push_back(i);
            if (pl.at(i).isCapital() || pl.at(i).isStateCapital()) c.capitals.push_back(i);
        }
        std::stable_sort(c.byPop.begin(), c.byPop.end(), [&pl](int a, int b) {
            return pl.at(a).population > pl.at(b).population;
        });
        return c;
    }();
    return cache;
}

// Índices das cidades que aparecem nesse nível de zoom (mesma regra de antes:
// população acima do corte, capitais nacionais a partir de r 2 e estaduais a
// partir de r 4,5), sem varrer as 69 mil quando o corte é alto.
QVector<int> visiblePlaces(double r, qint64 thr)
{
    const GeoCache& gc = geoCache();
    const QVector<GeoData::Place>& pl = GeoData::instance().places();
    QVector<int> out;
    for (int i : gc.byPop) {
        if (pl.at(i).population < thr) break;
        out.push_back(i);
    }
    for (int i : gc.capitals) {
        const GeoData::Place& p = pl.at(i);
        if (p.population >= thr) continue; // já entrou
        if ((p.isCapital() && r >= 2.0) || (p.isStateCapital() && r >= 4.5)) out.push_back(i);
    }
    return out;
}

// Recorta um polígono num retângulo (Sutherland-Hodgman). O retângulo fica um
// pouco FORA da área visível: as arestas novas, que correm pela borda dele,
// nunca aparecem, e o QPainter deixa de preencher e tracejar quilômetros de
// contorno fora da tela (era o que travava o globo com zoom).
QPolygonF clipToRect(const QPolygonF& in, const QRectF& r)
{
    if (in.size() < 3) return in;
    QPolygonF a = in, b;
    auto pass = [&](auto inside, auto cross) {
        b.clear();
        const int n = a.size();
        if (n == 0) return;
        b.reserve(n + 4);
        QPointF prev = a.at(n - 1);
        bool prevIn = inside(prev);
        for (int i = 0; i < n; ++i) {
            const QPointF cur = a.at(i);
            const bool curIn = inside(cur);
            if (curIn != prevIn) b << cross(prev, cur);
            if (curIn) b << cur;
            prev = cur; prevIn = curIn;
        }
        a.swap(b);
    };
    const double L = r.left(), R = r.right(), T = r.top(), B = r.bottom();
    pass([&](const QPointF& p) { return p.x() >= L; },
         [&](const QPointF& p, const QPointF& q) {
             const double t = (L - p.x()) / (q.x() - p.x());
             return QPointF(L, p.y() + (q.y() - p.y()) * t); });
    pass([&](const QPointF& p) { return p.x() <= R; },
         [&](const QPointF& p, const QPointF& q) {
             const double t = (R - p.x()) / (q.x() - p.x());
             return QPointF(R, p.y() + (q.y() - p.y()) * t); });
    pass([&](const QPointF& p) { return p.y() >= T; },
         [&](const QPointF& p, const QPointF& q) {
             const double t = (T - p.y()) / (q.y() - p.y());
             return QPointF(p.x() + (q.x() - p.x()) * t, T); });
    pass([&](const QPointF& p) { return p.y() <= B; },
         [&](const QPointF& p, const QPointF& q) {
             const double t = (B - p.y()) / (q.y() - p.y());
             return QPointF(p.x() + (q.x() - p.x()) * t, B); });
    return a;
}
}

MapView::MapView(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
    setMouseTracking(true); // hover ao vivo
    setCursor(Qt::OpenHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Mapa"));
    setAccessibleDescription(tr("Tab passa de pin em pin; Enter abre o pin em foco."));
    m_textured = QSettings().value(QStringLiteral("map/textured"), true).toBool();
    m_globe = QSettings().value(QStringLiteral("map/globe"), false).toBool();
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged,
            this, [this] { invalidateScene(); });
    // a Terra nítida chega aos pedaços, em segundo plano: chegou, repinta
    earth::onDetailLoaded([self = QPointer<MapView>(this)]() {
        if (self && self->isVisible() && self->m_textured) self->invalidateScene();
    });
}

// A Terra pintada (EarthRender) da vista de agora, do tamanho do mapa em pixels de verdade.
QImage MapView::earthImage(double r) const
{
    const qreal dpr = devicePixelRatioF();
    earth::View v;
    v.W = qMax(1, int(width() * dpr + 0.5));
    v.H = qMax(1, int(height() * dpr + 0.5));
    v.globe = m_globe;
    v.strength = 0.12 + 0.88 * std::clamp((8.0 - r) / 5.0, 0.0, 1.0);
    if (m_globe) {
        v.R = globeRadius() * dpr;
        v.lon0 = m_globeLon0;
        v.lat0 = m_globeLat0;
        v.atmo = std::clamp((3.0 - r) / 1.5, 0.0, 1.0);
        v.cloud = std::clamp((6.0 - r) / 3.5, 0.0, 1.0);
        if (v.atmo > 0.01) {
            // ponto subsolar pela hora UTC de agora (o sol de verdade)
            const QDateTime now = QDateTime::currentDateTimeUtc();
            const double secs = now.time().msecsSinceStartOfDay() / 1000.0;
            const double sunLon = 180.0 - secs / 86400.0 * 360.0;
            const double sunLat = 23.44 * std::sin(2.0 * kPi * (now.date().dayOfYear() - 80) / 365.0);
            const double D = kPi / 180.0;
            const double la = sunLat * D, lo = (sunLon - m_globeLon0) * D, la0 = m_globeLat0 * D;
            v.sun = true;
            v.sx = std::cos(la) * std::sin(lo);
            v.sy = std::cos(la0) * std::sin(la) - std::sin(la0) * std::cos(la) * std::cos(lo);
            v.sz = std::sin(la0) * std::sin(la) + std::cos(la0) * std::cos(la) * std::cos(lo);
        }
    } else {
        v.scale = m_scale * dpr;
        v.offX = m_offset.x() * dpr;
        v.offY = m_offset.y() * dpr;
    }
    QImage img = earth::render(v);
    img.setDevicePixelRatio(dpr);
    return img;
}

QPointF MapView::project(double lon, double lat) const
{
    // Equiretangular: x cresce com a longitude; y invertido (lat+ = cima).
    return QPointF(lon * m_scale + m_offset.x(),
                   -lat * m_scale + m_offset.y());
}

QPointF MapView::screenToLonLat(const QPointF& s) const
{
    if (m_scale <= 0.0) return QPointF();
    return QPointF((s.x() - m_offset.x()) / m_scale,
                   (m_offset.y() - s.y()) / m_scale);
}

// Normaliza a longitude pra [-180,180): ao girar o globo, m_globeLon0 (e o lon
// devolvido por invGlobe) sai dessa faixa, e o teste de país/estado falha sem isso.
static QPointF normLon(const QPointF& ll)
{
    double lon = std::fmod(ll.x() + 180.0, 360.0);
    if (lon < 0.0) lon += 360.0;
    return QPointF(lon - 180.0, ll.y());
}

int MapView::countryAt(const QPointF& llIn) const
{
    const QPointF ll = normLon(llIn);
    const QVector<GeoData::Country>& cs = GeoData::instance().countries();
    for (int i = 0; i < cs.size(); ++i) {
        if (!cs.at(i).bounds.contains(ll)) continue;
        for (const QPolygonF& ring : cs.at(i).rings)
            if (ring.containsPoint(ll, Qt::OddEvenFill)) return i;
    }
    return -1;
}

int MapView::stateAt(const QPointF& llIn) const
{
    const QPointF ll = normLon(llIn);
    const QVector<GeoData::State>& ss = GeoData::instance().states();
    for (int i = 0; i < ss.size(); ++i) {
        if (!ss.at(i).bounds.contains(ll)) continue;
        for (const QPolygonF& ring : ss.at(i).rings)
            if (ring.containsPoint(ll, Qt::OddEvenFill)) return i;
    }
    return -1;
}

void MapView::leaveEvent(QEvent*)
{
    if (m_hoverCountry >= 0 || m_hoverState >= 0) {
        m_hoverCountry = -1;
        m_hoverState = -1;
        update();
    }
}

void MapView::hitTest(const QPoint& pos)
{
    const QPointF ll = screenToLonLat(QPointF(pos));
    const double r = (m_fitScale > 0.0) ? m_scale / m_fitScale : 1.0;
    pickFeatureAt(ll, pos, r, [this](double lon, double lat, bool* vis) {
        if (vis) *vis = true;
        return project(lon, lat);
    });
}

void MapView::pickFeatureAt(const QPointF& ll, const QPoint& pos, double r,
                            const std::function<QPointF(double, double, bool*)>& proj)
{
    const GeoData& geo = GeoData::instance();

    // 1) Cidade próxima do clique (mesma visibilidade do desenho).
    const qint64 thr =
          (r < 2.0)  ? Q_INT64_C(9000000000)
        : (r < 4.5)  ? Q_INT64_C(3000000)
        : (r < 9.0)  ? Q_INT64_C(700000)
        : (r < 16.0) ? Q_INT64_C(150000)
        : (r < 28.0) ? Q_INT64_C(30000)
                     : Q_INT64_C(0);
    // Raio curto: só pega cidade se o clique for quase em cima do ponto.
    // Assim, clicar numa área livre do estado seleciona o estado.
    const GeoData::Place* bestCity = nullptr;
    double bestD = 8.0;
    for (const GeoData::Place& pl : geo.places()) {
        const bool show = pl.population >= thr
            || (pl.isCapital() && r >= 2.0)
            || (pl.isStateCapital() && r >= 4.5);
        if (!show) continue;
        bool vis = false;
        const QPointF s = proj(pl.lon, pl.lat, &vis);
        if (!vis) continue; // no globo, cidade no lado de trás não conta
        const double d = QLineF(s, QPointF(pos)).length();
        if (d < bestD) { bestD = d; bestCity = &pl; }
    }
    if (bestCity) {
        QString country = bestCity->countryCode;
        for (const GeoData::Country& c : geo.countries())
            if (c.iso == bestCity->countryCode) { country = c.name; break; }
        QString sub = tr("Cidade");
        if (bestCity->isCapital()) sub = tr("Capital nacional");
        else if (bestCity->isStateCapital()) sub = tr("Capital estadual");
        QStringList det;
        if (!bestCity->state.isEmpty()) det << tr("Estado: %1").arg(bestCity->state);
        if (!country.isEmpty()) det << tr("País: %1").arg(country);
        if (bestCity->population > 0) det << tr("População: %1").arg(fmtNum(bestCity->population));
        det << tr("Altitude: %1 m").arg(bestCity->elevation);
        if (!bestCity->timezone.isEmpty()) {
            det << tr("Fuso: %1").arg(bestCity->timezone);
            const QTimeZone tz(bestCity->timezone.toUtf8());
            if (tz.isValid()) {
                const QString hora = QDateTime::currentDateTime().toTimeZone(tz).toString(QStringLiteral("HH:mm"));
                det << tr("Hora local: %1").arg(hora);
            }
        }
        emit featureClicked(bestCity->name, sub, det, bestCity->countryCode);
        return;
    }

    // 2) Estado (quando há zoom de estado).
    if (r >= 4.5) {
        for (const GeoData::State& st : geo.states()) {
            if (!st.bounds.contains(ll)) continue;
            bool inside = false;
            for (const QPolygonF& ring : st.rings)
                if (ring.containsPoint(ll, Qt::OddEvenFill)) { inside = true; break; }
            if (!inside) continue;
            QString iso;
            for (const GeoData::Country& c : geo.countries())
                if (c.nameEn == st.country) { iso = c.iso; break; }
            emit featureClicked(st.name, tr("Estado"), { tr("País: %1").arg(st.country) }, iso);
            return;
        }
    }

    // 3) País (ficha completa).
    const int ci = countryAt(ll);
    if (ci >= 0) emitCountryFicha(ci);
}

void MapView::emitCountryFicha(int idx)
{
    const GeoData& geo = GeoData::instance();
    if (idx < 0 || idx >= geo.countries().size()) return;
    const GeoData::Country& c = geo.countries().at(idx);
    QStringList det;
    if (const GeoData::CountryInfo* ci = geo.countryInfo(c.iso)) {
        if (!ci->capital.isEmpty()) det << tr("Capital: %1").arg(ci->capital);
        if (ci->population > 0) det << tr("População: %1").arg(fmtNum(ci->population));
        if (!ci->languages.isEmpty()) det << tr("Idiomas: %1").arg(languageNames(ci->languages));
        if (!ci->currency.isEmpty()) det << tr("Moeda: %1").arg(ci->currency);
        if (!ci->continent.isEmpty()) det << tr("Continente: %1").arg(continentName(ci->continent));
        if (ci->area > 0) det << tr("Área: %1 km²").arg(fmtNum(static_cast<qint64>(ci->area)));
    }
    emit featureClicked(c.name, tr("País"), det, c.iso);
}

void MapView::fitToWidget()
{
    if (width() <= 0 || height() <= 0) return;
    m_fitScale = width() / 360.0;       // mundo (360°) cabe na largura
    m_scale = m_fitScale;
    m_offset = QPointF(width() / 2.0, height() / 2.0); // lon0/lat0 no centro
    m_fitted = true;
}

void MapView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_fitted) fitToWidget();
}

// Converte uma escala do mapa plano (pixels/grau) no zoom equivalente do globo,
// pra busca/navegação levarem ao mesmo nível de detalhe nos dois modos.
double MapView::scaleToGlobeZoom(double scale) const
{
    const double k = qMin(width(), height()) * 0.42 * kPi / 180.0; // px/grau a zoom=1
    return (k > 0.0) ? std::clamp(scale / k, 0.6, 12.0) : m_globeZoom;
}

void MapView::startGlobeFly(double lon, double lat, double zoom)
{
    lat = std::clamp(lat, -89.0, 89.0);
    // Caminho mais curto em longitude (trata o antimeridiano: 170 -> -170 = +20).
    double dLon = lon - m_globeLon0;
    while (dLon >  180.0) dLon -= 360.0;
    while (dLon < -180.0) dLon += 360.0;
    m_flyLonFrom = m_globeLon0; m_flyLonDelta = dLon;
    m_flyLatFrom = m_globeLat0; m_flyLatTo   = lat;
    m_flyZoomFrom = m_globeZoom; m_flyZoomTo = zoom;

    if (!m_flyAnim) {
        m_flyAnim = new QVariantAnimation(this);
        m_flyAnim->setStartValue(0.0);
        m_flyAnim->setEndValue(1.0);
        m_flyAnim->setEasingCurve(QEasingCurve::InOutCubic);
        connect(m_flyAnim, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& v) {
                    const double t = v.toDouble();
                    m_globeLon0 = m_flyLonFrom + m_flyLonDelta * t;
                    m_globeLat0 = m_flyLatFrom + (m_flyLatTo - m_flyLatFrom) * t;
                    m_globeZoom = m_flyZoomFrom + (m_flyZoomTo - m_flyZoomFrom) * t;
                    markMoving();
                    update();
                });
    }
    m_flyAnim->stop();
    // Duração proporcional ao quanto vai girar (perto = rápido, longe = ~1.1s).
    const double travel = std::abs(dLon) + std::abs(lat - m_flyLatFrom);
    m_flyAnim->setDuration(int(420 + std::min(1.0, travel / 220.0) * 680));
    m_flyAnim->start();
}

// ---- Mundo real

QPointF MapView::toScreen(double lon, double lat, bool* visible) const
{
    if (m_globe) return projectGlobe(lon, lat, visible);
    if (visible) *visible = true;
    return project(lon, lat);
}

bool MapView::toLonLat(const QPointF& screen, QPointF* lonlat) const
{
    if (m_globe) {
        bool ok = false;
        const QPointF ll = invGlobe(screen, &ok);
        if (ok && lonlat) *lonlat = ll;
        return ok;
    }
    const QPointF ll = screenToLonLat(screen);
    if (lonlat) *lonlat = ll;
    return ll.y() >= -90.0 && ll.y() <= 90.0 && ll.x() >= -180.0 && ll.x() <= 180.0;
}

double MapView::zoomRatio() const
{
    if (m_globe) return globeDetailRatio();
    return (m_fitScale > 0.0) ? m_scale / m_fitScale : 1.0;
}

QPolygonF MapView::screenRing(const QPolygonF& ring) const
{
    const QRectF clipR = QRectF(rect()).adjusted(-8, -8, 8, 8);
    QPolygonF poly;
    if (ring.size() < 2) return poly;
    if (!m_globe) {
        poly.reserve(ring.size());
        for (const QPointF& pt : ring) poly << project(pt.x(), pt.y());
        if (poly.size() >= 3 && !clipR.contains(poly.boundingRect())) poly = clipToRect(poly, clipR);
        return poly;
    }
    // globo: cada vértice na esfera, recortado no hemisfério de quem olha (como as fronteiras)
    struct V { double x, y, z; };
    const double D = kPi / 180.0, la0 = m_globeLat0 * D;
    const double sLa0 = std::sin(la0), cLa0 = std::cos(la0);
    const double R = globeRadius();
    const QPointF cen(width() / 2.0, height() / 2.0);
    QVector<V> in(ring.size());
    for (int i = 0; i < ring.size(); ++i) {
        const double la = ring[i].y() * D, lo = (ring[i].x() - m_globeLon0) * D;
        const double cLa = std::cos(la), sLa = std::sin(la), cLo = std::cos(lo);
        in[i] = V{ cLa * std::sin(lo), cLa0 * sLa - sLa0 * cLa * cLo, sLa0 * sLa + cLa0 * cLa * cLo };
    }
    auto scr = [&](const V& v) { return QPointF(cen.x() + R * v.x, cen.y() - R * v.y); };
    const int n = in.size();
    poly.reserve(n + 8);
    for (int i = 0; i < n; ++i) {
        const V& A = in[i];
        const V& B = in[(i + 1) % n];
        const bool aIn = A.z >= 0.0, bIn = B.z >= 0.0;
        if (aIn) poly << scr(A);
        if (aIn != bIn) {
            const double t = A.z / (A.z - B.z);
            V I{ A.x + (B.x - A.x) * t, A.y + (B.y - A.y) * t, 0.0 };
            const double l = std::hypot(I.x, I.y);
            if (l > 1e-9) { I.x /= l; I.y /= l; }
            poly << scr(I);
        }
    }
    if (poly.size() >= 3 && !clipR.contains(poly.boundingRect())) poly = clipToRect(poly, clipR);
    return poly;
}

void MapView::setScope(const QVector<QPolygonF>& rings, bool hideRest)
{
    m_scope = rings;
    m_scopeHide = hideRest;
    ++m_scopeVer;
    invalidateScene();
}

// fora do recorte, apagado; a borda do recorte num fio claro
void MapView::paintScope(QPainter& p) const
{
    QPainterPath inside;
    inside.setFillRule(Qt::OddEvenFill);
    for (const QPolygonF& r : m_scope) {
        const QPolygonF s = screenRing(r);
        if (s.size() >= 3) inside.addPolygon(s);
    }
    QPainterPath outside;
    outside.setFillRule(Qt::OddEvenFill);
    outside.addRect(QRectF(rect()).adjusted(-10, -10, 10, 10));
    outside.addPath(inside);
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(m_scopeHide ? QColor(0x10, 0x14, 0x1b) : QColor(12, 15, 22, 158));
    p.drawPath(outside);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(236, 233, 225, 140), 1.4));
    p.drawPath(inside);
    p.restore();
}

MapView::Pick MapView::pickAt(const QPoint& pos) const
{
    Pick k;
    QPointF ll;
    if (!toLonLat(QPointF(pos), &ll)) return k;
    k.lonlat = ll;
    k.onEarth = true;
    const GeoData& geo = GeoData::instance();
    const double r = zoomRatio();
    // a mesma régua do desenho: só a cidade que aparece no mapa pode ser clicada
    const qint64 thr = (r < 2.0) ? Q_INT64_C(9000000000) : (r < 4.5) ? Q_INT64_C(3000000) : (r < 9.0) ? Q_INT64_C(700000)
                     : (r < 16.0) ? Q_INT64_C(150000) : (r < 28.0) ? Q_INT64_C(30000) : Q_INT64_C(0);
    double bestD = 8.0;
    for (int i = 0; i < geo.places().size(); ++i) {
        const GeoData::Place& pl = geo.places().at(i);
        if (!(pl.population >= thr || (pl.isCapital() && r >= 2.0) || (pl.isStateCapital() && r >= 4.5))) continue;
        bool vis = false;
        const QPointF s = toScreen(pl.lon, pl.lat, &vis);
        if (!vis) continue;
        const double d = QLineF(s, QPointF(pos)).length();
        if (d < bestD) { bestD = d; k.place = i; }
    }
    k.state = stateAt(ll);
    k.country = countryAt(ll);
    return k;
}

void MapView::viewState(bool* globe, double* a, double* b, double* c) const
{
    if (globe) *globe = m_globe;
    if (m_globe) { if (a) *a = m_globeLon0; if (b) *b = m_globeLat0; if (c) *c = m_globeZoom; }
    else { if (a) *a = m_scale; if (b) *b = m_offset.x(); if (c) *c = m_offset.y(); }
}

void MapView::setViewState(bool globe, double a, double b, double c)
{
    if (globe != m_globe) setGlobeMode(globe);
    if (!m_fitted) fitToWidget();
    if (m_globe) { m_globeLon0 = a; m_globeLat0 = std::clamp(b, -89.0, 89.0); m_globeZoom = std::max(0.2, c); }
    else if (a > 0.0) { m_scale = a; m_offset = QPointF(b, c); }
    update();
}

void MapView::flyToBounds(const QRectF& b)
{
    if (!m_fitted) fitToWidget();
    if (b.isNull() || b.width() <= 0.0 || b.height() <= 0.0) return;
    const double sx = width()  / b.width();
    const double sy = height() / b.height();
    double sc = std::min(sx, sy) * 0.75; // folga nas bordas
    sc = std::clamp(sc, m_fitScale, m_fitScale * 40.0);
    const QPointF c = b.center();
    if (m_globe) { // gira (animado) até a região e ajusta o zoom equivalente
        startGlobeFly(c.x(), c.y(), scaleToGlobeZoom(sc));
        return;
    }
    m_scale = sc;
    m_offset = QPointF(width() / 2.0 - c.x() * m_scale,
                       height() / 2.0 + c.y() * m_scale);
    update();
}

void MapView::flyToPoint(double lon, double lat)
{
    if (!m_fitted) fitToWidget();
    if (m_globe) {
        startGlobeFly(lon, lat, scaleToGlobeZoom(m_fitScale * 12.0));
        return;
    }
    m_scale = std::clamp(m_fitScale * 12.0, m_fitScale, m_fitScale * 40.0);
    m_offset = QPointF(width() / 2.0 - lon * m_scale,
                       height() / 2.0 + lat * m_scale);
    update();
}

void MapView::setRulerMode(bool on)
{
    m_ruler = on;
    m_rulerCount = 0;
    if (on) m_addPin = false;
    setCursor(on ? Qt::CrossCursor : Qt::OpenHandCursor);
    update();
}

void MapView::setPinsStore(MapPinsStore* s)
{
    m_pins = s;
    if (m_pins)
        connect(m_pins, &MapPinsStore::pinsChanged, this, [this] { invalidateScene(); });
    invalidateScene();
}

void MapView::setAddPinMode(bool on)
{
    m_addPin = on;
    if (on) m_ruler = false;
    setCursor(on ? Qt::CrossCursor : Qt::OpenHandCursor);
    update();
}

void MapView::setTextured(bool on)
{
    m_textured = on;
    QSettings().setValue(m_prefs + QStringLiteral("/textured"), on);
    update();
}

void MapView::setPrefsGroup(const QString& group)
{
    m_prefs = group;
    m_textured = QSettings().value(m_prefs + QStringLiteral("/textured"), true).toBool();
    m_globe = QSettings().value(m_prefs + QStringLiteral("/globe"), m_globe).toBool();
    invalidateScene();
}

void MapView::setGlobeMode(bool on)
{
    m_globe = on;
    QSettings().setValue(m_prefs + QStringLiteral("/globe"), on);
    setCursor(Qt::OpenHandCursor);
    update();
}

double MapView::globeRadius() const
{
    return qMin(width(), height()) * 0.42 * m_globeZoom;
}

// "r" do globo equivalente ao zoom do mapa plano: pixels por grau no centro do
// disco / escala de enquadramento. Assim as mesmas faixas de detalhe (cidades,
// estados, rótulos) valem pros dois modos.
double MapView::globeDetailRatio() const
{
    const double pxPerDeg = globeRadius() * kPi / 180.0;
    return (m_fitScale > 0.0) ? pxPerDeg / m_fitScale : m_globeZoom;
}

const QImage& MapView::relief() const
{
    if (!m_reliefTried) {
        m_reliefTried = true;
        QImage img(QStringLiteral(":/geo/relief.png"));
        if (!img.isNull())
            m_relief = img.convertToFormat(QImage::Format_Grayscale8);
    }
    return m_relief;
}

const QImage& MapView::oceanTex() const
{
    if (!m_oceanTried) {
        m_oceanTried = true;
        QImage img(QStringLiteral(":/geo/ocean.png"));
        if (!img.isNull())
            m_oceanTex = img.convertToFormat(QImage::Format_ARGB32);
    }
    return m_oceanTex;
}

// Projeta a textura de relevo equiretangular no disco do globo (projeção
// ortográfica inversa por pixel). Resultado em cinza: 128 = plano, claro =
// encosta ao sol, escuro = sombra. Cacheado: só refaz quando a câmera muda.
void MapView::buildGlobeShade()
{
    const QImage& rel = relief();
    const QImage& ocn = oceanTex();
    if (rel.isNull() && ocn.isNull()) return;
    // Resolução adaptativa: a projeção por pixel é o gargalo. No zoom out o disco
    // é pequeno → renderiza em cheia (nítido e barato). Conforme aproxima e o
    // disco cresce, reduz a escala pra travar o custo (e aí o relevo já está no
    // piso, então o leve borrão do upscale passa despercebido).
    double SS = std::clamp(520.0 / globeRadius(), 0.15, 1.0);
    // Em movimento, um teto de pixels: o globo gira leve e o relevo nítido volta
    // assim que ele para (o borrão some antes de dar tempo de reparar).
    if (m_moving) {
        const double R0 = globeRadius();
        const double discPx = std::min(kPi * R0 * R0, double(width()) * height()) * SS * SS;
        constexpr double kBudget = 110000.0;
        if (discPx > kBudget) SS *= std::sqrt(kBudget / discPx);
    }
    if (m_shadeLon0 == m_globeLon0 && m_shadeLat0 == m_globeLat0
        && m_shadeZoom == m_globeZoom && m_shadeSize == size() && m_shadeSS == SS)
        return; // cache válido
    m_shadeLon0 = m_globeLon0; m_shadeLat0 = m_globeLat0;
    m_shadeZoom = m_globeZoom; m_shadeSize = size(); m_shadeSS = SS;

    // Conforme aproxima, o relevo desbota (ajuda a leitura), mas mantém um piso
    // mínimo: nunca fica 100% plano. Cheio até r=3, no piso a partir de r=8.
    const double fade = std::clamp((8.0 - globeDetailRatio()) / 5.0, 0.0, 1.0);
    const double strength = 0.12 + 0.88 * fade;

    const int W = std::max(1, int(width()  * SS));
    const int H = std::max(1, int(height() * SS));
    QImage shade(W, H, QImage::Format_RGB32);
    shade.fill(qRgb(128, 128, 128));           // neutro: não altera no Overlay
    QImage ocean(W, H, QImage::Format_ARGB32);
    ocean.fill(Qt::transparent);               // fora do oceano: nada

    const double R = globeRadius() * SS;
    const double cx = W / 2.0, cy = H / 2.0;
    const double D = kPi / 180.0, la0 = m_globeLat0 * D;
    const double sLa0 = std::sin(la0), cLa0 = std::cos(la0);
    const int tw = !rel.isNull() ? rel.width()  : ocn.width();
    const int th = !rel.isNull() ? rel.height() : ocn.height();

    const int x0 = std::max(0, int(cx - R)), x1 = std::min(W - 1, int(cx + R));
    const int y0 = std::max(0, int(cy - R)), y1 = std::min(H - 1, int(cy + R));
    for (int py = y0; py <= y1; ++py) {
        QRgb* sline = reinterpret_cast<QRgb*>(shade.scanLine(py));
        QRgb* oline = reinterpret_cast<QRgb*>(ocean.scanLine(py));
        const double yp = cy - py; // y pra cima
        for (int px = x0; px <= x1; ++px) {
            const double xp = px - cx;
            const double rho = std::sqrt(xp * xp + yp * yp);
            if (rho > R) continue; // fora do disco
            // sin(asin(rho/R)) = rho/R e cos = sqrt(1-(rho/R)^2): elimina 3 trig.
            const double sinc = rho / R;
            const double cosc = std::sqrt(std::max(0.0, 1.0 - sinc * sinc));
            const double lat = std::asin(std::clamp(
                cosc * sLa0 + (rho > 1e-9 ? yp * sinc * cLa0 / rho : 0.0),
                -1.0, 1.0)) / D;
            const double lon = m_globeLon0
                + std::atan2(xp * sinc, rho * cLa0 * cosc - yp * sLa0 * sinc) / D;
            double u = (lon + 180.0) / 360.0;
            u -= std::floor(u); // wrap longitude
            const double v = std::clamp((90.0 - lat) / 180.0, 0.0, 1.0);
            // Amostragem bilinear compartilhada (relevo e oceano têm mesma grade).
            const double fx = u * tw - 0.5, fy = v * th - 0.5;
            const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
            const double tx = fx - ix, ty = fy - iy;
            const int ix0 = ((ix % tw) + tw) % tw, ix1 = (ix0 + 1) % tw;
            const int iy0 = std::clamp(iy, 0, th - 1), iy1 = std::clamp(iy + 1, 0, th - 1);
            if (!rel.isNull()) {
                const uchar* r0 = rel.constScanLine(iy0);
                const uchar* r1 = rel.constScanLine(iy1);
                const double top = r0[ix0] * (1.0 - tx) + r0[ix1] * tx;
                const double bot = r1[ix0] * (1.0 - tx) + r1[ix1] * tx;
                const int g = int(top * (1.0 - ty) + bot * ty + 0.5);
                const int gm = std::clamp(int(128.0 + (g - 128.0) * strength + 0.5), 0, 255);
                sline[px] = qRgb(gm, gm, gm);
            }
            if (!ocn.isNull()) {
                const QRgb* q0 = reinterpret_cast<const QRgb*>(ocn.constScanLine(iy0));
                const QRgb* q1 = reinterpret_cast<const QRgb*>(ocn.constScanLine(iy1));
                const QRgb a = q0[ix0], b = q0[ix1], c = q1[ix0], d = q1[ix1];
                auto bil = [&](int c00, int c10, int c01, int c11) {
                    const double t = c00 * (1.0 - tx) + c10 * tx;
                    const double bb = c01 * (1.0 - tx) + c11 * tx;
                    return int(t * (1.0 - ty) + bb * ty + 0.5);
                };
                const int A = bil(qAlpha(a), qAlpha(b), qAlpha(c), qAlpha(d));
                oline[px] = qRgba(bil(qRed(a), qRed(b), qRed(c), qRed(d)),
                                  bil(qGreen(a), qGreen(b), qGreen(c), qGreen(d)),
                                  bil(qBlue(a), qBlue(b), qBlue(c), qBlue(d)), A);
                // "Grava" o mar como neutro no relevo: dispensa recortar à terra.
                if (!rel.isNull() && A > 127) sline[px] = qRgb(128, 128, 128);
            }
        }
    }
    m_globeShade = shade;
    m_globeOcean = ocean;
}

QPointF MapView::projectGlobe(double lon, double lat, bool* visible) const
{
    const double D = kPi / 180.0;
    const double R = globeRadius();
    const double la = lat * D, la0 = m_globeLat0 * D, lo = (lon - m_globeLon0) * D;
    const double cosc = std::sin(la0) * std::sin(la)
                      + std::cos(la0) * std::cos(la) * std::cos(lo);
    if (visible) *visible = (cosc >= 0.0);
    const double x = R * std::cos(la) * std::sin(lo);
    const double y = R * (std::cos(la0) * std::sin(la) - std::sin(la0) * std::cos(la) * std::cos(lo));
    return QPointF(width() / 2.0 + x, height() / 2.0 - y);
}

QPointF MapView::invGlobe(const QPointF& screen, bool* ok) const
{
    const double D = kPi / 180.0;
    const double R = globeRadius();
    const double x = screen.x() - width() / 2.0;
    const double y = -(screen.y() - height() / 2.0);
    const double rho = std::sqrt(x * x + y * y);
    if (rho > R) { if (ok) *ok = false; return QPointF(); }
    if (ok) *ok = true;
    if (rho < 1e-6) return QPointF(m_globeLon0, m_globeLat0);
    const double cc = std::asin(std::clamp(rho / R, -1.0, 1.0));
    const double la0 = m_globeLat0 * D;
    const double lat = std::asin(std::clamp(
        std::cos(cc) * std::sin(la0) + y * std::sin(cc) * std::cos(la0) / rho, -1.0, 1.0)) / D;
    const double lon = m_globeLon0 + std::atan2(
        x * std::sin(cc), rho * std::cos(la0) * std::cos(cc) - y * std::sin(la0) * std::sin(cc)) / D;
    return QPointF(lon, lat);
}

void MapView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (!m_fitted) fitToWidget();
}

void MapView::markMoving()
{
    if (!m_globe || !m_textured) return; // só o relevo do globo depende disso
    m_moving = true;
    if (!m_settle) {
        m_settle = new QTimer(this);
        m_settle->setSingleShot(true);
        m_settle->setInterval(160);
        connect(m_settle, &QTimer::timeout, this, [this] {
            m_moving = false;
            invalidateScene(); // refaz o relevo em resolução cheia
        });
    }
    m_settle->start();
}

QString MapView::sceneKey() const
{
    // Tudo o que muda a imagem guardada. Hover e etiqueta ficam de fora: são
    // desenhados por cima, a cada quadro.
    QString k;
    k.reserve(160);
    k += QString::number(int(m_globe)) + QLatin1Char('|') + QString::number(int(m_textured));
    if (m_globe) {
        k += QLatin1Char('|') + QString::number(m_globeLon0, 'g', 12)
           + QLatin1Char('|') + QString::number(m_globeLat0, 'g', 12)
           + QLatin1Char('|') + QString::number(m_globeZoom, 'g', 12);
    } else {
        k += QLatin1Char('|') + QString::number(m_scale, 'g', 12)
           + QLatin1Char('|') + QString::number(m_offset.x(), 'g', 12)
           + QLatin1Char('|') + QString::number(m_offset.y(), 'g', 12);
    }
    k += QLatin1Char('|') + QString::number(width()) + QLatin1Char('x') + QString::number(height())
       + QLatin1Char('@') + QString::number(devicePixelRatioF());
    if (m_ruler) {
        k += QStringLiteral("|R") + QString::number(m_rulerCount)
           + QLatin1Char(',') + QString::number(m_rulerA.x(), 'g', 10) + QLatin1Char(',') + QString::number(m_rulerA.y(), 'g', 10)
           + QLatin1Char(',') + QString::number(m_rulerB.x(), 'g', 10) + QLatin1Char(',') + QString::number(m_rulerB.y(), 'g', 10);
    }
    if (hasFocus()) k += QStringLiteral("|F") + m_kbPinId;
    if (!m_scope.isEmpty()) k += QStringLiteral("|S") + QString::number(m_scopeVer);
    return k;
}

QString MapView::hoverName() const
{
    const GeoData& geo = GeoData::instance();
    if (m_hoverState >= 0 && m_hoverState < geo.states().size())
        return geo.states().at(m_hoverState).name;
    if (m_hoverCountry >= 0 && m_hoverCountry < geo.countries().size())
        return geo.countries().at(m_hoverCountry).name;
    return QString();
}

QRectF MapView::tooltipBox(const QString& name) const
{
    QFont tf = font();
    tf.setPointSize(9);
    tf.setBold(true);
    const QFontMetrics fm(tf);
    const qreal tw = fm.horizontalAdvance(name) + 14;
    const qreal th = fm.height() + 6;
    QRectF box(m_hoverPos.x() + 14, m_hoverPos.y() - th - 6, tw, th);
    if (box.right() > width() - 2) box.moveLeft(m_hoverPos.x() - tw - 8);
    if (box.top() < 2) box.moveTop(m_hoverPos.y() + 10);
    return box;
}

QRect MapView::tooltipRect() const
{
    const QString name = hoverName();
    if (name.isEmpty()) return QRect();
    return tooltipBox(name).toAlignedRect().adjusted(-2, -2, 2, 2);
}

void MapView::paintEvent(QPaintEvent*)
{
    if (width() <= 0 || height() <= 0) return;

    // Refaz as camadas só quando o mapa mudou de verdade (câmera, tamanho,
    // tema, pins, régua). Passar o mouse reaproveita as duas imagens.
    const QString key = sceneKey();
    if (m_sceneDirty || key != m_layerKey || m_layerBottom.isNull()) {
        const qreal dpr = devicePixelRatioF();
        const QSize px = (QSizeF(size()) * dpr).toSize();
        if (m_layerBottom.size() != px) {
            m_layerBottom = QPixmap(px);
            m_layerTop = QPixmap(px);
        }
        m_layerBottom.setDevicePixelRatio(dpr);
        m_layerTop.setDevicePixelRatio(dpr);
        m_layerTop.fill(Qt::transparent);
        m_cityHits.clear();
        {
            QPainter b(&m_layerBottom);
            b.setRenderHint(QPainter::Antialiasing, true);
            b.setFont(font());
            if (m_globe) paintGlobe(b, Part::Bottom);
            else paintFlat(b, Part::Bottom);
            if (!m_scope.isEmpty()) paintScope(b);
        }
        {
            QPainter t(&m_layerTop);
            t.setRenderHint(QPainter::Antialiasing, true);
            t.setFont(font());
            if (m_globe) paintGlobe(t, Part::Top);
            else paintFlat(t, Part::Top);
        }
        m_layerKey = key;
        m_sceneDirty = false;
    }

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.drawPixmap(0, 0, m_layerBottom);
    if (overlay) { p.save(); overlay(p); p.restore(); }
    if (m_hoverState >= 0 || m_hoverCountry >= 0) {
        if (m_globe) paintGlobe(p, Part::Hover);
        else paintFlat(p, Part::Hover);
    }
    p.drawPixmap(0, 0, m_layerTop);
    if (overlayTop) { p.save(); overlayTop(p); p.restore(); }

    // Etiqueta do hover (nome do que está sob o cursor).
    const QString name = hoverLabel ? hoverLabel(m_hoverState, m_hoverCountry) : hoverName();
    if (!name.isEmpty()) {
        QFont tf = font();
        tf.setPointSize(9);
        tf.setBold(true);
        p.setFont(tf);
        const QRectF box = tooltipBox(name);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(18, 18, 20, 215));
        p.drawRoundedRect(box, 5, 5);
        p.setPen(QColor(0xff, 0xff, 0xff));
        p.drawText(box, Qt::AlignCenter, name);
    }
}

void MapView::paintFlat(QPainter& p, Part part)
{
    const bool tex = m_textured;
    const QColor appBg(Theme::appBackground());
    const QColor textP(Theme::textPrimary());
    // Texturizado: esquema físico próprio (independe do tema). Simples: tema.
    const QColor water      = tex ? QColor(0x16, 0x33, 0x60) : appBg;
    const QColor stroke     = tex ? QColor(0x3c, 0x3c, 0x3c) : mix(appBg, textP, 0.92);
    const QColor capitalDot = tex ? QColor(0xb0, 0x3a, 0x2e) : QColor(Theme::accentDefault());
    const QColor cityDot     = tex ? QColor(0x55, 0x55, 0x55) : QColor(Theme::textMuted());
    const QColor stateCapDot = tex ? QColor(0x22, 0x22, 0x22) : QColor(Theme::textBright());
    // Etiqueta de mapa físico: texto claro com contorno escuro lê melhor sobre o
    // terreno verde/colorido do que texto escuro com halo branco.
    const QColor labelColor  = tex ? QColor(0xf2, 0xf2, 0xf2) : textP;
    const QColor bigLabel    = tex ? QColor(0xff, 0xff, 0xff) : QColor(Theme::textBright());
    const QColor haloColor   = tex ? QColor(0x10, 0x10, 0x10) : water;
    const QColor stateStroke = tex ? QColor(0x5a, 0x5a, 0x5a) : mix(appBg, textP, 0.74);
    const GeoData& geo = GeoData::instance();
    const GeoCache& gc = geoCache();

    // Contorno completo (8 direções) pra o nome se destacar do terreno em
    // qualquer cor — a cruz de 4 deixava cantos vazando e baixo contraste.
    static const QPointF kHaloOff[] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
    };
    auto haloText = [&](const QPointF& at, const QString& t, const QColor& fg) {
        p.setPen(haloColor);
        for (const QPointF& o : kHaloOff) p.drawText(at + o, t);
        p.setPen(fg);
        p.drawText(at, t);
    };
    const QRect view = rect().adjusted(-40, -40, 40, 40);
    const QRectF clipR = QRectF(rect()).adjusted(-8, -8, 8, 8);

    // Nível de detalhe pela razão de zoom em relação ao enquadramento.
    const double r = (m_fitScale > 0.0) ? m_scale / m_fitScale : 1.0;
    const bool lvlContinents = r < 2.0;
    const bool lvlCountries  = (r >= 2.0 && r < 4.5);
    const bool lvlStates     = (r >= 4.5 && r < 9.0);

    auto boundsOnScreen = [&](const QRectF& geo) {
        const QPointF a = project(geo.left(), geo.top());
        const QPointF b = project(geo.right(), geo.bottom());
        return QRectF(a, b).normalized();
    };
    // Anel na tela: descarta o que está fora e recorta o que passa muito da
    // borda (com zoom, um país vira um polígono de milhares de pixels).
    auto ringScreen = [&](const RingGeo& g, const QPolygonF& ring, QPolygonF& out) {
        const QRectF sb = boundsOnScreen(g.ll);
        if (!sb.intersects(clipR)) return false;
        out.clear();
        out.reserve(ring.size());
        for (const QPointF& pt : ring) out << project(pt.x(), pt.y());
        if (!clipR.contains(sb)) out = clipToRect(out, clipR);
        return out.size() >= 3;
    };

    if (part == Part::Bottom && tex && earth::available()) {
        // A Terra pintada esticada no retângulo; por cima, as fronteiras e os estados
        p.drawImage(QPointF(0, 0), earthImage(r));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(18, 18, 16, 140), 1.0));
        QPolygonF screen;
        for (int ci = 0; ci < geo.countries().size(); ++ci) {
            const GeoData::Country& c = geo.countries().at(ci);
            for (int ri = 0; ri < c.rings.size(); ++ri)
                if (ringScreen(gc.countries.at(ci).at(ri), c.rings.at(ri), screen))
                    p.drawPolygon(screen);
        }
        if (r >= 3.0) {
            QPen statePen(QColor(25, 25, 22, 153), 1.0, Qt::DashLine);
            statePen.setDashPattern({3.0, 2.5});
            p.setPen(statePen);
            for (int si = 0; si < geo.states().size(); ++si) {
                const GeoData::State& st = geo.states().at(si);
                if (!boundsOnScreen(st.bounds).intersects(view)) continue;
                for (int ri = 0; ri < st.rings.size(); ++ri)
                    if (ringScreen(gc.states.at(si).at(ri), st.rings.at(ri), screen))
                        p.drawPolygon(screen);
            }
        }
        return;
    }
    if (part == Part::Bottom) {
        p.fillRect(rect(), water);

        // Terra colorida por faixa climática (gradiente latitudinal) + fronteiras.
        // A projeção é linear na latitude, então um gradiente vertical em coords de
        // tela já corresponde às faixas de clima — países grandes mostram a variação.
        QBrush landBrush;
        if (tex) {
            const double yTop = project(0.0, 90.0).y();
            const double yBot = project(0.0, -90.0).y();
            QLinearGradient climate(QPointF(0, yTop), QPointF(0, yBot));
            auto fr = [](double lat) { return (90.0 - lat) / 180.0; };
            for (double lat = 90.0; lat >= -90.0; lat -= 10.0)
                climate.setColorAt(fr(lat), climateColor(lat));
            landBrush = QBrush(climate);
        } else {
            landBrush = mix(appBg, textP, 0.26); // terra única do tema
        }
        p.setBrush(landBrush);
        p.setPen(QPen(stroke, 1.4));
        QPolygonF screen;
        for (int ci = 0; ci < geo.countries().size(); ++ci) {
            const GeoData::Country& c = geo.countries().at(ci);
            for (int ri = 0; ri < c.rings.size(); ++ri)
                if (ringScreen(gc.countries.at(ci).at(ri), c.rings.at(ri), screen))
                    p.drawPolygon(screen);
        }

        // Divisões internas (estados): contorno TRACEJADO — destaca-se da borda do
        // país e fica nítido. Aparecem já num zoom moderado.
        if (r >= 3.0) {
            p.setBrush(Qt::NoBrush);
            QPen statePen(stateStroke, 1.3, Qt::DashLine);
            statePen.setDashPattern({3.0, 2.5}); // tracejado denso, bem visível
            p.setPen(statePen);
            for (int si = 0; si < geo.states().size(); ++si) {
                const GeoData::State& st = geo.states().at(si);
                if (!boundsOnScreen(st.bounds).intersects(view)) continue;
                for (int ri = 0; ri < st.rings.size(); ++ri)
                    if (ringScreen(gc.states.at(si).at(ri), st.rings.at(ri), screen))
                        p.drawPolygon(screen);
            }
        }
        return;
    }

    if (part == Part::Hover) {
        // Destaque do hover (estado em zoom, senão país sob o cursor).
        auto drawHi = [&](const QVector<QPolygonF>& rings, const QVector<RingGeo>& gs) {
            p.setBrush(QColor(255, 255, 255, 48));
            p.setPen(QPen(QColor(Theme::accentDefault()), 2.0));
            QPolygonF sc;
            for (int i = 0; i < rings.size() && i < gs.size(); ++i)
                if (ringScreen(gs.at(i), rings.at(i), sc)) p.drawPolygon(sc);
        };
        if (m_hoverState >= 0 && m_hoverState < geo.states().size())
            drawHi(geo.states().at(m_hoverState).rings, gc.states.at(m_hoverState));
        else if (m_hoverCountry >= 0 && m_hoverCountry < geo.countries().size())
            drawHi(geo.countries().at(m_hoverCountry).rings, gc.countries.at(m_hoverCountry));
        return;
    }

    // ── Part::Top ──
    // Cidades/municípios: surgem por população conforme o zoom (capitais têm
    // prioridade). Quanto mais perto, menor a cidade que aparece.
    {
        const qint64 thr =
              (r < 2.0)  ? Q_INT64_C(9000000000)
            : (r < 4.5)  ? Q_INT64_C(3000000)
            : (r < 9.0)  ? Q_INT64_C(700000)
            : (r < 16.0) ? Q_INT64_C(150000)
            : (r < 28.0) ? Q_INT64_C(30000)
                         : Q_INT64_C(0);
        const bool cityLabels = r >= 6.0;

        // Coleta as visíveis (filtro + culling).
        struct Vis { QPointF s; const GeoData::Place* p; };
        QVector<Vis> vis;
        const QVector<GeoData::Place>& places = geo.places();
        for (int i : visiblePlaces(r, thr)) {
            const GeoData::Place& place = places.at(i);
            const QPointF s = project(place.lon, place.lat);
            if (!view.contains(s.toPoint())) continue;
            vis.append({ s, &place });
        }

        // Pontos de todas as visíveis.
        for (const Vis& v : vis) {
            p.setPen(Qt::NoPen);
            if (v.p->isCapital()) {
                p.setBrush(capitalDot);
                p.drawEllipse(v.s, 3.5, 3.5);
            } else if (v.p->isStateCapital()) {
                p.setBrush(stateCapDot);
                p.drawEllipse(v.s, 2.8, 2.8);
            } else {
                p.setBrush(cityDot);
                p.drawEllipse(v.s, 2.0, 2.0);
            }
        }

        // Rótulos com anti-sobreposição: prioriza capitais e maiores; só escreve
        // o nome se não colidir com um já escrito.
        if (cityLabels) {
            auto importance = [](const GeoData::Place* pl) -> qint64 {
                qint64 k = pl->population;
                if (pl->isCapital())           k += Q_INT64_C(1000000000000);
                else if (pl->isStateCapital()) k += Q_INT64_C(1000000000);
                return k;
            };
            std::stable_sort(vis.begin(), vis.end(), [&](const Vis& a, const Vis& b) {
                return importance(a.p) > importance(b.p);
            });
            QFont cf = font();
            cf.setPointSize(8);
            QFont cfBold = cf;
            cfBold.setPointSize(9);
            cfBold.setBold(true);
            p.setFont(cf);
            const QFontMetrics fm(cf);
            QVector<QRectF> occupied;
            occupied.reserve(256);
            if (labelReserve) occupied += labelReserve();
            for (const Vis& v : vis) {
                const QString& nm = v.p->name;
                if (skipLabel && skipLabel(2, int(v.p - geo.places().constData()))) continue;
                const QRectF lr(v.s.x() + 6, v.s.y() - fm.height() + 4,
                                fm.horizontalAdvance(nm) + 5, fm.height());
                bool collide = false;
                for (const QRectF& o : occupied)
                    if (o.intersects(lr)) { collide = true; break; }
                if (collide) continue;
                occupied.append(lr);
                m_cityHits.append({ int(v.p - geo.places().constData()), QRectF(v.s - QPointF(6, 6), QSizeF(12, 12)) });
                p.setFont(v.p->isCapital() ? cfBold : cf);
                haloText(v.s + QPointF(6, 4), nm, v.p->isCapital() ? bigLabel : labelColor);
            }
        }
    }

    // Rótulos de região (continente / país / estado).
    QFont f = font();
    if (lvlContinents) {
        f.setPointSize(13);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        for (const Continent& c : kContinents) {
            const QPointF s = project(c.lon, c.lat);
            if (!view.contains(s.toPoint())) continue;
            const QString name = QObject::tr(c.name);
            haloText(s - QPointF(fm.horizontalAdvance(name) / 2.0, 0), name, bigLabel);
        }
    } else if (lvlCountries) {
        f.setPointSize(9);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        // Ponto do rótulo: LABEL_X/Y do Natural Earth (sempre dentro do país,
        // trata o antimeridiano); fallback no centro do bounding box.
        auto labelPos = [](const GeoData::Country& c) {
            if (c.labelLon != 0.0 || c.labelLat != 0.0)
                return QPointF(c.labelLon, c.labelLat);
            return c.bounds.center();
        };
        // Maiores primeiro têm prioridade na anti-sobreposição.
        QVector<const GeoData::Country*> cands;
        for (const GeoData::Country& c : geo.countries()) {
            if (!view.contains(project(labelPos(c).x(), labelPos(c).y()).toPoint())) continue;
            cands.append(&c);
        }
        std::sort(cands.begin(), cands.end(), [](const GeoData::Country* a, const GeoData::Country* b) {
            return a->bounds.width() * a->bounds.height() > b->bounds.width() * b->bounds.height();
        });
        QVector<QRectF> occ;
        for (const GeoData::Country* c : cands) {
            if (skipLabel && skipLabel(0, int(c - geo.countries().constData()))) continue;
            const QPointF s = project(labelPos(*c).x(), labelPos(*c).y());
            const QPointF at = s - QPointF(fm.horizontalAdvance(c->name) / 2.0, 0);
            const QRectF lr(at.x(), at.y() - fm.height() + 4,
                            fm.horizontalAdvance(c->name) + 4, fm.height());
            bool col = false;
            for (const QRectF& o : occ) if (o.intersects(lr)) { col = true; break; }
            if (col) continue;
            occ.append(lr);
            haloText(at, c->name, bigLabel);
        }
    } else if (lvlStates) {
        f.setPointSize(8);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        for (const GeoData::State& st : geo.states()) {
            if (skipLabel && skipLabel(1, int(&st - geo.states().constData()))) continue;
            if (st.bounds.width() * m_scale < 45.0) continue;
            const QPointF s = project(st.bounds.center().x(), st.bounds.center().y());
            if (!view.contains(s.toPoint())) continue;
            haloText(s - QPointF(fm.horizontalAdvance(st.name) / 2.0, 0), st.name, labelColor);
        }
    }

    // Régua: marcadores e linha entre os dois pontos.
    if (m_ruler && m_rulerCount >= 1) {
        const QColor rc(Theme::accentDefault());
        const QPointF a = project(m_rulerA.x(), m_rulerA.y());
        p.setPen(Qt::NoPen);
        p.setBrush(rc);
        p.drawEllipse(a, 4.0, 4.0);
        if (m_rulerCount == 2) {
            const QPointF b = project(m_rulerB.x(), m_rulerB.y());
            p.drawEllipse(b, 4.0, 4.0);
            QPen lp(rc, 1.6, Qt::DashLine);
            p.setPen(lp);
            p.setBrush(Qt::NoBrush);
            p.drawLine(a, b);
        }
    }

    // Pins de referência do projeto (sempre por cima).
    if (m_pins) {
        QFont pf = font();
        pf.setPointSize(9);
        pf.setBold(true);
        p.setFont(pf);
        const QColor pinColor(Theme::accentDefault());
        for (const MapPinsStore::Pin& pin : m_pins->pins()) {
            const QPointF s = project(pin.lon, pin.lat);
            if (!view.contains(s.toPoint())) continue;
            // Gota: círculo com um vértice apontando pra baixo.
            p.setPen(QPen(water, 1.0));
            paintKbRing(p, pin.id, s);
            p.setPen(QPen(water, 1.0));
            p.setBrush(pinColor);
            p.drawEllipse(s + QPointF(0, -6), 6.0, 6.0);
            QPolygonF tip;
            tip << s + QPointF(-3.5, -3) << s + QPointF(3.5, -3) << s;
            p.drawPolygon(tip);
            p.setPen(Qt::NoPen);
            p.setBrush(water);
            p.drawEllipse(s + QPointF(0, -6), 2.0, 2.0);
            if (!pin.label.isEmpty())
                haloText(s + QPointF(9, -4), pin.label, bigLabel);
        }
    }
}

void MapView::paintGlobe(QPainter& p, Part part)
{
    p.setRenderHint(QPainter::SmoothPixmapTransform, true); // upscale suave do relevo
    const bool tex = m_textured;
    const QColor appBg(Theme::appBackground());
    const QColor textP(Theme::textPrimary());
    const QColor space  = tex ? QColor(0x0a, 0x0f, 0x18) : mix(appBg, QColor(0, 0, 0), 0.35);
    const QColor ocean  = tex ? QColor(0x16, 0x33, 0x60) : appBg;
    const QColor land        = tex ? QColor(0x6e, 0x9a, 0x54) : mix(appBg, textP, 0.26);
    const QColor stroke      = tex ? QColor(0x3c, 0x3c, 0x3c) : mix(appBg, textP, 0.92);
    const QColor stateStroke = tex ? QColor(0x5a, 0x5a, 0x5a) : mix(appBg, textP, 0.74);
    const QColor capitalDot  = tex ? QColor(0xb0, 0x3a, 0x2e) : QColor(Theme::accentDefault());
    const QColor cityDot     = tex ? QColor(0x55, 0x55, 0x55) : QColor(Theme::textMuted());
    const QColor stateCapDot = tex ? QColor(0x22, 0x22, 0x22) : QColor(Theme::textBright());
    const QColor labelColor  = tex ? QColor(0xf2, 0xf2, 0xf2) : textP;
    const QColor bigLabel    = tex ? QColor(0xff, 0xff, 0xff) : QColor(Theme::textBright());
    const QColor haloColor   = tex ? QColor(0x10, 0x10, 0x10) : ocean;
    const QColor pinColor(Theme::accentDefault());

    const QPointF cen(width() / 2.0, height() / 2.0);
    const double R = globeRadius();
    const GeoData& geo = GeoData::instance();
    const GeoCache& gc = geoCache();

    // Recorta cada anel contra o hemisfério visível (plano z=0 da câmera) e
    // projeta. Grampear os vértices "de trás" na borda criava leques/triângulos
    // gigantes; o recorte de verdade segue a silhueta do globo, sem fragmentos.
    struct V3 { double x, y, z; };
    const double D = kPi / 180.0;
    const double la0 = m_globeLat0 * D;
    const double sLa0 = std::sin(la0), cLa0 = std::cos(la0);
    const double lo0 = m_globeLon0 * D;
    const double cLo0 = std::cos(lo0), sLo0 = std::sin(lo0);
    auto to3D = [&](const QPointF& ll) -> V3 {
        const double la = ll.y() * D, lo = (ll.x() - m_globeLon0) * D;
        const double cLa = std::cos(la), sLa = std::sin(la), cLo = std::cos(lo);
        return V3{ cLa * std::sin(lo),                       // x = direita na tela
                   cLa0 * sLa - sLa0 * cLa * cLo,            // y = cima na tela
                   sLa0 * sLa + cLa0 * cLa * cLo };          // z = em direção à câmera
    };
    // O mesmo giro do to3D, mas a partir do ponto já pronto na esfera (cache).
    auto rot = [&](const E3& e) -> V3 {
        const double C = e.x * cLo0 + e.y * sLo0; // cos(lat)·cos(lon - lon0)
        const double S = e.y * cLo0 - e.x * sLo0; // cos(lat)·sin(lon - lon0)
        return V3{ S, cLa0 * e.z - sLa0 * C, sLa0 * e.z + cLa0 * C };
    };
    auto toScreen = [&](const V3& v) {
        return QPointF(cen.x() + R * v.x, cen.y() - R * v.y);
    };
    const QRectF clipR = QRectF(rect()).adjusted(-8, -8, 8, 8);
    // Descarta de cara o anel atrás do globo ou fora da tela: a projeção de
    // qualquer vértice fica a no máximo R·corda do centro projetado.
    auto ringVisible = [&](const RingGeo& g) {
        const V3 c = rot(g.c);
        if (c.z + g.chord < 0.0) return false; // todo atrás do globo
        const QPointF sc = toScreen(c);
        const double rad = R * g.chord + 4.0;
        return QRectF(sc.x() - rad, sc.y() - rad, 2.0 * rad, 2.0 * rad).intersects(clipR);
    };
    QVector<V3> in;
    // requireFront: o anel só conta se estiver todo no hemisfério visível —
    // evita cordas feias na borda ao traçar contornos (estados) sem preenchimento.
    auto ringToPoly = [&](const RingGeo& g, bool requireFront) {
        QPolygonF poly;
        if (!ringVisible(g)) return poly;
        const int n = g.v.size();
        if (n == 0) return poly;
        in.resize(n);
        bool allFront = true;
        for (int i = 0; i < n; ++i) {
            in[i] = rot(g.v.at(i));
            if (in[i].z < 0.0) allFront = false;
        }
        if (requireFront && !allFront) return poly;
        poly.reserve(n + 8);
        // Sutherland-Hodgman contra z >= 0; o cruzamento do horizonte é
        // reprojetado na borda do disco (normalizado pra cair na circunferência).
        for (int i = 0; i < n; ++i) {
            const V3& A = in[i];
            const V3& B = in[(i + 1) % n];
            const bool aIn = A.z >= 0.0, bIn = B.z >= 0.0;
            if (aIn) poly << toScreen(A);
            if (aIn != bIn) {
                const double t = A.z / (A.z - B.z);
                V3 I{ A.x + (B.x - A.x) * t, A.y + (B.y - A.y) * t, 0.0 };
                const double l = std::hypot(I.x, I.y);
                if (l > 1e-9) { I.x /= l; I.y /= l; }
                poly << toScreen(I);
            }
        }
        if (poly.size() >= 3 && !clipR.contains(poly.boundingRect()))
            poly = clipToRect(poly, clipR);
        return poly;
    };
    static const QPointF kHaloOff[] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
    };
    auto haloText = [&](const QPointF& at, const QString& t, const QColor& fg) {
        p.setPen(haloColor);
        for (const QPointF& o : kHaloOff) p.drawText(at + o, t);
        p.setPen(fg); p.drawText(at, t);
    };

    const double r = globeDetailRatio();
    const bool lvlContinents = r < 2.0;
    const bool lvlCountries  = (r >= 2.0 && r < 4.5);
    const bool lvlStates     = (r >= 4.5 && r < 9.0);
    const double pxPerDeg = R * kPi / 180.0;

    // Recorte no disco. Com zoom o disco cobre a janela inteira e o recorte não
    // muda nada, então nem liga (recorte por caminho é caro).
    const bool discCovers = std::hypot(width() / 2.0, height() / 2.0) < R - 1.0;
    auto clipDisc = [&] {
        if (discCovers) return;
        QPainterPath clip;
        clip.addEllipse(cen, R, R);
        p.setClipPath(clip);
    };

    if (part == Part::Bottom) {
        p.fillRect(rect(), space);

        // Estrelas de fundo (só texturizado): posições determinísticas por hash pra
        // não tremularem entre frames. Ficam atrás do disco, que é opaco.
        if (tex && !discCovers) {
            auto hash = [](quint32 n) {
                n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4;
                n *= 0x27d4eb2du; n ^= n >> 15; return n;
            };
            const int W = width(), H = height();
            const int count = qMax(60, (W * H) / 7000);
            p.setPen(Qt::NoPen);
            for (int i = 0; i < count; ++i) {
                const quint32 h1 = hash(quint32(i) * 2654435761u);
                const quint32 h2 = hash(h1 ^ 0x9e3779b9u);
                const double sx = double(h1 % 100000) / 100000.0 * W;
                const double sy = double(h2 % 100000) / 100000.0 * H;
                const double br = double(hash(h2) % 100) / 100.0;
                const double rad = (br > 0.92) ? 1.5 : (br > 0.7 ? 1.0 : 0.6);
                p.setBrush(QColor(255, 255, 255, int(40 + br * 160)));
                p.drawEllipse(QPointF(sx, sy), rad, rad);
            }
        }

        // A Terra pintada (Lab "Mundo real", 14/12): o planeta inteiro sai da textura, com a luz do sol.
        // Por cima, só as fronteiras: a terra já vem pintada.
        if (tex && earth::available()) {
            p.drawImage(QPointF(0, 0), earthImage(globeDetailRatio()));
            clipDisc();
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(18, 18, 16, 140), 1.0));
            for (const QVector<RingGeo>& rings : gc.countries)
                for (const RingGeo& g : rings) {
                    const QPolygonF sp = ringToPoly(g, false);
                    if (sp.size() >= 3) p.drawPolygon(sp);
                }
            if (r >= 3.0) {
                QPen statePen(QColor(25, 25, 22, 153), 1.0, Qt::DashLine);
                statePen.setDashPattern({3.0, 2.5});
                p.setPen(statePen);
                for (const QVector<RingGeo>& rings : gc.states)
                    for (const RingGeo& g : rings) {
                        const QPolygonF sp = ringToPoly(g, true);
                        if (sp.size() >= 2) p.drawPolygon(sp);
                    }
            }
            p.setClipping(false);
            return;
        }

        p.setPen(QPen(mix(ocean, QColor(0, 0, 0), 0.4), 1.5));
        p.setBrush(ocean);
        if (discCovers) p.fillRect(rect(), ocean);
        else p.drawEllipse(cen, R, R);

        clipDisc();

        // Oceano com profundidade: cor por distância à costa (raso turquesa -> fundo
        // azul-marinho), projetada sobre o disco. A terra é transparente na textura,
        // então só pinta o mar; a terra vetorial vem por cima logo abaixo.
        if (tex) {
            buildGlobeShade(); // gera relevo (m_globeShade) e oceano (m_globeOcean)
            if (!m_globeOcean.isNull())
                p.drawImage(rect(), m_globeOcean); // escala da meia-res pra tela cheia
        }

        // Terra: gradiente climático contínuo (textura) ou cor única do tema. Um único
        // brush pra todos os países evita o "mosaico" de cores que surgia ao colorir
        // cada anel sozinho (arquipélagos e países pequenos viravam quadradinhos
        // coloridos, e continentes grandes ficavam chapados).
        QBrush landBrush = land;
        if (tex) {
            // Faixas posicionadas pela projeção do meridiano central, pra acompanharem
            // a curvatura da esfera (gelo nos polos -> verde no equador).
            auto yOf = [&](double lat) {
                bool v;
                return projectGlobe(m_globeLon0, lat, &v).y();
            };
            const double yN = yOf(90.0), yS = yOf(-90.0);
            const double span = yS - yN;
            QLinearGradient g(QPointF(0, yN), QPointF(0, yS));
            double lastT = -1.0;
            for (double lat = 90.0; lat >= -90.0; lat -= 15.0) {
                const double t = (span != 0.0)
                    ? std::clamp((yOf(lat) - yN) / span, 0.0, 1.0) : 0.0;
                if (t <= lastT) continue; // pula faixas que "voltam" no polo de trás
                g.setColorAt(t, climateColor(lat));
                lastT = t;
            }
            landBrush = QBrush(g);
        }
        QPainterPath landPath; // contorno da terra, pra recortar as manchas de cor
        p.setBrush(landBrush);
        p.setPen(QPen(stroke, 1.0));
        for (const QVector<RingGeo>& rings : gc.countries)
            for (const RingGeo& g : rings) {
                const QPolygonF sp = ringToPoly(g, false);
                if (sp.size() < 3) continue;
                p.drawPolygon(sp);
                if (tex) {
                    const QRectF bb = sp.boundingRect();
                    if (bb.width() * bb.height() > 60.0) landPath.addPolygon(sp);
                }
            }

        // Variação de cor do terreno: manchas orgânicas (verde escuro/claro, bege,
        // marrom) sobre o gradiente base, recortadas à terra. Acompanham a rotação e
        // ficam visíveis em qualquer zoom (não desbotam como as nuvens).
        if (tex && !landPath.isEmpty()) {
            static const QColor kTerr[] = {
                QColor(0x3b, 0x55, 0x2e), QColor(0x9c, 0xb2, 0x66),
                QColor(0xbe, 0xa2, 0x62), QColor(0x84, 0x64, 0x3c),
                QColor(0x6d, 0x7e, 0x3a), QColor(0x53, 0x73, 0x3e),
                QColor(0xcb, 0xb6, 0x80), QColor(0x6f, 0x4f, 0x33),
            };
            const int nTerr = int(std::size(kTerr));
            quint32 ss = 0x9e3779b1u;
            auto rs = [&]() {
                ss = ss * 1664525u + 1013904223u;
                return double(ss >> 8) / double(0x01000000u);
            };
            p.save();
            p.setClipPath(landPath, Qt::IntersectClip);
            p.setPen(Qt::NoPen);
            const int splotches = 90;
            for (int s = 0; s < splotches; ++s) {
                const double slat = -78.0 + rs() * 156.0;
                const double slon = -180.0 + rs() * 360.0;
                const int ci = int(rs() * nTerr) % nTerr;
                const double sa = 0.16 + rs() * 0.26;
                const double rr = rs();
                const double fl = 0.55 + rs() * 0.5;
                const V3 cn = to3D(QPointF(slon, slat));
                if (cn.z <= 0.05) continue; // atrás do globo
                const int alpha = int(std::clamp(sa * cn.z, 0.0, 1.0) * 255);
                if (alpha < 4) continue;
                const double rpx = (5.0 + rr * 16.0) * pxPerDeg * (0.5 + 0.5 * cn.z);
                const QPointF at = toScreen(cn);
                if (!QRectF(at.x() - rpx, at.y() - rpx, 2 * rpx, 2 * rpx).intersects(clipR))
                    continue; // fora da tela
                const QColor col = kTerr[ci];
                p.save();
                p.translate(at);
                p.scale(1.0, fl);
                QRadialGradient rg(QPointF(0, 0), rpx);
                rg.setColorAt(0.0, QColor(col.red(), col.green(), col.blue(), alpha));
                rg.setColorAt(0.7, QColor(col.red(), col.green(), col.blue(), int(alpha * 0.45)));
                rg.setColorAt(1.0, QColor(col.red(), col.green(), col.blue(), 0));
                p.setBrush(rg);
                p.drawEllipse(QPointF(0, 0), rpx, rpx);
                p.restore();
            }
            p.restore();
        }

        // Relevo (hillshade do GEBCO), modo Overlay (cinza 128 = neutro): realça
        // encostas ao sol e sombreia vales. O mar já está gravado como neutro na
        // textura, então desenha no disco inteiro sem precisar recortar à terra.
        if (tex && !m_globeShade.isNull()) {
            p.save();
            p.setCompositionMode(QPainter::CompositionMode_Overlay);
            p.drawImage(rect(), m_globeShade);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            p.restore();
        }

        // Divisões internas (estados): contorno tracejado, igual ao mapa plano.
        if (r >= 3.0) {
            p.setBrush(Qt::NoBrush);
            QPen statePen(stateStroke, 1.1, Qt::DashLine);
            statePen.setDashPattern({3.0, 2.5});
            p.setPen(statePen);
            for (const QVector<RingGeo>& rings : gc.states)
                for (const RingGeo& g : rings) {
                    const QPolygonF sp = ringToPoly(g, true);
                    if (sp.size() >= 2) p.drawPolygon(sp);
                }
        }
        p.setClipping(false);
        return;
    }

    if (part == Part::Hover) {
        // Destaque do hover (estado em zoom, senão país sob o cursor). Discreto no
        // globo: leve clareamento + um fio fino, pra não brigar com a textura.
        clipDisc();
        auto drawHi = [&](const QVector<RingGeo>& rings) {
            p.setBrush(QColor(255, 255, 255, 26));
            p.setPen(QPen(QColor(255, 255, 255, 120), 1.2));
            for (const RingGeo& g : rings) {
                const QPolygonF sp = ringToPoly(g, false);
                if (sp.size() >= 3) p.drawPolygon(sp);
            }
        };
        if (m_hoverState >= 0 && m_hoverState < gc.states.size())
            drawHi(gc.states.at(m_hoverState));
        else if (m_hoverCountry >= 0 && m_hoverCountry < gc.countries.size())
            drawHi(gc.countries.at(m_hoverCountry));
        p.setClipping(false);
        return;
    }

    // ── Part::Top ──
    clipDisc();

    // ── Atmosfera, dia/noite e nuvens (planeta visto de longe) ──────────────
    // Atmosfera/dia-noite somem cedo (atmoFade); as nuvens persistem mais no
    // zoom (cloudFade), devolvendo o mapa funcional limpo só lá no detalhe.
    const double atmoFade  = std::clamp((3.0 - r) / 1.5, 0.0, 1.0);
    const double cloudFade = std::clamp((6.0 - r) / 3.5, 0.0, 1.0);
    const bool painted = tex && earth::available();
    if (painted && atmoFade > 0.01) {
        // brilho da atmosfera por fora do disco, mais forte do lado do sol (o de dentro vem na pintura)
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const double secs = now.time().msecsSinceStartOfDay() / 1000.0;
        const double sunLon = 180.0 - secs / 86400.0 * 360.0;
        const double sunLat = 23.44 * std::sin(2.0 * kPi * (now.date().dayOfYear() - 80) / 365.0);
        const V3 sun = to3D(QPointF(sunLon, sunLat));
        if (std::hypot(sun.x, sun.y) >= 1e-3) {
            p.save();
            p.setClipping(false);
            const double sunAngle = std::atan2(sun.y, sun.x) * 180.0 / kPi;
            auto rimGrad = [&](int peak) {
                QConicalGradient cg(cen, sunAngle);
                cg.setColorAt(0.00, QColor(168, 206, 255, peak));
                cg.setColorAt(0.17, QColor(168, 206, 255, int(peak * 0.3)));
                cg.setColorAt(0.50, QColor(168, 206, 255, int(peak * 0.08)));
                cg.setColorAt(0.83, QColor(168, 206, 255, int(peak * 0.3)));
                cg.setColorAt(1.00, QColor(168, 206, 255, peak));
                return cg;
            };
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QBrush(rimGrad(int(60 * atmoFade))), 7.0));
            p.drawEllipse(cen, R + 3.0, R + 3.0);
            p.setPen(QPen(QBrush(rimGrad(int(110 * atmoFade))), 2.0));
            p.drawEllipse(cen, R + 0.8, R + 0.8);
            p.restore();
        }
    }
    if (!painted && tex && (atmoFade > 0.01 || cloudFade > 0.01)) {
        // Ponto subsolar pela hora UTC atual (sol "de verdade"); usado pelo
        // dia/noite e pela iluminação das nuvens.
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const double secs = now.time().msecsSinceStartOfDay() / 1000.0;
        const double sunLon = 180.0 - secs / 86400.0 * 360.0;
        const int doy = now.date().dayOfYear();
        const double sunLat = 23.44 * std::sin(2.0 * kPi * (doy - 80) / 365.0);
        const V3 sun = to3D(QPointF(sunLon, sunLat));

        if (atmoFade > 0.01) {
            // Volume esférico: leve escurecimento na borda do disco.
            QRadialGradient sphere(cen, R);
            sphere.setColorAt(0.0,  QColor(0, 0, 0, 0));
            sphere.setColorAt(0.78, QColor(0, 0, 0, 0));
            sphere.setColorAt(1.0,  QColor(0, 0, 0, int(70 * atmoFade)));
            p.setPen(Qt::NoPen);
            p.setBrush(sphere);
            p.drawEllipse(cen, R, R);

            // Dia/noite.
            const QColor night(2, 6, 18, int(205 * atmoFade));
            const double dl = std::hypot(sun.x, sun.y);
            if (dl < 1e-3) {
                if (sun.z < 0) { p.setBrush(night); p.drawEllipse(cen, R, R); }
            } else {
                const QPointF dir(sun.x / dl, -sun.y / dl); // lado iluminado
                const QPointF bright = cen + dir * R;
                const QPointF dark   = cen - dir * R;
                const double term = std::clamp(0.5 + sun.z * 0.5, 0.06, 0.94);
                const QColor clear(night.red(), night.green(), night.blue(), 0);
                QLinearGradient g(bright, dark);
                g.setColorAt(0.0, clear);
                g.setColorAt(std::clamp(term - 0.14, 0.0, 1.0), clear);
                g.setColorAt(std::clamp(term + 0.16, 0.0, 1.0), night);
                g.setColorAt(1.0, night);
                p.setBrush(g);
                p.drawEllipse(cen, R, R);
            }

            // Brilho atmosférico (rim light) na borda do disco, concentrado na
            // direção do sol — passa por fora do disco, então sem o recorte.
            if (dl >= 1e-3) {
                p.save();
                p.setClipping(false);
                const double sunAngle = std::atan2(sun.y, sun.x) * 180.0 / kPi;
                auto rimGrad = [&](int peak) {
                    QConicalGradient cg(cen, sunAngle);
                    cg.setColorAt(0.00, QColor(168, 206, 255, peak));
                    cg.setColorAt(0.17, QColor(168, 206, 255, int(peak * 0.22)));
                    cg.setColorAt(0.50, QColor(168, 206, 255, 0));
                    cg.setColorAt(0.83, QColor(168, 206, 255, int(peak * 0.22)));
                    cg.setColorAt(1.00, QColor(168, 206, 255, peak));
                    return cg;
                };
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QBrush(rimGrad(int(70 * atmoFade))), 7.0));   // glow externo
                p.drawEllipse(cen, R + 1.5, R + 1.5);
                p.setPen(QPen(QBrush(rimGrad(int(185 * atmoFade))), 2.2));  // núcleo
                p.drawEllipse(cen, R, R);
                p.restore();
            }
        }

        // Nuvens: clusters de blobs achatados (estratiformes), portadas do
        // MapClouds do Mira 1. Geradas em lon/lat (giram com a Terra), desbotam
        // na borda (z), no lado noturno (iluminação) e ao dar zoom (cloudFade).
        if (cloudFade > 0.01) {
            quint32 seed = 0x1234567u;
            auto rnd = [&]() {
                seed = seed * 1664525u + 1013904223u;
                return double(seed >> 8) / double(0x01000000u);
            };
            const int clusters = 30;
            for (int c = 0; c < clusters; ++c) {
                const double clat = -68.0 + rnd() * 136.0;
                const double clon = -180.0 + rnd() * 360.0;
                const double baseA = 0.24 + rnd() * 0.42;       // opacidade variada
                const int blobs = 5 + int(rnd() * 7);
                const double clSize = 0.65 + rnd() * 1.5;       // tamanho do cluster
                const double flat = 0.4 + rnd() * 0.35;         // achatamento
                const double cosLat = std::max(0.2, std::cos(clat * kPi / 180.0));
                for (int b = 0; b < blobs; ++b) {
                    // Consome todos os rnd() antes de qualquer 'continue', pra a
                    // sequência (e as nuvens) não mudarem ao girar o globo.
                    const double dlon = (b == 0 ? 0.0 : (rnd() - 0.5) * 42.0);
                    const double dlat = (rnd() - 0.5) * 11.0;
                    const double rr   = rnd();
                    const V3 cn = to3D(QPointF(clon + dlon / cosLat, clat + dlat));
                    if (cn.z <= 0.05) continue; // atrás do globo
                    const double illum = cn.x * sun.x + cn.y * sun.y + cn.z * sun.z;
                    const double dayF = std::clamp(illum * 1.4 + 0.35, 0.0, 1.0);
                    const double a = baseA * cn.z * cloudFade * dayF;
                    if (a < 0.02) continue;
                    const double rpx = (3.0 + rr * 9.0) * clSize * pxPerDeg
                                     * (0.55 + 0.45 * cn.z);
                    const QPointF at = toScreen(cn);
                    if (!QRectF(at.x() - rpx, at.y() - rpx, 2 * rpx, 2 * rpx).intersects(clipR))
                        continue; // fora da tela
                    p.save();
                    p.translate(at);
                    p.scale(1.0, flat);
                    QRadialGradient rg(QPointF(0, 0), rpx);
                    rg.setColorAt(0.0,  QColor(246, 244, 238, int(std::min(255.0, 235 * a))));
                    rg.setColorAt(0.55, QColor(246, 244, 238, int(160 * a)));
                    rg.setColorAt(1.0,  QColor(246, 244, 238, 0));
                    p.setPen(Qt::NoPen);
                    p.setBrush(rg);
                    p.drawEllipse(QPointF(0, 0), rpx, rpx);
                    p.restore();
                }
            }
        }
    }

    p.setClipping(false);

    // Cidades/municípios: surgem por população conforme o zoom (capitais primeiro).
    {
        const qint64 thr =
              (r < 2.0)  ? Q_INT64_C(9000000000)
            : (r < 4.5)  ? Q_INT64_C(3000000)
            : (r < 9.0)  ? Q_INT64_C(700000)
            : (r < 16.0) ? Q_INT64_C(150000)
            : (r < 28.0) ? Q_INT64_C(30000)
                         : Q_INT64_C(0);
        const bool cityLabels = r >= 6.0;
        const QRectF viewF = QRectF(rect()).adjusted(-40, -40, 40, 40);

        struct Vis { QPointF s; const GeoData::Place* p; };
        QVector<Vis> vis;
        const QVector<GeoData::Place>& places = geo.places();
        for (int i : visiblePlaces(r, thr)) {
            const V3 v = rot(gc.places.at(i));
            if (v.z < 0.0) continue; // lado de trás do globo
            const QPointF s = toScreen(v);
            if (!viewF.contains(s)) continue;
            vis.append({ s, &places.at(i) });
        }

        for (const Vis& v : vis) {
            p.setPen(Qt::NoPen);
            if (v.p->isCapital()) {
                p.setBrush(capitalDot);
                p.drawEllipse(v.s, 3.5, 3.5);
            } else if (v.p->isStateCapital()) {
                p.setBrush(stateCapDot);
                p.drawEllipse(v.s, 2.8, 2.8);
            } else {
                p.setBrush(cityDot);
                p.drawEllipse(v.s, 2.0, 2.0);
            }
        }

        if (cityLabels) {
            auto importance = [](const GeoData::Place* pl) -> qint64 {
                qint64 k = pl->population;
                if (pl->isCapital())           k += Q_INT64_C(1000000000000);
                else if (pl->isStateCapital()) k += Q_INT64_C(1000000000);
                return k;
            };
            std::stable_sort(vis.begin(), vis.end(), [&](const Vis& a, const Vis& b) {
                return importance(a.p) > importance(b.p);
            });
            QFont cf = font();
            cf.setPointSize(8);
            QFont cfBold = cf;
            cfBold.setPointSize(9);
            cfBold.setBold(true);
            p.setFont(cf);
            const QFontMetrics fm(cf);
            QVector<QRectF> occupied;
            occupied.reserve(256);
            if (labelReserve) occupied += labelReserve();
            for (const Vis& v : vis) {
                const QString& nm = v.p->name;
                if (skipLabel && skipLabel(2, int(v.p - geo.places().constData()))) continue;
                const QRectF lr(v.s.x() + 6, v.s.y() - fm.height() + 4,
                                fm.horizontalAdvance(nm) + 5, fm.height());
                bool collide = false;
                for (const QRectF& o : occupied)
                    if (o.intersects(lr)) { collide = true; break; }
                if (collide) continue;
                occupied.append(lr);
                m_cityHits.append({ int(v.p - geo.places().constData()), QRectF(v.s - QPointF(6, 6), QSizeF(12, 12)) });
                p.setFont(v.p->isCapital() ? cfBold : cf);
                haloText(v.s + QPointF(6, 4), nm, v.p->isCapital() ? bigLabel : labelColor);
            }
        }
    }

    // Rótulos de região por nível de zoom (continente -> país -> estado).
    QFont f = font();
    if (lvlContinents) {
        f.setPointSize(13);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        for (const Continent& c : kContinents) {
            bool vis;
            const QPointF s = projectGlobe(c.lon, c.lat, &vis);
            if (!vis) continue;
            const QString name = QObject::tr(c.name);
            haloText(s - QPointF(fm.horizontalAdvance(name) / 2.0, 0), name, bigLabel);
        }
    } else if (lvlCountries) {
        f.setPointSize(9);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        QVector<const GeoData::Country*> cands;
        for (const GeoData::Country& c : geo.countries()) cands.append(&c);
        std::sort(cands.begin(), cands.end(), [](const GeoData::Country* a, const GeoData::Country* b) {
            return a->bounds.width() * a->bounds.height() > b->bounds.width() * b->bounds.height();
        });
        QVector<QRectF> occ;
        for (const GeoData::Country* c : cands) {
            if (skipLabel && skipLabel(0, int(c - geo.countries().constData()))) continue;
            const double lon = (c->labelLon != 0.0 || c->labelLat != 0.0) ? c->labelLon : c->bounds.center().x();
            const double lat = (c->labelLon != 0.0 || c->labelLat != 0.0) ? c->labelLat : c->bounds.center().y();
            bool vis;
            const QPointF s = projectGlobe(lon, lat, &vis);
            if (!vis) continue;
            const QPointF at = s - QPointF(fm.horizontalAdvance(c->name) / 2.0, 0);
            const QRectF lr(at.x(), at.y() - fm.height() + 4, fm.horizontalAdvance(c->name) + 4, fm.height());
            bool col = false;
            for (const QRectF& o : occ) if (o.intersects(lr)) { col = true; break; }
            if (col) continue;
            occ.append(lr);
            haloText(at, c->name, bigLabel);
        }
    } else if (lvlStates) {
        f.setPointSize(8);
        f.setBold(true);
        p.setFont(f);
        const QFontMetrics fm(f);
        for (const GeoData::State& st : geo.states()) {
            if (skipLabel && skipLabel(1, int(&st - geo.states().constData()))) continue;
            if (st.bounds.width() * pxPerDeg < 45.0) continue;
            bool vis;
            const QPointF s = projectGlobe(st.bounds.center().x(), st.bounds.center().y(), &vis);
            if (!vis) continue;
            haloText(s - QPointF(fm.horizontalAdvance(st.name) / 2.0, 0), st.name, labelColor);
        }
    }

    if (m_pins) {
        QFont pf = font();
        pf.setPointSize(9);
        pf.setBold(true);
        p.setFont(pf);
        for (const MapPinsStore::Pin& pin : m_pins->pins()) {
            bool vis;
            const QPointF s = projectGlobe(pin.lon, pin.lat, &vis);
            if (!vis) continue;
            p.setPen(QPen(haloColor, 1.0));
            paintKbRing(p, pin.id, s);
            p.setPen(QPen(haloColor, 1.0));
            p.setBrush(pinColor);
            p.drawEllipse(s + QPointF(0, -6), 6, 6);
            QPolygonF tip;
            tip << s + QPointF(-3.5, -3) << s + QPointF(3.5, -3) << s;
            p.drawPolygon(tip);
            p.setPen(Qt::NoPen);
            p.setBrush(haloColor);
            p.drawEllipse(s + QPointF(0, -6), 2, 2);
            if (!pin.label.isEmpty()) haloText(s + QPointF(9, -4), pin.label, labelColor);
        }
    }
}

void MapView::wheelEvent(QWheelEvent* event)
{
    if (m_globe) {
        if (m_flyAnim) m_flyAnim->stop(); // zoom manual cancela o "voo"
        const double f = (event->angleDelta().y() > 0) ? 1.12 : 1.0 / 1.12;
        // Teto alto o bastante pra alcançar as cidades menores (r >= 28 no
        // globeDetailRatio, ~zoom 11), igual ao alcance do mapa plano.
        m_globeZoom = std::clamp(m_globeZoom * f, 0.6, 12.0);
        markMoving();
        update();
        if (viewChanged) viewChanged();
        return;
    }

    const double factor = (event->angleDelta().y() > 0) ? 1.15 : 1.0 / 1.15;
    const QPointF cursor = event->position();
    const QPointF worldUnder = (cursor - m_offset) / m_scale;

    double newScale = m_scale * factor;
    // Mínimo = enquadramento (sem zoom out exagerado); máximo = ~40x.
    newScale = std::clamp(newScale, m_fitScale, m_fitScale * 40.0);
    m_offset = cursor - worldUnder * newScale;
    m_scale = newScale;
    update();
    if (viewChanged) viewChanged();
}

void MapView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        if (m_flyAnim) m_flyAnim->stop(); // arrastar cancela o "voo"
        m_dragging = true;
        m_lastMouse = event->pos();
        m_pressPos = event->pos();
        setCursor(Qt::ClosedHandCursor);
    }
}

void MapView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && doubleClickHook && doubleClickHook(event->pos())) return;
    QWidget::mouseDoubleClickEvent(event);
}

void MapView::contextMenuEvent(QContextMenuEvent* event)
{
    if (contextHook && contextHook(event->pos(), event->globalPos())) { event->accept(); return; }
    QWidget::contextMenuEvent(event);
}

void MapView::mouseMoveEvent(QMouseEvent* event)
{
    if (moveHook && !m_dragging) moveHook(event->pos());
    if (m_dragging) {
        if (m_globe) {
            const double k = 0.25 / m_globeZoom;
            m_globeLon0 -= (event->pos().x() - m_lastMouse.x()) * k;
            while (m_globeLon0 > 180.0)  m_globeLon0 -= 360.0; // mantém em faixa
            while (m_globeLon0 < -180.0) m_globeLon0 += 360.0;
            m_globeLat0 = std::clamp(m_globeLat0 + (event->pos().y() - m_lastMouse.y()) * k, -89.0, 89.0);
            m_lastMouse = event->pos();
            markMoving();
            update();
        } else {
            m_offset += QPointF(event->pos() - m_lastMouse);
            m_lastMouse = event->pos();
            update();
        }
        return;
    }

    // Hover no globo: estado (em zoom) ou país sob o cursor, via projeção inversa.
    if (m_globe) {
        bool ok;
        const QPointF gl = invGlobe(QPointF(event->pos()), &ok);
        const double r = globeDetailRatio();
        const int hs = (ok && r >= 4.5) ? stateAt(gl) : -1;
        const int hc = (ok && hs < 0) ? countryAt(gl) : -1;
        setHover(hs, hc, event->pos());
        return;
    }

    // Hover ao vivo: destaca o estado (em zoom) ou o país sob o cursor.
    const QPointF ll = screenToLonLat(QPointF(event->pos()));
    const double r = (m_fitScale > 0.0) ? m_scale / m_fitScale : 1.0;
    const int hs = (r >= 4.5) ? stateAt(ll) : -1;
    const int hc = (hs < 0) ? countryAt(ll) : -1;
    setHover(hs, hc, event->pos());
}

void MapView::setHover(int state, int country, const QPoint& pos)
{
    const bool had = (m_hoverState >= 0 || m_hoverCountry >= 0);
    if (state == m_hoverState && country == m_hoverCountry) {
        // Mesmo lugar: só a etiqueta anda com o cursor, então repinta só ela.
        if (!had) return;
        const QRect before = tooltipRect();
        m_hoverPos = pos;
        update(before.united(tooltipRect()));
        return;
    }
    m_hoverState = state;
    m_hoverCountry = country;
    m_hoverPos = pos;
    update(); // o destaque mudou de país/estado (o mapa guardado é reaproveitado)
}

void MapView::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = false;
        setCursor((m_ruler || m_addPin) ? Qt::CrossCursor : Qt::OpenHandCursor);
        if ((event->pos() - m_pressPos).manhattanLength() >= 5) { if (viewChanged) viewChanged(); return; } // foi arrasto
        if (clickHook && clickHook(event->pos())) return;

        // No globo: pin existente > fixar pin > país.
        if (m_globe) {
            bool ok;
            const QPointF gl = invGlobe(QPointF(event->pos()), &ok);
            if (!ok) return;
            if (m_addPin) { emit pinRequestedAt(gl.x(), gl.y()); return; }
            if (m_pins) {
                const MapPinsStore::Pin* best = nullptr;
                double bd = 12.0;
                for (const MapPinsStore::Pin& pin : m_pins->pins()) {
                    bool vis;
                    const QPointF s = projectGlobe(pin.lon, pin.lat, &vis);
                    if (!vis) continue;
                    const double d = QLineF(s, QPointF(event->pos())).length();
                    if (d < bd) { bd = d; best = &pin; }
                }
                if (best) { emit pinClicked(best->id); return; }
            }
            // Cidade > estado > país, igual ao mapa plano.
            pickFeatureAt(gl, event->pos(), globeDetailRatio(),
                          [this](double lon, double lat, bool* vis) {
                              return projectGlobe(lon, lat, vis);
                          });
            return;
        }

        // Modo "fixar pin": clique cria um pin no ponto.
        if (m_addPin) {
            const QPointF p = screenToLonLat(QPointF(event->pos()));
            emit pinRequestedAt(p.x(), p.y());
            return;
        }

        if (!m_ruler) {
            // Pin existente tem prioridade sobre a feição geográfica.
            if (m_pins) {
                const MapPinsStore::Pin* best = nullptr;
                double bd = 12.0;
                for (const MapPinsStore::Pin& pin : m_pins->pins()) {
                    const double d = QLineF(project(pin.lon, pin.lat),
                                            QPointF(event->pos())).length();
                    if (d < bd) { bd = d; best = &pin; }
                }
                if (best) { emit pinClicked(best->id); return; }
            }
            hitTest(event->pos()); // clique normal: identifica a feição
            return;
        }

        // Modo régua: marca A, depois B, e mede.
        const QPointF ll = screenToLonLat(QPointF(event->pos()));
        if (m_rulerCount == 0 || m_rulerCount == 2) {
            m_rulerA = ll;
            m_rulerCount = 1;
            update();
        } else {
            m_rulerB = ll;
            m_rulerCount = 2;
            const double km = haversineKm(m_rulerA.y(), m_rulerA.x(), m_rulerB.y(), m_rulerB.x());
            const double dh = (utcOffsetSec(m_rulerB.x(), m_rulerB.y())
                             - utcOffsetSec(m_rulerA.x(), m_rulerA.y())) / 3600.0;
            QStringList det;
            det << tr("Distância: %1 km").arg(fmtNum(qRound64(km)));
            if (qAbs(dh) < 0.01)
                det << tr("Mesmo fuso horário");
            else
                det << tr("Diferença de fuso: %1%2 h")
                        .arg(dh > 0 ? QStringLiteral("+") : QString())
                        .arg(QString::number(dh, 'g', 3));
            emit featureClicked(tr("Medição"), tr("Régua"), det, QString());
            update();
        }
    }
}

// ---------------------------------------------------------------- leitor de tela e teclado

void MapView::paintKbRing(QPainter& p, const QString& pinId, const QPointF& s) const
{
    if (!hasFocus() || pinId != m_kbPinId) return;
    p.save();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(Theme::accentDefault()), 2, Qt::DashLine));
    p.drawEllipse(s + QPointF(0, -6), 12.0, 12.0);
    p.restore();
}

int MapView::a11yCount() const { return m_pins ? int(m_pins->pins().size()) : 0; }

QString MapView::a11yName(int i) const
{
    if (!m_pins || i < 0 || i >= m_pins->pins().size()) return {};
    const auto& pin = m_pins->pins().at(i);
    return pin.label.isEmpty() ? tr("Pin sem nome") : pin.label;
}

QString MapView::a11yDescription(int i) const
{
    if (!m_pins || i < 0 || i >= m_pins->pins().size()) return {};
    const auto& pin = m_pins->pins().at(i);
    QStringList bits;
    if (!pin.linkLabel.isEmpty()) bits << tr("Vinculado a %1").arg(pin.linkLabel);
    if (!pin.note.isEmpty()) bits << pin.note.simplified();
    return bits.join(QStringLiteral(". "));
}

QRect MapView::a11yRect(int i) const
{
    if (!m_pins || i < 0 || i >= m_pins->pins().size()) return {};
    const auto& pin = m_pins->pins().at(i);
    bool vis = true;
    const QPointF s = m_globe ? projectGlobe(pin.lon, pin.lat, &vis) : project(pin.lon, pin.lat);
    if (!vis) return {};
    return QRectF(s.x() - 9, s.y() - 15, 18, 18).toAlignedRect();
}

int MapView::a11yFocus() const
{
    if (!m_pins || m_kbPinId.isEmpty()) return -1;
    for (int i = 0; i < m_pins->pins().size(); ++i)
        if (m_pins->pins().at(i).id == m_kbPinId) return i;
    return -1;
}

void MapView::a11yActivate(int i)
{
    if (!m_pins || i < 0 || i >= m_pins->pins().size()) return;
    emit pinClicked(m_pins->pins().at(i).id);
}

void MapView::keyPressEvent(QKeyEvent* event)
{
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && a11yFocus() >= 0) {
        a11yActivate(a11yFocus());
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

bool MapView::focusNextPrevChild(bool next)
{
    const int n = a11yCount();
    if (n == 0 || !hasFocus()) return QWidget::focusNextPrevChild(next);
    int f = a11yFocus();
    f = f < 0 ? (next ? 0 : n - 1) : (f + (next ? 1 : n - 1)) % n;
    const auto& pin = m_pins->pins().at(f);
    m_kbPinId = pin.id;
    flyToPoint(pin.lon, pin.lat);   // o mapa vai até o pin
    update();
    A11y::itemFocused(this, f);
    return true;
}

int MapView::labeledCityAt(const QPoint& pos) const
{
    for (const auto& h : m_cityHits) if (h.second.contains(QPointF(pos))) return h.first;
    return -1;
}
