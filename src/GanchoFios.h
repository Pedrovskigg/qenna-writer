#pragma once

// Desenho dos fios do painel de Ganchos (06/12/2026). Mora num cabeçalho
// próprio só pra cobaia (output/ganchos-check.cpp) enxergar as linhas; quem
// usa é o GanchosPanel.

#include "A11y.h"
#include "GanchoStore.h"
#include "LampChrome.h"
#include "Theme.h"

#include <QCoreApplication>
#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>
#include <QToolTip>
#include <QVector>
#include <QWidget>

#include <cmath>
#include <functional>

namespace GanchoFiosDraw {
inline QColor themeColor(const QString& css) { return Theme::toColor(css); }
inline QColor withAlpha(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }
}

// Desenho dos fios: eixo de capítulos em cima e uma linha por gancho. Pintado
// à mão (QPainter), como a Partitura das Estatísticas.
// Leitor de tela (21/12/2026): cada fio é um item da lista ("nome, em aberto há
// 3 capítulos", com onde começa e o prazo na descrição). Tab chega na lista,
// as setas andam pelos fios (e abrem o gancho embaixo, como o clique), e o
// anel tracejado só aparece quando o foco chegou pelo teclado.
class GanchoFios : public QWidget, public A11yItemSource {
public:
    struct Row {
        QString id, name, sub;
        GanchoStore::State state = GanchoStore::State::Open;
        int plant = -1;        // índice no eixo; -1 = antes do escopo
        int pay = -1;          // -1 = em aberto ou depois do escopo
        bool payOutside = false;
        int due = -1;          // coluna do prazo (aberto com prazo); -1 = sem prazo ou fora do eixo
        bool overdue = false;  // o livro já passou do capítulo do prazo
        QVector<int> echoes;
    };

