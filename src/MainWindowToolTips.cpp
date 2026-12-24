// Dicas das ferramentas (08/12/2026, Tutorial Lab 2, Kvqj9pRVcZTUB2pyMEHM8j,
// aprovado pelo Pe: "Aprovado o Lab 2, pode seguir com ele"). Quem aceitou a
// ajuda do projeto novo ganha, na primeira vez que abre cada ferramenta,
// balões curtinhos dentro dela: Manuscritos, Personagens, Referência, Criador
// de Mundos, Pensário, Ganchos e o Contador aberto inteiro. Uma vez por
// ferramenta; Pular fecha só aquela; esperam o passeio das barras acabar.
//
// Cada ferramenta abre por mais de um caminho (LeftBar, RightBar, barra de
// cima, atalho, Criador...), então em vez de pendurar em cada botão um vigia
// leve olha qual delas está aberta (a cada 300 ms, só enquanto houver dica
// devendo) e solta os balões quando ela firma aberta. Fechou a ferramenta no
// meio: os balões saem junto e voltam na próxima vez.
//
// Lousa e Mapa têm as dicas deles (LousaTips.cpp, carto/CartoTips.cpp).
#include "MainWindow.h"

#include "CounterFaceWidget.h"
#include "CriadorWindow.h"
#include "DrawerListPanel.h"
#include "GanchosPanel.h"
#include "TrechosPanel.h"
#include "ManuscriptPanel.h"
#include "MesaPanel.h"
#include "OnboardingTour.h"
#include <QHash>
#include "PensarioPanel.h"
#include "ProjectModel.h"
#include "RefMenuPanel.h"
#include "WordCountPanel.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QLineEdit>
#include <QSettings>
#include <QTimer>

#include <memory>

namespace {

const QStringList kToolTipIds = { QStringLiteral("criador"), QStringLiteral("manuscritos"), QStringLiteral("personagens"),
                                  QStringLiteral("referencia"), QStringLiteral("pensario"), QStringLiteral("ganchos"),
                                  QStringLiteral("contador"), QStringLiteral("mesa"), QStringLiteral("trechos") };

// O retângulo dos widgets visíveis, nas coordenadas do host (que pode ser
// outra janela: vai pelo global).
QRect tipUnite(QWidget* host, const QList<QWidget*>& ws)
{
    QRect r;
    if (!host) return r;
    for (QWidget* w : ws) {
        if (!w || !w->isVisible() || w->width() < 2 || w->height() < 2) continue;
        r = r.united(QRect(host->mapFromGlobal(w->mapToGlobal(QPoint(0, 0))), w->size()));
    }
    return r;
}

// Botões visíveis do painel pela dica (tooltip) ou pelo texto. As frases vêm
// traduzidas no contexto do painel, igual ao que ele mostra.
QList<QWidget*> tipButtons(QWidget* root, const char* context, std::initializer_list<const char*> sources, bool contains = false)
{
    QList<QWidget*> out;
    if (!root || !root->isVisible()) return out;
    QStringList want;
    for (const char* s : sources) want << QCoreApplication::translate(context, s);
    for (QAbstractButton* b : root->findChildren<QAbstractButton*>()) {
        if (!b->isVisible()) continue;
        const QString tip = b->toolTip(), text = b->text().trimmed();
        for (const QString& w : want) {
            if (tip == w || text == w || (contains && text.contains(w))) { out << b; break; }
        }
    }
    return out;
}

QWidget* tipNamed(QWidget* root, const char* name)
{
    if (!root) return nullptr;
    for (QWidget* w : root->findChildren<QWidget*>(QString::fromLatin1(name)))
        if (w->isVisible()) return w;
    return nullptr;
}

// Só a faixa de cima de um widget (a lista inteira faria um anel do tamanho do painel).
QRect tipTop(QRect r, int h)
{
    if (r.isEmpty()) return r;
    r.setHeight(std::min(r.height(), h));
    return r;
}

} // namespace

