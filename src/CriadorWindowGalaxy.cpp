// Criador de Mundos — a casa da galáxia dentro da janela (Lab "Casa da galáxia", aprovado em 03/12).
// Só vale quando o mapa ativo do projeto é uma galáxia; com mapa de fantasia a janela fica como era (minimapa).

#include "ArticlePane.h"
#include "CriadorGalaxy.h"
#include "CriadorNearTools.h"
#include "CriadorStrip.h"
#include "CriadorTree.h"
#include "CriadorWindow.h"
#include "FlowLayout.h"
#include "ProjectModel.h"
#include "TerritorioStore.h"
#include "Theme.h"
#include "carto/CartoStore.h"
#include "galaxy/GalaxyGlobe.h"
#include "galaxy/GalaxyPanel.h"
#include "galaxy/GalaxyStructures.h"

#include <QApplication>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QMouseEvent>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using K = WorldStore::Kind;
using GK = GalaxyWorld::Kind;

namespace {
QColor tc(const QString& css) { return Theme::toColor(css); }
QFont serifPx(int px)
{
    QFont f(QFontDatabase::hasFamily(QStringLiteral("Alegreya")) ? QStringLiteral("Alegreya") : QStringLiteral("Georgia"));
    f.setPixelSize(px);
    f.setBold(true);
    return f;
}
const char* const FORMS[] = { "cidade", "roda", "estaleiro", "base", "cilindro", "telescopio", "forte", "posto", "farol", "frota", "portal", "halo", "anelOrbital" };
QLabel* sectionTitle(const QString& t, QWidget* parent)
{
    auto* l = new QLabel(t, parent);
    l->setObjectName(QStringLiteral("crSecTitle"));
    return l;
}
QWidget* section(QVBoxLayout*& v)
{
    auto* s = new QWidget;
    s->setObjectName(QStringLiteral("crSection"));
    v = new QVBoxLayout(s);
    v->setContentsMargins(0, 10, 0, 6);
    v->setSpacing(4);
    return s;
}
QString openKey(const QString& root) { return QStringLiteral("criador/astrosAbertos/%1").arg(qHash(root, 7)); }
} // namespace

// A borda da Página: arrasta pra alargar.
class PageEdge : public QWidget {
public:
    explicit PageEdge(QWidget* parent) : QWidget(parent) { setCursor(Qt::SizeHorCursor); setToolTip(CriadorWindow::tr("Arraste a borda. Dois cliques voltam ao tamanho de antes.")); }
    std::function<void(int)> moved;
    std::function<void()> done, reset;

protected:
    void mousePressEvent(QMouseEvent* e) override { m_on = e->button() == Qt::LeftButton; m_dx = e->globalPosition().toPoint().x() - mapToGlobal(QPoint(5, 0)).x(); m_any = false; }
    void mouseMoveEvent(QMouseEvent* e) override { if (m_on && moved) { m_any = true; moved(e->globalPosition().toPoint().x() - m_dx); } }
    void mouseReleaseEvent(QMouseEvent*) override { if (m_on && m_any && done) done(); m_on = false; }
    void mouseDoubleClickEvent(QMouseEvent*) override { m_on = false; if (reset) reset(); }

private:
    bool m_on = false, m_any = false;
    int m_dx = 0;
};

// ---------------------------------------------------------------- montagem

void CriadorWindow::setupGalaxy()
{
    m_galaxy = new GalaxyWorld(this);
    m_globes = new galaxy::Globes(this);
    m_stripH = QSettings().value(QStringLiteral("criador/faixaH"), 0).toInt();

    m_stripSlot = new QWidget(m_fichaPage);
    static_cast<QVBoxLayout*>(m_fichaPage->layout())->insertWidget(0, m_stripSlot);
    m_stripSlot->hide();
    m_stripSlot->installEventFilter(this);
    m_body->installEventFilter(this);

    m_strip = new StripView(m_galaxy, m_globes, m_body);
    m_strip->hide();
    m_galPage = new QWidget(m_stack);
    auto* gl = new QVBoxLayout(m_galPage);
    gl->setContentsMargins(0, 0, 0, 0);
    m_galMap = new StripView(m_galaxy, m_globes, m_galPage, StripView::Mode::Map);
    gl->addWidget(m_galMap);
    m_stack->addWidget(m_galPage);
    for (StripView* v : { m_strip, m_galMap }) {
        connect(v, &StripView::picked, this, [this](const QString& key) { pickAstro(key); });
        connect(v, &StripView::linkClicked, this, &CriadorWindow::openLink);
    }
    connect(m_strip, &StripView::galaxyAsked, this, [this]() { setView(QStringLiteral("gal")); });
    connect(m_galMap, &StripView::fichaAsked, this, [this]() { setView(QStringLiteral("ficha")); });
    connect(m_galMap, &StripView::galaxyAsked, this, [this]() {   // Edição: o Mapa, já no astro
        const auto* places = m_catalog.sources().places;
        const QString id = m_kind == K::Place && places && !places->isProvisional(m_selected) ? m_selected : QString();
        m_galaxy->flush();
        emit openOnMapRequested(id);
    });
    // a alça: até dois terços a faixa cresce; passou disso, é pra ver de perto
    connect(m_strip, &StripView::gripMoved, this, [this](int h) {
        const int H = m_body->height();
        if (!m_gripH) m_gripH = -qMax(1, m_stripH);
        m_stripH = qBound(150, h, m_strip->nearAble() ? H - 60 : qMax(160, H * 68 / 100));
        placeStrip();
    });
    connect(m_strip, &StripView::gripDone, this, [this]() {
        const int before = m_gripH < -1 ? -m_gripH : 0;
        const bool moved = m_gripH != 0;
        m_gripH = 0;
        if (!moved) return;
        if (m_strip->nearAble() && m_stripH > m_body->height() * 68 / 100) {
            m_stripH = before;
            m_strip->setNear(true);
            placeStrip();
            return;
        }
        QSettings().setValue(QStringLiteral("criador/faixaH"), m_stripH);
    });
    connect(m_strip, &StripView::gripReset, this, [this]() {
        m_stripH = 0;
        QSettings().remove(QStringLiteral("criador/faixaH"));
        placeStrip();
    });
    // ver de perto
    m_always = QSettings().value(QStringLiteral("criador/sempreDePerto"), false).toBool();
    m_pageOpen = QSettings().value(QStringLiteral("criador/pertoPagina"), false).toBool();
    m_pageFicha = QSettings().value(QStringLiteral("criador/pertoFicha"), false).toBool();
    m_pageW = qBound(320, QSettings().value(QStringLiteral("criador/pertoLargura"), 380).toInt(), 1200);
    m_strip->setAlways(m_always);
    connect(m_strip, &StripView::alwaysChanged, this, [this](bool on) {
        m_always = on;
        QSettings().setValue(QStringLiteral("criador/sempreDePerto"), on);
    });
    connect(m_strip, &StripView::nearChanged, this, &CriadorWindow::onNear);
    connect(m_strip, &StripView::nearReady, this, &CriadorWindow::syncPage);
    connect(m_strip, &StripView::pageAsked, this, [this]() {
        m_pageOpen = true;
        QSettings().setValue(QStringLiteral("criador/pertoPagina"), true);
        syncPage();
    });
    connect(m_strip, &StripView::renamed, this, [this](const QString& name) {
        if (const auto e = m_catalog.entry(m_kind, m_selected)) renameEntry(*e, name);
    });
    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    esc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(esc, &QShortcut::activated, this, [this]() {
        // dentro da Página, o primeiro Esc só larga o texto
        QWidget* f = QApplication::focusWidget();
        if (m_pageIn && f && m_page->isAncestorOf(f) && (qobject_cast<QTextEdit*>(f) || qobject_cast<QLineEdit*>(f))) { m_strip->setFocus(); return; }
        if (m_view == QStringLiteral("gal")) m_galMap->goBack();
        else if (m_strip->isVisible()) m_strip->goBack();
    });
    m_esc = esc;
    esc->setEnabled(false);

    setupTools();

    m_tree = new AstroTree(m_galaxy, m_globes, m_listPane);
    static_cast<QVBoxLayout*>(m_listPane->layout())->insertWidget(1, m_tree, 1);
    m_tree->hide();
    connect(m_tree, &AstroTree::picked, this, [this](const QString& row) { pickAstro(row, true); });
    connect(m_tree, &AstroTree::menuRequested, this, &CriadorWindow::astroMenu);
    connect(m_tree, &AstroTree::openChanged, this, [this]() { QSettings().setValue(openKey(m_catalog.sources().root), m_tree->openRows()); });

    connect(m_galaxy, &GalaxyWorld::loadedChanged, this, [this]() {
        m_globes->clear();
        syncGalaxyMode();
        m_strip->worldChanged();
        m_galMap->worldChanged();
        scheduleRefresh();
        // a aba Galáxia aberta enquanto a galáxia chegava, ou o que foi escolhido no mapa vivo
        QTimer::singleShot(0, this, [this]() {
            if (m_view == QStringLiteral("gal") && liveMode() != liveShown()) rebuildView();
            if (m_livePick.isEmpty() || m_view != QStringLiteral("ficha") || !m_galaxy->exists(m_livePick)) return;
            const QString key = m_livePick;
            m_livePick.clear();
            liveSheet(key, m_liveNear);
        });
    });
    connect(m_galaxy, &GalaxyWorld::changed, this, [this]() {
        m_strip->worldChanged();
        m_galMap->worldChanged();
        scheduleRefresh();
    });
    // com alguém escrevendo, a faixa anda mais devagar
    connect(qApp, &QApplication::focusChanged, m_strip, [this](QWidget*, QWidget* now) {
        m_strip->setQuiet(now && now->window() == this && (qobject_cast<QTextEdit*>(now) || qobject_cast<QLineEdit*>(now)));
    });
}

