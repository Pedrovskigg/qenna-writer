// Passeio de boas-vindas (07/12/2026, desenho do Pe; Tutorial Lab 1).
// Projeto novo → "Quer uma ajuda pra começar?" → balões nas três barras.
// Os passos nascem do jeito que as barras ESTÃO: estilo da barra de cima
// (faixa com rolo, com abas, clássica, na lateral), lado da LeftBar, RightBar
// ligada ou não. O alvo de cada passo é calculado de novo a cada instante.
#include "MainWindow.h"

#include "HelpPanel.h"
#include "LeftBar.h"
#include "OnboardingTour.h"
#include "LousaPanel.h"
#include "carto/CartoPanel.h"
#include "CriadorWindow.h"
#include "TimelinePanel.h"
#include "OutlinePanel.h"
#include "RightBar.h"
#include "ThemeWelcome.h"
#include "TopToolbar.h"

#include <QApplication>
#include <QSettings>
#include <QTimer>
#include <QToolButton>

#include <memory>

namespace {
const QString kTourSeen = QStringLiteral("onboarding/tourSeen");
const QString kTourNoAsk = QStringLiteral("onboarding/tourNoAsk");
// Dicas das ferramentas (07/12/2026): só pra quem aceitou a ajuda na janelinha
// (ou pediu de novo na Ajuda). Cada ferramenta tem a sua marca de vista.
const QString kToolTips = QStringLiteral("onboarding/toolTips");
QString toolTipSeenKey(const QString& id) { return QStringLiteral("onboarding/tip/") + id; }

// "A", "A e B", "A, B e C" — cada nome em negrito.
QString boldList(const QStringList& names)
{
    QStringList b;
    for (const QString& n : names) b << QStringLiteral("<b>%1</b>").arg(n.toHtmlEscaped());
    if (b.size() <= 1) return b.value(0);
    const QString last = b.takeLast();
    return QObject::tr("%1 e %2").arg(b.join(QStringLiteral(", ")), last);
}
}

void MainWindow::maybeShowMapMoved()
{
    if (QSettings().value(QStringLiteral("onboarding/mapMoved"), false).toBool() || m_mapMoved) return;
    // Um respiro pro projeto terminar de abrir (e pros avisos de abertura passarem).
    QTimer::singleShot(1500, this, &MainWindow::startMapMoved);
}

void MainWindow::startMapMoved()
{
    if (m_mapMoved || !isVisible() || !rightBar) return;
    if (QSettings().value(QStringLiteral("onboarding/mapMoved"), false).toBool()) return;
    // Outra coisa na frente (o passeio, a escolha de tema, um aviso): tenta de novo daqui a pouco.
    if ((m_tour && m_tour->inTour()) || m_toolTip || QApplication::activeModalWidget()
        || QApplication::activePopupWidget() || findChild<ThemeWelcome*>()) {
        QTimer::singleShot(2500, this, &MainWindow::startMapMoved);
        return;
    }
    RightBar* rb = rightBar;
    QList<OnboardingTour::Step> steps;
    {
        OnboardingTour::Step s;
        s.title = tr("O mapa se mudou de casa!");
        s.text = []() {
            return tr("Ei! O <b>Mapa</b> saiu da barra da esquerda: agora ele mora direto dentro do <b>Criador de Mundos</b>!");
        };
        steps << s;
    }
    {
        OnboardingTour::Step s;
        s.title = tr("O endereço novo");
        s.text = []() {
            return tr("É aqui. No Criador de Mundos, o mapa fica num minimapa embaixo da lista, que acompanha a ficha "
                      "aberta. <b>Expandir</b> abre a Mesa do cartógrafo, e <b>Edição</b> abre o Mapa com todas as "
                      "ferramentas de antes. Num mundo sem mapa, o botão <b>Criar mapa</b>, ao lado das abas, cria um.");
        };
        s.target = [this, rb]() -> QRect {
            QToolButton* b = rb ? rb->toolButton(RightBar::Construtor) : nullptr;
            if (!b || !b->isVisible() || b->width() < 2) return QRect();
            return QRect(b->mapTo(this, QPoint(0, 0)), b->size()).adjusted(-3, -3, 3, 3);
        };
        s.todo = tr("Clique no Criador de Mundos.");
        s.did = [this]() { return tr("Isso. O mapa mora aí agora."); };
        s.poll = [this]() { return criadorWindow && criadorWindow->isVisible(); };
        steps << s;
    }
    m_mapMoved = new OnboardingTour(this, { tr("Novidade") }, steps, QString());
    m_mapMoved->setSkipTip(tr("Fecha o aviso."));
    m_mapMoved->setHelpTopic(QStringLiteral("criador-mapa"));
    connect(m_mapMoved, &OnboardingTour::finished, this, [](bool) {
        QSettings().setValue(QStringLiteral("onboarding/mapMoved"), true);
    });
    m_mapMoved->startTour();
}

