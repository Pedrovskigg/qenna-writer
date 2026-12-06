#pragma once
// O palco do Estúdio da capa (CoverStudio): a capa no meio da mesa, com as
// alças da camada escolhida — arrastar move, a bolinha de cima gira (Shift =
// de 15 em 15°), o quadradinho do canto redimensiona (nas formas, também só a
// largura ou só a altura). Perto do meio da capa, gruda no centro (Alt solta).
// Portado do Lab "Ferramentas do Cover" (06/12/2026).

#include "QuickCover.h"

#include <QImage>
#include <QPolygonF>
#include <QWidget>

class CoverStage : public QWidget {
    Q_OBJECT
public:
    CoverStage(QuickCover::Spec* spec, QWidget* parent = nullptr);

    void setTexts(const QString& title, const QString& author);
    QString selected() const { return m_sel; }
    void setSelected(const QString& id);
    // a capa mudou: redesenha
    void refresh();

    // onde a capa está, em coordenadas do palco
    QRectF coverRect() const;
    // contorno (girado) da camada escolhida, em coordenadas do palco
    QPolygonF selectionPolygon() const;
    bool dragging() const { return m_mode != None; }

signals:
    void selectionChanged();
    void edited();            // mexendo (arraste em curso)
    void committed();         // soltou: vira um passo do desfazer
    void textEditRequested(); // duplo clique num texto
    void moved();             // a capa ou a seleção mudou de lugar na tela

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;

private:
    enum Mode { None, Move, Rotate, Size, SizeX, SizeY };
    QPointF toCover(const QPointF& w) const;
    QPointF toWidget(const QPointF& c) const;
    qreal scale() const;              // px do palco por unidade da capa
    QuickCover::Layer* current();
    const QuickCover::Layer* current() const;
    QString hit(const QPointF& cover) const;
    QStringList hits(const QPointF& cover) const;   // sob o ponto, do menor pro maior
    Mode handleAt(const QPointF& cover) const;
    // pontos das alças, no espaço da capa sem girar
    struct Handles { QRectF box; QPointF rot; QPointF size; QPointF sizeX; QPointF sizeY; bool shape = false; };
    Handles handles(const QuickCover::Layer& l) const;

    QuickCover::Spec* m_spec;
    QString m_title, m_author;
    QString m_sel;
    QImage m_img;
    bool m_dirty = true;

    Mode m_mode = None;
    QuickCover::Layer m_orig;
    QPointF m_start;
    qreal m_a0 = 0, m_d0 = 1;
    bool m_guideX = false, m_guideY = false;
    bool m_changed = false;
    QStringList m_cycle;   // clique no escolhido com outros embaixo: a pilha pra passar pro próximo
};
