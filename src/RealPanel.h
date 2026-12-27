#pragma once

// O mapa de um mundo real (14/12/2026, tela "Expandido" do Lab "Mundo real no Criador").
// O Mapa-múndi com o recorte do mundo e, por cima, os lugares da história. As ferramentas:
//   Explorar            · arrastar, girar, clicar num lugar pra ver a ficha
//   Trazer lugar real   · clicar num país, estado ou cidade de verdade: entra no mundo com a borda real
//   Desenhar território · uma ponta por clique; clicar na primeira (ou dois cliques) fecha
//   Marcar lugar        · o lugar inventado preso numa coordenada real
//   Renomear            · o nome da história; o nome real fica guardado e volta com um clique
// Ao lado, a ficha curta do lugar escolhido. Cada lugar é um Lugar do Criador (TerritorioStore):
// tirar do mapa nunca apaga a ficha.
// Mora no painel do Mapa (o terceiro tipo, com a Terra e a Galáxia) e no Criador de Mundos.

#include "RealWorld.h"
#include "TerritorioStore.h"

#include <QColor>
#include <QDateTime>
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QWidget>

#include <functional>

class MapView;
class QFrame;
class QLabel;
class QLineEdit;
class QMenu;
class QScrollArea;
class QShortcut;
class QTimer;
class QToolButton;
class QVBoxLayout;
class TerritorioStore;

namespace real {

class Panel : public QWidget {
    Q_OBJECT
public:
    explicit Panel(QWidget* parent = nullptr);
    ~Panel() override;

    void setPlaces(TerritorioStore* places);
    bool openFile(const QString& path, const QString& mapName);
    void closeMap();                     // grava e larga
    void flush() { flushView(); }        // grava a vista pendente
    bool isOpen() const { return !m_path.isEmpty(); }
    QString path() const { return m_path; }
    void reloadIfChanged();              // outro lugar (o Criador, o Mapa) gravou o arquivo
    void setMapName(const QString& name);
    const Doc& doc() const { return m_doc; }

    QString selected() const { return m_sel; }
    void selectPlace(const QString& placeId, bool fly);
    void setTool(const QString& tool);   // explore · bring · draw · mark · rename
    void applyTheme();

    // Onde o painel mora (14/12): Full = o Mapa (ferramentas e o dossiê do lado); Mini = o minimapa do Criador (só o
    // mapa: clicar num lugar do mundo escolhe a ficha); Desk = a Mesa do cartógrafo (as ferramentas; o dossiê é a
    // ficha do próprio Criador, ao lado). Fora do Full a vista não é gravada: o Mapa guarda a dele.
    enum class Mode { Full, Mini, Desk };
    void setMode(Mode mode);
    Mode mode() const { return m_mode; }
    void setCover(int leftPx);                            // quanto da esquerda está coberto (a lista flutuando na Mesa)
    void highlight(const QString& placeId, bool fly, bool whole = false);   // marca o lugar sem avisar ninguém (vazio, ou whole = o recorte inteiro)
    // Pintar por dado da ficha (27/12, só no Criador): a cor de cada lugar no lugar da dele; sem cor, some a tinta
    struct Paint { bool on = false, dimRest = false; QHash<QString, QPair<QList<QColor>, double>> places; };
    void setPaint(const Paint& paint) { m_paint = paint; update(); refreshMap(); }
    void removePlace(const QString& placeId);             // "Tirar do mapa": a ficha fica
    void trashPlace(const QString& placeId);              // "Mandar pra lixeira": some do mapa e das listas; volta inteiro
    void showGlobe(bool on);
    bool globe() const;
    // o lugar ainda existe no projeto (na Lixeira = escondido no mapa; volta junto se ele voltar)
    bool live(const Item& it) const;
    QString storyName(const Item& it) const { return nameOf(it); }

