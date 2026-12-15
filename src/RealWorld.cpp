#include "RealWorld.h"

#include "GeoData.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDateTime>
#include <QLocale>
#include <QTimeZone>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

namespace real {
namespace {

constexpr double kPi = 3.14159265358979323846;
const char* const kColors[] = { "#d97757", "#6fa3c7", "#a383d6", "#5fae8b", "#d46a85", "#7fa0d9", "#e0a04f", "#4fb3b3" };

QJsonArray pointJson(const QPointF& p) { return QJsonArray { p.x(), p.y() }; }
QPointF pointFrom(const QJsonValue& v)
{
    const QJsonArray a = v.toArray();
    return a.size() >= 2 ? QPointF(a.at(0).toDouble(), a.at(1).toDouble()) : QPointF();
}

} // namespace

QJsonObject Doc::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("version"), 1);
    QJsonObject sc;
    sc.insert(QStringLiteral("type"), scope.type);
    if (!scope.country.isEmpty()) sc.insert(QStringLiteral("country"), scope.country);
    if (!scope.state.isEmpty()) sc.insert(QStringLiteral("state"), scope.state);
    if (scope.hideRest) sc.insert(QStringLiteral("hideRest"), true);
    o.insert(QStringLiteral("scope"), sc);
    QJsonArray arr;
    for (const Item& it : items) {
        QJsonObject j;
        j.insert(QStringLiteral("place"), it.place);
        j.insert(QStringLiteral("kind"), it.kind);
        if (!it.country.isEmpty()) j.insert(QStringLiteral("country"), it.country);
        if (!it.state.isEmpty()) j.insert(QStringLiteral("state"), it.state);
        if (!it.city.isEmpty()) j.insert(QStringLiteral("city"), it.city);
        if (!it.cc.isEmpty()) j.insert(QStringLiteral("cc"), it.cc);
        if (it.kind == QLatin1String("city") || it.kind == QLatin1String("point")) j.insert(QStringLiteral("at"), pointJson(it.at));
        if (!it.ring.isEmpty()) {
            QJsonArray r;
            for (const QPointF& p : it.ring) r.append(pointJson(QPointF(std::round(p.x() * 1e5) / 1e5, std::round(p.y() * 1e5) / 1e5)));
            j.insert(QStringLiteral("ring"), r);
        }
        if (!it.realName.isEmpty()) j.insert(QStringLiteral("realName"), it.realName);
        if (it.color.isValid()) j.insert(QStringLiteral("color"), it.color.name());
        arr.append(j);
    }
    o.insert(QStringLiteral("items"), arr);
    if (hasView) {
        QJsonObject v;
        v.insert(QStringLiteral("globe"), globe);
        v.insert(QStringLiteral("a"), va);
        v.insert(QStringLiteral("b"), vb);
        v.insert(QStringLiteral("c"), vc);
        o.insert(QStringLiteral("view"), v);
    }
    return o;
}

Doc Doc::fromJson(const QJsonObject& o)
{
    Doc d;
    const QJsonObject sc = o.value(QStringLiteral("scope")).toObject();
    d.scope.type = sc.value(QStringLiteral("type")).toString(QStringLiteral("world"));
    d.scope.country = sc.value(QStringLiteral("country")).toString();
    d.scope.state = sc.value(QStringLiteral("state")).toString();
    d.scope.hideRest = sc.value(QStringLiteral("hideRest")).toBool();
    for (const QJsonValue& v : o.value(QStringLiteral("items")).toArray()) {
        const QJsonObject j = v.toObject();
        Item it;
        it.place = j.value(QStringLiteral("place")).toString();
        it.kind = j.value(QStringLiteral("kind")).toString();
        it.country = j.value(QStringLiteral("country")).toString();
        it.state = j.value(QStringLiteral("state")).toString();
        it.city = j.value(QStringLiteral("city")).toString();
        it.cc = j.value(QStringLiteral("cc")).toString();
        it.at = pointFrom(j.value(QStringLiteral("at")));
        for (const QJsonValue& p : j.value(QStringLiteral("ring")).toArray()) it.ring << pointFrom(p);
        it.realName = j.value(QStringLiteral("realName")).toString();
        it.color = QColor(j.value(QStringLiteral("color")).toString());
        if (it.place.isEmpty() || it.kind.isEmpty()) continue;
        d.items.push_back(it);
    }
    const QJsonObject v = o.value(QStringLiteral("view")).toObject();
    if (!v.isEmpty()) {
        d.hasView = true;
        d.globe = v.value(QStringLiteral("globe")).toBool(true);
        d.va = v.value(QStringLiteral("a")).toDouble();
        d.vb = v.value(QStringLiteral("b")).toDouble();
        d.vc = v.value(QStringLiteral("c")).toDouble();
    }
    return d;
}

