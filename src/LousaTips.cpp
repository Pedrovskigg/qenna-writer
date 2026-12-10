// Dicas da Lousa (07/12/2026, Tutorial Lab 3, LRknyoopeDsUu5cjuR85DB, aprovado
// pelo Pe). Na primeira vez que a Lousa abre, balões curtinhos mostram o quadro,
// a barra de baixo, a barra do card, o desenho, o que vem do projeto, áreas e
// ligações, as várias lousas e a colinha. Mesmo motor do passeio das barras
// (OnboardingTour), hospedado na janela da Lousa.
#include "LousaPanel.h"

#include "CardItem.h"
#include "LousaActionBar.h"
#include "LousaDock.h"
#include "LousaExtras.h"
#include "LousaScene.h"
#include "LousaView.h"
#include "OnboardingTour.h"
#include "ProjectModel.h"

#include <QFrame>
#include <QHideEvent>
#include <QPushButton>
#include <QToolButton>

#include <memory>

QRect LousaPanel::tipDockRect(const QStringList& kinds) const
{
    if (!m_dock || !m_dock->isVisible()) return QRect();
    QRect r;
    for (const QString& k : kinds) {
        const QRect g = m_dock->toolGlobalRect(k);
        if (g.isEmpty()) continue;
        r = r.united(QRect(mapFromGlobal(g.topLeft()), g.size()));
    }
    return r;
}

QRect LousaPanel::tipActionRect(const QStringList& ids) const
{
    if (!m_actionBar || !m_actionBar->isVisible()) return QRect();
    QRect r;
    for (QToolButton* b : m_actionBar->findChildren<QToolButton*>()) {
        if (!b->isVisible() || !ids.contains(b->property("lousaId").toString())) continue;
        r = r.united(QRect(b->mapTo(this, QPoint(0, 0)), b->size()));
    }
    return r;
}

bool LousaPanel::tipEscHasJob() const
{
    // O mesmo que o Esc da Lousa faz (keyPressEvent): enquanto ele tiver o que
    // cancelar, o Esc é dela e não fecha as dicas.
    if (m_cheat && m_cheat->isVisible()) return true;
    if (m_search && m_search->isVisible()) return true;
    if (!m_cutCardId.isEmpty() || m_mapOpen) return true;
    if (m_view && (m_view->isInkMode() || m_view->isPlanMode() || m_view->isConnectMode())) return true;
    // Seleção da Lousa é própria (card, linha, área, traço), não a do Qt.
    return m_scene && (!m_scene->selectedCardItems().isEmpty() || !m_scene->selectedConnectionId().isEmpty()
                       || !m_scene->selectedZoneId().isEmpty() || !m_scene->selectedInkId().isEmpty());
}

bool LousaPanel::tipsRunning() const
{
    return m_tips && m_tips->inTour();
}

