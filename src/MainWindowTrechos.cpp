// Trechos na MainWindow (23/12/2026, desenho do Pe, Lab "Trechos"): marcar a
// seleção como Incerto ou Reescrita, o balão que abre no clique, as versões no
// mesmo lugar, o "ler sem o trecho" (o trecho some da tela e vira [...], sem
// sair do arquivo) e o painel da barra direita.
// "Revisar depois" é o marcador-tarefa que já existe (MarkerStore).
// O arquivo é o TrechoStore; o capítulo em si não ganha nada no HTML.

#include "MainWindow.h"

#include "EditorHost.h"
#include "LampChrome.h"
#include "MarkerHoverPopup.h"
#include "MarkerPickPopup.h"
#include "MarkerStore.h"
#include "PanelMotion.h"
#include "ProjectModel.h"
#include "ProjectSaver.h"
#include "SpellEditor.h"
#include "SpellHighlighter.h"
#include "Theme.h"
#include "TopToolbar.h"
#include "TrechoPopup.h"
#include "TrechoStore.h"
#include "TrechosPanel.h"
#include "WordCounter.h"

#include <QAbstractTextDocumentLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextLayout>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTimer>

namespace {

QVector<EditorHost::BookPart> partsOf(EditorHost* host)
{
    return host && host->isBook() ? host->bookParts() : QVector<EditorHost::BookPart>();
}

bool isChapterKey(const QString& key)
{
    return key.startsWith(QStringLiteral("ch:"));
}

TrechoStore::Range rangeOf(QTextDocument* doc, const QString& id)
{
    for (const TrechoStore::Range& r : TrechoStore::rangesIn(doc))
        if (r.id == id) return r;
    return {};
}

QHash<QString, int> exclusionSnapshot(TrechoStore* store)
{
    QHash<QString, int> out;
    if (!store) return out;
    for (const TrechoStore::Entry& e : store->visibleEntries())
        if (e.type == TrechoStore::Type::Incerto && !e.countWords)
            out[e.docKey + QLatin1Char('#') + QString::number(e.sceneIndex)] += e.text.size();
    return out;
}

} // namespace

