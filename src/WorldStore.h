#pragma once

// Criador de Mundos 3.0 (Grace, 30/11/2026) — os dados do mundo que ainda não
// tinham casa no projeto.
//
// FONTE ÚNICA, NUNCA CÓPIA (decisão do Pe): personagem continua sendo o
// DrawerItem da gaveta (foto, ficha, vínculos, origemTerritorioId), lugar
// continua sendo o TerritorioStore::Territorio (artigos, ficha com a
// população), evento continua sendo o TimelineEvent, sistema o
// ConstrutorStore. Este store guarda só:
//   (a) os tipos que não existiam: facção, espécie, religião e idioma;
//   (b) os campos "de mundo" que os donos de fora não têm (nascimento,
//       governantes, fé...), guardados pela CHAVE do dono ("pers:<itemId>");
//   (c) os dados do mundo (nome, população total, ano de referência,
//       calendário próprio);
//   (d) as relações entre facções, com período;
//   (e) quais campos são segredo.
//
// Grava em <projeto>/world.json com espera de 600 ms depois da última
// mudança (mesma ideia do 56ef74d): digitar não regrava o arquivo a cada
// tecla. Projeto antigo sem world.json abre vazio e o arquivo só nasce na
// primeira mudança. Nada é apagado de vez: excluir manda pra lixeira interna
// (trashedAt) e dá pra restaurar.

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <optional>

class WorldStore : public QObject {
    Q_OBJECT
public:
    // Os quatro primeiros moram aqui; os outros pertencem a outros stores e
    // aparecem aqui só como chave de dono dos campos de mundo.
    enum class Kind { Faction, Species, Religion, Language, Place, Character, Item, Event, System };   // System = ConstrutorStore (04/12)

    static QString kindId(Kind kind);                       // "fac", "pers"...
    static std::optional<Kind> kindFromId(const QString& id);
    static bool isOwnKind(Kind kind);                       // mora neste store?
    static QString ownerKey(Kind kind, const QString& id);  // "fac:<id>"
    static bool splitOwnerKey(const QString& key, Kind* kind, QString* id);

    struct ArticleNode {
        QString id;
        QString name;
        bool folder = false;
        bool secret = false;         // artigo inteiro fora das exportações
        QString html;
        qint64 updatedAt = 0;
        qint64 trashedAt = 0;        // > 0 = na lixeira
        QList<ArticleNode> children;
    };

    struct Entity {
        QString id;
        Kind kind = Kind::Faction;
        QString name;
        QString subtitle;
        QString color;               // "#rrggbb"; vazio = cor padrão do tipo
        QString imageFile;           // relativo a imagesDir()
        qint64 createdAt = 0;
        qint64 updatedAt = 0;
        qint64 trashedAt = 0;
        QList<ArticleNode> articles;
    };

    // Relação entre duas facções. "from"/"to" são anos do mundo; "to" vazio =
    // continua até hoje. Fim exclusivo: guerra 305–318 já acabou em 318.
    struct Relation {
        QString id;
        QString a;
        QString b;
        QString kind;                // war | alliance | vassal | trade | hostility | truce
        QString name;
        std::optional<int> from;
        std::optional<int> to;
    };

    struct Month { QString name; int days = 30; };
    struct Moon  { QString name; int period = 29; int offset = 1; QString color; };   // offset = dia da 1ª lua cheia (desde o ano zero)
    struct Era   { QString name; QString abbr; int startYear = 0; };
    struct Calendar {
        QList<Month> months;
        QStringList weekdays;
        QList<Moon> moons;
        QList<Era> eras;
        int extraDays = 0;           // dias fora dos meses (ex.: "Dias da Vela")
        QString extraName;
        bool isEmpty() const { return months.isEmpty(); }
    };

    struct World {
        QString name;
        std::optional<qint64> population;
        int refYear = 0;             // ano em que os números digitados valem
        Calendar calendar;
    };

    explicit WorldStore(QObject* parent = nullptr);
    ~WorldStore() override;

    void setProjectRoot(const QString& root);   // grava o pendente do projeto anterior
    QString projectRoot() const { return m_root; }
    QString sidecarPath() const;
    QString imagesDir() const;
    bool load();
    bool flush();                                // grava agora se houver mudança
    bool hasPendingSave() const { return m_dirty; }

    // ---- mundo ----
    const World& world() const { return m_world; }
    bool setWorldName(const QString& name);
    bool setWorldPopulation(std::optional<qint64> population);
    bool setRefYear(int year);
    bool setCalendar(const Calendar& calendar);

