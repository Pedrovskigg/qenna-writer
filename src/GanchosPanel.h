#pragma once

#include "GanchoStore.h"

#include <QPoint>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QScrollArea;
class GanchoDueStepper;
class QToolButton;
class QVBoxLayout;
class QHBoxLayout;
class ProjectModel;
struct Chapter;
class GanchoFios;

// Painel dos Ganchos (06/12/2026, Lab "Promessas", caminho Fios aprovado pelo
// Pe): cada gancho é um fio que nasce no capítulo onde foi plantado. Cumprido,
// termina num anel; em aberto, segue tracejado até o fim do livro e fica solto.
// Abre pela RightBar. Mesmo padrão de painel flutuante do StatsPanel: filho do
// container, ancorado à direita, arrasta pelo cabeçalho e muda de tamanho
// pelas bordas.
class GanchosPanel : public QWidget {
    Q_OBJECT
public:
    // Dicas da ferramenta (Tutorial Lab 2): o que os balões apontam.
    QList<QWidget*> tipParts(const QString& part) const;
    explicit GanchosPanel(ProjectModel* model, GanchoStore* store, QWidget* parent = nullptr);

    void togglePanel();
    void openPanel();
    void closePanel();
    bool isPanelOpen() const { return isVisible(); }
    void setTopInset(int px) { m_topInset = px; }
    void setRightInset(int px) { m_rightInset = px; }

    // Mostra este gancho selecionado (depois de marcar/cumprir).
    void focusGancho(const QString& id);

    // Textos que o popup do menu de seleção também usa.
    QString chapterTag(const GanchoStore::Passage& p) const;     // "cap. 3"
    QString chapterLong(const GanchoStore::Passage& p) const;    // "Capítulo 3 — Título"
    QString waitingText(const GanchoStore::Gancho& g) const;     // "esperando há 2 capítulos"
    // Prazo: capítulo combinado (posição no livro do gancho, 0 = o primeiro);
    // -1 = sem prazo. Vencido = aberto e o livro já chegou nesse capítulo.
    int dueOrdinal(const GanchoStore::Gancho& g) const;
    bool isOverdue(const GanchoStore::Gancho& g) const;
    QString openStatusText(const GanchoStore::Gancho& g) const;  // espera + prazo, numa linha

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    void openPassageRequested(GanchoStore::Passage passage);

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyTheme();

private:
    struct AxisChapter { QString id; QString manuscriptId; QString title; };

    void buildUi();
    QVector<AxisChapter> axisChapters() const;
    int axisIndex(const QString& chapterId) const;   // no eixo atual; -1 = fora do escopo
    int ordinalInManuscript(const QString& chapterId) const;
    void rebuildDetail();
    void updateLegend();
    void rebuildScopeMenu();
    void ancorRight();
    void clampToParent();
    void layoutGrips();
    void resetPlacement();

    ProjectModel* m_model = nullptr;
    GanchoStore* m_store = nullptr;

    QWidget* m_header = nullptr;
    QLabel* m_title = nullptr;
    QToolButton* m_scopeBtn = nullptr;
    QMenu* m_scopeMenu = nullptr;
    QToolButton* m_closeBtn = nullptr;
    QLabel* m_summary = nullptr;
    QScrollArea* m_scroll = nullptr;
    QLabel* m_empty = nullptr;
    GanchoFios* m_fios = nullptr;
    QWidget* m_legend = nullptr;
    QLabel* m_legendLabels[3] = { nullptr, nullptr, nullptr };
    QWidget* m_detail = nullptr;
    QLineEdit* m_detailName = nullptr;
    QLabel* m_plantHead = nullptr;
    QLabel* m_plantText = nullptr;
    QLabel* m_payHead = nullptr;
    QLabel* m_payText = nullptr;
    QLabel* m_echoes = nullptr;
    QWidget* m_dueRow = nullptr;
    GanchoDueStepper* m_dueSpin = nullptr;
    QLabel* m_dueNote = nullptr;
    QPushButton* m_goPlant = nullptr;
    QPushButton* m_goPay = nullptr;
    QPushButton* m_toggleState = nullptr;
    QPushButton* m_delete = nullptr;
    bool m_deleteArmed = false;

    QString m_scope;          // "" = manuscrito ativo | "*" = obra inteira | <id>
    QString m_selected;
    QVector<AxisChapter> m_axis;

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