// ---------------------------------------------------------------- Navegador: o mapa vivo na aba Galáxia

// A galáxia que nasce cheia é pra ser explorada: a aba vira o mapa inteiro (zoom até o planeta, tráfego, tempo,
// construções, territórios). O arquivo é um só: ao entrar o Criador grava e o mapa lê; ao sair, o contrário.
bool CriadorWindow::liveMode() const { return m_galaxyOn && m_galaxy->loaded() && !m_galaxy->isFree(); }
bool CriadorWindow::liveShown() const { return m_live && !m_live->isHidden(); }
void CriadorWindow::setGalaxyLink(const carto::ProjectLink& link)
{
    m_liveLink = std::make_shared<carto::ProjectLink>(link);
    if (m_live) m_live->setProjectLink(link);
}
void CriadorWindow::flushGalaxy()
{
    m_galaxy->flush();
    if (liveShown() && m_live->isOpen()) m_live->saveNow();
}
void CriadorWindow::closeLive(const QString& nextRoot)
{
    if (!m_live || nextRoot == m_catalog.sources().root) return;
    m_live->closeMap();   // outro projeto
    m_live->hide();
    m_livePick.clear();
}
void CriadorWindow::enterLive()
{
    if (!liveMode()) {
        if (m_live) { m_live->hide(); if (!m_galaxy->available()) m_live->closeMap(); }
        m_galMap->show();
        return;
    }
    if (liveShown() && m_live->mapPath() == m_galaxy->file()) return;
    m_galaxy->flush();
    m_livePick.clear();
    m_liveSel = m_selected;
    if (!m_live) {
        m_live = new galaxy::Panel(m_galPage);
        m_live->hide();
        m_live->setEmbedded();
        m_galPage->layout()->addWidget(m_live);
        m_live->openSheet = [this](const QString& key, bool close) {
            m_livePick = key;
            m_liveNear = close;
            m_liveSel = m_selected;
            setView(QStringLiteral("ficha"));
        };
        m_live->renamed = [this](const QString& n) {
            carto::Store st;
            st.setProjectRoot(m_catalog.sources().root);
            st.loadManifest();
            const int i = st.indexOf(st.activeId());
            if (i >= 0 && st.maps()[i].name != n && st.absolutePath(st.maps()[i].id) == m_live->mapPath()) st.renameMap(st.maps()[i].id, n);
        };
        if (m_liveLink) m_live->setProjectLink(*m_liveLink);
    }
    m_galMap->hide();
    m_live->show();   // relê, se o arquivo mudou
    if (m_live->mapPath() != m_galaxy->file()) {
        carto::Store st;
        st.setProjectRoot(m_catalog.sources().root);
        st.loadManifest();
        const int i = st.indexOf(st.activeId());
        m_live->openFile(m_galaxy->file(), i >= 0 ? st.maps()[i].name : QString());
    }
    const auto e = m_catalog.entry(m_kind, m_selected);
    const QString key = e ? astroOf(*e) : QString();
    if (!key.isEmpty() && key != m_live->selectedKey()) QTimer::singleShot(0, m_live, [this, key]() { if (liveShown()) m_live->revealKey(key); });
    m_live->setFocus();
}
void CriadorWindow::leaveLive()
{
    if (!liveShown()) return;
    const QString key = m_live->selectedKey();
    const bool asked = !m_livePick.isEmpty();
    m_live->hide();   // grava
    m_galaxy->refresh();
    if (m_view != QStringLiteral("ficha") || m_selected != m_liveSel) { m_livePick.clear(); return; }   // foi pra outra ficha por conta própria
    if (!asked) {
        const auto e = m_catalog.entry(m_kind, m_selected);
        if (key.isEmpty() || key == QLatin1String("GAL") || (e && astroOf(*e) == key)) return;
        m_livePick = key;
        m_liveNear = false;
    }
    // o que acabou de nascer no mapa espera a releitura; o resto já abre
    if (!m_galaxy->exists(m_livePick)) return;
    const QString pick = m_livePick;
    m_livePick.clear();
    QTimer::singleShot(0, this, [this, pick]() { liveSheet(pick, m_liveNear); });
}
void CriadorWindow::liveSheet(const QString& key, bool close)
{
    if (m_view != QStringLiteral("ficha")) return;
    pickAstro(key);
    if (close && m_strip->nearAble()) m_strip->setNear(true);
}

