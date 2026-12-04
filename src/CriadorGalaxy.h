#pragma once

// Criador de Mundos — a galáxia do projeto, sem tela (Lab "Casa da galáxia", aprovado pelo Pe em 03/12).
// Embrulha o arquivo .qgal que o Mapa Galáctico usa: lê, responde a árvore (território → sistema → planeta → lua,
// construção, lugar), cria, renomeia e tira, e grava. O Mapa é dono do arquivo também: quem sai de foco grava, quem
// entra relê se mudou (o Mapa faz o mesmo em galaxy::Panel).
//
// Ficha de um astro = um Lugar do Criador (TerritorioStore). Pra não encher o projeto de lugares vazios, o astro só
// clicado ganha um Lugar provisório, que vira de verdade na primeira coisa escrita nele.

#include "galaxy/GalaxyDoc.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

class QTimer;
class TerritorioStore;
class WorldStore;

class GalaxyWorld : public QObject {
    Q_OBJECT
public:
    enum class Kind { None, Galaxy, Region, System, Planet, Moon, Place, Build };

    explicit GalaxyWorld(QObject* parent = nullptr);
    ~GalaxyWorld() override;

    void setProject(const QString& root, TerritorioStore* places, WorldStore* world);
    bool available() const { return !m_file.isEmpty(); }   // o mapa ativo do projeto é uma galáxia
    bool loaded() const { return m_doc != nullptr; }
    void refresh();      // o mapa ativo mudou, ou o arquivo mudou no disco: lê de novo (em segundo plano)
    void flush();        // grava o que está pendente, já
    galaxy::Doc* doc() const { return m_doc.get(); }

    // ---- o que é cada chave
    static QString openSpace() { return QStringLiteral("~"); }   // a linha "Espaço aberto" da árvore
    Kind kindOf(const QString& key) const;
    bool exists(const QString& key) const;
    bool isWorld(const QString& key) const { const Kind k = kindOf(key); return k == Kind::Planet || k == Kind::Moon; }
    bool isGhost(const QString& key) const;                // sugestão ainda não aceita no Mapa
    QString label(const QString& key) const;
    QString kindName(const QString& key) const;            // "Planeta"
    QString subtitle(const QString& key) const;            // "Temperado, capital"
    QString sentenceHtml(const QString& key) const;        // links em <a href="astro:<chave>">
    QString parentOf(const QString& key) const;            // "" = a galáxia é a mãe
    QStringList pathOf(const QString& key) const;          // da galáxia até a chave
    QStringList children(const QString& key) const;
    // Navegador: só o que o autor escolheu é da história. No Astrônomo, tudo é.
    bool nav() const { return m_doc && !m_doc->opts.free; }
    bool isMine(const QString& key) const;
    QStringList storyKids(const QString& key) const;       // o que o explorador mostra dentro da chave
    QStringList storyOf(const QString& sys) const;         // os mundos da história num sistema (lua só se o planeta dela não é)
    QString flatSys(const QString& world) const;           // o sistema, quando o mundo aparece direto no território
    int mapOnly(const QString& sys) const;                 // quantos planetas do sistema estão só no mapa
    int sysCount(const QString& region) const;             // sistemas com mundo, num território
    void proclaim(const QString& key);
    void retire(const QString& key);                       // "Tirar da história": continua no mapa, e o texto fica guardado
    bool loading() const { return m_loading; }
    void settle();                                         // quem vai mexer termina a leitura em curso antes: senão a mudança se perderia
    void mirror(const galaxy::Doc& live);                  // o mapa vivo proclamou: aparece já, sem esperar a releitura
    QStringList regions() const;
    QStringList loose() const;                             // sistemas e mundos soltos sem território
    QStringList looseMine() const;                         // deles, os que o autor tocou (na galáxia livre, todos)
    bool isFree() const { return m_doc && m_doc->opts.free; }   // Astrônomo: só existe o que o autor cria
    QString file() const { return m_file; }
    QStringList systems() const;                           // à vista
    QStringList search(const QString& text, int limit = 200) const;   // no Navegador, só a história
    QString ancestor(const QString& key, Kind k, bool self = true) const;
    QString sysOf(const QString& key) const { return ancestor(key, Kind::System); }
    QString worldOf(const QString& key) const;             // o planeta (ou a lua solta) em que a chave está
    QString regionOf(const QString& key) const { return ancestor(key, Kind::Region); }
    galaxy::Body* bodyOf(const QString& key) const;
    galaxy::System* systemOf(const QString& key) const;    // o System de qualquer coisa dentro dele
    galaxy::Build* buildOf(const QString& key) const;
    bool position(const QString& key, double& x, double& y) const;
    QColor starColor(const QString& sysKey) const;
    QString starName(const QString& sysKey) const;
    QList<QPair<QString, QString>> tech(const QString& key) const;   // a ficha técnica: rótulo e valor
    QString techSummary(const QString& key) const;

