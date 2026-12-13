// Passo a passo da Mesa (12/12/2026, pedido do Pe: "já cria o tutorial da Mesa
// também, ou gavetão, como eu prefiro chamar"). Balões dentro dela na primeira
// vez que abre, e no "?" do tampo a qualquer hora. Um assunto por balão,
// explicado do zero: o que é, pra que serve, com exemplo. Quem mostra é o vigia
// das dicas (MainWindowToolTips.cpp); aqui só se sabe o que apontar.
#include "MesaPanel.h"

#include "CardItem.h"
#include "LousaActionBar.h"
#include "MesaDesk.h"
#include "MesaRecentes.h"
#include "TopToolbar.h"

#include <QToolButton>

#include <memory>

QList<OnboardingTour::Step> MesaPanel::tipSteps(bool script)
{
    using Step = OnboardingTour::Step;
    QList<Step> steps;
    m_tipsLate = false;
    auto rectOf = [this](QWidget* w) -> QRect {
        return w && w->isVisible() ? QRect(w->mapTo(m_win, QPoint(0, 0)), w->size()) : QRect();
    };
    auto action = [this, rectOf](const QStringList& ids) {
        QRect r;
        if (m_actions->isVisible())
            for (QToolButton* b : m_actions->findChildren<QToolButton*>())
                if (ids.contains(b->property("lousaId").toString())) r = r.united(rectOf(b));
        return r;
    };
    // A nota de que se fala: a escolhida, senão a de cima de todas.
    auto note = [this]() -> CardItem* {
        if (CardItem* s = selectedCard(); s && !s->isPrint()) return s;
        CardItem* last = nullptr;
        for (CardItem* c : m_scene->cardItems())
            if (!c->isPrint() && (!last || c->zValue() >= last->zValue())) last = c;
        return last;
    };
    auto noNote = [note]() { return !note(); };
    auto pickNote = [this, note]() {
        if (CardItem* c = note(); c && c != selectedCard()) { m_scene->selectOnlyCard(c); refreshActionBar(); }
    };

    {
        Step s;
        s.title = tr("Uma mesa atrás da barra");
        s.text = [this, script]() {
            return script
                ? tr("Toda escrivaninha tem um canto pros recados. Este é o seu: uma mesa que fica guardada atrás da barra de "
                     "ferramentas. Ela serve pra anotar uma coisa rápida sem sair da sequência, deixar uma foto à vista e "
                     "lembrar o que você andou fazendo. Cada projeto tem a sua, e tudo se salva sozinho.")
                : tr("Toda escrivaninha tem um canto pros recados. Este é o seu: uma mesa que fica guardada atrás da barra de "
                     "ferramentas. Ela serve pra anotar uma coisa rápida sem sair do capítulo, deixar uma foto à vista e "
                     "lembrar o que você andou fazendo. Cada projeto tem a sua, e tudo se salva sozinho.");
        };
        steps << s;
    }
    {
        auto base = std::make_shared<int>(0);
        auto count = [this]() { int n = 0; for (CardItem* c : m_scene->cardItems()) if (!c->isPrint()) ++n; return n; };
        Step s;
        s.title = tr("Os bloquinhos de papel");
        s.text = [this]() {
            return tr("Cada um é um bloco de notas adesivas de uma cor. Clique num deles e nasce uma nota na mesa, pronta pra "
                      "escrever: \"ligar pro revisor\", \"o vizinho mentiu, voltar nisso\". Você também pode clicar, segurar e "
                      "arrastar uma folha até o lugar que quiser.");
        };
        s.target = [this, rectOf]() { QRect r; for (QWidget* w : std::as_const(m_pads)) r = r.united(rectOf(w)); return r; };
        s.todo = tr("Crie uma nota.");
        s.did = [this]() { return tr("Isso. Agora é só escrever nela."); };
        s.enter = [base, count]() { *base = count(); };
        s.poll = [base, count]() { return count() > *base; };
        steps << s;
    }
    {
        Step s;
        s.title = tr("Mexer numa nota");
        s.text = [this]() {
            return tr("Um clique na nota e você escreve nela. Pra mudar de lugar, clique, segure e arraste. Pra mudar o "
                      "tamanho, puxe pelo canto de baixo. É como papel em cima da mesa: ela fica onde você deixar, e vai estar "
                      "lá amanhã. Com Shift (ou Ctrl) você marca várias e elas andam juntas. E dois cliques num vazio da mesa "
                      "escrevem direto nela, sem papel.");
        };
        s.target = [this, note]() -> QRect {
            CardItem* c = note();
            if (!c || !m_view->isVisible()) return QRect();
            const QRect r = m_view->mapFromScene(QRectF(c->pos(), QSizeF(c->cardData().width, c->cardData().height))).boundingRect();
            return QRect(m_view->viewport()->mapTo(m_win, r.topLeft()), r.size());
        };
        s.skip = noNote;
        steps << s;
    }
    {
        Step s;
        s.title = tr("Cor e estilo");
        s.text = [this]() {
            return tr("Esta barrinha aparece quando você clica numa nota. As bolinhas trocam a cor, e a <b>paleta</b> abre "
                      "todas as outras cores. O botão do lado dela muda o <b>estilo</b>: o formato do papel, a fita ou o clipe "
                      "que prende ele, a borda.");
        };
        s.enter = pickNote;
        s.target = [action]() {
            return action({ QStringLiteral("c0"), QStringLiteral("c1"), QStringLiteral("c2"), QStringLiteral("c3"),
                            QStringLiteral("c4"), QStringLiteral("custom"), QStringLiteral("style") });
        };
        s.skip = noNote;
        steps << s;
    }
    {
        Step s;
        s.title = tr("O alfinete");
        s.text = [this]() {
            return tr("Uma nota mora na mesa deste projeto. Com o alfinete, ela aparece na mesa de <b>todos</b> os seus "
                      "projetos. Serve pro que não é da história: a lista de compras, o prazo do concurso, o telefone do "
                      "revisor.");
        };
        s.enter = pickNote;
        s.target = [action]() { return action({ QStringLiteral("everywhere") }); };
        s.skip = noNote;
        steps << s;
    }
    {
        Step s;
        s.title = tr("Quando o recado cresce");
        s.text = [this]() {
            return tr("Às vezes um recado vira ideia de verdade. Estes botões levam a nota pra onde ela rende mais: o "
                      "<b>Pensário</b>, que é o caderno de ideias do projeto, ou a <b>Lousa</b>, que é o quadro onde você "
                      "organiza a história. Mudou de ideia? O aviso que aparece embaixo tem <b>Desfazer</b>.");
        };
        s.enter = pickNote;
        s.target = [action]() { return action({ QStringLiteral("pensario"), QStringLiteral("lousa") }); };
        s.skip = noNote;
        steps << s;
    }
    {
        Step s;
        s.title = tr("Jogar fora sem medo");
        s.text = [this]() {
            return tr("A lixeirinha (ou a tecla Delete) tira a nota da mesa, mas não apaga. Ela vai pra lixeira da Mesa, que "
                      "aparece no canto de cima quando tem alguma coisa dentro, e de lá volta com um clique.");
        };
        s.enter = pickNote;
        s.target = [action]() { return action({ QStringLiteral("trash") }); };
        s.skip = noNote;
        steps << s;
    }
    {
        Step s;
        s.title = tr("Fotos na mesa");
        s.text = [this]() {
            return tr("Este botão põe uma imagem na mesa, como foto revelada: o rosto que você imagina pro personagem, a rua "
                      "onde a cena acontece. Também dá pra copiar uma imagem da internet e colar aqui com Ctrl+V. Dois cliques "
                      "na foto mostram ela grande.");
        };
        s.target = [this, rectOf]() { return rectOf(m_photoBtn); };
        steps << s;
    }
    {
        Step s;
        s.title = tr("Onde foi que eu parei?");
        s.text = [this, script]() {
            QString t = script
                ? tr("<b>Recentes</b> é a lista do que você fez por último no projeto, separada por dia: sequências novas, "
                     "personagens, comentários, ideias que anotou. Clique num item e a mesa sobe e o Qenna abre ele pra você.")
                : tr("<b>Recentes</b> é a lista do que você fez por último no projeto, separada por dia: capítulos novos, "
                     "personagens, comentários, ideias que anotou. Clique num item e a mesa sobe e o Qenna abre ele pra você.");
            if (m_rec->itemCount() < 3) t += QStringLiteral(" ") + tr("No começo ela é curtinha, e vai enchendo conforme você escreve.");
            if (!m_recOpen) t += QStringLiteral(" ") + tr("Ela está recolhida: este botão abre.");
            return t;
        };
        // Daqui em diante a pessoa já viu o principal: se clicar num item (a Mesa
        // sobe), conta como visto em vez de recomeçar na próxima.
        s.enter = [this]() { m_tipsLate = true; };
        s.target = [this, rectOf]() { return m_recOpen ? rectOf(m_rec) : rectOf(m_recBtn); };
        steps << s;
    }
    {
        Step s;
        s.title = tr("Um item vira nota");
        s.text = [this]() {
            return tr("Quer separar o que vai resolver hoje? Clique num item da lista, segure e arraste pra mesa. Ele vira uma "
                      "nota com uma etiqueta embaixo que diz de onde veio, e clicar na etiqueta leva de volta até lá. Se "
                      "faltar espaço, o botão no canto da lista recolhe ela.");
        };
        s.target = [this, rectOf]() { return rectOf(m_rec); };
        s.skip = [this]() { return !m_recOpen || m_rec->itemCount() == 0; };
        steps << s;
    }
    {
        Step s;
        s.title = tr("A cara da mesa");
        s.text = [this]() {
            return tr("Não gostou da madeira? Este botão troca o tampo: couro, cortiça, papel de caderno, a cor do seu tema ou "
                      "uma cor que você escolher. O <b>?</b> do lado traz este passo a passo de volta quando precisar.");
        };
        s.target = [this, rectOf]() { return rectOf(m_surfaceBtn).united(rectOf(m_tipsBtn)); };
        steps << s;
    }
    {
        Step s;
        s.title = tr("Guardar e trazer de volta");
        s.text = [this]() {
            if (m_solo)
                return tr("Pra guardar a mesa, aperte <b>F10</b>. Pra trazer ela de volta, F10 de novo, de qualquer lugar do "
                          "texto. O puxador aqui na beirada também guarda: é só clicar.");
            return tr("Pra guardar a mesa, clique num espaço vazio desta barra, entre os botões, e puxe um pouquinho pra baixo. "
                      "Ela solta e sobe sozinha, como gaveta que fecha com um toque. Pra trazer de volta, puxe a barra de novo, "
                      "agora até passar da metade da tela. Prefere o teclado? <b>F10</b> faz as duas coisas.");
        };
        s.target = [this, rectOf]() { return m_solo ? gripRect() : barRect(); };
        s.side = Qt::BottomEdge;
        s.todo = tr("Guarde a mesa.");
        steps << s;
    }
    return steps;
}
