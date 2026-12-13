#pragma once

#include "MesaStore.h"
#include "OnboardingTour.h"
#include "RecentesFeed.h"

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QPointer>
#include <QWidget>

#include <functional>

class CardItem;
class LousaActionBar;
class MesaGoldPin;
class MesaGrip;
class MesaOriginTag;
class MesaRecentes;
class MesaScene;
class MesaView;
class QImage;
class QLabel;
class QTimer;
class QToolButton;
class QVariantAnimation;
class TopToolbar;

// A MESA (12/12/2026, ideia do Pe): as gavetas moram nas laterais, e a mesa mora
// em cima. Puxar a barra de ferramentas por um vazio dela traz junto um tampo com
// post-its, fotos e a lista de Recentes. Passou da metade da janela, trava aberta;
// aberta, um puxão além do fim solta a trava e ela sobe sozinha, como gaveta de
// toque. Duplo clique no vazio e F10 fazem o mesmo.
//
// Barra de pé ou escondida (modo focado): a mesa desce sozinha do topo, com o
// puxador na borda dela.
//
// Enquanto anda, o que se vê é uma fotografia do tampo: mover os widgets de
// verdade a cada quadro engasgava em PC velho. Parou, entram os de verdade.
class MesaPanel : public QWidget
{
    Q_OBJECT
public:
    MesaPanel(QWidget* window, RecentesFeed* feed);
    ~MesaPanel() override;

    void setBar(QWidget* holder, TopToolbar* bar);

    // O que a mesa pede pra janela.
    std::function<bool()> canOpen;
    std::function<QWidget*()> editorWidget;
    std::function<QString(const QString& color, const QString& title, const QString& text)> sendToPensario;
    std::function<void(const QString& noteId)> takeFromPensario;
    std::function<QString(const CanvasCard& card)> sendToLousa;
    std::function<void(const QString& cardId)> takeFromLousa;
    std::function<void(const RecentItem& item)> openItem;
    std::function<void(bool open)> openChanged;

    void setProjectRoot(const QString& root);
    void flush();                       // grava agora o que estiver pendente

    bool isOpen() const { return m_locked; }
    bool isOut() const { return m_y > 0.5 || m_pull.on; }   // qualquer pedaço aparecendo
    int  barOffset() const;             // quanto a barra desceu (0 = no lugar)
    void syncGeometry();                // a barra ou a janela mudou de tamanho
    void setOpen(bool open);
    void toggle() { setOpen(!m_locked); }
    void snapClosed();                  // sem animação (trocou de projeto, de lado...)

    // Gesto, avisado pela barra.
    void pullPressed(const QPoint& globalPos, bool fromGrip = false);
    void barDoubleClicked();
    void barHover(bool on);

    MesaView*  view() const { return m_view; }
    MesaScene* scene() const { return m_scene; }
    MesaRecentes* recentes() const { return m_rec; }
    MesaState state() const { return buildState(); }
    CardItem* createNote(const QColor& color, const QPointF& topLeft, const MesaOrigin& origin = MesaOrigin(),
                         const QString& title = QString(), const QString& text = QString());
    // PNG com transparência vira adesivo; o resto, foto revelada.
    CardItem* addPhoto(const QImage& image, const QPointF* center = nullptr);
    CardItem* addSticker(const QImage& image, const QPointF* center = nullptr);
    CardItem* createText(const QPointF& at);       // dois cliques no tampo: texto solto
    void trashSelected();
    void trashCard(CardItem* card);
    void undo();
    void redo();
    void setSurface(const QString& style, const QColor& color);
    void setRecentesOpen(bool open);
    bool recentesOpen() const { return m_recOpen; }