void MainWindow::maybeOfferTour()
{
    QSettings s;
    if (s.value(kTourSeen, false).toBool() || s.value(kTourNoAsk, false).toBool()) return;
    if (m_tour) return;
    // No primeiro projeto a escolha do tema vem antes (ela nasce 250 ms depois
    // do projeto abrir); a janelinha espera ela sair da frente.
    QTimer::singleShot(900, this, [this]() {
        if (m_tour || !isVisible()) return;
        if (auto* tw = findChild<ThemeWelcome*>()) {
            connect(tw, &QObject::destroyed, this, [this]() {
                QTimer::singleShot(600, this, [this]() { startTour(true); });
            });
            return;
        }
        startTour(true);
    });
}

void MainWindow::startTour(bool invite)
{
    if (m_tour) {
        if (!invite && !m_tour->inTour()) m_tour->startTour();
        return;
    }
    if (!toolbar || !leftBar) return;

    // Retângulo de um widget, ou um global, em coordenadas da janela.
    auto local = [this](const QRect& g) -> QRect {
        return g.isNull() ? QRect() : QRect(mapFromGlobal(g.topLeft()), g.size());
    };
    auto rectOf = [this](QWidget* w) -> QRect {
        if (!w || !w->isVisible() || w->width() < 2 || w->height() < 2) return QRect();
        return QRect(w->mapTo(this, QPoint(0, 0)), w->size());
    };

    const bool ribbon = toolbar->ribbonActive() && toolbar->isVisible();
    const bool vertical = toolbar->isVertical();
    const bool leftOnLeft = leftBar->barSide() == Qt::LeftEdge;
    const bool rightBarOn = rightBar && rightBar->isVisible();

    QStringList sections;
    sections << (vertical ? tr("Barra de ferramentas") : tr("Barra de cima"));
    sections << (leftOnLeft ? tr("Barra da esquerda") : tr("Barra da direita"));
    sections << (rightBarOn ? (leftOnLeft ? tr("Barra da direita") : tr("Barra da esquerda")) : tr("Ferramentas do projeto"));

    QList<OnboardingTour::Step> steps;
    TopToolbar* tb = toolbar;

    // ---------------- Barra de cima ----------------
    if (ribbon) {
        OnboardingTour::Step q;
        q.section = 0;
        q.title = tr("O Q é o Arquivo");
        q.text = [this]() {
            return tr("Novo projeto, Abrir, Salvar, Exportar e Ler como e-book. A <b>Ajuda</b>, os <b>Temas</b> e as "
                      "<b>Configurações</b> também moram aqui.");
        };
        q.target = [tb, local]() { return local(tb->tourFileRect()); };
        q.todo = tr("Clique no Q pra espiar.");
        q.did = [this]() { return tr("Isso. Clique fora pra fechar."); };
        q.poll = [tb]() { return tb->backstageOpen(); };
        steps << q;

        const bool reel = tb->tourReelMode();
        auto tab0 = std::make_shared<int>(tb->ribbonTabIndex());
        OnboardingTour::Step sw;
        sw.section = 0;
        sw.title = reel ? tr("As abas numa roda") : tr("As abas da barra");
        sw.text = [this, tb, reel]() {
            QStringList names;
            for (int i : tb->ribbonTabsShown()) names << tb->ribbonTabName(i);
            return reel ? tr("A barra tem as abas %1. Gire a rodinha do mouse em cima do nome, ou arraste pra cima e "
                             "pra baixo, pra trocar.").arg(boldList(names))
                        : tr("A barra tem as abas %1. Clique no nome de uma aba pra trocar.").arg(boldList(names));
        };
        sw.target = [tb, local]() { return local(tb->tourSwitcherRect()); };
        sw.todo = reel ? tr("Gire uma vez.") : tr("Troque de aba uma vez.");
        sw.did = [this, tb]() { return tr("Isso. Agora você está na aba %1.").arg(tb->ribbonTabName(tb->ribbonTabIndex())); };
        sw.enter = [tb, tab0]() { *tab0 = tb->ribbonTabIndex(); };
        sw.poll = [tb, tab0]() { return tb->ribbonTabIndex() != *tab0; };
        steps << sw;

        OnboardingTour::Step pg;
        pg.section = 0;
        pg.title = tr("O que tem em cada aba");
        pg.text = [this, tb]() {
            const int tab = tb->ribbonTabIndex();
            const QString name = tb->ribbonTabName(tab).toHtmlEscaped();
            QString t;
            switch (tab) {
            case 0: t = tr("Na aba <b>%1</b>: fonte e tamanho, negrito e itálico, alinhamento e espaçamento, letra "
                           "capitular, página e margens, imagem e a busca.").arg(name); break;
            case 1: t = tr("Na aba <b>%1</b>: <b>Repetições</b> grifa as palavras repetidas no texto, e <b>Ler em voz "
                           "alta</b> lê o texto pra você.").arg(name); break;
            case 2: t = tr("Na aba <b>%1</b>: o Criador de Mundos, o Pensário, os Ganchos e a Referência.").arg(name); break;
            default: t = tr("Na aba <b>%1</b>: <b>Editor focado</b> e <b>Modo foco</b> tiram o que distrai. Depois, "
                            "Som imersivo, Temas e Tela cheia.").arg(name); break;
            }
            if (tb->tourPageRect().isNull()) t = tr("Clique numa aba e a faixa desce com os botões dela.") + QStringLiteral(" ") + t;
            return t + QStringLiteral(" ") + tr("Passe o mouse num botão pra ver o nome.");
        };
        pg.target = [tb, local]() {
            const QRect r = tb->tourPageRect();
            return local(r.isNull() ? tb->tourSwitcherRect() : r);
        };
        steps << pg;

        OnboardingTour::Step cn;
        cn.section = 0;
        cn.title = tr("Salvar e o jeito da barra");
        cn.text = [this]() {
            return tr("O disquete salva (Ctrl+S). Ao lado, você escolhe como a barra aparece. Nas Configurações ela "
                      "pode até ir pra lateral.");
        };
        cn.target = [tb, local]() { return local(tb->tourCornerRect()); };
        steps << cn;
    } else {
        OnboardingTour::Step all;
        all.section = 0;
        all.title = vertical ? tr("A barra de ferramentas") : tr("A barra de cima");
        all.text = [this]() {
            return tr("Projeto, formatação do texto, página, imagem, busca e o ambiente de escrita ficam aqui. Passe o "
                      "mouse num botão pra ver o nome. Segure um ícone pra reorganizar a barra.");
        };
        all.target = [tb, rectOf]() { return rectOf(tb); };
        steps << all;

        QToolButton* helpBtn = tb->buttonById(QStringLiteral("help"));
        if (helpBtn && !helpBtn->isHidden()) {
            OnboardingTour::Step help;
            help.section = 0;
            help.title = tr("A Ajuda");
            help.text = [this]() { return tr("Cada função do Qenna explicada, com imagens. Este passeio também fica guardado lá."); };
            help.target = [tb, local, helpBtn]() { return local(tb->tourAnchorRect(helpBtn)); };
            steps << help;
        }
    }

    // A Mesa é escondida de propósito: se o passeio não contar, ninguém acha (12/12/2026).
    {
        OnboardingTour::Step desk;
        desk.section = 0;
        desk.title = tr("Tem uma mesa aqui atrás");
        desk.text = [this, vertical]() {
            if (vertical)
                return tr("Aperte <b>F10</b> e desce uma mesa do alto da janela, com notas adesivas, fotos e a lista do que você "
                          "fez por último. F10 de novo guarda ela. Experimente quando este passeio acabar.");
            return tr("Esta barra também é um puxador. Clique num espaço vazio dela, entre os botões, segure e arraste pra "
                      "baixo: vem junto uma <b>Mesa</b> com notas adesivas, fotos e a lista do que você fez por último. A tecla "
                      "<b>F10</b> faz o mesmo. Experimente quando este passeio acabar.");
        };
        desk.target = [tb, rectOf]() { return rectOf(tb); };
        steps << desk;
    }

    // ---------------- LeftBar ----------------
    LeftBar* lb = leftBar;
    auto unite = [rectOf](const QList<QToolButton*>& list) {
        QRect r;
        for (QToolButton* b : list) r = r.united(rectOf(b));
        return r;
    };
    auto orBar = [lb, rectOf](const QRect& r) { return r.isNull() ? rectOf(lb) : r; };

    OnboardingTour::Step plan;
    plan.section = 1;
    plan.title = tr("Pra planejar");
    plan.text = [this, lb]() {
        // O Mapa pode sair da barra (já mora no Criador de Mundos; o Pe, 07/12):
        // só é citado se o botão estiver lá.
        QToolButton* map = lb->fixedButton(LeftBar::WorldMap);
        QString t = (map && map->isVisible())
            ? tr("<b>Informações do projeto</b>, <b>Lousa</b> de planejamento, <b>Linha do tempo</b> e <b>Mapa</b> do mundo.")
            : tr("<b>Informações do projeto</b>, <b>Lousa</b> de planejamento e <b>Linha do tempo</b>.");
        if (LeftBar::labelsEnabled() && lb->barStyle() != LeftBar::BarStyle::Named)
            t += QStringLiteral(" ") + tr("Passe o mouse na barra e os nomes aparecem.");
        return t;
    };
    plan.target = [lb, unite, orBar]() {
        return orBar(unite({ lb->fixedButton(LeftBar::Info), lb->fixedButton(LeftBar::Whiteboard),
                             lb->fixedButton(LeftBar::Timeline), lb->fixedButton(LeftBar::WorldMap) }));
    };
    steps << plan;

    OnboardingTour::Step ms;
    ms.section = 1;
    // Roteiro (07/12): o passeio fala a língua do projeto. Quem escolheu
    // roteiro não pode ler "livro" e achar que errou na criação.
    const bool script = projectModel && projectModel->isScreenplay();
    ms.title = script ? tr("Seu roteiro mora aqui") : tr("Seu livro mora aqui");
    ms.text = [this, script]() {
        // Projeto novo já nasce com o primeiro capítulo aberto (10/12/2026).
        const bool hasChapter = projectModel && !projectModel->activeManuscriptId().isEmpty()
            && !projectModel->orderedChaptersForManuscript(projectModel->activeManuscriptId()).isEmpty();
        if (hasChapter && script)
            return tr("<b>Manuscritos</b> guarda o roteiro, dividido em sequências e cenas. A primeira sequência já "
                      "está aberta na folha; as próximas você cria ali. Logo abaixo ficam o <b>Outline</b> e os <b>Grupos</b>.");
        if (hasChapter)
            return tr("<b>Manuscritos</b> guarda os capítulos e as cenas. O primeiro capítulo já está aberto na folha; "
                      "os próximos você cria ali. Logo abaixo ficam o <b>Outline</b> e os <b>Grupos</b>.");
        if (script)
            return tr("<b>Manuscritos</b> guarda o roteiro, dividido em sequências e cenas. É ali que você cria a primeira "
                      "sequência. Logo abaixo ficam o <b>Outline</b> e os <b>Grupos</b>.");
        return tr("<b>Manuscritos</b> guarda os capítulos e as cenas. É ali que você cria o primeiro capítulo. Logo "
                  "abaixo ficam o <b>Outline</b> e os <b>Grupos</b>.");
    };
    ms.target = [lb, unite, orBar]() {
        return orBar(unite({ lb->fixedButton(LeftBar::Manuscripts), lb->fixedButton(LeftBar::Outline),
                             lb->fixedButton(LeftBar::Groups) }));
    };
    ms.todo = tr("Clique em Manuscritos.");
    ms.did = [this, script]() { return script ? tr("Isso. É ali que fica o roteiro.") : tr("Isso. É ali que ficam os capítulos."); };
    ms.key = QStringLiteral("ms");
    steps << ms;

    OnboardingTour::Step dr;
    dr.section = 1;
    dr.title = tr("Gavetas");
    dr.text = [this, script]() {
        if (script)
            return tr("Personagens, cenários, objetos e notas: tudo que não é roteiro vai numa gaveta. O <b>+</b> cria uma nova.");
        return tr("Personagens, cenários, objetos e notas: tudo que não é capítulo vai numa gaveta. O <b>+</b> cria uma nova.");
    };
    dr.target = [lb, unite, orBar]() {
        QList<QToolButton*> list = lb->drawerButtons();
        list << lb->newDrawerButton();
        return orBar(unite(list));
    };
    dr.todo = tr("Abra uma gaveta.");
    dr.did = [this]() { return tr("Isso. Cada gaveta guarda fichas e documentos."); };
    dr.key = QStringLiteral("dr");
    steps << dr;

    // ---------------- RightBar (ou os mesmos botões na barra de cima) ----------------
    RightBar* rb = rightBar;
    OnboardingTour::Step world;
    world.section = 2;
    world.title = tr("O mundo da história");
    world.text = [this, script]() {
        if (script)
            return tr("O <b>Criador de Mundos</b> junta mapas, galáxias, sistemas e as fichas de lugares e objetos. A "
                      "<b>Referência</b> (F6) abre um documento, uma ficha ou uma busca ao lado da folha, sem você sair do roteiro.");
        return tr("O <b>Criador de Mundos</b> junta mapas, galáxias, sistemas e as fichas de lugares e objetos. A "
                  "<b>Referência</b> (F6) abre um documento, uma ficha ou uma busca ao lado da folha, sem você sair do capítulo.");
    };
    OnboardingTour::Step notes;
    notes.section = 2;
    notes.title = tr("Anotar e acompanhar");
    notes.text = [this]() {
        return tr("<b>Pensário</b> (F4): notas, memórias, diálogos e glossário. <b>Ganchos</b>: os trechos que prometem "
                  "algo ao leitor e onde a promessa se cumpre. Depois, <b>Lembretes</b> (F7) e <b>Estatísticas</b>.");
    };
    if (rightBarOn) {
        world.target = [rb, unite]() {
            return unite({ rb->toolButton(RightBar::Construtor), rb->toolButton(RightBar::Reference) });
        };
        notes.target = [rb, unite]() {
            return unite({ rb->toolButton(RightBar::Pensario), rb->toolButton(RightBar::Ganchos),
                           rb->toolButton(RightBar::Reminders), rb->toolButton(RightBar::Statistics) });
        };
    } else {
        // Sem a RightBar os botões moram na barra de cima: o anchorRect revela
        // cada um (troca a aba, rola o carrossel) antes de dizer onde está.
        auto anchors = [tb, local](const QList<QToolButton*>& list) {
            QRect r;
            for (QToolButton* b : list)
                if (b && !b->isHidden()) r = r.united(local(tb->tourAnchorRect(b)));
            return r;
        };
        world.target = [tb, anchors]() {
            return anchors({ tb->buttonById(QStringLiteral("construtor")), tb->buttonById(QStringLiteral("refMenu")) });
        };
        notes.target = [tb, anchors]() {
            return anchors({ tb->buttonById(QStringLiteral("pensario")), tb->buttonById(QStringLiteral("ganchos")) });
        };
    }
    steps << world << notes;

    const QString endText = ribbon
        ? tr("Cada ferramenta tem as dicas dela, que aparecem na primeira vez que você abrir. Se quiser rever este passeio, ele fica na <b>Ajuda</b>, dentro do Q.")
        : tr("Cada ferramenta tem as dicas dela, que aparecem na primeira vez que você abrir. Se quiser rever este passeio, ele fica na <b>Ajuda</b>.");
    const QString laterToast = ribbon ? tr("Tudo bem. O passeio fica na Ajuda, dentro do Q.")
                                      : tr("Tudo bem. O passeio fica na Ajuda.");

    m_tour = new OnboardingTour(this, sections, steps, endText);
    m_tour->setHelpTopic(QStringLiteral("comece-aqui"));
    m_tour->addPanelHost(editorContainer);   // os painéis (Manuscritos, gavetas) moram aqui
    connect(m_tour, &OnboardingTour::inviteAnswered, this, [this, laterToast](bool accepted, bool noAsk) {
        QSettings s;
        if (noAsk) s.setValue(kTourNoAsk, true);
        if (accepted) {
            s.setValue(kTourSeen, true);
            s.setValue(kToolTips, true);
            armToolTips();
        }
        else showEditorToast(laterToast, 2600);
    });
    connect(m_tour, &OnboardingTour::finished, this, [this, laterToast](bool completed) {
        QSettings().setValue(kTourSeen, true);
        if (!completed) showEditorToast(laterToast, 2600);
    });
    // Fazer o que o balão pede marca o passo como feito.
    OnboardingTour* tour = m_tour;
    connect(leftBar, &LeftBar::fixedActionTriggered, tour, [tour](LeftBar::FixedAction a) {
        if (a == LeftBar::Manuscripts) tour->markDone(QStringLiteral("ms"));
    });
    connect(leftBar, &LeftBar::drawerSelected, tour, [tour](const QString&) { tour->markDone(QStringLiteral("dr")); });
    connect(leftBar, &LeftBar::drawerItemActivated, tour, [tour](const QString&, const QString&) {
        tour->markDone(QStringLiteral("dr"));
    });

    if (invite) m_tour->openInvite();
    else m_tour->startTour();
}

