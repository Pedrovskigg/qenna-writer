#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTextFormat>
#include <QVector>

class QTextCursor;
class QTextDocument;

// Trechos (23/12/2026, desenho do Pe, Lab "Trechos"): um pedaço do texto que o
// autor marca pra decidir depois. Dois tipos moram aqui:
//   Incerto   — "não sei se fica": aparece apagadinho, dá pra ler a cena sem ele
//               e, se quiser, ele sai da contagem de palavras (o texto fantasma
//               que o Alexander pediu).
//   Reescrita — o trecho tem versões no mesmo lugar; a da página é a atual e as
//               outras ficam guardadas aqui.
// O terceiro tipo do painel, "Revisar depois", é o marcador com comentário
// marcado como tarefa (MarkerStore): o painel só mostra os dois juntos.
//
// Arquivo: [projectRoot]/trechos.json. O capítulo em si não muda: a marca vive
// numa propriedade do QTextCharFormat (some no toHtml), igual aos marcadores
// comentados. Ao abrir o documento, o trecho é reencontrado pelo TEXTO (mais o
// que vem antes dele, pra desempatar), então funciona no capítulo, na cena
// aberta sozinha e no livro inteiro. Ao gravar, a posição e o texto atuais
// voltam pra cá.
class TrechoStore : public QObject {
    Q_OBJECT
public:
    static constexpr int TrechoIdProperty = QTextFormat::UserProperty + 0xB0;
    // Reescrita: qual versão está na página. Mora no texto (e não só aqui)
    // pra que um Ctrl+Z depois de trocar de versão devolva a versão certa
    // sem gravar uma por cima da outra.
    static constexpr int TrechoVersionProperty = QTextFormat::UserProperty + 0xB1;

    enum class Type { Incerto, Reescrita };

    struct Entry {
        QString id;
        Type type = Type::Incerto;
        QString docKey;          // chave do capítulo (DocCache::chapterKey)
        QString text;            // texto atual do trecho (plano)
        QString before;          // até 40 caracteres antes dele, pra desempatar
        int sceneIndex = -1;     // cena do capítulo onde ele está (-1 = não sei)
        qint64 createdAt = 0;
        bool countWords = true;  // Incerto: false = fora da contagem
        QStringList versions;    // Reescrita: HTML de cada versão
        int current = 0;         // Reescrita: a versão que está na página
        bool settled = false;    // decidido (ficou/saiu/escolheu): some da tela, fica guardado
        bool missing = false;    // não achado no capítulo da última vez (apagado à mão)
    };

    struct Range { QString id; int from = 0; int to = 0; int version = -1; };

    explicit TrechoStore(QObject* parent = nullptr);

    void setProjectRoot(const QString& root);
    bool load();
    bool save() const;

    // Reencontra os trechos do docKey no documento e põe a marca neles.
    // [from, to) limita a busca (livro inteiro: o pedaço do capítulo);
    // sceneIndex >= 0 = o documento é só essa cena.
    void applyToDocument(const QString& docKey, QTextDocument* doc, int from = 0, int to = -1, int sceneIndex = -1);
    // Lê a marca do documento e atualiza texto/posição/versão atual.
    // wholeChapter: o documento tem o capítulo todo (sumiu = apagado).
    void captureFromDocument(const QString& docKey, QTextDocument* doc, int from = 0, int to = -1,
                             int sceneIndex = -1, bool wholeChapter = true);

    // Marca a seleção. Reescrita já nasce com duas versões iguais (a original
    // guardada, a nova na página). Devolve o id.
    QString addFromSelection(const QString& docKey, QTextCursor& cursor, Type type, int sceneIndex);

    // Onde estão as marcas no documento agora (uma por id, contíguas unidas).
    static QVector<Range> rangesIn(QTextDocument* doc, int from = 0, int to = -1);
    static QString idAt(QTextDocument* doc, int position);
    static void clearMark(QTextDocument* doc, const QString& id);
    static void markRange(QTextDocument* doc, int from, int to, const QString& id, int version = -1);

    // Anti-vazamento: o que foi digitado na borda de saída do trecho não entra nele.
    static bool stripInherited(QTextDocument* doc, int from, int to);

    const Entry* find(const QString& id) const;
    Entry* findMutable(const QString& id);
    QVector<Entry> visibleEntries() const;   // não decididos e achados
    bool hasEntriesFor(const QString& docKey) const;

    void setCountWords(const QString& id, bool count);
    void settle(const QString& id);
    // Palavras dos incertos fora da conta, por capítulo.
    int excludedWords(const QString& chapterId, int sceneIndex = -1) const;

    void touch(const QString& id);   // avisa mudança (e grava)

    static QString chapterIdOfKey(const QString& docKey);

signals:
    void changed();

private:
    QString sidecarPath() const;

    QString m_root;
    QVector<Entry> m_entries;
};
