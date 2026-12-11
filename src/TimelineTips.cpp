// Dicas da Linha do Tempo. Nasceram no Tutorial Lab 5 (08/12/2026) e foram
// reescritas no reforço de 11/12/2026 (Lab HoinNLQBZbZZwxRkCZV6QR), aprovado pelo
// Pe com "Agora sim. Até um macaco entende". O pedido: balões que EXPLICAM, não
// que listam: o que é, pra que serve, onde fica, com exemplo, um assunto por vez.
// O caminho de quem chega:
//  - A primeira vez que a Timeline abre sem datas: o que ela é, as bolinhas, o
//    que ela precisa saber e "Comece por aqui", que pede o clique no Preencher.
//    Clicou: as dicas seguem dentro do Preencher, na hora.
//  - O Preencher (7 balões), na primeira vez que ele abre.
//  - O quadro: quando tem pelo menos dois capítulos com data. Se o Preencher
//    acabou de fechar com datas, ele começa ali mesmo, com "Agora ela anda".
//  - A barra (Evento, Trilhos e Trança, filtros, o ⋯) vem por último: é coisa
//    de quem já tem a Timeline andando.
// Chaves: timelineIntro, timeline (a barra), timelineFill, timelineBoard. Pular
// fecha tudo. Os balões falam a língua do projeto (sequência no roteiro).
#include "TimelinePanel.h"

#include "ElementsStore.h"
#include "MiraPersonality.h"
#include "OnboardingTour.h"
#include "ProjectModel.h"
#include "TimelineFillPanel.h"
#include "TimelineTracksView.h"

#include <QLabel>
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
constexpr int kTipCardWidth = 380;   // balão mais largo: o texto explica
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

QWidget* TimelinePanel::tipFillPart(const char* name) const
{
    if (!m_fill || !fillOpen()) return nullptr;
    const QString n = QString::fromLatin1(name);
    for (QWidget* w : m_fill->findChildren<QWidget*>())
        if (w->objectName() == n && w->isVisible()) return w;
    return nullptr;
}