    // quem hospeda decide o que aparece
    void setBackButton(const QString& text);   // vazio = sem o botão do canto (no Criador: "Voltar ao minimapa")
    std::function<void(QMenu&)> fillMapMenu;   // o menu do nome do mapa (trocar, novo, renomear, excluir)
    std::function<void(const QString& placeId)> openPlace;   // "Abrir a ficha" (o Criador)
    // Desfazer (Ctrl+Z) e refazer (Ctrl+Y / Ctrl+Shift+Z): trazer, desenhar, marcar, renomear e tirar do mapa.
    // Desfazer uma criação tira o lugar do mapa; a ficha só sai junto se ainda estiver em branco (e quem hospeda
    // diz se ela já é usada em outro canto: campos do Criador, origem de personagem, lugar de evento).
    std::function<bool(const QString& placeId)> placeInUse;
    bool undo();
    bool redo();

signals:
    void placeSelected(const QString& placeId);
    void changed();                      // entrou, saiu ou mudou um lugar do mundo
    void backRequested();

protected:
    void resizeEvent(QResizeEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    struct Hit { int item = -1; int country = -1, state = -1, place = -1; QPointF ll; bool onEarth = false; };
    Hit hitAt(const QPoint& pos) const;
    int itemOfReal(const Hit& h) const;          // o lugar do mundo que já é essa feição real (−1 = nenhum)
    int bring(const Hit& h, bool* existed);      // traz a feição real pro mundo (ou acha a que já veio)
    int addItem(Item it, const QString& name);
    QString nameOf(const Item& it) const;
    QString kindLine(const Item& it) const;
    QString hitName(const Hit& h) const;

    bool click(const QPoint& pos);
    bool doubleClick(const QPoint& pos);
    bool contextMenu(const QPoint& pos, const QPoint& global);   // botão direito num lugar: renomear, tirar, lixeira
    void closeDraft(const QPoint& at);
    void paintOverlay(QPainter& p);
    void paintOverlayTop(QPainter& p);
    void openRename(int item, QPoint at);
    void closeRename(bool keep);
    void renameItem(int item, const QString& name);
    void removeItem(int item);

    struct Step {
        enum Kind { Add, Remove, Rename, Trash } kind = Add;
        Item item;
        int index = -1;
        QString before, after;              // Rename: o nome da história antes e depois
        TerritorioStore::Territorio terr;   // Add desfeito: a ficha em branco que saiu junto
        bool hadTerr = false;
    };
    void record(Step s);
    void applyStep(Step& s, bool undoing);
    std::vector<Step> m_undo, m_redo;
    bool m_replaying = false;
    ::QShortcut* m_undoKey = nullptr;
    ::QShortcut* m_redoKey = nullptr;

    void layoutOverlays();
    void syncTools();
    void renderDossier();
    void toast(const QString& text);
    void save();
    void scheduleViewSave();
    void flushView();
    void fit();
    void syncLabels();
    QVector<QRectF> storyLabelRects() const;

    Paint m_paint;
    void refreshMap();
    MapView* m_map = nullptr;
    QFrame* m_tools = nullptr;
    QList<QToolButton*> m_toolBtns;
    QToolButton* m_globeBtn = nullptr;
    QLabel* m_tip = nullptr;
    QLabel* m_toast = nullptr;
    QTimer* m_toastTimer = nullptr;
    QToolButton* m_back = nullptr;
    QToolButton* m_menuBtn = nullptr;
    QFrame* m_side = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_sideBody = nullptr;
    QFrame* m_ren = nullptr;
    QLineEdit* m_renEdit = nullptr;
    int m_renItem = -1;
    QTimer* m_viewTimer = nullptr;

    TerritorioStore* m_places = nullptr;
    Doc m_doc;
    QString m_path, m_mapName;
    QDateTime m_stamp;
    QString m_tool = QStringLiteral("explore");
    QString m_sel;                  // o Lugar escolhido
    Hit m_peek;                     // uma feição real clicada que ainda não é do mundo
    bool m_hasPeek = false;
    Mode m_mode = Mode::Full;
    int m_cover = 0;
    QString m_backText;
    QFrame* m_peekCard = nullptr;   // na Mesa: a feição real clicada, com o "Trazer pro mundo" (sem o dossiê do lado)
    void syncPeekCard();
    QSet<int> m_ownLabels[3];      // país, estado, cidade que já entraram: o nome deles é o da história, desenhado por cima
    bool m_viewApplied = false;
    QPolygonF m_draft;              // o território sendo desenhado (lon, lat)
    QPoint m_mouse;
};

} // namespace real
