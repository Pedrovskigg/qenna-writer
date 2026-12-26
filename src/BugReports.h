#pragma once
// "Reportar um bug" (Configurações), desenho do Pe aprovado no Lab de 25/11/2026.
//
// Cada relato passa por 3 estágios: enviado (vermelho), em andamento (amarelo,
// quando o autor responde) e resolvido (verde, com a versão do conserto). Todo
// relato é público (decisão do Pe, 25/11: mostra o serviço e quem chega vê se o
// bug já foi contado); "Meus bugs" acha os da pessoa pelo id anônimo do app, o
// mesmo das reações. No app do autor (com a chave) a seção vira a "Central de bugs".
//
// Mora no mesmo servidor dos comentários (tools/comentarios-worker), rotas /bugs.
// Cada relato tem um protocolo (QW-XXXXX), que nasce junto com o formulário: a
// pessoa pode mandar print ou vídeo por e-mail com ele no assunto.

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

struct BugReport {
    qint64 id = 0;
    QString code, name, title, body, steps, env;
    QString stage = QStringLiteral("sent");   // sent | work | done
    QString reply, version;
    QDateTime at, replyAt, updated;
};

// As mensagens do autor num relato. O servidor guarda um texto só por relato (e
// a 3.0 mostra esse texto inteiro), então cada mensagem entra com uma linha de
// data: "— 2026-12-12 20:28 —". Quando é a pessoa que relatou, a linha leva o
// nome dela: "— 2026-12-26 20:10 · Nome —" (quem grava essa é o servidor).
struct BugMessage { QDateTime at; QString text; QString from; };   // from vazio = o autor
QList<BugMessage> splitBugReply(const QString& reply, const QDateTime& replyAt);
QString joinBugReply(const QList<BugMessage>& messages);

class BugFeed : public QObject {
    Q_OBJECT
public:
    static BugFeed* instance();

    bool enabled() const;
    bool isAuthor() const;

    // O protocolo do próximo relato: sorteado uma vez e guardado até o envio
    // (fechar e abrir as Configurações não troca o código que a pessoa já copiou).
    QString draftCode();

    void fetchMine();
    void fetchPublic();
    void fetchAll();          // só o autor
    QList<BugReport> mine() const { return m_mine; }
    QList<BugReport> publicBugs() const { return m_public; }
    QList<BugReport> all() const { return m_all; }
    bool mineLoaded() const { return m_mineLoaded; }
    bool publicLoaded() const { return m_publicLoaded; }
    bool allLoaded() const { return m_allLoaded; }

    void submit(const QString& name, const QString& title, const QString& body,
                const QString& steps, const QString& env);
    void update(qint64 id, const QString& stage, const QString& reply, const QString& version);
    void remove(qint64 id);
    void reply(qint64 id, const QString& text);   // quem abriu o relato responde
    // A última mensagem é de quem relatou: o relato espera o autor.
    static bool waitsAuthor(const BugReport& b);

    // Algum relato da pessoa mudou de estágio ou ganhou resposta desde a última
    // visita à seção (o pontinho no trilho das Configurações).
    bool hasNews() const;
    void markSeen();

signals:
    void changed();
    void submitted(const QString& code);
    void failed(const QString& reason);   // empty, too-long, no-links, slow-down, banned, network
    void updated(qint64 id, bool ok);     // resposta/estágio do autor: chegou no servidor ou não
    void replied(qint64 id, const QString& error);   // vazio = foi; senão, os motivos de failed()
    void conflict(qint64 id);             // chegou mensagem nova enquanto se escrevia: nada foi gravado
    void adminKeyRejected();

private:
    explicit BugFeed(QObject* parent = nullptr);
    static QString newCode();
    static QString seenKey(const BugReport& b);

    QList<BugReport> m_mine, m_all, m_public;
    bool m_mineLoaded = false, m_publicLoaded = false, m_allLoaded = false;
};
