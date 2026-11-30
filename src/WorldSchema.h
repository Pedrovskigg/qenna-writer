#pragma once

// Criador de Mundos 3.0 — quais campos cada tipo tem, pra onde cada um
// aponta e como o mundo monta as "ligações que fez sozinho" (o índice
// reverso). Espelha o SCHEMA do Lab (concepts/criador-3/index.html).
//
// Campos marcados "external" não moram no WorldStore: a janela lê do dono
// original (população e clima na ficha do território, pais e cônjuge nos
// vínculos da gaveta, origem no DrawerItem, local do evento na Timeline).
// Ficam listados aqui só pra a ficha saber a ordem e o rótulo.

#include "WorldStore.h"

#include <QHash>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <optional>

namespace WorldSchema {

enum class FieldType {
    Text,          // texto livre
    Year,          // ano do mundo (int)
    Link,          // um id
    Links,         // lista de ids
    Reign,         // lista de {id, from, to}: quem ocupou, e quando
    CalendarDate,  // {month, day} no calendário do mundo
    External       // mora em outro store (ver acima)
};

struct FieldDef {
    QString key;
    const char* label = nullptr;     // texto-fonte em pt-BR, traduzido por label()
    FieldType type = FieldType::Text;
    WorldStore::Kind target = WorldStore::Kind::Faction;  // só Link/Links/Reign
    const char* reverse = nullptr;   // rótulo do outro lado ("Governa"); nulo = sem volta
};

struct Section {
    const char* title = nullptr;
    QList<FieldDef> fields;
};

const QList<Section>& sections(WorldStore::Kind kind);
const FieldDef* find(WorldStore::Kind kind, const QString& key);
QString label(const char* source);   // QCoreApplication::translate("WorldSchema", ...)
bool pointsTo(const FieldDef& def);  // Link, Links ou Reign

// ---- períodos (reinados, controle, posse) ----
struct Period {
    QString id;
    std::optional<int> from;
    std::optional<int> to;           // fim exclusivo; vazio = até hoje
};
QList<Period> readReign(const QJsonValue& value);
QJsonValue writeReign(const QList<Period>& list);
bool activeAt(const std::optional<int>& from, const std::optional<int>& to, int year);
std::optional<Period> currentAt(const QList<Period>& list, int year);
// "+ novo a partir de <ano>": quem estava em aberto sai naquele ano.
QList<Period> addFromYear(QList<Period> list, const QString& id, int year);

// ---- ligações que o mundo fez sozinho ----
struct ReverseLink {
    QString label;                   // já traduzido ("Governa")
    QString sourceOwner;             // chave de dono de quem aponta ("lugar:<id>")
    QString field;
    std::optional<int> from;         // só quando veio de um Reign
    std::optional<int> to;
    bool hasPeriod = false;
    bool secret = false;             // o campo de origem é segredo
};
// Chave = dono apontado ("pers:<itemId>"). Só campos que moram no WorldStore;
// os externos entram pela janela (F2), que conhece os outros stores.
QHash<QString, QList<ReverseLink>> reverseIndex(const WorldStore& store);

} // namespace WorldSchema
