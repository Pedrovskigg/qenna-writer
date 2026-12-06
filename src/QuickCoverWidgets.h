#pragma once
// Peças da capa rápida na folha de Novo projeto (ver QuickCover.h): a capa em
// si, que com o mouse em cima se divide na diagonal (em cima o pincel que abre
// o Estúdio da capa, embaixo carregar uma capa pronta), e a bolinha de cor.
// A edição mora no Estúdio (CoverStudio) desde 06/12/2026.

#include "QuickCover.h"

#include <QAbstractButton>
#include <QWidget>

// Bolinha arco-íris com a cor atual no meio. Clique abre o seletor de cor do
// Qenna (ColorPopover).
class ColorWheelButton : public QAbstractButton {
    Q_OBJECT
public:
    explicit ColorWheelButton(QWidget* parent = nullptr);
    void setColor(const QColor& c);
    QColor color() const { return m_color; }
    void setMarked(bool on);   // anel em volta (a cor está em uso)
    void setPickerTitle(const QString& t) { m_title = t; }
    QSize sizeHint() const override { return QSize(28, 28); }
signals:
    void colorPicked(const QColor& c);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QColor m_color;
    QString m_title;
    bool m_marked = false;
};

class QuickCoverCanvas : public QWidget {
    Q_OBJECT
public:
    explicit QuickCoverCanvas(QuickCover::Spec* spec, QWidget* parent = nullptr);
    void setTexts(const QString& title, const QString& author);
    void refresh() { update(); }
    // Uma capa pronta que veio de fora (Cover Creator, imagem): mostrada como
    // está até o autor abrir a capa rápida. Nula = desenha a capa rápida.
    void setStaticCover(const QPixmap& pm) { m_static = pm; update(); }
signals:
    void editRequested();   // metade de cima do hover: abre o Estúdio
    void loadRequested();   // metade de baixo: carregar uma capa pronta
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
private:
    int zoneAt(const QPointF& p) const;   // 0 = capa rápida (em cima), 1 = carregar
    QuickCover::Spec* m_spec;
    QPixmap m_static;
    QString m_title, m_author;
    bool m_hover = false;
    int m_zone = 0;
};
