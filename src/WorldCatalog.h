#pragma once

// Criador de Mundos 3.0 — o catálogo: junta numa lista só o que mora em
// lugares diferentes do projeto, sem copiar nada.
//   Lugar      → TerritorioStore (territórios do Mapa e do Criador)
//   Personagem → itens das gavetas de personagem (ProjectModel), foto no ElementsStore
//   Item       → itens das gavetas de objeto
//   Evento     → eventos da Timeline (via provedor, a Timeline é do MainWindow)
//   Facção, Espécie, Religião, Idioma → WorldStore
// Também responde as perguntas que a janela faz: cor de cada coisa no ano,
// retrato (foto ou silhueta pintada na cor da facção), imagem da faixa,
// a frase de situação ("Em 316: vive, 15 anos") e as ligações que o mundo
// fez sozinho, juntando o índice do WorldStore com os donos de fora.

#include "PresenceTypes.h"
#include "WorldSchema.h"
#include "WorldStore.h"

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QPixmap>
#include <QString>
#include <functional>
#include <optional>

class TerritorioStore;
class ProjectModel;
class ElementsStore;

class WorldCatalog {
public:
    using Kind = WorldStore::Kind;

    struct Entry {
        Kind kind = Kind::Faction;
        QString id;
        QString name;
        QString subtitle;
        QString drawerKey;           // personagem/item: de qual gaveta veio
        QString drawerTitle;
        QString gender;
        QString key() const { return WorldStore::ownerKey(kind, id); }
    };

    struct EventRef {
        QString id;
        QString title;
        QString placeId;
    };

    struct Sources {
        WorldStore* world = nullptr;
        TerritorioStore* places = nullptr;
        ProjectModel* project = nullptr;
        ElementsStore* elements = nullptr;
        std::function<QList<EventRef>()> events;
        // Artigos (etapa 3): o texto do personagem É o documento da gaveta.
        class DocCache* cache = nullptr;
        QString root;
        std::function<void()> syncEditor;                 // editor principal descarrega no cache
        std::function<void(const QString&)> itemEdited;   // avisa que um doc de gaveta mudou
        class MemoriesStore* memories = nullptr;          // Memória → Pensário
        class SpellChecker* spell = nullptr;
        std::function<QString(const QString& marker)> createEvent;   // calendário: novo evento na Timeline
        std::function<void(const QString& eventId, const QString& placeId)> setEventPlace;   // "Onde" do evento, gravado na Timeline
        std::function<void()> saveProject;   // grava já (origem, estado e vínculos não marcam o projeto como sujo)
        std::function<void(const QString& elementId, const QString& oldName, const QString& newName)> renamed;   // oferece trocar no texto
        // Coerência com o manuscrito: o mesmo detector de presença da Timeline e das Estatísticas.
        std::function<void(const QStringList&, QHash<QString, CharPresenceResult>*, int*, int*)> presence;
        class ConstrutorStore* systems = nullptr;         // Sistemas (04/12): magia, política... fonte única
    };

    struct Back {                    // uma ligação que o mundo fez sozinho
        QString label;
        QString ownerKey;            // quem aponta pra cá
        std::optional<int> from;
        std::optional<int> to;
        bool hasPeriod = false;
        bool secret = false;
    };

    struct Range { int min = 0; int max = 100; };

    explicit WorldCatalog(const Sources& sources) : m(sources) {}
    void setSources(const Sources& sources) { m = sources; m_imageCache.clear(); }
    const Sources& sources() const { return m; }

    static QList<Kind> railKinds();
    static QString kindPlural(Kind kind);
    static QString kindSingular(Kind kind);
    static QPixmap kindIcon(Kind kind, const QColor& color, int px, qreal dpr);
    static QPixmap icon(const QString& name, const QColor& color, int px, qreal dpr); // "lock", "plus"...
    static bool canCreate(Kind kind);
    static bool canRename(Kind kind);
    static QString relationLabel(const QString& kind);   // "war" -> "Guerra"
    static WorldStore::Calendar calendarPreset(const QString& id);   // "real" | "simples"
    // Calendário do mundo: a era de cada ano (a contagem segue reta; a era troca a sigla)
    const WorldStore::Era* eraAt(int year) const;
    QString eraAbbr(int year) const;
    int yearLength() const;                      // dias dos meses + dias fora dos meses
    int monthCount() const;                      // meses + a página dos dias fora dos meses
    QString monthName(int m) const;
    int monthDays(int m) const;
    qint64 absoluteDay(int year, int month, int day) const;
    static int moonPhase(const WorldStore::Moon& moon, qint64 absDay);   // 0 = cheia  // personagem/item/evento nascem nas gavetas e na Timeline

