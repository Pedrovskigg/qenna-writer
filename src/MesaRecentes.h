#pragma once

#include "RecentesFeed.h"

#include <QFrame>
#include <QIcon>
#include <QList>
#include <QString>
#include <QVector>

class QLabel;
class QListView;
class QStandardItemModel;
class QTimer;
class QToolButton;

// A lista de Recentes da Mesa: agrupada por dia, com quatro filtros. Clicar leva
// ao lugar; arrastar pra mesa vira um post-it que sabe de onde veio.
class MesaRecentes : public QFrame
{
    Q_OBJECT
public:
    explicit MesaRecentes(RecentesFeed* feed, QWidget* parent = nullptr);
    void refresh();
    void applyTheme();
    int itemCount() const { return int(m_items.size()); }
    const QVector<RecentItem>& shownItems() const { return m_items; }

    static QString kindLabel(const QString& kind);
    static QColor  kindColor(const QString& kind);

signals:
    void openRequested(const RecentItem& item);
    void closeRequested();   // recolher a lista pra ganhar mesa
    void dragBegan(const RecentItem& item, const QPoint& globalPos);
    void dragMoved(const QPoint& globalPos);
    void dragEnded(const QPoint& globalPos);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    void rebuild();
    RecentesFeed*        m_feed;
    QLabel*              m_title = nullptr;
    QLabel*              m_count = nullptr;
    QToolButton*         m_hide  = nullptr;
    QLabel*              m_empty = nullptr;
    QListView*           m_list  = nullptr;
    QStandardItemModel*  m_model = nullptr;
    QList<QToolButton*>  m_filters;
    QString              m_filter;      // "" | marker | comment | note
    QVector<RecentItem>  m_items;
    QTimer*              m_clock = nullptr;   // "6 min" envelhece
    bool    m_stale = true;
    int     m_pressRow = -1;
    QPoint  m_pressPos;
    bool    m_dragging = false;
};
