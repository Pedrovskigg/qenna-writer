// Ganchos na MainWindow (06/12/2026): marcar o trecho pelo menu de seleção,
// cumprir, e reabrir o trecho a partir do painel. O resto (lista, fios) mora
// no GanchosPanel; o arquivo é o GanchoStore.

#include "MainWindow.h"

#include "DocCache.h"
#include "EditorHost.h"
#include "GanchoPopup.h"
#include "GanchosPanel.h"
#include "ProjectModel.h"
#include "RightBar.h"
#include "SpellEditor.h"
#include "TopToolbar.h"

#include <QDateTime>
#include <QRegularExpression>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>

namespace {

// Nome sugerido: as primeiras palavras do trecho, sem a pontuação do fim.
QString suggestGanchoName(const QString& text)
{
    const QString firstLine = text.section(QLatin1Char('\n'), 0, 0).simplified();
    QStringList words = firstLine.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    // travessão de fala no começo não entra no nome
    while (!words.isEmpty() && (words.first() == QStringLiteral("—") || words.first() == QStringLiteral("-")))
        words.removeFirst();
    QString name = words.mid(0, 6).join(QLatin1Char(' '));
    if (name.size() > 48) name = name.left(48).trimmed();
    static const QRegularExpression tail(QStringLiteral("[\\s.,;:!?…—\\-]+$"));
    name.remove(tail);
    if (!name.isEmpty()) name[0] = name.at(0).toUpper();
    return name;
}

} // namespace

bool MainWindow::ganchoPassageFromSelection(GanchoStore::Passage* out, QString* sourceLabel, QPoint* anchor)
{
    if (!editor || !editorHost || !projectModel || !out) return false;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return false;

    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    raw.replace(QChar(0x2028), QChar('\n'));
    const QString text = raw.trimmed();
    if (text.isEmpty()) return false;

    const EditorHost::ViewMode vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) {
        showReminderToast(tr("Ganchos"),
            tr("Ganchos ficam nos capítulos do manuscrito. Abra um capítulo e selecione o trecho lá."));
        return false;
    }
    GanchoStore::Passage p;
    p.text = text;
    p.manuscriptId = vm.manuscriptId;
    p.chapterId = vm.chapterId;
    if (vm.type == EditorHost::SceneDoc) {
        p.sourceType = QStringLiteral("scene");
        p.sceneIndex = vm.sceneIndex;
    } else {
        p.sourceType = QStringLiteral("chapter");
    }
    if (p.manuscriptId.isEmpty())
        if (const Chapter* ch = projectModel->findChapter(p.chapterId)) p.manuscriptId = ch->manuscriptId;
    *out = p;

    if (sourceLabel) *sourceLabel = ganchosPanel ? ganchosPanel->chapterLong(p) : QString();
    if (anchor) {
        QTextCursor end(editor->document());
        end.setPosition(cur.selectionEnd());
        const QRect r = editor->cursorRect(end);
        *anchor = editor->viewport()->mapToGlobal(r.bottomLeft()) + QPoint(0, 6);
    }
    return true;
}

void MainWindow::markSelectionAsGancho()
{
    if (!ganchoStore || !ganchoPopup) return;
    GanchoStore::Passage p;
    QString label;
    QPoint at;
    if (!ganchoPassageFromSelection(&p, &label, &at)) return;
    m_pendingGancho = p;
    ganchoPopup->presentCreate(at, p.text, label, suggestGanchoName(p.text));
}

void MainWindow::fulfillGanchoFromSelection()
{
    if (!ganchoStore || !ganchoPopup || !ganchosPanel) return;
    GanchoStore::Passage p;
    QString label;
    QPoint at;
    if (!ganchoPassageFromSelection(&p, &label, &at)) return;

    QVector<GanchoPopup::Option> open, paid;
    for (const GanchoStore::Gancho& g : ganchoStore->ganchos()) {
        GanchoPopup::Option o;
        o.id = g.id;
        o.title = g.name;
        if (g.state == GanchoStore::State::Open) {
            o.subtitle = QStringLiteral("%1 · %2").arg(ganchosPanel->chapterTag(g.plant), ganchosPanel->waitingText(g));
            if (g.dueIn > 0) o.subtitle += QStringLiteral(" · ") + ganchosPanel->openStatusText(g);
            open.append(o);
        } else if (g.state == GanchoStore::State::Paid) {
            o.subtitle = tr("cumprido no %1").arg(ganchosPanel->chapterTag(g.pay));
            paid.append(o);
        }
    }
    m_pendingGancho = p;
    ganchoPopup->presentFulfill(at, p.text, label, open, paid);
}

void MainWindow::ganchoNoticeAfterChange(const QString& id)
{
    if (ganchosPanel && ganchosPanel->isPanelOpen()) {
        ganchosPanel->focusGancho(id);
    } else {
        if (ganchosPanel) ganchosPanel->focusGancho(id);   // já abre nele
        if (rightBar && rightBar->isVisible()) rightBar->pulseGanchosBadge();
    }
}

