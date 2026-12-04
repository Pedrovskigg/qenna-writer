#pragma once

// A gaveta da proclamação (Lab "Navegador por proclamação", aprovado pelo Pe em 03/12): os sistemas que um território
// abraçou, com os mundos de cada um. O autor marca os que fazem parte da história; só eles viram documento.

#include <QAbstractScrollArea>
#include <QFrame>
#include <QHash>
#include <QImage>
#include <QList>
#include <QPair>
#include <QRectF>
#include <QSet>
#include <QString>

#include <functional>
#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class FlowLayout;

namespace galaxy {

class Doc;
class Globes;
struct Body;
struct System;
class ProclaimList;

class Proclaim : public QFrame {
    Q_OBJECT
public:
    Proclaim(Globes* globes, QWidget* parent);

    struct Ask {
        QString region;          // "" = um sistema avulso
        QList<int> systems;
        QString title;           // "" = "N sistemas entraram em X"
        bool solo = false;       // um sistema só: sem busca nem filtro
    };
    void open(Doc* d, const Ask& ask, bool add);
    void shut();                                    // fecha e larga a galáxia
    bool isOn() const { return m_doc != nullptr; }
    const Ask& ask() const { return m_ask; }
    void recheck();                                 // o território mudou: quem saiu dele sai da lista
    void applyTheme();
    QSet<int> marked() const;                       // os sistemas com mundo marcado
    void setAsk(bool on);

    std::function<void(const QList<QPair<QString, QString>>&)> accepted;   // chave e nome
    std::function<void()> later;
    std::function<void(int)> center;
    std::function<void(const QString&)> already;    // clicou num que já é da história
    std::function<void(bool)> askChanged;
    std::function<void(int)> hovered;               // o sistema embaixo do mouse, -1 = nenhum
    std::function<void()> marksChanged;

private:
    friend class ProclaimList;
    void mark(const QString& key);
    void rebuildHead();
    void rebuildTray();
    void syncAsk();
    void setFilter(int f);
    bool inMarks(const QString& key) const;

    Globes* m_globes;
    Doc* m_doc = nullptr;
    Ask m_ask;
    QList<QPair<QString, QString>> m_marks;         // na ordem em que foram marcados
    QSet<QString> m_story;
    QString m_query;
    int m_filter = 0;                               // 0 todos, 1 classe I e II, 2 com luas
    QLabel *m_title = nullptr, *m_sub = nullptr;
    QToolButton* m_x = nullptr;
    QWidget* m_tools = nullptr;
    QLineEdit* m_search = nullptr;
    QList<QToolButton*> m_segs;
    ProclaimList* m_list = nullptr;
    QFrame* m_tray = nullptr;
    QScrollArea* m_chipScroll = nullptr;
    QWidget* m_chips = nullptr;
    QToolButton* m_askBox = nullptr;
    QPushButton *m_laterBtn = nullptr, *m_go = nullptr;
};

// As linhas: a estrela e o nome à esquerda, os mundos em bolinhas e as luas menores embaixo de cada um.
class ProclaimList : public QAbstractScrollArea {
    Q_OBJECT
public:
    ProclaimList(Proclaim* p);
    void rebuild();
    void restyle() { viewport()->update(); }
    void dropImages() { m_img.clear(); viewport()->update(); }

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    bool viewportEvent(QEvent* e) override;

private:
    struct Row { System* sys; double y, h; QString name, sub; };
    struct Item { QString key; const Body* body; System* sys; QRectF box; int px; bool moon, dim; };
    void layoutRows();
    int rowAt(const QPointF& p) const;
    int itemAt(const QPointF& p) const;
    QPointF at(const QPointF& p) const;

    Proclaim* m_p;
    std::vector<System*> m_systems;
    std::vector<Row> m_rows;
    std::vector<Item> m_items;
    QHash<QString, QImage> m_img;
    int m_hover = -1, m_hoverRow = -1;
};

} // namespace galaxy
