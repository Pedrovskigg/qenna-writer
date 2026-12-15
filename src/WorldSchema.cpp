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
            {QT_TRANSLATE_NOOP("WorldSchema", "Geografia"), {F("type", QT_TRANSLATE_NOOP("WorldSchema", "Tipo"), T::External), F("parent", QT_TRANSLATE_NOOP("WorldSchema", "Fica em"), T::Link, K::Place, QT_TRANSLATE_NOOP("WorldSchema", "Contém")),
                               F("climate", QT_TRANSLATE_NOOP("WorldSchema", "Clima"), T::External), F("population", QT_TRANSLATE_NOOP("WorldSchema", "População"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Poder"), {F("rulers", QT_TRANSLATE_NOOP("WorldSchema", "Governantes"), T::Reign, K::Character, QT_TRANSLATE_NOOP("WorldSchema", "Governa")),
                           F("control", QT_TRANSLATE_NOOP("WorldSchema", "Controle"), T::Reign, K::Faction, QT_TRANSLATE_NOOP("WorldSchema", "Controla")),
                           F("religion", QT_TRANSLATE_NOOP("WorldSchema", "Religião oficial"), T::Link, K::Religion, QT_TRANSLATE_NOOP("WorldSchema", "Religião oficial de")),
                           F("government", QT_TRANSLATE_NOOP("WorldSchema", "Governo"), T::External), F("leadership", QT_TRANSLATE_NOOP("WorldSchema", "Liderança"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Povos"), {F("peoples", QT_TRANSLATE_NOOP("WorldSchema", "Povos"), T::Links, K::Species, QT_TRANSLATE_NOOP("WorldSchema", "Vive em")),
                           F("languages", QT_TRANSLATE_NOOP("WorldSchema", "Idiomas"), T::Links, K::Language, QT_TRANSLATE_NOOP("WorldSchema", "Falado em")),
                           F("cultures", QT_TRANSLATE_NOOP("WorldSchema", "Culturas"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Recursos"), {F("economy", QT_TRANSLATE_NOOP("WorldSchema", "Economia"), T::External),
                           F("military", QT_TRANSLATE_NOOP("WorldSchema", "Forças militares"), T::External)}}}},
        {int(K::Character), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Vida"), {F("birth", QT_TRANSLATE_NOOP("WorldSchema", "Nascimento"), T::Year), F("death", QT_TRANSLATE_NOOP("WorldSchema", "Morte"), T::Year),
                          F("species", QT_TRANSLATE_NOOP("WorldSchema", "Espécie"), T::Link, K::Species, QT_TRANSLATE_NOOP("WorldSchema", "Indivíduos")),
                          F("origin", QT_TRANSLATE_NOOP("WorldSchema", "Origem"), T::External), F("current", QT_TRANSLATE_NOOP("WorldSchema", "Está em"), T::External),
                          F("status", QT_TRANSLATE_NOOP("WorldSchema", "Estado"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Família"), {F("parents", QT_TRANSLATE_NOOP("WorldSchema", "Pais"), T::External), F("spouse", QT_TRANSLATE_NOOP("WorldSchema", "Cônjuge"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Lealdades"), {F("factions", QT_TRANSLATE_NOOP("WorldSchema", "Facções"), T::Links, K::Faction, QT_TRANSLATE_NOOP("WorldSchema", "Membros")),
                               F("faith", QT_TRANSLATE_NOOP("WorldSchema", "Fé"), T::Link, K::Religion, QT_TRANSLATE_NOOP("WorldSchema", "Fiéis")),
                               F("mentor", QT_TRANSLATE_NOOP("WorldSchema", "Mentor"), T::Link, K::Character, QT_TRANSLATE_NOOP("WorldSchema", "Mentor de"))}}}},
        {int(K::Faction), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Base"), {F("type", QT_TRANSLATE_NOOP("WorldSchema", "Tipo"), T::Text), F("seat", QT_TRANSLATE_NOOP("WorldSchema", "Sede"), T::Link, K::Place, QT_TRANSLATE_NOOP("WorldSchema", "Sede de")),
                          F("leaders", QT_TRANSLATE_NOOP("WorldSchema", "Liderança"), T::Reign, K::Character, QT_TRANSLATE_NOOP("WorldSchema", "Lidera")),
                          F("religion", QT_TRANSLATE_NOOP("WorldSchema", "Religião"), T::Link, K::Religion, QT_TRANSLATE_NOOP("WorldSchema", "Seguida por"))}}}},
        {int(K::Species), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Natureza"), {F("lifespan", QT_TRANSLATE_NOOP("WorldSchema", "Expectativa de vida"), T::Text),
                              F("homeland", QT_TRANSLATE_NOOP("WorldSchema", "Terra de origem"), T::Link, K::Place, QT_TRANSLATE_NOOP("WorldSchema", "Berço de")),
                              F("languages", QT_TRANSLATE_NOOP("WorldSchema", "Idiomas"), T::Links, K::Language, QT_TRANSLATE_NOOP("WorldSchema", "Falado por"))}}}},
        {int(K::Religion), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Fé"), {F("type", QT_TRANSLATE_NOOP("WorldSchema", "Tipo"), T::Text), F("deities", QT_TRANSLATE_NOOP("WorldSchema", "Divindades"), T::Text),
                        F("rites", QT_TRANSLATE_NOOP("WorldSchema", "Ritos"), T::Text), F("seat", QT_TRANSLATE_NOOP("WorldSchema", "Sede"), T::Link, K::Place, QT_TRANSLATE_NOOP("WorldSchema", "Sede de"))}}}},
        {int(K::Language), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Língua"), {F("script", QT_TRANSLATE_NOOP("WorldSchema", "Escrita"), T::Text), F("sounds", QT_TRANSLATE_NOOP("WorldSchema", "Sons"), T::Text)}}}},
        {int(K::Item), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Objeto"), {F("created", QT_TRANSLATE_NOOP("WorldSchema", "Criado em"), T::Year),
                            F("location", QT_TRANSLATE_NOOP("WorldSchema", "Onde está"), T::Link, K::Place, QT_TRANSLATE_NOOP("WorldSchema", "Guarda"))}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Portadores"), {F("holders", QT_TRANSLATE_NOOP("WorldSchema", "Com quem"), T::Reign, K::Character, QT_TRANSLATE_NOOP("WorldSchema", "Porta"))}}}},
        {int(K::Event), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Quando e onde"), {F("year", QT_TRANSLATE_NOOP("WorldSchema", "Ano"), T::Year), F("endYear", QT_TRANSLATE_NOOP("WorldSchema", "Até"), T::Year),
                                   F("date", QT_TRANSLATE_NOOP("WorldSchema", "Data"), T::CalendarDate), F("place", QT_TRANSLATE_NOOP("WorldSchema", "Onde"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Quem"), {F("participants", QT_TRANSLATE_NOOP("WorldSchema", "Participantes"), T::Links, K::Character, QT_TRANSLATE_NOOP("WorldSchema", "Participou de")),
                          F("sides", QT_TRANSLATE_NOOP("WorldSchema", "Lados"), T::Links, K::Faction, QT_TRANSLATE_NOOP("WorldSchema", "Envolvida em"))}}}},
        // Sistemas (04/12/2026): área, espectro e "vale em" moram no ConstrutorStore (fonte única);
        // o rótulo de "users" muda conforme a área (Praticantes, Clero, Herdeiros...), ver SystemKit.
        {int(K::System), {
            {QT_TRANSLATE_NOOP("WorldSchema", "Natureza"), {F("area", QT_TRANSLATE_NOOP("WorldSchema", "Área"), T::External), F("spectrum", QT_TRANSLATE_NOOP("WorldSchema", "Espectro"), T::External)}},
            {QT_TRANSLATE_NOOP("WorldSchema", "No mundo"), {F("since", QT_TRANSLATE_NOOP("WorldSchema", "Surge em"), T::Year), F("until", QT_TRANSLATE_NOOP("WorldSchema", "Deixa de valer"), T::Year),
                              F("places", QT_TRANSLATE_NOOP("WorldSchema", "Vale em"), T::External),
                              F("may", QT_TRANSLATE_NOOP("WorldSchema", "Quem pode"), T::Links, K::Species, QT_TRANSLATE_NOOP("WorldSchema", "Pode usar")),
                              F("base", QT_TRANSLATE_NOOP("WorldSchema", "Depende de"), T::Links, K::System, QT_TRANSLATE_NOOP("WorldSchema", "Base de"))}},
            {QT_TRANSLATE_NOOP("WorldSchema", "Pessoas"), {F("users", QT_TRANSLATE_NOOP("WorldSchema", "Quem usa"), T::Links, K::Character, QT_TRANSLATE_NOOP("WorldSchema", "Sistemas")),
                             F("keepers", QT_TRANSLATE_NOOP("WorldSchema", "Quem controla"), T::Links, K::Faction, QT_TRANSLATE_NOOP("WorldSchema", "Controla")),
                             F("faith", QT_TRANSLATE_NOOP("WorldSchema", "Fé ligada"), T::Link, K::Religion, QT_TRANSLATE_NOOP("WorldSchema", "Sistemas ligados"))}}}},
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
