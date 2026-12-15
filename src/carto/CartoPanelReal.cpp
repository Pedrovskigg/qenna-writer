// O Mundo real no painel do Mapa (14/12/2026): o terceiro tipo da lista de mapas, ao lado da Terra
// inventada e da Galáxia. Abre por cima de tudo, como a galáxia (real::Panel), e nasce pela janela
// Novo mapa › Mundo real (real::NewRealMap).

#include "CartoPanel.h"

#include "../RealNewMap.h"
#include "../RealPanel.h"
#include "../OnboardingTour.h"
#include "../galaxy/GalaxyNewGalaxy.h"
#include "../galaxy/GalaxyPanel.h"

#include <QDir>

namespace carto {

void Panel::buildRealHost()
{
    m_real = new ::real::Panel(this);
    m_real->hide();
    m_real->fillMapMenu = [this](QMenu& menu) { fillMapList(menu); };
    m_newReal = new ::real::NewRealMap(this);
    m_newReal->setStyleSheet(chromeQss());
    m_newReal->dismissed = [this]() { if (m_realOpen) m_real->setFocus(); else if (m_galaxyOpen) m_galaxy->setFocus(); else m_canvas->setFocus(); syncUi(); };
    m_newReal->wantFantasy = [this]() {
        m_newReal->hide();
        openNewMap(m_firstRun ? NewMap::Mode::First : NewMap::Mode::New);
    };
    m_newReal->wantGalaxy = [this]() { m_newReal->hide(); openNewGalaxy(false); };
    m_newReal->accepted = [this](const ::real::Scope& scope, const QString& name) {
        // o mapa em branco que estava de fundo da primeira janela não fica pra trás
        if (m_firstRun) {
            m_firstRun = false;
            m_saveTimer->stop();
            m_canvas->waitIdle();
            flushSaves();
            m_store.removeMap(m_mapId);
            m_hasWorld = false;
            m_mapId.clear();
        } else if (m_saveTimer->isActive()) saveNow();
        const QString before = m_mapId;
        const MapMeta m = m_store.createMap(name, QStringLiteral("real"));
        ::real::Doc d;
        d.scope = scope;
        if (!d.save(m_store.absolutePath(m.id))) {
            m_store.removeMap(m.id);
            if (m_store.indexOf(before) >= 0) m_store.setActiveId(before);
            flash(tr("Não deu pra gravar o mapa novo na pasta do projeto."));
            return;
        }
        openMap(m.id);
    };
}

bool Panel::isRealMap(const QString& id) const
{
    const int i = m_store.indexOf(id);
    return i >= 0 && m_store.maps()[i].kind == QLatin1String("real");
}

void Panel::openReal(const QString& id)
{
    if (m_saveTimer->isActive()) saveNow();
    const int i = m_store.indexOf(id);
    if (i < 0) return;
    if (m_tips) delete m_tips.data();   // as dicas são do mapa de fantasia
    if (m_galaxyOpen) { m_galaxy->closeMap(); m_galaxy->hide(); m_galaxyOpen = false; }
    if (m_realOpen) m_real->closeMap();
    dropEarth();
    m_mapId = id;
    m_store.setActiveId(id);
    m_realOpen = true;
    m_real->setGeometry(rect());
    m_real->show();
    m_real->raise();
    if (!m_real->openFile(m_store.absolutePath(id), m_store.maps()[i].name)) {
        // arquivo faltando ou estragado: não finge que abriu
        leaveReal();
        flash(tr("Não deu pra abrir esse mapa: o arquivo dele sumiu ou está estragado."));
        return;
    }
    m_real->setFocus();
}

void Panel::leaveReal()
{
    if (!m_realOpen) return;
    m_real->closeMap();
    m_real->hide();
    m_realOpen = false;
}

void Panel::openNewReal()
{
    if (m_store.projectRoot().isEmpty()) return;
    if (m_newMap->isVisible()) m_newMap->hide();
    if (m_newGalaxy->isVisible()) m_newGalaxy->hide();
    m_newReal->setStyleSheet(chromeQss());
    m_newReal->open(m_firstRun);
}

} // namespace carto