bool MainWindow::toolTipToolOpen(const QString& id) const
{
    if (id == QLatin1String("criador"))
        return criadorWindow && criadorWindow->isVisible() && !criadorWindow->isMinimized();
    if (!isVisible() || isMinimized()) return false;
    if (id == QLatin1String("manuscritos")) return manuscriptPanel && manuscriptPanel->isPanelOpen();
    if (id == QLatin1String("personagens"))
        return drawerListPanel && drawerListPanel->isVisible() && drawerListPanel->isPanelOpen()
               && drawerListPanel->showsCharacters();
    if (id == QLatin1String("referencia")) return refMenuPanel && refMenuPanel->isVisible();
    if (id == QLatin1String("pensario")) return pensarioPanel && pensarioPanel->isVisible() && pensarioPanel->isPanelOpen();
    if (id == QLatin1String("ganchos")) return ganchosPanel && ganchosPanel->isPanelOpen();
    if (id == QLatin1String("trechos")) return trechosPanel && trechosPanel->isPanelOpen();
    if (id == QLatin1String("mesa")) return mesaPanel && mesaPanel->tipsReady();
    if (id == QLatin1String("contador")) return wordCountPanel && wordCountPanel->isVisible() && wordCountPanel->isFullMode();
    return false;
}

void MainWindow::armToolTips()
{
    if (!QSettings().value(QStringLiteral("onboarding/toolTips"), false).toBool()) return;
    if (!m_toolTipPoll) {
        m_toolTipPoll = new QTimer(this);
        m_toolTipPoll->setInterval(300);
        connect(m_toolTipPoll, &QTimer::timeout, this, &MainWindow::pollToolTips);
    }
    m_toolTipCandidate.clear();
    m_toolTipPoll->start();
}

void MainWindow::pollToolTips()
{
    if (m_toolTip) {
        // A ferramenta fechou (ou trocou de gaveta) no meio: os balões saem sem contar como vistos.
        // (a Mesa avisa sozinha quando sobe: um puxão na barra no meio do passo não conta)
        if (m_toolTipId != QLatin1String("mesa") && !toolTipToolOpen(m_toolTipId)) delete m_toolTip.data();
        return;
    }
    QSettings s;
    if (!s.value(QStringLiteral("onboarding/toolTips"), false).toBool()) { m_toolTipPoll->stop(); return; }
    bool owed = false;
    QString cand;
    for (const QString& id : kToolTipIds) {
        if (s.value(QStringLiteral("onboarding/tip/") + id, false).toBool()) continue;
        owed = true;
        if (!cand.isEmpty() || !toolTipToolOpen(id)) continue;
        // a janela da ferramenta é a que está na frente (o Criador é janela própria; a
        // Referência também, solta por cima do app, e conta como parte dele)
        const bool refActive = refMenuPanel && refMenuPanel->isVisible() && refMenuPanel->isActiveWindow();
        const bool active = id == QLatin1String("criador") ? criadorWindow->isActiveWindow() : (isActiveWindow() || refActive);
        if (active) cand = id;
    }
    if (!owed) { m_toolTipPoll->stop(); return; }
    const bool busy = QApplication::activeModalWidget() || QApplication::activePopupWidget() || m_tour;
    if (cand.isEmpty() || busy || !toolTipsDue(cand)) { m_toolTipCandidate.clear(); return; }
    // Espera a ferramenta firmar aberta (a animação de abrir) antes de apontar.
    if (cand != m_toolTipCandidate) { m_toolTipCandidate = cand; return; }
    m_toolTipCandidate.clear();
    startToolTipsFor(cand);
}

