#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantAnimation>
#include <functional>

class QCheckBox;
class QLabel;
class QToolButton;
class QWidget;
class TourCard;
class TourShade;

// Passeio de boas-vindas (07/12/2026, desenho do Pe; Tutorial Lab 1,
// F1MvV84qEdDh4mrxx6Aq6z). Projeto novo → a janelinha "Quer uma ajuda pra
// começar?". Aceitou → balões nas três barras, um passo de cada vez: a parte
// apontada fica com um anel, o resto escurece de leve, e o balão sai dela com
// uma setinha. Nada trava: a camada deixa o clique passar (dá pra mexer no app
// durante o passeio), fazer o que o balão pede só marca o passo como feito, e
// Próximo/Pular funcionam sempre.
//
// O alvo de cada passo é uma função, chamada de novo a cada instante: a barra
// muda de estilo, de lado, gira de aba, e o anel vai atrás. Quem monta os
// passos é a MainWindow (MainWindowTour.cpp), que enxerga as barras.
class OnboardingTour : public QObject
{
    Q_OBJECT
public:
    struct Step {
        int section = 0;                     // índice em sections
        QString title;
        std::function<QString()> text;       // pode mudar (a aba aberta, por exemplo)
        std::function<QRect()> target;       // em coordenadas do host; vazio = sem alvo
        QString todo;                        // "Clique no Q pra espiar." (vazio = passo sem ação)
        std::function<QString()> did;        // "Isso. ..." quando a ação foi feita
        std::function<bool()> poll;          // a ação foi feita? (consultado no relógio)
        QString key;                         // ação marcada de fora (markDone)
        std::function<void()> enter;         // ao entrar no passo
        std::function<bool()> skip;          // true = pula este passo (não tem o que mostrar agora)
        // Lado do alvo onde o balão fica (0 = o passeio decide). LeftEdge = o
        // balão à direita do alvo (a seta sai da borda esquerda dele).
        Qt::Edge side = Qt::Edge(0);
    };

    OnboardingTour(QWidget* host, const QStringList& sections, const QList<Step>& steps,
                   const QString& endText);
    ~OnboardingTour() override;

    void openInvite();    // a janelinha
    void startTour();     // direto no passeio (a Ajuda chama assim)
    void markDone(const QString& key);
    bool inTour() const { return m_state == Tour || m_state == End; }
    // Onde moram os painéis (a MainWindow põe os dela no editorContainer). O que
    // abrir ali DURANTE o passeio aparece claro, fora da sombra.
    void addPanelHost(QWidget* w);
    // Dicas de uma ferramenta (Lousa, 07/12/2026): sem fim de passeio (o
    // último passo fecha com "Entendi"), o texto do Pular é da ferramenta, e o
    // Esc fica com a ferramenta enquanto ela tiver o que cancelar (sair da
    // caneta, desmarcar um card).
    void setSkipTip(const QString& tip);
    void setEscBusy(std::function<bool()> busy) { m_escBusy = std::move(busy); }
    // Só esta parte do host escurece (a folha de Novo projeto, 10/12/2026: o
    // host é a janela da folha, alargada com uma faixa transparente pro balão).
    void setDimArea(std::function<QRect()> area) { m_dimArea = std::move(area); }
    // Fecha o passeio de fora (o Esc da folha fecha o tutorial, não a folha).
    void stop();
    // O último balão lembra da Ajuda (10/12/2026, pedido do Pe): "Caso ainda tenha
    // dúvidas... no Painel de Ajuda", e o nome abre a Ajuda neste tópico. Quem abre
    // a Ajuda é a MainWindow (setHelpOpener, uma vez só).
    void setHelpTopic(const QString& id) { m_helpTopic = id; }
    // Balão mais largo pra texto que explica (a Timeline, 11/12/2026: 380).
    void setCardWidth(int w) { m_cardWidth = w; }
    static void setHelpOpener(std::function<void(const QString&)> open);

signals:
    // Respondeu a janelinha: aceitou ou não, e se marcou "não perguntar".
    void inviteAnswered(bool accepted, bool dontAskAgain);
    // O passeio acabou: completed = chegou no fim; false = pulou.
    void finished(bool completed);

protected:
    bool eventFilter(QObject* watched, QEvent* e) override;

private:
    enum State { Idle, Invite, Tour, End };

    void go(State s, int step = 0);
    void next();
    void back();
    void close(bool completed);
    void refresh(bool force);
    void place();
    bool trackPanels();   // true = mudou o que está aberto e claro
    void ensureOnTop();
    QRect currentTarget() const;
    bool skipped(int i) const;
    int nextShown(int from, int dir) const;   // próximo passo que aparece (-1 = nenhum)
    void applyStyle();
    QString helpNote() const;
    void openHelp();
    // Leitor de tela (21/12/2026): o balão fala. Na 1ª vez o foco vai pro
    // Próximo (o leitor lê o botão e a explicação); depois, cada passo novo e
    // cada "Isso. ..." é anunciado. Só com leitor ligado (A11y::screenReaderOn).
    void speak(bool hadFocus);
    QString targetName() const;   // nome do que o anel aponta (pro leitor)
    bool cardHasFocus() const;
    QList<QWidget*> focusChain() const;   // o Tab anda só por aqui
    void releaseFocus();          // o foco volta pra onde estava antes do balão

    QPointer<QWidget> m_host;
    TourShade* m_shade = nullptr;
    TourCard* m_card = nullptr;
    QStringList m_sections;
    QList<Step> m_steps;
    QString m_endText;
    State m_state = Idle;
    int m_step = 0;
    QList<bool> m_done;
    QRect m_lastTarget;
    QString m_lastText;
    QString m_lastDid;
    QList<QPointer<QWidget>> m_panelHosts;
    QSet<QWidget*> m_initialKids;     // aberto quando o passeio começou: fica escurecido (só comparação)
    bool m_snapshot = false;
    QList<QPointer<QWidget>> m_bright; // aberto durante o passeio: fica claro
    std::function<bool()> m_escBusy;
    std::function<QRect()> m_dimArea;
    QString m_helpTopic;
    int m_cardWidth = 0;
    QPointer<QWidget> m_returnFocus;
    bool m_srFocused = false;
    QString m_spokenKey;
    QString m_spokenDid;
    QTimer m_clock;
    QVariantAnimation m_pulse;

    // Peças do balão.
    QLabel* m_where = nullptr;
    QWidget* m_pips = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_text = nullptr;
    QWidget* m_actionRow = nullptr;
    QLabel* m_actionIcon = nullptr;   // ✓ ou → desenhados (a fonte da interface nem sempre tem os símbolos)
    QLabel* m_action = nullptr;
    QCheckBox* m_noAsk = nullptr;
    QToolButton* m_skip = nullptr;
    QToolButton* m_back = nullptr;
    QToolButton* m_next = nullptr;
    QToolButton* m_later = nullptr;
};
