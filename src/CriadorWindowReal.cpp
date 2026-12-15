// O Mundo real no Criador de Mundos (14/12/2026, Lab "Mundo real no Criador", slug 029cb6b7).
// Com o mapa ativo sendo a Terra de verdade:
//   - o minimapa é ela (CriadorMap → real::Panel no modo Mini) e a Mesa do cartógrafo ganha as ferramentas
//     de trazer, desenhar, marcar e renomear (modo Desk); a ficha do Criador é o dossiê;
//   - a lista dos Lugares se divide em "Do mundo real" e "Inventados", com a amostra da cor de cada um;
//   - a ficha mostra o nome real guardado embaixo do nome da história ("voltar ao nome real") e o que o
//     mapa sabe do lugar (Do mundo real / Descoberto pelo mapa);
//   - "+ Novo" nos Lugares pergunta como o lugar entra (trazer, desenhar, marcar ou só a ficha).

#include "CriadorMap.h"
#include "CriadorWindow.h"
#include "RealNewMap.h"
#include "RealPanel.h"
#include "RealWorld.h"
#include "TerritorioStore.h"
#include "Theme.h"
#include "carto/CartoIcons.h"
#include "carto/CartoPanel.h"
#include "carto/CartoStore.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QVBoxLayout>

using K = WorldStore::Kind;

namespace {
const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }
}

bool CriadorWindow::realMode() const { return m_map && m_map->isReal(); }

const real::Item* CriadorWindow::realItem(const QString& placeId) const
{
    const real::Panel* rp = m_map ? m_map->realPanel() : nullptr;
    if (!rp || placeId.isEmpty()) return nullptr;
    const real::Item* it = rp->doc().itemOfPlace(placeId);
    return it && rp->live(*it) ? it : nullptr;
}

// a amostra da lista (Lab): o quadradinho na cor do lugar, com o desenho do tipo dentro
QPixmap CriadorWindow::realSwatch(const real::Item& it, int px) const
{
    const qreal dpr = devicePixelRatioF();
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QColor bg = it.color;
    bg.setAlphaF(0.2f);
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(0, 0, px, px), 7, 7);
    const QString ico = it.isReal() ? (it.kind == QLatin1String("city") ? QStringLiteral("house") : QStringLiteral("globe"))
                                    : it.kind == QLatin1String("terr") ? QStringLiteral("area") : QStringLiteral("flag");
    const int ip = px / 2;
    p.drawPixmap(QPointF((px - ip) / 2.0, (px - ip) / 2.0), carto::icon(ico, it.color, it.color, ip).pixmap(QSize(ip, ip)));
    return pm;
}

// Embaixo do nome: o nome real guardado (e a volta pra ele) ou o aviso de que é o mesmo
QWidget* CriadorWindow::buildRealName(const WorldCatalog::Entry& e)
{
    const real::Item* it = e.kind == K::Place ? realItem(e.id) : nullptr;
    if (!it || !it->isReal()) return nullptr;
    const bool renamed = e.name.trimmed() != it->realName;
    QString text = renamed ? tr("Nome real: %1 · <a href=\"reset\">voltar ao nome real</a>").arg(it->realName.toHtmlEscaped())
                           : tr("Mesmo nome do mundo real. Mude se a história pedir.");
    text.replace(QStringLiteral("<a href=\"reset\">"), QStringLiteral("<a href=\"reset\" style=\"color:%1; text-decoration:none;\">").arg(th().accentDefault));
    auto* l = new QLabel(text);
    l->setObjectName(QStringLiteral("crRealName"));
    l->setTextFormat(Qt::RichText);
    l->setStyleSheet(QStringLiteral("QLabel#crRealName{color:%1;font-size:12.5px;background:transparent;}").arg(th().textMuted));
    const QString id = e.id, real = it->realName;
    connect(l, &QLabel::linkActivated, this, [this, id, real]() {
        if (auto* p = m_catalog.sources().places) p->updateTerritorio(id, real);
        flash(tr("Voltou ao nome real."));
    });
    return l;
}

