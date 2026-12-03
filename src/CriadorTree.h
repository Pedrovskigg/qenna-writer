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
    void setFilter(const QString& f);
    void setCurrent(const QString& row, bool reveal);               // a chave do astro, ou "place:<id>"
    void rebuild();
    static QString placeRow(const QString& id) { return QStringLiteral("place:") + id; }
    static QString othersRow() { return QStringLiteral("@"); }
    static QString wildRow() { return QStringLiteral("!"); }        // Navegador: os sistemas que o autor ainda não tocou
    QStringList openRows() const { return QStringList(m_open.begin(), m_open.end()); }
    void setOpenRows(const QStringList& rows) { m_open = QSet<QString>(rows.begin(), rows.end()); rebuild(); }

signals:
    void picked(const QString& row);
    void menuRequested(const QString& row, const QPoint& global);
    void openChanged();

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
    struct Row { QString key, label; int depth = 0; bool kids = false; };
    void add(const QString& key, int depth);
    static bool isSection(const QString& key);
    QString topOf(const QString& key) const;                        // o sistema (ou mundo solto) lá no alto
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
};
