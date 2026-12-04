#include "WorldSchema.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <algorithm>
#include <climits>

namespace WorldSchema {

using K = WorldStore::Kind;
using T = FieldType;

namespace {

FieldDef F(const char* key, const char* label, T type, K target = K::Faction, const char* reverse = nullptr)
{
    FieldDef d;
    d.key = QString::fromLatin1(key);
    d.label = label;
    d.type = type;
    d.target = target;
    d.reverse = reverse;
    return d;
}

// QT_TRANSLATE_NOOP deixa o lupdate achar os textos sem traduzir aqui.
#ifndef QT_TRANSLATE_NOOP
#define QT_TRANSLATE_NOOP(ctx, s) s
#endif
#define TR(s) QT_TRANSLATE_NOOP("WorldSchema", s)

const QHash<int, QList<Section>>& table()
{
    static const QHash<int, QList<Section>> t{
        {int(K::Place), {
            {TR("Geografia"), {F("type", TR("Tipo"), T::External), F("parent", TR("Fica em"), T::Link, K::Place, TR("Contém")),
                               F("climate", TR("Clima"), T::External), F("population", TR("População"), T::External)}},
            {TR("Poder"), {F("rulers", TR("Governantes"), T::Reign, K::Character, TR("Governa")),
                           F("control", TR("Controle"), T::Reign, K::Faction, TR("Controla")),
                           F("religion", TR("Religião oficial"), T::Link, K::Religion, TR("Religião oficial de"))}},
            {TR("Povos"), {F("peoples", TR("Povos"), T::Links, K::Species, TR("Vive em")),
                           F("languages", TR("Idiomas"), T::Links, K::Language, TR("Falado em"))}}}},
        {int(K::Character), {
            {TR("Vida"), {F("birth", TR("Nascimento"), T::Year), F("death", TR("Morte"), T::Year),
                          F("species", TR("Espécie"), T::Link, K::Species, TR("Indivíduos")),
                          F("origin", TR("Origem"), T::External)}},
            {TR("Família"), {F("parents", TR("Pais"), T::External), F("spouse", TR("Cônjuge"), T::External)}},
            {TR("Lealdades"), {F("factions", TR("Facções"), T::Links, K::Faction, TR("Membros")),
                               F("faith", TR("Fé"), T::Link, K::Religion, TR("Fiéis")),
                               F("mentor", TR("Mentor"), T::Link, K::Character, TR("Mentor de"))}}}},
        {int(K::Faction), {
            {TR("Base"), {F("type", TR("Tipo"), T::Text), F("seat", TR("Sede"), T::Link, K::Place, TR("Sede de")),
                          F("leaders", TR("Liderança"), T::Reign, K::Character, TR("Lidera")),
                          F("religion", TR("Religião"), T::Link, K::Religion, TR("Seguida por"))}}}},
        {int(K::Species), {
            {TR("Natureza"), {F("lifespan", TR("Expectativa de vida"), T::Text),
                              F("homeland", TR("Terra de origem"), T::Link, K::Place, TR("Berço de")),
                              F("languages", TR("Idiomas"), T::Links, K::Language, TR("Falado por"))}}}},
        {int(K::Religion), {
            {TR("Fé"), {F("type", TR("Tipo"), T::Text), F("deities", TR("Divindades"), T::Text),
                        F("rites", TR("Ritos"), T::Text), F("seat", TR("Sede"), T::Link, K::Place, TR("Sede de"))}}}},
        {int(K::Language), {
            {TR("Língua"), {F("script", TR("Escrita"), T::Text), F("sounds", TR("Sons"), T::Text)}}}},
        {int(K::Item), {
            {TR("Objeto"), {F("created", TR("Criado em"), T::Year),
                            F("location", TR("Onde está"), T::Link, K::Place, TR("Guarda"))}},
            {TR("Portadores"), {F("holders", TR("Com quem"), T::Reign, K::Character, TR("Porta"))}}}},
        {int(K::Event), {
            {TR("Quando e onde"), {F("year", TR("Ano"), T::Year), F("endYear", TR("Até"), T::Year),
                                   F("date", TR("Data"), T::CalendarDate), F("place", TR("Onde"), T::External)}},
            {TR("Quem"), {F("participants", TR("Participantes"), T::Links, K::Character, TR("Participou de")),
                          F("sides", TR("Lados"), T::Links, K::Faction, TR("Envolvida em"))}}}},
        // Sistemas (04/12/2026): área, espectro e "vale em" moram no ConstrutorStore (fonte única);
        // o rótulo de "users" muda conforme a área (Praticantes, Clero, Herdeiros...), ver SystemKit.
        {int(K::System), {
            {TR("Natureza"), {F("area", TR("Área"), T::External), F("spectrum", TR("Espectro"), T::External)}},
            {TR("No mundo"), {F("since", TR("Surge em"), T::Year), F("until", TR("Deixa de valer"), T::Year),
                              F("places", TR("Vale em"), T::External),
                              F("may", TR("Quem pode"), T::Links, K::Species, TR("Pode usar")),
                              F("base", TR("Depende de"), T::Links, K::System, TR("Base de"))}},
            {TR("Pessoas"), {F("users", TR("Quem usa"), T::Links, K::Character, TR("Sistemas")),
                             F("keepers", TR("Quem controla"), T::Links, K::Faction, TR("Controla")),
                             F("faith", TR("Fé ligada"), T::Link, K::Religion, TR("Sistemas ligados"))}}}},
    };
    return t;
}

} // namespace

const QList<Section>& sections(K kind)
{
    static const QList<Section> empty;
    const auto& t = table();
    const auto it = t.constFind(int(kind));
    return it == t.cend() ? empty : *it;
}

const FieldDef* find(K kind, const QString& key)
{
    for (const auto& s : sections(kind))
        for (const auto& f : s.fields)
            if (f.key == key) return &f;
    return nullptr;
}

QString label(const char* source)
{
    return source ? QCoreApplication::translate("WorldSchema", source) : QString();
}

bool pointsTo(const FieldDef& def)
{
    return def.type == T::Link || def.type == T::Links || def.type == T::Reign;
}

// ---------------------------------------------------------------- períodos

QList<Period> readReign(const QJsonValue& value)
{
    QList<Period> out;
    for (const auto& v : value.toArray()) {
        const QJsonObject o = v.toObject();
        Period p;
        p.id = o.value("id").toString();
        if (p.id.isEmpty()) continue;
        if (o.value("from").isDouble()) p.from = o.value("from").toInt();
        if (o.value("to").isDouble()) p.to = o.value("to").toInt();
        out.append(p);
    }
    return out;
}

QJsonValue writeReign(const QList<Period>& list)
{
    QJsonArray a;
    for (const auto& p : list) {
        QJsonObject o{{"id", p.id}};
        if (p.from) o.insert("from", *p.from);
        if (p.to) o.insert("to", *p.to);
        a.append(o);
    }
    return a;
}

bool activeAt(const std::optional<int>& from, const std::optional<int>& to, int year)
{
    return (!from || *from <= year) && (!to || year < *to);
}

std::optional<Period> currentAt(const QList<Period>& list, int year)
{
    for (const auto& p : list) if (activeAt(p.from, p.to, year)) return p;
    return std::nullopt;
}

QList<Period> addFromYear(QList<Period> list, const QString& id, int year)
{
    for (auto& p : list)
        if (!p.to && (!p.from || *p.from < year)) p.to = year;
    Period n;
    n.id = id;
    n.from = year;
    list.append(n);
    std::stable_sort(list.begin(), list.end(), [](const Period& a, const Period& b) {
        return a.from.value_or(INT_MIN) < b.from.value_or(INT_MIN);
    });
    return list;
}

// ---------------------------------------------------------------- índice reverso

QHash<QString, QList<ReverseLink>> reverseIndex(const WorldStore& store)
{
    QHash<QString, QList<ReverseLink>> out;
    for (const QString& owner : store.owners()) {
        WorldStore::Kind kind;
        if (!WorldStore::splitOwnerKey(owner, &kind, nullptr)) continue;
        const QJsonObject values = store.fields(owner);
        for (const auto& section : sections(kind)) {
            for (const auto& def : section.fields) {
                if (!pointsTo(def) || !def.reverse || !values.contains(def.key)) continue;
                const QJsonValue v = values.value(def.key);
                const bool secret = store.isSecret(owner, def.key);
                const auto push = [&](const QString& targetId, const Period* p) {
                    if (targetId.isEmpty()) return;
                    ReverseLink r;
                    r.label = label(def.reverse);
                    r.sourceOwner = owner;
                    r.field = def.key;
                    r.secret = secret;
                    if (p) { r.from = p->from; r.to = p->to; r.hasPeriod = true; }
                    out[WorldStore::ownerKey(def.target, targetId)].append(r);
                };
                if (def.type == T::Link) {
                    push(v.toString(), nullptr);
                } else if (def.type == T::Links) {
                    for (const auto& id : v.toArray()) push(id.toString(), nullptr);
                } else {
                    const auto periods = readReign(v);
                    for (const auto& p : periods) push(p.id, &p);
                }
            }
        }
    }
    return out;
}

} // namespace WorldSchema
