#pragma once

#include <QDialog>

class QKeyEvent;
class WordCounter;

class WritingStatsDialog : public QDialog {
    Q_OBJECT
public:
    explicit WritingStatsDialog(WordCounter* counter, QWidget* parent = nullptr);

protected:
    // Fecha com um clique fora dela ou com Esc, não só no ✕ (pedido do Pe, 23/12:
    // "CHATA DE FECHAR").
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void buildUi();

    WordCounter* m_counter;
};