void MainWindow::setupTrechos(QWidget* container)
{
    trechoStore = new TrechoStore(this);
    trechoPopup = new TrechoPopup(this);
    connect(trechoPopup, &TrechoPopup::actionRequested, this,
            [this](const QString& id, TrechoPopup::Action a, int arg) { onTrechoAction(id, int(a), arg); });

    trechosPanel = new TrechosPanel(projectModel, trechoStore, markerStore, container);
    LampChrome::markDrawer(trechosPanel);
    connect(trechosPanel, &TrechosPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("trechos")); });
    trechosPanel->setTopInset(chromeInset(Qt::TopEdge));
    trechosPanel->setRightInset(chromeInset(Qt::RightEdge));
    trechosPanel->raise();
    PanelMotion::installFromEdge(trechosPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(trechosPanel, Qt::RightEdge); });
    connect(trechosPanel, &TrechosPanel::itemActivated, this, &MainWindow::openTrechoInEditor);
    connect(toolbar, &TopToolbar::trechosToggleRequested, this, [this]() {
        updatePanelInsets();
        if (trechosPanel) trechosPanel->togglePanel();
    });

    trechoVisualTimer = new QTimer(this);
    trechoVisualTimer->setSingleShot(true);
    trechoVisualTimer->setInterval(220);
    connect(trechoVisualTimer, &QTimer::timeout, this, &MainWindow::refreshTrechoVisuals);

    // Contagem: o incerto "fora da conta" sai do número do capítulo e da cena.
    if (wordCounter) {
        wordCounter->setExcludedWordsProvider([this](const QString& chapterId, int sceneIndex) {
            return trechoStore ? trechoStore->excludedWords(chapterId, sceneIndex) : 0;
        });
    }
    auto lastExcl = std::make_shared<QHash<QString, int>>();
    connect(trechoStore, &TrechoStore::changed, this, [this, lastExcl]() {
        scheduleTrechoVisuals();
        const QHash<QString, int> now = exclusionSnapshot(trechoStore);
        if (now != *lastExcl) {
            *lastExcl = now;
            if (wordCounter) wordCounter->refreshExclusions();
        }
    });

    // Mesmo ciclo dos marcadores: reencontra ao carregar, lê de volta ao gravar.
    connect(editorHost, &EditorHost::contentLoaded, this, [this]() {
        if (trechoPopup) trechoPopup->hide();
        trechoHoverId.clear();
        trechoHiddenIds.clear();   // outro documento: tudo volta à vista
        trechoHiddenHits.clear();
        applyTrechosToEditor();
        if (trechosPanel && editorHost) trechosPanel->setCurrentChapter(editorHost->viewMode().chapterId);
    });
    connect(editorHost, &EditorHost::contentFlushed, this, [this](const QString& key) {
        if (!trechoStore || !editor || !editorHost || editorHost->isBook() || !isChapterKey(key)) return;
        const EditorHost::ViewMode vm = editorHost->viewMode();
        const bool scene = vm.type == EditorHost::SceneDoc && vm.sceneIndex >= 0;
        trechoStore->captureFromDocument(key, editor->document(), 0, -1, scene ? vm.sceneIndex : -1, !scene);
    });
    connect(editorHost, &EditorHost::chapterDocFlushed, this, [this](const QString& key, QTextDocument* doc) {
        if (trechoStore && doc && isChapterKey(key)) trechoStore->captureFromDocument(key, doc);
    });
    connect(projectSaver, &ProjectSaver::projectSaved, this, [this]() {
        if (trechoStore) trechoStore->save();
    });
    connect(editor->document(), &QTextDocument::contentsChange, this, [this](int, int, int) {
        scheduleTrechoVisuals();
    });
    connect(editor, &QTextEdit::textChanged, this, [this]() {
        if (trechoPopup && trechoPopup->isVisible()) trechoPopup->hide();
        trechoHoverId.clear();
    });
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &MainWindow::scheduleTrechoVisuals);

    // Trecho escondido: o realce some com as letras na tela (o documento fica
    // intacto) e marca onde desenhar o [...].
    if (spellHighlighter) {
        spellHighlighter->setHiddenGate([this](const QTextBlock& b) {
            QVector<SpellHighlighter::HiddenSpan> out;
            if (!trechoStore || trechoStore->visibleEntries().isEmpty()) return out;
            appendTrechoTails(b, out);
            if (trechoHiddenIds.isEmpty()) return out;
            QString lastId;
            for (auto fi = b.begin(); !fi.atEnd(); ++fi) {
                const QTextFragment f = fi.fragment();
                if (!f.isValid()) continue;
                const QString id = f.charFormat().stringProperty(TrechoStore::TrechoIdProperty);
                const int start = f.position() - b.position();
                if (id.isEmpty() || !trechoHiddenIds.contains(id)) { lastId.clear(); continue; }
                if (id == lastId && !out.isEmpty() && out.last().start + out.last().length == start) {
                    out.last().length += f.length();
                    continue;
                }
                SpellHighlighter::HiddenSpan sp;
                sp.start = start;
                sp.length = f.length();
                sp.head = true;
                // Trecho que vem do parágrafo de cima: o [...] já ficou lá.
                if (start == 0) {
                    const QTextBlock prev = b.previous();
                    if (prev.isValid() && prev.length() > 1) {
                        QString prevId;
                        for (auto pi = prev.begin(); !pi.atEnd(); ++pi)
                            if (pi.fragment().isValid())
                                prevId = pi.fragment().charFormat().stringProperty(TrechoStore::TrechoIdProperty);
                        if (prevId == id) sp.head = false;
                    } else if (prev.isValid()) {
                        // Parágrafo vazio no meio do trecho: olha mais pra cima.
                        for (QTextBlock q = prev.previous(); q.isValid(); q = q.previous()) {
                            if (q.length() <= 1) continue;
                            QString qId;
                            for (auto qi = q.begin(); !qi.atEnd(); ++qi)
                                if (qi.fragment().isValid())
                                    qId = qi.fragment().charFormat().stringProperty(TrechoStore::TrechoIdProperty);
                            if (qId == id) sp.head = false;
                            break;
                        }
                    }
                }
                out.append(sp);
                lastId = id;
            }
            return out;
        });
    }
    connect(editor, &QTextEdit::cursorPositionChanged, this, &MainWindow::guardCursorFromHiddenTrechos);
}

