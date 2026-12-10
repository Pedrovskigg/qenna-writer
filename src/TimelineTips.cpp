// Dicas da Linha do Tempo (08/12/2026, Tutorial Lab 5, GsixZxQkQsRJKTFBXcoqKn,
// aprovado pelo Pe: "Pode implementar"). Duas partes, no mesmo motor do passeio
// das barras, da Lousa e do Mapa (OnboardingTour), hospedado na janela da
// Timeline:
//  - "A barra" (Evento, Trilhos e Trança, busca e filtros, o ⋯): na primeira
//    vez que a Timeline abre. O primeiro balão muda com o estado: vazia (sem
//    livro) ou com capítulos (bolinhas; as vazadas pedem o Preencher).
//  - "O quadro" (linhas, bolinha, arrastar, Elenco, Pontos/Títulos/Resumos):
//    só quando tem o que mostrar, pelo menos dois capítulos com data. Se a
//    primeira vez já tiver, vem tudo junto, o quadro primeiro.
// Pular vale pras duas. Os balões falam a língua do projeto (sequência no roteiro).
#include "TimelinePanel.h"

#include "OnboardingTour.h"
#include "ProjectModel.h"
#include "TimelineTracksView.h"

#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>

namespace {
// Folga em volta do alvo; vazio continua vazio (senão vira um anel no canto).
QRect grow(const QRect& r, int dx, int dy)
{
    return r.isNull() ? r : r.adjusted(-dx, -dy, dx, dy);
}
} // namespace

QRect TimelinePanel::tipRect(const QList<QWidget*>& ws) const
{
    QRect r;
    for (QWidget* w : ws) {
        if (!w || !w->isVisible()) continue;
        r = r.united(QRect(w->mapTo(this, QPoint(0, 0)), w->size()));
    }
    return r;
}

QRect TimelinePanel::tipFromTracks(const QRect& r) const
{
    if (r.isNull() || !m_tracks || !m_tracks->isVisible()) return QRect();
    return r.translated(m_tracks->mapTo(this, QPoint(0, 0)));
}

bool TimelinePanel::tipsBoardReady() const
{
    QSet<QString> dated;
    for (const auto& e : m_tracksData.events)
        if (!e.manual && !e.hollow && e.col >= 0 && e.col < m_tracksData.cols.size())
            dated.insert(m_tracksData.cols[e.col].chapterId);
    return dated.size() >= 2;
}

QString TimelinePanel::tipPickEvent(bool preferBranch, const QString& avoid) const
{
    if (!m_tracks) return QString();
    QString any;
    for (const auto& e : m_tracksData.events) {
        if (e.manual || e.col < 0 || e.id == avoid) continue;
        if (m_tracks->tipEventRect(e.id).isNull()) continue;
        if (!preferBranch || m_tracksData.laneIndex(e.laneId) > 0) return e.id;
        if (any.isEmpty()) any = e.id;
    }
    return any;
}

bool TimelinePanel::tipsRunning() const
{
    return m_tips && m_tips->inTour();
}

void TimelinePanel::maybeStartTips()
{
    // Um respiro pros Trilhos montarem (e pra janela terminar de abrir).
    QTimer::singleShot(450, this, [this]() {
        if (isVisible() && !m_tips) startTips();
    });
}

