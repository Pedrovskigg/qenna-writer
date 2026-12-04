#pragma once

// Criador de Mundos — a árvore dos astros (Lab "Casa da galáxia", 03/12): território → sistema → planeta → lua, lugar
// e construção; "Espaço aberto" por último; e, embaixo, os lugares do projeto que não estão na galáxia.

#include <QAbstractScrollArea>
#include <QColor>
#include <QHash>
#include <QPair>
#include <QSet>
#include <QStringList>

class GalaxyWorld;
namespace galaxy { class Globes; }

class AstroTree : public QAbstractScrollArea {
    Q_OBJECT
public:
    AstroTree(GalaxyWorld* world, galaxy::Globes* globes, QWidget* parent);

    struct Colors { QColor ink, muted, faint, hover, select; };
    void setColors(const Colors& c) { m_c = c; viewport()->update(); }
    void setOthers(const QList<QPair<QString, QString>>& others);   // lugares fora da galáxia: id e nome
    void setPaintable(bool on);                                     // o pincel na linha dos territórios (Navegador)
    void setFilter(const QString& f);
    void setCurrent(const QString& row, bool reveal);               // a chave do astro, ou "place:<id>"
    void rebuild();
    static QString placeRow(const QString& id) { return QStringLiteral("place:") + id; }
    static QString othersRow() { return QStringLiteral("@"); }
    static QString newRow() { return QStringLiteral("+"); }         // Navegador: "Novo território"
    static QString chooseRow(const QString& region) { return QStringLiteral("+") + region; }   // "Escolher mundos"
    static bool isAction(const QString& row) { return row.startsWith(QLatin1Char('+')); }
    void openRow(const QString& row) { if (m_open.contains(row)) return; m_open.insert(row); rebuild(); emit openChanged(); }
    QStringList openRows() const { return QStringList(m_open.begin(), m_open.end()); }
    void setOpenRows(const QStringList& rows) { m_open = QSet<QString>(rows.begin(), rows.end()); rebuild(); }

signals:
    void picked(const QString& row);
    void menuRequested(const QString& row, const QPoint& global);
    void openChanged();
    void paintAsked(const QString& region);
    void chooseAsked(const QString& region);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent*) override;
    bool viewportEvent(QEvent* e) override;

private:
    struct Row { QString key, label; int depth = 0; bool kids = false; QString note; };
    void add(const QString& key, int depth);
    static bool isSection(const QString& key);
    void toggle(const QString& key);
    int rowAt(const QPoint& p) const;
    void syncBar();
    void drawIcon(QPainter& p, const Row& r, const QPointF& c);

    GalaxyWorld* m_world;
    galaxy::Globes* m_globes;
    Colors m_c;
    QList<Row> m_rows;
    QList<QPair<QString, QString>> m_others;
    QSet<QString> m_open;
    QString m_filter, m_current;
    int m_hover = -1;
    bool m_paintable = false, m_overBrush = false;
    bool brushOn(const Row& r) const;
};
