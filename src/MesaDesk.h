#pragma once

#include "A11y.h"
#include "LousaScene.h"

#include <QGraphicsObject>
#include <QGraphicsView>
#include "CardItem.h"

#include <QPixmap>
#include <QPointF>
#include <QPointer>
#include <QString>

// O tampo da Mesa e as notas em cima dele (MesaPanel é quem junta tudo).

// Tampos próprios: "wood", "theme" e "leather". Os outros são os fundos da
// Lousa (dots, grid, lines, plain, cork, whiteboard), com a cor escolhida.
namespace MesaSurface {
bool isOwn(const QString& style);
// Tema claro = madeira clara e couro mais aberto.
QPixmap render(const QString& style, const QSize& size, qreal dpr);
QPixmap preview(const QString& style, const QSize& size, qreal dpr);   // miniatura do seletor
bool    isLight(const QString& style, const QColor& color);            // pede tinta escura por cima
}

class MesaScene : public LousaScene
{
    Q_OBJECT
public:
    explicit MesaScene(QObject* parent = nullptr);
    void setSurface(const QString& style, const QColor& color);
    QString surface() const { return m_surface; }
    QColor  surfaceColor() const { return m_color; }
    void setDeskSize(const QSize& size, qreal dpr);
    void setPanelShadow(const QRectF& panel);   // sombra do painel de Recentes no tampo
    // Onde a vista está no tampo (13/12): o tampo é livre e anda arrastando o vazio.
    // A madeira, o couro e as sombras ficam presos à janela; os fundos da Lousa andam junto.
    void setOrigin(const QPointF& origin);
    void invalidateSurface();                   // tema trocou

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    QString m_surface = QStringLiteral("wood");
    QColor  m_color;
    QSize   m_size;
    qreal   m_dpr = 1.0;
    QPixmap m_tile;
    QRectF  m_panel;
    QPointF m_origin;
};

// O pino dourado da nota que aparece em todos os projetos.
class MesaGoldPin : public QGraphicsItem
{
public:
    explicit MesaGoldPin(CardItem* card);
    void follow();
    QRectF boundingRect() const override { return QRectF(-4, -4, 23, 25); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
};

// A etiqueta "↗ Capítulo 1", pendurada embaixo da nota que nasceu de um item
// dos Recentes. Fica fora do papel pra não cobrir o texto.
class MesaOriginTag : public QGraphicsObject
{
    Q_OBJECT
public:
    MesaOriginTag(const QString& label, CardItem* card);
    void follow();
    QRectF boundingRect() const override;
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
signals:
    void clicked();
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* e) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* e) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* e) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* e) override;
private:
    CardItem* m_card;
    QString   m_label;
    qreal     m_w = 60;
    bool      m_hover = false;
};

// A vista: sem zoom. Pega a nota por qualquer ponto (na Lousa é só pela faixa do
// título): mexeu, arrasta; só clicou, escreve. Arrastar o vazio (ou com o botão do
// meio, ou a rodinha fora das notas) anda pelo tampo, que não tem borda.
class MesaView : public QGraphicsView, public A11yItemSource
{
    Q_OBJECT
public:
    MesaView(MesaScene* scene, QWidget* parent = nullptr);
    CardItem* cardAt(const QPoint& viewPos) const;
    bool isTyping() const;
    void raiseCard(CardItem* card);

    int a11yCount() const override;
    QString a11yName(int i) const override;
    QRect a11yRect(int i) const override;
    bool a11ySelected(int i) const override;
    int a11yFocus() const override;
    void a11yActivate(int i) override;

signals:
    void createRequested(const QPointF& at);        // duplo clique no tampo: texto solto
    void cardDropped(CardItem* card);               // terminou de arrastar
    void dragStarted();
    void photoOpenRequested(CardItem* card);
    void menuRequested(CardItem* card, const QPoint& globalPos);
    void pasteRequested();
    void deleteRequested();
    void undoRequested();
    void redoRequested();
    void escapePressed();
    void panRequested(const QPointF& delta);        // andar pelo tampo

protected:
    bool event(QEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void scrollContentsBy(int, int) override {}     // quem anda é o MesaPanel, pelo sceneRect

private:
    QList<CardItem*> ordered() const;
    MesaScene* m_scene;
    QPointer<CardItem> m_held;     // nota debaixo do botão do mouse
    QPoint  m_pressPos;
    QPointF m_pressOrigin;
    QList<QPair<QPointer<CardItem>, QPointF>> m_group;   // as outras escolhidas, andando junto
    bool    m_native = false;                            // o clique foi pro próprio card
    bool    m_moving = false;
    bool    m_panning = false;
    bool    m_panMoved = false;
    QPoint  m_panLast;
    qreal   m_topZ = 1.0;
};