// Selo "2/3" no fim de cada trecho em reescrita (como no Lab): o realce abre o
// vão depois da última letra e paintHiddenTrechos desenha o selo.
void MainWindow::appendTrechoTails(const QTextBlock& b, QVector<SpellHighlighter::HiddenSpan>& out) const
{
    QHash<QString, int> lastEnd;   // id -> fim (no bloco) do último pedaço dele
    for (auto fi = b.begin(); !fi.atEnd(); ++fi) {
        const QTextFragment f = fi.fragment();
        if (!f.isValid()) continue;
        const QString id = f.charFormat().stringProperty(TrechoStore::TrechoIdProperty);
        if (id.isEmpty()) continue;
        lastEnd[id] = f.position() - b.position() + f.length();
    }
    for (auto it = lastEnd.cbegin(); it != lastEnd.cend(); ++it) {
        const TrechoStore::Entry* e = trechoStore->find(it.key());
        if (!e || e->settled || e->type != TrechoStore::Type::Reescrita || trechoHiddenIds.contains(it.key())) continue;
        // Continua no parágrafo de baixo: o selo fica lá.
        if (it.value() >= b.length() - 1) {
            const QTextBlock next = b.next();
            if (next.isValid() && next.begin() != next.end()) {
                const QTextFragment nf = next.begin().fragment();
                if (nf.isValid() && nf.charFormat().stringProperty(TrechoStore::TrechoIdProperty) == it.key()) continue;
            }
        }
        SpellHighlighter::HiddenSpan sp;
        sp.start = it.value() - 1;
        sp.length = 1;
        sp.tail = QStringLiteral("%1/%2").arg(e->current + 1).arg(e->versions.size());
        if (sp.start >= 0) out.append(sp);
    }
}

void MainWindow::rehighlightTrechoRange(int from, int to)
{
    if (!spellHighlighter || !editor) return;
    QTextDocument* doc = editor->document();
    for (QTextBlock b = doc->findBlock(from); b.isValid(); b = b.next()) {
        spellHighlighter->rehighlightBlock(b);
        if (b.position() + b.length() > to) break;
    }
    // O parágrafo seguinte pode estar no meio do trecho (o [...] fica só no primeiro).
    const QTextBlock after = doc->findBlock(to);
    if (after.isValid()) spellHighlighter->rehighlightBlock(after);
    editor->viewport()->update();
}

void MainWindow::setTrechoHidden(const QString& id, bool hidden)
{
    if (!editor || id.isEmpty()) return;
    if (hidden == trechoHiddenIds.contains(id)) return;
    QTextDocument* doc = editor->document();
    const TrechoStore::Range r = rangeOf(doc, id);
    if (hidden) {
        if (r.id.isEmpty()) return;
        trechoHiddenIds.insert(id);
        if (trechoPopup) trechoPopup->hide();
        trechoHoverId.clear();
        static bool told = false;   // uma vez por sessão basta
        if (!told) {
            told = true;
            showReminderToast(tr("Trechos"), tr("O trecho saiu da tela, mas continua no texto. Clique no [...] pra ele voltar."));
        }
        // O cursor não fica dentro do que sumiu.
        QTextCursor c = editor->textCursor();
        if (c.position() > r.from && c.position() < r.to) {
            c.setPosition(r.to);
            editor->setTextCursor(c);
        }
    } else {
        trechoHiddenIds.remove(id);
    }
    if (!r.id.isEmpty()) rehighlightTrechoRange(r.from, r.to);
    refreshTrechoVisuals();
}