// ---------------------------------------------------------------- ver de perto

void CriadorWindow::onNear(bool on)
{
    m_esc->setEnabled(on);
    m_undoKey->setEnabled(on);
    syncTools();
    if (!on) syncPage();   // a ficha volta pro lugar antes da faixa encolher
}

// ---- as ferramentas

void CriadorWindow::setupTools()
{
    m_tools = new NearTools(m_galaxy, m_globes, m_strip);
    connect(m_strip, &StripView::toolChanged, this, &CriadorWindow::syncTools);
    connect(m_strip, &StripView::nearReady, this, &CriadorWindow::syncTools);
    connect(m_strip, &StripView::placed, this, [this](const QString& what, double a, double b) {
        const QString w = m_strip->mainWorld();
        if (w.isEmpty()) return;
        const bool pin = what == QLatin1String("lugar");
        const QString key = pin ? m_galaxy->createPlace(w) : m_galaxy->createBuild(w, what.toStdString());
        if (key.isEmpty()) return;
        if (pin) m_galaxy->bornPin(key, a, b);
        else m_galaxy->bornOrbit(key, a, b);
        pickAstro(key);
        focusName();
    });
    connect(m_strip, &StripView::populationTyped, this, [this](const QString& t) {
        const QString w = m_strip->mainWorld();
        if (w.isEmpty()) return;
        QString digits;
        for (QChar ch : t) if (ch.isDigit()) digits += ch;
        bool ok = false;
        const qint64 n = digits.toLongLong(&ok);
        if (!ok && !digits.isEmpty()) return;
        m_catalog.setBasePopulation(m_galaxy->placeOf(w), ok ? std::optional<qint64>(n) : std::nullopt);
        syncTools();
        scheduleRefresh();
    });
    connect(m_tools, &NearTools::picked, this, [this](const QString& key) { pickAstro(key); });
    connect(m_tools, &NearTools::addAsked, this, [this](int kind, const QString& parent) { createAstro(kind, parent); });
    connect(m_tools, &NearTools::removeAsked, this, &CriadorWindow::removeAstro);
    connect(m_tools, &NearTools::renamed, m_galaxy, &GalaxyWorld::rename);
    connect(m_tools, &NearTools::focusAsked, this, [this](const QString& key) {
        pickAstro(key);
        m_strip->focusWorld(key);
    });
    connect(m_galaxy, &GalaxyWorld::edited, this, [this](const QString& what, int id) { flash(what, tr("Desfazer"), [this, id]() { undoAstro(id); }); });
    m_undoKey = new QShortcut(QKeySequence::Undo, this);
    m_undoKey->setContext(Qt::WidgetWithChildrenShortcut);
    m_undoKey->setEnabled(false);
    connect(m_undoKey, &QShortcut::activated, this, [this]() { undoAstro(0); });
}
void CriadorWindow::syncTools()
{
    if (!m_tools) return;
    const auto e = m_catalog.entry(m_kind, m_selected);
    m_tools->sync(e && m_galaxy->loaded() ? selfAstro(*e) : QString());
    // a população que o autor escreveu na ficha do mundo do meio
    QString pop;
    if (m_galaxy->loaded() && m_strip->isNear()) {
        const QString w = m_strip->mainWorld();
        const QString id = w.isEmpty() ? QString() : m_galaxy->placeOf(w, false);
        if (!id.isEmpty())
            if (const auto n = m_catalog.populationAt(id, m_year)) pop = QLocale().toString(qlonglong(*n));
    }
    m_strip->setPopulation(pop);
}
void CriadorWindow::undoAstro(int id)
{
    m_galaxy->commit();
    const auto e = m_catalog.entry(m_kind, m_selected);
    const QStringList path = e ? m_galaxy->pathOf(selfAstro(*e)) : QStringList();
    const bool done = id ? m_galaxy->undoStep(id) : !m_galaxy->undo().isEmpty();
    if (!done) return;
    afterUndo(path);
    if (!id) flash(tr("Desfeito."));
}
// O que estava aberto pode ter deixado de existir: abre quem estava em volta.
void CriadorWindow::afterUndo(const QStringList& path)
{
    if (path.size() < 2 || m_galaxy->exists(path.last())) return;
    for (int i = int(path.size()) - 2; i >= 0; i--)
        if (m_galaxy->exists(path[i])) { pickAstro(path[i]); return; }
}
void CriadorWindow::removeAstro(const QString& key)
{
    const QString name = m_galaxy->label(key), parent = m_galaxy->parentOf(key);
    const auto e = m_catalog.entry(m_kind, m_selected);
    bool inside = false;
    for (QString k = e ? selfAstro(*e) : QString(); !k.isEmpty(); k = m_galaxy->parentOf(k)) inside |= k == key;
    const int id = m_galaxy->remove(key);
    if (!id) return;
    if (inside) pickAstro(parent.isEmpty() ? QStringLiteral("GAL") : parent);
    flash(tr("%1 saiu da galáxia. O que você escreveu na ficha continua no projeto.").arg(name), tr("Desfazer"), [this, key, id]() {
        if (m_galaxy->undoStep(id)) pickAstro(key);
    });
}

void CriadorWindow::buildNearPage()
{
    m_page = new QWidget(m_body);
    m_page->setObjectName(QStringLiteral("crNearPage"));
    m_page->setAttribute(Qt::WA_StyledBackground);
    m_page->hide();
    auto* v = new QVBoxLayout(m_page);
    v->setContentsMargins(1, 0, 0, 0);
    v->setSpacing(0);
    auto* bar = new QWidget(m_page);
    bar->setObjectName(QStringLiteral("crNearTabs"));
    bar->setAttribute(Qt::WA_StyledBackground);
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(12, 8, 12, 8);
    h->setSpacing(4);
    const auto tab = [&](const QString& text, bool ficha) {
        auto* b = new QToolButton(bar);
        b->setObjectName(QStringLiteral("crNearTab"));
        b->setText(text);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [this, ficha]() {
            m_pageFicha = ficha;
            QSettings().setValue(QStringLiteral("criador/pertoFicha"), ficha);
            syncPage();
        });
        h->addWidget(b);
        return b;
    };
    m_pageArt = tab(tr("Artigo"), false);
    m_pageFic = tab(tr("Ficha"), true);
    h->addStretch(1);
    auto* x = new QToolButton(bar);
    x->setObjectName(QStringLiteral("crNearTab"));
    x->setText(QStringLiteral("✕"));
    x->setToolTip(tr("Fechar a página"));
    x->setCursor(Qt::PointingHandCursor);
    connect(x, &QToolButton::clicked, this, [this]() {
        m_pageOpen = false;
        QSettings().setValue(QStringLiteral("criador/pertoPagina"), false);
        syncPage();
    });
    h->addWidget(x);
    v->addWidget(bar);
    m_pageBody = new QWidget(m_page);
    auto* bl = new QVBoxLayout(m_pageBody);
    bl->setContentsMargins(0, 0, 0, 0);
    v->addWidget(m_pageBody, 1);
    // a borda da esquerda arrasta; dois cliques voltam ao padrão
    m_pageEdge = new PageEdge(m_body);
    m_pageEdge->hide();
    m_pageEdge->moved = [this](int globalX) {
        const int right = m_body->mapToGlobal(QPoint(m_body->width(), 0)).x();
        m_pageW = qBound(320, right - globalX, qMax(320, m_body->width() / 2));
        syncPage();
    };
    m_pageEdge->done = [this]() { QSettings().setValue(QStringLiteral("criador/pertoLargura"), m_pageW); };
    m_pageEdge->reset = [this]() {
        m_pageW = 380;
        QSettings().remove(QStringLiteral("criador/pertoLargura"));
        syncPage();
    };
}

