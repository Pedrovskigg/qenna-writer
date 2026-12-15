#pragma once

#include <QHash>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

// Dados do Criador de Mundos — a store de Territórios (geografia do mundo
// fictício). Espelha o ConstrutorStore (árvore recursiva + menções + sidecar
// JSON), mas sem o conceito de categoria/slider (Território não tem "quão
// rígido é esse eixo").
// Persiste em `territorios.json` no root do projeto (sidecar, como
// ConstrutorStore/NotesStore).
class TerritorioStore : public QObject {
    Q_OBJECT
public:
    // Folder = pasta que pode ter pastas/docs dentro; Doc = documento em si.
    // (Vocabulário do Explorador de Território, não "Regra/Seção" do
    // Construtor — geografia não tem regra.)
    enum class NodeType { Folder, Doc };

    struct Node {
        QString id;
        QString name;
        NodeType type = NodeType::Folder;
        QString content;
        qint64 updatedAt = 0;
        QList<Node> children;
        QStringList tags;      // tags livres (as mesmas dos documentos)
    };

    // Um trecho do manuscrito vinculado a este território (ou a um nó
    // específico dele) via "Salvar como menção ao Território..." na
    // mini-toolbar de seleção. Snapshot imutável — só cria/remove, nunca
    // edita (mesma filosofia de ConstrutorStore::Mention/MemoriesStore::Memory).
    struct Mention {
        QString id;
        QString text;          // snapshot do trecho selecionado
        QString nodeId;        // vazio = menção do território como um todo
        QString sourceType;    // "chapter" | "scene" | "drawer" | ""
        QString sourceLabel;   // rótulo pronto: "Capítulo 3 — Cena 2"
        QString chapterId;
        int     sceneIndex = -1;
        QString manuscriptId;
        QString itemId;
        QString category;      // livre: "guerra" | "criatura" | "batalha" | "" ...
        qint64  createdAt = 0;
    };

    struct ProfileField {
        QString id;
        QString name;
        QString value;
    };

    struct Territorio {
        QString id;
        QString name;
        QString content;       // lore/resumo — dobra como corpo da página e
                                // como texto do tooltip (truncado) do Seletor
        QMap<QString, QString> profile; // optional built-in fields, stable keys
        QList<ProfileField> customFields;
        QString avatarDataUrl; // imagem do círculo do Seletor (data URL)
        qint64  createdAt = 0;
        qint64  updatedAt = 0;
        QList<Node> nodes;
        QList<Mention> mentions;
        QStringList tags;      // tags livres (as mesmas dos documentos)
    };

    // Vínculo entre dois Territórios (a linha do Seletor). Ao contrário do
    // CharacterBond/BondsLayer (que só gera um doc avulso pré-preenchido via
    // MainWindow::createDocFromBond), este carrega um documento PRÓPRIO e
    // vivo — reabre sempre o mesmo conteúdo ao clicar na linha.
    struct TerritorioLink {
        QString id;
        QString fromTerritorioId;
        QString toTerritorioId;
        QString color;
        QString docContent;    // HTML — guerra/aliança/história compartilhada
        qint64  createdAt = 0;
        qint64  updatedAt = 0;
    };

    explicit TerritorioStore(QObject* parent = nullptr);

    void setProjectRoot(const QString& root);
    bool load();
    bool save() const;

    const QList<Territorio>& territorios() const { return m_territorios; }
    const Territorio* territorio(const QString& id) const;

    const QList<TerritorioLink>& links() const { return m_links; }
    const TerritorioLink* link(const QString& id) const;
    const TerritorioLink* linkBetween(const QString& aId, const QString& bId) const;

