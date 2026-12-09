#pragma once
// A assistente de IA só aparece com chave (pedido do Pe, 05/12/2026).
//
// Sem chave de API salva (Configurações → Assistente de IA), tudo o que leva
// à assistente some da interface: o botão da estrela nas duas barras, o F9,
// "Revisar com a Mira" e "Gerar imagem disso..." no balão da seleção, "Gerar
// imagem" das fichas e da gaveta e o "Mira resume" da Timeline. A seção das
// Configurações continua lá, porque é por ela que se entra. Colou a chave,
// tudo volta na hora; apagou, tudo some (e o chat aberto fecha).
//
// Quem mostra algo da IA pergunta enabled(); quem precisa reagir à troca
// escuta enabledChanged. Quem grava a chave chama refresh().

#include <QObject>

class AiGate : public QObject
{
    Q_OBJECT
public:
    static AiGate* instance();
    static bool enabled();
    // Assistente escondida pra todo mundo (pedido do Pe, 08/12/2026): com isso
    // ligado, enabled() é sempre falso, mesmo com chave salva, e a seção das
    // Configurações some. A chave guardada não é apagada. Pra trazer a IA de
    // volta, basta pôr kAssistantHidden = false.
    static constexpr bool kAssistantHidden = true;
    static bool assistantHidden() { return kAssistantHidden; }

    // Relê a chave do QSettings e avisa se o estado mudou.
    void refresh();

signals:
    void enabledChanged(bool on);

private:
    explicit AiGate(QObject* parent = nullptr);
    static bool readKey();
    bool m_on = false;
};