    QList<Entry> entries(Kind kind) const;
    std::optional<Entry> entry(Kind kind, const QString& id) const;
    std::optional<Entry> entryByKey(const QString& ownerKey) const;
    QString name(Kind kind, const QString& id) const;
    QString nameByKey(const QString& ownerKey) const;
    QString create(Kind kind, const QString& name);   // vazio se o tipo não nasce aqui
    void renameDrawerEntry(const QString& itemId, const QString& name);   // personagem/objeto: gaveta + elemento
    bool trashDrawerEntry(const QString& itemId);     // personagem/objeto pra lixeira (o elemento vai junto)
    bool restoreDrawerEntry(const QString& itemId);   // e volta
    // A mesma lixeira pra qualquer item de gaveta (documento, ficha, personagem...), sem salvar:
    // quem chama salva. A gaveta usa direto; o Criador passa pelos de cima.
    static bool trashItem(ProjectModel* project, ElementsStore* elements, const QString& itemId);
    static bool restoreItem(ProjectModel* project, ElementsStore* elements, const QString& itemId,
                            const QString& fallbackDrawerKey = QString());
    QString nameTaken(Kind kind, const QString& name, const QString& exceptId) const;   // o id de outra ficha com esse nome

    QColor colorOf(Kind kind, const QString& id, int year) const;
    QPixmap portrait(const Entry& e, int px, qreal dpr, int year) const;
    QImage bannerImage(const Entry& e) const;         // vazio = sem faixa
    QString statusHtml(const Entry& e, int year) const;   // links em <a href="go:<chave>">
    Range yearRange() const;
    int defaultYear() const;

    // valores de fora (fonte única)
    QString placeProfile(const QString& placeId, const QString& key) const;
    QString characterOrigin(const QString& itemId) const;
    QString eventPlace(const QString& eventId) const;
    struct Bond { QString otherId; QString type; QString role; QString bondId; };   // role = papel do outro, visto daqui
    QList<Bond> familyBonds(const QString& itemId) const;

    // Árvore da família. O vínculo da gaveta não diz quem é o pai de quem:
    // vale a escolha guardada ("_bondDir"); senão o mais velho; senão o
    // palpite (o "Pai" escrito na ficha de A aponta pra B) marcado incerto.
    struct Kin { QString parent; QString child; QString bondId; QString fromItem; bool uncertain = false; };
    QList<Kin> parentLinks() const;
    QStringList spousesOf(const QString& itemId) const;
    bool flipBond(const QString& bondId);
    // Grava quem é o pai/mãe num vínculo de família (o mesmo "_bondDir" que o flipBond usa).
    bool setParentOf(const QString& bondId, const QString& parentItemId);

    QList<Back> backlinks(const QString& ownerKey) const;

    // Cronologia montada sozinha (datas, reinados, família, eventos, relações).
    struct ChronItem { int year = 0; QString html; QString tag; int order = 2; bool secret = false; };
    QList<ChronItem> chronology(const Entry& e) const;

    // População (ideia do Pe): o número digitado vale pro ano de referência; os
    // outros anos oscilam sozinhos, um pouco pra cima e pra baixo ("NADA REAL"),
    // e a guerra morde onde acontece. A do lugar mora na ficha do território.
    std::optional<qint64> basePopulation(const QString& placeId) const;
    bool setBasePopulation(const QString& placeId, std::optional<qint64> value);
    std::optional<qint64> populationAt(const QString& placeId, int year) const;
    std::optional<qint64> worldPopulationAt(int year) const;
    QStringList childPlaces(const QString& parentId) const;   // vazio = territórios do mundo

    // Coerência: o que não bate entre fichas, família e eventos. Avisa, não trava.
    struct Alert { QString kind; QString title; QString detail; QStringList keys; QString id; };
    QList<Alert> alerts() const;                 // todos, inclusive os ignorados
    // Ano escrito no "quando se passa" do capítulo: "Ano 318", "318 EC" (sigla de era), "05/07/1990" ou só "318".
    // "Dia 5" e afins não contam (não é ano).
    std::optional<int> markerYear(const QString& marker) const;
    bool isIgnored(const Alert& a) const;
    void setIgnored(const Alert& a, bool ignored);
    void clearIgnored();

    // Sistemas: ainda não surgiu ou já deixou de valer no ano
    bool systemGone(const QString& id, int year) const;
    std::optional<int> systemSince(const QString& id) const;
    std::optional<int> systemUntil(const QString& id) const;

    // vivo/morto/não nasceu no ano (só personagem)
    enum class Life { Alive, Dead, Unborn, Unknown };
    Life lifeAt(const QString& itemId, int year) const;

private:
    QImage decodeDataUrl(const QString& cacheKey, const QString& dataUrl) const;
    QImage silhouette(const Entry& e, const QColor& tint) const;

    Sources m;
    mutable QHash<QString, QImage> m_imageCache;
    // presença por capítulo custa ler o manuscrito inteiro: guarda por alguns segundos
    mutable QHash<QString, QStringList> m_presenceCache;   // nome em minúsculas → ids de capítulo
    mutable QStringList m_presenceNames;
    mutable QElapsedTimer m_presenceAge;
};
