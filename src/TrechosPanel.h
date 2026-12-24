#pragma once

#include <QPoint>
#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

class QLabel;
class QScrollArea;
class QToolButton;
class QVBoxLayout;
class QPushButton;
class MarkerStore;
class ProjectModel;
class TrechoStore;

// Painel dos Trechos (23/12/2026, Lab "Trechos"): tudo o que o autor marcou
// pra decidir depois, do capítulo aberto pros outros. Abas Tudo · Incerto ·
// Reescrita · Revisar. "Revisar" são os marcadores-tarefa do MarkerStore (o
// mesmo dado do Pensário, aqui também). Mesmo molde do GanchosPanel: filho do
// container, ancorado à direita, arrasta pelo título e muda de tamanho pelas
// bordas.
class TrechosPanel : public QWidget {
    Q_OBJECT
public:
    explicit TrechosPanel(ProjectModel* model, TrechoStore* store, MarkerStore* markers, QWidget* parent = nullptr);

    QList<QWidget*> tipParts(const QString& part) const;

    void togglePanel();
    void openPanel();
    void closePanel();
    bool isPanelOpen() const { return isVisible(); }
    void setTopInset(int px) { m_topInset = px; }
    void setRightInset(int px) { m_rightInset = px; }
    void setCurrentChapter(const QString& chapterId);

signals:
    void tipsRequested();
    // kind: "incerto" | "reescrita" | "revisar". id = trecho ou marcador.
    void itemActivated(QString kind, QString docKey, QString id);

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyTheme();

private:
    struct Item {
        QString kind;
        QString id;
        QString docKey;
        QString chapterId;
        QString text;
        int versions = 0;
        bool outOfCount = false;
        bool done = false;
        qint64 createdAt = 0;
    };

    void buildUi();
    QVector<Item> collect() const;
    QWidget* makeRow(const Item& it, QWidget* parent);
    QString chapterTag(const QString& chapterId) const;
    QString whenText(qint64 ms) const;
    void ancorRight();
    void clampToParent();
    void layoutGrips();
    void resetPlacement();

    ProjectModel* m_model = nullptr;
    TrechoStore* m_store = nullptr;
    MarkerStore* m_markers = nullptr;

    QWidget* m_header = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_sub = nullptr;
    QWidget* m_tabsRow = nullptr;
    QToolButton* m_tabs[4] = { nullptr, nullptr, nullptr, nullptr };
    QScrollArea* m_scroll = nullptr;
    QWidget* m_list = nullptr;
    QVBoxLayout* m_listLay = nullptr;

    QString m_filter;          // "" = tudo
    QString m_currentChapter;

    int m_topInset = 0;
    int m_rightInset = 0;
    bool m_positioned = false;
    bool m_userPlaced = false;
    bool m_dragging = false;
    QPoint m_dragStartGlobal;
    QPoint m_dragStartPos;
    int m_resizeEdges = 0;
    QPoint m_resizeStartGlobal;
    QRect m_resizeStartGeom;
    QWidget* m_grips[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
};