// O [...] de cada trecho escondido, no lugar que o realce guardou.
QList<QPair<QRect, QString>> MainWindow::paintHiddenTrechos(QPainter& p, const QRect& clip)
{
    trechoHiddenHits.clear();
    trechoChipHits.clear();
    QList<QPair<QRect, QString>> tips;
    if (!editor || !trechoStore || trechoStore->visibleEntries().isEmpty()) return tips;
    QTextDocument* doc = editor->document();
    const int top = editor->verticalScrollBar()->value();
    const int left = editor->horizontalScrollBar()->value();
    const QTextBlock first = editor->cursorForPosition(QPoint(0, 0)).block();
    const QTextBlock last = editor->cursorForPosition(QPoint(0, editor->viewport()->height())).block();
    QColor ink(Theme::editorTextColor());
    ink.setAlphaF(0.5);
    QColor hover(Theme::editorTextColor());
    hover.setAlphaF(0.08);
    const QPoint mouse = editor->viewport()->mapFromGlobal(QCursor::pos());
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QTextLayout* layout = b.layout();
        if (layout && layout->lineCount() > 0) {
            for (const QTextLayout::FormatRange& r : layout->formats()) {
                const QString chip = r.format.stringProperty(SpellHighlighter::TailMarkProperty);
                if (!chip.isEmpty()) {
                    paintTrechoChip(p, b, layout, r.start, chip, clip, mouse, tips);
                    continue;
                }
                if (!r.format.boolProperty(SpellHighlighter::HiddenMarkProperty)) continue;
                const int at = b.position() + r.start;
                QTextCursor c(doc);
                c.setPosition(at + 1);
                const QFont font = c.charFormat().font().resolve(doc->defaultFont());
                const QString id = c.charFormat().stringProperty(TrechoStore::TrechoIdProperty);
                const QTextLine line = layout->lineForTextPosition(r.start);
                if (!line.isValid()) continue;
                const QRectF blockRect = doc->documentLayout()->blockBoundingRect(b);
                const QFontMetricsF fm(font);
                const qreal pad = fm.height() * 0.15;
                const qreal x = blockRect.left() + line.cursorToX(r.start) - left;
                const qreal base = blockRect.top() + line.y() + line.ascent() - top;
                const QString label = SpellHighlighter::hiddenLabel();
                const QRectF box(x, base - fm.ascent(), fm.horizontalAdvance(label) + pad * 2, fm.height());
                const QRect hit = box.toAlignedRect().adjusted(0, -1, 0, 1);
                trechoHiddenHits.append({ hit, id });
                tips.append({ hit, tr("Trecho escondido. Clique pra ele voltar.") });
                if (!hit.intersects(clip)) continue;
                if (hit.contains(mouse)) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(hover);
                    p.drawRoundedRect(box, 4, 4);
                }
                p.setFont(font);
                p.setPen(ink);
                p.drawText(QPointF(x + pad, base), label);
            }
        }
        if (b == last) break;
    }
    p.restore();
    return tips;
}

void MainWindow::paintTrechoChip(QPainter& p, const QTextBlock& b, const QTextLayout* layout, int at,
                                 const QString& label, const QRect& clip, const QPoint& mouse,
                                 QList<QPair<QRect, QString>>& tips)
{
    QTextDocument* doc = editor->document();
    QTextCursor c(doc);
    c.setPosition(b.position() + at + 1);
    const QFont body = c.charFormat().font().resolve(doc->defaultFont());
    const QString id = c.charFormat().stringProperty(TrechoStore::TrechoIdProperty);
    const QTextLine line = layout->lineForTextPosition(at);
    if (!line.isValid()) return;
    const QRectF blockRect = doc->documentLayout()->blockBoundingRect(b);
    const qreal room = SpellHighlighter::tailRoom(body, label);
    const qreal xEnd = blockRect.left() + line.cursorToX(at + 1) - editor->horizontalScrollBar()->value();
    const qreal base = blockRect.top() + line.y() + line.ascent() - editor->verticalScrollBar()->value();
    const QFont font = SpellHighlighter::tailFont(body);
    const QFontMetricsF fm(font), bodyFm(body);
    const qreal h = fm.height() + 3;
    // Na altura das letras pequenas do texto, com 4 px de folga à esquerda.
    const QRectF box(xEnd - room + 4, base - bodyFm.xHeight() / 2 - h / 2 - 1, room - 6, h);
    const QRect hit = box.toAlignedRect().adjusted(-2, -2, 2, 2);
    trechoChipHits.append({ hit, id });
    tips.append({ hit, tr("Versão %1. Clique pra passar pra próxima.").arg(label.section(QLatin1Char('/'), 0, 0)) });
    if (!hit.intersects(clip)) return;
    // O fio azul embaixo da última letra (o resto do trecho vem da camada de seleções).
    const qreal xStart = blockRect.left() + line.cursorToX(at) - editor->horizontalScrollBar()->value();
    const qreal uy = base + qMax<qreal>(1, bodyFm.underlinePos());
    p.setPen(QPen(QColor(0x6f, 0x9f, 0xd4), qMax<qreal>(1, bodyFm.lineWidth())));
    p.drawLine(QPointF(xStart, uy), QPointF(xEnd - room, uy));
    const QColor blue(0x8f, 0xb3, 0xd9);
    QColor border = blue;
    border.setAlphaF(hit.contains(mouse) ? 0.95 : 0.55);
    p.setPen(QPen(border, 1));
    QColor fill = blue;
    fill.setAlphaF(hit.contains(mouse) ? 0.16 : 0.0);
    p.setBrush(fill);
    p.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), h / 2, h / 2);
    p.setFont(font);
    p.setPen(QColor(Theme::editorBackground()).lightnessF() < 0.5 ? blue : QColor(0x4f, 0x7f, 0xb3));
    p.drawText(box, Qt::AlignCenter, label);
}