QRect TimelinePanel::tipFillRect(const char* name, int dx, int top, int bottom) const
{
    QWidget* w = tipFillPart(name);
    if (!w) return QRect();
    return QRect(w->mapTo(this, QPoint(0, 0)), w->size()).adjusted(-dx, -top, dx, bottom);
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

// ── O Preencher abre e fecha ─────────────────────────────────────────────────
void TimelinePanel::tipsFillOpened()
{
    if (m_tips && !m_tipsInFill) {
        // Clicou no Preencher pelo balão que pedia isso: as dicas seguem lá dentro.
        if (m_tipsStepTag == QLatin1String("comece"))
            QTimer::singleShot(0, this, [this]() { chainTipsToFill(); });
        return;   // outro balão aberto: as dicas do Preencher esperam a próxima vez
    }
    if (m_tips) return;
    QTimer::singleShot(450, this, [this]() {
        if (isVisible() && fillOpen() && !m_tips) startFillTips();
    });
}

void TimelinePanel::tipsFillClosed()
{
    // Fechou o Preencher no meio das dicas dele: elas saem sem contar como vistas.
    if (m_tips && m_tipsInFill) {
        disconnect(m_tips, &OnboardingTour::finished, this, nullptr);
        m_tips->stop();
        m_tips = nullptr;
        m_tipsInFill = false;
    }
    m_tipsChain = false;
    // Fechou com datas: é a hora em que ela andou. O quadro começa ali mesmo.
    QTimer::singleShot(450, this, [this]() {
        if (!isVisible() || m_tips || fillOpen() || m_legacyUi || !tipsDue) return;
        if (!tipsBoardReady() || !tipsDue(QStringLiteral("timelineBoard"))) return;
        m_tipsAndou = true;
        startTips();
        m_tipsAndou = false;
    });
}

void TimelinePanel::chainTipsToFill()
{
    if (!m_tips || m_tipsInFill) return;
    // O que veio antes do balão do Preencher já foi visto (a apresentação, o
    // quadro); a barra vem depois dele e continua devendo.
    const QStringList parts = m_tipsShownParts;
    disconnect(m_tips, &OnboardingTour::finished, this, nullptr);
    m_tips->stop();
    m_tips = nullptr;
    if (m_tipBraided && m_newMode == NewMode::Braid) setNewMode(NewMode::Tracks);
    m_tipBraided = false;
    if (tipsSeen) {
        if (parts.contains(QLatin1String("intro"))) tipsSeen(QStringLiteral("timelineIntro"));
        if (parts.contains(QLatin1String("board"))) tipsSeen(QStringLiteral("timelineBoard"));
    }
    m_tipsChain = true;
    QTimer::singleShot(380, this, [this]() {
        if (isVisible() && fillOpen() && !m_tips) startFillTips();
    });
}

// ── O Preencher por dentro ───────────────────────────────────────────────────
void TimelinePanel::startFillTips()
{
    if (m_tips || !isVisible() || m_legacyUi || !tipsDue || !m_fill || !fillOpen()) return;
    if (!m_tipsChain && !tipsDue(QStringLiteral("timelineFill"))) return;
    const bool script = m_projectModel && m_projectModel->isScreenplay();
    QList<OnboardingTour::Step> steps;

    // 1. O painel.
    {
        OnboardingTour::Step s;
        s.title = tr("O Preencher");
        s.text = [this, script]() {
            return script
                ? tr("Aqui você vai de sequência em sequência, dizendo quando cada uma acontece. Lá em cima está a "
                     "sequência da vez, e embaixo, as perguntas. Nada é obrigatório: o que você não souber, deixa em "
                     "branco e volta depois. A fila começa pelas sequências <b>Sem data</b>.")
                : tr("Aqui você vai de capítulo em capítulo, dizendo quando cada um acontece. Lá em cima está o "
                     "capítulo da vez, e embaixo, as perguntas. Nada é obrigatório: o que você não souber, deixa em "
                     "branco e volta depois. A fila começa pelos capítulos <b>Sem data</b>.");
        };
        s.target = [this]() { return grow(tipRect({ m_fill }), -2, -2); };
        steps << s;
    }
    // 2. Como começa (e a sugestão, quando ela aparece).
    {
        const bool sugAtStart = tipFillPart("tlFillSug") != nullptr;
        OnboardingTour::Step s;
        s.title = script ? tr("Como a sequência começa") : tr("Como o capítulo começa");
        s.text = [this, script]() {
            QString t = script
                ? tr("Pra você lembrar da sequência sem precisar abrir, aparece o começo dela. Quando a primeira frase "
                     "diz quando ela acontece, como \"Na manhã seguinte\" ou \"Naquela mesma noite\", a Timeline faz a "
                     "conta com a sequência anterior e sugere a data. Se estiver certa, clique em <b>Usar</b>; se não, "
                     "é só ignorar e escrever você mesmo.")
                : tr("Pra você lembrar do capítulo sem precisar abrir, aparece o começo dele. Quando a primeira frase "
                     "diz quando ele acontece, como \"Na manhã seguinte\" ou \"Naquela mesma noite\", a Timeline faz a "
                     "conta com o capítulo anterior e sugere a data. Se estiver certa, clique em <b>Usar</b>; se não, "
                     "é só ignorar e escrever você mesmo.");
            if (auto* m = qobject_cast<QLabel*>(tipFillPart("tlFillSugMarker")); m && !m->text().isEmpty())
                t += QLatin1Char(' ') + tr("Aqui, ela sugere <b>%1</b>.").arg(m->text().toHtmlEscaped());
            return t;
        };
        s.target = [this]() {
            QRect r = tipFillRect("tlFillExcerpt", 6, 22, 4);
            const QRect sug = tipFillRect("tlFillSug", 6, 4, 4);
            return r.isNull() ? sug : r.united(sug);
        };
        if (sugAtStart) {
            s.todo = tr("Clique em Usar.");
            s.did = [this]() {
                auto* f = qobject_cast<QLineEdit*>(tipFillPart("tlFillFld"));
                return f && !f->text().trimmed().isEmpty() ? tr("Isso: %1.").arg(f->text().trimmed().toHtmlEscaped())
                                                           : tr("Isso.");
            };
            s.poll = [this]() {
                auto* f = qobject_cast<QLineEdit*>(tipFillPart("tlFillFld"));
                return f && !f->text().trimmed().isEmpty();
            };
        }
        s.skip = [this]() { return !tipFillPart("tlFillExcerpt") && !tipFillPart("tlFillSug"); };
        steps << s;
    }
    auto fieldRect = [this]() {
        const QRect f = tipFillRect("tlFillFld", 6, 22, 4);
        const QRect l = tipFillRect("tlFillLei", 6, 4, 4);
        return f.isNull() ? l : f.united(l);
    };
    // 3. Quando se passa.
    {
        OnboardingTour::Step s;
        s.title = tr("Quando se passa");
        s.text = [this, script]() {
            return script
                ? tr("Aqui vai o momento da história em que a sequência acontece. Escreva do jeito que você pensa a sua "
                     "história: <b>Dia 5</b>, <b>15/03/1999</b>, <b>Verão de 1999</b>, <b>Ano 3</b> ou <b>20 anos "
                     "antes</b>. Dá pra pôr a hora junto: <b>Dia 5, noite</b>. Logo embaixo, em verde, aparece o que a "
                     "Timeline entendeu. Se aparecer um <b>?</b>, ela não entendeu, e a sequência fica na ordem do roteiro.")
                : tr("Aqui vai o momento da história em que o capítulo acontece. Escreva do jeito que você pensa a sua "
                     "história: <b>Dia 5</b>, <b>15/03/1999</b>, <b>Verão de 1999</b>, <b>Ano 3</b> ou <b>20 anos "
                     "antes</b>. Dá pra pôr a hora junto: <b>Dia 5, noite</b>. Logo embaixo, em verde, aparece o que a "
                     "Timeline entendeu. Se aparecer um <b>?</b>, ela não entendeu, e o capítulo fica na ordem do livro.");
        };
        s.target = fieldRect;
        steps << s;
    }
    // 4. Sempre do mesmo jeito.
    {
        OnboardingTour::Step s;
        s.title = tr("Sempre do mesmo jeito");
        s.text = [this, script]() {
            return script
                ? tr("Escolha um jeito de escrever o tempo e use no roteiro todo. Se a sequência 1 é \"Dia 1\", a 2 é "
                     "\"Dia 2\", e não \"15/03\". É que a Timeline descobre a ordem comparando uma data com a outra, e "
                     "\"Dia 2\" com \"15/03\" não dá pra comparar. Os do tipo \"20 anos antes\" combinam com qualquer "
                     "jeito: a Timeline entende que é antes de a história começar.")
                : tr("Escolha um jeito de escrever o tempo e use no livro todo. Se o capítulo 1 é \"Dia 1\", o 2 é "
                     "\"Dia 2\", e não \"15/03\". É que a Timeline descobre a ordem comparando uma data com a outra, e "
                     "\"Dia 2\" com \"15/03\" não dá pra comparar. Os do tipo \"20 anos antes\" combinam com qualquer "
                     "jeito: a Timeline entende que é antes de a história começar.");
        };
        s.target = fieldRect;
        steps << s;
    }
    // 5. igual e +1 dia (o primeiro capítulo não tem).
    {
        OnboardingTour::Step s;
        s.title = tr("igual e +1 dia");
        s.text = [this, script]() {
            return script
                ? tr("Dois atalhos pra não digitar. <b>igual</b> copia a data da sequência anterior, pra quando as duas "
                     "acontecem no mesmo momento. <b>+1 dia</b> escreve o dia seguinte ao da sequência anterior: se ela "
                     "é Dia 4, esta vira Dia 5. No teclado: Ctrl+D e Alt+↓.")
                : tr("Dois atalhos pra não digitar. <b>igual</b> copia a data do capítulo anterior, pra quando os dois "
                     "acontecem no mesmo momento. <b>+1 dia</b> escreve o dia seguinte ao do capítulo anterior: se ele "
                     "é Dia 4, este vira Dia 5. No teclado: Ctrl+D e Alt+↓.");
        };
        s.target = [this]() {
            QRect r;
            if (!m_fill || !fillOpen()) return r;
            for (QWidget* w : m_fill->findChildren<QWidget*>())
                if (w->objectName() == QLatin1String("tlFillMini") && w->isVisible())
                    r = r.united(QRect(w->mapTo(this, QPoint(0, 0)), w->size()));
            return grow(r, 4, 4);
        };
        s.skip = [this]() { return !tipFillPart("tlFillMini"); };
        steps << s;
    }
    // 6. Resumo.
    {
        OnboardingTour::Step s;
        s.title = tr("Resumo");
        s.text = [this, script]() {
            QString t = script
                ? tr("Opcional. Uma ou duas frases sobre o que acontece na sequência, como \"Ana pega a estrada sem "
                     "olhar pra trás\". O resumo aparece quando você clica na bolinha e, no modo <b>Resumos</b>, deixa "
                     "você ler a história inteira pela Timeline, sem abrir sequência nenhuma. Se quiser deixar pra "
                     "depois, a aba <b>Sem resumo</b>, lá em cima, mostra só as que faltam.")
                : tr("Opcional. Uma ou duas frases sobre o que acontece no capítulo, como \"Ana pega a estrada sem "
                     "olhar pra trás\". O resumo aparece quando você clica na bolinha e, no modo <b>Resumos</b>, deixa "
                     "você ler a história inteira pela Timeline, sem abrir capítulo nenhum. Se quiser deixar pra "
                     "depois, a aba <b>Sem resumo</b>, lá em cima, mostra só os que faltam.");
            if (tipFillPart("tlFillAi"))
                t += QLatin1Char(' ') + (script
                    ? tr("E o botão <b>%1 resume</b> lê a sequência e escreve um rascunho pra você mudar à vontade.")
                    : tr("E o botão <b>%1 resume</b> lê o capítulo e escreve um rascunho pra você mudar à vontade."))
                        .arg(miraAssistantName().toHtmlEscaped());
            return t;
        };
        s.target = [this]() { return tipFillRect("tlFillTxa", 6, 26, 4); };
        steps << s;
    }
    // 7. Salvar e próximo.
    {
        OnboardingTour::Step s;
        s.title = tr("Salvar e próximo");
        s.text = [this, script]() {
            return script
                ? tr("Terminou a sequência? Clique aqui, ou aperte Ctrl+Enter. A Timeline guarda e passa pra próxima. "
                     "Olhe pra esquerda enquanto isso: a bolinha desta sequência se enche e vai pra linha dela. Pode "
                     "fechar o Preencher quando quiser, porque o que você já escreveu fica salvo.")
                : tr("Terminou o capítulo? Clique aqui, ou aperte Ctrl+Enter. A Timeline guarda e passa pro próximo. "
                     "Olhe pra esquerda enquanto isso: a bolinha deste capítulo se enche e vai pra linha dela. Pode "
                     "fechar o Preencher quando quiser, porque o que você já escreveu fica salvo.");
        };
        s.target = [this]() {
            if (!m_fill || !fillOpen()) return QRect();
            for (QPushButton* b : m_fill->findChildren<QPushButton*>())
                if (b->objectName() == QLatin1String("tlFillPrimary") && b->isVisible())
                    return grow(QRect(b->mapTo(this, QPoint(0, 0)), b->size()), 4, 4);
            return QRect();
        };
        steps << s;
    }

    m_tipsInFill = true;
    m_tipsStepTag.clear();
    m_tipsShownParts = { QStringLiteral("fill") };
    m_tips = new OnboardingTour(this, { tr("O Preencher") }, steps, QString());
    m_tips->setCardWidth(kTipCardWidth);
    m_tips->setHelpTopic(QStringLiteral("funcao-timeline"));
    m_tips->setSkipTip(tr("Fecha as dicas da Linha do Tempo."));
    // O Esc é do Preencher (fecha ele, e as dicas vão junto).
    m_tips->setEscBusy([this]() { return fillOpen(); });
    connect(m_tips, &OnboardingTour::finished, this, [this](bool completed) {
        m_tipsInFill = false;
        m_tipsChain = false;
        if (!tipsSeen) return;
        tipsSeen(QStringLiteral("timelineFill"));
        if (!completed)   // pulou: nada da Timeline volta
            for (const char* k : { "timelineIntro", "timeline", "timelineBoard" }) tipsSeen(QString::fromLatin1(k));
    });
    m_tips->startTour();
}

// ── A apresentação, o quadro e a barra ───────────────────────────────────────
void TimelinePanel::startTips()
{
    if (m_tips || !isVisible() || m_legacyUi || !tipsDue || !m_tracks) return;
    // O "?" com o Preencher aberto: as dicas são as dele.
    if (fillOpen()) { startFillTips(); return; }
    const bool ready = tipsBoardReady();
    const bool barDue = tipsDue(QStringLiteral("timeline"));
    const bool boardDue = ready && tipsDue(QStringLiteral("timelineBoard"));
    // A apresentação é nova (11/12): quem já viu a barra antiga não recebe.
    const bool introDue = !ready && barDue && tipsDue(QStringLiteral("timelineIntro"));
    if (!barDue && !boardDue) return;

    const bool script = m_projectModel && m_projectModel->isScreenplay();
    const bool andou = m_tipsAndou;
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
    // O quadro inteiro (as linhas), do nome à última coluna à vista.
    auto boardRect = [this]() {
        const QRect g = tipFromTracks(m_tracks->tipLaneGutter());
        const QRect t = tipRect({ m_tracks });
        if (g.isNull() || t.isNull()) return g;
        return QRect(g.left(), g.top(), t.right() - g.left() - 4, g.height());
    };
    m_tipEvent.clear();
    m_tipDrag.clear();
    QList<OnboardingTour::Step> steps;
    QStringList tags;   // "comece" = o balão que pede o Preencher (o clique emenda nas dicas dele)
    QStringList parts;

    // O balão do Preencher: só com capítulo sem data e o botão do rodapé à vista.
    auto fillStep = [&](int section, bool first) {
        OnboardingTour::Step s;
        s.section = section;
        s.title = first ? tr("Comece por aqui")
                        : (script ? tr("Ainda tem sequência sem data") : tr("Ainda tem capítulo sem data"));
        s.text = [this, script, first]() {
            if (first)
                return script
                    ? tr("Este botão abre o <b>Preencher</b>: um painel do lado que passa por cada sequência e pergunta "
                         "quando ela acontece. Você responde, clica em <b>Salvar e próximo</b> e vai pra seguinte. É o "
                         "jeito mais rápido de pôr a Timeline pra funcionar, e as dicas continuam lá dentro.")
                    : tr("Este botão abre o <b>Preencher</b>: um painel do lado que passa por cada capítulo e pergunta "
                         "quando ele acontece. Você responde, clica em <b>Salvar e próximo</b> e vai pro seguinte. É o "
                         "jeito mais rápido de pôr a Timeline pra funcionar, e as dicas continuam lá dentro.");
            return script
                ? tr("As bolinhas laranja vazadas são sequências que ainda não têm data, e por isso ficam na ordem do "
                     "roteiro. Este botão abre o <b>Preencher</b>, que passa por elas uma de cada vez.")
                : tr("As bolinhas laranja vazadas são capítulos que ainda não têm data, e por isso ficam na ordem do "
                     "livro. Este botão abre o <b>Preencher</b>, que passa por eles um de cada vez.");
        };
        s.target = [this]() { return grow(tipRect({ m_noDateBtn }), 6, 6); };
        s.todo = tr("Clique aqui embaixo pra abrir o Preencher.");
        s.did = [this]() { return tr("Isso. As dicas seguem no Preencher."); };
        s.poll = [this]() { return fillOpen(); };
        s.skip = [this, hasHollow]() { return !hasHollow() || !m_noDateBtn || !m_noDateBtn->isVisible(); };
        return s;
    };

    if (boardDue) {
        parts << QStringLiteral("board");
        // 0. Agora ela anda (só quando o Preencher acabou de fechar com datas).
        if (andou) {
            OnboardingTour::Step s;
            s.title = tr("Agora ela anda");
            s.text = [this, script]() {
                QString t = script
                    ? tr("Agora a Timeline sabe quando cada sequência acontece. Bolinha cheia é sequência com data. Da "
                         "esquerda pra direita continua a ordem do roteiro, mas cada sequência foi pra linha do tempo a "
                         "que pertence.")
                    : tr("Agora a Timeline sabe quando cada capítulo acontece. Bolinha cheia é capítulo com data. Da "
                         "esquerda pra direita continua a ordem do livro, mas cada capítulo foi pra linha do tempo a "
                         "que pertence.");
                // O exemplo é do próprio livro: um que foi pro Flashback, senão um numa linha própria.
                const Tracks::Event* fb = nullptr;
                const Tracks::Event* br = nullptr;
                for (const auto& e : m_tracksData.events) {
                    if (e.manual || e.hollow || e.col < 0 || e.col >= m_tracksData.cols.size()) continue;
                    if (e.laneId == QLatin1String("story:flashback")) { if (!fb) fb = &e; }
                    else if (m_tracksData.laneIndex(e.laneId) > 0 && !br) br = &e;
                }
                if (fb) {
                    const auto& c = m_tracksData.cols[fb->col];
                    t += QLatin1Char(' ') + (script
                        ? tr("Aqui, %1, \"%2\", se passa em \"%3\", antes de o roteiro começar, então desceu pra linha "
                             "<b>Flashback</b>.")
                        : tr("Aqui, %1, \"%2\", se passa em \"%3\", antes de o livro começar, então desceu pra linha "
                             "<b>Flashback</b>."))
                        .arg(c.unitLabel.toHtmlEscaped(), fb->title.toHtmlEscaped(), fb->marker.toHtmlEscaped());
                } else if (br) {
                    const int li = m_tracksData.laneIndex(br->laneId);
                    t += QLatin1Char(' ') + tr("Aqui, %1, \"%2\", foi pra linha <b>%3</b>, porque a história se divide ali.")
                        .arg(m_tracksData.cols[br->col].unitLabel.toHtmlEscaped(), br->title.toHtmlEscaped(),
                             m_tracksData.lanes[li].name.toHtmlEscaped());
                } else {
                    t += QLatin1Char(' ') + tr("Aqui tudo acontece em ordem, então ficou tudo na <b>Narrativa</b>, e está certo.");
                }
                return t;
            };
            s.target = boardRect;
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 1. As linhas.
        {
            OnboardingTour::Step s;
            s.title = tr("As linhas");
            s.text = [this, script]() {
                return script
                    ? tr("<b>Narrativa</b> é o presente da história, o fio principal. <b>Flashback</b> é tudo o que "
                         "acontece antes de o roteiro começar. E quando duas coisas acontecem ao mesmo tempo em lugares "
                         "diferentes (o famoso \"enquanto isso\"), ela abre uma linha só pra isso. Um roteiro contado em "
                         "ordem, sem voltar no tempo, fica numa linha só, e está tudo certo. Clique no nome de uma linha "
                         "pra destacar ela; no traço colorido, pra trocar a cor.")
                    : tr("<b>Narrativa</b> é o presente da história, o fio principal. <b>Flashback</b> é tudo o que "
                         "acontece antes de o livro começar. E quando duas coisas acontecem ao mesmo tempo em lugares "
                         "diferentes (o famoso \"enquanto isso\"), ela abre uma linha só pra isso. Um livro contado em "
                         "ordem, sem voltar no tempo, fica numa linha só, e está tudo certo. Clique no nome de uma linha "
                         "pra destacar ela; no traço colorido, pra trocar a cor.");
            };
            s.target = [this]() { return tipFromTracks(m_tracks->tipLaneGutter()); };
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 2. Quando o livro começa (a data que decide o Flashback).
        {
            OnboardingTour::Step s;
            s.title = script ? tr("Quando o roteiro começa") : tr("Quando o livro começa");
            s.text = [this, script]() {
                const QString start = m_tracksData.startMarker.trimmed().toHtmlEscaped();
                if (!start.isEmpty() && m_tracksData.startOk)
                    return script
                        ? tr("A Timeline só sabe o que é passado porque este roteiro tem uma data de começo: <b>%1</b>. "
                             "Toda sequência com data antes dela vai pro Flashback. Essa data mora na folha do roteiro: "
                             "na gaveta de <b>Manuscritos</b>, clique com o botão direito no roteiro e escolha "
                             "<b>Renomear manuscrito</b>. O campo é <b>Quando a história começa</b>.").arg(start)
                        : tr("A Timeline só sabe o que é passado porque este livro tem uma data de começo: <b>%1</b>. "
                             "Todo capítulo com data antes dela vai pro Flashback. Essa data mora na folha do livro: na "
                             "gaveta de <b>Manuscritos</b>, clique com o botão direito no livro e escolha <b>Renomear "
                             "manuscrito</b>. O campo é <b>Quando a história começa</b>.").arg(start);
                if (!start.isEmpty())
                    return script
                        ? tr("Este roteiro tem uma data de começo, \"%1\", mas a Timeline não entendeu ela, então nada vai "
                             "pro Flashback. Na gaveta de <b>Manuscritos</b>, clique com o botão direito no roteiro, escolha "
                             "<b>Renomear manuscrito</b> e escreva <b>Quando a história começa</b> do mesmo jeito das "
                             "sequências: se elas são \"Dia 2\", \"Dia 3\", o começo é \"Dia 1\".").arg(start)
                        : tr("Este livro tem uma data de começo, \"%1\", mas a Timeline não entendeu ela, então nada vai "
                             "pro Flashback. Na gaveta de <b>Manuscritos</b>, clique com o botão direito no livro, escolha "
                             "<b>Renomear manuscrito</b> e escreva <b>Quando a história começa</b> do mesmo jeito dos "
                             "capítulos: se eles são \"Dia 2\", \"Dia 3\", o começo é \"Dia 1\".").arg(start);
                return script
                    ? tr("Seu roteiro ainda não tem data de começo, e sem ela a Timeline não sabe o que é passado: uma "
                         "sequência \"20 anos antes\" fica junto com o resto. Pra pôr, vá na gaveta de <b>Manuscritos</b>, "
                         "clique com o botão direito no roteiro, escolha <b>Renomear manuscrito</b> e preencha <b>Quando a "
                         "história começa</b> do mesmo jeito das sequências: se elas são \"Dia 2\", \"Dia 3\", o começo é "
                         "\"Dia 1\".")
                    : tr("Seu livro ainda não tem data de começo, e sem ela a Timeline não sabe o que é passado: um "
                         "capítulo \"20 anos antes\" fica junto com o resto. Pra pôr, vá na gaveta de <b>Manuscritos</b>, "
                         "clique com o botão direito no livro, escolha <b>Renomear manuscrito</b> e preencha <b>Quando a "
                         "história começa</b> do mesmo jeito dos capítulos: se eles são \"Dia 2\", \"Dia 3\", o começo é "
                         "\"Dia 1\".");
            };
            s.target = [this]() {
                const int fb = m_tracksData.laneIndex(QStringLiteral("story:flashback"));
                return tipFromTracks(m_tracks->tipLaneRow(fb >= 0 ? fb : 0));
            };
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 3. Clique numa bolinha.
        {
            OnboardingTour::Step s;
            s.title = tr("Clique numa bolinha");
            s.text = [this, script]() {
                return script
                    ? tr("Clique numa bolinha pra ver a sequência no painel do lado: quando acontece, o resumo, quem está "
                         "nela, o que vem antes e depois. O botão <b>Abrir no editor</b> leva direto pro texto. Pra fechar "
                         "o painel, clique num espaço vazio ou aperte Esc.")
                    : tr("Clique numa bolinha pra ver o capítulo no painel do lado: quando acontece, o resumo, quem está "
                         "nele, o que vem antes e depois. O botão <b>Abrir no editor</b> leva direto pro texto. Pra fechar "
                         "o painel, clique num espaço vazio ou aperte Esc.");
            };
            s.target = eventTarget(&m_tipEvent, QString());
            s.todo = tr("Clique numa bolinha.");
            s.did = [this]() { return tr("Isso. Esc fecha o painel."); };
            s.poll = [this]() { return !m_sel.isEmpty(); };
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 4. Discordou? Arraste.
        {
            OnboardingTour::Step s;
            s.title = tr("Discordou? Arraste");
            s.text = [this, script]() {
                return script
                    ? tr("A Timeline adivinha a linha de cada sequência, e às vezes erra. Quando isso acontecer, arraste a "
                         "bolinha pra linha certa. Ela respeita a sua escolha e não muda de volta; se você se arrepender, "
                         "o painel do lado tem <b>Desfazer</b>. E dois cliques num espaço vazio de uma linha criam um "
                         "evento ali.")
                    : tr("A Timeline adivinha a linha de cada capítulo, e às vezes erra. Quando isso acontecer, arraste a "
                         "bolinha pra linha certa. Ela respeita a sua escolha e não muda de volta; se você se arrepender, "
                         "o painel do lado tem <b>Desfazer</b>. E dois cliques num espaço vazio de uma linha criam um "
                         "evento ali.");
            };
            s.target = eventTarget(&m_tipDrag, QStringLiteral("drag"));
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 5. Outro ponto de vista (só com narrador).
        {
            OnboardingTour::Step s;
            s.title = tr("Outro ponto de vista");
            s.text = [this, script]() {
                return script
                    ? tr("Seu roteiro tem narrador, então dá pra avisar a Timeline quando uma sequência é contada por outra "
                         "pessoa. Clique com o botão direito na sequência, na gaveta de Manuscritos, escolha <b>Renomear "
                         "sequência</b> e clique em <b>+ outro POV</b>, no fim da folha. As sequências marcadas ganham uma "
                         "linha própria.")
                    : tr("Seu livro tem narrador, então dá pra avisar a Timeline quando um capítulo é contado por outra "
                         "pessoa. Clique com o botão direito no capítulo, na gaveta de Manuscritos, escolha <b>Renomear "
                         "capítulo</b> e clique em <b>+ outro POV</b>, no fim da folha. Os capítulos marcados ganham uma "
                         "linha própria.");
            };
            s.target = [this]() { return tipFromTracks(m_tracks->tipLaneGutter()); };
            s.enter = tracks;
            s.skip = [this]() { return !m_elementsStore || !m_elementsStore->hasNarrator(); };
            steps << s; tags << QString();
        }
        // 6. Elenco (vazio ou cheio).
        {
            OnboardingTour::Step s;
            s.title = tr("Elenco");
            s.text = [this, script]() {
                if (m_tracksData.chars.isEmpty())
                    return script
                        ? tr("Aqui embaixo fica o <b>Elenco</b>: uma faixa pra cada personagem, com um ponto em cada "
                             "sequência em que ele aparece. Serve pra ver de relance quem some da história e por quanto "
                             "tempo. Está vazio porque ainda não tem ficha de personagem com nome no texto. Pra encher, crie "
                             "as fichas na gaveta de <b>Personagens</b>, com o nome que o personagem tem no texto: a "
                             "Timeline procura esse nome nas sequências sozinha.")
                        : tr("Aqui embaixo fica o <b>Elenco</b>: uma faixa pra cada personagem, com um ponto em cada "
                             "capítulo em que ele aparece. Serve pra ver de relance quem some da história e por quanto "
                             "tempo. Está vazio porque ainda não tem ficha de personagem com nome no texto. Pra encher, crie "
                             "as fichas na gaveta de <b>Personagens</b>, com o nome que o personagem tem no texto: a "
                             "Timeline procura esse nome nos capítulos sozinha.");
                return script
                    ? tr("O <b>Elenco</b>: uma faixa pra cada personagem que tem ficha na gaveta de Personagens, com um "
                         "ponto em cada sequência em que ele aparece. A Timeline acha sozinha, procurando no texto o nome "
                         "e os apelidos da ficha. Um buraco comprido na faixa é um personagem que sumiu; passe o mouse e "
                         "ela diz por quantas sequências. Clique num nome pra destacar só as sequências dele.")
                    : tr("O <b>Elenco</b>: uma faixa pra cada personagem que tem ficha na gaveta de Personagens, com um "
                         "ponto em cada capítulo em que ele aparece. A Timeline acha sozinha, procurando no texto o nome "
                         "e os apelidos da ficha. Um buraco comprido na faixa é um personagem que sumiu; passe o mouse e "
                         "ela diz por quantos capítulos. Clique num nome pra destacar só os capítulos dele.");
            };
            s.target = [this]() {
                return m_tracksData.chars.isEmpty() ? tipFromTracks(m_tracks->tipCastHeader())
                                                    : tipFromTracks(m_tracks->tipCastGutter());
            };
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 7. Pontos, Títulos e Resumos.
        {
            OnboardingTour::Step s;
            s.title = tr("Pontos, Títulos e Resumos");
            s.text = [this, script]() {
                return script
                    ? tr("Muda quanto aparece em cada bolinha. <b>Pontos</b>: só as bolinhas, pra ver o roteiro inteiro de "
                         "uma vez. <b>Títulos</b>: o nome das sequências. <b>Resumos</b>: o resumo que você escreveu no "
                         "Preencher, pra ler a história pela Timeline. Também dá pra trocar com Ctrl + a rodinha do mouse.")
                    : tr("Muda quanto aparece em cada bolinha. <b>Pontos</b>: só as bolinhas, pra ver o livro inteiro de "
                         "uma vez. <b>Títulos</b>: o nome dos capítulos. <b>Resumos</b>: o resumo que você escreveu no "
                         "Preencher, pra ler a história pela Timeline. Também dá pra trocar com Ctrl + a rodinha do mouse.");
            };
            s.target = [this]() { return grow(tipRect({ m_densityBox }), 4, 2); };
            s.enter = tracks;
            steps << s; tags << QString();
        }
        // 8. O Preencher, se ainda tiver capítulo sem data.
        steps << fillStep(0, false); tags << QStringLiteral("comece");
    } else if (introDue) {
        parts << QStringLiteral("intro");
        const bool empty = m_tracksData.cols.isEmpty();
        // 1. Sua linha do tempo.
        {
            OnboardingTour::Step s;
            s.title = tr("Sua linha do tempo");
            s.text = [this, script, empty]() {
                QString t = script
                    ? tr("A Linha do Tempo mostra <b>quando</b> cada parte da sua história acontece. Ela lê as suas "
                         "sequências e separa em linhas: o presente da história numa, o passado (os flashbacks) noutra, "
                         "e as tramas que correm ao mesmo tempo, cada uma na sua. Você não desenha nada: ela se monta "
                         "sozinha a partir do que você escreve.")
                    : tr("A Linha do Tempo mostra <b>quando</b> cada parte da sua história acontece. Ela lê os seus "
                         "capítulos e separa em linhas: o presente da história numa, o passado (os flashbacks) noutra, "
                         "e as tramas que correm ao mesmo tempo, cada uma na sua. Você não desenha nada: ela se monta "
                         "sozinha a partir do que você escreve.");
                if (empty)
                    t += QLatin1Char(' ') + (script
                        ? tr("Ela está vazia porque o projeto ainda não tem sequências. Crie um roteiro na gaveta de "
                             "<b>Manuscritos</b>, na barra da esquerda, e as sequências dele aparecem aqui.")
                        : tr("Ela está vazia porque o projeto ainda não tem capítulos. Crie um livro na gaveta de "
                             "<b>Manuscritos</b>, na barra da esquerda, e os capítulos dele aparecem aqui."));
                return t;
            };
            s.target = [this, boardRect, empty]() {
                if (!empty && !m_tracksData.lanes.isEmpty()) return boardRect();
                const QRect st = tipRect({ m_stack });
                return st.isNull() ? st : QRect(st.left(), st.top(), st.width(), 100).adjusted(4, 4, -4, 0);
            };
            s.enter = tracks;
            steps << s; tags << QString();
        }
        auto row0 = [this]() { return tipFromTracks(m_tracks->tipLaneRow(0)); };
        // 2. Cada capítulo é uma bolinha.
        {
            OnboardingTour::Step s;
            s.title = script ? tr("Cada sequência é uma bolinha") : tr("Cada capítulo é uma bolinha");
            s.text = [this, script]() {
                return script
                    ? tr("Cada sequência do seu roteiro virou uma bolinha, com o nome dela embaixo, na ordem do roteiro: "
                         "o número lá em cima é a sequência. As bolinhas laranja e vazadas (só o contorno) são sequências "
                         "de que a Timeline ainda não sabe <b>quando</b> acontecem na história. Sem saber, ela põe todas "
                         "na mesma linha, uma atrás da outra.")
                    : tr("Cada capítulo do seu livro virou uma bolinha, com o nome dele embaixo, na ordem do livro: o "
                         "número lá em cima é o capítulo. As bolinhas laranja e vazadas (só o contorno) são capítulos de "
                         "que a Timeline ainda não sabe <b>quando</b> acontecem na história. Sem saber, ela põe todos na "
                         "mesma linha, um atrás do outro.");
            };
            s.target = row0;
            s.enter = tracks;
            s.skip = [empty]() { return empty; };
            steps << s; tags << QString();
        }
        // 3. O que ela precisa saber.
        {
            OnboardingTour::Step s;
            s.title = tr("O que ela precisa saber");
            s.text = [this, script]() {
                return script
                    ? tr("Ela precisa de uma informação por sequência: <b>quando ela acontece dentro da história</b>. Não "
                         "é o dia em que você escreveu: é o tempo da história, como \"Dia 1\", \"Dia 2\", \"Verão de "
                         "1999\" ou \"20 anos antes\". Com isso, cada bolinha se enche e vai pra linha certa, e uma "
                         "sequência que volta no passado se separa sozinha das outras.")
                    : tr("Ela precisa de uma informação por capítulo: <b>quando ele acontece dentro da história</b>. Não "
                         "é o dia em que você escreveu: é o tempo da história, como \"Dia 1\", \"Dia 2\", \"Verão de "
                         "1999\" ou \"20 anos antes\". Com isso, cada bolinha se enche e vai pra linha certa, e um "
                         "capítulo que volta no passado se separa sozinho dos outros.");
            };
            s.target = row0;
            s.enter = tracks;
            s.skip = [empty]() { return empty; };
            steps << s; tags << QString();
        }
        // 4. Comece por aqui.
        steps << fillStep(secBar, true); tags << QStringLiteral("comece");
    }

    if (barDue) {
        parts << QStringLiteral("bar");
        // Evento.
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("Evento");
            s.text = [this, script]() {
                return script
                    ? tr("As sequências viram bolinhas sozinhas. Mas às vezes você quer marcar uma coisa que não é "
                         "sequência: uma guerra que aconteceu cem anos antes, o nascimento de alguém, uma reunião que o "
                         "público nunca vê. Isso é um <b>evento</b>. Clique aqui pra criar um: ele aparece numa linha "
                         "chamada <b>Soltos</b>, e você arrasta pra linha certa. Também dá pra criar pelo editor "
                         "(selecione um trecho e escolha <b>Criar evento da linha do tempo</b> no "
                         "menu que aparece) e por um card da Lousa.")
                    : tr("Os capítulos viram bolinhas sozinhos. Mas às vezes você quer marcar uma coisa que não é "
                         "capítulo: uma guerra que aconteceu cem anos antes, o nascimento de alguém, uma reunião que o "
                         "leitor nunca vê. Isso é um <b>evento</b>. Clique aqui pra criar um: ele aparece numa linha "
                         "chamada <b>Soltos</b>, e você arrasta pra linha certa. Também dá pra criar pelo editor "
                         "(selecione um trecho e escolha <b>Criar evento da linha do tempo</b> no "
                         "menu que aparece) e por um card da Lousa.");
            };
            s.target = [this]() { return grow(tipRect({ m_addBtn }), 4, 4); };
            s.enter = unbraid;
            steps << s; tags << QString();
        }
        // Trilhos e Trança: com datas, o balão mostra a Trança de verdade.
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("Trilhos e Trança");
            s.text = [this, script]() {
                return script
                    ? tr("Dois jeitos de ver a mesma história. <b>Trilhos</b>: as linhas uma embaixo da outra, com as "
                         "sequências na ordem do roteiro. <b>Trança</b>: em cima, a ordem em que o público assiste; "
                         "embaixo, a ordem em que as coisas acontecem; e um fio ligando cada sequência aos dois lugares. "
                         "Fio que cruza pra trás é um flashback, e fios que caem no mesmo ponto acontecem no mesmo dia.")
                    : tr("Dois jeitos de ver a mesma história. <b>Trilhos</b>: as linhas uma embaixo da outra, com os "
                         "capítulos na ordem do livro. <b>Trança</b>: em cima, a ordem em que o leitor lê; embaixo, a "
                         "ordem em que as coisas acontecem; e um fio ligando cada capítulo aos dois lugares. Fio que "
                         "cruza pra trás é um flashback, e fios que caem no mesmo ponto acontecem no mesmo dia.");
            };
            s.target = [this]() { return grow(tipRect({ m_segTracks, m_segBraid }), 6, 6); };
            s.enter = [this, ready]() {
                if (ready && m_newMode != NewMode::Braid) {
                    selectEvent(QString());
                    setNewMode(NewMode::Braid);
                    m_tipBraided = true;
                }
            };
            steps << s; tags << QString();
        }
        // Buscar e filtrar.
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("Buscar e filtrar");
            s.text = [this, script]() {
                return script
                    ? tr("A <b>lupa</b> procura uma sequência ou evento pelo nome. <b>Personagem</b> mostra só as "
                         "sequências em que aquele personagem aparece, e <b>Lugar</b>, o que aconteceu num território do "
                         "seu mapa. O resto fica apagadinho, sem sumir, pra você não perder a noção do todo. Pra desligar "
                         "um filtro, clique no × dele.")
                    : tr("A <b>lupa</b> procura um capítulo ou evento pelo nome. <b>Personagem</b> mostra só os capítulos "
                         "em que aquele personagem aparece, e <b>Lugar</b>, o que aconteceu num território do seu mapa. O "
                         "resto fica apagadinho, sem sumir, pra você não perder a noção do todo. Pra desligar um filtro, "
                         "clique no × dele.");
            };
            s.target = [this]() { return grow(tipRect({ m_searchBox, m_chipChar, m_chipPlace }), 4, 4); };
            s.enter = unbraid;
            steps << s; tags << QString();
        }
        // O ⋯ (no fim de tudo; sem datas, promete as dicas do quadro).
        {
            OnboardingTour::Step s;
            s.section = secBar;
            s.title = tr("No ⋯");
            s.text = [this, script, ready]() {
                QString t = tr("Mais opções. <b>Preencher datas e resumos</b> abre o mesmo Preencher do botão lá de baixo. "
                               "<b>Nova linha manual</b> cria uma linha que você mesmo controla, pra separar uma subtrama "
                               "do seu jeito. <b>Ramificações</b> e <b>Espiral</b> são outros dois jeitos de desenhar a "
                               "mesma história, e <b>UI Legado</b> traz de volta a Timeline antiga. E não precisa salvar "
                               "nada: tudo aqui se salva sozinho.");
                if (!ready)
                    t += QLatin1Char(' ') + (script
                        ? tr("Quando o roteiro tiver sequências com data, a Timeline volta com as dicas do quadro.")
                        : tr("Quando o livro tiver capítulos com data, a Timeline volta com as dicas do quadro."));
                return t;
            };
            s.target = [this]() { return grow(tipRect({ m_moreBtn }), 4, 4); };
            s.enter = unbraid;
            steps << s; tags << QString();
        }
    }

    // Cada balão diz em que ponto as dicas estão (o do Preencher emenda nas dicas dele).
    for (int i = 0; i < steps.size(); ++i) {
        auto prev = steps[i].enter;
        const QString tag = tags.value(i);
        steps[i].enter = [this, prev, tag]() {
            m_tipsStepTag = tag;
            if (prev) prev();
        };
    }

    m_tipsInFill = false;
    m_tipsStepTag.clear();
    m_tipsShownParts = parts;
    m_tips = new OnboardingTour(this, sections, steps, QString());
    m_tips->setCardWidth(kTipCardWidth);
    m_tips->setHelpTopic(QStringLiteral("funcao-timeline"));
    m_tips->setSkipTip(tr("Fecha as dicas da Linha do Tempo."));
    m_tips->setEscBusy([this]() {
        // O Esc é da Timeline enquanto ela tiver o que fechar: o painel do lado,
        // o Preencher ou a busca aberta.
        return !m_sel.isEmpty() || fillOpen() || (m_searchEdit && m_searchEdit->hasFocus());
    });
    connect(m_tips, &OnboardingTour::finished, this, [this, parts](bool completed) {
        if (m_tipBraided && m_newMode == NewMode::Braid) setNewMode(NewMode::Tracks);
        m_tipBraided = false;
        m_tipsStepTag.clear();
        if (!tipsSeen) return;
        if (!completed) {
            // Pulou: nada da Timeline volta.
            for (const char* k : { "timelineIntro", "timeline", "timelineBoard", "timelineFill" })
                tipsSeen(QString::fromLatin1(k));
            return;
        }
        // Chegou no fim: valem as partes mostradas.
        if (parts.contains(QLatin1String("intro"))) tipsSeen(QStringLiteral("timelineIntro"));
        if (parts.contains(QLatin1String("bar"))) tipsSeen(QStringLiteral("timeline"));
        if (parts.contains(QLatin1String("board"))) tipsSeen(QStringLiteral("timelineBoard"));
    });
    m_tips->startTour();
}