bool Doc::load(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    *this = fromJson(doc.object());
    return true;
}

bool Doc::save(const QString& path) const
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const QByteArray raw = QJsonDocument(toJson()).toJson(QJsonDocument::Indented);
    return f.write(raw) == raw.size() && f.commit();
}

int Doc::indexOfPlace(const QString& placeId) const
{
    for (int i = 0; i < items.size(); ++i) if (items[i].place == placeId) return i;
    return -1;
}
const Item* Doc::itemOfPlace(const QString& placeId) const
{
    const int i = indexOfPlace(placeId);
    return i >= 0 ? &items[i] : nullptr;
}
QColor Doc::nextColor() const
{
    return QColor(QLatin1String(kColors[items.size() % (sizeof(kColors) / sizeof(kColors[0]))]));
}

// ---- geografia

int countryIndex(const QString& nameEn)
{
    if (nameEn.isEmpty()) return -1;
    const auto& cs = GeoData::instance().countries();
    for (int i = 0; i < cs.size(); ++i) if (cs[i].nameEn == nameEn) return i;
    return -1;
}
int stateIndex(const QString& country, const QString& name)
{
    if (name.isEmpty()) return -1;
    const auto& ss = GeoData::instance().states();
    for (int i = 0; i < ss.size(); ++i) if (ss[i].name == name && (country.isEmpty() || ss[i].country == country)) return i;
    return -1;
}
int cityIndex(const QString& name, const QString& cc, const QPointF& at)
{
    const auto& ps = GeoData::instance().places();
    int best = -1;
    double bd = 1e9;
    for (int i = 0; i < ps.size(); ++i) {
        if (ps[i].name != name || (!cc.isEmpty() && ps[i].countryCode != cc)) continue;
        const double d = std::hypot(ps[i].lon - at.x(), ps[i].lat - at.y());
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
QString countryDisplay(const QString& nameEn)
{
    const int i = countryIndex(nameEn);
    return i >= 0 ? GeoData::instance().countries()[i].name : nameEn;
}

QVector<QPolygonF> scopeRings(const Scope& s)
{
    if (s.type == QLatin1String("country")) {
        const int i = countryIndex(s.country);
        if (i >= 0) return GeoData::instance().countries()[i].rings;
    } else if (s.type == QLatin1String("state")) {
        const int i = stateIndex(s.country, s.state);
        if (i >= 0) return GeoData::instance().states()[i].rings;
    }
    return {};
}
QRectF scopeBounds(const Scope& s)
{
    if (s.type == QLatin1String("country")) {
        const int i = countryIndex(s.country);
        if (i >= 0) return GeoData::instance().countries()[i].bounds;
    } else if (s.type == QLatin1String("state")) {
        const int i = stateIndex(s.country, s.state);
        if (i >= 0) return GeoData::instance().states()[i].bounds;
    }
    return {};
}
QString scopeName(const Scope& s)
{
    if (s.type == QLatin1String("country") && !s.country.isEmpty()) return countryDisplay(s.country);
    if (s.type == QLatin1String("state") && !s.state.isEmpty()) return s.state;
    return QString();
}

QVector<QPolygonF> itemRings(const Item& it)
{
    if (it.kind == QLatin1String("country")) {
        const int i = countryIndex(it.country);
        if (i >= 0) return GeoData::instance().countries()[i].rings;
    } else if (it.kind == QLatin1String("state")) {
        const int i = stateIndex(it.country, it.state);
        if (i >= 0) return GeoData::instance().states()[i].rings;
    } else if (it.kind == QLatin1String("terr") && it.ring.size() >= 3) {
        return { it.ring };
    }
    return {};
}
QRectF itemBounds(const Item& it)
{
    QRectF b;
    for (const QPolygonF& r : itemRings(it)) b = b.isNull() ? r.boundingRect() : b.united(r.boundingRect());
    if (b.isNull() && (it.kind == QLatin1String("city") || it.kind == QLatin1String("point")))
        b = QRectF(it.at.x() - 0.6, it.at.y() - 0.45, 1.2, 0.9);
    return b;
}

bool containsPoint(const QVector<QPolygonF>& rings, const QPointF& ll)
{
    for (const QPolygonF& r : rings)
        if (r.boundingRect().contains(ll) && r.containsPoint(ll, Qt::OddEvenFill)) return true;
    return false;
}

double areaKm2(const QPolygonF& ring)
{
    const double D = kPi / 180.0;
    double s = 0;
    for (int i = 0, j = int(ring.size()) - 1; i < ring.size(); j = i++)
        s += (ring[i].x() - ring[j].x()) * D * (2 + std::sin(ring[j].y() * D) + std::sin(ring[i].y() * D));
    return std::abs(s * 6371.0 * 6371.0 / 2.0);
}

double kmBetween(const QPointF& a, const QPointF& b)
{
    const double D = kPi / 180.0;
    const double dLa = (b.y() - a.y()) * D, dLo = (b.x() - a.x()) * D;
    const double h = std::pow(std::sin(dLa / 2), 2) + std::cos(a.y() * D) * std::cos(b.y() * D) * std::pow(std::sin(dLo / 2), 2);
    return 6371.0 * 2 * std::atan2(std::sqrt(h), std::sqrt(1 - h));
}

int nearestCity(const QPointF& ll, qint64 minPop)
{
    const auto& ps = GeoData::instance().places();
    int best = -1;
    double bd = 1e18;
    const double c = std::cos(ll.y() * kPi / 180.0);
    for (int i = 0; i < ps.size(); ++i) {
        if (ps[i].population < minPop) continue;
        double dx = (ps[i].lon - ll.x()) * c, dy = ps[i].lat - ll.y();
        const double d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

// ---------------------------------------------------------------- o que o mapa sabe de um lugar

QString Facts::kindLine(const Item& it)
{
    if (it.kind == QLatin1String("state")) return tr("Estado real · %1").arg(countryDisplay(it.country));
    if (it.kind == QLatin1String("country")) return tr("País real");
    if (it.kind == QLatin1String("city")) return it.state.isEmpty() ? tr("Cidade real") : tr("Cidade real · %1").arg(it.state);
    if (it.kind == QLatin1String("terr")) return tr("Território desenhado");
    return tr("Lugar inventado");
}

QString Facts::heading(const Item& it)
{
    return it.isReal() ? tr("DO MUNDO REAL") : tr("DESCOBERTO PELO MAPA");
}

QVector<Fact> Facts::of(const Item& it, const Doc& doc, const std::function<QString(const Item&)>& nameOf)
{
    QVector<Fact> out;
    const auto fact = [&](const QString& l, const QString& v, const QString& small = QString()) { if (!v.isEmpty()) out.push_back({ l, v, small }); };
    const auto num = [](qint64 n) { return QLocale().toString(n); };
    const GeoData& geo = GeoData::instance();
    if (it.kind == QLatin1String("state")) {
        const int si = stateIndex(it.country, it.state);
        fact(tr("País"), countryDisplay(it.country));
        if (si >= 0) {
            const GeoData::State& st = geo.states()[si];
            int count = 0;
            QString cap;
            for (const GeoData::Place& pl : geo.places()) {
                if (pl.population < 15000 || !st.bounds.contains(QPointF(pl.lon, pl.lat))) continue;
                if (!containsPoint(st.rings, QPointF(pl.lon, pl.lat))) continue;
                ++count;
                if (cap.isEmpty() && (pl.isStateCapital() || pl.isCapital())) cap = pl.name;
            }
            fact(tr("Capital"), cap);
            fact(tr("Cidades"), tr("%1 no mapa").arg(num(count)), tr("acima de 15 mil hab."));
        }
        fact(tr("Contorno"), tr("real, do Natural Earth"));
    } else if (it.kind == QLatin1String("country")) {
        const int ci = countryIndex(it.country);
        if (ci >= 0) if (const GeoData::CountryInfo* inf = geo.countryInfo(geo.countries()[ci].iso)) {
            fact(tr("Capital"), inf->capital);
            if (inf->population > 0) fact(tr("População"), num(inf->population));
            if (inf->area > 0) fact(tr("Área"), tr("%1 km²").arg(num(qint64(inf->area))));
            fact(tr("Moeda"), inf->currency);
        }
        fact(tr("Contorno"), tr("real, do Natural Earth"));
    } else if (it.kind == QLatin1String("city")) {
        const int pi = cityIndex(it.city, it.cc, it.at);
        fact(tr("Estado"), it.state);
        fact(tr("País"), countryDisplay(it.country));
        if (pi >= 0) {
            const GeoData::Place& pl = geo.places()[pi];
            if (pl.population > 0) fact(tr("População"), num(pl.population));
            fact(tr("Altitude"), tr("%1 m").arg(num(pl.elevation)));
            if (!pl.timezone.isEmpty()) {
                const QTimeZone tz(pl.timezone.toUtf8());
                fact(tr("Fuso"), pl.timezone, tz.isValid() ? tr("agora %1").arg(QDateTime::currentDateTime().toTimeZone(tz).toString(QStringLiteral("HH:mm"))) : QString());
            }
        }
    } else {
        // o que o mapa descobre sozinho sobre o que foi inventado
        QPointF at = it.at;
        if (it.kind != QLatin1String("point")) {
            at = QPointF();
            for (const QPointF& p : it.ring) at += p;
            if (!it.ring.isEmpty()) at /= double(it.ring.size());
        }
        int si = -1, ci = -1;
        for (int k = 0; k < geo.states().size(); ++k) if (geo.states()[k].bounds.contains(at) && containsPoint(geo.states()[k].rings, at)) { si = k; break; }
        for (int k = 0; k < geo.countries().size(); ++k) if (geo.countries()[k].bounds.contains(at) && containsPoint(geo.countries()[k].rings, at)) { ci = k; break; }
        const QString where = si >= 0 ? geo.states()[si].name + QStringLiteral(", ") + countryDisplay(geo.states()[si].country)
                            : ci >= 0 ? geo.countries()[ci].name : tr("no mar");
        if (it.kind == QLatin1String("point")) {
            QString inside;
            for (const Item& o : doc.items) {
                if (o.kind != QLatin1String("terr") || !containsPoint({ o.ring }, at)) continue;
                const QString n = nameOf ? nameOf(o) : QString();   // vazio = um território que foi pra Lixeira
                if (!n.isEmpty()) { inside = n; break; }
            }
            if (!inside.isEmpty()) fact(tr("Dentro de"), inside);
            fact(inside.isEmpty() ? tr("Dentro de") : tr("No mundo real"), where);
            const int n = nearestCity(at, 50000);
            if (n >= 0) fact(tr("Perto de"), geo.places()[n].name, tr("%1 km").arg(num(qRound64(kmBetween(at, QPointF(geo.places()[n].lon, geo.places()[n].lat))))));
            fact(tr("Preso em"), QStringLiteral("%1° %2, %3° %4").arg(std::abs(at.y()), 0, 'f', 3).arg(at.y() < 0 ? tr("S") : tr("N"))
                                     .arg(std::abs(at.x()), 0, 'f', 3).arg(at.x() < 0 ? tr("O") : tr("L")));
        } else {
            fact(tr("Área"), tr("%1 km²").arg(num(qRound64(areaKm2(it.ring)))), tr("aprox."));
            fact(tr("No mundo real"), where);
            // as maiores cidades que ficam dentro
            QVector<int> cov;
            const QRectF b = it.ring.boundingRect();
            for (int k = 0; k < geo.places().size(); ++k) {
                const GeoData::Place& pl = geo.places()[k];
                if (pl.population < 15000 || !b.contains(QPointF(pl.lon, pl.lat))) continue;
                if (it.ring.containsPoint(QPointF(pl.lon, pl.lat), Qt::OddEvenFill)) cov << k;
            }
            std::sort(cov.begin(), cov.end(), [&](int a, int c) { return geo.places()[a].population > geo.places()[c].population; });
            QStringList names;
            for (int k = 0; k < cov.size() && k < 4; ++k) names << geo.places()[cov[k]].name;
            if (!names.isEmpty()) fact(tr("Cobre"), names.join(QStringLiteral(", ")));
        }
    }
    return out;
}

} // namespace real