void CriadorWindow::syncPage()
{
    const bool in = m_galaxyOn && m_strip->isNear() && m_pageOpen && m_strip->isVisible();
    if (in && !m_page) buildNearPage();
    if (in != m_pageIn) {
        if (m_article) m_article->flush();
        m_pageIn = in;
        if (in) {
            m_scroll->setMinimumWidth(0);
            m_article->setMinimumWidth(0);
            m_pageBody->layout()->addWidget(m_article);
            m_pageBody->layout()->addWidget(m_scroll);
        } else {
            m_scroll->setMinimumWidth(320);
            m_article->setMinimumWidth(360);
            m_split->insertWidget(0, m_scroll);
            m_split->insertWidget(1, m_article);
            const QByteArray state = QSettings().value(QStringLiteral("criador/split")).toByteArray();
            if (!state.isEmpty()) m_split->restoreState(state);
            else { const int t = qMax(800, m_split->width()); m_split->setSizes({ t * 45 / 100, t - t * 45 / 100 }); }
            m_scroll->show();
            m_article->setVisible(m_catalog.entry(m_kind, m_selected).has_value());
            m_page->hide();
            m_pageEdge->hide();
        }
        rebuildPage();   // o título da ficha aparece ou some (e ela chama o syncPage de volta)
        if (in) return;
    }
    const int w = qBound(320, m_pageW, qMax(320, m_body->width() / 2));
    m_strip->setPage(w, m_pageIn);
    if (!m_pageIn) return;
    m_article->setVisible(!m_pageFicha && m_catalog.entry(m_kind, m_selected).has_value());
    m_scroll->setVisible(m_pageFicha);
    m_pageArt->setChecked(!m_pageFicha);
    m_pageFic->setChecked(m_pageFicha);
    m_page->setGeometry(m_body->width() - w, 0, w, m_body->height());
    m_page->show();
    m_page->raise();
    m_pageEdge->setGeometry(m_body->width() - w - 5, 0, 10, m_body->height());
    m_pageEdge->show();
    m_pageEdge->raise();
}

void CriadorWindow::openLink(const QString& href)
{
    if (href.startsWith(QLatin1String("astro:"))) pickAstro(href.mid(6));
    else if (href.startsWith(QLatin1String("go:"))) navigate(href.mid(3));
}
void CriadorWindow::renameEntry(const WorldCatalog::Entry& e, const QString& name)
{
    const QString key = selfAstro(e);
    if (!key.isEmpty()) m_galaxy->rename(key, name);
    else if (WorldStore::isOwnKind(e.kind)) { if (auto* w = m_catalog.sources().world) w->renameEntity(e.id, name); }
    else if (e.kind == K::Place) { if (auto* p = m_catalog.sources().places) p->updateTerritorio(e.id, name); }
}
QString CriadorWindow::headKind(const WorldCatalog::Entry& e) const
{
    const QString key = selfAstro(e), extra = key.isEmpty() ? e.subtitle : m_galaxy->subtitle(key);
    const QString kind = key.isEmpty() ? WorldCatalog::kindSingular(e.kind) : m_galaxy->kindName(key);
    return extra.isEmpty() ? kind : kind + QStringLiteral(" · ") + extra;
}
// a frase: onde fica, e o que o mundo sabe dele no ano da régua
QStringList CriadorWindow::headHtml(const WorldCatalog::Entry& e) const
{
    const QString key = selfAstro(e);
    QStringList out;
    for (const QString& h : { key.isEmpty() ? QString() : m_galaxy->sentenceHtml(key), m_catalog.statusHtml(e, m_year) }) if (!h.isEmpty()) out << h;
    return out;
}

void CriadorWindow::syncGalaxyMode()
{
    const bool on = m_galaxy->available();
    if (on != m_galaxyOn) {
        m_galaxyOn = on;
        if (on) {
            m_tree->setOpenRows(QSettings().value(openKey(m_catalog.sources().root)).toStringList());
            if (m_inCarto) { m_view = QStringLiteral("ficha"); QTimer::singleShot(0, this, [this]() { setView(QStringLiteral("ficha")); }); }
        }
        if (!on) {
            m_strip->setNear(false, true);
            m_esc->setEnabled(false);
            m_leftSplit->show();
            if (m_view == QStringLiteral("gal")) QTimer::singleShot(0, this, [this]() { setView(QStringLiteral("ficha")); });
        }
        m_stripSlot->setVisible(on);
        applyRailMode();
        QTimer::singleShot(0, this, &CriadorWindow::rebuildTabs);
    }
    placeStrip();
}

void CriadorWindow::placeStrip()
{
    if (!m_strip) return;
    const bool show = m_galaxyOn && !m_inCarto && m_stack->currentWidget() == m_fichaPage;
    if (m_galaxyOn) {
        const int H = m_body->height(), h = m_stripH > 0 ? qBound(150, m_stripH, m_gripH ? H - 60 : qMax(160, H * 68 / 100)) : qBound(230, H * 36 / 100, 310);
        if (m_stripSlot->height() != h || m_stripSlot->minimumHeight() != h) m_stripSlot->setFixedHeight(h);
        m_strip->setHome(QRect(m_stripSlot->mapTo(m_body, QPoint(0, 0)), QSize(m_stripSlot->width(), h)), m_body->rect());
        m_strip->raise();
    }
    m_strip->setVisible(show);
    if (m_pageIn) syncPage();
}

