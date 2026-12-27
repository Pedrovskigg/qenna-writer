#pragma once

// O Menu principal na Luz de cabeceira (M1 "A lâmpada vira", escolhida pelo Pe em 18/12/2026;
// Lab LZybyK1RW2o8XaCEBqkhcL).
//
// Com a casca em tinta (LampChrome::ink), o menu inteiro é a folha no escuro: esta camada fica
// por cima de tudo (sem pegar o mouse) e multiplica o que está embaixo pela luz da lâmpada, com
// a mesma curva da luz da página (Look::litAt). A lâmpada anda numa haste em pé entre a coluna
// e a Biblioteca e vira pro que o mouse aponta: o livro, o texto do destaque, um botão da coluna.
// Por cima vai a luzinha do mouse, igual à do resto do app.
//
// Quem diz pra onde mirar:
//  - um widget com a propriedade "lampAim" (QRectF, nas coordenadas dele) manda no próprio
//    alvo: retângulo vazio = o mouse não está em nada dele;
//  - os outros: o widget embaixo do mouse, subindo até o maior pedaço "pequeno" (um cartão,
//    um botão), sem passar das paradas (a coluna, a área da Biblioteca...);
//  - no vazio (margem, vão, um quadro grande) ela acompanha o próprio mouse. Antes ficava parada
//    esperando um alvo, e parecia travada (o Pe, 26/12/2026). Num vão colado ao último alvo ela
//    continua nele, pra não balançar entre um livro e outro.
//  - em descanso (menu abrindo, mouse fora da janela), o retângulo que o menu der.

#include <QElapsedTimer>
#include <QImage>
#include <QList>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <functional>

class LampMenuOverlay : public QWidget {
public:
    explicit LampMenuOverlay(QWidget* host);

    void setRodX(int x);                                  // onde a haste fica, nas coordenadas do menu
    void setStops(const QList<QWidget*>& stops);          // até onde a mira sobe
    void setRestTarget(std::function<QRectF()> fn);       // pra onde a lâmpada olha em descanso
    void rest(bool instant);
    void point(const QRectF& r, bool instant);            // mira um retângulo (do menu) agora
    void sync();                                          // liga e desliga com o tema

protected:
    void paintEvent(QPaintEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    struct Aim { double x = 0, y = 0, a = 0; };
    void tick();
    QRectF aimFor(QWidget* under) const;
    void aimAt(const QRectF& r);
    void look(QWidget* under, const QPoint& at);          // o mouse está em `at`: escolhe o alvo
    double scale() const;
    QRect lightBox(const QPoint& at) const;
    void buildLight();

    QWidget* m_host = nullptr;
    QList<QPointer<QWidget>> m_stops;
    std::function<QRectF()> m_rest;
    int m_rodX = 380;
    Aim m_lamp, m_aim;
    QRectF m_target;         // o último pedaço mirado pelo mouse (vazio = nenhum)
    bool m_placed = false;
    QTimer m_tick;
    QElapsedTimer m_clock;
    qint64 m_lastMs = 0;
    QPoint m_mouse, m_lastGlobal;
    bool m_mouseOn = false;
    int m_n = 0;
    QImage m_light;          // a luz no tamanho da tela (multiplica o que está embaixo)
    bool m_lightDirty = true;
};
