#pragma once

// Criador de Mundos 3.0 — as vistas da etapa 4 (abas ao lado da Ficha).
//   FamilyView: árvore montada pelos vínculos de família da gaveta. Quem já
//   morreu no ano escolhido fica apagado; quem ainda não nasceu, tracejado.
//   Linha com "?" = a direção do vínculo foi um palpite (sem datas): um
//   clique inverte quem é o pai ou a mãe, e a escolha fica guardada.

#include "WorldCatalog.h"

#include <QHash>
#include <QRectF>
#include <QWidget>
#include <functional>

class FamilyView : public QWidget {
public:
    FamilyView(WorldCatalog* catalog, QWidget* parent = nullptr);
    void setRoot(const QString& itemId, int year);
    std::function<void(const QString& ownerKey)> onOpen;
    int memberCount() const { return m_ids.size(); }

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;

private:
    void layoutTree();

    WorldCatalog* m_cat;
    QString m_root;
    int m_year = 0;
    QStringList m_ids;
    QHash<QString, QPointF> m_pos;          // canto de cima à esquerda de cada cartão
    QList<QPair<QString, QString>> m_couples;
    struct Branch { QStringList parents; QStringList kids; };
    QList<Branch> m_branches;
    QHash<QString, QString> m_uncertain;     // filho -> id do vínculo incerto
    QHash<QString, QRectF> m_flipRects;      // id do vínculo -> área do "?"
};

// Teia de facções no ano escolhido: guerra (vermelho grosso), aliança (verde),
// vassalagem (azul com seta: quem serve aponta pra quem é servido), comércio
// (cinza), hostilidade (laranja tracejado), trégua (azul pontilhado).
class FactionWeb : public QWidget {
public:
    FactionWeb(WorldCatalog* catalog, QWidget* parent = nullptr);
    void setYear(int year) { m_year = year; update(); }
    std::function<void(const QString& ownerKey)> onOpen;
    static QColor kindColor(const QString& kind);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;

private:
    QHash<QString, QPointF> positions(qreal* scale, QPointF* offset) const;
    WorldCatalog* m_cat;
    int m_year = 0;
};

// Linhazinha da população nos anos da régua, com o ponto no ano escolhido.
class Sparkline : public QWidget {
public:
    Sparkline(std::function<std::optional<qint64>(int)> fn, int lo, int hi, int year, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent* e) override;
private:
    std::function<std::optional<qint64>(int)> m_fn;
    int m_lo, m_hi, m_year;
};

// Barra dividida: quanto cada lugar de dentro representa do total.
class PopBar : public QWidget {
public:
    struct Part { QColor color; qint64 value; };
    PopBar(QList<Part> parts, std::optional<qint64> total, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent* e) override;
private:
    QList<Part> m_parts;
    std::optional<qint64> m_total;
};

// Um dia do calendário do mundo: número, luas cheia/nova, até dois eventos. Clicável.
class DayCell : public QWidget {
public:
    struct MoonMark { QColor color; bool full; };
    DayCell(int day, QList<MoonMark> moons, QStringList events, bool selected, QWidget* parent = nullptr);
    std::function<void()> onClick;
protected:
    void paintEvent(QPaintEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void enterEvent(QEnterEvent* e) override { m_hover = true; update(); QWidget::enterEvent(e); }
    void leaveEvent(QEvent* e) override { m_hover = false; update(); QWidget::leaveEvent(e); }
    void keyPressEvent(QKeyEvent* e) override;
private:
    int m_day;
    QList<MoonMark> m_moons;
    QStringList m_events;
    bool m_selected, m_hover = false;
};