    // CRUD — territórios
    QString addTerritorio(const QString& name);
    // Lugar provisório (Criador, galáxia): o astro que só foi clicado. Existe pra ficha abrir, mas não vai pro disco
    // nem aparece em territorios(); a primeira coisa escrita nele faz virar de verdade (promoted).
    QString addProvisional(const QString& name);
    void renameProvisional(const QString& id, const QString& name);
    bool isProvisional(const QString& id) const;
    void promote(const QString& id) { findTerritorio(id); save(); emit changed(); }
    bool updateTerritorio(const QString& id, const QString& name);
    bool updateTerritorioContent(const QString& id, const QString& content);
    bool updateTerritorioAvatar(const QString& id, const QString& avatarDataUrl);
    bool setProfileValue(const QString& id, const QString& key, const QString& value);
    QString addProfileField(const QString& id);
    bool updateProfileField(const QString& id, const QString& fieldId, const QString& name, const QString& value);
    bool removeProfileField(const QString& id, const QString& fieldId);
    bool removeTerritorio(const QString& id);
    bool insertTerritorio(const Territorio& t);
    // Lixeira (14/12): nada some de vez. A ficha sai das listas e do mapa e volta inteira, com as ligações.
    struct Trashed { Territorio t; QList<TerritorioLink> links; qint64 trashedAt = 0; };
    bool trashTerritorio(const QString& id);
    bool restoreTerritorio(const QString& id);
    const QList<Trashed>& trashed() const { return m_trash; }   // volta um lugar tirado (o refazer do mapa do mundo real)
    bool setTerritorioTags(const QString& id, const QStringList& tags);

    // CRUD — nós (parentNodeId vazio = filho direto do território)
    QString addNode(const QString& territorioId, const QString& parentNodeId,
                    NodeType type, const QString& name);
    bool updateNode(const QString& territorioId, const QString& nodeId,
                    const QString& name, const QString& content);
    bool removeNode(const QString& territorioId, const QString& nodeId);
    bool setNodeTags(const QString& territorioId, const QString& nodeId, const QStringList& tags);

    // CRUD — menções (nodeId vazio = menção no nível do território)

    // Aplica trocas de nome no TEXTO das menções (pares antigo->novo). O trecho
    // guardado é um SNAPSHOT do manuscrito, não uma referência: quando o
    // manuscrito é renomeado, a citação continua mostrando o nome antigo.
    // Mesmo caso de DialogueStore/MemoriesStore. Retorna quantas mudaram.
    int replaceInMentionTexts(const QVector<QPair<QString, QString>>& terms);

    QString addMention(const QString& territorioId, const Mention& mention);
    bool removeMention(const QString& territorioId, const QString& mentionId);

    // CRUD — vínculos entre territórios
    QString addLink(const QString& fromTerritorioId, const QString& toTerritorioId,
                    const QString& color = QString());
    bool updateLinkContent(const QString& linkId, const QString& docContent);
    bool removeLink(const QString& linkId);
    // remove todos os vínculos que referenciam o território (usado ao excluir)
    bool removeLinksForTerritorio(const QString& territorioId);

signals:
    void changed();
    void promoted(const QString& id);   // o lugar provisório virou de verdade

private:
    Territorio* findTerritorio(const QString& id);
    Territorio territorioFromJson(const QJsonObject& o);
    QJsonObject territorioToJson(const Territorio& t) const;
    QList<Trashed> m_trash;
    static Node* findNode(QList<Node>& nodes, const QString& id);
    static bool removeNodeRecursive(QList<Node>& nodes, const QString& id);
    QString sidecarPath() const;
    // 3.0: a imagem do território mora em territorio-images/<id>.<ext>, não mais embutida no JSON.
    // Em memória continua data URL (quem desenha não muda). Guarda o que já está no disco pra não regravar.
    QString writeAvatarFile(const Territorio& t) const;   // "" = não deu, fica embutida
    mutable QHash<QString, QPair<size_t, QString>> m_avatarOnDisk;   // id → (hash da data URL, caminho relativo)

    QString m_root;
    QList<Territorio> m_territorios;
    QList<Territorio> m_provisional;
    QList<TerritorioLink> m_links;
};