void CriadorWindow::applyGalaxyTheme()
{
    if (!m_tree) return;
    const Theme::MiraTheme& t = Theme::Manager::instance()->current();
    AstroTree::Colors c;
    c.ink = tc(t.textPrimary);
    c.muted = tc(t.textMuted);
    c.faint = tc(t.textMuted);
    c.faint.setAlphaF(.75f);
    c.hover = tc(t.hoverOverlay);
    c.select = tc(t.accentDefault);
    c.select.setAlphaF(.18f);
    m_tree->setColors(c);
}

// ---------------------------------------------------------------- o astro de uma ficha

// Onde a ficha fica na galáxia: ela mesma, ou de onde vem, onde fica a sede, onde aconteceu...
QString CriadorWindow::astroOf(const WorldCatalog::Entry& e) const
{
    if (!m_galaxyOn || !m_galaxy->loaded()) return {};
    const WorldStore* w = m_catalog.sources().world;
    const auto field = [&](const char* k) { return w ? w->field(e.key(), QString::fromLatin1(k)).toString() : QString(); };
    QString pid;
    switch (e.kind) {
    case K::Place: pid = e.id; break;
    case K::Character: pid = m_catalog.characterOrigin(e.id); break;
    case K::Event: pid = m_catalog.eventPlace(e.id); break;
    case K::Faction: case K::Religion: pid = field("seat"); break;
    case K::Species: pid = field("homeland"); break;
    case K::Item: pid = field("location"); break;
    default: return {};
    }
    // sobe pelo "Fica em" até achar um lugar que está na galáxia
    QSet<QString> seen;
    while (!pid.isEmpty() && !seen.contains(pid)) {
        const QString key = m_galaxy->keyOfPlace(pid);
        if (!key.isEmpty()) return key;
        seen.insert(pid);
        pid = w ? w->field(WorldStore::ownerKey(K::Place, pid), QStringLiteral("parent")).toString() : QString();
    }
    return {};
}
QString CriadorWindow::selfAstro(const WorldCatalog::Entry& e) const
{
    return m_galaxyOn && m_galaxy->loaded() && e.kind == K::Place ? m_galaxy->keyOfPlace(e.id) : QString();
}

void CriadorWindow::updateStrip(const std::optional<WorldCatalog::Entry>& e)
{
    if (!m_galaxyOn) return;
    StripView::Head h;
    const QString key = e ? astroOf(*e) : QString();
    if (e) {
        const QString self = selfAstro(*e);
        h.name = self.isEmpty() ? e->name : m_galaxy->label(self);
        h.kind = headKind(*e);
        h.html = headHtml(*e).join(QStringLiteral("<br>"));
        h.editable = WorldCatalog::canCreate(e->kind);
        const auto kind = m_galaxy->kindOf(self);
        if (self.isEmpty() || kind == GK::Galaxy) h.icon = self.isEmpty() ? m_catalog.portrait(*e, 56, devicePixelRatioF(), m_year) : QPixmap();
        else if (kind != GK::Place) h.icon = astroIcon(self, 56);
    }
    for (StripView* v : { m_strip, m_galMap }) {
        v->setEventMark(e && e->kind == K::Event);
        v->setKey(key);
        v->setHead(h);
    }
    placeStrip();
    syncTools();
}

// key: a chave do astro, "GAL" ou "place:<id>"
void CriadorWindow::pickAstro(const QString& key, bool keepSearch)
{
    const QString id = key.startsWith(QLatin1String("place:")) ? key.mid(6) : m_galaxy->placeOf(key);
    if (id.isEmpty()) return;
    if (m_article) m_article->flush();
    m_kind = K::Place;
    m_selected = id;
    if (!keepSearch) m_search->clear();
    if (m_view != QStringLiteral("gal")) m_view = QStringLiteral("ficha");   // na aba Galáxia, escolher não sai dela
    rebuildRail();
    rebuildList();
    rebuildPage();
    rebuildTabs();
    rebuildView();
    m_scroll->verticalScrollBar()->setValue(0);
    if (m_always && m_view == QStringLiteral("ficha") && m_galaxy->isWorld(key)) m_strip->setNear(true);
}

void CriadorWindow::rebuildTree()
{
    QList<QPair<QString, QString>> others;
    if (m_galaxy->loaded())
        for (const auto& e : m_catalog.entries(K::Place))
            if (m_galaxy->keyOfPlace(e.id).isEmpty()) others.append({ e.id, e.name });
    m_tree->setOthers(others);
    m_tree->setFilter(m_filter.trimmed());
    m_tree->rebuild();
    const QString key = m_selected.isEmpty() ? QString() : m_galaxy->keyOfPlace(m_selected);
    const QString row = m_selected.isEmpty() ? QString() : key.isEmpty() ? AstroTree::placeRow(m_selected) : key;
    m_tree->setCurrent(row, row != m_treeRow);   // só rola até ele quando muda
    m_treeRow = row;
}

// ---------------------------------------------------------------- criar e tirar

void CriadorWindow::createAstro(int kind, const QString& parent, const QString& form)
{
    QString key;
    switch (GK(kind)) {
    case GK::Region: key = m_galaxy->createRegion(); break;
    case GK::System: key = m_galaxy->createSystem(parent); break;
    case GK::Planet: key = m_galaxy->createPlanet(parent); break;
    case GK::Moon: key = m_galaxy->createMoon(parent); break;
    case GK::Place: key = m_galaxy->createPlace(parent); break;
    case GK::Build: key = m_galaxy->createBuild(parent, form.toStdString()); break;
    default: break;
    }
    if (key.isEmpty()) return;
    m_search->clear();
    if (GK(kind) == GK::Planet && m_strip->toolsShown() && m_strip->sysShown() == parent) {   // no sistema de perto, o planeta novo aparece ali mesmo
        refreshAll();
        m_tools->startRename(key);
        return;
    }
    pickAstro(key);
    if (m_strip->isNear() && GK(kind) == GK::Moon) m_strip->zoomAtMost(.6);   // a lua nova aparece inteira
    focusName();
}
// O nome da ficha pronto pra digitar. O refazer que estiver marcado sai antes, senão ele rouba o cursor.
void CriadorWindow::focusName()
{
    if (m_refreshTimer->isActive()) { m_refreshTimer->stop(); refreshAll(); }
    if (m_strip->isNear()) {
        syncTools();
        const auto e = m_catalog.entry(m_kind, m_selected);
        const QString key = e ? selfAstro(*e) : QString();
        if (m_strip->toolsShown() && m_tools->lists(key)) m_tools->startRename(key);   // na linha dela, como no Lab
        else m_strip->editName();
        return;
    }
    if (auto* edit = m_scroll->widget() ? m_scroll->widget()->findChild<QLineEdit*>(QStringLiteral("crNameEdit")) : nullptr) {
        m_scroll->verticalScrollBar()->setValue(0);
        edit->setFocus();
        edit->selectAll();
    }
}

