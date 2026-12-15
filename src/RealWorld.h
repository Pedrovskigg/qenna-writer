#pragma once

// Mundo real no Criador de Mundos (14/12/2026, Lab "Mundo real no Criador", slug 029cb6b7).
// O terceiro tipo de mapa, ao lado da Terra inventada e da Galáxia: a Terra de verdade, inteira ou
// só um país ou um estado. O arquivo do mapa (mapas/<id>.qreal, JSON) guarda o recorte e os lugares
// do mundo da história:
//   - reais trazidos do mapa (país, estado, cidade), com a borda de verdade e o nome real guardado
//     embaixo do nome da história (renomear nunca apaga o real: volta com um clique);
//   - inventados: território desenhado por cima (um anel em lon/lat) ou lugar marcado num ponto.
// Cada lugar é um Lugar do Criador (TerritorioStore): o nome que aparece é o do Lugar.

#include <QColor>
#include <QCoreApplication>
#include <QJsonObject>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <QVector>

#include <functional>

namespace real {

struct Scope {
    QString type = QStringLiteral("world");   // world · country · state
    QString country;                          // GeoData::Country::nameEn (país, ou o país do estado)
    QString state;                            // GeoData::State::name
    bool hideRest = false;                    // fora do recorte, quase preto (senão, só apagado)
};

struct Item {
    QString place;          // o Lugar do Criador
    QString kind;           // country · state · city · terr · point
    QString country;        // país real (nameEn) do país, do estado ou da cidade
    QString state;          // estado real (estado e cidade)
    QString city;           // cidade real
    QString cc;             // sigla do país da cidade
    QPointF at;             // cidade e ponto: lon, lat
    QPolygonF ring;         // território desenhado: lon, lat
    QString realName;       // o nome no mundo real (vazio nos inventados)
    QColor color;
    bool isReal() const { return kind == QLatin1String("country") || kind == QLatin1String("state") || kind == QLatin1String("city"); }
    bool isArea() const { return kind == QLatin1String("country") || kind == QLatin1String("state") || kind == QLatin1String("terr"); }
};

struct Doc {
    Scope scope;
    QVector<Item> items;
    // a vista lembrada (MapView::viewState)
    bool hasView = false, globe = true;
    double va = 0, vb = 0, vc = 0;

    QJsonObject toJson() const;
    static Doc fromJson(const QJsonObject& o);
    bool load(const QString& path);
    bool save(const QString& path) const;

    int indexOfPlace(const QString& placeId) const;
    const Item* itemOfPlace(const QString& placeId) const;
    QColor nextColor() const;
};

// ---- a geografia (GeoData) por trás dos nomes
int countryIndex(const QString& nameEn);
int stateIndex(const QString& country, const QString& name);
int cityIndex(const QString& name, const QString& cc, const QPointF& at);
QString countryDisplay(const QString& nameEn);          // o nome em português, quando há
QVector<QPolygonF> scopeRings(const Scope& s);          // vazio = a Terra inteira
QRectF scopeBounds(const Scope& s);                     // vazio = a Terra inteira
QString scopeName(const Scope& s);                      // "Brasil", "São Paulo", "Terra"
QVector<QPolygonF> itemRings(const Item& it);           // país, estado, território (cidade e ponto: vazio)
QRectF itemBounds(const Item& it);
bool containsPoint(const QVector<QPolygonF>& rings, const QPointF& ll);
double areaKm2(const QPolygonF& ring);                  // anel em lon/lat
double kmBetween(const QPointF& a, const QPointF& b);
int nearestCity(const QPointF& ll, qint64 minPop);      // índice em GeoData::places (−1 = nenhuma)

// ---- o que o mapa sabe de um lugar: os fatos do mundo real (país, estado, cidade) ou o que ele descobre
// sozinho sobre o inventado ("Dentro de", "Perto de", área). O mesmo no dossiê do mapa e na ficha do Criador.
struct Fact { QString label, value, small; };
class Facts {
    Q_DECLARE_TR_FUNCTIONS(real::Facts)
public:
    static QString kindLine(const Item& it);       // "Estado real · Brasil", "Território desenhado"
    static QString heading(const Item& it);        // "DO MUNDO REAL" / "DESCOBERTO PELO MAPA"
    // nameOf: o nome na história dos outros lugares (o território em que um ponto cai)
    static QVector<Fact> of(const Item& it, const Doc& doc, const std::function<QString(const Item&)>& nameOf);
};

} // namespace real