void TimelinePanel::startTips()
{
    if (m_tips || !isVisible() || m_legacyUi || !tipsDue || !m_tracks) return;
    const bool ready = tipsBoardReady();
    const bool barDue = tipsDue(QStringLiteral("timeline"));
    const bool boardDue = ready && tipsDue(QStringLiteral("timelineBoard"));
    if (!barDue && !boardDue) return;

    const bool script = m_projectModel && m_projectModel->isScreenplay();
    const int secBar = boardDue ? 1 : 0;
    QStringList sections;
    if (boardDue) sections << tr("O quadro");
    if (barDue) sections << tr("A barra");

    auto tracks = [this]() {
        if (m_newMode != NewMode::Tracks) setNewMode(NewMode::Tracks);
        m_tipBraided = false;
    };
    auto unbraid = [this]() {
        if (m_tipBraided && m_newMode == NewMode::Braid) setNewMode(NewMode::Tracks);
        m_tipBraided = false;
    };
    auto hasHollow = [this]() {
        for (const auto& e : m_tracksData.events)
            if (!e.manual && e.hollow && e.col >= 0) return true;
        return false;
    };
    // A bolinha do balão: uma que esteja à vista (de preferência numa
    // ramificação); se rolou pra fora, escolhe outra.
    auto eventTarget = [this](QString* slot, const QString& avoidOf) {
        return [this, slot, avoidOf]() {
            QRect r = m_tracks->tipEventRect(*slot);
            if (r.isNull()) {
                const QString avoid = avoidOf == QLatin1String("drag") ? m_tipEvent : QString();
                *slot = tipPickEvent(true, avoid);
                if (slot->isEmpty()) *slot = tipPickEvent(false, QString());
                r = m_tracks->tipEventRect(*slot);
            }
            return grow(tipFromTracks(r), 4, 4);
        };
    };
    m_tipEvent.clear();
    m_tipDrag.clear();
    QList<OnboardingTour::Step> steps;

    // Passo do Preencher: só com capítulo sem data e o botão do rodapé à vista.
    auto fillStep = [&](int section) {
        OnboardingTour::Step s;
        s.section = section;
        s.title = tr("Diga quando se passa");
        s.text = [this, script]() {
            return script
                ? tr("<b>Preencher</b> vai de uma sequência por vez: quando se passa (\"Dia 5\", \"20 anos antes\", "
                     "\"Verão de 1999\") e um resumo de uma ou duas frases. Com as datas, a Timeline põe tudo na ordem "
                     "da história.")
                : tr("<b>Preencher</b> vai de um capítulo por vez: quando se passa (\"Dia 5\", \"20 anos antes\", "
                     "\"Verão de 1999\") e um resumo de uma ou duas frases. Com as datas, a Timeline põe tudo na ordem "
                     "da história.");
        };
        s.target = [this]() { return grow(tipRect({ m_noDateBtn }), 6, 6); };
        s.todo = tr("Clique aqui embaixo pra preencher.");
        s.did = [this]() { return tr("Isso. Ctrl+Enter salva e vai pro próximo."); };
        s.poll = [this]() { return fillOpen(); };
        s.skip = [this, hasHollow]() { return !hasHollow() || !m_noDateBtn || !m_noDateBtn->isVisible(); };
        return s;
    };

    if (boardDue) {
        // 1. Linhas.
        {
            OnboardingTour::Step s;
            s.title = tr("Linhas");
            s.text = [this, script]() {
                return script
                    ? tr("<b>Narrativa</b> é a história andando. Quando ela se divide (sequências de outro ponto de vista, "
                         "um \"enquanto isso\"), a Timeline abre uma linha nova sozinha e marca onde as duas voltam a se "
                         "encontrar. O que se passa antes da data em que o roteiro começa vai pra <b>Flashback</b>. Clique "
                         "no nome pra focar uma linha; no traço colorido, pra trocar a cor.")
                    : tr("<b>Narrativa</b> é a história andando. Quando ela se divide (capítulos de outro ponto de vista, "
                         "um \"enquanto isso\"), a Timeline abre uma linha nova sozinha e marca onde as duas voltam a se "
                         "encontrar. O que se passa antes da data em que o livro começa vai pra <b>Flashback</b>. Clique "
                         "no nome pra focar uma linha; no traço colorido, pra trocar a cor.");
            };
            s.target = [this]() { return tipFromTracks(m_tracks->tipLaneGutter()); };
            s.enter = tracks;
            steps << s;
        }
        // 2. Uma bolinha.
        {
            OnboardingTour::Step s;
            s.title = tr("Uma bolinha");
            s.text = [this, script]() {
                return script
                    ? tr("Clique numa bolinha e o painel do lado mostra a sequência: o resumo, quem está nela, o que vem "
                         "antes e depois, e <b>Abrir no editor</b>. Clique no vazio ou Esc fecha.")
                    : tr("Clique numa bolinha e o painel do lado mostra o capítulo: o resumo, quem está nele, o que vem "
                         "antes e depois, e <b>Abrir no editor</b>. Clique no vazio ou Esc fecha.");
            };
            s.target = eventTarget(&m_tipEvent, QString());
            s.todo = tr("Clique numa bolinha.");
            s.did = [this]() { return tr("Isso. Esc fecha o painel."); };
            s.poll = [this]() { return !m_sel.isEmpty(); };
            s.enter = tracks;
            steps << s;
        }
        // 3. Arrastar.
        {
            OnboardingTour::Step s;
            s.title = tr("Arrastar");
            s.text = [this]() {
                return tr("Não concorda com a linha que a Timeline escolheu? Arraste a bolinha pra outra. A escolha é sua: "
                          "a detecção não desfaz, e o painel ganha um <b>Desfazer</b>. Duplo clique num lugar vazio de uma "
                          "linha cria um evento ali.");
            };
            s.target = eventTarget(&m_tipDrag, QStringLiteral("drag"));
            s.enter = tracks;
            steps << s;
        }
        // 4. Elenco (pula sem ficha de personagem).
        {
            OnboardingTour::Step s;
            s.title = tr("Elenco");
            s.text = [this, script]() {
                return script
                    ? tr("Uma faixa por personagem, a partir das fichas da gaveta de Personagens: o ponto é sequência em "
                         "que ele aparece, e o mouse num buraco longo diz por quantas sequências ele sumiu. Clique num "
                         "nome pra acender só as cenas dele. A divisória entre as linhas e o elenco se arrasta.")
                    : tr("Uma faixa por personagem, a partir das fichas da gaveta de Personagens: o ponto é capítulo em "
                         "que ele aparece, e o mouse num buraco longo diz por quantos capítulos ele sumiu. Clique num "
                         "nome pra acender só as cenas dele. A divisória entre as linhas e o elenco se arrasta.");
            };
            s.target = [this]() { return tipFromTracks(m_tracks->tipCastGutter()); };
            s.enter = tracks;
            s.skip = [this]() { return m_tracksData.chars.isEmpty(); };
            steps << s;
        }
        // 5. Pontos / Títulos / Resumos.
        {
            OnboardingTour::Step s;
            s.title = tr("De perto ou de longe");
            s.text = [this, script]() {
                return script
                    ? tr("<b>Ctrl + roda</b> do mouse, ou aqui embaixo: <b>Pontos</b> pra ver o roteiro inteiro de longe, "
                         "<b>Títulos</b>, e <b>Resumos</b> pra ler a história pela própria Timeline.")
                    : tr("<b>Ctrl + roda</b> do mouse, ou aqui embaixo: <b>Pontos</b> pra ver o livro inteiro de longe, "
                         "<b>Títulos</b>, e <b>Resumos</b> pra ler a história pela própria Timeline.");
            };
            s.target = [this]() { return grow(tipRect({ m_densityBox }), 4, 2); };
            s.enter = tracks;
            steps << s;
        }
        // 6. Preencher, se ainda tiver capítulo sem data.
        steps << fillStep(0);
    } else {
        // A barra, primeira vez: o primeiro balão conta como ela se monta.
        const bool empty = m_tracksData.cols.isEmpty();
        OnboardingTour::Step s;
        s.title = empty ? tr("Sua linha do tempo")
                        : (script ? tr("Cada sequência é uma bolinha") : tr("Cada capítulo é uma bolinha"));
        s.text = [this, script, empty]() {
            if (empty)
                return script
                    ? tr("Ela se monta sozinha a partir do seu roteiro: cada sequência vira uma bolinha, na ordem em que a "
                         "história acontece. Você não desenha nada. Está vazia porque o projeto ainda não tem roteiro.")
                    : tr("Ela se monta sozinha a partir do seu livro: cada capítulo vira uma bolinha, na ordem em que a "
                         "história acontece. Você não desenha nada. Está vazia porque o projeto ainda não tem livro.");
            return script
                ? tr("As sequências do seu roteiro já estão aqui, na linha <b>Narrativa</b>. Bolinha <b>vazada</b>, em "
                     "laranja, é sequência sem data: a Timeline ainda não sabe quando ela se passa, então segue a ordem "
                     "de leitura.")
                : tr("Os capítulos do seu livro já estão aqui, na linha <b>Narrativa</b>. Bolinha <b>vazada</b>, em "
                     "laranja, é capítulo sem data: a Timeline ainda não sabe quando ele se passa, então segue a ordem "
                     "de leitura.");
        };
        s.target = [this, empty]() {
            if (empty || m_tracksData.lanes.isEmpty()) {
                const QRect st = tipRect({ m_stack });
                return st.isNull() ? st : QRect(st.left(), st.top(), st.width(), 100).adjusted(4, 4, -4, 0);
            }
            return tipFromTracks(m_tracks->tipLaneRow(0));
        };
        s.enter = tracks;
        steps << s;
        steps << fillStep(secBar);
    }

    if (barDue) {
        // Evento.
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("Evento");
            s.text = [this, script]() {
                return script
                    ? tr("Pro que não é sequência: uma guerra de cem anos atrás, um nascimento, uma reunião que ninguém "
                         "viu. O evento criado aqui nasce em <b>Soltos</b> até você arrastar ele pra uma linha. Também dá "
                         "pra criar do editor (selecione um trecho e escolha <b>Criar evento da linha do tempo</b>) e de "
                         "um card da Lousa.")
                    : tr("Pro que não é capítulo: uma guerra de cem anos atrás, um nascimento, uma reunião que ninguém "
                         "viu. O evento criado aqui nasce em <b>Soltos</b> até você arrastar ele pra uma linha. Também dá "
                         "pra criar do editor (selecione um trecho e escolha <b>Criar evento da linha do tempo</b>) e de "
                         "um card da Lousa.");
            };
            s.target = [this]() { return grow(tipRect({ m_addBtn }), 4, 4); };
            s.enter = unbraid;
            steps << s;
        }
        // Trilhos e Trança: com datas, o balão mostra a Trança de verdade.
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("Trilhos e Trança");
            s.text = [this]() {
                return tr("<b>Trilhos</b> põe as linhas da história lado a lado. <b>Trança</b> liga a ordem em que o leitor "
                          "lê à ordem em que as coisas acontecem: fio que cruza pra trás é flashback, e fios que caem no "
                          "mesmo ponto são o mesmo dia.");
            };
            s.target = [this]() { return grow(tipRect({ m_segTracks, m_segBraid }), 6, 6); };
            s.enter = [this, ready]() {
                if (ready && m_newMode != NewMode::Braid) {
                    selectEvent(QString());
                    setNewMode(NewMode::Braid);
                    m_tipBraided = true;
                }
            };
            steps << s;
        }
        // Buscar e filtrar.
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("Buscar e filtrar");
            s.text = [this]() {
                return tr("A <b>lupa</b> acha um evento pelo nome. <b>Personagem</b> acende só os eventos em que ele está, "
                          "e <b>Lugar</b>, os que aconteceram num território do mapa. O resto esmaece, nada some, e o × no "
                          "filtro desliga.");
            };
            s.target = [this]() { return grow(tipRect({ m_searchBox, m_chipChar, m_chipPlace }), 4, 4); };
            s.enter = unbraid;
            steps << s;
        }
        // O ⋯ (no fim de tudo; sem datas, promete as dicas do quadro).
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("No ⋯");
            s.text = [this, script, ready]() {
                QString t = tr("<b>Preencher datas e resumos</b>, <b>Nova linha manual</b> (uma subtrama que você mesmo "
                               "separa), os modos <b>Ramificações</b> e <b>Espiral</b>, e a <b>UI Legado</b>, a Timeline "
                               "antiga. E não precisa salvar: tudo se salva sozinho.");
                if (!ready)
                    t += QLatin1Char(' ') + (script
                        ? tr("Quando o roteiro tiver sequências com data, a Timeline mostra as dicas do quadro.")
                        : tr("Quando o livro tiver capítulos com data, a Timeline mostra as dicas do quadro."));
                return t;
            };
            s.target = [this]() { return grow(tipRect({ m_moreBtn }), 4, 4); };
            s.enter = unbraid;
            steps << s;
        }
    }

    m_tips = new OnboardingTour(this, sections, steps, QString());
    m_tips->setHelpTopic(QStringLiteral("funcao-timeline"));
    m_tips->setSkipTip(tr("Fecha as dicas da Linha do Tempo."));
    m_tips->setEscBusy([this]() {
        // O Esc é da Timeline enquanto ela tiver o que fechar: o painel do lado,
        // o Preencher ou a busca aberta.
        return !m_sel.isEmpty() || fillOpen() || (m_searchEdit && m_searchEdit->hasFocus());
    });
    connect(m_tips, &OnboardingTour::finished, this, [this, barDue, boardDue](bool completed) {
        if (m_tipBraided && m_newMode == NewMode::Braid) setNewMode(NewMode::Tracks);
        m_tipBraided = false;
        if (!tipsSeen) return;
        // Pulou: nenhuma das duas volta. Chegou no fim: valem as partes mostradas.
        if (!completed || barDue) tipsSeen(QStringLiteral("timeline"));
        if (!completed || boardDue) tipsSeen(QStringLiteral("timelineBoard"));
    });
    m_tips->startTour();
}
