#pragma once

#include "Typist.h"

#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QPointer>
#include <QTimer>
#include <QWidget>

#include <functional>

class QScrollArea;
class SpellEditor;

// A máquina do Qenna's 100 Typist, na frente da folha. Mora por cima da
// viewport da rolagem do editor e não pega o mouse: quem decide o que um
// clique faz é o filtro de eventos (tecla da máquina escreve, alavanca dá
// Enter, o resto da máquina não deixa o clique cair no texto).
//
// Além de pintar, ela "datilografa": a cada tecla a folha anda pro lado (ou a
// máquina, no modo "A máquina"), a linha que se escreve fica na altura do rolo,
// a haste bate, a campainha toca perto do fim da linha e a alavanca volta o
// carro na linha nova. Parada (ou rolando com a roda) a máquina abaixa e
// devolve o texto de baixo.
class TypistOverlay : public QWidget {
    Q_OBJECT
public:
    TypistOverlay(QScrollArea* scroll, QWidget* column, SpellEditor* editor);

    // Chamado pela MainWindow quando o layout ou o tema mudam.
    void sync();
    // A folha andou (o carro): a MainWindow reposiciona halo, vidro e barra.
    void setSheetMovedCallback(std::function<void()> fn) { m_sheetMoved = std::move(fn); }
    // Onde a folha entra na máquina (y da janela; -1 = fora do tema): a sombra
    // da folha, pintada pela mesa, para ali.
    void setShadowBottomCallback(std::function<void(int)> fn) { m_shadowBottomFn = std::move(fn); }
    // Algo toma o lugar da folha (a ficha de personagem, cenário, objeto): a
    // máquina sai de cena até a folha voltar.
    void setSuspended(bool on);

protected:
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    struct KeyInfo {
        bool typed = false;      // escreveu uma letra
        bool space = false;
        bool back = false;
        bool silent = false;     // atalho (Ctrl+...): só reposiciona
        QString code;
    };
    bool shouldRun() const;
    void deactivate();
    void rebuildMachine();
    QRectF sheetInWindow() const;
    QPoint originInWindow() const;
    double lowerDistance() const;
    double carriageDx() const;
    double bodyDx() const;
    bool paperMode() const;
    bool headMode() const;       // "Só a cabeça": folha e máquina paradas
    double headX() const;        // onde a cabeça está, em mm do mundo
    void onKeyPress(int key, Qt::KeyboardModifiers mods, const QString& text);
    void afterKey(const KeyInfo& k);
    void placePaper(bool scroll = true);
    // A faixa embaixo que a máquina cobre, recuada ou não (refeita a cada
    // mudança de tamanho: medida velha deixava texto escondido ou folha vazia).
    void refreshInset();
    void setShiftTarget(double target, bool animate);
    void applyShift();
    void setLowered(bool on);
    void tick();
    void ensureTicking();
    bool handleMouse(QWidget* w, QEvent* ev);
    void sendKey(const QString& code);

    QPointer<QScrollArea> m_scroll;
    QPointer<QWidget> m_column;
    QPointer<SpellEditor> m_editor;
    std::function<void()> m_sheetMoved;
    std::function<void(int)> m_shadowBottomFn;
    void pushShadowBottom();

    Typist::Rig m_rig;
    Typist::Machine m_machine;
    QString m_machineKey;
    QPixmap m_restCache;         // corpo + teclas paradas (sem nada se mexendo)
    QPointF m_restOrigin;
    QString m_restKey;

    // o carro: deslocamento da folha (modo papel) ou da máquina (modo máquina)
    double m_shift = 0, m_shiftFrom = 0, m_shiftTo = 0;
    qint64 m_shiftT0 = -1;
    int m_appliedShift = 0;      // o que a coluna já andou de fato
    bool m_selfMove = false;

    // o que se mexe
    QElapsedTimer m_clock;
    QHash<QString, qint64> m_down;     // tecla -> quando afundou
    QHash<QString, qint64> m_release;  // tecla clicada -> quando sobe
    int m_bar = -1;
    qint64 m_strikeT0 = -1;
    double m_spin = 0;
    qint64 m_leverT0 = -1;
    qint64 m_tagT0 = -1;
    double m_tagAmp = 0;
    double m_lower = 0, m_lowerTarget = 0;
    qint64 m_lastTick = 0;
    QTimer m_tick;
    QTimer m_idle;

    // a última posição do cursor (pra saber se a linha mudou e se passou da campainha)
    bool m_haveLast = false;
    double m_lastLineY = 0, m_lastX = 0;
    bool m_mouseEaten = false;
    bool m_active = false;
    bool m_suspended = false;
};