bool MainWindow::trechoChipClick(const QPoint& viewportPos)
{
    for (const auto& h : std::as_const(trechoChipHits)) {
        if (!h.first.contains(viewportPos)) continue;
        const TrechoStore::Entry* e = trechoStore ? trechoStore->find(h.second) : nullptr;
        if (!e || e->versions.isEmpty()) return true;
        switchTrechoVersion(h.second, (e->current + 1) % e->versions.size(), false, /*quiet=*/true);
        return true;
    }
    return false;
}

bool MainWindow::trechoHiddenClick(const QPoint& viewportPos)
{
    for (const auto& h : std::as_const(trechoHiddenHits)) {
        if (!h.first.contains(viewportPos)) continue;
        const QString id = h.second;
        setTrechoHidden(id, false);
        // O cursor vai pro fim do trecho que voltou.
        const TrechoStore::Range r = rangeOf(editor->document(), id);
        if (!r.id.isEmpty()) {
            QTextCursor c(editor->document());
            c.setPosition(r.to);
            editor->setTextCursor(c);
        }
        return true;
    }
    return false;
}

// Mãozinha e fundinho em cima do [...], como no Lab.
void MainWindow::trechoHiddenHover(const QPoint& viewportPos)
{
    if (!editor) return;
    QRect now;
    for (const auto& h : std::as_const(trechoHiddenHits))
        if (h.first.contains(viewportPos)) { now = h.first; break; }
    if (now.isNull())
        for (const auto& h : std::as_const(trechoChipHits))
            if (h.first.contains(viewportPos)) { now = h.first; break; }
    if (now == trechoHiddenHoverRect) return;
    if (!trechoHiddenHoverRect.isNull()) editor->viewport()->update(trechoHiddenHoverRect.adjusted(-2, -2, 2, 2));
    if (!now.isNull()) editor->viewport()->update(now.adjusted(-2, -2, 2, 2));
    if (now.isNull()) editor->viewport()->setCursor(Qt::IBeamCursor);
    else editor->viewport()->setCursor(Qt::PointingHandCursor);
    trechoHiddenHoverRect = now;
}

