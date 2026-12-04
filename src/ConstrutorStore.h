#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

// Dados de worldbuilding estruturado — a store do Construtor.
// Persiste em `construtor.json` no root do projeto (sidecar, como NotesStore).
// Cada projeto tem sua própria lista de sistemas; cada sistema é uma árvore de
// nós (Regra ou Seção) de profundidade ilimitada.
class ConstrutorStore : public QObject {
    Q_OBJECT
public:
    enum class NodeType { Rule, Section };

    struct Node {
        QString id;
        QString name;
        NodeType type = NodeType::Section;
        QString content;
        qint64 updatedAt = 0;
        QList<Node> children;
        QStringList tags;      // tags livres (as mesmas dos documentos)
        // Criador 3.0 (04/12/2026): regra secreta fica fora das exportações e do
        // "como o leitor vê"; hint = a pergunta do modelo da área, que aparece
        // dentro da regra vazia e some quando ela ganha texto.
        bool secret = false;
        QString hint;
    };

    // Lixeira obrigatória: regra ou seção apagada fica guardada com o lugar
    // de onde saiu, e volta pra lá no Desfazer (ou no menu da lixeira).
    struct TrashedNode {
        Node node;
        QString parentId;      // vazio = raiz do sistema
        int index = 0;
        qint64 trashedAt = 0;
    };

    // Um trecho do manuscrito vinculado a este sistema (ou a um nó específico
    // dele) via "Salvar como menção ao sistema..." na mini-toolbar de seleção.
    // Snapshot imutável — só cria/remove, nunca edita (mesma filosofia de
    // MemoriesStore::Memory).
    struct Mention {
        QString id;
        QString text;          // snapshot do trecho selecionado
        QString nodeId;        // vazio = menção do sistema como um todo
        QString sourceType;    // "chapter" | "scene" | "drawer" | ""
        QString sourceLabel;   // rótulo pronto: "Capítulo 3 — Cena 2"
        QString chapterId;
        int     sceneIndex = -1;
        QString manuscriptId;
        QString itemId;
        qint64  createdAt = 0;
    };

    struct System {
        QString id;
        QString name;
        QString categoryId;
        int sliderIndex = 0;
        qint64 createdAt = 0;
        qint64 updatedAt = 0;
        QString content; // resumo/parecer geral do sistema, sem nó selecionado
        QList<Node> nodes;
        QList<Mention> mentions;
        // Território(s) do Criador de Mundos a que este sistema pertence —
        // vazio = global (aparece em qualquer território selecionado). IDs
        // de TerritorioStore::Territorio; ConstrutorStore não depende de
        // TerritorioStore, só guarda os IDs soltos.
        QStringList territoryIds;
        QStringList tags;      // tags livres (as mesmas dos documentos)
        QList<TrashedNode> trash;
        qint64 trashedAt = 0;  // > 0 só na lista de sistemas na lixeira
    };

    struct CategoryWaypoint {
        QString label;
        QString tooltip;
        QStringList favors;   // "Favorece" — até 10, ordenados por relevância
        QStringList demands;  // "Exige" — até 10, ordenados por relevância
    };

    struct Category {
        QString id;
        QString displayName;
        QList<CategoryWaypoint> waypoints;
    };

    explicit ConstrutorStore(QObject* parent = nullptr);

    void setProjectRoot(const QString& root);
    bool load();
    bool save() const;

    const QList<System>& systems() const { return m_systems; }
    const System* system(const QString& id) const;

    // CRUD — sistemas
    QString addSystem(const QString& name, const QString& categoryId, int sliderIndex);
    bool updateSystem(const QString& id, const QString& name, int sliderIndex);
    bool updateSystemContent(const QString& id, const QString& content);
    bool setSystemTags(const QString& id, const QStringList& tags);
    bool setNodeTags(const QString& systemId, const QString& nodeId, const QStringList& tags);
    bool updateSystemTerritories(const QString& id, const QStringList& territoryIds);
    // Manda o sistema pra lixeira (nada é apagado de vez: o Pe perdeu uma
    // pasta inteira num bug de exclusão). removeSystem faz o mesmo.
    bool removeSystem(const QString& id);
    bool trashSystem(const QString& id) { return removeSystem(id); }
    bool restoreSystem(const QString& id);
    const QList<System>& trashedSystems() const { return m_trashedSystems; }
    bool setSystemCategory(const QString& id, const QString& categoryId, int sliderIndex);
    bool renameSystem(const QString& id, const QString& name);
    bool setSliderIndex(const QString& id, int sliderIndex);
    // Remove um território excluído de todos os sistemas que o tinham
    // marcado — chamado ao excluir um Território no Criador de Mundos, pra
    // não deixar territoryIds órfão apontando pra um território inexistente.
    void removeTerritoryFromAllSystems(const QString& territorioId);

    // CRUD — nós (parentNodeId vazio = filho direto do sistema)
    // index < 0 = no fim da lista.
    QString addNode(const QString& systemId, const QString& parentNodeId,
                    NodeType type, const QString& name, int index = -1, const QString& hint = QString());
    bool updateNode(const QString& systemId, const QString& nodeId,
                    const QString& name, const QString& content);
    // Manda pra lixeira do sistema (com o lugar de onde saiu).
    bool removeNode(const QString& systemId, const QString& nodeId);
    bool restoreNode(const QString& systemId, const QString& nodeId);
    bool moveNode(const QString& systemId, const QString& nodeId, int delta);   // -1 sobe, +1 desce
    bool setNodeSecret(const QString& systemId, const QString& nodeId, bool secret);
    // Monta seções e regras de uma vez (o modelo da área), com um save só.
    struct Draft { QString name; NodeType type = NodeType::Rule; QString hint; QList<Draft> children; };
    bool addNodes(const QString& systemId, const QList<Draft>& drafts);
    static const Node* findNodeIn(const QList<Node>& nodes, const QString& id);

    // CRUD — menções (nodeId vazio = menção no nível do sistema)

    // Aplica trocas de nome no TEXTO das menções (pares antigo->novo). O trecho
    // guardado é um SNAPSHOT do manuscrito, não uma referência: quando o
    // manuscrito é renomeado, a citação continua mostrando o nome antigo.
    // Mesmo caso de DialogueStore/MemoriesStore. Retorna quantas mudaram.
    int replaceInMentionTexts(const QVector<QPair<QString, QString>>& terms);

    QString addMention(const QString& systemId, const Mention& mention);
    bool removeMention(const QString& systemId, const QString& mentionId);

    // Definições de categorias (estático, não varia por projeto)
    static const QList<Category>& categories();
    static const Category* categoryById(const QString& id);

signals:
    void changed();

private:
    System* findSystem(const QString& id);
    static Node* findNode(QList<Node>& nodes, const QString& id);
    static bool removeNodeRecursive(QList<Node>& nodes, const QString& id);
    QString sidecarPath() const;

    void commit();

    QString m_root;
    QList<System> m_systems;
    QList<System> m_trashedSystems;
};
