#pragma once

#include <QPoint>
#include <functional>
#include <QString>
#include <QWidget>

class RemindersStore;
class QLabel;
class QLineEdit;
class QScrollArea;
class QTimer;
class QToolButton;
class QVBoxLayout;
class QFrame;

// O painel dos Lembretes (20/12/2026, Lab "Lembretes de novo", opção E "Lista que cresce",
// escolhida pelo Pe depois de recusar a primeira rodada por "poluída"). Só os lembretes e,
// no fim, um "Novo lembrete" apagado que vira linha de escrever. Hora, Feitos e Lixeira
// aparecem só quando chamados. Mesmo padrão de painel do Ganchos: filho do container,
// ancorado à direita, arrasta pelo cabeçalho (duplo clique volta pro lugar); na Luz de
// cabeceira vira gaveta acesa pela arandela, como o Pensário e as Estatísticas.
// Nada some de vez: o que sai vai pra lixeira do painel, com Desfazer.
class RemindersPanel : public QWidget
{
    Q_OBJECT
public:
    explicit RemindersPanel(RemindersStore* store, QWidget* parent = nullptr);

    void togglePanel();
    void openPanel();
    void closePanel();
    bool isPanelOpen() const { return isVisible(); }
    void setTopInset(int px) { m_topInset = px; }
    void setRightInset(int px) { m_rightInset = px; }
    // compatibilidade com quem abria o popup antigo perto do sininho: agora só abre o painel
    void showNear(const QRect&, Qt::Edge = Qt::TopEdge) { openPanel(); }

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyTheme();

private:
    void buildUi();
    void rebuildList();
    void fitHeight();
    void ancorRight();
    void clampToParent();
    void showUndo(const QString& message, std::function<void()> undo);
    QWidget* makeRow(const QString& id, bool done, bool trashed);
    QWidget* makeWhenPicker(const QString& id, qint64 current);
    QWidget* makeNewRow();

    RemindersStore* m_store = nullptr;

    QWidget* m_header = nullptr;
    QLabel* m_title = nullptr;
    QToolButton* m_moreBtn = nullptr;
    QToolButton* m_closeBtn = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_body = nullptr;
    QVBoxLayout* m_list = nullptr;
    QFrame* m_undoBar = nullptr;
    QLabel* m_undoMsg = nullptr;
    QTimer* m_undoTimer = nullptr;
    std::function<void()> m_undo;

    // o que está aberto agora
    QString m_editing;          // id com o texto em edição
    QString m_whenFor;          // id com as escolhas de hora abertas ("new" = a linha nova)
    bool m_pickerOpen = false;  // "Outro dia…" aberto
    int m_pickDay = 0, m_pickMin = 21 * 60;
    bool m_newOpen = false;     // "Novo lembrete" virou linha de escrever
    QString m_newText;
    qint64 m_newDue = 0;
    bool m_showDone = false, m_showTrash = false;
    bool m_rebuildQueued = false;

    int m_topInset = 0;
    int m_rightInset = 0;
    bool m_positioned = false;
    bool m_userPlaced = false;
    bool m_dragging = false;
    QPoint m_dragStartGlobal;
    QPoint m_dragStartPos;
};