void CriadorWindow::fillAstroAdd(QMenu* menu, const QString& key)
{
    const auto put = [&](const QString& text, GK kind) { menu->addAction(text, this, [this, kind, key]() { createAstro(int(kind), key); }); };
    switch (m_galaxy->kindOf(key)) {
    case GK::Galaxy: case GK::None: case GK::Region:
        put(tr("Sistema"), GK::System);
        put(tr("Mundo solto"), GK::Planet);
        break;
    case GK::System: put(tr("Planeta"), GK::Planet); break;
    case GK::Planet: case GK::Moon: {
        if (m_galaxy->kindOf(key) == GK::Planet) put(tr("Lua"), GK::Moon);
        put(tr("Lugar"), GK::Place);
        if (m_galaxy->kindOf(key) == GK::Planet) fillBuildMenu(menu->addMenu(tr("Construção")), key);
        break;
    }
    case GK::Place: put(tr("Lugar"), GK::Place); break;
    default: break;
    }
}
void CriadorWindow::fillBuildMenu(QMenu* menu, const QString& key)
{
    for (const char* f : FORMS) {
        const galaxy::StructDef* d = galaxy::structOf(f);
        if (!d) continue;
        const QString form = QString::fromLatin1(f);
        menu->addAction(QIcon(QPixmap::fromImage(m_globes->model(f, 91, 24, devicePixelRatioF()))), QCoreApplication::translate("galaxy::Catalog", d->name), this,
                        [this, key, form]() { createAstro(int(GK::Build), key, form); });
    }
}

// "+ Novo": o que se cria depende do que está aberto
void CriadorWindow::astroNewMenu()
{
    const auto e = m_catalog.entry(m_kind, m_selected);
    const QString key = e ? selfAstro(*e) : QString();
    QMenu menu(m_newBtn);
    menu.addAction(tr("Território"), this, [this]() { createAstro(int(GK::Region), QString()); });
    // dentro de: quem está aberto, e os de fora dele até a galáxia
    QStringList chain;
    for (QString k = key; !k.isEmpty(); k = m_galaxy->parentOf(k)) chain << k;
    chain << QStringLiteral("GAL");
    for (const QString& k : chain) {
        const GK kind = m_galaxy->kindOf(k);
        if (kind == GK::Build) continue;
        menu.addSection(k == QLatin1String("GAL") ? tr("No espaço aberto") : tr("Em %1").arg(m_galaxy->label(k)));
        fillAstroAdd(&menu, k);
    }
    menu.exec(m_newBtn->mapToGlobal(QPoint(0, m_newBtn->height())));
}

void CriadorWindow::astroMenu(const QString& row, const QPoint& global)
{
    QMenu menu(m_tree);
    if (row.isEmpty() || row == GalaxyWorld::openSpace() || row == AstroTree::wildRow()) {
        if (row.isEmpty()) menu.addAction(tr("Território"), this, [this]() { createAstro(int(GK::Region), QString()); });
        fillAstroAdd(&menu, QStringLiteral("GAL"));
    } else if (row.startsWith(QLatin1String("place:"))) {
        menu.addAction(tr("Abrir a ficha"), this, [this, row]() { pickAstro(row, true); });
    } else if (m_galaxy->exists(row)) {
        const bool world = m_galaxy->isWorld(row);
        if (world || m_galaxy->kindOf(row) == GK::System)
            menu.addAction(tr("Ver de perto"), this, [this, row, world]() {
                pickAstro(row);
                if (m_view != QStringLiteral("ficha")) setView(QStringLiteral("ficha"));
                m_strip->setNear(true);
                m_strip->focusWorld(world ? row : QString());
            });
        menu.addAction(tr("Renomear"), this, [this, row]() { pickAstro(row); focusName(); });
        if (m_galaxy->kindOf(row) != GK::Build) {
            menu.addSection(tr("Criar dentro"));
            fillAstroAdd(&menu, row);
        }
        menu.addSeparator();
        menu.addAction(tr("Tirar da galáxia"), this, [this, row]() { removeAstro(row); });
    } else return;
    if (!menu.isEmpty()) menu.exec(global);
}

// ---------------------------------------------------------------- a ficha

QPixmap CriadorWindow::astroIcon(const QString& key, int px) const
{
    const qreal dpr = devicePixelRatioF();
    switch (m_galaxy->kindOf(key)) {
    case GK::System: return QPixmap::fromImage(m_globes->starBall(m_galaxy->starColor(key), px, dpr));
    case GK::Planet: case GK::Moon: if (const galaxy::Body* b = m_galaxy->bodyOf(key)) return QPixmap::fromImage(m_globes->ball(*b, px, dpr)); break;
    case GK::Build: if (const galaxy::Build* b = m_galaxy->buildOf(key)) return QPixmap::fromImage(m_globes->model(b->type, b->seed, px, dpr)); break;
    default: break;
    }
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_galaxy->kindOf(key) == GK::Region) {
        const galaxy::Ref o = m_galaxy->doc()->resolve(key);
        p.setPen(Qt::NoPen);
        p.setBrush(o.region ? QColor(o.region->color) : Qt::gray);
        p.drawRoundedRect(QRectF(px / 2. - 6, px / 2. - 6, 12, 12), 4, 4);
    } else {
        p.setPen(QPen(tc(Theme::textMuted()), 2));
        p.drawEllipse(QPointF(px / 2., px / 2.), 4, 4);
    }
    return pm;
}

