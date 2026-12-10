#pragma once
// Modo máquina de escrever (10/12/2026, Pe: "o que você está escrevendo sempre
// fica no centro da tela (igual fica no typist nosso)... Toggle de on e off na
// topbar").
//
// Enquanto você escreve, a folha rola pra linha do cursor ficar na altura do meio
// da tela. A rolagem ganha meia tela antes do começo e meia depois do fim, pra até
// a primeira e a última linha chegarem lá. Só a tecla (e o ditado) puxam a linha
// pro meio: o clique e a roda do mouse andam livres, e a próxima letra volta.
// No tema Penina Typist (texto corrido) quem manda é a máquina dele.
//
// Vale pro app inteiro, como a letra capitular.

#include <QObject>

namespace TypewriterMode {

bool enabled();
void setEnabled(bool on);

class Notifier : public QObject {
    Q_OBJECT
signals:
    void changed();
};
Notifier* notifier();

} // namespace TypewriterMode
