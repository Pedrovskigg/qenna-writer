#pragma once

// Temas de roteiro, etapas 2 e 3 (15/12/2026): a frente da folha. Um vidro por
// cima da viewport do editor (como a máquina do Penina Typist), que não pega o
// mouse sozinho: repassa teclas, cursor e cliques pro roteiro do tema, pinta o
// front(ctx) dele e faz o que ele pede ao editor (Qenna.editor.*: reservar a
// linha, mover a folha, a sombra dela, apertar teclas).

#include "ScriptTheme.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QWidget>

#include <functional>

class QScrollArea;
class SpellEditor;

class ScriptOverlay : public QWidget {
    Q_OBJECT
public:
    ScriptOverlay(QScrollArea* scroll, QWidget* column, SpellEditor* editor);
    // Layout ou tema mudaram (a MainWindow chama junto do Typist).
    void sync();
    // A ficha de personagem toma o lugar da folha: o tema sai de cena até ela voltar.
    void setSuspended(bool on);
    // A ficha do personagem está aberta por cima da folha: o roteiro fica sabendo (app.characterSheet)
    // e continua desenhando; quem quiser acende a página pra ela (a Luz de cabeceira).
    void setCharacterSheet(bool on);
    // A folha andou (Qenna.editor.moveSheet): halo e rolagem vão atrás.
    void setSheetMovedCallback(std::function<void()> fn) { m_sheetMoved = std::move(fn); }
    // Onde a sombra da folha acaba, em pixels da janela (-1 = inteira).
    void setShadowBottomCallback(std::function<void(int)> fn) { m_shadowBottomFn = std::move(fn); }
    // O roteiro escondeu (true) ou devolveu (false) a barra de rolagem do lado da folha.
    void setScrollbarHiddenCallback(std::function<void(bool)> fn) { m_scrollbarFn = std::move(fn); }

protected:
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    bool shouldRun() const;
    void deactivate();
    void pushLive();
    void lineAt(double y, double below, bool scroll, bool keepTop);
    void holdLine(double y, bool scroll);
    void moveSheet(double dx);
    void applyShift();
    void setShadowBottom(double y);
    void press(const QString& code);
    void typeText(const QString& text);
    void ensureTicking(int frames = 2);
    void tick();
    bool handleMouse(QWidget* w, QEvent* ev);
    QRectF sheetInWindow() const;
    double unit() const;          // pixels da janela por unidade da cena

    QPointer<QScrollArea> m_scroll;
    QPointer<QWidget> m_column;
    QPointer<SpellEditor> m_editor;
    QString m_dir;                // a pasta do roteiro em uso
    QTimer m_tick;
    QTimer m_wake;                // Qenna.editor.wake: um tick depois de uma pausa
    QElapsedTimer m_clock;
    qint64 m_lastTick = 0;
    int m_frames = 0;             // quadros pedidos (repaint) além do que o tick() quer
    bool m_active = false;
    bool m_suspended = false;
    bool m_characterSheet = false;
    bool m_holding = false;       // o roteiro pediu lineAt: a folha está reservada
    bool m_mouseEaten = false;    // o roteiro ficou com o clique: o resto dele também é dele
    double m_sheetDx = 0;         // o deslocamento pedido (unidades da cena)
    int m_appliedShift = 0;       // o que a coluna andou de fato (pixels)
    bool m_selfMove = false;
    int m_shadowBottom = -1;
    std::function<void()> m_sheetMoved;
    std::function<void(int)> m_shadowBottomFn;
    std::function<void(bool)> m_scrollbarFn;
    bool m_scrollbarHidden = false;
    bool m_wantPaint = false;   // o roteiro pediu quadro (Qenna.editor.repaint)
    void setScrollbarHidden(bool hidden);
};