// O título da ficha, na coluna dela (a faixa tomou o lugar do cabeçalho)
QWidget* CriadorWindow::buildGalaxyTitle(const WorldCatalog::Entry& e)
{
    const qreal dpr = devicePixelRatioF();
    const QString key = selfAstro(e);
    auto* head = new QWidget;
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 8, 0, 4);
    hl->setSpacing(14);
    const bool hasImg = !m_catalog.bannerImage(e).isNull();
    if (e.kind == K::Character || (hasImg && (e.kind == K::Place || WorldStore::isOwnKind(e.kind)))) {
        auto* av = new QLabel(head);
        av->setPixmap(m_catalog.portrait(e, 74, dpr, m_year));
        av->setFixedSize(74, 74);
        hl->addWidget(av, 0, Qt::AlignTop);
    }
    auto* texts = new QWidget(head);
    auto* tl = new QVBoxLayout(texts);
    tl->setContentsMargins(0, 0, 0, 0);
    tl->setSpacing(2);
    const QString name = key.isEmpty() ? e.name : m_galaxy->label(key);
    if (WorldCatalog::canCreate(e.kind)) {
        auto* ed = new QLineEdit(name, texts);
        ed->setObjectName(QStringLiteral("crNameEdit"));
        ed->setFont(serifPx(30));
        ed->setStyleSheet(QStringLiteral("padding:0;"));
        ed->setTextMargins(-3, 0, 0, 0);   // alinha com o resto da coluna
        ed->setCursorPosition(0);
        const WorldCatalog::Entry copy = e;
        connect(ed, &QLineEdit::returnPressed, ed, [ed]() { ed->clearFocus(); });
        connect(ed, &QLineEdit::editingFinished, this, [this, ed, copy, name]() {
            const QString t = ed->text().trimmed();
            if (!t.isEmpty() && t != name) renameEntry(copy, t);
        });
        tl->addWidget(ed);
    } else {
        auto* l = new QLabel(name, texts);
        l->setObjectName(QStringLiteral("crName"));
        l->setFont(serifPx(30));
        l->setWordWrap(true);
        tl->addWidget(l);
    }
    auto* subRow = new QWidget(texts);
    auto* sl = new FlowLayout(subRow, 8);
    auto* subL = new QLabel(headKind(e), subRow);
    subL->setObjectName(QStringLiteral("crSub"));
    subL->setMinimumHeight(24);
    sl->addWidget(subL);
    const auto act = [&](const QString& text, std::function<void()> fn) {
        auto* b = new QToolButton(subRow);
        b->setObjectName(QStringLiteral("crAdd"));
        b->setText(text);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [fn]() { fn(); });
        sl->addWidget(b);
    };
    if (e.kind == K::Character && !e.drawerKey.isEmpty()) {
        const QString dk = e.drawerKey, id = e.id;
        act(tr("abrir na gaveta"), [this, dk, id]() { emit openCharacterSheetRequested(dk, id); });
    }
    if (WorldStore::isOwnKind(e.kind) || e.kind == K::Place) {
        const WorldCatalog::Entry copy = e;
        act(hasImg ? tr("trocar imagem") : tr("pôr imagem"), [this, copy]() { changeImage(copy); });
        if (hasImg) act(tr("tirar imagem"), [this, copy]() {
            if (WorldStore::isOwnKind(copy.kind)) { if (auto* w = m_catalog.sources().world) w->clearEntityImage(copy.id); }
            else if (auto* p = m_catalog.sources().places) p->updateTerritorioAvatar(copy.id, QString());
        });
    }
    tl->addWidget(subRow);
    const QString css = QStringLiteral("<style>a{color:%1;font-weight:600;}</style>").arg(Theme::textPrimary());
    for (const QString& html : headHtml(e)) {
        auto* st = new QLabel(css + html, texts);
        st->setObjectName(QStringLiteral("crStatus"));
        st->setTextFormat(Qt::RichText);
        st->setWordWrap(true);
        st->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
        connect(st, &QLabel::linkActivated, this, &CriadorWindow::openLink);
        tl->addWidget(st);
    }
    hl->addWidget(texts, 1);
    return head;
}

// Um astro clicável, com o ícone dele
QToolButton* CriadorWindow::astroButton(const QString& key, QWidget* parent)
{
    auto* b = new QToolButton(parent);
    b->setObjectName(QStringLiteral("crAstro"));
    b->setIcon(QIcon(astroIcon(key, 24)));
    b->setIconSize(QSize(24, 24));
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setText(QFontMetrics(b->font()).elidedText(m_galaxy->label(key), Qt::ElideRight, 220));
    b->setToolTip(m_galaxy->label(key) + QStringLiteral(" · ") + m_galaxy->kindName(key));
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QToolButton::clicked, this, [this, key]() { pickAstro(key); });
    return b;
}
// O que tem dentro, e os botões de pôr mais
QWidget* CriadorWindow::buildInside(const QString& key, const QString& title, const QStringList& kids)
{
    QVBoxLayout* v;
    auto* sec = section(v);
    v->addWidget(sectionTitle(title, sec));
    auto* box = new QWidget(sec);
    auto* fl = new FlowLayout(box, 6);
    int shown = 0;
    for (const QString& k : kids) {
        if (shown++ >= 60) break;   // galáxia gerada: o resto está na árvore
        fl->addWidget(astroButton(k, box));
    }
    if (kids.size() > 60) {
        auto* l = new QLabel(tr("e mais %1 na árvore").arg(kids.size() - 60), box);
        l->setObjectName(QStringLiteral("crMuted"));
        fl->addWidget(l);
    }
    if (m_galaxy->kindOf(key) == GK::Galaxy) {
        const int wild = int(m_galaxy->loose().size() - m_galaxy->looseMine().size());
        if (wild > 0) {
            auto* l = new QLabel(wild == 1 ? tr("e mais 1 sistema que você ainda não tocou") : tr("e mais %1 sistemas que você ainda não tocou").arg(wild), box);
            l->setObjectName(QStringLiteral("crMuted"));
            fl->addWidget(l);
        }
    }
    const auto add = [&](const QString& text, GK kind) {
        auto* b = new QToolButton(box);
        b->setObjectName(QStringLiteral("crAstroAdd"));
        b->setText(QStringLiteral("+ ") + text);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [this, b, kind, key]() {
            if (kind != GK::Build) { createAstro(int(kind), key); return; }
            QMenu menu(b);
            fillBuildMenu(&menu, key);
            menu.exec(b->mapToGlobal(QPoint(0, b->height())));
        });
        fl->addWidget(b);
    };
    switch (m_galaxy->kindOf(key)) {
    case GK::Galaxy: case GK::Region: add(tr("Sistema"), GK::System); add(tr("Mundo solto"), GK::Planet); break;
    case GK::System: add(tr("Planeta"), GK::Planet); break;
    case GK::Planet: add(tr("Lua"), GK::Moon); add(tr("Construção"), GK::Build); add(tr("Lugar"), GK::Place); break;
    case GK::Moon: case GK::Place: add(tr("Lugar"), GK::Place); break;
    default: break;
    }
    v->addWidget(box);
    return sec;
}

// Os fatos que a galáxia sabe: onde fica, a estrela, o modelo
QWidget* CriadorWindow::buildAstroFacts(const QString& key)
{
    QVBoxLayout* v;
    auto* sec = section(v);
    const GK kind = m_galaxy->kindOf(key);
    v->addWidget(sectionTitle(kind == GK::System ? tr("Sistema") : kind == GK::Place ? tr("Lugar") : kind == GK::Build ? tr("Construção") : tr("Mundo"), sec));
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(4);
    grid->setColumnMinimumWidth(0, 118);
    grid->setColumnStretch(1, 1);
    int row = 0;
    const auto put = [&](const QString& label, QWidget* w) {
        auto* l = new QLabel(label, sec);
        l->setObjectName(QStringLiteral("crFieldLabel"));
        grid->addWidget(l, row, 0, Qt::AlignTop);
        grid->addWidget(w, row++, 1, Qt::AlignLeft);
    };
    const auto text = [&](const QString& label, const QString& val) {
        if (val.isEmpty()) return;
        auto* l = new QLabel(val, sec);
        l->setObjectName(QStringLiteral("crValue"));
        l->setWordWrap(true);
        put(label, l);
    };
    const auto linkTo = [&](const QString& label, const QString& k, const QString& none) {
        if (k.isEmpty()) { text(label, none); return; }
        auto* b = new QToolButton(sec);
        b->setObjectName(QStringLiteral("crChip"));
        b->setText(m_galaxy->label(k));
        b->setIcon(QIcon(astroIcon(k, 18)));
        b->setIconSize(QSize(18, 18));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [this, k]() { pickAstro(k); });
        put(label, b);
    };
    const QString up = m_galaxy->parentOf(key);
    switch (kind) {
    case GK::System: {
        text(tr("Estrela"), m_galaxy->starName(key));
        linkTo(tr("Território"), m_galaxy->regionOf(key), tr("Nenhum"));
        int worlds = 0;
        for (const QString& k : m_galaxy->children(key)) if (m_galaxy->isWorld(k)) worlds++;
        text(tr("Mundos"), QString::number(worlds));
        break;
    }
    case GK::Build:
        linkTo(tr("Orbita"), up, tr("Espaço aberto"));
        if (const galaxy::Build* b = m_galaxy->buildOf(key)) if (const galaxy::StructDef* d = galaxy::structOf(b->type)) text(tr("Modelo"), QCoreApplication::translate("galaxy::Catalog", d->name));
        break;
    case GK::Moon: linkTo(tr("Orbita"), up, QString()); break;
    default: linkTo(tr("Fica em"), up, tr("Espaço aberto")); break;
    }
    v->addLayout(grid);
    return sec;
}

