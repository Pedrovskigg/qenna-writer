// Dicas do Outline (08/12/2026, Tutorial Lab 6, aprovado pelo Pe: "Pode
// colocar"). Mesmo motor do passeio das barras, da Lousa, do Mapa e da
// Timeline (OnboardingTour), hospedado na janela do Outline:
//  - Sem capítulos: um balão só ("Seu livro, de cima"), chave "outlineEmpty".
//  - Com capítulos: sete balões (a régua, o cartão do mouse, o cabeçalho, as
//    cenas, arrastar, botão direito, qual livro), chave "outline".
// Os balões falam a língua do projeto (sequência no roteiro) e se ajeitam:
// capítulo sem cenas, livro de um capítulo só.
#include "OutlinePanel.h"

#include "OnboardingTour.h"

#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>

namespace {
// Folga em volta do alvo; vazio continua vazio (senão vira um anel no canto).
QRect grow(const QRect& r, int dx, int dy)
{
    return r.isNull() ? r : r.adjusted(-dx, -dy, dx, dy);
}
} // namespace

QRect OutlinePanel::tipRect(const QList<QWidget*>& ws) const
{
    QRect r;
    for (QWidget* w : ws) {
        if (!w || !w->isVisible()) continue;
        r = r.united(QRect(w->mapTo(this, QPoint(0, 0)), w->size()));
    }
    return r;
}

QRect OutlinePanel::tipRulerBlock(int index) const
{
    if (!m_ruler || !m_rulerScroll || index < 0 || index >= m_chapters.size()) return QRect();
    const QRect b = m_ruler->blockRect(index);
    if (b.isEmpty()) return QRect();
    const QRect vp = tipRect({ m_rulerScroll->viewport() });
    const QRect r = QRect(m_ruler->mapTo(this, b.topLeft()), b.size()).intersected(vp);
    // Menos de um terço à vista não serve de alvo.
    return r.width() * 3 < b.width() ? QRect() : r;
}

QRect OutlinePanel::tipGridRow(bool firstOnly) const
{
    if (!m_grid || !m_grid->isVisible() || m_grid->count() == 0) return QRect();
    const QRect first = m_grid->cardRect(0);
    QRect r;
    for (int i = 0; i < m_grid->count(); ++i) {
        const QRect c = m_grid->cardRect(i);
        if (c.top() != first.top()) break;
        r = r.united(c);
        if (firstOnly) break;
    }
    const QRect vp = tipRect({ m_scroll->viewport() });
    return QRect(m_grid->mapTo(this, r.topLeft()), r.size()).intersected(vp);
}

bool OutlinePanel::tipsRunning() const
{
    return m_tips && m_tips->inTour();
}

void OutlinePanel::maybeStartTips()
{
    // Um respiro pra régua e a grade montarem (e pra janela terminar de abrir).
    QTimer::singleShot(450, this, [this]() {
        if (isVisible() && !m_tips) startTips();
    });
}