// O que o mapa sabe do lugar: os fatos do mundo real ou o que ele descobriu sobre o inventado
QWidget* CriadorWindow::buildRealFacts(const WorldCatalog::Entry& e)
{
    const real::Item* it = e.kind == K::Place ? realItem(e.id) : nullptr;
    if (!it) return nullptr;
    const real::Panel* rp = m_map->realPanel();
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crSection"));
    auto* sv = new QVBoxLayout(sec);
    sv->setContentsMargins(0, 10, 0, 6);
    sv->setSpacing(4);
    auto* head = new QWidget(sec);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(6);
    const QColor col = it->isReal() ? tc(Theme::accentInfo()) : tc(th().accentDefault);
    if (it->isReal()) {
        auto* globe = new QLabel(head);
        globe->setPixmap(carto::icon(QStringLiteral("globe"), col, col, 13).pixmap(QSize(13, 13)));
        hl->addWidget(globe, 0, Qt::AlignBottom);
    }
    auto* title = new QLabel(it->isReal() ? tr("Do mundo real") : tr("Descoberto pelo mapa"), head);
    title->setObjectName(QStringLiteral("crSecTitle"));
    title->setStyleSheet(QStringLiteral("color:%1;").arg(col.name()));
    hl->addWidget(title);
    hl->addStretch(1);
    sv->addWidget(head);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(4);
    grid->setColumnMinimumWidth(0, 118);
    grid->setColumnStretch(1, 1);
    int row = 0;
    const auto facts = real::Facts::of(*it, rp->doc(), [rp](const real::Item& o) { return rp->live(o) ? rp->storyName(o) : QString(); });
    for (const real::Fact& f : facts) {
        auto* l = new QLabel(f.label, sec);
        l->setObjectName(QStringLiteral("crFieldLabel"));
        QString v = f.value.toHtmlEscaped();
        if (!f.small.isEmpty()) v += QStringLiteral(" <span style=\"color:%1;font-size:12px;\">%2</span>").arg(th().textMuted, f.small.toHtmlEscaped());
        auto* val = new QLabel(v, sec);
        val->setTextFormat(Qt::RichText);
        val->setWordWrap(true);
        val->setStyleSheet(QStringLiteral("color:%1;font-size:14px;padding-top:5px;background:transparent;").arg(th().textPrimary));
        grid->addWidget(l, row, 0, Qt::AlignTop);
        grid->addWidget(val, row, 1);
        ++row;
    }
    sv->addLayout(grid);
    // tirar do mapa: o lugar sai do mundo real, a ficha fica (com tudo o que foi escrito)
    auto* acts = new QWidget(sec);
    auto* al = new QHBoxLayout(acts);
    al->setContentsMargins(0, 4, 0, 0);
    al->setSpacing(14);
    auto* out = new QToolButton(acts);
    out->setObjectName(QStringLiteral("crAdd"));
    out->setText(tr("tirar do mapa"));
    out->setToolTip(tr("O lugar sai do mapa. A ficha continua aqui, com tudo o que foi escrito."));
    out->setCursor(Qt::PointingHandCursor);
    const QString id = e.id;
    connect(out, &QToolButton::clicked, this, [this, id]() {
        if (auto* p = m_map ? m_map->realPanel() : nullptr) {
            p->removePlace(id);
            flash(tr("Saiu do mapa. A ficha continua aqui."));
        }
    });
    al->addWidget(out);
    al->addStretch(1);
    sv->addWidget(acts);
    return sec;
}

// a Mesa do cartógrafo com uma ferramenta do mundo real na mão
void CriadorWindow::realTool(const QString& tool)
{
    if (!realMode()) return;
    setView(QStringLiteral("mapa"));
    if (auto* p = m_map->realPanel()) p->setTool(tool);
}

// "+ Novo" nos Lugares, com a Terra de verdade: como o lugar entra no mundo
void CriadorWindow::realNewMenu()
{
    QMenu menu(this);
    menu.addAction(tr("Trazer um lugar real do mapa"), this, [this]() { realTool(QStringLiteral("bring")); });
    menu.addAction(tr("Desenhar um território no mapa"), this, [this]() { realTool(QStringLiteral("draw")); });
    menu.addAction(tr("Marcar um lugar inventado no mapa"), this, [this]() { realTool(QStringLiteral("mark")); });
    menu.addSeparator();
    menu.addAction(tr("Só a ficha, fora do mapa"), this, [this]() { createPlain(); });
    menu.exec(m_newBtn->mapToGlobal(QPoint(0, m_newBtn->height() + 2)));
}

// Novo mapa › Mundo real, sem sair do Criador (a galáxia também nasce aqui)
void CriadorWindow::newRealMap()
{
    if (m_catalog.sources().root.isEmpty()) return;
    if (!m_newReal) {
        m_newReal = new real::NewRealMap(this);
        m_newReal->dismissed = [this]() { setFocus(); };
        m_newReal->wantFantasy = [this]() { m_newReal->hide(); emit newEarthMapRequested(); };
        m_newReal->wantGalaxy = [this]() { m_newReal->hide(); newMapWindow(); };
        m_newReal->accepted = [this](const real::Scope& scope, const QString& name) {
            flushGalaxy();
            carto::Store st;
            st.setProjectRoot(m_catalog.sources().root);
            st.loadManifest();
            const QString before = st.activeId();
            const carto::MapMeta m = st.createMap(name, QStringLiteral("real"));
            real::Doc d;
            d.scope = scope;
            if (!d.save(st.absolutePath(m.id))) {
                st.removeMap(m.id);
                if (st.indexOf(before) >= 0) st.setActiveId(before);
                flash(tr("Não deu pra gravar o mapa novo na pasta do projeto."));
                return;
            }
            mapListChanged();
        };
    }
    m_newReal->setStyleSheet(carto::Panel::chromeQss());
    m_newReal->open(false);
}