void LousaPanel::startTips()
{
    if (m_tips || !isVisible() || !m_scene) return;
    const bool script = m_projectModel && m_projectModel->isScreenplay();
    QList<OnboardingTour::Step> steps;

    // 1. O quadro: só com a lousa vazia (é o vazio e o modelo que ele aponta).
    if (m_emptyStateBox && m_emptyStateBox->isVisible()) {
        OnboardingTour::Step s;
        s.title = tr("Seu quadro");
        s.text = [this]() {
            return tr("Aqui cabe o que você quiser da história: personagens, ideias, o arco inteiro. Dois cliques no "
                      "fundo escrevem ali mesmo. Sem saber por onde começar? <b>Ou comece com um modelo</b> traz um "
                      "Mapa de Personagens, um Arco da História ou uma Construção de Mundo prontos pra mexer.");
        };
        s.target = [this]() {
            return (m_emptyStateBox && m_emptyStateBox->isVisible())
                ? QRect(m_emptyStateBox->pos(), m_emptyStateBox->size()) : QRect();
        };
        steps << s;
    }

    // 2. Pôr no quadro: pede um post-it (conta os que existem ao entrar no passo).
    {
        auto base = std::make_shared<int>(0);
        auto notes = [this]() {
            int n = 0;
            for (CardItem* c : m_scene->cardItems())
                if (c->cardData().type == QStringLiteral("note")) ++n;
            return n;
        };
        OnboardingTour::Step s;
        s.title = tr("Pôr no quadro");
        s.text = [this]() {
            return tr("<b>Post-it</b>, <b>Comentário</b>, <b>Texto</b>, <b>Símbolo</b>, <b>Imagem</b> e <b>Adesivo</b>. "
                      "Clique e ele aparece no meio do quadro.");
        };
        s.target = [this]() {
            return tipDockRect({ QStringLiteral("postit"), QStringLiteral("comment"), QStringLiteral("text"),
                                 QStringLiteral("symbol"), QStringLiteral("image"), QStringLiteral("sticker") });
        };
        s.todo = tr("Ponha um post-it.");
        s.did = [this]() { return tr("Isso. Lá está ele."); };
        s.enter = [base, notes]() { *base = notes(); };
        s.poll = [base, notes]() { return notes() > *base; };
        steps << s;
    }

    // 3 e 4. A barra do card: só com um card marcado (senão ela nem existe).
    auto noCard = [this]() {
        return !m_actionBar || !m_actionBar->isVisible() || m_scene->selectedCardItems().isEmpty();
    };
    {
        OnboardingTour::Step s;
        s.title = tr("Cada card, a sua barra");
        s.text = [this]() {
            return tr("Clique num card e a barra dele aparece em cima: a <b>cor</b>, o <b>Estilo</b> (formato, presilha "
                      "e borda), e virar <b>Documento</b> ou <b>Evento</b> na Timeline.");
        };
        s.target = [this]() {
            return (m_actionBar && m_actionBar->isVisible()) ? QRect(m_actionBar->pos(), m_actionBar->size()) : QRect();
        };
        s.skip = noCard;
        steps << s;
    }
    {
        OnboardingTour::Step s;
        s.title = tr("Nada se perde");
        s.text = [this]() {
            return tr("<b>Guardar</b> (Delete) tira o card do quadro e leva pros <b>Guardados</b>, lá no canto de baixo. "
                      "A lixeira apaga de vez, mas Ctrl+Z ainda traz de volta enquanto a lousa estiver aberta.");
        };
        s.target = [this]() { return tipActionRect({ QStringLiteral("stash"), QStringLiteral("delete") }); };
        s.skip = [this, noCard]() {
            return noCard() || tipActionRect({ QStringLiteral("stash"), QStringLiteral("delete") }).isEmpty();
        };
        steps << s;
    }

    // 5. Desenhar.
    {
        OnboardingTour::Step s;
        s.title = tr("Desenhar");
        s.text = [this]() {
            return tr("<b>Caneta</b> risca direto no quadro (Esc sai). <b>Esboço</b> abre uma folha pra desenhar com "
                      "pincel, e o desenho pode virar a foto de um personagem.");
        };
        s.target = [this]() { return tipDockRect({ QStringLiteral("pen"), QStringLiteral("sketch") }); };
        steps << s;
    }

    // 6. O que vem do projeto.
    {
        OnboardingTour::Step s;
        s.title = tr("Do seu projeto");
        s.text = [this, script]() {
            if (script)
                return tr("<b>Personagem</b> e <b>Documento</b> trazem o que já existe nas gavetas e no roteiro. Dois "
                          "cliques no personagem viram a ficha; no documento, abrem ele no editor.");
            return tr("<b>Personagem</b> e <b>Documento</b> trazem o que já existe nas gavetas e no manuscrito. Dois "
                      "cliques no personagem viram a ficha; no documento, abrem ele no editor.");
        };
        s.target = [this]() { return tipDockRect({ QStringLiteral("character"), QStringLiteral("doc") }); };
        steps << s;
    }

    // 7. Áreas e ligações.
    {
        OnboardingTour::Step s;
        s.title = tr("Juntar e ligar");
        s.text = [this]() {
            return tr("<b>Área</b>: arraste no quadro pra juntar cards, e uma área pode virar gaveta. <b>Ligar</b>: "
                      "clique num card e depois no outro, ou arraste o alfinete de um até o outro. Dois cliques na "
                      "linha dão nome à ligação.");
        };
        s.target = [this]() { return tipDockRect({ QStringLiteral("area"), QStringLiteral("connect") }); };
        steps << s;
    }

    // 8. Várias lousas.
    {
        OnboardingTour::Step s;
        s.title = tr("Várias lousas");
        s.text = [this]() {
            return tr("Clique no nome pra trocar de lousa, criar uma nova ou renomear. Do lado, desfazer e refazer.");
        };
        s.target = [this]() {
            return (m_leftBar && m_leftBar->isVisible()) ? QRect(m_leftBar->pos(), m_leftBar->size()) : QRect();
        };
        steps << s;
    }

    // 9. Ver tudo e a colinha.
    {
        OnboardingTour::Step s;
        s.title = tr("Ver tudo e a colinha");
        s.text = [this]() {
            return tr("Zoom e <b>Ver tudo</b> (Ctrl+0), <b>Fundo e cards</b> e <b>Exportar como imagem</b>. O <b>?</b> "
                      "abre todos os atalhos da Lousa. E não precisa salvar: tudo se salva sozinho.");
        };
        s.target = [this]() {
            return (m_rightBar && m_rightBar->isVisible()) ? QRect(m_rightBar->pos(), m_rightBar->size()) : QRect();
        };
        steps << s;
    }

    m_tips = new OnboardingTour(this, { tr("Lousa") }, steps, QString());
    m_tips->setHelpTopic(QStringLiteral("lousa"));
    m_tips->setSkipTip(tr("Fecha as dicas da Lousa."));
    m_tips->setEscBusy([this]() { return tipEscHasJob(); });
    connect(m_tips, &OnboardingTour::finished, this, &LousaPanel::tipsFinished);
    m_tips->startTour();
}

void LousaPanel::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    // Fechou a Lousa no meio das dicas: elas saem junto, sem contar como vistas
    // (voltam na próxima vez). Minimizar não conta.
    if (!event->spontaneous() && m_tips) delete m_tips.data();
}
