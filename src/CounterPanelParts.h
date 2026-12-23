#pragma once

#include <QColor>
#include <QStringList>
#include <QVector>
#include <QWidget>
#include <functional>

class QTimer;

// Peças desenhadas do painel do contador em modo full (Contador Lab, 15/11/2026):
// abas de texto, botões segmentados, a barra fina da meta e as barrinhas dos
// últimos dias. Sem Q_OBJECT: avisam por std::function.

// Cor de um dia pela meta: vazio = trilho; meta parcial = acento bem fraco;
// 1 a 5 vezes a meta = acento cada vez mais forte. Usada nas barrinhas e no mês.
QColor counterLevelColor(int stars, double fraction);

// Abas de texto sublinhadas ("Meta · Sprint · Mês").
class CounterTabBar : public QWidget {
public:
    explicit CounterTabBar(QWidget* parent = nullptr);
    void setTabs(const QStringList& labels);
    void setCurrent(int index);
    int current() const { return m_current; }
    // Pontinho pulsando ao lado da aba (o sprint correndo enquanto se olha outra aba).
    void setPulse(int index);
    std::function<void(int)> onChanged;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QFont tabFont() const;
    QVector<QRectF> tabRects() const;
    int tabAt(const QPoint& pos) const;
    QStringList m_labels;
    int m_current = 0;
    int m_hover = -1;
    int m_pulseIndex = -1;
    qreal m_phase = 0;
    QTimer* m_pulseTimer = nullptr;
};

// Botões segmentados ("Capítulos | Gavetas | Tudo").
class CounterSegmented : public QWidget {
public:
    explicit CounterSegmented(QWidget* parent = nullptr);
    void setOptions(const QStringList& labels, const QStringList& tooltips = {});
    void setCurrent(int index);
    int current() const { return m_current; }
    std::function<void(int)> onChanged;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    bool event(QEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    int indexAt(const QPoint& pos) const;
    QStringList m_labels;
    QStringList m_tips;
    int m_current = 0;
    int m_hover = -1;
};

// Barra fina de progresso (5 px). Fica verde quando a meta é batida.
class CounterThinBar : public QWidget {
public:
    explicit CounterThinBar(QWidget* parent = nullptr);
    void setValue(double fraction, bool done);
    QSize sizeHint() const override { return { 100, 5 }; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    double m_value = 0;
    bool m_done = false;
};

// Barrinhas dos últimos dias: a altura e a cor dizem quanto da meta saiu.
class CounterDayStrip : public QWidget {
public:
    struct Day {
        double fraction = 0;   // progresso / meta daquele dia
        int stars = 0;         // vezes que a meta foi batida (0–5)
        bool offDay = false;   // folga marcada
        bool today = false;
        QString tooltip;
    };
    explicit CounterDayStrip(QWidget* parent = nullptr);
    void setDays(const QVector<Day>& days);
    std::function<void()> onClicked;
    QSize sizeHint() const override { return { 228, 26 }; }

protected:
    bool event(QEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;

private:
    QRectF barSlot(int i) const;
    QVector<Day> m_days;
};

// Ritmo do mês (Lab "Meta do mês", opção C): o mês acumulado dia a dia.
// Tracejada = onde a meta manda estar; cheia = o que foi escrito; pontilhada =
// pra onde o ritmo atual leva até o fim do mês (só no mês de hoje).
class CounterMonthChart : public QWidget {
public:
    explicit CounterMonthChart(QWidget* parent = nullptr);
    // actual/ideal: acumulados, [0] = 0 e [d] = até o fim do dia d.
    // elapsed: dias já vividos; projection < 0 = sem projeção.
    // tips[d - 1]: o texto que aparece com o mouse em cima do dia d.
    void setData(const QVector<double>& actual, const QVector<double>& ideal,
                 int elapsed, double projection, const QStringList& tips);
    QSize sizeHint() const override { return { 228, 150 }; }
    QSize minimumSizeHint() const override { return { 120, 90 }; }

protected:
    bool event(QEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QRectF plotRect() const;
    int dayAt(qreal x) const;
    QVector<double> m_actual, m_ideal;
    int m_elapsed = 0;
    double m_projection = -1;
    QStringList m_tips;
    int m_hover = -1;
};

// Barras verticais simples com rótulo embaixo, risquinho opcional da meta e
// valor escrito em cima só nas que pedem (Estatísticas: mês a mês e dias da semana).
class CounterBarChart : public QWidget {
public:
    enum class Tone { Accent, Success, Muted, Faint, AccentFaded, SuccessFaded };
    struct Bar {
        double value = 0;
        double target = -1;     // < 0: sem risquinho
        QString label;          // embaixo
        QString valueText;      // em cima (vazio = nada)
        bool strongLabel = false;
        Tone tone = Tone::Accent;
        QString tooltip;
    };
    explicit CounterBarChart(QWidget* parent = nullptr);
    void setBars(const QVector<Bar>& bars, int height);
    QSize sizeHint() const override { return { 282, m_height }; }

protected:
    bool event(QEvent*) override;
    void paintEvent(QPaintEvent*) override;

private:
    QRectF slot(int i) const;
    QVector<Bar> m_bars;
    int m_height = 100;
};