bool MainWindow::toolTipsDue(const QString& id) const
{
    if (m_forceTips) return true;
    QSettings s;
    if (!s.value(kToolTips, false).toBool() || s.value(toolTipSeenKey(id), false).toBool()) return false;
    // O passeio das barras rodando: as dicas esperam a próxima vez que a ferramenta abrir.
    return !(m_tour && m_tour->inTour());
}

void MainWindow::markToolTipsSeen(const QString& id)
{
    QSettings().setValue(toolTipSeenKey(id), true);
}

void MainWindow::showPanelTips(const QString& id)
{
    if (m_tour && m_tour->inTour()) return;   // o passeio das barras na frente: um de cada vez
    m_forceTips = true;
    if (id == QLatin1String("lousa")) {
        if (lousaPanel && !lousaPanel->tipsRunning()) lousaPanel->startTips();
    } else if (id == QLatin1String("outline")) {
        if (outlinePanel && !outlinePanel->tipsRunning()) outlinePanel->startTips();
    } else if (id == QLatin1String("timeline")) {
        if (timelinePanel && !timelinePanel->tipsRunning()) timelinePanel->startTips();
    } else if (id == QLatin1String("mapa")) {
        if (cartoPanel && !cartoPanel->tipsRunning()) cartoPanel->startTips();
    } else {
        // As ferramentas das barras e o Criador: troca o passo a passo que estiver aberto pelo pedido.
        if (m_toolTip) {
            if (m_toolTipId == id) { m_forceTips = false; return; }
            delete m_toolTip.data();
        }
        startToolTipsFor(id);
    }
    m_forceTips = false;
}

