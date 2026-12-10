// Dicas do Mapa (08/12/2026, Tutorial Lab 4, VKtaxV5FBZ5FvehFVV4XBx, aprovado
// pelo Pe). Na primeira vez que o editor do Mapa abre com um mundo na tela,
// balões curtinhos mostram o anel, o relevo, o tamanho e a força, os biomas, as
// vistas, territórios, construir, nomes e a coluna do lado. Cada balão abre a
// ferramenta dele (pelo mesmo caminho do anel), pra pessoa ver o cartão de
// verdade enquanto lê; no fim, volta pra Mover. Mesmo motor do passeio das
// barras e das dicas da Lousa (OnboardingTour), hospedado na janela do Mapa.
#include "CartoPanel.h"

#include "CartoAstrolabe.h"
#include "CartoBuild.h"
#include "CartoRing.h"
#include "../OnboardingTour.h"

#include <QFrame>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSlider>
#include <QTimer>
#include <QToolButton>

namespace carto {

QRect Panel::tipRect(const QList<QWidget*>& ws) const
{
    QRect r;
    for (QWidget* w : ws) {
        if (!w || !w->isVisible()) continue;
        r = r.united(QRect(w->mapTo(this, QPoint(0, 0)), w->size()));
    }
    return r;
}

bool Panel::tipsEscHasJob() const
{
    // O Esc é do Mapa enquanto ele tiver o que fechar (o anel, os ajustes, a
    // régua, um nome ou uma construção marcada). A ferramenta aberta não conta:
    // ela é a do balão.
    if (m_titleEdit && m_titleEdit->isVisible()) return true;
    if ((m_newMap && m_newMap->isVisible()) || (m_ring && m_ring->isVisible())) return true;
    if ((m_settings && m_settings->isVisible()) || (m_export && m_export->isVisible())) return true;
    if (!m_canvas) return false;
    return m_canvas->hasRuler() || !m_canvas->selName().isEmpty() || !m_canvas->selArt().isEmpty();
}

bool Panel::tipsRunning() const
{
    return m_tips && m_tips->inTour();
}

void Panel::maybeStartTips()
{
    // Um respiro pro mundo aparecer (e pra janela de Novo mapa terminar de sair).
    QTimer::singleShot(450, this, [this]() {
        if (tipsDue && tipsDue()) startTips();
    });
}

void Panel::startTips()
{
    if (m_tips || !isVisible() || !m_canvas || !m_hasWorld || m_galaxyOpen) return;
    if (m_newMap && m_newMap->isVisible()) return;   // o primeiro mapa: espera a janela de Novo mapa
    const bool cartelaUi = m_ui == QLatin1String("cartela");
    // Num mapa feito de imagem o terreno é a imagem: Área, Pincel e Clima ficam desligados.
    auto image = [this]() { return m_hasWorld && isImageWorld(m_doc.world); };
    // Abre a ferramenta do balão como o atalho do teclado abre (a doca no lugar dela).
    auto open = [this](const QString& id) {
        return [this, id]() {
            if (m_ring) m_ring->hide();
            if (m_tool == id && !(id == QLatin1String("brush") && m_canvas->showClimate())) return;
            pickTool(id, QPoint());
            m_dockFromRing = false;
            placeDock();
        };
    };
    auto dock = [this]() { return (m_dock && m_dock->isVisible()) ? QRect(m_dock->pos(), m_dock->size()) : QRect(); };
    QList<OnboardingTour::Step> steps;

    // 1. O anel.
    {
        OnboardingTour::Step s;
        s.title = tr("O anel de ferramentas");
        s.text = [this, cartelaUi, image]() {
            if (image())
                return tr("Botão direito no mapa abre o anel. Nele moram <b>Territórios</b>, <b>Construir</b>, <b>Nomes</b>, "
                          "<b>Explorar</b> e <b>Gerar</b>. Neste mapa o terreno é a imagem, então Área, Pincel e Clima "
                          "ficam desligados.");
            if (cartelaUi)
                return tr("Botão direito no mapa abre o anel. Nele moram <b>Pincel</b>, <b>Clima</b>, <b>Área</b>, "
                          "<b>Territórios</b>, <b>Construir</b>, <b>Nomes</b>, <b>Explorar</b> e <b>Gerar</b>. Mover, "
                          "Área, Pincel e Clima também ficam aqui na barra.");
            return tr("Botão direito no mapa abre o anel, e este botão também. Nele moram <b>Pincel</b>, <b>Clima</b>, "
                      "<b>Área</b>, <b>Territórios</b>, <b>Construir</b>, <b>Nomes</b>, <b>Explorar</b> e <b>Gerar</b>. "
                      "Com o botão direito arrastado, o mapa gira e inclina.");
        };
        s.target = [this, cartelaUi]() {
            if (cartelaUi)
                return tipRect({ m_cbarBtns.value(QStringLiteral("pan")), m_cbarBtns.value(QStringLiteral("area")),
                                 m_cbarBtns.value(QStringLiteral("brush")), m_cbarBtns.value(QStringLiteral("climate")) });
            return tipRect({ m_toolPill });
        };
        s.todo = tr("Abra o anel: botão direito no mapa.");
        s.did = [this]() { return tr("Isso. Escolha uma ferramenta nele."); };
        s.poll = [this]() { return m_ring && m_ring->isVisible(); };
        steps << s;
    }

    // 2. Relevo.
    {
        OnboardingTour::Step s;
        s.title = tr("Relevo");
        s.text = [this]() {
            return tr("<b>Terra</b> cria chão, <b>Mar</b> afunda, <b>Montanha</b> levanta serra, <b>Suavizar</b> aplaina "
                      "e <b>Rio</b> cava o leito. Shift inverte: Terra vira Mar, Montanha vira erosão. Pra desenhar, o "
                      "mapa passa sozinho pra vista Terreno.");
        };
        s.target = [this]() {
            return tipRect({ m_brushBtns.value(int(Brush::Land)), m_brushBtns.value(int(Brush::Sea)),
                             m_brushBtns.value(int(Brush::Mountain)), m_brushBtns.value(int(Brush::Smooth)),
                             m_brushBtns.value(int(Brush::River)) }).adjusted(-6, -24, 6, 6);
        };
        s.enter = open(QStringLiteral("brush"));
        s.skip = image;
        steps << s;
    }

    // 3. Tamanho e força.
    {
        OnboardingTour::Step s;
        s.title = tr("Tamanho e força");
        s.text = [this]() {
            return tr("<b>[</b> e <b>]</b> mudam o tamanho do pincel. A força é o quanto cada passada mexe: baixa pra "
                      "retocar, alta pra esculpir.");
        };
        s.target = [this]() {
            return tipRect({ m_sizeSlider, m_sizeValue, m_strSlider, m_strValue }).adjusted(-6, -24, 6, 6);
        };
        s.enter = open(QStringLiteral("brush"));
        s.skip = image;
        steps << s;
    }

    // 4. Biomas.
    {
        OnboardingTour::Step s;
        s.title = tr("Biomas");
        s.text = [this]() {
            return tr("O <b>Clima</b> pinta o que a terra vira: <b>Úmido</b>, <b>Seco</b> e <b>Frio</b>, até no mar. "
                      "Enquanto você pinta, o mapa vira o mapa de clima, e a legenda diz o que é cada cor. Terra bem "
                      "baixa e úmida em clima quente vira pântano.");
        };
        s.target = dock;
        s.enter = open(QStringLiteral("climate"));
        s.skip = image;
        steps << s;
    }

    // 5. As vistas: o Astrolábio (ou o cartão das vistas, no modo Cartela).
    {
        OnboardingTour::Step s;
        s.title = cartelaUi ? tr("Vistas") : tr("Vistas e o Astrolábio");
        s.text = [this, cartelaUi]() {
            if (cartelaUi)
                return tr("<b>Completo</b> mostra tudo, <b>Terreno</b> é a vista de desenhar, ao lado fica o <b>Atlas</b>, "
                          "e o botão de arte abre Tinta, Pergaminho, Carta náutica e outras. <b>Inclinação</b> deita o "
                          "mapa e <b>Hora</b> muda a luz do dia.");
            return tr("<b>Completo</b> mostra tudo, <b>Terreno</b> é a vista de desenhar, ao lado fica o <b>Atlas</b>, e "
                      "embaixo a vista de arte (Tinta, Pergaminho, Carta náutica e outras). Arraste no meio pra girar, "
                      "o arco da direita inclina e o sol na borda muda a hora.");
        };
        s.target = [this, cartelaUi]() { return tipRect({ cartelaUi ? m_cview : static_cast<QWidget*>(m_astro) }); };
        s.enter = open(QStringLiteral("pan"));
        steps << s;
    }

    // 6. Territórios.
    {
        OnboardingTour::Step s;
        s.title = tr("Territórios");
        s.text = [this]() {
            return tr("<b>+ Novo território</b> cria um reino. <b>Semear</b>: clique no mapa e ele cresce pelo terreno, "
                      "seguindo serra, vale e costa. <b>Pintar</b> dá mais área pra ele, e <b>Neutro</b> pinta terra sem "
                      "dono, que nenhum território atravessa.");
        };
        s.target = dock;
        s.enter = open(QStringLiteral("realm"));
        steps << s;
    }

    // 7. Construir.
    {
        OnboardingTour::Step s;
        s.title = tr("Construir");
        s.text = [this]() {
            return tr("Castelos, Únicos, Pincéis (vila, cidade, plantação, floresta, estrada), Mais, Lendas, Mar e "
                      "Monumentos. Clique no mapa pra pôr, e a bandeira do castelo pega a cor do território. A setinha "
                      "seleciona pra arrastar, girar (Q e E) ou apagar.");
        };
        s.target = [this]() { return (m_build && m_build->active()) ? m_build->geometry() : QRect(); };
        s.enter = open(QStringLiteral("build"));
        steps << s;
    }

    // 8. Nomes.
    {
        OnboardingTour::Step s;
        s.title = tr("Nomes");
        s.text = [this]() {
            return tr("Clique num nome pra editar e arraste pra mover. Clique no mapa pra pôr um nome novo; arrastando "
                      "enquanto clica, ele segue o traço do rio, da estrada ou da serra. <b>Sugerir nomes pelo relevo</b> "
                      "deixa o Qenna batizar por você.");
        };
        s.target = dock;
        s.enter = open(QStringLiteral("names"));
        steps << s;
    }

    // 9. A coluna do lado.
    {
        OnboardingTour::Step s;
        s.title = tr("Do lado");
        s.text = [this]() {
            return tr("<b>Enquadrar</b> (F), <b>Régua</b> (distância e tempo de viagem), <b>Exportar imagem</b> em PNG pro "
                      "livro, <b>Ajustes</b>, e o <b>?</b> abre o Como usar o Mapa. E não precisa salvar: tudo se salva "
                      "sozinho.");
        };
        s.target = [this]() { return tipRect({ m_fitBtn, m_rulerBtn, m_exportBtn, m_setBtn, m_helpBtn }); };
        s.enter = open(QStringLiteral("pan"));
        steps << s;
    }

    m_tips = new OnboardingTour(this, { tr("Mapa") }, steps, QString());
    m_tips->setHelpTopic(QStringLiteral("mapa"));
    m_tips->setSkipTip(tr("Fecha as dicas do Mapa."));
    m_tips->setEscBusy([this]() { return tipsEscHasJob(); });
    connect(m_tips, &OnboardingTour::finished, this, [this](bool completed) {
        // Acabou (ou pulou): a ferramenta que o balão abriu fecha, e o mapa volta pra Mover.
        if (m_tool != QLatin1String("pan") && !m_galaxyOpen) {
            pickTool(QStringLiteral("pan"), QPoint());
            m_dockFromRing = false;
        }
        emit tipsFinished(completed);
    });
    m_tips->startTour();
}

} // namespace carto
