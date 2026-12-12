#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

#include <functional>

class ConstrutorStore;
class ElementsStore;
class GanchoStore;
class GlossaryStore;
class MarkerStore;
class MemoriesStore;
class NotesStore;
class ProjectModel;
class QTimer;
class RemindersStore;
class TerritorioStore;
class WorldStore;

// Um item da lista de Recentes (a lista da Mesa).
struct RecentItem {
    // marker | comment | note | memory | gancho | reminder |
    // glossary | element | event | lousa | chapter | sequence (roteiro) | scene |
    // book | doc | place | system | fac | esp | rel | lang (WorldStore::kindId)
    QString kind;
    QString id;
    QString docKey;     // marcador/comentário: documento; Lousa: id do quadro
    QString text;
    QString where;      // "Capítulo 1", "Pensário", "Concluído"...
    qint64  at = 0;     // ms desde epoch
    bool    quote = false;   // trecho do texto do autor (sai em itálico)
};

// O motor dos Recentes (12/12/2026). Quase toda ferramenta já grava o dia e a
// hora de cada coisa: a lista nasce cheia até em projeto antigo, lendo essas
// datas na hora. O que não tem data no arquivo (livro, capítulo, cena, documento de
// gaveta, evento da Timeline, post-it da Lousa) o motor anota num diário do projeto (recentes.json), então
// só aparece da 3.2 em diante.
class RecentesFeed : public QObject {
    Q_OBJECT
public:
    explicit RecentesFeed(QObject* parent = nullptr);

    MarkerStore*    markers    = nullptr;
    NotesStore*     notes      = nullptr;
    MemoriesStore*  memories   = nullptr;
    GanchoStore*    ganchos    = nullptr;
    RemindersStore* reminders  = nullptr;
    GlossaryStore*  glossary   = nullptr;
    ElementsStore*  elements   = nullptr;
    ProjectModel*    project   = nullptr;
    TerritorioStore* places    = nullptr;
    ConstrutorStore* systems   = nullptr;
    WorldStore*      world     = nullptr;
    // Nome do documento pra mostrar embaixo do item ("" = não existe mais).
    std::function<QString(const QString& docKey)> docLabel;
    std::function<QString(const QString& chapterId)> chapterLabel;

    void connectStores();                       // depois de preencher os ponteiros
    void setProjectRoot(const QString& root);   // depois de os stores carregarem

    QVector<RecentItem> items(int limit = 200) const;

    // Diário: o que não tem data no próprio arquivo.
    void logEvent(const QString& id, const QString& title);
    void logLousa(const QString& id, const QString& board, const QString& text);
    // A Lousa/Timeline salvou: o texto do item pode ter mudado, ou ele sumiu.
    // `textOf` devolve o texto atual; nulo = foi apagado.
    void refreshLogged(const QString& kind, const QString& board,
                       const std::function<QString(const QString& id)>& textOf);
    void flush();

signals:
    void changed();

private:
    struct Entry { QString kind, id, docKey, text; qint64 at = 0; };
    void load();
    void touch();                 // avisa (agrupado) que a lista mudou
    void baseline();              // o que já existe agora é a linha de partida
    void syncProject();           // livro, capítulo, cena e documento que nasceram
    void log(const Entry& e);
    void scheduleSave();

    QString        m_root;
    QVector<Entry> m_log;
    QSet<QString>  m_known;       // "tipo:id"; só cresce (voltar da Lixeira não é nascer)
    bool           m_ready = false;
    bool           m_dirty = false;
    QTimer*        m_touch = nullptr;
    QTimer*        m_save  = nullptr;
    QTimer*        m_sync  = nullptr;
};
