// Proclamar: pintar um território abraça os sistemas; o autor escolhe quais mundos deles são da história.

#include "GalaxyPanel.h"

#include "GalaxyGlobe.h"
#include "GalaxyOrganic.h"
#include "GalaxyProclaim.h"

#include "../Theme.h"
#include "../carto/CartoIcons.h"

#include <QPushButton>
#include <QLabel>
#include <QSettings>
#include <QToolButton>

#include <algorithm>

namespace galaxy {

void Panel::buildProclaim()
{
    m_askEach = QSettings().value(QStringLiteral("galaxy/proclamarPerguntar"), true).toBool();
    m_globes = new Globes(this);
    m_proclaim = new Proclaim(m_globes, this);
    m_proclaim->setAsk(m_askEach);
    m_proclaim->accepted = [this](const QList<QPair<QString, QString>>& list) {
        closeProclaim(false);
        proclaimWorlds(list);
    };
    m_proclaim->later = [this]() { closeProclaim(true); };
    m_proclaim->askChanged = [this](bool on) { setAskEach(on); };
    m_proclaim->center = [this](int id) {
        const System& s = *m_doc.gal->systems[size_t(id)];
        m_canvas->flyTo(s.x, s.y, std::max(m_canvas->cam.z, m_canvas->fitZ() * 3), 700);
    };
    m_proclaim->already = [this](const QString& key) {
        showToast(tr("%1 já está na história.").arg(m_doc.labelOf(key)), false);
        if (openSheet) { m_toastKey = key; m_toastOpen->show(); m_toastTimer->start(6000); positionOverlays(); }
    };
    const auto rings = [this](int hover) {
        QSet<int> ids = m_proclaim->marked();
        if (hover >= 0) ids.insert(hover);
        m_canvas->ringSys = ids;
        m_canvas->markDirty();
    };
    m_proclaim->hovered = rings;
    m_proclaim->marksChanged = [rings]() { rings(-1); };

    m_pill = new QPushButton(this);
    m_pill->setObjectName(QStringLiteral("gmProPill"));
    m_pill->setCursor(Qt::PointingHandCursor);
    m_pill->setFocusPolicy(Qt::NoFocus);
    m_pill->hide();
    connect(m_pill, &QPushButton::clicked, this, [this]() {
        const QList<int> ids = m_later;
        m_later.clear();
        openProclaim(m_laterRealm, ids, QString(), false, true);
        syncPill();
    });

    connect(m_canvas, &Canvas::realmEntered, this, [this](const QString& region, const QList<int>& systems) {
        QList<int> ids;
        for (int id : systems) { const System& s = *m_doc.gal->systems[size_t(id)]; if (!s.gone && !s.isCore && !planetsOf(s).empty()) ids << id; }
        if (ids.isEmpty()) return;
        if (m_askEach || proclaimOn()) { openProclaim(region, ids, QString(), false, true); return; }
        if (region != m_laterRealm) { m_later.clear(); m_laterRealm = region; }
        for (int id : ids) if (!m_later.contains(id)) m_later << id;
        syncPill();
    });
    connect(m_canvas, &Canvas::systemClicked, this, [this](int id) { startChoose(keyS(*m_doc.gal->systems[size_t(id)])); });
    // pintou por cima, apagou ou desfez: quem saiu do território sai da pergunta
    connect(m_canvas, &Canvas::historyChanged, this, [this]() {
        if (!isOpen()) return;
        const Ref o = m_doc.resolve(m_laterRealm);
        QList<int> left;
        for (int id : m_later) if (o.region && o.region->systems.contains(id)) left << id;
        m_later = left;
        syncPill();
        if (!proclaimOn()) return;
        m_proclaim->recheck();
        if (m_proclaim->ask().systems.isEmpty() && m_proclaim->marked().isEmpty()) closeProclaim(false);
    });
}
bool Panel::proclaimOn() const { return m_proclaim && m_proclaim->isOn(); }
QToolButton* Panel::checkBtn(QWidget* parent, const QString& text, bool on, const std::function<void(bool)>& fn)
{
    auto* b = new QToolButton(parent);
    b->setObjectName(QStringLiteral("cartoCheck"));
    b->setCheckable(true);
    b->setChecked(on);
    b->setText(text);
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    const auto paint = [b]() { b->setIcon(carto::icon(b->isChecked() ? QStringLiteral("check") : QStringLiteral("box"), Theme::toColor(Theme::textMuted()), Theme::toColor(Theme::accentDefault()))); };
    paint();
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(b, &QToolButton::clicked, this, [paint, fn](bool v) { paint(); fn(v); });
    return b;
}
void Panel::setAskEach(bool on)
{
    m_askEach = on;
    QSettings().setValue(QStringLiteral("galaxy/proclamarPerguntar"), on);
    m_proclaim->setAsk(on);
}
void Panel::setOnlyMine(bool on)
{
    if (!isOpen() || m_doc.opts.free) return;
    m_canvas->onlyMine = on;
    m_canvas->docChanged();
    syncUi();
    scheduleSave();
    if (m_tool == QLatin1String("realm") && m_dock->isVisible()) QTimer::singleShot(0, this, [this]() { renderRealmDock(); });
    if (on && m_doc.regions.empty() && m_doc.story().isEmpty()) showToast(tr("Ainda não há território: o mapa fica vazio até você pintar um."), false);
}
// a câmera chega no território sem que a gaveta cubra
void Panel::frameRegion(const QString& key)
{
    const Ref o = m_doc.resolve(key);
    if (o.kind != RefKind::Region || !regionShown(*o.region, *m_doc.gal)) return;
    double x = 0, y = 0, z = 0;
    m_canvas->frameOfKey(key, x, y, z);
    m_canvas->flyTo(x, y, std::clamp(m_canvas->cam.z, m_canvas->fitZ(), std::max(m_canvas->fitZ(), z * .8)), 700);
}
void Panel::openProclaim(const QString& region, const QList<int>& systems, const QString& title, bool solo, bool add)
{
    if (!isOpen() || m_doc.opts.free || systems.isEmpty()) return;
    const bool was = proclaimOn();
    m_settings->hide(); m_export->hide(); m_gear->hide(); m_toast->hide();
    Proclaim::Ask ask;
    ask.region = region; ask.systems = systems; ask.title = title; ask.solo = solo;
    if (add && region == m_laterRealm) { for (int id : m_later) if (!ask.systems.contains(id)) ask.systems << id; m_later.clear(); }
    m_proclaim->applyTheme();
    m_proclaim->resize(std::clamp(int(width() * .52), std::min(340, width()), 520), height());   // as linhas já nascem na largura certa
    m_proclaim->open(&m_doc, ask, add);
    m_proclaim->show();
    m_dock->hide();
    m_hint->hide();
    m_canvas->setPadRight(width() > 760 ? m_proclaim->width() : 0);
    if (!was || !add) {
        if (solo) { const System& s = *m_doc.gal->systems[size_t(systems[0])]; m_canvas->flyTo(s.x, s.y, std::max(m_canvas->cam.z, m_canvas->fitZ() * 3), 700); }
        else frameRegion(region);
    }
    syncUi();
    syncPill();
}
void Panel::closeProclaim(bool say)
{
    if (!proclaimOn()) return;
    const Proclaim::Ask ask = m_proclaim->ask();
    m_proclaim->shut();
    m_canvas->ringSys.clear();
    m_canvas->setPadRight(0);
    m_hint->show();
    if (!m_doc.gal) return;
    if (m_tool == QLatin1String("realm")) { m_dock->show(); renderRealmDock(); }
    const Ref o = m_doc.resolve(ask.region);
    if (say && o.region && ask.title.isEmpty()) {
        const int n = int(ask.systems.size());
        showToast(n == 1 ? tr("O sistema fica em %1, só no mapa. Dá pra escolher depois.").arg(o.region->name) : tr("Os %1 sistemas ficam em %2, só no mapa. Dá pra escolher depois.").arg(n).arg(o.region->name), false);
        m_toastTimer->start(5000);
    }
    syncUi();
    syncPill();
    m_canvas->setFocus();
}
void Panel::placeProclaim()
{
    if (m_pill && m_pill->isVisible()) {
        m_pill->adjustSize();
        m_pill->move(m_cbar->x() - 8 - m_pill->width(), 14);
        m_pill->raise();
    }
    if (!proclaimOn()) return;
    const int w = std::clamp(int(width() * .52), std::min(340, width()), 520);
    m_proclaim->setGeometry(width() - w, 0, w, height());
    m_canvas->setPadRight(width() > 760 ? w : 0);
    m_proclaim->raise();
    m_toast->raise();
}
void Panel::syncPill()
{
    const int n = int(m_later.size());
    const bool on = n > 0 && !proclaimOn();
    if (on) m_pill->setText(n == 1 ? tr("1 sistema novo · Escolher") : tr("%1 sistemas novos · Escolher").arg(n));
    m_pill->setVisible(on);
    if (on) placeProclaim();
}
// key: um território (todos os sistemas dele) ou um sistema
void Panel::startChoose(const QString& key)
{
    if (!isOpen() || m_doc.opts.free) return;
    if (livreShown()) closeLivre();
    if (m_caderno && m_canvas->cdOpen()) closeCaderno();
    const Ref o = m_doc.resolve(key);
    if (o.kind == RefKind::Region) {
        QList<int> ids;
        for (int id : o.region->systems) { const System& s = *m_doc.gal->systems[size_t(id)]; if (!s.gone && !s.isCore && !planetsOf(s).empty()) ids << id; }
        if (ids.isEmpty()) {
            startPaint(key);
            showToast(tr("Pinte o território primeiro: os sistemas que ele abraçar aparecem aqui."), false);
            m_toastTimer->start(5000);
            return;
        }
        std::sort(ids.begin(), ids.end(), [this](int a, int b) { return m_doc.labelOf(keyS(*m_doc.gal->systems[size_t(a)])).localeAwareCompare(m_doc.labelOf(keyS(*m_doc.gal->systems[size_t(b)]))) < 0; });
        m_canvas->realmActive = key;
        m_canvas->ly.terr = true;
        if (m_tool != QLatin1String("realm")) setTool(QStringLiteral("realm"));
        m_canvas->realmMode = RealmMode::Seed;   // escolher não é pintar: larga o pincel
        if (m_laterRealm == key) m_later.clear();
        openProclaim(key, ids, tr("Mundos de %1").arg(o.region->name), false, false);
        return;
    }
    if (o.kind != RefKind::System || o.sys->isCore) return;
    if (planetsOf(*o.sys).empty()) { showToast(tr("Nenhum planeta neste sistema."), false); return; }
    openProclaim(QString(), { o.sys->id }, tr("Sistema %1").arg(m_doc.labelOf(key)), true, false);
}
void Panel::storyTouched()
{
    m_canvas->docChanged();
    if (proclaimOn()) m_proclaim->recheck();
    if (storyChanged) storyChanged();
}
void Panel::proclaimWorlds(const QList<QPair<QString, QString>>& list)
{
    struct One { QString key, name; bool had, out, named; QString was; };
    auto all = std::make_shared<std::vector<One>>();
    for (const auto& q : list) {
        if (!m_doc.resolve(q.first)) continue;
        const QString name = q.second.trimmed();
        const bool rename = !name.isEmpty() && name != m_doc.labelOf(q.first);
        all->push_back({ q.first, rename ? name : QString(), m_doc.proclaimed.contains(q.first), m_doc.retired.contains(q.first), m_doc.userNames.contains(q.first), m_doc.userNames.value(q.first) });
    }
    if (all->empty()) return;
    const auto go = [this, all]() {
        for (const One& o : *all) { m_doc.proclaimed.insert(o.key); m_doc.retired.remove(o.key); if (!o.name.isEmpty()) m_doc.userNames.insert(o.key, o.name); }
        storyTouched();
    };
    const auto back = [this, all]() {
        for (const One& o : *all) {
            if (!o.had) m_doc.proclaimed.remove(o.key);
            if (o.out) m_doc.retired.insert(o.key);
            if (o.name.isEmpty()) continue;
            if (o.named) m_doc.userNames.insert(o.key, o.was);
            else m_doc.userNames.remove(o.key);
        }
        storyTouched();
    };
    go();
    const QString first = all->front().key;
    m_canvas->pushUndo(all->size() == 1 ? tr("%1 entrou no explorador.").arg(m_doc.labelOf(first)) : tr("%1 mundos entraram no explorador.").arg(all->size()), back, go);
    if (openSheet) { m_toastKey = first; m_toastOpen->show(); positionOverlays(); }
    saveNow();
}
void Panel::retireWorld(const QString& key)
{
    if (!isOpen() || !m_doc.story().contains(key)) return;
    const bool had = m_doc.proclaimed.contains(key);
    const auto go = [this, key]() { m_doc.proclaimed.remove(key); m_doc.retired.insert(key); storyTouched(); };
    go();
    m_canvas->pushUndo(tr("%1 saiu da história e continua no mapa. O que você escreveu fica guardado.").arg(m_doc.labelOf(key)),
        [this, key, had]() { m_doc.retired.remove(key); if (had) m_doc.proclaimed.insert(key); storyTouched(); }, go);
    saveNow();
}

} // namespace galaxy
