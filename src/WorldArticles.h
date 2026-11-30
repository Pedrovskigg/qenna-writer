#pragma once

// Criador de Mundos 3.0 — o livro de artigos (etapa 3).
// Uma árvore só de textos por dono, cada texto lido e gravado no lugar dele:
//   "main"    → o texto principal do dono: o texto do território (Lugar) ou o
//               DOCUMENTO DA GAVETA (Personagem/Item) — fonte única, nunca cópia;
//   "p:<id>"  → artigos e pastas do território (TerritorioStore::Node);
//   "w:<id>"  → artigos e pastas guardados no WorldStore (tipos próprios e os
//               extras de personagem, item e evento);
//   "virtual" → "Visão geral" de quem ainda não tem texto nenhum: vira artigo
//               de verdade na primeira letra digitada (abrir não cria nada).
// Marcador, comentário, memória e segredo NÃO vão pro HTML (o documento da
// gaveta é o mesmo do editor principal): ficam no campo "_marks" do dono,
// com a posição e o trecho, igual ao MarkerStore do editor.

#include "WorldCatalog.h"

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QString>

class WorldArticles {
public:
    struct Node {
        QString id;
        QString name;
        bool folder = false;
        bool secret = false;
        bool editable = true;
        QString note;                 // por que não dá pra editar aqui
        QList<Node> children;
    };

    struct Mark {
        QString id;
        QString kind;                 // bm | cm | mem | sec
        QString art;                  // id do artigo
        int start = 0;
        int end = 0;
        QString text;                 // o trecho, pra achar de novo se o texto mudou
        QString note;                 // comentário
        QString memId;                // id da memória no Pensário
    };

    struct Mention {
        QString owner;                // quem menciona
        QString art;
        QString artName;
        bool secret = false;          // só aparece dentro de segredo
    };

    struct NameHit {
        int start = 0;
        int length = 0;
        QString key;                  // dono mencionado
    };

    explicit WorldArticles(WorldCatalog* catalog) : m_cat(catalog) {}

    QList<Node> tree(const QString& owner) const;
    QString firstArticle(const QString& owner) const;
    QString title(const QString& owner, const QString& art) const;
    QStringList path(const QString& owner, const QString& art) const;   // pastas acima
    QString html(const QString& owner, const QString& art) const;
    bool editable(const QString& owner, const QString& art, QString* note = nullptr) const;
    // Devolve o id efetivo ("virtual" vira o id do artigo criado).
    QString setHtml(const QString& owner, const QString& art, const QString& html);
    QString add(const QString& owner, const QString& parentFolder, bool folder, const QString& name);
    bool rename(const QString& owner, const QString& art, const QString& name);
    bool isSecret(const QString& owner, const QString& art) const;
    bool setSecret(const QString& owner, const QString& art, bool secret);
    bool trash(const QString& owner, const QString& art);
    bool canTrash(const QString& owner, const QString& art) const;
    bool isFolder(const QString& owner, const QString& art) const;

    QList<Mark> marks(const QString& owner) const;
    QList<Mark> marksOf(const QString& owner, const QString& art) const;
    void setMarksOf(const QString& owner, const QString& art, const QList<Mark>& list);
    QString addMark(const QString& owner, Mark mark);
    bool removeMark(const QString& owner, const QString& id);
    bool setMarkNote(const QString& owner, const QString& id, const QString& note);
    static QString newMarkId();

    // Menções automáticas: nome de qualquer coisa do mundo no texto.
    QList<NameHit> findNames(const QString& plain, const QString& selfKey) const;
    QList<Mention> mentionsTo(const QString& key, bool hideSecrets) const;
    void invalidateNames() { m_namesDirty = true; }

private:
    QJsonObject flags(const QString& owner) const;
    void setFlag(const QString& owner, const QString& art, const QString& key, const QJsonValue& v);
    void ensureNames() const;
    QString plainOf(const QString& owner, const QString& art) const;

    WorldCatalog* m_cat;
    mutable bool m_namesDirty = true;
    mutable QRegularExpression m_namesRx;
    mutable QHash<QString, QString> m_nameToKey;
    mutable QHash<QString, QString> m_plainCache;
};