void OutlinePanel::startTips()
{
    if (m_tips || !isVisible() || !tipsDue || !m_ruler) return;
    const bool empty = m_chapters.isEmpty();
    const QString key = empty ? QStringLiteral("outlineEmpty") : QStringLiteral("outline");
    if (!tipsDue(key)) return;

    const bool script = m_script;
    QList<OnboardingTour::Step> steps;

    if (empty) {
        OnboardingTour::Step s;
        s.title = script ? tr("Seu roteiro, de cima") : tr("Seu livro, de cima");
        s.text = [this, script]() {
            return script
                ? tr("O Outline mostra o roteiro inteiro numa régua: cada sequência vira um bloco do tamanho dela, com "
                     "as cenas dentro, e embaixo aparecem as cenas da sequência que você escolher. Está vazio porque o "
                     "projeto ainda não tem sequência: crie o roteiro na gaveta de <b>Manuscritos</b>. Quando ele tiver "
                     "sequências, o Outline mostra o resto das dicas.")
                : tr("O Outline mostra o livro inteiro numa régua: cada capítulo vira um bloco do tamanho dele, com as "
                     "cenas dentro, e embaixo aparecem as cenas do capítulo que você escolher. Está vazio porque o "
                     "projeto ainda não tem capítulo: crie o livro na gaveta de <b>Manuscritos</b>. Quando ele tiver "
                     "capítulos, o Outline mostra o resto das dicas.");
        };
        s.target = [this]() { return grow(tipRect({ m_rulerScroll }), 4, 4); };
        steps << s;
    } else {
        // 1. O livro inteiro.
        {
            OnboardingTour::Step s;
            s.title = script ? tr("O roteiro inteiro") : tr("O livro inteiro");
            s.text = [this, script]() {
                return script
                    ? tr("Cada bloco é uma sequência, do tamanho das palavras dela, cortada nas cenas. A cor é o status "
                         "(<b>Rascunho</b>, <b>Revisado</b>, <b>Final</b>, a legenda fica à direita) e a parte clara de "
                         "cada cena é quanto dela é diálogo. Dá pra ver de longe onde o roteiro engorda e o que ainda é "
                         "rascunho.")
                    : tr("Cada bloco é um capítulo, do tamanho das palavras dele, cortado nas cenas. A cor é o status "
                         "(<b>Rascunho</b>, <b>Revisado</b>, <b>Final</b>, a legenda fica à direita) e a parte clara de "
                         "cada cena é quanto dela é diálogo. Dá pra ver de longe onde o livro engorda e o que ainda é "
                         "rascunho.");
            };
            s.target = [this]() { return grow(tipRect({ m_rulerScroll->viewport() }), 4, 4); };
            steps << s;
        }
        // 2. O cartão do mouse. O alvo é um bloco à vista; depois do ✓, o anel
        // abraça bloco + cartão e fica assim mesmo com o cartão escondido (o
        // mouse indo pro balão esconde o cartão, e o balão não pode fugir dele).
        {
            OnboardingTour::Step s;
            s.title = script ? tr("Pare o mouse numa sequência") : tr("Pare o mouse num capítulo");
            s.text = [this, script]() {
                return script
                    ? tr("A sequência aparece num cartão: o resumo, quando se passa, palavras, quanto é diálogo, o "
                         "status e quem está nela. Dá pra levar o mouse até o cartão e <b>Ler a sequência</b>, "
                         "<b>Abrir no editor</b> ou abrir o <b>⋯</b>.")
                    : tr("O capítulo aparece num cartão: o resumo, quando se passa, palavras, quanto é diálogo, o "
                         "status e quem está nele. Dá pra levar o mouse até o cartão e <b>Ler o capítulo</b>, "
                         "<b>Abrir no editor</b> ou abrir o <b>⋯</b>.");
            };
            s.target = [this]() {
                if (m_hover->isVisible() && m_hoverShown >= 0) {
                    const QRect card = m_hover->geometry().adjusted(OutlineHoverCard::kShadow, 0,
                                                                    -OutlineHoverCard::kShadow,
                                                                    -OutlineHoverCard::kShadow);
                    const QRect b = tipRulerBlock(m_hoverShown);
                    m_tipHoverRect = grow(b.isNull() ? card : b.united(card), 4, 4);
                    return m_tipHoverRect;
                }
                if (!m_tipHoverRect.isNull()) return m_tipHoverRect;
                QRect r = tipRulerBlock(m_tipBlock);
                if (r.isNull()) {
                    // De preferência o 3º (o do Lab), senão o primeiro à vista.
                    const int pref = qMin(2, int(m_chapters.size()) - 1);
                    m_tipBlock = -1;
                    if (!tipRulerBlock(pref).isNull()) m_tipBlock = pref;
                    for (int i = 0; m_tipBlock < 0 && i < m_chapters.size(); ++i)
                        if (!tipRulerBlock(i).isNull()) m_tipBlock = i;
                    r = tipRulerBlock(m_tipBlock);
                }
                return grow(r, 4, 4);
            };
            s.todo = tr("Pare o mouse nesse bloco.");
            s.did = [this]() { return tr("Isso. Tirou o mouse, ele some."); };
            s.poll = [this]() { return m_hover->isVisible(); };
            s.enter = [this]() { m_tipBlock = -1; m_tipHoverRect = QRect(); };
            steps << s;
        }
        // 3. Um capítulo por vez (com um capítulo só, sem os ‹ ›).
        {
            OnboardingTour::Step s;
            s.title = script ? tr("Uma sequência por vez") : tr("Um capítulo por vez");
            s.text = [this, script]() {
                if (m_chapters.size() < 2)
                    return script
                        ? tr("As cenas da sequência escolhida aparecem aqui embaixo, e o título abre a leitura da "
                             "sequência inteira. O <b>✎</b> marca a sequência que está aberta no editor.")
                        : tr("As cenas do capítulo escolhido aparecem aqui embaixo, e o título abre a leitura do "
                             "capítulo inteiro. O <b>✎</b> marca o capítulo que está aberto no editor.");
                return script
                    ? tr("Clique num bloco e as cenas dele aparecem aqui embaixo. <b>‹ ›</b> e as setas do teclado "
                         "andam pelo roteiro, e o título abre a leitura da sequência inteira. O <b>✎</b> marca a "
                         "sequência que está aberta no editor.")
                    : tr("Clique num bloco e as cenas dele aparecem aqui embaixo. <b>‹ ›</b> e as setas do teclado "
                         "andam pelo livro, e o título abre a leitura do capítulo inteiro. O <b>✎</b> marca o capítulo "
                         "que está aberto no editor.");
            };
            s.target = [this]() {
                return grow(tipRect({ m_prevBtn, m_unitLbl, m_chTitle, m_edTag, m_nextBtn }), 4, 4);
            };
            s.enter = [this]() { hideHoverCard(); };
            steps << s;
        }
        // 4. As cenas (capítulo sem cenas: o cartão é o capítulo inteiro).
        {
            OnboardingTour::Step s;
            s.title = tr("As cenas");
            s.text = [this, script]() {
                const int cur = currentIndex();
                const bool whole = cur >= 0 && m_chapters.at(cur).scenes.isEmpty();
                if (whole)
                    return script
                        ? tr("Esta sequência não é dividida em cenas, então o cartão é ela inteira: quando se passa, "
                             "palavras, status, quem está nela, e a barrinha de baixo é quanto dela é diálogo. Clique "
                             "nele pra ler ali do lado, sem sair do Outline.")
                        : tr("Este capítulo não é dividido em cenas, então o cartão é ele inteiro: quando se passa, "
                             "palavras, status, quem está nele, e a barrinha de baixo é quanto dele é diálogo. Clique "
                             "nele pra ler ali do lado, sem sair do Outline.");
                return tr("Cada cartão é uma cena: quando se passa, palavras, status, quem está nela, e a barrinha de "
                          "baixo é quanto dela é diálogo. Clique numa pra ler ali do lado, sem sair do Outline.");
            };
            s.target = [this]() { return grow(tipGridRow(false), 4, 4); };
            s.todo = tr("Clique num cartão.");
            s.did = [this]() {
                return tr("Isso. A borda esquerda da leitura se arrasta pra alargar, e o Esc fecha.");
            };
            s.poll = [this]() { return !m_previewChapterId.isEmpty(); };
            steps << s;
        }
        // 5. Arrastar (livro sem cenas: só os blocos).
        {
            OnboardingTour::Step s;
            s.title = tr("Arrastar");
            s.text = [this, script]() {
                bool anyScenes = false;
                for (const auto& c : m_chapters)
                    if (!c.scenes.isEmpty()) { anyScenes = true; break; }
                if (!anyScenes)
                    return script ? tr("Arraste um bloco da régua pra mudar a ordem das sequências.")
                                  : tr("Arraste um bloco da régua pra mudar a ordem dos capítulos.");
                return script
                    ? tr("Arraste um bloco da régua pra mudar a ordem das sequências. Uma cena se arrasta dentro da "
                         "grade pra trocar de lugar, ou até um bloco da régua pra ir pro fim daquela sequência.")
                    : tr("Arraste um bloco da régua pra mudar a ordem dos capítulos. Uma cena se arrasta dentro da "
                         "grade pra trocar de lugar, ou até um bloco da régua pra ir pro fim daquele capítulo.");
            };
            s.target = [this]() {
                bool anyScenes = false;
                for (const auto& c : m_chapters)
                    if (!c.scenes.isEmpty()) { anyScenes = true; break; }
                const QRect ruler = tipRect({ m_rulerScroll->viewport() });
                if (!anyScenes) return grow(ruler, 4, 4);
                return grow(ruler.united(tipGridRow(false)), 4, 4);
            };
            steps << s;
        }
        // 6. Botão direito.
        {
            OnboardingTour::Step s;
            s.title = tr("Botão direito");
            s.text = [this, script]() {
                return script
                    ? tr("Em qualquer cartão ou bloco: <b>Status</b> (é ele que pinta a régua), <b>Alterar "
                         "descrição</b> (a mesma da Linha do Tempo: escreveu aqui, aparece lá), <b>Renomear</b>, ponto "
                         "de vista, abrir no editor ou na Referência, e os diálogos da sequência.")
                    : tr("Em qualquer cartão ou bloco: <b>Status</b> (é ele que pinta a régua), <b>Alterar "
                         "descrição</b> (a mesma da Linha do Tempo: escreveu aqui, aparece lá), <b>Renomear</b>, ponto "
                         "de vista, abrir no editor ou na Referência, e os diálogos do capítulo.");
            };
            s.target = [this]() { return grow(tipGridRow(true), 4, 4); };
            steps << s;
        }
        // 7. Qual livro.
        {
            OnboardingTour::Step s;
            s.title = script ? tr("Qual roteiro") : tr("Qual livro");
            s.text = [this, script]() {
                return script
                    ? tr("Projeto com mais de um roteiro (uma série, um curta do lado) troca aqui. Do lado, o tamanho "
                         "do roteiro inteiro. E não precisa salvar nada: tudo se salva sozinho.")
                    : tr("Projeto com mais de um livro (uma série, um conto do lado) troca aqui. Do lado, o tamanho do "
                         "livro inteiro. E não precisa salvar nada: tudo se salva sozinho.");
            };
            s.target = [this]() { return grow(tipRect({ m_msBtn, m_stats }), 4, 4); };
            steps << s;
        }
    }

    m_tips = new OnboardingTour(this, { tr("O Outline") }, steps, QString());
    m_tips->setHelpTopic(QStringLiteral("outline"));
    m_tips->setSkipTip(tr("Fecha as dicas do Outline."));
    m_tips->setEscBusy([this]() {
        // O Esc é do Outline enquanto ele tiver o que fechar: o cartão do
        // mouse ou a leitura.
        return (m_hover && m_hover->isVisible()) || !m_previewChapterId.isEmpty();
    });
    connect(m_tips, &OnboardingTour::finished, this, [this, empty](bool completed) {
        if (!tipsSeen) return;
        // Pulou: nenhuma das duas volta. Viu o balão do vazio: as do livro
        // ainda vêm quando ele tiver capítulos.
        tipsSeen(QStringLiteral("outlineEmpty"));
        if (!completed || !empty) tipsSeen(QStringLiteral("outline"));
    });
    m_tips->startTour();
}