void MainWindow::checkGanchoDeadlines()
{
    if (!ganchoStore || !ganchosPanel || !editorHost || !projectModel) return;
    // Onde a pessoa está escrevendo agora (no livro inteiro, o capítulo do cursor).
    const EditorHost::ViewMode vm = editorHost->scopeViewMode();
    if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) return;
    const Chapter* here = projectModel->findChapter(vm.chapterId);
    if (!here) return;
    int hereAt = -1;
    const QList<const Chapter*> order = projectModel->orderedChaptersForManuscript(here->manuscriptId);
    for (int i = 0; i < order.size(); ++i)
        if (order.at(i) && order.at(i)->id == here->id) { hereAt = i; break; }
    if (hereAt < 0) return;

    // Chegou no capítulo do prazo (ou passou dele) e o gancho segue aberto:
    // avisa uma vez por gancho. Mudar o prazo ou reabrir arma o aviso de novo.
    QStringList names;
    QList<int> dues;
    QStringList ids;
    for (const GanchoStore::Gancho& g : ganchoStore->ganchos()) {
        if (g.state != GanchoStore::State::Open || g.dueIn <= 0 || g.warned) continue;
        // Acabou de ser marcado (com o prazo já vencido): não atropela o aviso
        // de "Gancho marcado"; avisa na próxima troca de capítulo.
        if (g.createdAt > 0 && QDateTime::currentMSecsSinceEpoch() - g.createdAt < 8000) continue;
        const Chapter* pc = projectModel->findChapter(g.plant.chapterId);
        if (!pc || pc->manuscriptId != here->manuscriptId) continue;
        const int d = ganchosPanel->dueOrdinal(g);
        if (d < 0 || hereAt < d) continue;
        names << g.name;
        dues << d;
        ids << g.id;
    }
    if (ids.isEmpty()) return;
    for (const QString& id : std::as_const(ids)) ganchoStore->markWarned(id);

    if (ids.size() == 1) {
        showReminderToast(tr("Gancho em aberto"),
            tr("“%1” era pra fechar até o cap. %2 e ainda está aberto.").arg(names.first()).arg(dues.first() + 1));
    } else {
        QStringList quoted;
        for (const QString& n : std::as_const(names)) quoted << QStringLiteral("“%1”").arg(n);
        showReminderToast(tr("Ganchos em aberto"),
            tr("%1 ganchos passaram do prazo e ainda estão abertos: %2.").arg(ids.size()).arg(quoted.join(QStringLiteral(", "))));
    }
    if (ganchosPanel->isPanelOpen()) ganchosPanel->refresh();
    else if (rightBar && rightBar->isVisible()) rightBar->pulseGanchosBadge();
}

void MainWindow::openGanchoPassage(const GanchoStore::Passage& p)
{
    if (!editorHost || !editor || !projectModel) return;
    if (!projectModel->findChapter(p.chapterId)) {
        showReminderToast(tr("Ganchos"), tr("O capítulo desse trecho foi apagado."));
        return;
    }

    // Livro inteiro aberto com o capítulo dentro: só rola até ele. Senão abre o
    // capítulo (ou a cena, se ela ainda existir).
    const QString key = DocCache::chapterKey(p.manuscriptId, p.chapterId);
    if (editorHost->isBook() && editorHost->showsKey(key)) {
        editorHost->scrollToChapter(p.chapterId);
    } else {
        EditorHost::ViewMode vm;
        vm.manuscriptId = p.manuscriptId;
        vm.chapterId = p.chapterId;
        if (p.sourceType == QLatin1String("scene") && p.sceneIndex >= 0
            && projectModel->findScene(p.chapterId, p.sceneIndex)) {
            vm.type = EditorHost::SceneDoc;
            vm.sceneIndex = p.sceneIndex;
        } else {
            vm.type = EditorHost::ChapterDoc;
        }
        editorHost->setViewMode(vm);
    }

    // O trecho é procurado pelo texto (a posição muda a cada tecla): a
    // primeira linha, até 60 letras; não achando, só o começo dela.
    QString query = p.text.section(QLatin1Char('\n'), 0, 0).trimmed();
    if (query.size() > 60) query = query.left(60);
    const QString chapterId = p.chapterId;
    QTimer::singleShot(140, this, [this, query, chapterId]() {
        if (!editor || !editorHost || query.isEmpty()) return;
        QTextDocument* doc = editor->document();
        int from = 0, to = doc->characterCount();
        if (editorHost->isBook()) {
            for (const EditorHost::BookPart& part : editorHost->bookParts())
                if (part.chapterId == chapterId) { from = part.firstPos; to = part.endPos; break; }
        }
        auto findIn = [&](const QString& q) {
            const QTextCursor c = doc->find(q, from);
            return (!c.isNull() && c.selectionEnd() <= to + 1) ? c : QTextCursor();
        };
        QTextCursor c = findIn(query);
        if (c.isNull() && query.size() > 24) c = findIn(query.left(24));
        if (c.isNull()) {
            QTextCursor at(doc);
            at.setPosition(qBound(0, from, doc->characterCount() - 1));
            editor->setTextCursor(at);
            editor->ensureCursorVisible();
            showReminderToast(tr("Ganchos"),
                tr("O trecho mudou desde que foi marcado. Abri o capítulo dele."));
            return;
        }
        editor->setTextCursor(c);
        editor->ensureCursorVisible();
        editor->setFocus();
    });
}