void MainWindow::startToolTipsFor(const QString& id)
{
    if (m_toolTip || !toolTipToolOpen(id)) return;
    const bool script = projectModel && projectModel->isScreenplay();
    using Step = OnboardingTour::Step;
    QList<Step> steps;
    QWidget* host = this;
    QString name, skipTip;
    // passo simples: título, texto e o alvo; some quando o alvo não existe neste estilo
    auto add = [&steps](const QString& title, const QString& text, std::function<QRect()> target, bool skipWhenNoTarget = true) {
        Step st;
        st.title = title;
        st.text = [text]() { return text; };
        st.target = target;
        if (skipWhenNoTarget) st.skip = [target]() { return target().isEmpty(); };
        steps << st;
        return int(steps.size()) - 1;
    };

    if (id == QLatin1String("manuscritos")) {
        name = tr("Manuscritos");
        skipTip = tr("Fecha as dicas dos Manuscritos.");
        ManuscriptPanel* p = manuscriptPanel;
        // Os do capítulo esperam o livro existir. Não dependem de achar o botão na
        // hora: logo depois de criar o livro a gaveta se redesenha, e o anel acha ele
        // no instante seguinte.
        auto noBook = [this]() { return !projectModel || projectModel->manuscripts().isEmpty(); };
        {
            auto newMs = [this, p]() { return tipUnite(this, tipButtons(p, "ManuscriptPanel", { "Novo manuscrito" })); };
            const int i = add(script ? tr("Comece pelo roteiro") : tr("Comece pelo livro"),
                              script ? tr("Cada <b>manuscrito</b> é um roteiro. Uma série pode ter um por episódio, cada um dividido em sequências.")
                                     : tr("Cada <b>manuscrito</b> é um livro. Uma série pode ter vários, cada um com os seus capítulos."),
                              newMs, false);
            // Projeto novo já nasce com o livro (10/12/2026): aí o balão só apresenta o botão.
            if (!noBook()) {
                steps[i].title = script ? tr("Seu roteiro") : tr("Seu livro");
                steps[i].text = [script]() {
                    return script ? tr("Cada <b>manuscrito</b> é um roteiro, e o seu primeiro já está criado. Este botão cria outro: uma série pode ter um por episódio.")
                                  : tr("Cada <b>manuscrito</b> é um livro, e o seu primeiro já está criado. Este botão cria outro: uma série pode ter vários, cada um com os seus capítulos.");
                };
            }
            auto base = std::make_shared<int>(0);
            if (noBook()) steps[i].todo = script ? tr("Crie o seu roteiro.") : tr("Crie o seu livro.");
            steps[i].did = [this]() { return tr("Isso. Lá está ele."); };
            steps[i].enter = [this, base]() { *base = projectModel ? int(projectModel->manuscripts().size()) : 0; };
            steps[i].poll = [this, base]() { return projectModel && int(projectModel->manuscripts().size()) > *base; };
        }
        auto chapterBtn = [this, p]() {
            return tipUnite(this, tipButtons(p, "ManuscriptPanel", { "Novo capítulo", "Nova sequência" }, true));
        };
        int i = add(script ? tr("Sequências") : tr("Capítulos"),
                    script ? tr("O <b>+</b> cria uma sequência nova no roteiro. Clique numa sequência da lista pra abrir ela no editor.")
                           : tr("O <b>+</b> cria um capítulo novo no livro. Clique num capítulo da lista pra abrir ele no editor."),
                    chapterBtn);
        steps[i].skip = noBook;
        auto lever = [this, p]() { return tipUnite(this, { tipNamed(p, "msBookLever") }); };
        i = add(script ? tr("Uma sequência ou o roteiro todo") : tr("Um capítulo ou o livro todo"),
                script ? tr("<b>Sequência</b> abre uma de cada vez. <b>Roteiro inteiro</b> abre todas em ordem no editor, pra ler e revisar corrido.")
                       : tr("<b>Capítulo</b> abre um de cada vez. <b>Livro inteiro</b> abre todos em sequência no editor, pra ler e revisar corrido."),
                lever);
        steps[i].skip = noBook;
        auto reader = [this, p]() { return tipUnite(this, tipButtons(p, "ManuscriptPanel", { "Visualizar como e-reader", "Estatísticas" })); };
        i = add(tr("E-reader e números"),
                script ? tr("<b>Visualizar como e-reader</b> mostra o roteiro como num leitor digital. <b>Estatísticas</b> traz os números do roteiro.")
                       : tr("<b>Visualizar como e-reader</b> mostra o livro como num leitor digital. <b>Estatísticas</b> traz os números do livro."),
                reader);
        steps[i].skip = noBook;
        add(tr("O jeito da gaveta"), tr("Aqui você troca o estilo da gaveta e acha as ferramentas dela. A borda da direita estica a largura."),
            [this, p]() { return tipUnite(this, tipButtons(p, "ManuscriptPanel", { "Estilo e ferramentas" })); }, false);
    } else if (id == QLatin1String("personagens")) {
        name = tr("Personagens");
        skipTip = tr("Fecha as dicas da gaveta.");
        DrawerListPanel* p = drawerListPanel;
        add(tr("Seu elenco"), tr("Cada personagem ganha uma <b>ficha</b> própria, com retrato e papel na história."),
            [this, p]() { return tipUnite(this, tipButtons(p, "DrawerListPanel", { "Criar novo personagem" })); }, false);
        add(tr("Pastas"),
            script ? tr("Organize em pastas do jeito que fizer sentido: por família, por núcleo, por episódio.")
                   : tr("Organize em pastas do jeito que fizer sentido: por família, por núcleo, por livro."),
            [this, p]() { return tipUnite(this, tipButtons(p, "DrawerListPanel", { "+ Pasta" })); });
        add(tr("Buscar e arrumar"), tr("A lupa busca dentro da gaveta. O <b>⋯</b> troca o estilo, a exibição e a ordem."),
            [this, p]() {
                return tipUnite(this, tipButtons(p, "DrawerListPanel", { "Buscar nesta gaveta", "Estilo, exibição, ordem e ferramentas" }));
            });
    } else if (id == QLatin1String("referencia")) {
        name = tr("Referência");
        skipTip = tr("Fecha as dicas da Referência.");
        RefMenuPanel* p = refMenuPanel;
        host = p;   // janela solta por cima do app: os balões moram nela (senão ficariam atrás)
        add(tr("Ache qualquer coisa"), tr("<b>Buscar em tudo</b> procura em todas as gavetas e no seu mundo de uma vez."),
            [p]() {
                QLineEdit* top = nullptr;
                for (QLineEdit* e : p->findChildren<QLineEdit*>())
                    if (e->isVisible() && (!top || e->mapTo(p, QPoint()).y() < top->mapTo(p, QPoint()).y())) top = e;
                return tipUnite(p, { top });
            });
        add(tr("Atalhos"), tr("<b>Fixados</b> e <b>Recentes</b> no alto. Depois, uma gaveta por ícone, e o seu mundo no fim."),
            [p]() { return tipUnite(p, { tipNamed(p, "refRail") }); });
        add(tr("A leitura ao lado"),
            script ? tr("Clique num item e ele abre aqui, ao lado da folha, sem tirar você da sequência. O lápis edita e o <b>Aa</b> muda o tamanho do texto.")
                   : tr("Clique num item e ele abre aqui, ao lado da folha, sem tirar você do capítulo. O lápis edita e o <b>Aa</b> muda o tamanho do texto."),
            [p]() { return tipUnite(p, { tipNamed(p, "refPreviewPane") }); });
        add(tr("Onde cada um aparece"),
            script ? tr("O <b>Mapa de Uso</b> mostra em que sequências cada personagem e lugar aparece.")
                   : tr("O <b>Mapa de Uso</b> mostra em que capítulos cada personagem e lugar aparece."),
            [p]() { return tipUnite(p, tipButtons(p, "RefMenuPanel", { "Mapa de Uso: onde cada personagem e lugar aparece no livro" })); });
        add(tr("Ela flutua"), tr("A Referência é uma janela solta: arraste pelo <b>:::</b> pra levar ela aonde quiser. Dois cliques ali voltam ela pro lugar."),
            [p]() { return tipUnite(p, { tipNamed(p, "refDragHandle") }); });
    } else if (id == QLatin1String("criador")) {
        name = tr("Criador de Mundos");
        skipTip = tr("Fecha as dicas do Criador.");
        CriadorWindow* c = criadorWindow;
        host = c;
        add(tr("Tudo do seu mundo"), tr("Lugares, facções, espécies, religiões, itens, idiomas, sistemas e eventos. Os personagens também aparecem aqui, vindos das gavetas."),
            [c]() { return tipUnite(c, c->tipParts(QStringLiteral("rail"))); });
        add(tr("Cada coisa, várias faces"), tr("<b>Ficha</b>, <b>Família</b>, <b>Facções</b>, <b>Perfil do mundo</b>, <b>Calendário</b> e <b>Coerência</b>, que confere se as coisas batem."),
            [c]() { return tipUnite(c, c->tipParts(QStringLiteral("tabs"))); });
        add(tr("O tempo do mundo"), tr("Arraste a régua pra mudar o ano: a lista e as fichas mostram o mundo como ele estava naquele ano."),
            [c]() { return tipUnite(c, c->tipParts(QStringLiteral("ruler"))); });
        add(tr("O que o leitor sabe"), tr("<b>Segredos à vista</b> vira <b>Como o leitor vê</b>: o mundo sem os segredos, do jeito que sai na bíblia exportada."),
            [c]() { return tipUnite(c, c->tipParts(QStringLiteral("reader"))); });
        const int i = add(tr("O mapa mora aqui"), QString(), [c]() { return tipUnite(c, c->tipParts(QStringLiteral("map"))); });
        steps[i].text = [this, c]() {
            const QList<QWidget*> m = c->tipParts(QStringLiteral("map"));
            auto* b = m.isEmpty() ? nullptr : qobject_cast<QAbstractButton*>(m.first());
            if (b && b->text() != QCoreApplication::translate("CriadorWindow", "Criar mapa"))
                return QCoreApplication::translate("MainWindow", "O mapa do mundo mora no Criador. Este botão troca de mapa ou cria outro.");
            return QCoreApplication::translate("MainWindow", "O mapa do mundo nasce no Criador. <b>Criar mapa</b> começa o seu.");
        };
    } else if (id == QLatin1String("pensario")) {
        name = tr("Pensário");
        skipTip = tr("Fecha as dicas do Pensário.");
        PensarioPanel* p = pensarioPanel;
        add(tr("Cinco cadernos"), tr("<b>Comentários</b>, <b>Notas</b>, <b>Memórias</b>, <b>Diálogos</b> e <b>Glossário</b>. Cada ícone abre um."),
            [this, p]() { return tipUnite(this, p->tipParts(QStringLiteral("books"))); });
        const int i = add(tr("Comentários"),
                          tr("Selecione um trecho no texto e use o marcador com comentário: ele aparece aqui. <b>Capítulo ▾</b>, lá em cima, ordena por capítulo ou por criação."),
                          [this, p]() { return tipTop(tipUnite(this, p->tipParts(QStringLiteral("list"))), 80); });
        steps[i].enter = [p]() { p->tipShowComments(); };
        add(tr("Sem ideia de nome?"), tr("O <b>Gerador de nomes</b> sugere nomes quando você precisa de um."),
            [this, p]() { return tipUnite(this, p->tipParts(QStringLiteral("names"))); });
        add(tr("Estilo e ferramentas"), tr("Aqui você troca o estilo do Pensário e acha as ferramentas dele."),
            [this, p]() { return tipUnite(this, p->tipParts(QStringLiteral("style"))); });
    } else if (id == QLatin1String("ganchos")) {
        name = tr("Ganchos");
        skipTip = tr("Fecha as dicas dos Ganchos.");
        GanchosPanel* p = ganchosPanel;
        auto list = [this, p]() { return tipTop(tipUnite(this, p->tipParts(QStringLiteral("list"))), 105); };
        add(tr("Pontas soltas"), tr("Um <b>gancho</b> é um trecho que promete algo ao leitor. Selecione o trecho e use <b>Marcar como gancho</b>. Quando escrever o trecho que paga, use <b>Cumprimento de gancho</b>."),
            list, false);
        add(tr("Com prazo, se quiser"), tr("Ao marcar, dá pra escolher <b>Fechar em até N capítulos</b>. Chegou no prazo com ele aberto, o Qenna avisa."),
            list, false);
        add(tr("Ele flutua"), tr("Arraste pelo título pra mover. Dois cliques voltam ele pro lugar."),
            [this, p]() { return tipUnite(this, p->tipParts(QStringLiteral("header"))); }, false);
    } else if (id == QLatin1String("trechos")) {
        name = tr("Trechos");
        skipTip = tr("Fecha as dicas dos Trechos.");
        TrechosPanel* p = trechosPanel;
        auto list = [this, p]() { return tipTop(tipUnite(this, p->tipParts(QStringLiteral("list"))), 120); };
        add(tr("O que você ainda não decidiu"),
            tr("Selecione um trecho no texto. No fim do menu da seleção ficam <b>Não sei se fica</b>, <b>Reescrever</b> e <b>Revisar depois</b>. Tudo o que você marcar aparece aqui."),
            list, false);
        add(tr("Uma aba pra cada tipo"), tr("<b>Tudo</b>, <b>Incerto</b>, <b>Reescrita</b> e <b>Revisar</b>, cada uma com a conta."),
            [this, p]() { return tipUnite(this, p->tipParts(QStringLiteral("tabs"))); }, false);
        add(tr("Clique pra decidir"),
            tr("Uma linha aqui leva até o trecho. No texto, clique no trecho pra abrir o balão: ler a cena sem ele, trocar de versão, ficar ou tirar."),
            list, false);
    } else if (id == QLatin1String("contador")) {
        name = tr("Contador");
        skipTip = tr("Fecha as dicas do Contador.");
        WordCountPanel* p = wordCountPanel;
        auto part = [this, p](const char* k) { return [this, p, k]() { return tipUnite(this, p->tipParts(QString::fromLatin1(k))); }; };
        auto page = [p](int n) { return [p, n]() { p->tipShowPage(n); }; };
        int i = add(tr("Seus números"),
                    script ? tr("O <b>Contador</b> mostra os números de hoje. Num roteiro ele já começa em <b>páginas</b>, com os minutos de tela ao lado (1 página, mais ou menos 1 minuto). O botão direito troca o que aparece, o estilo e o tamanho.")
                           : tr("O <b>Contador</b> mostra os números de hoje. Clique com o botão direito nele pra escolher o que aparece (palavras, páginas, tempo), o estilo e o tamanho."),
                    part("face"), false);
        steps[i].enter = page(0);
        i = add(tr("Sua meta do dia"),
                script ? tr("Escolha quanto por dia, em <b>palavras</b> ou em <b>tempo</b>, e o que entra na conta: só o roteiro, as gavetas ou tudo.")
                       : tr("Escolha quanto por dia, em <b>palavras</b> ou em <b>tempo</b>, e o que entra na conta: <b>Capítulos</b>, <b>Gavetas</b> ou <b>Tudo</b>."),
                part("goal"), false);
        steps[i].enter = page(0);
        i = add(tr("Sequência e folgas"), tr("Cada dia de meta batida soma na <b>sequência</b>, e o <b>recorde</b> guarda a maior. A cada 7 dias de meta você ganha uma <b>folga</b>: um dia de descanso que não quebra a sequência."),
                part("streak"), false);
        steps[i].enter = page(0);
        i = add(tr("Sprint"), tr("Escolha a duração e uma meta e clique em <b>Iniciar sprint</b>: é escrever sem parar até o tempo acabar."),
                part("sprint"), false);
        steps[i].enter = page(1);
        i = add(tr("Seu mês"), tr("Cada dia que você escreveu fica marcado, e quanto mais forte, mais você escreveu. Pra folgar num dia, clique nele com o botão direito."),
                part("month"), false);
        steps[i].enter = page(2);
        i = add(tr("Histórico e espaço"), tr("<b>Estatísticas</b> mostra o seu histórico: dias de meta, recorde, dia mais produtivo. A setinha esconde o Contador, e clicar fora dele faz ele voltar a ficar pequeno."),
                [this, p]() {
                    QRect r = tipUnite(this, p->tipParts(QStringLiteral("toggle")));
                    const QList<QWidget*> f = p->tipParts(QStringLiteral("face"));
                    if (auto* face = f.isEmpty() ? nullptr : qobject_cast<CounterFaceWidget*>(f.first()); face && face->isVisible()) {
                        const QRect s = face->statsRect();
                        if (!s.isEmpty()) r = r.united(QRect(mapFromGlobal(face->mapToGlobal(s.topLeft())), s.size()));
                    }
                    return r;
                }, false);
        steps[i].enter = page(2);
    } else if (id == QLatin1String("mesa")) {
        name = tr("Mesa");
        skipTip = tr("Fecha as dicas da Mesa.");
        steps = mesaPanel->tipSteps(script);
    }
    if (steps.isEmpty() || !host) return;

    m_toolTipId = id;
    m_toolTip = new OnboardingTour(host, { name }, steps, QString());
    {
        // O tópico da Ajuda de cada ferramenta, pro lembrete do último balão.
        static const QHash<QString, QString> topics = {
            { QStringLiteral("manuscritos"), QStringLiteral("manuscritos") },
            { QStringLiteral("personagens"), QStringLiteral("gavetas") },
            { QStringLiteral("referencia"), QStringLiteral("menu-referencia") },
            { QStringLiteral("pensario"), QStringLiteral("pensario") },
            { QStringLiteral("ganchos"), QStringLiteral("ganchos") },
            { QStringLiteral("trechos"), QStringLiteral("trechos") },
            { QStringLiteral("contador"), QStringLiteral("meta-diaria-contador") },
            { QStringLiteral("criador"), QStringLiteral("construtor") },
            { QStringLiteral("mesa"), QStringLiteral("mesa") },
        };
        m_toolTip->setHelpTopic(topics.value(id));
    }
    m_toolTip->setSkipTip(skipTip);
    if (id == QLatin1String("mesa")) {
        m_toolTip->setCardWidth(380);
        m_toolTip->setEscBusy([this]() { return mesaPanel && mesaPanel->tipsEscBusy(); });
    }
    connect(m_toolTip, &OnboardingTour::finished, this, [this, id](bool) {
        markToolTipsSeen(id);
        if (m_toolTipId == id) m_toolTipId.clear();
    });
    m_toolTip->startTour();
}
