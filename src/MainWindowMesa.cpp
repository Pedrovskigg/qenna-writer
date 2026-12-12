// A Mesa na MainWindow (12/12/2026): cria o painel e o motor dos Recentes, liga
// os dois no resto do app e sabe abrir cada tipo de item da lista. O gesto, o
// tampo e as notas moram no MesaPanel; o arquivo é o MesaStore.

#include "MainWindow.h"

#include "CriadorWindow.h"
#include "DialogueStore.h"
#include "DocCache.h"
#include "EditorHost.h"
#include "ElementsStore.h"
#include "GanchoStore.h"
#include "GlossaryStore.h"
#include "LeftBar.h"
#include "LousaPanel.h"
#include "ManuscriptPanel.h"
#include "MarkerStore.h"
#include "MemoriesStore.h"
#include "MesaPanel.h"
#include "NotesStore.h"
#include "OnboardingTour.h"
#include "PensarioPanel.h"
#include "ProjectModel.h"
#include "RightBar.h"
#include "RecentesFeed.h"
#include "RemindersPanel.h"
#include "RemindersStore.h"
#include "SpellEditor.h"
#include "TimelinePanel.h"
#include "TopToolbar.h"
#include "WorldStore.h"

#include <QShortcut>

void MainWindow::setupMesa()
{
    recentesFeed = new RecentesFeed(this);
    recentesFeed->markers   = markerStore;
    recentesFeed->notes     = notesStore;
    recentesFeed->memories  = memoriesStore;
    recentesFeed->ganchos   = ganchoStore;
    recentesFeed->reminders = remindersStore;
    recentesFeed->glossary  = glossaryStore;
    recentesFeed->elements  = elementsStore;
    recentesFeed->project   = projectModel;
    recentesFeed->places    = territorioStore;
    recentesFeed->systems   = construtorStore;
    recentesFeed->world     = worldStore;
    recentesFeed->chapterLabel = [this](const QString& id) -> QString {
        const Chapter* ch = projectModel ? projectModel->findChapter(id) : nullptr;
        if (!ch) return QString();
        return ch->title.trimmed().isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title.trimmed();
    };
    recentesFeed->docLabel = [this](const QString& key) -> QString {
        const EditorHost::ViewMode vm = viewModeForDocKey(key);
        if (vm.type == EditorHost::ChapterDoc) return recentesFeed->chapterLabel(vm.chapterId);
        if (vm.type == EditorHost::DrawerDoc) {
            const DrawerItem* it = projectModel->findDrawerItem(vm.itemId);
            return !it ? QString() : it->title.trimmed().isEmpty() ? tr("Documento sem título") : it->title.trimmed();
        }
        if (vm.type == EditorHost::ManuscriptDoc || vm.type == EditorHost::BookDoc)
            for (const Manuscript& ms : projectModel->manuscripts())
                if (ms.id == vm.manuscriptId) return ms.title;
        return QString();
    };
    recentesFeed->connectStores();

    mesaPanel = new MesaPanel(this, recentesFeed);
    mesaPanel->setBar(toolbarHolder, toolbar);
    mesaPanel->canOpen = [this]() { return hasProjectLoaded() && !projectRoot.isEmpty() && !(m_tour && m_tour->inTour()); };
    mesaPanel->editorWidget = [this]() -> QWidget* { return editor; };
    mesaPanel->sendToPensario = [this](const QString& color, const QString& title, const QString& text) {
        return notesStore ? notesStore->addNote(color, title, text) : QString();
    };
    mesaPanel->takeFromPensario = [this](const QString& id) { if (notesStore) notesStore->removeNote(id); };
    mesaPanel->sendToLousa = [this](const CanvasCard& c) { return ensureLousaPanel()->receiveCard(c); };
    mesaPanel->takeFromLousa = [this](const QString& id) { if (lousaPanel) lousaPanel->takeBack(id); };
    mesaPanel->tipsRequested = [this]() { showPanelTips(QStringLiteral("mesa")); };
    mesaPanel->openChanged = [this](bool open) {
        // A Mesa subiu com os balões abertos: eles saem junto. No fim do passo a
        // passo, guardar a mesa é justamente o que ele pede.
        if (open || !m_toolTip || m_toolTipId != QLatin1String("mesa")) return;
        if (mesaPanel->tipsLate()) markToolTipsSeen(QStringLiteral("mesa"));
        m_toolTipId.clear();
        delete m_toolTip.data();
    };
    mesaPanel->openItem = [this](const RecentItem& it) { openRecentItem(it); };

    connect(toolbar, &TopToolbar::emptyPressed, mesaPanel, [this](const QPoint& g) { mesaPanel->pullPressed(g); });
    connect(toolbar, &TopToolbar::emptyDoubleClicked, mesaPanel, &MesaPanel::barDoubleClicked);
    connect(toolbar, &TopToolbar::hoverChanged, mesaPanel, &MesaPanel::barHover);

    auto* key = new QShortcut(QKeySequence(Qt::Key_F10), this);
    connect(key, &QShortcut::activated, this, [this]() { mesaPanel->toggle(); });
}

