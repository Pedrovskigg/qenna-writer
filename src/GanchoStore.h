#pragma once

#include <QObject>
#include <QPair>
#include <QString>
#include <QVector>

// Ganchos (06/12/2026, Lab "Promessas", nome do Pe): o trecho que abre uma
// ponta na história e, depois, o trecho que a cumpre. Fica em
// `[projectRoot]/ganchos.json`.
//
// O trecho é guardado como texto + capítulo/cena (igual às Memórias), não
// como posição no documento: a posição muda a cada tecla e, em cena aberta
// sozinha, não bate com a do capítulo. Pra navegar, o app reabre o capítulo e
// procura o trecho.
class GanchoStore : public QObject {
    Q_OBJECT
public:
    // Onde o trecho está. sourceType: "chapter" | "scene".
    struct Passage {
        QString text;
        QString sourceType;
        QString manuscriptId;
        QString chapterId;
        int sceneIndex = -1;
        qint64 at = 0;          // ms desde epoch
        bool isValid() const { return !chapterId.isEmpty(); }
    };

    // Aberto = ponta solta; Cumprido = tem o trecho que paga; Pista falsa =
    // plantado pra enganar de propósito (sai das pontas soltas).
    enum class State { Open, Paid, Decoy };

    struct Gancho {
        QString id;
        QString name;
        State state = State::Open;
        Passage plant;
        Passage pay;
        QVector<Passage> echoes;   // trechos que voltam ao gancho depois de cumprido
        qint64 createdAt = 0;
        // Prazo (ideia do Pe, 06/12): fechar em até N capítulos depois do
        // plantado; 0 = sem prazo. warned = o aviso de prazo vencido já saiu
        // (não repete a cada troca de capítulo; mudar o prazo ou reabrir zera).
        int dueIn = 0;
        bool warned = false;
    };

    explicit GanchoStore(QObject* parent = nullptr);

    void setProjectRoot(const QString& root);
    bool load();
    bool save() const;

    const QVector<Gancho>& ganchos() const { return m_ganchos; }
    const Gancho* find(const QString& id) const;

    QString add(const QString& name, const Passage& plant, int dueIn = 0);   // devolve o id
    bool fulfill(const QString& id, const Passage& pay);
    bool addEcho(const QString& id, const Passage& echo);
    bool setDecoy(const QString& id, bool decoy);
    // Volta pra aberto: tira o cumprimento e os ecos.
    bool reopen(const QString& id);
    bool rename(const QString& id, const QString& name);
    bool setDueIn(const QString& id, int chapters);
    bool markWarned(const QString& id);
    bool remove(const QString& id);

    // Renomear um personagem troca o nome no texto; o trecho guardado é cópia
    // e não acompanha sozinho (mesmo caso das Memórias). Devolve quantos mudaram.
    int replaceInTexts(const QVector<QPair<QString, QString>>& terms);

    int openCount() const;

signals:
    void changed();

private:
    QString sidecarPath() const;
    Gancho* findMutable(const QString& id);
    void commit();

    QString m_root;
    QVector<Gancho> m_ganchos;
};