    explicit GanchoFios(QWidget* parent) : QWidget(parent)
    {
        setMouseTracking(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFocusPolicy(Qt::TabFocus);
        setAccessibleName(QCoreApplication::translate("GanchoFios", "Ganchos"));
    }

    // ── leitor de tela
    int a11yCount() const override { return int(m_rows.size()); }
    QString a11yName(int i) const override
    {
        if (i < 0 || i >= m_rows.size()) return {};
        const Row& r = m_rows.at(i);
        return r.sub.isEmpty() ? r.name : r.name + QStringLiteral(", ") + r.sub;
    }
    QString a11yDescription(int i) const override
    {
        if (i < 0 || i >= m_rows.size()) return {};
        const Row& r = m_rows.at(i);
        QStringList out;
        if (r.plant >= 0 && r.plant < m_chapters.size())
            out << QCoreApplication::translate("GanchoFios", "Começa em: %1.").arg(m_chapters.at(r.plant));
        if (r.state == GanchoStore::State::Open && r.due >= 0 && r.due < m_chapters.size())
            out << (r.overdue ? QCoreApplication::translate("GanchoFios", "Prazo: %1, já passou.")
                              : QCoreApplication::translate("GanchoFios", "Prazo: %1.")).arg(m_chapters.at(r.due));
        return out.join(QLatin1Char(' '));
    }
    QRect a11yRect(int i) const override { return QRect(0, kAxisH + i * kRowH, width(), kRowH); }
    bool a11ySelected(int i) const override { return i >= 0 && i < m_rows.size() && m_rows.at(i).id == m_selected; }
    int a11yFocus() const override
    {
        for (int i = 0; i < m_rows.size(); ++i) if (m_rows.at(i).id == m_selected) return i;
        return m_rows.isEmpty() ? -1 : 0;
    }
    void a11yActivate(int i) override
    {
        if (i >= 0 && i < m_rows.size() && onClick) onClick(m_rows.at(i).id);
    }

    std::function<void(const QString&)> onClick;

    void setData(const QVector<Row>& rows, const QStringList& chapters, const QString& selected)
    {
        m_rows = rows;
        m_chapters = chapters;
        m_selected = selected;
        m_hover = -1;
        setFixedHeight(kAxisH + qMax(1, int(m_rows.size())) * kRowH + 6);
        update();
        A11y::itemsChanged(this);
    }
    void setSelected(const QString& id) { m_selected = id; update(); }
    void setLabels(const QString& axis, const QString& end) { m_axisLabel = axis; m_endLabel = end; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor text = GanchoFiosDraw::themeColor(Theme::textPrimary());
        const QColor muted = GanchoFiosDraw::themeColor(Theme::textMuted());
        const QColor line = GanchoFiosDraw::themeColor(Theme::subtleBorder());
        const QColor thread = GanchoFiosDraw::themeColor(Theme::accentDanger());
        const QColor accent = GanchoFiosDraw::themeColor(Theme::accentDefault());
        // na Luz de cabeceira o fundo é a luz da lâmpada (varia de ponto a ponto): o ponto não leva
        // fundo de papel, e o fio é recortado em volta do ponto vazado pra não passar por dentro
        const bool ink = LampChrome::ink();
        const QColor bg = ink ? QColor(Qt::transparent) : GanchoFiosDraw::themeColor(Theme::panelBackground());
        const int n = m_chapters.size();
        const QRectF tr = track();

        // Eixo: número de cada capítulo e o "fim". Com muitos capítulos, pula
        // rótulos pra caber (todo capítulo continua com sua coluna).
        QFont small = font();
        small.setPixelSize(11);
        p.setFont(small);
        const QFontMetrics fm(small);
        const int step = qMax(1, int(std::ceil((n + 1) * 22.0 / qMax(1.0, tr.width()))));
        p.setPen(muted);
        p.drawText(QRectF(8, 0, labelW() - 8, kAxisH), Qt::AlignVCenter | Qt::AlignLeft, m_axisLabel);
        for (int i = 0; i < n; ++i) {
            if (i % step != 0 && i != n - 1) continue;
            const QString s = QString::number(i + 1);
            p.drawText(QRectF(X(i) - 14, 0, 28, kAxisH), Qt::AlignCenter, s);
        }
        p.drawText(QRectF(X(n) - 20, 0, 40, kAxisH), Qt::AlignCenter, m_endLabel);
        p.setPen(QPen(line, 1));
        p.drawLine(QPointF(0, kAxisH - 0.5), QPointF(width(), kAxisH - 0.5));

        QFont nameFont = font();
        nameFont.setPixelSize(13);
        QFont subFont = font();
        subFont.setPixelSize(11);
        const QFontMetrics nfm(nameFont), sfm(subFont);

        for (int r = 0; r < m_rows.size(); ++r) {
            const Row& row = m_rows.at(r);
            const QRectF rr(0, kAxisH + r * kRowH, width(), kRowH);
            if (row.id == m_selected || r == m_hover) {
                p.setPen(Qt::NoPen);
                // a cor de hover do tema já vem translúcida: só suaviza mais no hover
                QColor hl = GanchoFiosDraw::themeColor(Theme::hoverOverlay());
                if (row.id != m_selected) hl.setAlphaF(hl.alphaF() * 0.6);
                p.setBrush(hl);
                p.drawRoundedRect(rr.adjusted(2, 2, -2, -2), 7, 7);
                if (row.id == m_selected) {
                    p.setBrush(accent);
                    p.drawRoundedRect(QRectF(2, rr.top() + 8, 3, kRowH - 16), 1.5, 1.5);
                }
            }
            // rótulo
            const qreal lx = 10, lw = labelW() - 16;
            p.setFont(nameFont);
            p.setPen(row.state == GanchoStore::State::Decoy ? muted : text);
            p.drawText(QRectF(lx, rr.top() + 4, lw, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       nfm.elidedText(row.name, Qt::ElideRight, int(lw)));
            p.setFont(subFont);
            p.setPen(row.overdue ? thread : muted);
            p.drawText(QRectF(lx, rr.top() + 21, lw, 15), Qt::AlignLeft | Qt::AlignVCenter,
                       sfm.elidedText(row.sub, Qt::ElideRight, int(lw)));

            // grade fininha das colunas
            p.setPen(QPen(GanchoFiosDraw::withAlpha(line, 0.55), 1));
            for (int i = 0; i <= n; ++i) {
                const qreal gx = tr.left() + tr.width() * i / qreal(n + 1);
                p.drawLine(QPointF(gx, rr.top() + 9), QPointF(gx, rr.bottom() - 9));
            }

            const qreal cy = rr.center().y();
            const qreal x0 = row.plant >= 0 ? X(row.plant) : tr.left();
            if (row.state == GanchoStore::State::Paid) {
                const qreal x1 = row.payOutside ? tr.right() : (row.pay >= 0 ? X(row.pay) : x0);
                const bool hollow = !row.payOutside && row.pay >= 0;
                if (ink && hollow) {
                    QPainterPath all, hole;
                    all.addRect(QRectF(rect()));
                    hole.addEllipse(QPointF(x1, cy), 5.0, 5.0);
                    p.setClipPath(all.subtracted(hole));
                }
                p.setPen(QPen(thread, 2.4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(x0, cy), QPointF(x1, cy));
                for (int e : row.echoes) {
                    if (e < 0) continue;
                    p.setPen(QPen(GanchoFiosDraw::withAlpha(thread, 0.45), 2, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(QPointF(x1, cy), QPointF(X(e), cy));
                    p.setPen(QPen(thread, 2, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(QPointF(X(e), cy - 5), QPointF(X(e), cy + 5));
                }
                if (ink && hollow) p.setClipping(false);
                if (row.plant >= 0) dot(p, QPointF(x0, cy), thread, bg, true);
                if (hollow) dot(p, QPointF(x1, cy), thread, bg, false);
            } else if (row.state == GanchoStore::State::Open) {
                // prazo: uma bandeirinha na coluna do capítulo combinado
                if (row.due >= 0 && row.due < n) {
                    const qreal fx = X(row.due);
                    p.setPen(QPen(row.overdue ? thread : GanchoFiosDraw::withAlpha(text, 0.55), 1.6, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(QPointF(fx, cy - 11), QPointF(fx, cy + 9));
                    QPainterPath flag;
                    flag.moveTo(fx, cy - 11);
                    flag.lineTo(fx + 8, cy - 8);
                    flag.lineTo(fx, cy - 5);
                    flag.closeSubpath();
                    p.setPen(Qt::NoPen);
                    p.setBrush(row.overdue ? thread : GanchoFiosDraw::withAlpha(text, 0.55));
                    p.drawPath(flag);
                    p.setBrush(Qt::NoBrush);
                }
                const qreal xe = X(n) - 9;
                QPen dash(thread, 2.2, Qt::CustomDashLine, Qt::FlatCap);
                dash.setDashPattern({ 2.6, 1.8 });
                p.setPen(dash);
                if (xe > x0) p.drawLine(QPointF(x0, cy), QPointF(xe, cy));
                // a ponta solta: o fio se enrola e sobra
                QPainterPath curl;
                curl.moveTo(xe, cy);
                curl.cubicTo(xe + 5, cy, xe + 5, cy - 7, xe + 10, cy - 7);
                curl.cubicTo(xe + 15, cy - 7, xe + 15, cy + 2, xe + 10, cy + 2);
                curl.cubicTo(xe + 6, cy + 2, xe + 7, cy - 4, xe + 11, cy - 4);
                curl.cubicTo(xe + 15, cy - 4, xe + 16, cy + 3, xe + 19, cy + 7);
                p.setPen(QPen(thread, 2.0, Qt::SolidLine, Qt::RoundCap));
                p.setBrush(Qt::NoBrush);
                p.drawPath(curl);
                if (row.plant >= 0) dot(p, QPointF(x0, cy), thread, bg, true);
            } else {
                const qreal xe = n > 0 ? X(n - 1) : x0;
                QPen dots(GanchoFiosDraw::withAlpha(muted, 0.8), 1.8, Qt::DotLine, Qt::RoundCap);
                p.setPen(dots);
                if (xe > x0) p.drawLine(QPointF(x0, cy), QPointF(xe, cy));
                if (row.plant >= 0) dot(p, QPointF(x0, cy), muted, bg, true);
            }
        }
        if (m_keyboard && hasFocus()) {
            const int f = a11yFocus();
            if (f >= 0) {
                QPen ring(accent, 1.6, Qt::DashLine);
                p.setPen(ring);
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(QRectF(a11yRect(f)).adjusted(2.5, 2.5, -2.5, -2.5), 7, 7);
            }
        }
    }

    void focusInEvent(QFocusEvent* e) override
    {
        m_keyboard = e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason
            || e->reason() == Qt::ShortcutFocusReason;
        QWidget::focusInEvent(e);
        update();
        if (m_keyboard) A11y::itemFocused(this, a11yFocus());
    }
    void focusOutEvent(QFocusEvent* e) override { m_keyboard = false; QWidget::focusOutEvent(e); update(); }
    void keyPressEvent(QKeyEvent* e) override
    {
        const int n = int(m_rows.size());
        if (n == 0) { QWidget::keyPressEvent(e); return; }
        const int f = a11yFocus();
        int to = -1;
        switch (e->key()) {
        case Qt::Key_Down: case Qt::Key_Right: to = qMin(n - 1, f + 1); break;
        case Qt::Key_Up: case Qt::Key_Left: to = qMax(0, f - 1); break;
        case Qt::Key_Home: to = 0; break;
        case Qt::Key_End: to = n - 1; break;
        case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Space: to = qMax(0, f); break;
        default: QWidget::keyPressEvent(e); return;
        }
        m_keyboard = true;
        a11yActivate(to);   // abre o gancho embaixo, como o clique
        update();
        A11y::itemFocused(this, to);
        e->accept();
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        const int r = rowAt(e->position().y());
        if (r != m_hover) { m_hover = r; update(); }
        setCursor(r >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
    void leaveEvent(QEvent*) override { if (m_hover != -1) { m_hover = -1; update(); } }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const int r = rowAt(e->position().y());
        if (r >= 0 && onClick) onClick(m_rows.at(r).id);
    }
    bool event(QEvent* e) override
    {
        if (e->type() == QEvent::ToolTip) {
            auto* he = static_cast<QHelpEvent*>(e);
            if (he->pos().y() < kAxisH && he->pos().x() >= track().left()) {
                const int n = m_chapters.size();
                const int i = int((he->pos().x() - track().left()) / track().width() * (n + 1));
                if (i >= 0 && i < n) { QToolTip::showText(he->globalPos(), m_chapters.at(i), this); return true; }
            }
            QToolTip::hideText();
            e->ignore();
            return true;
        }
        return QWidget::event(e);
    }

private:
    static constexpr int kAxisH = 26;
    static constexpr int kRowH = 42;

    int labelW() const { return qBound(110, int(width() * 0.32), 180); }
    QRectF track() const { return QRectF(labelW(), 0, qMax(40, width() - labelW() - 10), height()); }
    qreal X(int idx) const
    {
        const QRectF t = track();
        return t.left() + t.width() * (idx + 0.5) / qreal(m_chapters.size() + 1);
    }
    int rowAt(qreal y) const
    {
        if (y < kAxisH) return -1;
        const int r = int((y - kAxisH) / kRowH);
        return r < m_rows.size() ? r : -1;
    }
    static void dot(QPainter& p, const QPointF& c, const QColor& col, const QColor& bg, bool filled)
    {
        p.setPen(filled ? QPen(bg, 2) : QPen(col, 2.4));
        p.setBrush(filled ? col : bg);
        p.drawEllipse(c, filled ? 5.5 : 5.0, filled ? 5.5 : 5.0);
    }

    QVector<Row> m_rows;
    QStringList m_chapters;
    QString m_selected;
    QString m_axisLabel, m_endLabel;
    int m_hover = -1;
    bool m_keyboard = false;   // o foco chegou pelo teclado: mostra o anel
};