// Trocou de projeto: os stores já carregaram.
void MainWindow::loadMesa()
{
    if (recentesFeed) recentesFeed->setProjectRoot(projectRoot);
    if (mesaPanel) mesaPanel->setProjectRoot(projectRoot);
}

void MainWindow::unloadMesa()
{
    if (mesaPanel) mesaPanel->setProjectRoot(QString());
    if (recentesFeed) recentesFeed->setProjectRoot(QString());
}

void MainWindow::flushMesa()
{
    if (mesaPanel) mesaPanel->flush();
    if (recentesFeed) recentesFeed->flush();
}

// Clicou num item dos Recentes (ou na etiqueta de uma nota): vai até ele. O que
// sumiu não deixa a pessoa no vácuo: procura pelo texto, e se nem isso der, avisa.
void MainWindow::openRecentItem(const RecentItem& it)
{
    const QString& k = it.kind;
    auto gone = [this]() { showReminderToast(tr("Recentes"), tr("Esse item foi apagado.")); };

    if (k == QStringLiteral("marker") || k == QStringLiteral("comment")) {
        if (viewModeForDocKey(it.docKey).type == EditorHost::Disabled) {
            showReminderToast(tr("Recentes"), tr("O documento desse trecho foi apagado."));
            return;
        }
        if (markerStore)
            for (const MarkerStore::Entry& e : markerStore->allEntries().value(it.docKey))
                if (e.id == it.id) { openMarkerInEditor(it.docKey, e.start, e.end, e.text); return; }
        // O marcador saiu, mas o documento está lá (no comentário, it.text é o
        // comentário, não o trecho: abre no começo).
        if (k == QStringLiteral("marker")) openMarkerInEditor(it.docKey, 0, 0, it.text);
        else openDocKeyInEditor(it.docKey);
        return;
    }
    if (k == QStringLiteral("note")) {
        if (pensarioPanel && pensarioPanel->openNote(it.id)) return;
        gone();
        return;
    }
    if (k == QStringLiteral("memory")) {
        if (memoriesStore)
            for (const MemoriesStore::Memory& m : memoriesStore->memories())
                if (m.id == it.id) { openMemoryInEditor(m); return; }
        gone();
        return;
    }
    if (k == QStringLiteral("dialogue")) {
        if (dialogueStore)
            for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
                if (d.id == it.id) { openDialogueInEditor(d); return; }
        gone();
        return;
    }
    if (k == QStringLiteral("gancho")) {
        const GanchoStore::Gancho* g = ganchoStore ? ganchoStore->find(it.id) : nullptr;
        if (g) openGanchoPassage(g->plant);
        else gone();
        return;
    }
    if (k == QStringLiteral("reminder")) {
        if (!remindersPanel || !toolbar) return;
        Qt::Edge side = toolbar->barSide();
        const QRect anchor = reminderAnchor(&side);
        remindersPanel->showNear(anchor, side);
        return;
    }
    if (k == QStringLiteral("glossary")) {
        if (pensarioPanel) pensarioPanel->openGlossaryTerm(it.id);
        return;
    }
    if (k == QStringLiteral("element")) {
        if (projectModel)
            for (const Drawer& d : projectModel->drawers())
                for (const DrawerItem& item : d.items)
                    if (item.elementId == it.id || item.id == it.id) { openDocKeyInEditor(DocCache::itemKey(item.id)); return; }
        gone();
        return;
    }
    if (k == QStringLiteral("doc")) {
        if (projectModel && projectModel->findDrawerItem(it.id)) openDocKeyInEditor(DocCache::itemKey(it.id));
        else gone();
        return;
    }
    if (k == QStringLiteral("chapter") || k == QStringLiteral("sequence")) {
        const Chapter* ch = projectModel ? projectModel->findChapter(it.id) : nullptr;
        if (ch) openDocKeyInEditor(DocCache::chapterKey(ch->manuscriptId, ch->id));
        else gone();
        return;
    }
    if (k == QStringLiteral("scene")) {
        if (projectModel)
            for (const Chapter& ch : projectModel->chapters())
                for (int i = 0; i < ch.scenes.size(); ++i)
                    if (ch.scenes.at(i).id == it.id) {
                        reopenSourceLocation(QStringLiteral("scene"), ch.id, i, ch.manuscriptId, QString(), QString());
                        return;
                    }
        gone();
        return;
    }
    if (k == QStringLiteral("book")) {   // o livro abre no primeiro capítulo
        const QList<const Chapter*> chs = projectModel && projectModel->findManuscript(it.id)
            ? projectModel->orderedChaptersForManuscript(it.id) : QList<const Chapter*>();
        if (projectModel && projectModel->findManuscript(it.id)) projectModel->setActiveManuscriptId(it.id);
        else { gone(); return; }
        if (!chs.isEmpty()) openDocKeyInEditor(DocCache::chapterKey(chs.first()->manuscriptId, chs.first()->id));
        else if (manuscriptPanel) manuscriptPanel->open();
        return;
    }
    if (k == QStringLiteral("place")) {
        if (territorioStore && territorioStore->territorio(it.id)) openCriadorPlace(it.id, QString());
        else gone();
        return;
    }
    if (k == QStringLiteral("system")) {
        if (construtorStore && construtorStore->system(it.id)) openCriadorSystem(it.id, QString());
        else gone();
        return;
    }
    if (const auto wk = WorldStore::kindFromId(k); wk && WorldStore::isOwnKind(*wk)) {
        const WorldStore::Entity* en = worldStore ? worldStore->entity(it.id) : nullptr;
        if (!en || en->trashedAt > 0) { gone(); return; }
        CriadorWindow* w = ensureCriadorWindow();
        if (rightBar) rightBar->watchPanel(RightBar::Construtor, w);
        w->show();
        w->raise();
        w->activateWindow();
        w->openEntry(*wk, it.id);
        return;
    }
    if (k == QStringLiteral("event")) {
        TimelinePanel* t = ensureTimelinePanel();
        t->show();
        t->raise();
        t->activateWindow();
        if (leftBar) leftBar->setActiveFixedAction(LeftBar::Timeline);
        t->revealEvent(it.id);
        return;
    }
    if (k == QStringLiteral("lousa")) {
        LousaPanel* l = ensureLousaPanel();
        l->show();
        l->raise();
        l->activateWindow();
        if (leftBar) leftBar->setActiveFixedAction(LeftBar::Whiteboard);
        l->revealCard(it.docKey, it.id);
    }
}