    // O passo a passo (MesaTips.cpp): balões na janela, em cima da mesa aberta.
    QList<OnboardingTour::Step> tipSteps(bool script);
    bool tipsReady() const { return m_locked && !m_moving && !m_pull.on; }
    bool tipsLate() const { return m_tipsLate; }       // já passou do principal
    bool tipsEscBusy() const { return selectedCard() != nullptr; }   // o Esc é da nota
    std::function<void()> tipsRequested;               // o "?" do tampo

protected:
    void paintEvent(QPaintEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dragMoveEvent(QDragMoveEvent* e) override;
    void dragLeaveEvent(QDragLeaveEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    struct Meta {
        MesaOrigin origin;
        bool    everywhere = false;
        qreal   fx = 0, fy = 0;
        QPointF laid;                 // onde a fração pôs: diferente disso = foi arrastada
        MesaGoldPin*   pin = nullptr;
        MesaOriginTag* tag = nullptr;
    };
    struct Pull { bool on = false, moved = false, wasLocked = false, grip = false, trip = false; qreal grab = 0, y0 = 0; };

    // movimento
    void tick();
    void run();
    void place();                     // põe barra, tampo, sombra e puxador na altura de agora
    void beginMotion();
    void settle();
    void pullMoved(const QPoint& globalPos);
    void pullEnded();
    bool soloNow() const;             // a barra não pode descer junto
    QRect barRect() const;
    QRect gripRect() const;
    qreal halfLine() const;
    void updateGrip();
    void updateSay();

    // tampo
    void buildUi();
    void layoutDesk();
    void applyTheme();
    void layoutCards();
    QSizeF area() const;              // onde as notas cabem (fora dos Recentes)
    QSizeF baseArea() const;          // a régua das frações: não muda quando os Recentes fecham
    void placeRecentes();
    void recolorPad(QWidget* pad, int index);
    void pickNoteColor(CardItem* card, const QPoint& globalPos);
    QPointF clampPos(const QPointF& p, const QSizeF& card) const;
    // O tampo é livre (13/12): m_pan é onde a vista está. Ponto da janela da mesa
    // (m_live) = ponto do tampo - m_pan.
    void panBy(const QPointF& delta);
    void setPan(const QPointF& pan, bool animated = false);
    void applyPan();
    QPointF toDesk(const QPointF& viewPt) const { return viewPt + m_pan; }
    void keepClearOfRecentes(CardItem* card);
    MesaItem printItem(const QImage& image) const;
    MesaItem stickerItem(const QImage& image) const;
    CardItem* placeImage(MesaItem m, const QPointF* center);
    void swapImageKind(CardItem* card, bool toSticker);
    QColor deskInk() const;   // tinta do texto solto: clara na madeira escura, escura no tampo claro
    CardItem* addItem(const MesaItem& m);
    void decorate(const QString& id);
    void syncDecor();
    MesaState buildState() const;
    void applyState(const MesaState& st);
    void contentChanged();
    void commit();
    CardItem* selectedCard() const;
    void refreshActionBar();
    void positionActionBar();
    void onAction(const QString& id, const QPoint& globalPos);
    void showCardMenu(CardItem* card, const QPoint& globalPos);
    void photoStyleMenu(CardItem* card, const QPoint& globalPos);
    void setEverywhere(CardItem* card, bool on);
    void moveOut(CardItem* card, bool toLousa);
    void openOrigin(const QString& cardId);
    MesaItem itemOf(CardItem* card) const;
    void putBack(const MesaItem& m);
    void showTrash();
    void refreshTools();
    void showSurfacePicker();
    void choosePhotos();
    void paste();
    void toast(const QString& text, const std::function<void()>& undoAction = {});
    // arrastar folha do bloquinho ou item da lista
    void ghostStart(const CanvasCard& card, const QPoint& globalPos, const QPointF& grab);
    void ghostMove(const QPoint& globalPos);
    bool ghostDrop(const QPoint& globalPos, QPointF* topLeft);
    static QColor colorForKind(const QString& kind);
    CanvasCard newNote(const QColor& color) const;

    QWidget*      m_win;
    QPointer<QWidget>    m_holder;
    QPointer<TopToolbar> m_bar;
    RecentesFeed* m_feed;
    MesaStore     m_store;

    // movimento
    QTimer*       m_timer = nullptr;
    QElapsedTimer m_clock;
    qint64        m_last = 0;
    qreal  m_y = 0, m_v = 0, m_target = 0, m_raw = 0;
    bool   m_locked = false;
    bool   m_solo = false;
    bool   m_moving = false;
    bool   m_barHover = false;
    Pull   m_pull;
    int    m_mh = 560;                // altura da mesa aberta
    int    m_deskW = 0;
    int    m_deskX = 0;
    QPixmap m_shotDesk, m_shotRec;
    MesaGrip* m_grip = nullptr;
    QWidget*  m_shade = nullptr;
    QWidget*  m_lip = nullptr;        // beirada do tampo
    QLabel*   m_say = nullptr;
    QPointer<QWidget> m_focusBack;

    // tampo
    QWidget*      m_live = nullptr;
    MesaScene*    m_scene = nullptr;
    MesaView*     m_view = nullptr;
    MesaRecentes* m_rec = nullptr;
    LousaActionBar* m_actions = nullptr;
    QWidget*      m_toast = nullptr;
    QLabel*       m_toastText = nullptr;
    QToolButton*  m_toastBtn = nullptr;
    QTimer*       m_toastTimer = nullptr;
    std::function<void()> m_toastUndo;
    QWidget*      m_drop = nullptr;
    QList<QWidget*> m_pads;
    QWidget*      m_photoBtn = nullptr;
    QWidget*      m_surfaceBtn = nullptr;
    QWidget*      m_trashBtn = nullptr;
    QWidget*      m_tipsBtn = nullptr;        // "?": o passo a passo
    bool          m_tipsLate = false;
    QWidget*      m_recBtn = nullptr;         // reabre os Recentes recolhidos
    QWidget*      m_homeBtn = nullptr;        // volta a vista pro começo do tampo
    QPointF       m_pan;
    QVariantAnimation* m_panAnim = nullptr;
    QVariantAnimation* m_recAnim = nullptr;
    bool          m_recOpen = true;
    bool          m_picking = false;          // seletor de cor aberto numa nota
    QLabel*       m_ghost = nullptr;
    QPointF       m_ghostGrab;
    QPointF       m_ghostPad;
    RecentItem    m_ghostItem;
    QString m_style = QStringLiteral("wood");
    QColor  m_color;

    QHash<QString, Meta> m_meta;
    QVector<MesaItem>    m_trash;
    MesaState            m_saved;     // o último estado gravado (e o passo do desfazer)
    QVector<MesaState>   m_undo, m_redo;
    QTimer* m_saveTimer = nullptr;
    bool    m_loading = false;
    bool    m_dragging = false;       // nota na mão: a barrinha sai da frente
};