    // ---- entidades próprias (facção, espécie, religião, idioma) ----
    QList<Entity> entities(Kind kind) const;     // sem as da lixeira
    QList<Entity> trashedEntities() const;
    const Entity* entity(const QString& id) const;
    QString addEntity(Kind kind, const QString& name);
    bool renameEntity(const QString& id, const QString& name);
    bool setEntitySubtitle(const QString& id, const QString& subtitle);
    bool setEntityColor(const QString& id, const QString& color);
    bool setEntityImage(const QString& id, const QByteArray& encoded, const QString& ext = QStringLiteral("jpg"));
    bool clearEntityImage(const QString& id);
    QString entityImagePath(const QString& id) const;   // absoluto ou vazio
    // Imagem de dono de fora que não tem onde guardar uma (sistema): campo "_image".
    bool setOwnerImage(const QString& owner, const QByteArray& encoded, const QString& ext = QStringLiteral("jpg"));
    bool clearOwnerImage(const QString& owner) { return setField(owner, QStringLiteral("_image"), QJsonValue()); }
    QString ownerImagePath(const QString& owner) const;
    bool trashEntity(const QString& id);
    bool restoreEntity(const QString& id);

    // ---- artigos das entidades próprias (parentId vazio = raiz) ----
    QString addArticle(const QString& entityId, const QString& parentId, bool folder, const QString& name);
    bool renameArticle(const QString& entityId, const QString& nodeId, const QString& name);
    bool setArticleHtml(const QString& entityId, const QString& nodeId, const QString& html);
    bool setArticleSecret(const QString& entityId, const QString& nodeId, bool secret);
    bool trashArticle(const QString& entityId, const QString& nodeId);
    bool restoreArticle(const QString& entityId, const QString& nodeId);
    const ArticleNode* article(const QString& entityId, const QString& nodeId) const;

    // ---- artigos de qualquer dono, pela chave ("pers:<itemId>", "fac:<id>"...).
    // Tipos próprios usam os artigos da entidade; os de fora (personagem, item,
    // evento) guardam aqui os artigos EXTRAS — o principal continua no dono
    // (documento da gaveta, texto do território).
    QList<ArticleNode> ownerArticles(const QString& owner) const;
    const ArticleNode* ownerArticle(const QString& owner, const QString& nodeId) const;
    QString addOwnerArticle(const QString& owner, const QString& parentId, bool folder, const QString& name);
    bool renameOwnerArticle(const QString& owner, const QString& nodeId, const QString& name);
    bool setOwnerArticleHtml(const QString& owner, const QString& nodeId, const QString& html);
    bool setOwnerArticleSecret(const QString& owner, const QString& nodeId, bool secret);
    bool trashOwnerArticle(const QString& owner, const QString& nodeId);
    bool restoreOwnerArticle(const QString& owner, const QString& nodeId);

    // ---- campos de mundo de qualquer dono ----
    QJsonValue field(const QString& owner, const QString& key) const;
    QJsonObject fields(const QString& owner) const { return m_fields.value(owner); }
    QStringList owners() const { return m_fields.keys(); }
    // Valor nulo, texto vazio ou lista vazia apagam o campo.
    bool setField(const QString& owner, const QString& key, const QJsonValue& value);
    bool isSecret(const QString& owner, const QString& key) const;
    bool setSecret(const QString& owner, const QString& key, bool secret);
    QStringList secretFields(const QString& owner) const { return m_secrets.value(owner); }

    // ---- relações entre facções ----
    const QList<Relation>& relations() const { return m_relations; }
    QList<Relation> relationsOf(const QString& factionId) const;
    QString addRelation(const Relation& relation);
    bool updateRelation(const Relation& relation);
    bool removeRelation(const QString& id);     // relação não tem lixeira: é só um vínculo

    static int saveDelayMs() { return 600; }

signals:
    void changed();

private:
    Entity* findEntity(const QString& id);
    QList<ArticleNode>* articleList(const QString& owner, bool create);
    void touchOwner(const QString& owner);
    void touch();
    bool save();
    void clearAll();

    QString m_root;
    World m_world;
    QList<Entity> m_entities;
    QHash<QString, QJsonObject> m_fields;
    QHash<QString, QStringList> m_secrets;
    QHash<QString, QList<ArticleNode>> m_ownerArticles;
    QList<Relation> m_relations;
    QTimer m_saveTimer;
    bool m_dirty = false;
};
