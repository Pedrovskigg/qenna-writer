#pragma once

// Prazo do gancho: [ − ]  5 capítulos  [ + ]. Substituiu o QSpinBox (06/12):
// as setinhas dele sumiam com o estilo e o "Sem prazo" tinha que ser apagado
// pra digitar ("tá meio contra intuitivo"). Aqui é só clicar (segurar repete)
// ou girar a rodinha em cima do número. 0 = sem prazo.

#include "A11y.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QWheelEvent>
#include <QWidget>

#include <functional>

class GanchoDueStepper : public QWidget {
public:
    explicit GanchoDueStepper(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* l = new QHBoxLayout(this);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        m_minus = makeButton(QStringLiteral("−"), QCoreApplication::translate("GanchoDueStepper", "Um capítulo a menos"));
        m_value = new QLabel(this);
        m_value->setObjectName(QStringLiteral("dueValue"));
        m_value->setAlignment(Qt::AlignCenter);
        m_value->setMinimumWidth(104);
        m_plus = makeButton(QStringLiteral("+"), QCoreApplication::translate("GanchoDueStepper", "Um capítulo a mais"));
        l->addWidget(m_minus);
        l->addWidget(m_value);
        l->addWidget(m_plus);
        connect(m_minus, &QToolButton::clicked, this, [this]() { step(-1); });
        connect(m_plus, &QToolButton::clicked, this, [this]() { step(+1); });
        refresh();
    }

    std::function<void(int)> onChanged;

    int value() const { return m_n; }
    // notify = false: só mostra (o painel reabrindo um gancho não regrava).
    void setValue(int n, bool notify = false)
    {
        n = qBound(0, n, 99);
        if (n == m_n) return;
        m_n = n;
        refresh();
        if (notify && onChanged) onChanged(m_n);
    }

protected:
    void wheelEvent(QWheelEvent* e) override
    {
        const int d = e->angleDelta().y();
        if (d == 0) { e->ignore(); return; }
        step(d > 0 ? +1 : -1);
        e->accept();
    }

private:
    QToolButton* makeButton(const QString& text, const QString& tip)
    {
        auto* b = new QToolButton(this);
        b->setObjectName(QStringLiteral("dueStep"));
        b->setText(text);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setAutoRepeat(true);
        b->setAutoRepeatDelay(380);
        b->setAutoRepeatInterval(90);
        b->setFixedSize(26, 26);
        return b;
    }
    void step(int d)
    {
        const int before = m_n;
        setValue(m_n + d, true);
        // Leitor de tela: os botões dizem "um a mais"; o número novo é anunciado.
        if (m_n != before && A11y::screenReaderOn()) A11y::announce(this, m_value->text());
    }
    void refresh()
    {
        if (m_n == 0) m_value->setText(QCoreApplication::translate("GanchoDueStepper", "Sem prazo"));
        else if (m_n == 1) m_value->setText(QCoreApplication::translate("GanchoDueStepper", "1 capítulo"));
        else m_value->setText(QCoreApplication::translate("GanchoDueStepper", "%1 capítulos").arg(m_n));
        m_minus->setAccessibleDescription(m_value->text());
        m_plus->setAccessibleDescription(m_value->text());
        m_minus->setEnabled(m_n > 0);
        m_plus->setEnabled(m_n < 99);
    }

    QToolButton* m_minus = nullptr;
    QToolButton* m_plus = nullptr;
    QLabel* m_value = nullptr;
    int m_n = 0;
};