// A ficha técnica nasce recolhida, com o resumo na linha do título
QWidget* CriadorWindow::buildTech(const QString& key)
{
    const auto rows = m_galaxy->tech(key);
    if (rows.isEmpty()) return nullptr;
    QVBoxLayout* v;
    auto* sec = section(v);
    const bool open = QSettings().value(QStringLiteral("criador/fichaTecnica"), false).toBool();
    auto* head = new QWidget(sec);
    auto* hl = new QHBoxLayout(head);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(10);
    auto* b = new QToolButton(head);
    b->setObjectName(QStringLiteral("crTech"));
    b->setText(tr("Ficha técnica") + (open ? QStringLiteral(" ▾") : QStringLiteral(" ▸")));
    b->setCursor(Qt::PointingHandCursor);
    hl->addWidget(b);
    auto* sum = new QLabel(m_galaxy->techSummary(key), head);
    sum->setObjectName(QStringLiteral("crMuted"));
    hl->addWidget(sum, 1);
    v->addWidget(head);
    auto* body = new QWidget(sec);
    auto* grid = new QGridLayout(body);
    grid->setContentsMargins(0, 4, 0, 0);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(2);
    grid->setColumnMinimumWidth(0, 150);
    grid->setColumnStretch(1, 1);
    for (int i = 0; i < rows.size(); i++) {
        auto* l = new QLabel(rows[i].first, body);
        l->setObjectName(QStringLiteral("crFieldLabel"));
        auto* val = new QLabel(rows[i].second, body);
        val->setObjectName(QStringLiteral("crValue"));
        val->setWordWrap(true);
        grid->addWidget(l, i, 0, Qt::AlignTop);
        grid->addWidget(val, i, 1);
    }
    if (m_galaxy->isWorld(key)) {   // o tipo se troca aqui mesmo, sem precisar ir ver de perto
        const auto& t = Theme::Manager::instance()->current();
        auto* sw = worldSwatches(m_galaxy, m_globes, key, { tc(t.textMuted), tc(t.accentDefault), tc(t.hoverOverlay) }, body);
        grid->addWidget(sw, int(rows.size()), 0, 1, 2);
    }
    body->setVisible(open);
    v->addWidget(body);
    connect(b, &QToolButton::clicked, body, [b, body]() {
        const bool on = !body->isVisible();
        body->setVisible(on);
        b->setText(CriadorWindow::tr("Ficha técnica") + (on ? QStringLiteral(" ▾") : QStringLiteral(" ▸")));
        QSettings().setValue(QStringLiteral("criador/fichaTecnica"), on);
    });
    return sec;
}

// Na ficha da galáxia: os territórios dela
QWidget* CriadorWindow::buildRealms()
{
    QVBoxLayout* sv;
    auto* sec = section(sv);
    sv->addWidget(sectionTitle(tr("Territórios"), sec));
    for (const QString& r : m_galaxy->regions()) {
        auto* rowW = new QWidget(sec);
        auto* rl = new QHBoxLayout(rowW);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(8);
        auto* b = new QToolButton(rowW);
        b->setObjectName(QStringLiteral("crChip"));
        b->setIcon(QIcon(astroIcon(r, 18)));
        b->setIconSize(QSize(18, 18));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setText(m_galaxy->label(r));
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QToolButton::clicked, this, [this, r]() { pickAstro(r); });
        rl->addWidget(b);
        rl->addStretch(1);
        auto* n = new QLabel(tr("%1 dentro").arg(m_galaxy->children(r).size()), rowW);
        n->setObjectName(QStringLiteral("crMuted"));
        rl->addWidget(n);
        sv->addWidget(rowW);
    }
    auto* add = new QToolButton(sec);
    add->setObjectName(QStringLiteral("crAstroAdd"));
    add->setText(QStringLiteral("+ ") + tr("Território"));
    add->setCursor(Qt::PointingHandCursor);
    connect(add, &QToolButton::clicked, this, [this]() { createAstro(int(GK::Region), QString()); });
    sv->addWidget(add, 0, Qt::AlignLeft);
    return sec;
}

// Os astros entram na lista de lugares de quem liga um campo: quem for escolhido ganha ficha de verdade.
void CriadorWindow::addAstroOptions(QMenu* menu, std::function<void(const QString&)> onPick)
{
    if (!m_galaxyOn || !m_galaxy->loaded()) return;
    auto* sub = new QMenu(tr("Na galáxia"), menu);
    int n = 0;
    const std::function<void(QMenu*, const QString&)> walk = [&](QMenu* m, const QString& key) {
        if (n > 600) return;
        n++;
        const QStringList kids = m_galaxy->children(key);
        const QIcon ic(astroIcon(key, 18));
        const auto pick = [this, key, onPick]() {
            const QString id = m_galaxy->placeOf(key);
            if (id.isEmpty()) return;
            if (auto* p = m_catalog.sources().places; p && p->isProvisional(id)) p->promote(id);
            onPick(id);
        };
        if (kids.isEmpty()) { m->addAction(ic, m_galaxy->label(key), this, pick); return; }
        QMenu* in = m->addMenu(ic, m_galaxy->label(key));
        in->addAction(ic, m_galaxy->label(key), this, pick);
        in->addSeparator();
        for (const QString& k : kids) walk(in, k);
    };
    for (const QString& r : m_galaxy->regions()) walk(sub, r);
    const QStringList loose = m_galaxy->looseMine();
    for (const QString& k : loose) walk(sub, k);
    if (sub->isEmpty()) { delete sub; return; }
    QAction* first = menu->actions().isEmpty() ? nullptr : menu->actions().first();
    menu->insertMenu(first, sub);
    if (first) menu->insertSeparator(first);
}