// O cursor pula o trecho escondido: ninguém digita (nem seleciona pela metade)
// o que não está vendo.
void MainWindow::guardCursorFromHiddenTrechos()
{
    if (!editor) return;
    const int pos = editor->textCursor().position();
    if (trechoHiddenIds.isEmpty() || trechoGuarding) { trechoLastCursorPos = pos; return; }
    for (const TrechoStore::Range& r : TrechoStore::rangesIn(editor->document())) {
        if (!trechoHiddenIds.contains(r.id) || pos <= r.from || pos >= r.to) continue;
        const int target = trechoLastCursorPos >= r.to ? r.from : r.to;
        QTextCursor c = editor->textCursor();
        c.setPosition(target, c.hasSelection() ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        trechoGuarding = true;
        editor->setTextCursor(c);
        trechoGuarding = false;
        break;
    }
    trechoLastCursorPos = editor->textCursor().position();
}

// Backspace logo depois do [...] apaga o que vem antes do trecho, e Delete logo
// antes dele apaga o que vem depois: o escondido não se apaga sem ser visto.
bool MainWindow::trechoKeyIntercept(QKeyEvent* e)
{
    if (trechoHiddenIds.isEmpty() || !editor) return false;
    if (e->key() != Qt::Key_Backspace && e->key() != Qt::Key_Delete) return false;
    QTextCursor c = editor->textCursor();
    if (c.hasSelection()) return false;
    for (const TrechoStore::Range& r : TrechoStore::rangesIn(editor->document())) {
        if (!trechoHiddenIds.contains(r.id)) continue;
        if (e->key() == Qt::Key_Backspace && c.position() == r.to) {
            c.setPosition(r.from);
            trechoGuarding = true;
            editor->setTextCursor(c);
            trechoGuarding = false;
            return false;   // o editor apaga a letra antes do trecho
        }
        if (e->key() == Qt::Key_Delete && c.position() == r.from) {
            c.setPosition(r.to);
            trechoGuarding = true;
            editor->setTextCursor(c);
            trechoGuarding = false;
            return false;
        }
    }
    return false;
}

QString MainWindow::trechoDocKeyAt(int position) const
{
    if (!editorHost) return QString();
    const QString key = editorHost->isBook() ? editorHost->keyAt(position) : editorHost->activeKey();
    return isChapterKey(key) ? key : QString();
}

int MainWindow::trechoSceneAt(int position) const
{
    if (!editorHost || !editor) return -1;
    const EditorHost::ViewMode vm = editorHost->viewMode();
    if (vm.type == EditorHost::SceneDoc) return vm.sceneIndex;
    int from = 0;
    for (const EditorHost::BookPart& p : partsOf(editorHost))
        if (position >= p.firstPos && position < p.endPos) { from = p.firstPos; break; }
    int scene = 0;
    for (QTextBlock b = editor->document()->findBlock(from); b.isValid() && b.position() < position; b = b.next())
        if (b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) ++scene;
    return scene;
}

void MainWindow::applyTrechosToEditor()
{
    if (!trechoStore || !editor || !editorHost) return;
    QTextDocument* doc = editor->document();
    if (editorHost->isBook()) {
        for (const EditorHost::BookPart& p : editorHost->bookParts())
            if (isChapterKey(p.key)) trechoStore->applyToDocument(p.key, doc, p.firstPos, p.endPos);
    } else {
        const QString key = editorHost->activeKey();
        if (isChapterKey(key)) {
            const EditorHost::ViewMode vm = editorHost->viewMode();
            trechoStore->applyToDocument(key, doc, 0, -1, vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1);
        }
    }
    refreshTrechoVisuals();
}

void MainWindow::scheduleTrechoVisuals()
{
    if (trechoVisualTimer) trechoVisualTimer->start();
}

void MainWindow::refreshTrechoVisuals()
{
    if (!editor || !trechoStore) return;
    QList<QTextEdit::ExtraSelection> sels;
    QTextDocument* doc = editor->document();
    if (!trechoStore->visibleEntries().isEmpty()) {
        QColor faded(Theme::editorTextColor());
        faded.setAlphaF(0.48);
        QColor dots(Theme::editorTextColor());
        dots.setAlphaF(0.55);
        const QColor blue(0x6f, 0x9f, 0xd4);
        for (const TrechoStore::Range& r : TrechoStore::rangesIn(doc)) {
            const TrechoStore::Entry* e = trechoStore->find(r.id);
            if (!e || e->settled || trechoHiddenIds.contains(r.id)) continue;
            QTextEdit::ExtraSelection s;
            s.cursor = QTextCursor(doc);
            s.cursor.setPosition(r.from);
            // Reescrita: a última letra carrega o vão do selo; o fio dela é
            // desenhado junto com o selo, só embaixo da letra.
            const int end = e->type == TrechoStore::Type::Reescrita ? qMax(r.from, r.to - 1) : r.to;
            s.cursor.setPosition(end, QTextCursor::KeepAnchor);
            if (e->type == TrechoStore::Type::Incerto) {
                // Apagadinho, com pontinhos embaixo: "não sei se fica".
                s.format.setForeground(faded);
                s.format.setUnderlineStyle(QTextCharFormat::DotLine);
                s.format.setUnderlineColor(dots);
            } else {
                // Em reescrita: um fio azul fino embaixo.
                s.format.setUnderlineStyle(QTextCharFormat::SingleUnderline);
                s.format.setUnderlineColor(blue);
            }
            sels.append(s);
        }
    }
    setEditorSelectionsLayer(QStringLiteral("trechos"), sels);
}

bool MainWindow::trechoHoverAt(const QPoint& viewportPos)
{
    if (!trechoPopup || !editor || !trechoStore) return false;
    if (viewportPos.x() < 0) {
        if (trechoPopup->isVisible()) trechoPopup->hide();
        trechoHoverId.clear();
        return false;
    }
    QTextCursor probe = editor->cursorForPosition(viewportPos);
    const int pos = probe.position();
    // cursorForPosition acha o lugar mais perto até fora do texto: confere a linha.
    const QRect line = editor->cursorRect(probe);
    if (viewportPos.y() < line.top() - 2 || viewportPos.y() > line.bottom() + 2) return false;
    QTextDocument* doc = editor->document();
    QString id = TrechoStore::idAt(doc, pos);
    if (id.isEmpty() && pos > 0) id = TrechoStore::idAt(doc, pos - 1);
    const TrechoStore::Entry* e = id.isEmpty() ? nullptr : trechoStore->find(id);
    if (!e || e->settled) return false;

    const QPoint tl = editor->viewport()->mapToGlobal(QPoint(line.left(), line.top()));
    trechoPopupAnchor = QRect(tl, QSize(qMax(1, line.width()), line.height()));
    trechoHoverId = id;
    if (markerHoverPopup) markerHoverPopup->hide();
    if (e->type == TrechoStore::Type::Incerto) trechoPopup->showIncerto(id, e->countWords, trechoPopupAnchor);
    else trechoPopup->showReescrita(id, e->versions.size(), e->current, trechoPopupAnchor);
    return true;
}

void MainWindow::markSelectionAsTrecho(bool reescrita)
{
    if (!editor || !trechoStore || !editorHost) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;
    const int from = cur.selectionStart(), to = cur.selectionEnd();
    const QString key = trechoDocKeyAt(from);
    if (key.isEmpty()) {
        showReminderToast(tr("Trechos"), tr("Trechos valem no texto dos capítulos."));
        return;
    }
    if (editorHost->isBook() && trechoDocKeyAt(qMax(from, to - 1)) != key) {
        showReminderToast(tr("Trechos"), tr("Um trecho fica dentro de um capítulo só."));
        return;
    }
    // Cursor de trás pra frente: o que for digitado por cima herda a marca
    // (o formato vem do caractere antes da posição).
    QTextCursor mark(editor->document());
    mark.setPosition(from);
    mark.setPosition(to, QTextCursor::KeepAnchor);
    const QString id = trechoStore->addFromSelection(
        key, mark, reescrita ? TrechoStore::Type::Reescrita : TrechoStore::Type::Incerto, trechoSceneAt(from));
    if (id.isEmpty()) return;
    editor->setTextCursor(mark);
    refreshTrechoVisuals();
    rehighlightTrechoRange(from, to);
    if (reescrita) {
        // Como no Lab: a Versão 2 já está aberta no lugar, selecionada pra escrever por cima.
        showReminderToast(tr("Reescrever"),
                          tr("Versão 2 aberta no lugar, é só escrever por cima. A original está guardada; o selo 2/2 do lado troca entre elas."));
    }
    editor->setFocus();
}

void MainWindow::markSelectionForReview()
{
    if (!editor || !markerPickPopup || !editor->textCursor().hasSelection()) return;
    openMarkerPickerForSelection(/*withComment=*/true);
    markerPickPopup->setTask(true);
}

void MainWindow::onTrechoAction(const QString& id, int action, int arg)
{
    if (!trechoStore || !editor) return;
    TrechoStore::Entry* e = trechoStore->findMutable(id);
    if (!e) return;
    QTextDocument* doc = editor->document();
    switch (TrechoPopup::Action(action)) {
    case TrechoPopup::ReadWithout:
        // Some da tela e vira [...]; clicar no [...] traz de volta.
        setTrechoHidden(id, true);
        break;
    case TrechoPopup::ToggleCount:
        trechoStore->setCountWords(id, !e->countWords);
        if (const TrechoStore::Entry* now = trechoStore->find(id))
            trechoPopup->showIncerto(id, now->countWords, trechoPopupAnchor);
        break;
    case TrechoPopup::Keep:
    case TrechoPopup::PickVersion:
        // Decidido: a marca sai do texto, o registro (e as versões) fica guardado.
        setTrechoHidden(id, false);
        {
            const TrechoStore::Range kr = rangeOf(doc, id);
            TrechoStore::clearMark(doc, id);
            trechoStore->settle(id);
            if (!kr.id.isEmpty()) rehighlightTrechoRange(kr.from, kr.to);
        }
        refreshTrechoVisuals();
        break;
    case TrechoPopup::Cut: {
        setTrechoHidden(id, false);
        const TrechoStore::Range r = rangeOf(doc, id);
        if (r.id.isEmpty()) break;
        QTextCursor c(doc);
        c.setPosition(r.from);
        c.setPosition(r.to, QTextCursor::KeepAnchor);
        c.removeSelectedText();   // Ctrl+Z traz de volta (e o trecho volta a ser incerto)
        trechoStore->settle(id);
        editor->setTextCursor(c);
        showReminderToast(tr("Trechos"), tr("Trecho tirado do texto. Ctrl+Z traz de volta."));
        break;
    }
    case TrechoPopup::SwitchVersion:
        switchTrechoVersion(id, arg, false);
        break;
    case TrechoPopup::NewVersion:
        switchTrechoVersion(id, -1, true);
        break;
    }
}

void MainWindow::switchTrechoVersion(const QString& id, int version, bool fresh, bool quiet)
{
    if (!trechoStore || !editor) return;
    TrechoStore::Entry* e = trechoStore->findMutable(id);
    if (!e || e->type != TrechoStore::Type::Reescrita) return;
    QTextDocument* doc = editor->document();
    const TrechoStore::Range r = rangeOf(doc, id);
    if (r.id.isEmpty()) return;

    QTextCursor c(doc);
    c.setPosition(r.from);
    c.setPosition(r.to, QTextCursor::KeepAnchor);
    // A versão que sai da página fica guardada como está agora.
    const QString leaving = QTextDocumentFragment(c).toHtml();
    if (e->current >= 0 && e->current < e->versions.size()) e->versions[e->current] = leaving;
    if (fresh) {
        e->versions.append(leaving);
        version = e->versions.size() - 1;
    }
    if (version < 0 || version >= e->versions.size()) return;

    int end = r.to;
    c.beginEditBlock();
    if (version != e->current || fresh) {
        c.removeSelectedText();
        c.insertFragment(QTextDocumentFragment::fromHtml(e->versions.at(version), doc));
        end = c.position();
    }
    TrechoStore::markRange(doc, r.from, end, id, version);
    c.endEditBlock();

    e->current = version;
    QString plain = QTextDocumentFragment::fromHtml(e->versions.at(version)).toPlainText();
    plain.replace(QChar::Nbsp, QLatin1Char(' '));
    e->text = plain;
    trechoStore->touch(id);
    refreshTrechoVisuals();
    rehighlightTrechoRange(r.from, end);   // o selo muda de número

    QTextCursor sel(doc);
    sel.setPosition(r.from);
    sel.setPosition(end, QTextCursor::KeepAnchor);
    editor->setTextCursor(sel);
    if (fresh) {
        editor->setFocus();
        showReminderToast(tr("Reescrever"), tr("Versão %1. Escreva por cima do trecho selecionado.").arg(version + 1));
    } else if (quiet) {
        // Pelo selo: só troca, sem balão e sem deixar o texto selecionado.
        QTextCursor at(doc);
        at.setPosition(end);
        editor->setTextCursor(at);
    } else if (trechoPopup) {
        trechoPopup->showReescrita(id, e->versions.size(), e->current, trechoPopupAnchor);
    }
}

void MainWindow::openTrechoInEditor(const QString& kind, const QString& docKey, const QString& id)
{
    if (!editorHost || !editor) return;
    if (kind == QLatin1String("revisar")) {
        if (!markerStore) return;
        const MarkerStore::Entry m = markerStore->findById(docKey, id);
        if (m.id.isEmpty()) return;
        openMarkerInEditor(docKey, m.start, m.end, m.text);
        return;
    }
    if (!trechoStore) return;
    const TrechoStore::Entry* e = trechoStore->find(id);
    if (!e) return;

    const EditorHost::ViewMode vm = editorHost->viewMode();
    bool inView = false;
    if (editorHost->isBook()) inView = editorHost->bookKeys().contains(docKey);
    else if (editorHost->activeKey() == docKey)
        inView = vm.type != EditorHost::SceneDoc || e->sceneIndex < 0 || e->sceneIndex == vm.sceneIndex;
    if (!inView) {
        EditorHost::ViewMode target = viewModeForDocKey(docKey);
        if (target.type == EditorHost::Disabled) return;
        editorHost->setViewMode(target);
    }
    const QString text = e->text.left(60);
    QTimer::singleShot(inView ? 0 : 160, this, [this, id, text]() {
        if (!editor) return;
        setTrechoHidden(id, false);   // ir até o trecho é querer ver ele
        const TrechoStore::Range r = rangeOf(editor->document(), id);
        if (!r.id.isEmpty()) {
            QTextCursor c(editor->document());
            c.setPosition(r.from);
            c.setPosition(r.to, QTextCursor::KeepAnchor);
            editor->setTextCursor(c);
        } else if (!text.trimmed().isEmpty()) {
            editor->moveCursor(QTextCursor::Start);
            editor->find(text.section(QLatin1Char('\n'), 0, 0));
        }
        editor->ensureCursorVisible();
        editor->setFocus();
    });
}