    // ---- a ponte com as fichas
    QString placeOf(const QString& key, bool provisional = true);   // o Lugar do astro ("" se não há e não pode criar)
    QString keyOfPlace(const QString& placeId) const;

    // ---- mexer (cada mudança entra no desfazer)
    void rename(const QString& key, const QString& name);
    QString createRegion();
    QString createSystem(const QString& parent);
    QString createPlanet(const QString& parent);           // em sistema; em território ou na galáxia, mundo solto
    QString createMoon(const QString& planet);
    QString createPlace(const QString& parent);
    QString createBuild(const QString& parent, const std::string& type);
    int remove(const QString& key);        // o número dele no desfazer (0 = não saiu)

    // ---- as ferramentas do ver de perto. Cada uma vale na hora, no arquivo do mapa, e entra no desfazer.
    static const std::vector<galaxy::Type>& worldTypes(bool moon);
    static const std::vector<galaxy::StarKind>& starKinds();
    static const galaxy::Body* sampleBody(galaxy::Type t);   // um mundo de mostruário, pro ícone do tipo
    static QString typeName(galaxy::Type t);
    static QString starKindName(galaxy::StarKind k);
    static QColor kindColor(galaxy::StarKind k);
    void setType(const QString& key, galaxy::Type t);
    void toggleRings(const QString& key);
    void newFace(const QString& key);                        // mesmo tipo, outro desenho
    void setStar(const QString& sysKey, galaxy::StarKind k);
    void setModel(const QString& key, const std::string& type);
    galaxy::Casa casaOf(const QString& key) const;
    double sizeOf(const QString& key) const;
    // ao vivo, enquanto se arrasta; commit() grava e põe no desfazer o que estava antes
    void beginLive(const QString& key);
    void beginLiveOnce(const QString& key) { if (key != m_liveKey) beginLive(key); }
    void liveOrbit(const QString& key, double r, double a);
    void livePin(const QString& key, double lat, double lon);
    void liveSize(const QString& key, double s);
    void liveSlot(const QString& planet, int index);         // a posição do planeta entre as órbitas do sistema
    void commit();
    void bornOrbit(const QString& key, double r, double a);   // onde a coisa acabou de nascer, sem passo à parte no desfazer
    void bornPin(const QString& key, double lat, double lon);
    // o que a ficha técnica mostra em volta do mundo: rótulo, valor e onde a linha encosta
    struct Call { QString label, value, anchor, key; };
    QList<Call> plate(const QString& key, bool right) const;

    bool canUndo() const { return !m_undo.empty(); }
    QString undo();                       // desfaz a última; devolve o que era
    bool undoStep(int id);                // uma específica (o "Desfazer" do aviso)
    void touch();        // o documento mudou: grava daqui a pouco e avisa

signals:
    void loadedChanged();      // a galáxia chegou, trocou ou foi embora
    void changed();            // mudou alguma coisa nela
    void edited(const QString& what, int undoId);   // uma ferramenta mexeu: o aviso, com o desfazer

private:
    void load();
    void take(std::unique_ptr<galaxy::Doc> d, const QJsonObject& o);
    void saveNow();
    void onPromoted(const QString& placeId);
    QString uniqueName(const QString& base) const;

    QString m_root, m_file;
    QDateTime m_stamp;
    qint64 m_size = -1;
    std::unique_ptr<galaxy::Doc> m_doc;
    QJsonObject m_rest;        // o que o Mapa guarda no arquivo e a Doc não conhece (a vista dele)
    TerritorioStore* m_places = nullptr;
    WorldStore* m_world = nullptr;
    QHash<QString, QString> m_provisional;   // lugar provisório → chave
    mutable QHash<QString, QString> m_keyCache;
    QTimer* m_saveTimer = nullptr;
    int m_loadToken = 0;
    bool m_loading = false;
    struct Step { int id; QString what; std::function<void()> back; };
    int pushUndo(const QString& what, std::function<void()> back);
    std::function<void()> take(const QString& key);          // tira do documento; devolve quem põe de volta
    std::function<void()> bodyBack(const QString& key) const;   // quem devolve a cara e a física de agora
    std::function<void()> orbitsBack(galaxy::System* s) const;
    void freshUid(const QString& hostKey, galaxy::System& s, galaxy::Body* planet, galaxy::Body* moon);
    const QSet<QString>& story() const;
    mutable QSet<QString> m_story;
    mutable bool m_storyOk = false;
    void dropKeys() { m_keyCache.clear(); m_storyOk = false; }
    QStringList storyWorlds(const std::vector<galaxy::System*>& list) const;
    void dropUndo() { m_undo.clear(); m_liveBack = nullptr; m_liveKey.clear(); }
    std::vector<Step> m_undo;
    int m_undoId = 0;
    QSet<QString> m_spent;     // chaves que já foram de alguém: a nova não herda a ficha do que saiu
    QString m_liveKey;
    std::function<void()> m_liveBack;
    bool m_liveMoved = false;
    QList<QMetaObject::Connection> m_conns;
};
