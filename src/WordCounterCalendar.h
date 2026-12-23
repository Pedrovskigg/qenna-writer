#pragma once

#include <QDate>
#include <QWidget>

class QGridLayout;
class QLabel;
class QStackedWidget;
class QToolButton;
class CounterMonthChart;
class CounterSegmented;
class CounterThinBar;
class WordCounter;

// Calendário mensal do WordCounter. Mostra estrelas (1-5) por dia, com base
// em quantas vezes a meta diária foi batida (floor(progress / target)).
class WordCounterCalendar : public QWidget {
    Q_OBJECT
public:
    explicit WordCounterCalendar(WordCounter* counter, QWidget* parent = nullptr);

public slots:
    void refresh();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyThemeStyle();

signals:
    void geometryChanged();

private:
    void buildUi();
    void shiftMonth(int delta);
    void goToToday();
    // "Hoje" pro calendário é o dia da META (WordCounter::currentGoalDayKey,
    // janela rolante de 24h), não o dia do calendário real — senão escrever
    // tarde da noite mostra o dia seguinte (ainda sem nada) como "hoje" mesmo
    // a meta ainda não ter resetado.
    QDate goalToday() const;
    int starsForDay(const QString& dateKey) const;
    double fractionForDay(const QString& dateKey) const;  // progresso / meta
    QString tooltipForDay(const QString& dateKey) const;
    void showDayDetails(const QString& dateKey);
    // Meta do mês (Lab "Meta do mês", opção C): cabeçalho com total, meta e
    // barra; Dias | Ritmo escolhe entre o calendário e o gráfico acumulado.
    void refreshMonthGoal();
    QString fmtValue(double v, bool time, bool withUnit = false) const;

    WordCounter* m_counter;
    QToolButton* m_prevBtn;
    QToolButton* m_nextBtn;
    QToolButton* m_todayBtn;
    QLabel* m_monthLabel;
    QGridLayout* m_grid;
    QLabel* m_summary = nullptr;    // "6 de 15 dias com meta"
    QList<QLabel*> m_legendSwatches;
    QDate m_currentMonth;  // 1º dia do mês mostrado
    QLabel* m_monthTotal = nullptr;    // "18.440 / 29.000 palavras"
    QLabel* m_monthPct = nullptr;      // "63%"
    CounterThinBar* m_monthBar = nullptr;
    QLabel* m_monthSubL = nullptr;     // "31 dias − 2 folgas" / "★ meta do mês batida"
    QLabel* m_monthSubR = nullptr;     // "faltam 10.560"
    CounterSegmented* m_viewSeg = nullptr;  // Dias | Ritmo (lembrado em wordCounter/monthView)
    QStackedWidget* m_views = nullptr;
    CounterMonthChart* m_chart = nullptr;
    QLabel* m_chartLegend = nullptr;
    QLabel* m_chartNote = nullptr;
};