void MainWindow::replayToolTips()
{
    QSettings s;
    s.setValue(kToolTips, true);
    s.remove(QStringLiteral("onboarding/tip"));
    armToolTips();
    // Se a Lousa, o Mapa, a Timeline ou o Outline já estão abertos, as dicas
    // começam ali mesmo (no que estiver por cima); os outros ficam pra quando abrir.
    auto open = [](QWidget* w) { return w && w->isVisible() && !w->isMinimized(); };
    QWidget* pick = nullptr;
    for (QWidget* w : { static_cast<QWidget*>(cartoPanel), static_cast<QWidget*>(lousaPanel),
                        static_cast<QWidget*>(timelinePanel), static_cast<QWidget*>(outlinePanel) })
        if (open(w) && (!pick || w->isActiveWindow())) pick = w;
    if (pick) {
        pick->raise();
        pick->activateWindow();
        if (pick == cartoPanel && !cartoPanel->tipsRunning()) cartoPanel->startTips();
        else if (pick == lousaPanel && !lousaPanel->tipsRunning()) lousaPanel->startTips();
        else if (pick == timelinePanel && !timelinePanel->tipsRunning()) timelinePanel->startTips();
        else if (pick == outlinePanel && !outlinePanel->tipsRunning()) outlinePanel->startTips();
        return;
    }
    showEditorToast(tr("Pronto. As dicas de cada ferramenta aparecem de novo na próxima vez que você abrir ela."), 3200);
}
