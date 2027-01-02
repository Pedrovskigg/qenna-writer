#include "MainWindow.h"
#include "carto/CartoGl.h"
#include "AnimBackground.h"
#include "GroupPicker.h"
#include "PovPicker.h"
#include "SheetDialogs.h"
#include "ChapterSheet.h"
#include "SceneBreaks.h"
#include "TimelineChrono.h"
#include <QEasingCurve>
#include <QPropertyAnimation>
#include "PanelMotion.h"
#include "ProjectDrawerPanel.h"
#include "SmoothCaret.h"
#include <QGraphicsOpacityEffect>

#include "DocHeaderBar.h"

#include "CrashLogger.h"
#include "MainMenuDialog.h"
#include "NewProjectFlow.h"
#include "NewProjectSheet.h"
#include "UpdateBanner.h"
#include "UpdateChecker.h"
#include "WhatsNewDialog.h"

#include <QAction>
#include <QApplication>
#include <utility>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QFont>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QMenu>
#include <QActionGroup>
#include <QMessageBox>
#include <QCursor>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QScreen>
#include <QCryptographicHash>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QStyle>
#include <QSizePolicy>
#include <QAbstractTextDocumentLayout>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolButton>
#include <QTextBrowser>
#include <QTextFragment>
#include <QTextFrame>
#include <QTextFrameFormat>
#include <QTextImageFormat>
#include <QTextLength>
#include <QHash>
#include "OnboardingTour.h"
#include <QUrl>
#include <QDesktopServices>
#include <QWidget>
#include <QBuffer>
#include <QDateTime>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QIODevice>
#include <QPixmap>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <cstdio>
#include <QProgressBar>
#include <QStandardPaths>

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QUuid>
#ifdef Q_OS_WIN
#include <windows.h>   // CREATE_NO_WINDOW, ao soltar o instalador de update
#include <chrono>
#include <thread>      // cão de guarda do update
#endif
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QCheckBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

#include "BondPopup.h"
#include "BondViewPanel.h"
#include "CharacterDetector.h"
#include "DialogueDetector.h"
#include "DocCache.h"
#include "BookSeams.h"
#include "DropCap.h"
#include "DrawerCreateDialog.h"
#include "DrawerQuickPopup.h"
#include "WindowChrome.h"
#include "DrawerListPanel.h"
#include "EditorHost.h"
#include "EditorLayout.h"
#include "UiScale.h"
#include "DialogueVoices.h"
#include "ElementCreateDialog.h"
#include "ProjectTags.h"
#include "DocTagsPicker.h"
#include "ElementsPresentDialog.h"
#include "ElementsStore.h"
#include "WorldCatalog.h"
#include "RoleTiers.h"
#include "FindBar.h"
#include "GlobalSearchPanel.h"
#include "CharacterImageGenDialog.h"
#include "CoverUtils.h"
#include "DocPreview.h"
#include "ImageCropDialog.h"
#include "PhotoOriginals.h"
#include "ImageInsertDialog.h"
#include "ImageOverlay.h"
#include "EditorImages.h"
#include <QMimeData>
#include "LeftBar.h"
#include "RightBar.h"
#include "Relevo.h"
#include "ManuscriptPanel.h"
#include "OutlinePanel.h"
#include "ProjectInfoHover.h"
#include "ProjectInfoPanel.h"
#include "ProjectModel.h"
#include "ProjectSaver.h"
#include "ProjectImages.h"
#include "ProjectStorage.h"
#include "RefMenuPanel.h"
#include "PensarioPanel.h"
#include "NotesStore.h"
#include "MapPinsStore.h"
#include "SceneUtils.h"
#include "ColorVision.h"
#include "ScreenplayFormat.h"
#include "AmbienceManager.h"
#include "AmbiencePanel.h"
#include "GlossaryAddPopup.h"
#include "GrannaNotifier.h"
#include "ConstrutorMentionAddPopup.h"
#include "ConstrutorStore.h"
#include "TerritorioMentionAddPopup.h"
#include "TerritorioStore.h"
#include "WorldStore.h"
#include "CriadorWindow.h"
#include "TerritorioWindow.h"
#include "HelpPanel.h"
#include "StatsPanel.h"
#include "GanchoPopup.h"
#include "GanchosPanel.h"
#include "GlossaryStore.h"
#include "GlossaryIndex.h"
#include "GlossaryInText.h"
#include "MemoriesStore.h"
#include "MemoryAddPopup.h"
#include "QuickSavePopup.h"
#include "LousaPanel.h"
#include "MesaPanel.h"
#include "RecentesFeed.h"
#include "carto/CartoPanel.h"
#include "carto/CartoExplore.h"
#include "TimelinePanel.h"
#include "CharacterSheetPanel.h"
#include "ChapterStatsDialog.h"
#include "MentionPopup.h"
#include "ScreenplayCompleter.h"
#include "Fountain.h"
#include "RemindersPanel.h"
#include "RemindersStore.h"
#include "SheetTemplatesStore.h"
#include "GroupsPanel.h"
#include "MarkerHoverPopup.h"
#include "AIChatPanel.h"
#include "AiGate.h"
#include "AISelectionChat.h"
#include "MiraPersonality.h"
#include "MarkerPickPopup.h"
#include "MarkerStore.h"
#include "TrechoStore.h"
#include "TrechosPanel.h"
#include "PresenceUndoPopup.h"
#include "SelectionPopup.h"
#include "SettingsPanel.h"
#include "ExportPanel.h"
#include "Exporter.h"
#include "EbookReader.h"
#include "ThemeWelcome.h"
#include "SpellChecker.h"
#include "SpellEditor.h"
#include "TrechoFont.h"
#include "TypistOverlay.h"
#include "ScriptOverlay.h"
#include "TypistSound.h"
#include "SpellHighlighter.h"
#include "BackupService.h"
#include "RenameDialog.h"
#include "RenameService.h"
#include "Thesaurus.h"
#include "ReadAloudController.h"
#include "ReadAloudPanel.h"
#include "RepetitionDetector.h"
#include "ThesaurusPopup.h"
#include "SystemFolderGuard.h"
#include "ThemesPanel.h"
#include "TrashService.h"
#include "LoadingToast.h"
#include "BackgroundOverlay.h"
#include "BackgroundWidget.h"
#include "PanelGlass.h"
#include "LampChrome.h"
#include "WordCountPanel.h"
#include "DocTabs.h"
#include "AvatarUtils.h"
#include "IconUtils.h"
#include "WordCounter.h"
#include "Theme.h"
#include "ScriptTheme.h"
#include "TopToolbar.h"
#include "VariationBar.h"

namespace {
// Advérbio em -mente (italiano) ou -ment (francês), pergunta feita ao hunspell.
// `w` já chega em minúsculas e com o sufixo certo.
//
// A regra do português (base existe no dicionário) não serve aqui, porque os
// dois idiomas têm SUBSTANTIVOS com a mesma terminação e base real:
// "département" = "départe" + ment, "sentiment" = "senti" + ment,
// "demente"/"veemente" são adjetivos. A pista que separa os dois vem do próprio
// dicionário: substantivo e adjetivo têm plural ("départements", "dementi"),
// advérbio não tem. Não basta o plural existir — "completamenti" existe, mas é
// plural de "completamento"; o que conta é o plural remontar à própria palavra.
//
// Medido contra os dicionários do LibreOffice em 2026-09-13 (1.931 raízes em
// -ment aceitas sem nenhum substantivo; lista de controle com "moment",
// "gouvernement", "enferment", "clemente", "esprimente"... 0 falsos).
bool adverbioItalianoOuFrances(const SpellChecker* sc, const QString& w, const QString& lang2)
{
    if (w.contains(QLatin1Char('-')) || !sc->isCorrect(w)) return false;
    const bool frances = lang2 == QLatin1String("fr");
    const QString base = w.left(w.size() - (frances ? 4 : 5));

    if (!frances) {
        // Base com 4+ letras pelo mesmo motivo do português ("de"-mente,
        // "se"-mente). "facilmente"/"regolarmente" perdem o -e do adjetivo.
        if (base.size() < 4) return false;
        if (sc->stemsOf(w.chopped(1) + QLatin1Char('i')).contains(w)) return false;
        return sc->isCorrect(base)
            || ((base.endsWith(QLatin1Char('l')) || base.endsWith(QLatin1Char('r')))
                && sc->isCorrect(base + QLatin1Char('e')));
    }

    // "complètement" também é substantivo no dicionário ("les complètements"),
    // mas no texto de ficção é o advérbio em praticamente 100% das vezes — e é
    // um dos mais usados da língua. Exceção declarada em vez de regra frouxa.
    if (w == QStringLiteral("complètement")) return true;
    // Forma verbal: "enferment" (ils enferment) tem base "enfer", que existe.
    for (const QString& raiz : sc->stemsOf(w)) {
        if (raiz == w) continue;
        if (raiz.endsWith(QLatin1String("er")) || raiz.endsWith(QLatin1String("ir"))
            || raiz.endsWith(QLatin1String("re")))
            return false;
    }
    if (sc->stemsOf(w + QLatin1Char('s')).contains(w)) return false;
    // "évidemment" <- évident, "constamment" <- constant.
    if (w.endsWith(QLatin1String("emment")) && sc->isCorrect(w.left(w.size() - 6) + QStringLiteral("ent")))
        return true;
    if (w.endsWith(QLatin1String("amment")) && sc->isCorrect(w.left(w.size() - 6) + QStringLiteral("ant")))
        return true;
    if (base.size() < 4) return false;
    if (sc->isCorrect(base)) return true;
    // "énormément" <- énorme, "profondément" <- profond, "assidûment" <- assidu.
    if (base.endsWith(QChar(0x00E9)))
        return sc->isCorrect(base.chopped(1) + QLatin1Char('e')) || sc->isCorrect(base.chopped(1));
    if (base.endsWith(QChar(0x00FB)))
        return sc->isCorrect(base.chopped(1) + QLatin1Char('u'));
    return false;
}

// Documentos com mais de este número de caracteres têm rehighlight do spell
// diferido por 400ms para não bloquear a UI ao abrir o doc.
constexpr int kLargeDocCharThreshold = 30'000;

// Livro inteiro: os marcadores são guardados por capítulo. Estes dois acham o
// capítulo certo; fora do livro valem o documento aberto.
QString markerKeyFor(MarkerStore* store, EditorHost* host, const QString& id, int fallbackPos)
{
    if (!store || !host) return QString();
    if (!host->isBook()) return host->activeKey();
    for (const QString& k : host->bookKeys())
        if (store->hasMarker(k, id)) return k;
    return fallbackPos >= 0 ? host->keyAt(fallbackPos) : host->scopeKey();
}

// Formatação só onde ainda falta. Reaplicar fonte, cor e entrelinha no
// documento inteiro a cada carga custava segundos no livro inteiro (um milhão
// de caracteres, quase tudo já certo de cada capítulo). O resultado é o mesmo
// do merge no documento todo, num passo só (o layout refaz uma vez).
bool formatLacks(const QTextFormat& have, const QTextFormat& want)
{
    const QMap<int, QVariant> props = want.properties();
    for (auto it = props.cbegin(); it != props.cend(); ++it)
        if (have.property(it.key()) != it.value()) return true;
    return false;
}

void mergeCharFormatsWhereNeeded(QTextDocument* doc, const std::function<QTextCharFormat(const QTextCharFormat&)>& want)
{
    if (!doc) return;
    struct Run { int from; int to; QTextCharFormat fmt; };
    QVector<Run> runs;
    QList<QPair<QTextBlock, QTextCharFormat>> blockFmts;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        // o formato do bloco vazio (o que a digitação herda num parágrafo novo)
        const QTextCharFormat bw = want(b.charFormat());
        if (formatLacks(b.charFormat(), bw)) blockFmts.append({ b, bw });
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid() || f.length() == 0) continue;
            const QTextCharFormat w = want(f.charFormat());
            if (!formatLacks(f.charFormat(), w)) continue;
            const int from = f.position(), to = from + f.length();
            if (!runs.isEmpty() && runs.last().to == from && runs.last().fmt == w) runs.last().to = to;
            else runs.append(Run{ from, to, w });
        }
    }
    if (runs.isEmpty() && blockFmts.isEmpty()) return;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const Run& r : std::as_const(runs)) {
        c.setPosition(r.from);
        c.setPosition(r.to, QTextCursor::KeepAnchor);
        c.mergeCharFormat(r.fmt);
    }
    for (const auto& bf : std::as_const(blockFmts)) {
        QTextCursor bc(bf.first);
        bc.mergeBlockCharFormat(bf.second);
    }
    c.endEditBlock();
}

void mergeBlockFormatWhereNeeded(QTextDocument* doc, const QTextBlockFormat& want)
{
    if (!doc) return;
    // A quebra de cena e a abertura de capítulo têm margem, recuo e alinhamento
    // próprios (SceneBreaks/BookSeams): aplicar os do parágrafo e devolver os
    // delas refazia o layout do livro inteiro duas vezes a cada carga.
    QTextBlockFormat special = want;
    for (int prop : { int(QTextFormat::BlockTopMargin), int(QTextFormat::BlockBottomMargin),
                      int(QTextFormat::TextIndent), int(QTextFormat::BlockAlignment) })
        special.clearProperty(prop);
    QList<QPair<QTextBlock, bool>> need;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const bool own = b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth) || BookSeams::isSeam(b);
        if (formatLacks(b.blockFormat(), own ? special : want)) need.append({ b, own });
    }
    if (need.isEmpty()) return;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const auto& n : std::as_const(need)) {
        QTextCursor bc(n.first);
        bc.mergeBlockFormat(n.second ? special : want);
    }
    c.endEditBlock();
}

void applyMarkersToEditor(MarkerStore* store, EditorHost* host, QTextEdit* ed)
{
    if (!store || !host || !ed) return;
    if (host->isBook()) {
        for (const EditorHost::BookPart& part : host->bookParts())
            store->applyToDocument(part.key, ed->document(), part.firstBlock, part.firstPos);
        return;
    }
    const QString key = host->activeKey();
    if (!key.isEmpty()) store->applyToDocument(key, ed->document());
}

// Lado da tela onde a TopToolbar mora — configuração global (QSettings),
// lida uma vez na construção da janela. Trocar de lado é decisão de
// configuração que pede reiniciar o app (mesmo padrão do seletor de idioma),
// não uma troca ao vivo — por isso só é lida aqui, nunca recalculada depois.
Qt::Edge loadLeftBarSide()
{
    const int v = QSettings().value(QStringLiteral("ui/leftBarSide"), int(Qt::LeftEdge)).toInt();
    return (v == int(Qt::RightEdge)) ? Qt::RightEdge : Qt::LeftEdge;
}

Qt::Edge loadTopToolbarSide()
{
    const int v = QSettings().value(QStringLiteral("ui/topToolbarSide"), int(Qt::TopEdge)).toInt();
    return v == int(Qt::RightEdge) ? Qt::RightEdge : Qt::TopEdge;
}

// QFont com tamanho fracionário (meio-ponto). O construtor QFont(family, int)
// truncaria 14.5 → 14; setPointSizeF preserva a fração.
QFont sizedFont(const QString& family, qreal pt)
{
    QFont f(family);
    f.setPointSizeF(pt);
    return f;
}

// Avisa (não bloqueia) quando já existe um Element do mesmo tipo com nome
// idêntico (case-insensitive) — nome duplicado quebra o atalho de "primeiro
// nome" do detector de diálogos (DialogueDetector::buildCast só
// reconhece o primeiro nome sozinho quando é único entre os personagens), e
// além disso um Element cujo item de gaveta foi excluído mas nunca teve o
// próprio Element removido também soma pra essa contagem — daí a importância
// de pegar duplicata JÁ na criação. Retorna true = pode prosseguir.
bool confirmNoDuplicateElementName(QWidget* parent, ElementsStore* store,
                                   const QString& type, const QString& name)
{
    if (!store || name.trimmed().isEmpty()) return true;
    for (const Element& e : store->elements()) {
        if (e.type != type) continue;
        if (e.name.trimmed().compare(name.trimmed(), Qt::CaseInsensitive) != 0) continue;
        const auto ret = QMessageBox::question(parent, QObject::tr("Nome já usado"),
            QObject::tr("Já existe um elemento chamado \"%1\". Criar mesmo assim?").arg(name.trimmed()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        return ret == QMessageBox::Yes;
    }
    return true;
}

// Marcador "efetivo" de um capítulo pros atalhos de tempo da folha: o do
// próprio capítulo, ou o da última cena que tiver um.
QString chapterEffectiveMarker(const Chapter& c)
{
    if (!c.timeMarker.trimmed().isEmpty()) return c.timeMarker.trimmed();
    for (int i = c.scenes.size() - 1; i >= 0; --i)
        if (!c.scenes[i].timeMarker.trimmed().isEmpty()) return c.scenes[i].timeMarker.trimmed();
    return {};
}

// Diálogo de capítulo (a "folha", ver ChapterSheet): título + tipo + "quando se
// passa" + resumo. Usado na criação e na edição. Retorna false se cancelado.
// povOther != nullptr mostra o "outro POV" (gatilho C das ramificações
// automáticas da Timeline) — o chamador só passa não-nulo quando a obra tem
// narrador (ElementsStore::hasNarrator()). openAfter (saída, só na criação):
// Enter = criar e abrir no editor; Ctrl+Enter = criar e continuar onde está.
bool promptChapterDialog(QWidget* parent, bool editMode, ProjectModel* model,
                         const QString& manuscriptId, const QString& chapterId,
                         QString* title, QString* marker, QString* summary,
                         QString* type, QString* typeLabel,
                         bool* povOther = nullptr, bool* openAfter = nullptr,
                         QString* pov = nullptr, const QList<PovPicker::Option>& povOptions = {},
                         const QString& narratorId = QString(), PageBackground* background = nullptr)
{
    ChapterSheetSpec spec;
    spec.kind = ChapterSheetSpec::Chapter;
    spec.editMode = editMode;
    spec.title = *title;
    spec.marker = *marker;
    spec.summary = *summary;
    spec.type = type->isEmpty() ? QStringLiteral("chapter") : *type;
    spec.typeLabel = *typeLabel;
    spec.showPov = povOther != nullptr;
    spec.povOther = povOther && *povOther;
    if (pov) { spec.pov = *pov; spec.povOptions = povOptions; spec.narratorId = narratorId; }
    if (background) {
        spec.showBackground = true;
        spec.background = *background;
        // de cima: o fundo do livro; sem ele, a imagem da folha do tema
        const Manuscript* ms = model ? model->findManuscript(manuscriptId) : nullptr;
        if (ms && ms->background.isSet()) {
            spec.inheritBackground = ms->background;
            spec.inheritFrom = QStringLiteral("book");
        } else {
            spec.inheritBackground = PageBg::themeBackground();
            spec.inheritFrom = QStringLiteral("theme");
        }
    }
    if (model) {
        // posição na gaveta e capítulo anterior (atalhos "=" e "+1 dia")
        const QList<const Chapter*> chs = model->orderedChaptersForManuscript(manuscriptId);
        int idx = -1;
        for (int i = 0; i < chs.size(); ++i) if (chs[i]->id == chapterId) { idx = i; break; }
        spec.position = editMode ? (idx >= 0 ? idx + 1 : 0) : int(chs.size()) + 1;
        const int prev = editMode ? idx - 1 : int(chs.size()) - 1;
        if (prev >= 0 && prev < chs.size()) spec.prevMarker = chapterEffectiveMarker(*chs[prev]);
        if (const Manuscript* ms = model->findManuscript(manuscriptId)) spec.startMarker = ms->storyStartMarker;
        spec.previewLabel = [model, manuscriptId, chapterId](const QString& t, const QString& tl) {
            return model->previewChapterDisplayLabel(manuscriptId, t, t == QLatin1String("custom") ? tl : QString(), chapterId);
        };
    }
    if (!runChapterSheet(parent, spec)) return false;
    // Título vazio não é "cancelou" — é "use o padrão" (o placeholder mostra qual).
    *title     = spec.title;
    *marker    = spec.marker;
    *summary   = spec.summary;
    *type      = spec.type;
    *typeLabel = spec.typeLabel;
    if (povOther) *povOther = spec.povOther;
    if (openAfter) *openAfter = spec.openAfter;
    if (pov) *pov = spec.pov;
    if (background) {
        // "tirar do livro" e "Usar em todos os capítulos" mexem no livro; o
        // capítulo que virou o fundo do livro passa a herdar dele
        if (model && spec.clearInherited) model->updateManuscriptBackground(manuscriptId, PageBackground());
        if (model && spec.useForAll) {
            model->updateManuscriptBackground(manuscriptId, spec.background);
            *background = PageBackground();
        } else {
            *background = spec.background;
        }
    }
    return true;
}

// Diálogo de cena: mesma folha, sem tipo. Se optOutChecked != nullptr, mostra
// o "não perguntar a cada cena nova" (só no popup automático da cena criada
// com "----"). chapter/sceneIndex dão o contexto: o que a cena herda do
// capítulo e o marcador da cena anterior (atalhos de tempo). povOther segue o
// contrato de promptChapterDialog. Retorna false se cancelado.
bool promptSceneDialog(QWidget* parent, bool editMode, QString* title,
                       QString* marker, QString* summary, bool* optOutChecked = nullptr,
                       bool* povOther = nullptr, ProjectModel* model = nullptr,
                       const QString& chapterId = QString(), int sceneIndex = -1,
                       PageBackground* background = nullptr)
{
    ChapterSheetSpec spec;
    spec.kind = ChapterSheetSpec::Scene;
    spec.editMode = editMode;
    spec.titlePlaceholder = sceneIndex >= 0 ? QObject::tr("Cena %1").arg(sceneIndex + 1) : QObject::tr("Título da cena");
    // o nome padrão aparece como placeholder, não como texto a apagar
    spec.title = *title == spec.titlePlaceholder ? QString() : *title;
    spec.marker = *marker;
    spec.summary = *summary;
    spec.showPov = povOther != nullptr;
    spec.povOther = povOther && *povOther;
    spec.showOptOut = optOutChecked != nullptr;
    if (background) {
        spec.showBackground = true;
        spec.background = *background;
        if (model) spec.inheritBackground = PageBg::resolve(model->effectiveBackground(chapterId));
        spec.inheritFrom = QStringLiteral("chapter");
    }
    if (model && !chapterId.isEmpty()) {
        if (const Chapter* c = model->findChapter(chapterId)) {
            spec.inheritMarker = c->timeMarker.trimmed();
            spec.inheritSummary = c->summary.trimmed();
            for (int i = qMin(sceneIndex, int(c->scenes.size())) - 1; i >= 0; --i)
                if (!c->scenes[i].timeMarker.trimmed().isEmpty()) { spec.prevMarker = c->scenes[i].timeMarker.trimmed(); break; }
            if (spec.prevMarker.isEmpty()) spec.prevMarker = spec.inheritMarker;
            if (const Manuscript* ms = model->findManuscript(c->manuscriptId)) spec.startMarker = ms->storyStartMarker;
        }
    }
    if (!runChapterSheet(parent, spec)) return false;
    *title   = spec.title;
    *marker  = spec.marker;
    *summary = spec.summary;
    if (optOutChecked) *optOutChecked = spec.optOut;
    if (povOther) *povOther = spec.povOther;
    if (background) *background = spec.background;
    return true;
}

// Diálogo de manuscrito: título + "quando a história se passa" (marcador
// temporal opcional, data-base da linha do tempo) + sinopse e capa próprias
// (opcionais — se deixadas em branco, a exibição cai no fallback do
// projeto, ver ProjectModel::manuscriptEffective*). Usado tanto na criação
// quanto na edição. Retorna false se cancelado.
bool promptManuscriptDialog(QWidget* parent, bool editMode,
                            QString* title, QString* storyStart,
                            QString* synopsis, QString* coverDataUrl)
{
    // A folha (ver Sheets::askManuscript): capa, título, data-base e sinopse.
    return Sheets::askManuscript(parent, editMode, title, storyStart, synopsis, coverDataUrl);
}

// Pede título/sinopse/capa de um manuscrito novo + "quando a história se
// passa", cria e o torna ativo. Retorna o id do manuscrito criado, ou
// string vazia se o usuário cancelar.
QString promptCreateManuscript(QWidget* parent, ProjectModel* projectModel)
{
    QString title, storyStart, synopsis, coverDataUrl;
    if (!promptManuscriptDialog(parent, false, &title, &storyStart, &synopsis, &coverDataUrl))
        return QString();

    Manuscript m;
    m.id = ProjectModel::uid();
    m.title = title;
    m.storyStartMarker = storyStart;
    m.synopsis = synopsis;
    m.coverDataUrl = coverDataUrl;
    projectModel->addManuscript(m);
    projectModel->setActiveManuscriptId(m.id);
    return m.id;
}

// Parseia uma cor no formato "rgba(r,g,b,a)" (o resto fica como hex). A versão
// do QColor antes do Qt 6.6 não cobre essa sintaxe.
QColor parseColor(const QString& s)
{
    // Theme::toColor entende os dois formatos de alpha (0..255 e 0..1). O
    // parser antigo daqui só lia inteiro: "rgba(255,126,219,0.28)" falhava,
    // virava cor inválida e a sombra/halo saía PRETA (achado no SynthWave).
    return Theme::toColor(s);
}

// Configura margens externas do frame float. O lado virado pra borda da página
// fica em 0 (não há texto pra afastar); o lado do texto recebe o gap real.
void applyFloatFrameStyle(QTextFrameFormat &ff, bool isLeft, int w)
{
    EditorImages::applyFloatFrameStyle(ff, isLeft, w);
}

// Grava no disco a imagem recortada no diálogo de inserção e devolve o caminho
// do arquivo. Precisa virar arquivo de verdade: o documento guarda a imagem por
// URL e refreshImageResource relê do disco a cada abertura — data URL em
// memória não sobreviveria ao primeiro fechamento do projeto.
// Vai pra dentro do projeto (entra no backup junto com o resto); sem projeto
// aberto ("Nova Ideia" ainda sem pasta), cai nos dados do app.
static QString saveCroppedImage(const QImage& img, const QString& sourcePath,
                                const QString& projectRoot) {
    const QString baseDir = projectRoot.isEmpty()
        ? QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                          + QStringLiteral("/imagens"))
        : QDir::cleanPath(projectRoot + QStringLiteral("/imagens"));

    // JPEG em foto (arquivo pequeno), PNG quando há transparência a preservar.
    const bool png = img.hasAlphaChannel();
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    if (!img.save(&buf, png ? "PNG" : "JPEG", png ? -1 : 95)) return QString();

    const QString stem = QFileInfo(sourcePath).completeBaseName();
    const QString name = QStringLiteral("%1-%2.%3")
        .arg(stem.isEmpty() ? QStringLiteral("imagem") : stem,
             QUuid::createUuid().toString(QUuid::WithoutBraces).left(8),
             png ? QStringLiteral("png") : QStringLiteral("jpg"));
    const QString fullPath = QDir::cleanPath(baseDir + QStringLiteral("/") + name);

    if (!ProjectStorage::writeBinary(fullPath, bytes)) return QString();
    return fullPath;
}

// Recarrega a imagem do disco, redimensiona suavemente para o novo displayWidth e
// atualiza o cache de recursos do documento. Necessário quando o usuário altera a
// largura da imagem — o cache teria o pixmap na escala antiga.
static void refreshImageResource(QTextEdit* editor, const QUrl& url, int displayW) {
    const QString filePath = url.toLocalFile();
    if (filePath.isEmpty()) return;
    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) return;
    const qreal dpr = editor->devicePixelRatioF();
    const int physW = qRound(displayW * dpr);
    if (physW > 0 && physW < img.width()) {
        const int physH = qRound(qreal(img.height()) * physW / img.width());
        img = img.scaled(physW, physH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    QPixmap pm = QPixmap::fromImage(std::move(img));
    pm.setDevicePixelRatio(dpr);
    editor->document()->addResource(QTextDocument::ImageResource, url, QVariant(pm));
    editor->viewport()->update();
}
}

// Widget flutuante que mostra "Voltando/Avançando para Cap. X" com barra de
// progresso preenchendo da esquerda enquanto o timer de auto-navegação corre.
class AutoNavHint : public QWidget {
public:
    AutoNavHint(QWidget* parent) : QWidget(parent) {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setFixedSize(190, 28);
    }
    void setProgress(float p) { if (m_progress != p) { m_progress = p; update(); } }
    void setText(const QString& t) { if (m_text != t) { m_text = t; update(); } }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRect r = rect().adjusted(0, 2, -2, -2);
        p.setPen(Qt::NoPen);
        // Fundo escuro semi-transparente
        p.setBrush(QColor(18, 18, 18, 215));
        p.drawRoundedRect(r, 5, 5);
        // Preenchimento de progresso
        if (m_progress > 0.0f) {
            QColor ac = QColor(Theme::accentDefault());
            ac.setAlpha(170);
            QRect fill = r;
            fill.setWidth(qRound(r.width() * m_progress));
            p.setBrush(ac);
            p.drawRoundedRect(fill, 5, 5);
        }
        // Texto
        p.setPen(QColor(220, 220, 220));
        QFont f = font();
        f.setPointSizeF(8.0);
        p.setFont(f);
        p.drawText(r.adjusted(7, 0, -7, 0), Qt::AlignVCenter | Qt::AlignLeft, m_text);
    }

private:
    float m_progress = 0.0f;
    QString m_text;
};

// Halo da página — o brilho que escapa da folha e cai por cima das barras.
//
// Por que existe um widget só pra isso: a sombra da página é um
// QGraphicsDropShadowEffect no editorColumn, que vive DENTRO da QScrollArea.
// O viewport corta o efeito na borda, então um tema cuja "sombra" é clara
// (Arc Light, Light Table, Blacklight) só consegue mostrar uma listra fina de
// luz colada na folha. E, mesmo sem o corte, LeftBar e TopToolbar são filhas
// da janela — ficam sempre ACIMA do editor.
//
// Este overlay é filho da janela, fica acima das barras e pinta só o que
// vaza para FORA da página (a folha em si é recortada, senão o halo lavaria
// o texto). O resultado é a luz batendo nas barras, que é o efeito que a
// sombra sozinha não consegue dar.
//
// Liga só onde o tema declara t.pageGlowEnabled — hoje Arc Light, Light Table
// e Blacklight. Os outros 283 temas não veem diferença nenhuma.
class PageGlow : public QWidget {
public:
    explicit PageGlow(QWidget* parent) : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }

    // pageRect em coordenadas DESTE widget já é o suficiente: quem posiciona
    // (positionPageGlow) passa o retângulo da folha em coordenadas da janela e
    // a geometria do overlay é esse retângulo inflado pelo raio.
    void setSource(const QRect& pageRectInWindow, const QColor& color,
                   int blurRadius, int offsetY, int cornerRadius)
    {
        const QRect g = pageRectInWindow.adjusted(-blurRadius, -blurRadius,
                                                  blurRadius, blurRadius + offsetY);
        const bool sameShape = (m_page == pageRectInWindow && m_color == color
                                && m_blur == blurRadius && m_offset == offsetY
                                && m_corner == cornerRadius);
        m_page   = pageRectInWindow;
        m_color  = color;
        m_blur   = blurRadius;
        m_offset = offsetY;
        m_corner = cornerRadius;
        if (geometry() != g) setGeometry(g);
        if (!sameShape) { m_cache = QPixmap(); update(); }
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (m_page.isEmpty() || m_blur <= 0) return;
        if (m_cache.isNull()) rebuildCache();
        if (m_cache.isNull()) return;
        QPainter p(this);
        // A folha é opaca e se pinta sozinha; o halo só existe do lado de fora.
        QRegion outside(rect());
        outside -= QRegion(m_page.translated(-geometry().topLeft()), QRegion::Rectangle);
        p.setClipRegion(outside);
        p.drawPixmap(0, 0, m_cache);
    }

private:
    // Camadas concêntricas em vez de blur de verdade: o cache é reconstruído só
    // quando a folha muda de tamanho ou o tema troca, então vale mais um degradê
    // barato e previsível do que montar uma QGraphicsScene só pra borrar.
    void rebuildCache() {
        const QSize sz = size();
        if (sz.isEmpty()) return;
        // QImage com alfa explícito, não QPixmap: um QPixmap recém-criado pode
        // nascer sem canal alfa, e aí fill(Qt::transparent) pinta PRETO OPACO —
        // que aparecia como uma moldura preta em volta da página e por cima da
        // barra (invisível nos temas escuros, gritante nos claros).
        QImage img(sz * devicePixelRatioF(), QImage::Format_ARGB32_Premultiplied);
        img.setDevicePixelRatio(devicePixelRatioF());
        img.fill(Qt::transparent);

        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);

        const QRectF core(m_blur, m_blur + m_offset, m_page.width(), m_page.height());
        const int steps = qBound(8, m_blur, 48);
        for (int i = steps; i >= 1; --i) {
            const qreal t = qreal(i) / steps;          // 1 = borda externa
            const qreal grow = t * m_blur;
            // Queda quadrática: perto da folha satura, longe some.
            const qreal falloff = (1.0 - t) * (1.0 - t);
            QColor c = m_color;
            c.setAlphaF(qBound(0.0, m_color.alphaF() * falloff * 0.5, 1.0));
            p.setBrush(c);
            const qreal r = m_corner + grow * 0.5;
            p.drawRoundedRect(core.adjusted(-grow, -grow, grow, grow), r, r);
        }
        p.end();
        m_cache = QPixmap::fromImage(img);
    }

    QRect m_page;
    QColor m_color;
    int m_blur = 0;
    int m_offset = 0;
    int m_corner = 0;
    QPixmap m_cache;
};

MainWindow::~MainWindow() {
    // O editor morre depois dos membros desta janela (é filho dela) e, ao
    // perder o foco na desmontagem, avisa "apaga o realce" — o aviso caía num
    // MainWindow já meio desmontado (crash no fechamento, achado na cobaia de
    // cenas em 18/12). Daqui pra frente a janela não escuta mais o editor.
    if (editor) disconnect(editor, nullptr, this, nullptr);
    // mainMenuDialog é criado sem parent (pra ter taskbar entry própria),
    // então não morre junto com o MainWindow — temos que deletar à mão.
    delete mainMenuDialog;
    mainMenuDialog = nullptr;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , editor(new SpellEditor)
    , toolbar(new TopToolbar(this, loadTopToolbarSide()))
    , imageOverlay(nullptr)
    , leftBar(nullptr)
    , drawerListPanel(nullptr)
    , manuscriptPanel(nullptr)
    , projectModel(new ProjectModel(this))
    , docCache(new DocCache(this))
    , editorHost(nullptr)
    , variationBar(nullptr)
    , projectSaver(nullptr)
    , wordCounter(nullptr)
    , wordCountPanel(nullptr)
    , refMenuPanel(nullptr)
    , elementsStore(nullptr)
    , spellChecker(nullptr)
    , spellHighlighter(nullptr)
    , settingsPanel(nullptr)
    , themesPanel(nullptr)
    , selectionPopup(nullptr)
    , editorContainer(nullptr)
    , editorColumn(nullptr)
    , toolbarHolder(nullptr)
    , selBoldBtn(nullptr)
    , selItalicBtn(nullptr)
    , selUnderlineBtn(nullptr)
    , selStrikeBtn(nullptr)
    , sceneDetectTimer(nullptr)
    , currentFontFamily(QStringLiteral("Alegreya"))
    , currentFontSize(16)
    , currentLineHeight(115)
    , firstLineIndentEnabled(true)
    , paragraphSpacingBefore(0)
    , paragraphSpacingAfter(0)
    , focusModeEnabled(false)
    , baseTextColor(QColor(Theme::editorTextColor()))
{
    // Escolha do tema no primeiro projeto (19/11/2026): quem já usava o Qenna
    // antes dela (tem projeto recente ou já trocou de tema) não vê a janela.
    {
        QSettings s;
        if (!s.contains(QStringLiteral("onboarding/themeChosen"))
            && (!s.value(QStringLiteral("recentProjects/list")).toStringList().isEmpty()
                || s.contains(QStringLiteral("theme/currentId"))))
            s.setValue(QStringLiteral("onboarding/themeChosen"), true);
        // Passeio de boas-vindas (07/12/2026): quem já usava o Qenna quando ele
        // chegou não é perguntado (acha o passeio na Ajuda). A marca "known" só
        // é gravada uma vez, no primeiro boot com o passeio: assim quem é novo
        // e disse "Agora não" continua sendo perguntado no projeto seguinte.
        if (!s.contains(QStringLiteral("onboarding/tourKnown"))) {
            if (!s.value(QStringLiteral("recentProjects/list")).toStringList().isEmpty()
                || s.contains(QStringLiteral("theme/currentId")))
                s.setValue(QStringLiteral("onboarding/tourSeen"), true);
            s.setValue(QStringLiteral("onboarding/tourKnown"), true);
        }
    }
    baseWindowTitle = tr("Qenna Writer");
    setWindowTitle(baseWindowTitle);

    connect(qApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) {
            if (!isMinimized()) restoreFloatingPopups();
        } else {
            suspendFloatingPopups();
        }
    });

    // Toolbar flutuante: filho direto de this, posicionado sobre o centralWidget.
    // Sem setMenuWidget — o centralWidget ocupa a janela inteira (incluindo atrás
    // da toolbar), permitindo que a página vaze 100% até o topo.
    auto *holder = new QWidget(this);
    holder->setObjectName(QStringLiteral("topToolbarHolder"));
    holder->setAttribute(Qt::WA_StyledBackground, true);
    holder->setStyleSheet(QStringLiteral("#topToolbarHolder { background: %1; }").arg(Theme::appBackground()));
    toolbarHolder = holder;
    const bool toolbarVertical = toolbar->isVertical();
    auto *holderLayout = new QBoxLayout(
        toolbarVertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight, holder);
    holderLayout->setContentsMargins(toolbarVertical ? 0 : 12, toolbarVertical ? 12 : 0,
                                      toolbarVertical ? 4 : 12, toolbarVertical ? 12 : 4);
    holderLayout->setSpacing(0);
    // Stretch dos dois lados: com a barra horizontal tendo a largura do proprio
    // conteudo (QSizePolicy::Maximum), sao eles que a centralizam no topo. Na
    // vertical o holder ja e do tamanho da barra e eles ficam com zero.
    holderLayout->addStretch(1);
    holderLayout->addWidget(toolbar);
    holderLayout->addStretch(1);
    toolbar->installEventFilter(this); // auto-hide da toolbar no modo focado
    // Troca de lado ao vivo: a TopToolbar cuida de si mesma e avisa; o resto da
    // janela (holder, faixa de titulo, insets, folha) reage aqui.
    connect(toolbar, &TopToolbar::barSideChanged, this, [this]() { applyToolbarSide(); });
    // Estilo da barra (clássica ou faixa): a altura muda, o resto da janela acompanha.
    connect(toolbar, &TopToolbar::barStyleChanged, this, [this](TopToolbar::BarStyle st) {
        applyToolbarSide();
        if (settingsPanel) settingsPanel->setTopToolbarStyle(int(st));
        if (settingsPanel) settingsPanel->setRibbonFloating(toolbar->ribbonFloating());
    });
    connect(toolbar, &TopToolbar::pageModeToggled, this, &MainWindow::setPageModeEnabled);
    connect(toolbar, &TopToolbar::ribbonPlacementChanged, this, [this](bool floating) {
        applyToolbarSide();
        if (settingsPanel) settingsPanel->setRibbonFloating(floating);
    });
    toolbar->pageHeightMaximum = [this]() { return availableSheetHeight(); };

    resize(1100, 800);
    setWindowState(windowState() | Qt::WindowMaximized);

    // Aplica limite de docs na RAM salvo nas configurações (default 6).
    docCache->setMaxDocs(QSettings().value(QStringLiteral("docCache/maxDocs"), 6).toInt());

    // Lê preferências globais no startup — não depender de o painel de settings ser aberto.
    m_autoNavEnabled  = QSettings().value(QStringLiteral("editor/autoNavEnabled"),  true).toBool();
    detectionEnabled  = QSettings().value(QStringLiteral("editor/detectionEnabled"), true).toBool();
    m_dialogueDetectionEnabled = QSettings().value(QStringLiteral("editor/dialogueDetectionEnabled"), true).toBool();

    m_barWidthMode = qBound(0, QSettings().value(QStringLiteral("ui/topToolbarWidthMode"), 0).toInt(), 2);
    m_barWidthPx = qBound(400, QSettings().value(QStringLiteral("ui/topToolbarWidthPx"), 900).toInt(), 2400);

    setupEditor();
    setupToolbar();
    applyBackgroundFromTheme();
    applyEditorStyle();
    applyPageShadow();

    QPalette p = editor->palette();
    p.setColor(QPalette::Text, baseTextColor);
    editor->setPalette(p);

    imageOverlay = new ImageOverlay(editor->viewport());
    imageOverlay->hide();
    connect(imageOverlay, &ImageOverlay::widthChangeRequested, this, &MainWindow::changeSelectedImageWidth);
    connect(imageOverlay, &ImageOverlay::alignmentRequested, this, &MainWindow::changeSelectedImageAlignment);
    imageHandles = new ImageHandlesOverlay(editor->viewport());
    imageOverlay->raise();
    editor->setImageMimeHandler([this](const QMimeData *m) { return insertImagesFromMime(m); });
    // Imagem selecionada (com as alças): Delete/Backspace apaga, Esc solta.
    editor->setKeyInterceptor([this](QKeyEvent *e) {
        if (trechoKeyIntercept(e)) return true;   // trecho escondido (Trechos)
        if (!imageHandles || !imageHandles->hasSelection() || m_imgDrag != ImgDrag::None)
            return false;
        if (e->key() == Qt::Key_Escape) { hideOverlay(); return true; }
        if (e->key() != Qt::Key_Delete && e->key() != Qt::Key_Backspace) return false;
        if (e->modifiers() & ~(Qt::KeypadModifier)) return false;
        if (selectedImageCursor.isNull() || selectedImageCursor.document() != editor->document()
            || selectedImageCursor.selectionEnd() - selectedImageCursor.selectionStart() != 1
            || !selectedImageCursor.charFormat().isImageFormat()) {
            hideOverlay();
            return false;
        }
        const int at = EditorImages::deleteImage(editor, selectedImageCursor.selectionStart());
        hideOverlay();
        if (at >= 0) {
            QTextCursor c(editor->document());
            c.setPosition(qBound(0, at, editor->document()->characterCount() - 1));
            editor->setTextCursor(c);
        }
        return true;
    });
    // Digitou do lado de uma imagem flutuante: o layout do Qt refaz só a linha
    // mexida e os parágrafos de baixo passavam por cima da imagem (print do Pe,
    // 14/12). Refaz o trecho em volta dela, uma vez por rodada de eventos.
    connect(editor->document(), &QTextDocument::contentsChange, this, [this](int pos, int, int) {
        if (editor->document()->rootFrame()->childFrames().isEmpty()) return;
        m_floatReflowFrom = m_floatReflowPending ? qMin(m_floatReflowFrom, pos) : pos;
        if (m_floatReflowPending) return;
        m_floatReflowPending = true;
        QTimer::singleShot(0, this, [this]() {
            m_floatReflowPending = false;
            EditorImages::reflowNear(editor->document(), m_floatReflowFrom);
        });
    });
    // Texto mudou (digitou, desfez, trocou de capítulo): alças acompanham a imagem.
    connect(editor, &QTextEdit::textChanged, this, [this]() {
        if (imageHandles && imageHandles->hasSelection() && m_imgDrag == ImgDrag::None)
            QTimer::singleShot(0, this, [this]() { repositionImageUi(); });
    });

    editor->viewport()->installEventFilter(this);
    editor->viewport()->setMouseTracking(true);
    connect(editor->verticalScrollBar(), &QAbstractSlider::valueChanged, this, [this]() {
        repositionImageUi();
        if (markerHoverPopup && markerHoverPopup->isVisible()) {
            markerHoverPopup->hide();
            markerHoverId.clear();
        }
    });

    // Checagem de atualização: silenciosa, em background, logo depois do
    // startup — é assíncrona, e o aviso tem que chegar enquanto o menu
    // principal ainda está na tela (é lá que ele aparece grande).
    m_updateChecker = new UpdateChecker(this);
    // O instalador grava "started X" antes de copiar e "done X" no fim. Se
    // ficou em "started", a atualização parou no meio — e como o exe já é o
    // da versão nova, a checagem normal nunca mais ofereceria nada.
    {
        QFile st(QCoreApplication::applicationDirPath() + QStringLiteral("/install-state.txt"));
        if (st.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QStringList parts = QString::fromUtf8(st.readAll()).trimmed().split(QLatin1Char(' '));
            if (parts.size() == 2 && parts.at(0) == QLatin1String("started"))
                m_installIncompleteVersion = parts.at(1);
        }
        if (!m_installIncompleteVersion.isEmpty()) m_updateChecker->setOfferSameVersion(true);
        // Atualizou de verdade: o instalador guardado (~250 MB) já não serve.
        QSettings qs;
        const QString cachedVer = qs.value(QStringLiteral("update/setupVersion")).toString();
        if (!cachedVer.isEmpty() && m_installIncompleteVersion.isEmpty()
            && UpdateChecker::compareVersions(cachedVer, QStringLiteral(APP_VERSION)) <= 0) {
            QFile::remove(qs.value(QStringLiteral("update/setupPath")).toString());
            qs.remove(QStringLiteral("update/setupVersion"));
            qs.remove(QStringLiteral("update/setupPath"));
            qs.remove(QStringLiteral("update/setupSize"));
        }
    }
    connect(m_updateChecker, &UpdateChecker::updateAvailable, this,
            [this](const QString& version, const QString& downloadUrl, const QString&, const QString& releaseNotes) {
                showUpdateToast(version, downloadUrl, releaseNotes);
            });
    QTimer::singleShot(1200, this, [this]() {
        if (m_updateChecker) m_updateChecker->check();
    });
}

static QString resumeGroupFor(const QString& root);
static QList<ManuscriptPanel::ResumeEntry> readResumeTrail(const QString& root);

void MainWindow::setupEditor()
{
    editor->setFrameStyle(0);
    editor->setAcceptRichText(false);
    editor->setFixedWidth(EditorLayout::pageWidth());
    // Cursor que desliza (o feeling do Word) — Configurações › Interface.
    SmoothCaret::install(editor);

    leftBar = new LeftBar(projectModel, this);
    leftBar->installEventFilter(this); // auto-hide no modo focado
    // Lado salvo da LeftBar. Só DEPOIS dela existir — o applyLeftBarSide() em si
    // fica pra depois do editorContainer ser montado (ver fim do construtor),
    // porque ele mexe no layout do container.
    leftBar->setBarSide(loadLeftBarSide());
    connect(leftBar, &LeftBar::barSideChanged, this, [this]() { applyLeftBarSide(); });
    // RightBar: a irmã do outro lado. Entra no layout junto com a LeftBar (ver
    // applyLeftBarSide), e os botões dela ligam nos mesmos sinais da barra de cima.
    rightBar = new RightBar(this);
    rightBar->hide();

    // Relevo (Configurações › Aparência): as três barras dormem gravadas na
    // mesa e acordam com o mouse.
    {
        auto* rl = new RelevoController(leftBar);
        rl->extraHover = [this]() { return leftBar && leftBar->labelsUnderMouse(); };
        rl->canRest = [this]() { return leftBar && !leftBar->chromeHidden(); };
        auto* rr = new RelevoController(rightBar);
        rr->extraHover = [this]() { return rightBar && rightBar->labelsUnderMouse(); };
        rr->canRest = [this]() { return rightBar && !rightBar->chromeHidden(); };
        new RelevoController(toolbar);
    }
    drawerListPanel = new DrawerListPanel(projectModel, this);
    connect(drawerListPanel, &DrawerListPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("personagens")); });
    // Busca dentro da gaveta: precisa do cache (documento aberto tem a versão
    // mais nova, ainda não salva) e da raiz do projeto (pra ler o resto).
    drawerListPanel->setDocCache(docCache);
    connect(drawerListPanel, &DrawerListPanel::panelWidthChanged, this, &MainWindow::positionSidePanels);
    connect(drawerListPanel, &DrawerListPanel::panelHeightChanged, this, &MainWindow::positionSidePanels);
    m_presenceProvider = [this](
        const QStringList& names,
        QHash<QString, CharPresenceResult>* out,
        int* outTotalScenes,
        int* outTotalChapters)
    {
        if (!projectModel) return;

        const auto& chapters = projectModel->chapters();
        *outTotalChapters = chapters.size();
        *outTotalScenes   = 0;

        // Inicializa resultado vazio para cada personagem
        for (const QString& n : names)
            (*out)[n.toLower()] = CharPresenceResult{};

        // Presença com a MESMA regra do editor (09/12/2026). Antes era uma busca à parte (o nome
        // duas vezes na mesma cena, sem apelido, sem narrador, sem as marcas do cabeçalho): num livro
        // de muito diálogo, em que o nome quase não é escrito, todo mundo dava 0% enquanto o editor
        // mostrava a personagem no capítulo. Agora o capítulo conta se:
        //   - a ficha está marcada nele (automática ou à mão, o que o cabeçalho mostra), ou
        //   - um gatilho (nome, pedaço do nome, apelido) aparece escrito como nome kThreshold vezes, ou
        //   - é o narrador e o capítulo tem texto;
        // e não conta se o usuário tirou a ficha dali ou mandou "nunca".
        // A cena conta pela marca dela ou pelo nome escrito nela, igual à derivação por cena do editor.
        const QList<Element> allElements = elementsStore ? elementsStore->elements() : QList<Element>();
        const QSet<QString> shared = CharacterDetector::sharedNameParts(allElements);
        struct Probe {
            QString key;      // nome em minúsculas (chave do resultado)
            QString id;       // ficha (vazio = nome solto, sem ficha)
            bool narrator = false;
            QVector<QRegularExpression> regexes;
        };
        QVector<Probe> probes;
        for (const QString& n : names) {
            Probe pr;
            pr.key = n.toLower();
            const Element* el = nullptr;
            for (const Element& e : allElements)
                if (e.type == QStringLiteral("character") && e.name.compare(n, Qt::CaseInsensitive) == 0) { el = &e; break; }
            QStringList tokens;
            if (el) {
                pr.id = el->id;
                pr.narrator = el->narrator;
                tokens = CharacterDetector::buildTokens(*el, shared);
            } else {
                Element tmp;
                tmp.name = n;
                tokens = CharacterDetector::buildTokens(tmp, shared);
            }
            for (const QString& t : tokens) pr.regexes.append(CharacterDetector::tokenRegex(t));
            if (pr.regexes.isEmpty() && !pr.narrator && pr.id.isEmpty()) continue;
            probes.append(pr);
        }

        const QRegularExpression tagRe(QStringLiteral("<[^>]+>"));
        auto stripHtml = [&](const QString& html) -> QString {
            QString t = html;
            t.replace(QRegularExpression(QStringLiteral("</p>|<br\\s*/?>"), QRegularExpression::CaseInsensitiveOption),
                      QStringLiteral("\n"));
            t.remove(tagRe);
            t.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
            t.replace(QStringLiteral("&amp;"),  QStringLiteral("&"));
            t.replace(QStringLiteral("&lt;"),   QStringLiteral("<"));
            t.replace(QStringLiteral("&gt;"),   QStringLiteral(">"));
            t.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
            t.replace(QStringLiteral("&#39;"),  QStringLiteral("'"));
            return t;   // com maiúsculas: o nome conta só escrito como nome
        };
        auto named = [](const Probe& pr, const QString& text, int need) {
            for (const QRegularExpression& re : pr.regexes)
                if (CharacterDetector::countNamed(re, text, need) >= need) return true;
            return false;
        };
        const QRegularExpression wsRe(QStringLiteral("\\s+"));

        for (const Chapter& ch : chapters) {
            const QString chKey = DocCache::chapterKey(ch.manuscriptId, ch.id);
            QString html;
            if (docCache && docCache->has(chKey)) {
                html = docCache->get(chKey);
            } else {
                bool ok = false;
                html = ProjectStorage::readChapter(projectRoot, ch.file, &ok);
            }
            if (html.isEmpty()) continue;

            const QStringList sceneHtmls = SceneUtils::splitHtmlIntoScenes(html);
            const bool multiScene = sceneHtmls.size() > 1;
            *outTotalScenes += multiScene ? sceneHtmls.size() : 1;

            const QString chTitle = ch.title.isEmpty()
                ? tr("Capítulo %1").arg(ch.order + 1) : ch.title;
            const QString plain = stripHtml(html);
            const int words = plain.split(wsRe, Qt::SkipEmptyParts).size();
            const QString elemKey = ElementsStore::elementDocKeyForChapter(ch.manuscriptId, ch.id);
            const QStringList markedList = elementsStore ? elementsStore->docElementIds(elemKey) : QStringList();
            const QSet<QString> marked(markedList.cbegin(), markedList.cend());
            QStringList scenePlain;
            if (multiScene) for (const QString& sh : sceneHtmls) scenePlain.append(stripHtml(sh));

            for (const Probe& pr : probes) {
                bool present = false;
                if (!pr.id.isEmpty() && marked.contains(pr.id)) {
                    present = true;   // marcado (automático ou à mão): o cabeçalho mostra, a estatística conta
                } else {
                    const bool blocked = !pr.id.isEmpty()
                        && (detectionNeverIds.contains(pr.id)
                            || detectionRejectedKeys.contains(elemKey + QLatin1Char(':') + pr.id));
                    if (!blocked) {
                        if (pr.narrator) present = words >= CharacterDetector::kNarratorMinWords;
                        else present = named(pr, plain, CharacterDetector::kThreshold);
                    }
                }
                if (!present) continue;

                PresenceChapterEntry chEntry;
                chEntry.id    = ch.id;
                chEntry.title = chTitle;
                CharPresenceResult& res = (*out)[pr.key];
                if (!multiScene) {
                    res.sceneCount++;
                } else {
                    for (int si = 0; si < scenePlain.size(); ++si) {
                        bool inScene = pr.narrator;   // o narrador conta em toda cena do capítulo dele
                        if (!inScene && si < ch.scenes.size() && !pr.id.isEmpty()) {
                            const QString sceneKey = ElementsStore::elementDocKeyForScene(
                                ch.manuscriptId, ch.id, ch.scenes[si].id);
                            if (elementsStore && elementsStore->docElementIds(sceneKey).contains(pr.id))
                                inScene = true;
                            else if (!detectionRejectedKeys.contains(sceneKey + QLatin1Char(':') + pr.id))
                                inScene = named(pr, scenePlain[si], CharacterDetector::kSceneMinMentions);
                        } else if (!inScene && pr.id.isEmpty()) {
                            inScene = named(pr, scenePlain[si], CharacterDetector::kSceneMinMentions);
                        }
                        if (!inScene) continue;
                        PresenceSceneEntry scEntry;
                        scEntry.index = si;
                        scEntry.title = (si < ch.scenes.size()) ? ch.scenes[si].title : QString();
                        chEntry.scenes.append(scEntry);
                        res.sceneCount++;
                    }
                }
                res.chapters.append(chEntry);
                res.chapterCount++;
            }
        }
    };
    manuscriptPanel = new ManuscriptPanel(projectModel, this);
    connect(manuscriptPanel, &ManuscriptPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("manuscritos")); });
    editorHost = new EditorHost(editor, docCache, projectModel, this);
    editor->setEnabled(false);

    // Persiste o último doc aberto por projeto — restaurado no próximo load.
    // Ignora Disabled (estado transitório durante troca de projeto).
    connect(editorHost, &EditorHost::viewModeChanged, this, &MainWindow::updateDocCachePinnedKeys);
    // Tema Animado que reage à troca de documento (Echelon: visão noturna por 2 s)
    connect(editorHost, &EditorHost::viewModeChanged, this, []() { AnimBg::sceneEvent(QStringLiteral("document")); });
    auto syncTimelineLocation = [this]() {
        if (!timelinePanel && !outlinePanel) return;
        const auto vm = editorHost->scopeViewMode();   // no livro inteiro: o capítulo do cursor
        const bool chapterish = vm.type == EditorHost::SceneDoc || vm.type == EditorHost::ChapterDoc;
        const QString ms = chapterish ? vm.manuscriptId : QString();
        const QString ch = chapterish ? vm.chapterId : QString();
        const int sc = vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1;
        if (timelinePanel) timelinePanel->setEditorLocation(ms, ch, sc);
        if (outlinePanel) outlinePanel->setEditorLocation(ms, ch, sc);   // selo ✎ na régua
    };
    connect(editorHost, &EditorHost::viewModeChanged, this, syncTimelineLocation);
    connect(editorHost, &EditorHost::scopeChanged, this, syncTimelineLocation);
    connect(editorHost, &EditorHost::viewModeChanged, this, [this]() {
        if (projectRoot.isEmpty()) return;
        if (editorHost->viewMode().type == EditorHost::Disabled) return;
        rememberLastDocFor(projectRoot);
    });
    // Gaveta de Manuscritos: marca o capítulo/cena aberto.
    auto syncDrawerLocation = [this]() {
        if (!manuscriptPanel) return;
        const auto vm = editorHost->scopeViewMode();
        const bool chapterish = vm.type == EditorHost::SceneDoc || vm.type == EditorHost::ChapterDoc;
        manuscriptPanel->setBookManuscript(editorHost->isBook() ? editorHost->viewMode().manuscriptId : QString());
        manuscriptPanel->setCurrentLocation(chapterish ? vm.chapterId : QString(),
                                            vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1);
    };
    connect(editorHost, &EditorHost::viewModeChanged, this, syncDrawerLocation);
    connect(editorHost, &EditorHost::scopeChanged, this, syncDrawerLocation);
    // o RefMenu não edita um capítulo que o editor passou a mostrar
    connect(editorHost, &EditorHost::viewModeChanged, this, [this]() {
        if (refMenuPanel) refMenuPanel->editorShowsChanged();
    });
    // a abertura de capítulo barrou (ou desfez) uma edição: avisa
    connect(editorHost, &EditorHost::bookEditBlocked, this, [this](const QString& msg) {
        showEditorToast(msg, 3200);
    });
    // "Onde parei": cada flush de texto digitado marca o lugar.
    connect(editorHost, &EditorHost::contentFlushed, this, [this](const QString&) { recordResumePoint(); });
    // A ficha é um DrawerDoc: ao mudar de doc, mostra a ficha se o doc ativo for
    // uma ficha; senão esconde e o editor de texto assume.
    connect(editorHost, &EditorHost::viewModeChanged, this, [this]() {
        const auto vm = editorHost->viewMode();
        if (vm.type == EditorHost::DrawerDoc && projectModel) {
            const DrawerItem* it = projectModel->findDrawerItem(vm.itemId);
            if (it && it->isSheet) { showCharacterSheet(vm.itemId); return; }
        }
        hideCharacterSheet();
    });

    // Spell checker + highlighter. Idioma e custom dict são aplicados a partir
    // do projectModel quando ele carrega (onLoaded → applySpellLanguageFromModel).
    spellChecker = new SpellChecker(this);
    // Dicionário que não vem com o app é baixado sozinho (ver
    // SpellChecker::setLanguage); o aviso existe pra que o corretor calado
    // durante o download não pareça defeito.
    connect(spellChecker, &SpellChecker::dictionaryDownloadStarted, this, [this](const QString& code) {
        showEditorToast(tr("Baixando dicionário: %1…").arg(SpellChecker::labelForLanguage(code)), 2500);
    });
    connect(spellChecker, &SpellChecker::dictionaryDownloadFinished, this,
            [this](const QString& code, bool ok, const QString& error) {
        if (ok) {
            showEditorToast(tr("Dicionário pronto: %1").arg(SpellChecker::labelForLanguage(code)));
            // O baixado sobe pra lista dos instalados (sai do "(baixar)").
            if (settingsPanel)
                settingsPanel->setAvailableSpellLanguages(SpellChecker::availableLanguages(),
                                                          SpellChecker::downloadableLanguages());
        } else {
            CrashLogger::log(QStringLiteral("SpellChecker: download de %1 falhou: %2").arg(code, error));
            showEditorToast(tr("Não foi possível baixar o dicionário (%1)").arg(error), 4000);
        }
    });
    editor->setSpellChecker(spellChecker);
    spellHighlighter = new SpellHighlighter(editor->document(), spellChecker, this);
    spellHighlighter->setTypistAware(true);
    // Livro inteiro: o corretor marca só o capítulo do cursor (o resto do livro
    // fica limpo e leve); trocar de capítulo leva os sublinhados junto.
    spellHighlighter->setBlockGate([this](const QTextBlock& b) {
        return !editorHost || !editorHost->isBook() || editorHost->inScope(b);
    });
    // Letra capitular: o primeiro parágrafo com texto do capítulo (sozinho, na
    // primeira cena, ou depois de cada abertura no livro inteiro). Gaveta,
    // manuscrito solto e roteiro não têm.
    spellHighlighter->setDropCapGate([this](const QTextBlock& b) {
        if (!editorHost || !editor || editor->isScreenplayMode()) return false;
        if (BookSeams::isSeam(b) || b.text().trimmed().isEmpty()) return false;
        const EditorHost::ViewMode vm = editorHost->viewMode();
        for (QTextBlock p = b.previous(); p.isValid(); p = p.previous()) {
            if (BookSeams::isSeam(p)) return vm.type == EditorHost::BookDoc;
            if (!p.text().trimmed().isEmpty()) return false;
        }
        return vm.type == EditorHost::ChapterDoc || (vm.type == EditorHost::SceneDoc && vm.sceneIndex == 0);
    });
    // Ligar, desligar, trocar o estilo ou o tema: refaz só os blocos que abrem capítulo.
    auto refreshAllDropCaps = [this]() {
        if (!spellHighlighter || !editor) return;
        QTextBlock prev;
        for (QTextBlock b = editor->document()->begin(); b.isValid(); b = b.next()) {
            const bool opensText = !b.text().trimmed().isEmpty()
                                   && (!prev.isValid() || prev.text().trimmed().isEmpty() || BookSeams::isSeam(prev));
            if (opensText) spellHighlighter->rehighlightBlock(b);
            prev = b;
        }
    };
    connect(DropCap::notifier(), &DropCap::Notifier::changed, this, refreshAllDropCaps);
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, refreshAllDropCaps);
    connect(editorHost, &EditorHost::contentLoaded, this, [this, refreshAllDropCaps]() {
        QTimer::singleShot(0, this, refreshAllDropCaps);
    });
    // Escreveu perto do começo do capítulo (apagou o primeiro parágrafo, abriu um
    // antes dele): o que abre o capítulo pode ter mudado. Fora do começo, nada.
    // Formato mudando (o próprio realce repintando) chega com removido == adicionado:
    // ignorar, senão a capitular se repinta sem parar.
    connect(editor->document(), &QTextDocument::contentsChange, this, [this](int pos, int removed, int added) {
        if (removed == added || !DropCap::enabled() || !spellHighlighter) return;
        QTimer::singleShot(0, this, [this, pos]() {
            if (!spellHighlighter || !editor) return;
            QTextDocument* doc = editor->document();
            QTextBlock b = doc->findBlock(qMin(pos, doc->characterCount() - 1));
            int filled = 0;
            QTextBlock top = b;
            for (QTextBlock p = b; p.isValid(); p = p.previous()) {
                if (BookSeams::isSeam(p)) break;
                top = p;
                if (!p.text().trimmed().isEmpty() && ++filled > 2) return;
            }
            int seen = 0;
            for (QTextBlock n = top; n.isValid() && seen < 3; n = n.next()) {
                if (n != top && BookSeams::isSeam(n)) break;
                spellHighlighter->rehighlightBlock(n);
                if (!n.text().trimmed().isEmpty()) ++seen;
            }
        });
    });
    connect(editorHost, &EditorHost::scopeChanged, this, [this](const QString& previousChapterId) {
        if (!spellHighlighter || !editorHost || !editor) return;
        for (const EditorHost::BookPart& part : editorHost->bookParts()) {
            if (part.chapterId != previousChapterId && part.chapterId != editorHost->focusChapterId()) continue;
            for (QTextBlock b = editor->document()->findBlock(part.firstPos);
                 b.isValid() && b.position() <= part.endPos; b = b.next())
                spellHighlighter->rehighlightBlock(b);
        }
    });
    // Durante o load de um doc novo, o highlight roda numa thread única e pode
    // engasgar — para docs grandes, difere o rehighlight pra depois da UI renderizar.
    connect(editorHost, &EditorHost::contentLoaded, this, [this]() {
        if (!spellHighlighter || !editor) return;
        if (editorHost && editorHost->isBook()) {
            // rehighlight() refaria o layout do livro inteiro: só o capítulo do cursor
            QTimer::singleShot(0, this, [this]() {
                if (!spellHighlighter || !editorHost || !editorHost->isBook()) return;
                const int from = editorHost->scopeStart(), to = editorHost->scopeEnd();
                for (QTextBlock b = editor->document()->findBlock(from); b.isValid() && b.position() <= to; b = b.next())
                    spellHighlighter->rehighlightBlock(b);
            });
            return;
        }
        const int charCount = editor->document()->characterCount();
        if (charCount > kLargeDocCharThreshold) {
            QTimer::singleShot(400, this, [this]() {
                if (spellHighlighter) spellHighlighter->rehighlight();
            });
        } else {
            spellHighlighter->rehighlight();
        }
    });

    // Mini-toolbar de seleção (infra para CreateDocFrom, Marcadores, Glossário).
    // Versão inicial leva apenas as ações de formatação inline; outros features
    // pendurarão suas ações com addAction(...).
    selectionPopup = new SelectionPopup(editor, this);
    // Sobe da seleção com um fade curto; some na hora (aparece e some a cada
    // seleção — um fade de saída ia parecer lerdeza).
    PanelMotion::installPopover(selectionPopup, Qt::BottomEdge);
    selectionPopup->beginGroup(tr("Formato"));
    selBoldBtn = selectionPopup->addAction(QStringLiteral("bold.svg"), tr("Negrito (Ctrl+B)"),
        [this]() {
            const bool now = editor && editor->currentCharFormat().fontWeight() > QFont::Normal;
            setBold(!now);
            syncInlineFormatButtons();
        });
    selBoldBtn->setCheckable(true);
    selItalicBtn = selectionPopup->addAction(QStringLiteral("italic.svg"), tr("Itálico (Ctrl+I)"),
        [this]() {
            const bool now = editor && editor->currentCharFormat().fontItalic();
            setItalic(!now);
            syncInlineFormatButtons();
        });
    selItalicBtn->setCheckable(true);
    selUnderlineBtn = selectionPopup->addAction(QStringLiteral("underline.svg"), tr("Sublinhado (Ctrl+U)"),
        [this]() {
            const bool now = editor && editor->currentCharFormat().fontUnderline();
            setUnderline(!now);
            syncInlineFormatButtons();
        });
    selUnderlineBtn->setCheckable(true);
    selStrikeBtn = selectionPopup->addAction(QStringLiteral("strikethrough.svg"), tr("Tachado (Ctrl+Shift+S)"),
        [this]() {
            const bool now = editor && editor->currentCharFormat().fontStrikeOut();
            setStrikethrough(!now);
            syncInlineFormatButtons();
        });
    selStrikeBtn->setCheckable(true);

    selectionPopup->beginGroup(tr("Anotar"));
    selectionPopup->addAction(QStringLiteral("marker.svg"), tr("Marcador (Ctrl+M)"),
        [this]() { openMarkerPickerForSelection(/*withComment=*/false); });
    selectionPopup->addAction(QStringLiteral("marker-comment.svg"), tr("Marcador com comentário (Ctrl+Shift+M)"),
        [this]() { openMarkerPickerForSelection(/*withComment=*/true); });
    selectionPopup->addAction(QStringLiteral("gancho.svg"), tr("Marcar como gancho (Ctrl+G)"),
        [this]() { markSelectionAsGancho(); });
    selectionPopup->addAction(QStringLiteral("gancho-cumprir.svg"), tr("Cumprimento de gancho (Ctrl+Shift+G)"),
        [this]() { fulfillGanchoFromSelection(); });
    selectionPopup->addAction(QStringLiteral("glossary.svg"), tr("Adicionar ao Glossário"),
        [this]() {
            if (!editor || !glossaryAddPopup) return;
            QTextCursor cur = editor->textCursor();
            if (!cur.hasSelection()) return;
            QString seed = cur.selectedText();
            seed = seed.trimmed();
            seed.remove(QChar(0x2029));
            // Posiciona o popup logo abaixo do fim da seleção.
            QTextCursor end(editor->document()); end.setPosition(cur.selectionEnd());
            const QRect r = editor->cursorRect(end);
            const QPoint gp = editor->viewport()->mapToGlobal(r.bottomLeft())
                              + QPoint(0, 6);
            glossaryAddPopup->presentAt(gp, seed);
        });
    selectionPopup->beginGroup(tr("Criar"));
    selectionPopup->addAction(QStringLiteral("doc-plus.svg"), tr("Criar documento disso..."),
        [this]() { createDocFromSelection(); });
    selectionPopup->addAction(QStringLiteral("leftbar/timeline.svg"), tr("Criar evento da linha do tempo..."),
        [this]() { createTimelineEventFromSelection(); });
    selectionPopup->addAction(QStringLiteral("elements/heart.svg"), tr("Adicionar à memória (Ctrl+Shift+L)"),
        [this]() { addSelectionToMemory(); });
    selectionPopup->addAction(QStringLiteral("construtor.svg"), tr("Salvar como menção ao sistema..."),
        [this]() { addSelectionToConstrutorMention(); });
    selectionPopup->addAction(QStringLiteral("elements/map.svg"), tr("Salvar como menção ao Território..."),
        [this]() { addSelectionToTerritorioMention(); });
    QToolButton* selGenImageBtn = selectionPopup->addAction(QStringLiteral("add-image.svg"), tr("Gerar imagem disso..."),
        [this]() { generateImageFromSelection(); });
    selectionPopup->beginGroup(tr("Ouvir e revisar"));
    selectionPopup->addAction(QStringLiteral("read-aloud.svg"), tr("Ler em voz alta"),
        [this]() { readAloudSelectionOrFromCursor(); });
    QToolButton* selReviewAiBtn = selectionPopup->addAction(QStringLiteral("elements/star.svg"), tr("Revisar com a %1").arg(miraAssistantName()),
        [this]() { openAISelectionChat(); });
    // Os dois da IA só aparecem com chave de API (ver AiGate.h).
    {
        const QPointer<QToolButton> genImg(selGenImageBtn), review(selReviewAiBtn);
        auto applyAi = [genImg, review](bool on) {
            if (genImg) genImg->setVisible(on);
            if (review) review->setVisible(on);
        };
        applyAi(AiGate::enabled());
        connect(AiGate::instance(), &AiGate::enabledChanged, selectionPopup, applyAi);
    }
    // Trechos (23/12/2026, Lab "Trechos"): no fim da ilha, depois da revisão.
    selectionPopup->addAction(QStringLiteral("trecho-incerto.svg"), tr("Não sei se fica"),
        [this]() { markSelectionAsTrecho(false); });
    selectionPopup->addAction(QStringLiteral("trecho-reescrever.svg"), tr("Reescrever (guarda a versão de agora)"),
        [this]() { markSelectionAsTrecho(true); });
    selectionPopup->addAction(QStringLiteral("trecho-revisar.svg"), tr("Revisar depois"),
        [this]() { markSelectionForReview(); });

    selectionPopup->beginGroup(tr("Alinhar"));
    selectionPopup->addAction(QStringLiteral("align-left.svg"), tr("Alinhar à esquerda"),
        [this]() {
            if (!editor) return;
            QTextBlockFormat fmt; fmt.setAlignment(Qt::AlignLeft);
            editor->textCursor().mergeBlockFormat(fmt);
            syncInlineFormatButtons();
        });
    selectionPopup->addAction(QStringLiteral("align-center.svg"), tr("Centralizar"),
        [this]() {
            if (!editor) return;
            QTextBlockFormat fmt; fmt.setAlignment(Qt::AlignHCenter);
            editor->textCursor().mergeBlockFormat(fmt);
            syncInlineFormatButtons();
        });
    selectionPopup->addAction(QStringLiteral("align-right.svg"), tr("Alinhar à direita"),
        [this]() {
            if (!editor) return;
            QTextBlockFormat fmt; fmt.setAlignment(Qt::AlignRight);
            editor->textCursor().mergeBlockFormat(fmt);
            syncInlineFormatButtons();
        });
    selectionPopup->addAction(QStringLiteral("align-justify.svg"), tr("Justificar"),
        [this]() {
            if (!editor) return;
            QTextBlockFormat fmt; fmt.setAlignment(Qt::AlignJustify);
            editor->textCursor().mergeBlockFormat(fmt);
            syncInlineFormatButtons();
        });

    variationBar = new VariationBar(projectModel, editorHost, this);
    connect(editorHost, &EditorHost::viewModeChanged, variationBar, &VariationBar::refresh);

    // Atualiza o título do doc na TopToolbar conforme troca viewMode ou metadata muda.
    auto refreshDocTitle = [this]() {
        if (!toolbar || !editorHost || !projectModel) return;
        // livro inteiro: a faixa mostra o capítulo no topo da folha
        const auto vm = headerViewMode();
        QString title;
        QString subtitle;
        QString avatar;
        bool avatarEditable = false;
        QString groupId;
        bool drawerDoc = false;
        bool sheetDoc = false;
        switch (vm.type) {
        case EditorHost::ChapterDoc: {
            // Capítulo inteiro concatenado num editor só (cenas separadas por
            // <hr>) — o subtítulo acompanha o scroll: mostra a cena que está
            // no topo da viewport, atualizando conforme o usuário rola.
            if (const Chapter* ch = projectModel->findChapter(vm.chapterId)) {
                title = ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title;
                if (!ch->scenes.isEmpty() && editor) {
                    int local = 0;
                    if (editorHost->isBook()) {
                        // a cena no topo da folha, contada dentro do capítulo dela
                        const QTextBlock top = editor->cursorForPosition(QPoint(2, 2)).block();
                        if (!BookSeams::isSeam(top))
                            for (QTextBlock b = top.previous(); b.isValid() && !BookSeams::isSeam(b); b = b.previous())
                                if (b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) ++local;
                    } else {
                        const QTextCursor top = editor->cursorForPosition(QPoint(2, 2));
                        local = SceneUtils::sceneIndexForBlock(editor->document(), top.blockNumber());
                    }
                    const int si = qBound(0, local, int(ch->scenes.size()) - 1);
                    const Scene& sc = ch->scenes.at(si);
                    subtitle = sc.title.isEmpty() ? tr("Cena %1").arg(si + 1) : sc.title;
                }
                // livro inteiro: com a abertura do capítulo à vista, o título dela já
                // está na tela; a faixa se cala pra não repetir "Capítulo X" duas vezes
                // e volta assim que a abertura passa por baixo dela
                if (editorHost->isBook() && editor) {
                    QTextBlock seam = editor->cursorForPosition(QPoint(2, 2)).block();
                    while (seam.isValid() && !BookSeams::isSeam(seam)) seam = seam.previous();
                    if (seam.isValid()) {
                        const int dy = editor->verticalScrollBar()->value();
                        const QRectF r = editor->document()->documentLayout()->blockBoundingRect(seam).translated(0, -dy);
                        if (r.bottom() > 6 && r.top() < editor->viewport()->height()) {
                            title.clear();
                            subtitle.clear();
                        }
                    }
                }
            }
            break;
        }
        case EditorHost::SceneDoc: {
            // Capítulo em cima (maior), "Cena x" embaixo (menor) — contexto de
            // onde a cena está sem precisar abrir o Manuscrito.
            if (const Chapter* ch = projectModel->findChapter(vm.chapterId)) {
                title = ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title;
            }
            if (const Scene* sc = projectModel->findScene(vm.chapterId, vm.sceneIndex)) {
                subtitle = sc->title.isEmpty()
                    ? tr("Cena %1").arg(vm.sceneIndex + 1)
                    : sc->title;
            }
            break;
        }
        case EditorHost::DrawerDoc: {
            if (const DrawerItem* it = projectModel->findDrawerItem(vm.itemId)) {
                title = it->title.isEmpty() ? tr("(item sem título)") : it->title;
                drawerDoc = true;
                sheetDoc = it->isSheet;
                groupId = it->markerId;

                // Personagem/cenário ganham identidade em vez de só o nome do
                // doc: o papel vira o subtítulo (em caixa alta, como na gaveta)
                // e a foto do elemento vira o avatar. Item de gaveta comum não
                // tem elemento nem papel, então cai no caminho de sempre.
                QString role = it->role;
                const Element* el = (elementsStore && !it->elementId.isEmpty())
                    ? elementsStore->findElement(it->elementId) : nullptr;
                if (role.isEmpty() && el) role = el->role;
                if (!role.isEmpty()) subtitle = RoleTiers::roleDisplayName(role).toUpper();
                if (el) avatar = el->image;
                avatarEditable = el != nullptr;
            }
            break;
        }
        case EditorHost::ManuscriptDoc:
        case EditorHost::Disabled:
        default:
            title.clear();
            break;
        }
        // O título do documento (e o botão de variação da cena) moram na faixa
        // fixa acima da folha, nos dois modos de barra — ver DocHeaderBar.
        if (docHeader) {
            // Na ficha, nome, papel e foto já estão grandes na própria folha:
            // a faixa fica só com as etiquetas e o "⋯" da ficha.
            docHeader->setDocumentTitle(sheetDoc ? QString() : title, sheetDoc ? QString() : subtitle);
            // O nó em miniatura (BookSeams::paintHead): o mesmo documento em
            // partes. Capítulo sem título próprio fica com duas linhas, como os
            // outros documentos: o rótulo e a cena no lugar do título.
            BookSeams::Head head;
            if (!sheetDoc && !title.isEmpty()) {
                if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc) {
                    const BookSeams::Info in = bookSeamInfo(vm.chapterId);
                    head.manuscript = true;
                    head.label = in.label.isEmpty() ? title : in.label;
                    head.kind = in.kind;
                    head.number = in.number;
                    head.numberInt = in.numberInt;
                    if (!in.title.isEmpty()) { head.title = in.title; head.scene = subtitle; }
                    else if (!subtitle.isEmpty()) { head.title = subtitle; head.sceneAsTitle = true; }
                } else if (vm.type == EditorHost::DrawerDoc) {
                    head.title = title;
                    head.label = subtitle;   // o papel do personagem, quando tem
                    if (head.label.isEmpty())
                        for (const Drawer& d : projectModel->drawers())
                            for (const DrawerItem& it : d.items)
                                if (it.id == vm.itemId) { head.label = d.title; break; }
                }
            }
            docHeader->setDocumentNode(head);
            docHeader->setDocumentAvatar(sheetDoc ? QString() : avatar);
            docHeader->setAvatarEditable(avatarEditable && !sheetDoc);
            docHeader->setSheetMenuVisible(sheetDoc);
            docHeader->setSceneVarButtonVisible(vm.type == EditorHost::SceneDoc);
            if (m_docGroup) {
                m_docGroup->setGroupId(groupId);
                docHeader->setGroupTagVisible(drawerDoc && m_docGroup->available());
            }
            if (m_docTags) {
                const DrawerItem* it = drawerDoc ? projectModel->findDrawerItem(vm.itemId) : nullptr;
                m_docTags->setTags(it ? it->tags : QStringList());
                docHeader->setTagsTagVisible(drawerDoc);
            }
            // Narrador do capítulo (cena mostra o do capítulo dela): aparece
            // quando o capítulo já tem narrador; sem ele, o "Quem narra?" só
            // com o POV à vista ligado na gaveta.
            if (m_docPov) {
                const bool msDoc = vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc;
                bool anyChar = false;
                if (msDoc && elementsStore)
                    for (const auto& e : elementsStore->elements())
                        if (e.type == QStringLiteral("character")) { anyChar = true; break; }
                const Chapter* ch = msDoc ? projectModel->findChapter(vm.chapterId) : nullptr;
                const Element* el = ch && !ch->pov.isEmpty() && elementsStore ? elementsStore->findElement(ch->pov) : nullptr;
                const bool on = msDoc && anyChar && manuscriptPanel && (el || manuscriptPanel->povToolOn());
                if (on) {
                    PovPicker::Option cur;
                    if (el) {
                        cur.id = el->id; cur.name = el->name; cur.image = el->image;
                        cur.color = manuscriptPanel->povColorFor(vm.manuscriptId, el->id);
                    }
                    m_docPov->setCurrent(cur);
                }
                docHeader->setPovTagVisible(on);
            }
        }
    };
    connect(editorHost, &EditorHost::viewModeChanged, this, refreshDocTitle);
    connect(editorHost, &EditorHost::scopeChanged, this, refreshDocTitle);
    {
        // livro inteiro: a cena do subtítulo segue o cursor (uma vez por volta do laço)
        auto* pending = new bool(false);
        connect(editor, &QTextEdit::cursorPositionChanged, this, [this, pending, refreshDocTitle]() {
            if (*pending || !editorHost || !editorHost->isBook()) return;
            *pending = true;
            QTimer::singleShot(0, this, [pending, refreshDocTitle]() { *pending = false; refreshDocTitle(); });
        });
    }
    connect(projectModel, &ProjectModel::chaptersChanged, this, refreshDocTitle);
    connect(projectModel, &ProjectModel::drawersChanged, this, refreshDocTitle);
    connect(projectModel, &ProjectModel::groupsChanged, this, refreshDocTitle);
    connect(projectModel, &ProjectModel::loaded, this, refreshDocTitle);
    connect(manuscriptPanel, &ManuscriptPanel::toolsChanged, this, refreshDocTitle);
    // ChapterDoc: recalcula a cena do subtítulo conforme o usuário rola.
    connect(editor->verticalScrollBar(), &QAbstractSlider::valueChanged, this, refreshDocTitle);

    // Toda vez que um doc é carregado no editor, reaplica o style do projeto
    // (font, line-height, indent) — caso contrário, o HTML serializado do doc
    // sobrescreve os settings com formatação antiga.
    connect(editorHost, &EditorHost::contentLoaded, this, &MainWindow::applyEditorStyle);

    // setHtml limpa d->resources, apagando os pixmaps pré-escalados de sessões
    // anteriores. Repovoamos o cache para cada imagem do doc logo após o load,
    // garantindo qualidade suave sem precisar redimensionar manualmente.
    connect(editorHost, &EditorHost::contentLoaded, this, [this]() {
        if (!editor) return;
        std::function<void(QTextFrame*)> scan = [&](QTextFrame* frame) {
            for (auto it = frame->begin(); !it.atEnd(); ++it) {
                if (auto* child = it.currentFrame()) {
                    scan(child);
                } else {
                    const QTextBlock block = it.currentBlock();
                    for (auto bit = block.begin(); !bit.atEnd(); ++bit) {
                        const QTextFragment frag = bit.fragment();
                        if (!frag.charFormat().isImageFormat()) continue;
                        const QTextImageFormat fmt = frag.charFormat().toImageFormat();
                        const int w = static_cast<int>(fmt.width());
                        if (w > 0 && !fmt.name().isEmpty())
                            refreshImageResource(editor, QUrl(fmt.name()), w);
                    }
                }
            }
        };
        scan(editor->document()->rootFrame());
        // Respiro novo entre imagem e texto também nas imagens antigas, sem
        // marcar o capítulo como alterado.
        const bool wasModified = editor->document()->isModified();
        if (EditorImages::normalizeSpacing(editor->document()))
            editor->document()->setModified(wasModified);
        if (!editor->document()->rootFrame()->childFrames().isEmpty())
            EditorImages::reflow(editor->document());
    });

    // Sincroniza settings do projeto ao carregar (line-height + indent + paragraph spacing).
    connect(projectModel, &ProjectModel::loaded, this, [this]() {
        if (!projectModel) return;
        firstLineIndentEnabled = projectModel->firstLineIndentEnabled();
        paragraphSpacingBefore = projectModel->paragraphSpacingBefore();
        paragraphSpacingAfter = projectModel->paragraphSpacingAfter();
        currentLineHeight = projectModel->lineHeightPercent();
        currentFontSize = projectModel->fontSize();
        const QString savedFamily = projectModel->fontFamily();
        if (!availableFontFamilies.isEmpty() && availableFontFamilies.contains(savedFamily, Qt::CaseInsensitive)) {
            currentFontFamily = savedFamily;
        }
        if (toolbar) {
            toolbar->setFirstLineIndentEnabled(firstLineIndentEnabled);
            toolbar->setParagraphSpacingBefore(paragraphSpacingBefore);
            toolbar->setParagraphSpacingAfter(paragraphSpacingAfter);
            toolbar->setLineHeightPercent(currentLineHeight);
            if (!availableFontFamilies.isEmpty())
                toolbar->setFontFamilies(availableFontFamilies, currentFontFamily);
            toolbar->setFontSize(currentFontSize);
        }
        if (refMenuPanel) refMenuPanel->setEditorFontFamily(currentFontFamily);
        applyEditorStyle();
        applySpellLanguageFromModel();
    });

    sceneDetectTimer = new QTimer(this);
    sceneDetectTimer->setSingleShot(true);
    sceneDetectTimer->setInterval(1500);
    connect(sceneDetectTimer, &QTimer::timeout, this, &MainWindow::detectScenesForPending);
    connect(editorHost, &EditorHost::contentFlushed, this, [this](const QString& key) {
        if (!key.startsWith(QStringLiteral("ch:"))) return;
        // livro inteiro: uma gravação pode trazer vários capítulos; o que estava
        // na fila é lido antes de dar lugar ao próximo
        if (sceneDetectTimer->isActive() && !sceneDetectKey.isEmpty() && sceneDetectKey != key) detectScenesForPending();
        sceneDetectKey = key;
        sceneDetectTimer->start();
    });

    // hrInserted: atalho ---- disparado — sincroniza cenas imediatamente (sem o delay
    // de 1,5s do sceneDetectTimer) e exibe toast visual para que o usuário saiba que
    // a nova cena foi criada.
    connect(editorHost, &EditorHost::hrInserted, this, [this](const QString& chId, int newSceneIndex) {
        sceneDetectTimer->stop();
        const Chapter* chBefore = projectModel->findChapter(chId);
        const int sizeBefore = chBefore ? chBefore->scenes.size() : 0;
        detectScenesForPendingAt(newSceneIndex);

        // Toast "Nova cena" flutuante sobre o editor
        if (editorContainer) {
        auto* toast = new QLabel(tr("Nova cena criada"), editorContainer);
        toast->setObjectName(QStringLiteral("sceneToast"));
        toast->setAlignment(Qt::AlignCenter);
        toast->setStyleSheet(Theme::qss(QStringLiteral(
            "QLabel#sceneToast {"
            "  background: %1;"
            "  color: %2;"
            "  border: 1px solid %3;"
            "  border-radius: @radius-control;"
            "  padding: 6px 16px;"
            "  font-family: 'Lora','Crimson Text',serif;"
            "  font-size: 12px;"
            "}").arg(Theme::panelBackground(), Theme::textBright(), Theme::panelBorder())));
        toast->adjustSize();
        const QPoint center = editorContainer->rect().center();
        toast->move(center.x() - toast->width() / 2,
                    editorContainer->height() - toast->height() - 32);
        toast->show();
        toast->raise();

        // Apaga após 1,5 s
        QTimer::singleShot(1500, toast, [toast]() {
            if (toast) toast->deleteLater();
        });
        }

        // Popup opcional de marcador/resumo da cena recém-criada (opt-out
        // persistido em ProjectModel, religável em Configurações).
        if (projectModel->showScenePopupOnHr()) {
            const Chapter* chAfter = projectModel->findChapter(chId);
            const int sizeAfter = chAfter ? chAfter->scenes.size() : 0;
            if (chAfter && sizeAfter > sizeBefore && sizeAfter > 0) {
                // a cena que começa na quebra nova (no meio do capítulo não é a última)
                const int newIndex = (newSceneIndex > 0 && newSceneIndex < sizeAfter) ? newSceneIndex : sizeAfter - 1;
                QString title = tr("Cena %1").arg(newIndex + 1);
                QString marker, summary;
                bool optOut = false;
                bool povOther = false;
                const bool showPov = elementsStore && elementsStore->hasNarrator();
                PageBackground background;
                if (promptSceneDialog(this, false, &title, &marker, &summary, &optOut,
                                      showPov ? &povOther : nullptr, projectModel, chId, newIndex, &background)) {
                    projectModel->updateSceneBackground(chId, newIndex, background);
                    projectModel->updateSceneTitle(chId, newIndex, title);
                    projectModel->updateSceneTimeMarker(chId, newIndex, marker);
                    projectModel->updateSceneSummary(chId, newIndex, summary);
                    if (showPov) projectModel->updateScenePovOther(chId, newIndex, povOther);
                    if (optOut) projectModel->setShowScenePopupOnHr(false);
                }
            }
        }
    });

    // ── Quebra de cena desenhada pelo Qenna (ver SceneBreaks) ──
    // A paleta que esconde o traço do Qt pode ser desfeita por troca de tema,
    // folha de estilo reaplicada ou a paleta do sistema (no Windows em modo
    // escuro o traço volta branco). Confere antes de cada pintura.
    editor->setBeforePaint([this]() {
        if (!SceneBreaks::qtRulerHidden(editor)) SceneBreaks::hideQtRuler(editor);
    });
    // Fundo da folha: por baixo do texto. Parado ao rolar = repinta a tela toda
    // a cada passo (o Qt só desloca o que já estava pintado).
    editor->setUnderlayPainter([this](QPainter& p, const QRect& clip) {
        const QList<PageBg::Region> regions = pageBackgroundRegions();
        if (regions.isEmpty()) return;
        PageBg::paint(p, editor->size(), editor->viewport()->y() - editor->verticalScrollBar()->value(), regions, clip);
    });
    // Modo de página: as folhas andam com a rolagem, e a sombra delas (pintada
    // pela mesa nos Animados e no Mac) anda junto.
    connect(editor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() { syncDeskPages(); });
    connect(editor->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this]() { syncDeskPages(); });
    connect(editor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        const QList<PageBg::Region> regions = pageBackgroundRegions();
        if (regions.isEmpty()) return;
        if (docHeader) docHeader->update();
        // as margens não rolam junto com o texto: repinta elas a cada passo
        editor->update(QRegion(editor->rect()) - QRegion(editor->viewport()->geometry()));
        if (PageBg::anyFixed(regions)) editor->viewport()->update();
    });
    auto repaintPage = [this]() { editor->update(); editor->viewport()->update(); if (docHeader) docHeader->update(); };
    connect(projectModel, &ProjectModel::chaptersChanged, this, repaintPage);
    connect(projectModel, &ProjectModel::manuscriptsChanged, this, repaintPage);
    // Trocar de documento troca o fundo da folha (cor por capítulo): a faixa do
    // título também tem que repintar inteira, não só onde um rótulo mudou —
    // ficava com a cor do capítulo anterior (relato da Lady Oscar, 14/11/2026).
    connect(editorHost, &EditorHost::viewModeChanged, this, repaintPage);
    connect(editorHost, &EditorHost::contentLoaded, this, repaintPage);
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, repaintPage);
    editor->setOverlayPainter([this](QPainter& p, const QRect& clip) {
        QList<QPair<QRect, QString>> hits;
        // Roteiro: o cabeçalho de cena já é a quebra — nada de traço por cima.
        if (!editor->isScreenplayMode())
            hits = SceneBreaks::paint(editor, p, clip, [this](int k) { return sceneBreakInfo(k); });
        // Livro inteiro: a abertura de cada capítulo
        m_seamHits.clear();
        if (editorHost && editorHost->isBook()) {
            const auto seams = BookSeams::paint(editor, p, clip,
                [this](const QString& chId) { return bookSeamInfo(chId); });
            for (const auto& s : seams) m_seamHits << s.first;
            hits += seams;
        }
        hits += paintHiddenTrechos(p, clip);   // o [...] dos trechos escondidos
        return hits;
    });
    // Roteiro: cada INT./EXT. vira cena do Qenna assim que a pessoa sai da linha.
    connect(editor, &SpellEditor::pasted, this, &MainWindow::formatPastedRange);
    connect(editor, &SpellEditor::screenplayLineFinished, this, [this]() {
        if (!editor || !editor->isScreenplayMode() || !editorHost) return;
        const int added = ScreenplayFormat::ensureSceneBreaks(editor->document(), true);
        ScreenplayFormat::compactSceneBreaks(editor->document(), true);
        if (added <= 0) return;
        // Mesmo caminho do "----", sem o aviso de "Nova cena" (no roteiro ele
        // apareceria a cada cabeçalho).
        editorHost->syncEditorToCache();
        sceneDetectTimer->stop();
        sceneDetectKey = editorHost->scopeKey();   // livro inteiro: o capítulo do cursor
        detectScenesForPending();
    });
    {
        // quebra nova (o "----") ganha o espaço dela no mesmo passo do desfazer
        auto* pending = new bool(false);
        connect(editor, &QTextEdit::textChanged, this, [this, pending]() {
            if (*pending) return;
            *pending = true;
            QTimer::singleShot(0, this, [this, pending]() {
                *pending = false;
                if (!editor) return;
                if (editor->isScreenplayMode()) ScreenplayFormat::compactSceneBreaks(editor->document(), true);
                else SceneBreaks::applySpacing(editor->document(), true);
                if (editorHost && editorHost->isBook()) BookSeams::applySpacing(editor->document(), true);
            });
        });
        // estilo da abertura trocado: o respiro de cima muda junto com o desenho
        connect(BookSeams::notifier(), &BookSeams::Notifier::changed, this, [this]() {
            if (!editor) return;
            if (editorHost && editorHost->isBook()) BookSeams::applySpacing(editor->document(), false);
            editor->viewport()->update();
        });
        // botão direito na abertura: o menu do estilo, no lugar do menu do texto
        editor->setContextMenuOverride([this](const QPoint& pos, const QPoint& globalPos) {
            if (!editorHost || !editorHost->isBook()) return false;
            for (const QRect& r : std::as_const(m_seamHits))
                if (r.contains(pos)) { showChapterOpeningMenu(globalPos); return true; }
            return false;
        });
        connect(SceneBreaks::notifier(), &SceneBreaks::Notifier::styleChanged, this, [this]() {
            if (!editor) return;
            if (editor->isScreenplayMode()) ScreenplayFormat::compactSceneBreaks(editor->document(), false);
            else SceneBreaks::applySpacing(editor->document(), false);
            if (editorHost && editorHost->isBook()) BookSeams::applySpacing(editor->document(), false);
            editor->viewport()->update();
        });
    }

    projectSaver = new ProjectSaver(projectModel, docCache, editorHost, this);
    elementsStore = new ElementsStore(this);
    // Trocar a foto ou o papel do personagem reflete na faixa do documento sem
    // precisar fechar e reabrir. Ligado aqui, e não junto dos outros refreshes
    // lá em cima, porque o store só nasce neste ponto do setupEditor().
    connect(elementsStore, &ElementsStore::changed, this, refreshDocTitle);
    projectSaver->setElementsStore(elementsStore);

    // Detecção de presença idioma-agnóstica (scan incremental no event loop).
    // Desde 31/10 sem popup de confirmação: quem aparece é marcado sozinho e o
    // DocHeader avisa (showPresence); clicar na foto desfaz.

    // Timer de debounce: 3s após parar de digitar inicia o scan
    detectionTimer = new QTimer(this);
    detectionTimer->setSingleShot(true);
    detectionTimer->setInterval(3000);

    // Timer de lote: processa 2 personagens por ciclo do event loop, sem travar a UI
    detectionBatchTimer = new QTimer(this);
    detectionBatchTimer->setSingleShot(false);
    detectionBatchTimer->setInterval(0);

    connect(detectionTimer, &QTimer::timeout, this, [this]() {
        if (!detectionEnabled || !elementsStore || !editorHost || !editor) return;
        const QString key = editorHost->scopeKey();   // no livro inteiro: o capítulo do cursor
        // Só capítulo e cena: na gaveta (a ficha da Klara, uma nota de lore)
        // o nome aparece por ser o assunto, não porque ela está na cena.
        if (!key.startsWith(QStringLiteral("ch:"))) return;

        CrashLogger::log(QStringLiteral("detectPresence key=%1").arg(key));
        // Cancela scan anterior e prepara novo estado
        detectionBatchTimer->stop();
        m_scanState = std::make_unique<DetectionScanState>();
        auto& s = *m_scanState;
        s.plainText = editorHost->scopePlainText();
        s.lowerText = s.plainText.toLower();
        s.docKey    = key;
        s.elements  = elementsStore->elements();
        { const QStringList _p = elementsStore->docElementIds(key);
          s.alreadyPresent = QSet<QString>(_p.cbegin(), _p.cend()); }
        s.neverIds   = detectionNeverIds;
        s.rejectedKeys = detectionRejectedKeys;
        s.sharedParts = CharacterDetector::sharedNameParts(s.elements);
        s.wordCount  = s.lowerText.split(QRegularExpression(QStringLiteral("\\s+")),
                                          Qt::SkipEmptyParts).size();
        s.idx = 0;
        detectionBatchTimer->start();
    });

    connect(detectionBatchTimer, &QTimer::timeout, this, [this]() {
        if (!m_scanState) { detectionBatchTimer->stop(); return; }
        auto& s = *m_scanState;

        // Processa até 2 personagens por ciclo
        int processed = 0;
        while (s.idx < s.elements.size() && processed < 2) {
            const Element& elem = s.elements.at(s.idx++);
            ++processed;

            if (elem.type != QStringLiteral("character")) continue;
            if (s.alreadyPresent.contains(elem.id)) continue;
            if (s.rejectedKeys.contains(s.docKey + QLatin1Char(':') + elem.id)) continue;
            // "Nunca" tem prioridade absoluta, nem o narrador volta.
            if (s.neverIds.contains(elem.id)) continue;

            bool detected = false;
            if (elem.narrator) {
                detected = (s.wordCount >= CharacterDetector::kNarratorMinWords);
            } else {
                // Regex compilada é cara — reaproveita entre disparos do timer
                // em vez de recompilar do zero a cada pausa de digitação (ver
                // m_presenceRegexCache).
                auto cacheIt = m_presenceRegexCache.find(elem.id);
                if (cacheIt == m_presenceRegexCache.end()) {
                    QVector<QRegularExpression> regexes;
                    const QStringList tokens = CharacterDetector::buildTokens(elem, s.sharedParts);
                    regexes.reserve(tokens.size());
                    for (const QString& token : tokens) regexes.append(CharacterDetector::tokenRegex(token));
                    cacheIt = m_presenceRegexCache.insert(elem.id, regexes);
                }
                // no texto original: só conta o nome escrito como nome (maiúscula)
                for (const QRegularExpression& re : cacheIt.value()) {
                    if (CharacterDetector::countNamed(re, s.plainText, CharacterDetector::kThreshold) >= CharacterDetector::kThreshold) {
                        detected = true;
                        break;
                    }
                }
            }

            if (!detected) continue;

            CharacterDetection det{ elem.id, s.docKey };
            // o narrador está em todo capítulo: marca calado
            if (elem.narrator) s.result.autoMark.append(det);
            else s.result.announce.append(det);
        }

        // Scan completo
        if (s.idx >= s.elements.size()) {
            detectionBatchTimer->stop();
            const ScanResult res = std::move(s.result);
            const QString scanDocKey = s.docKey; // capturado antes do reset (s vira dangling)
            m_scanState.reset();

            if ((!res.autoMark.isEmpty() || !res.announce.isEmpty()) && elementsStore) {
                QStringList ids;
                for (const auto& d : res.autoMark) ids.append(d.elementId);
                for (const auto& d : res.announce) ids.append(d.elementId);
                elementsStore->addManyDocElements(scanDocKey, ids);
            }
            // O aviso no DocHeader: só se o capítulo do scan ainda é o aberto.
            if (!res.announce.isEmpty() && docHeader && editorHost && editorHost->scopeKey() == scanDocKey) {
                const QStringList parts = scanDocKey.split(QLatin1Char(':'));
                const QString msId = parts.size() >= 2 ? parts.at(1) : QString();
                const QHash<QString, int> rank = dialogueStore
                    ? DialogueVoices::rankForManuscript(dialogueStore->dialogues(), msId) : QHash<QString, int>();
                QVector<DocHeaderBar::PresenceFace> faces;
                for (const auto& d : res.announce) {
                    const Element* e = elementsStore->findElement(d.elementId);
                    if (!e) continue;
                    // a cor da voz (a mesma do Granna); quem nunca falou ganha uma da paleta pelo id
                    const int idx = rank.value(e->id, int(qHash(e->id) % 8));
                    faces.append({ e->id, e->image, e->name, DialogueVoices::color(idx) });
                }
                docHeader->showPresence(faces);
            }

            // Deriva presença por CENA a partir de quem está confirmado no
            // capítulo inteiro (chave "ch:<ms>:<chapterId>").
            const QStringList parts = scanDocKey.split(QLatin1Char(':'));
            if (parts.size() >= 3) syncScenePresenceForChapter(parts.at(2));
        }
    });

    // Se um elemento é criado durante o scan, o snapshot fica desatualizado —
    // cancelar para que o próximo ciclo recomece com o estado correto. Além
    // disso, qualquer mudança real no elenco (nome, apelido, criação,
    // remoção) invalida os caches de regex acima — eles só valem enquanto o
    // elenco não muda.
    connect(elementsStore, &ElementsStore::changed, this, [this]() {
        m_presenceRegexCache.clear();
        m_dialogueTokensCacheValid = false;
        if (!m_scanState || !elementsStore) return;
        if (m_scanState->elements.size() != elementsStore->elements().size()) {
            qDebug() << "[detect] lista de elementos mudou durante scan — cancelando";
            detectionBatchTimer->stop();
            m_scanState.reset();
        }
    });

    // Autocorreção de nomes: o editor recebe nome e apelidos de tudo que tem
    // ficha (personagens, cenários, objetos). Abrir, fechar e editar o elenco
    // passam por aqui.
    connect(elementsStore, &ElementsStore::changed, this, [this]() {
        if (!editor || !elementsStore) return;
        QStringList names;
        for (const Element& e : elementsStore->elements()) {
            names << e.name;
            names << e.aliases;
        }
        editor->setAutocorrectNames(names);
    });

    // Reinicia o timer a cada mudança de texto
    connect(editor, &QTextEdit::textChanged, this, [this]() {
        if (detectionEnabled) detectionTimer->start();
    });

    // Ao carregar novo doc, reinicia o timer e atualiza docKey no painel de consistência
    connect(editorHost, &EditorHost::contentLoaded, this, [this]() {
        if (detectionEnabled) detectionTimer->start();
    });
    // livro inteiro: mudar de capítulo é como abrir outro capítulo
    connect(editorHost, &EditorHost::scopeChanged, this, [this]() {
        if (detectionEnabled) detectionTimer->start();
        if (m_dialogueDetectionEnabled && dialogueDetectionTimer) dialogueDetectionTimer->start();
    });

    // Diálogos: motor de atribuição roda no mesmo debounce da presença, mas
    // como timer irmão independente — DialogueDetector::scanScene já é uma
    // passada única e barata, não precisa do lote incremental acima.
    dialogueStore = new DialogueStore(this);

    dialogueDetectionTimer = new QTimer(this);
    dialogueDetectionTimer->setSingleShot(true);
    dialogueDetectionTimer->setInterval(3000);

    connect(dialogueDetectionTimer, &QTimer::timeout, this, &MainWindow::detectDialoguesInEditor);

    connect(editor, &QTextEdit::textChanged, this, [this]() {
        if (m_dialogueDetectionEnabled) dialogueDetectionTimer->start();
    });
    connect(editorHost, &EditorHost::contentLoaded, this, [this]() {
        if (m_dialogueDetectionEnabled) dialogueDetectionTimer->start();
    });
    // Independente do detectionEnabled: avisa o Pensário qual capítulo está
    // aberto, pra aba Diálogos poder filtrar por ele por padrão em vez de
    // "Todos" (caro em projeto grande) — ver PensarioPanel::setCurrentChapterId.
    auto syncPensarioChapter = [this]() {
        if (!pensarioPanel || !editorHost) return;
        const EditorHost::ViewMode vm = editorHost->scopeViewMode();
        if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc)
            pensarioPanel->setCurrentChapterId(vm.chapterId);
    };
    connect(editorHost, &EditorHost::contentLoaded, this, syncPensarioChapter);
    connect(editorHost, &EditorHost::scopeChanged, this, syncPensarioChapter);
    connect(dialogueStore, &DialogueStore::changed, this, [this]() {
        if (dialogueStore) dialogueStore->save();
    });

    // MarkerStore: sidecar de markers comentados. Carrega ao abrir projeto,
    // re-aplica GUIDs no contentLoaded, captura ao flush e salva ao saveProject.
    markerStore = new MarkerStore(this);
    notesStore = new NotesStore(this);
    mapPinsStore = new MapPinsStore(this);
    markerPickPopup = new MarkerPickPopup(this);
    markerHoverPopup = new MarkerHoverPopup(this);

    connect(markerPickPopup, &MarkerPickPopup::confirmed,
            this, &MainWindow::applyMarkerFromPicker);
    connect(markerPickPopup, &MarkerPickPopup::cancelled,
            this, [this]() { markerEditId.clear(); });
    connect(markerPickPopup, &MarkerPickPopup::removeRequested,
            this, &MainWindow::removeMarkerFromPicker);
    connect(markerHoverPopup, &MarkerHoverPopup::deleteRequested,
            this, [this](const QString& id) {
        if (!markerStore || !editor || !editorHost) return;
        const QString key = markerKeyFor(markerStore, editorHost, id, -1);
        markerStore->removeMarker(key, editor->document(), id);
        markerHoverId.clear();
    });
    connect(markerHoverPopup, &MarkerHoverPopup::editRequested,
            this, [this](const QString& id) {
        openMarkerPickerForEdit(id);
    });

    // contentLoaded: reaplica markers depois que o style padrão foi reaplicado
    // (applyEditorStyle conectado ANTES vai pintar tudo com baseTextColor; nosso
    // applyToDocument depois reinjeta cor+GUID nos ranges salvos).
    connect(editorHost, &EditorHost::contentLoaded, this, [this]() {
        applyMarkersToEditor(markerStore, editorHost, editor);
    });
    // contentFlushed: captura posições atuais dos markers no doc. Roda DEPOIS
    // do cache.set, mas o doc do editor ainda contém os GUIDs vivos.
    connect(editorHost, &EditorHost::contentFlushed, this, [this](const QString& key) {
        if (!markerStore || !editor || (editorHost && editorHost->isBook())) return;
        markerStore->captureFromDocument(key, editor->document());
    });
    // livro inteiro: cada capítulo gravado chega sozinho, com as posições dele
    connect(editorHost, &EditorHost::chapterDocFlushed, this, [this](const QString& key, QTextDocument* doc) {
        if (markerStore && doc) markerStore->captureFromDocument(key, doc);
    });
    // Saveproject já flushou (no syncEditorToCache), então captura já rodou —
    // basta persistir o sidecar.
    connect(projectSaver, &ProjectSaver::projectSaved, this, [this]() {
        if (markerStore) markerStore->save();
    });
    // Troca de tema chama applyTextColor (pinta tudo de baseTextColor) — perde
    // cor dos markers. Reaplica em seguida.
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged,
            this, [this]() {
        if (markerStore && editor && editorHost) applyMarkersToEditor(markerStore, editorHost, editor);
    });

    // Som imersivo: manager (varre assets/ambience-sounds, persiste em QSettings)
    // + painel flutuante invocado pelo botão da TopToolbar.
    ambienceManager = new AmbienceManager(this);
    ambiencePanel = new AmbiencePanel(ambienceManager, this); LampChrome::watchFullPanel(ambiencePanel);
    PanelMotion::installFromEdge(ambiencePanel,
        [this]() { return (toolbar && toolbar->barSide() == Qt::RightEdge) ? Qt::RightEdge : Qt::TopEdge; },
        [this]() { PanelMotion::autoCascade(ambiencePanel,
                       (toolbar && toolbar->barSide() == Qt::RightEdge) ? Qt::RightEdge : Qt::TopEdge); });
    connect(toolbar, &TopToolbar::immersiveSoundRequested, this, [this]() {
        if (!ambiencePanel || !toolbar) return;
        if (ambiencePanel->isVisible()) {
            ambiencePanel->hide();
            return;
        }
        ambiencePanel->showNear(toolbar->immersiveSoundButtonGlobalRect(), toolbar->barSide());
    });

    // Glossário: store (sidecar JSON, aba do Pensário) e popup de "Adicionar
    // ao Glossário..." (context menu do editor). Termos alimentam o
    // spell-checker pra nunca virarem erro.
    glossaryStore = new GlossaryStore(this);
    glossaryAddPopup = new GlossaryAddPopup(this);
    // Onde cada termo aparece no livro (Dicionário, popup e ficha no texto).
    glossaryIndex = new GlossaryIndex(projectModel, docCache, this);
    glossaryAddPopup->setIndex(glossaryIndex);
    glossaryAddPopup->setStore(glossaryStore);
    connect(glossaryAddPopup, &GlossaryAddPopup::goToFirstUseRequested, this,
            [this](const QString& docKey, const QString& sentence) { openMarkerInEditor(docKey, 0, 0, sentence); });
    // Termo no texto: sublinhado pontilhado + ficha no hover (Configurações liga/desliga).
    glossaryInText = new GlossaryInText(editor, glossaryStore, glossaryIndex,
        [this](const QList<QTextEdit::ExtraSelection>& sels) {
            setEditorSelectionsLayer(QStringLiteral("glossaryTerms"), sels);
        }, this);
    connect(glossaryInText, &GlossaryInText::goToFirstUseRequested, this,
            [this](const QString& docKey, const QString& sentence) { openMarkerInEditor(docKey, 0, 0, sentence); });
    connect(glossaryInText, &GlossaryInText::openInGlossaryRequested, this, [this](const QString& id) {
        if (!pensarioPanel) return;
        updatePanelInsets();
        pensarioPanel->openGlossaryTerm(id);
    });

    connect(editor, &SpellEditor::addToGlossaryRequested, this,
            [this](const QString& word, const QPoint& gp) {
        if (!glossaryAddPopup) return;
        glossaryAddPopup->presentAt(gp, word);
    });

    // Sinônimos: dicionário MyThes baixado sob demanda (ver Thesaurus.h). O
    // idioma acompanha o do corretor — não faz sentido sugerir sinônimo em
    // português num texto que está sendo revisado em inglês.
    thesaurus = new Thesaurus(this);
    thesaurusPopup = new ThesaurusPopup(thesaurus, this);

    // Quem escolhe um idioma no app escreve nele: o corretor e os sinônimos
    // desse idioma já começam a baixar na abertura, sem esperar a primeira
    // consulta nem o primeiro projeto. Trocar de idioma reinicia o app, então
    // este ponto cobre a troca também. Em silêncio — sem internet, tenta de
    // novo na próxima abertura, e o download sob demanda continua existindo.
    {
        const QString idiomaDoApp = SpellChecker::dictionaryForAppLanguage();
        thesaurus->ensureDownloaded(idiomaDoApp);
        if (spellChecker) spellChecker->ensureDictionary(idiomaDoApp);
    }

    // Submenu rápido: a palavra que nomeia cada acepção, uma por sentido. É o
    // melhor resumo possível de uma consulta — "casa" devolve lar, domicílio,
    // prédio, família em vez de dez variações do mesmo sentido — e evita a
    // pergunta impossível de qual acepção o autor quis dizer.
    editor->setSynonymProvider([this](const QString& word) -> QStringList {
        if (!thesaurus) return {};
        QString lang = projectModel ? projectModel->spellLanguage() : QString();
        if (lang.isEmpty() || !Thesaurus::isLanguageSupported(lang))
            lang = QStringLiteral("pt_BR");
        thesaurus->setLanguage(lang);
        if (!thesaurus->hasData()) return {};
        if (!thesaurus->isReady()) {
            // Indexar custa cerca de um segundo e acontece uma vez por sessão.
            QApplication::setOverrideCursor(Qt::WaitCursor);
            thesaurus->buildIndex();
            QApplication::restoreOverrideCursor();
        }
        // O dicionário é indexado pela forma de dicionário: "apertou" não está
        // lá, "apertar" está. Sem lematizar, verbo conjugado — que é metade de
        // um romance — nunca devolvia nada.
        QString lookupWord = word;
        SpellChecker* sc = editor ? editor->spellChecker() : nullptr;
        if (thesaurus->isReady() && thesaurus->lookup(lookupWord).isEmpty() && sc) {
            const QString stem = sc->stemOf(word);
            if (!stem.isEmpty()) lookupWord = stem;
        }

        QStringList out;
        for (const Thesaurus::Sense& s : thesaurus->lookup(lookupWord)) {
            const QString label = s.label.trimmed();
            if (label.isEmpty() || label.contains(QLatin1Char(' '))) continue;
            // Devolve na mesma flexão da palavra original: em "apertou para
            // aumentar", a sugestão útil é "pressionou", não "pressionar".
            QString shown = label;
            if (sc && lookupWord != word) {
                const QString inflected = sc->inflectLike(label, word, lookupWord);
                if (!inflected.isEmpty()) shown = inflected;
            }
            if (!out.contains(shown, Qt::CaseInsensitive)) out << shown;
            if (out.size() >= 10) break;
        }
        return out;
    });

    connect(editor, &SpellEditor::synonymChosen, this, [this](const QString& replacement) {
        if (!editor || replacement.isEmpty()) return;
        QTextCursor cur = editor->textCursor();
        if (!cur.hasSelection()) return;
        cur.insertText(replacement);
    });
    connect(editor, &SpellEditor::synonymsRequested, this,
            [this](const QString& word, const QPoint& gp) {
        if (!thesaurusPopup || !thesaurus) return;
        QString lang = projectModel ? projectModel->spellLanguage() : QString();
        if (lang.isEmpty() || !Thesaurus::isLanguageSupported(lang))
            lang = QStringLiteral("pt_BR");
        thesaurus->setLanguage(lang);

        // Contexto: o parágrafo do cursor mais os vizinhos. Um parágrafo curto
        // ("— Sim. — ela disse.") não tem palavra de conteúdo nenhuma, e aí a
        // ordenação não teria em que se apoiar.
        QString ctx;
        if (editor) {
            const QTextBlock blk = editor->textCursor().block();
            if (blk.previous().isValid()) ctx += blk.previous().text() + QLatin1Char('\n');
            ctx += blk.text();
            if (blk.next().isValid()) ctx += QLatin1Char('\n') + blk.next().text();
        }
        // Mesma lematização do submenu — ver comentário no provider acima.
        SpellChecker* sc = editor ? editor->spellChecker() : nullptr;
        QString lemma;
        if (thesaurus->isReady() && thesaurus->lookup(word).isEmpty() && sc) {
            const QString stem = sc->stemOf(word);
            if (!stem.isEmpty() && stem != word) lemma = stem;
        }
        thesaurusPopup->setLookupWord(lemma);
        thesaurusPopup->setInflector([sc, word, lemma](const QString& s) -> QString {
            if (!sc || lemma.isEmpty()) return s;
            const QString f = sc->inflectLike(s, word, lemma);
            return f.isEmpty() ? s : f;
        });
        thesaurusPopup->presentAt(gp, word, ctx, manuscriptCorpusForRanking());
    });
    connect(thesaurusPopup, &ThesaurusPopup::replaceRequested, this,
            [this](const QString& replacement) {
        if (!editor || replacement.isEmpty()) return;
        QTextCursor cur = editor->textCursor();
        if (!cur.hasSelection()) return;
        cur.insertText(replacement);
    });

    connect(toolbar, &TopToolbar::readAloudRequested, this,
            [this]() { readAloudSelectionOrFromCursor(); });

    // Ler em voz alta: ferramenta de REVISÃO (ouvir o texto denuncia frase
    // truncada, repetição e diálogo que não soa natural), não interface por
    // voz. Offline, via motor do sistema.
    readAloud = new ReadAloudController(this);
    if (readAloud->isAvailable()) {
        readAloudPanel = new ReadAloudPanel(readAloud, this);

        connect(editor, &SpellEditor::readAloudRequested, this,
                &MainWindow::startReadAloud);

        // Realce em camada própria — o Modo Foco e os links de menção têm as
        // suas, e o helper soma todas (ver setEditorSelectionsLayer).
        connect(readAloud, &ReadAloudController::highlightRange, this,
                [this](int start, int len) mutable {
            if (!editor || readAloudExternal) return;
            if (len <= 0) {
                setEditorSelectionsLayer(QStringLiteral("readAloud"), {});
                return;
            }
            const int docLast = editor->document()->characterCount() - 1;
            if (start < 0 || start > docLast || start + len > docLast) {
                CrashLogger::log(QStringLiteral(
                    "readAloud realce fora do doc: start=%1 len=%2 docLast=%3")
                    .arg(start).arg(len).arg(docLast));
                const int s = qBound(0, start, docLast);
                const int e = qBound(s, start + len, docLast);
                if (s == e) { setEditorSelectionsLayer(QStringLiteral("readAloud"), {}); return; }
                start = s;
                len = e - s;
            }
            QTextEdit::ExtraSelection sel;
            sel.cursor = QTextCursor(editor->document());
            sel.cursor.setPosition(start);
            sel.cursor.setPosition(start + len, QTextCursor::KeepAnchor);
            // accentInfoSoft é string CSS ("rgba(74,158,255,0.30)") e QColor NÃO
            // entende rgba com alpha decimal — devolve cor inválida, que pinta
            // PRETO. Monta-se a transparência a partir do hex sólido.
            QColor realce(Theme::accentInfo());
            realce.setAlpha(90);
            sel.format.setBackground(realce);
            sel.format.setForeground(QColor(Theme::textBright()));
            setEditorSelectionsLayer(QStringLiteral("readAloud"), {sel});

            // Mantém a palavra lida à vista, mas só quando ela saiu da tela —
            // rolar a cada palavra brigaria com quem está lendo junto.
            const QRect r = editor->cursorRect(sel.cursor);
            if (!editor->viewport()->rect().contains(r.center()))
                editor->ensureCursorVisible();
        });

        connect(readAloud, &ReadAloudController::finished, this, [this]() {
            CrashLogger::log("readAloud fim da fila");
            setEditorSelectionsLayer(QStringLiteral("readAloud"), {});
            if (readAloudPanel) readAloudPanel->hide();
        });

        connect(readAloudPanel, &ReadAloudPanel::playPauseRequested, this, [this]() {
            if (!readAloud) return;
            if (!readAloud->isSpeaking()) startReadAloud(editor ? editor->textCursor().position() : 0, -1);
            else if (readAloud->isPaused()) readAloud->resume();
            else readAloud->pause();
        });
        connect(readAloudPanel, &ReadAloudPanel::stopRequested, this, [this]() {
            CrashLogger::log("readAloud botao parar (painel)");
            if (readAloud) readAloud->stop();
            setEditorSelectionsLayer(QStringLiteral("readAloud"), {});
            if (readAloudPanel) readAloudPanel->hide();
        });
        connect(readAloudPanel, &ReadAloudPanel::restartRequested, this, [this]() {
            startReadAloud(editor ? editor->textCursor().position() : 0, -1);
        });

        // Editar durante a leitura desalinha o áudio do texto (as posições do
        // realce deixam de valer). Parar é menos irritante do que continuar
        // narrando um texto que não existe mais — e corrigir no meio da
        // revisão é exatamente o que a feature convida a fazer.
        connect(editor, &QTextEdit::textChanged, this, [this]() {
            if (!readAloud || !readAloud->isSpeaking()) return;
            // Só edição de verdade interrompe: repintura de formato (Modo
            // Foco, realce de menção) mantém o tamanho do documento.
            const int now = editor ? editor->document()->characterCount() : -1;
            if (now == readAloudDocChars) return;
            readAloudDocChars = now;
            CrashLogger::log("readAloud interrompido: texto mudou");
            readAloud->stop();
            setEditorSelectionsLayer(QStringLiteral("readAloud"), {});
            if (readAloudPanel)
                readAloudPanel->setStatusText(tr("Leitura interrompida: o texto mudou."));
        });
    }

    // Detector de Repetições: um interruptor, não um painel. Ligado, o texto
    // grifa em azul o que se repete perto demais — ler e ver, sem lista
    // paralela pra consultar.
    connect(toolbar, &TopToolbar::repetitionsToggled, this, [this](bool on) {
        repetitionsOn = on;
        if (on) runRepetitionScan();
        else setEditorSelectionsLayer(QStringLiteral("repetitions"), {});
    });

    // Reanálise após parar de digitar. O detector varre o documento aberto
    // inteiro, então não pode correr a cada tecla — mesmo cuidado dos outros
    // detectores do app.
    repetitionTimer = new QTimer(this);
    repetitionTimer->setSingleShot(true);
    repetitionTimer->setInterval(700);
    connect(repetitionTimer, &QTimer::timeout, this, &MainWindow::runRepetitionScan);
    connect(editor, &QTextEdit::textChanged, this, [this]() {
        if (repetitionsOn && repetitionTimer) repetitionTimer->start();
    });

    // Painel de Ajuda: janela própria (não modal, sem auto-fechar) — fica
    // aberta lado a lado com o app. Clicar em "?" de novo só traz pra frente.
    helpPanel = new HelpPanel(this); LampChrome::watchFullPanel(helpPanel);
    // O lembrete "Caso ainda tenha dúvidas..." no fim de cada passo a passo abre a Ajuda aqui.
    OnboardingTour::setHelpOpener([this](const QString& id) { if (helpPanel) helpPanel->openTopic(id); });
    connect(toolbar, &TopToolbar::helpRequested, this, [this]() {
        if (!helpPanel || !toolbar) return;
        helpPanel->openNear(toolbar->helpButtonGlobalRect(), toolbar->barSide());
    });
    // F1 abre a Ajuda (pedido do Pe, 09/12/2026), o mesmo que o "?" da barra.
    auto* helpShortcut = new QShortcut(QKeySequence(Qt::Key_F1), this);
    connect(helpShortcut, &QShortcut::activated, toolbar, &TopToolbar::helpRequested);
    // "Fazer o passeio guiado" no Comece aqui: a Ajuda sai da frente e o passeio começa.
    connect(helpPanel, &HelpPanel::tourRequested, this, [this]() {
        if (helpPanel) helpPanel->hide();
        raise();
        activateWindow();
        startTour(false);
    });
    // "Rever as dicas da Lousa" no Comece aqui.
    connect(helpPanel, &HelpPanel::toolTipsRequested, this, [this]() {
        if (helpPanel) helpPanel->hide();
        replayToolTips();
    });
    // Autocomplete de menções (@) no editor principal.
    mentionPopup = new MentionPopup(projectModel, this, this);
    mentionPopup->setIncludeManuscripts(
        QSettings().value(QStringLiteral("mention/includeManuscripts"), false).toBool());
    mentionPopup->attach(editor);
    // Roteiro: nome do personagem, local e hora da cena.
    screenplayCompleter = new ScreenplayCompleter(this, this);
    screenplayCompleter->attach(editor);
    // O texto digitado após uma menção herda o formato NoBrush dela (sem foreground
    // explícito), e a seleção de foco não cobre texto sem foreground. Ao tocar o doc,
    // re-grava o foreground (applyTextColor) — o trecho novo passa a ser coberto pelo
    // foco, e o texto seguinte herda certo.
    connect(mentionPopup, &MentionPopup::documentTouched, this, [this]() {
        if (focusModeEnabled) {
            applyTextColor();
            updateFocusedBlock();
        }
    });
    // Ctrl+clique num link de referência (menção @ / Codex) abre o doc no RefMenu.
    connect(editor, &SpellEditor::refActivated, this, [this](const QString& href) {
        // href = "ref:<drawerKey>:<itemId>"
        const int firstColon = href.indexOf(QLatin1Char(':'));
        const int secondColon = href.indexOf(QLatin1Char(':'), firstColon + 1);
        if (firstColon < 0 || secondColon < 0) return;
        const QString drawerKey = href.mid(firstColon + 1, secondColon - firstColon - 1);
        const QString itemId = href.mid(secondColon + 1);
        if (drawerKey.isEmpty() || itemId.isEmpty()) return;
        if (drawerKey == QStringLiteral("__ms_ch__")) {
            // itemId = "<manuscriptId>:<chapterId>"
            const int sep = itemId.indexOf(QLatin1Char(':'));
            if (sep < 0 || !refMenuPanel) return;
            refMenuPanel->openForChapter(itemId.left(sep), itemId.mid(sep + 1));
            return;
        }
        if (drawerKey == QStringLiteral("__ms_sc__")) {
            // itemId = "<manuscriptId>:<chapterId>:<sceneIndex>"
            const int s1 = itemId.indexOf(QLatin1Char(':'));
            const int s2 = itemId.indexOf(QLatin1Char(':'), s1 + 1);
            if (s1 < 0 || s2 < 0 || !refMenuPanel) return;
            refMenuPanel->openForScene(itemId.left(s1), itemId.mid(s1 + 1, s2 - s1 - 1),
                                       itemId.mid(s2 + 1).toInt());
            return;
        }
        if (drawerKey == QStringLiteral("__construtor_node__")) {
            // itemId = "<systemId>:<nodeId>" — Construtor mora dentro do
            // Criador de Mundos agora, sem janela própria.
            const int sep = itemId.indexOf(QLatin1Char(':'));
            if (sep < 0) return;
            const QString systemId = itemId.left(sep);
            const QString nodeId   = itemId.mid(sep + 1);
            openCriadorSystem(systemId, nodeId);
            return;
        }
        if (drawerKey == QStringLiteral("__lugar_node__")) {
            // itemId = "<territorioId>:<nodeId>" — abre/foca o Criador de
            // Mundos direto no território/nó referenciado.
            const int sep = itemId.indexOf(QLatin1Char(':'));
            if (sep < 0) return;
            const QString territorioId = itemId.left(sep);
            const QString nodeId       = itemId.mid(sep + 1);
            openCriadorPlace(territorioId, nodeId);   // Criador de Mundos 3.0
            return;
        }
        if (refMenuPanel)
            refMenuPanel->openForDrawer(drawerKey, itemId);
    });
    // "Modo ver os links": enquanto Ctrl está segurado, realça as menções/refs.
    connect(editor, &SpellEditor::refHighlightRequested, this, [this](bool on) {
        refHighlightActive = on && editor;
        if (!on || !editor) {
            setEditorSelectionsLayer(QStringLiteral("mentionLinks"), {});
            if (focusModeEnabled) updateFocusedBlock();   // Ctrl solto: restaura o foco
            return;
        }
        // Suspende o foco: uma seleção de foco que contém a da menção engole o
        // realce no render do Qt. Sem foco, o accent das menções aparece.
        if (focusModeEnabled) setEditorSelectionsLayer(QStringLiteral("focus"), {});
        QList<QTextEdit::ExtraSelection> sels;
        const QColor linkColor(Theme::accentDefault());
        QTextDocument* doc = editor->document();
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid()) continue;
                const QTextCharFormat fmt = frag.charFormat();
                if (fmt.isAnchor() && fmt.anchorHref().startsWith(QStringLiteral("ref:"))) {
                    QTextCursor c(doc);
                    c.setPosition(frag.position());
                    c.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
                    QTextEdit::ExtraSelection es;
                    es.cursor = c;
                    if (linkColor.isValid()) es.format.setForeground(linkColor);
                    es.format.setFontUnderline(true);
                    es.format.setUnderlineStyle(QTextCharFormat::DotLine);
                    sels.append(es);
                }
            }
        }
        setEditorSelectionsLayer(QStringLiteral("mentionLinks"), sels);
    });
    connect(glossaryAddPopup, &GlossaryAddPopup::confirmed, this,
            [this](const QString& term, const QString& def, const QString& category, const QStringList& aliases) {
        if (glossaryStore) glossaryStore->add(term, def, category, aliases);
    });
    connect(glossaryAddPopup, &GlossaryAddPopup::saved, this,
            [this](const QString& id, const QString& term, const QString& def, const QString& category, const QStringList& aliases) {
        if (glossaryStore) glossaryStore->update(id, term, def, category, aliases);
    });
    connect(glossaryAddPopup, &GlossaryAddPopup::removeRequested, this, [this](const QString& id) {
        if (glossaryStore) glossaryStore->remove(id);
    });
    // Persiste sidecar + alimenta spell-checker sempre que o store muda.
    connect(glossaryStore, &GlossaryStore::changed, this, [this]() {
        if (!glossaryStore) return;
        glossaryStore->save();
        if (spellChecker) spellChecker->setGlossaryWords(glossaryStore->terms());
    });

    // Memórias: store (sidecar JSON) + popup de "Adicionar à memória..." (mini
    // toolbar de seleção). O texto selecionado é salvo no projeto ou na
    // memória de um personagem, com o rótulo da fonte (capítulo/cena).
    construtorStore = new ConstrutorStore(this);
    if (mentionPopup) mentionPopup->setConstrutorStore(construtorStore);

    // Menções ao Construtor: popup de "Salvar como menção ao sistema..." (mini
    // toolbar de seleção). Vincula o trecho a um Sistema do Construtor e,
    // opcionalmente, a uma Regra/Seção específica dentro dele.
    construtorMentionAddPopup = new ConstrutorMentionAddPopup(this);
    construtorMentionAddPopup->setConstrutorStore(construtorStore);
    connect(construtorMentionAddPopup, &ConstrutorMentionAddPopup::confirmed, this,
            [this](const QString& systemId, const QString& nodeId) {
        if (!construtorStore || !m_pendingMention.has_value()) return;
        ConstrutorStore::Mention men = *m_pendingMention;
        men.nodeId = nodeId;
        construtorStore->addMention(systemId, men);
        m_pendingMention.reset();
        showReminderToast(tr("Menção salva"),
            tr("Trecho vinculado ao sistema do Construtor."));
    });
    connect(construtorMentionAddPopup, &ConstrutorMentionAddPopup::cancelled, this,
            [this]() { m_pendingMention.reset(); });

    // Criador de Mundos: store de Territórios (sidecar JSON próprio,
    // territorios.json). Fase 1 — só o dado, a janela chega no próximo
    // milestone.
    territorioStore = new TerritorioStore(this);
    // Criador de Mundos 3.0: o que ainda não tinha casa (world.json). Grava com
    // espera de 600 ms; troca de projeto e fechamento gravam o pendente.
    worldStore = new WorldStore(this);
    if (mentionPopup) mentionPopup->setTerritorioStore(territorioStore);

    // Menções ao Território: popup de "Salvar como menção ao Território..."
    // (mini toolbar de seleção) — mesmo padrão de construtorMentionAddPopup.
    territorioMentionAddPopup = new TerritorioMentionAddPopup(this);
    territorioMentionAddPopup->setTerritorioStore(territorioStore);
    connect(territorioMentionAddPopup, &TerritorioMentionAddPopup::confirmed, this,
            [this](const QString& territorioId, const QString& nodeId, const QString& category) {
        if (!territorioStore || !m_pendingTerritorioMention.has_value()) return;
        TerritorioStore::Mention men = *m_pendingTerritorioMention;
        men.nodeId = nodeId;
        men.category = category;
        territorioStore->addMention(territorioId, men);
        m_pendingTerritorioMention.reset();
        showReminderToast(tr("Menção salva"),
            tr("Trecho vinculado ao território."));
    });
    connect(territorioMentionAddPopup, &TerritorioMentionAddPopup::cancelled, this,
            [this]() { m_pendingTerritorioMention.reset(); });

    memoriesStore = new MemoriesStore(this);
    // tags livres (29/10): as do projeto inteiro, das mais usadas pras menos (sugestões do campo de tags)
    ProjectTags::setProvider([this]() {
        QList<QStringList> lists;
        if (projectModel)
            for (const Drawer& d : projectModel->drawers())
                for (const DrawerItem& it : d.items) if (!it.tags.isEmpty()) lists.append(it.tags);
        std::function<void(const QList<TerritorioStore::Node>&)> placeNodes = [&](const QList<TerritorioStore::Node>& nodes) {
            for (const auto& n : nodes) { if (!n.tags.isEmpty()) lists.append(n.tags); placeNodes(n.children); }
        };
        if (territorioStore)
            for (const auto& t : territorioStore->territorios()) { if (!t.tags.isEmpty()) lists.append(t.tags); placeNodes(t.nodes); }
        std::function<void(const QList<ConstrutorStore::Node>&)> sysNodes = [&](const QList<ConstrutorStore::Node>& nodes) {
            for (const auto& n : nodes) { if (!n.tags.isEmpty()) lists.append(n.tags); sysNodes(n.children); }
        };
        if (construtorStore)
            for (const auto& s : construtorStore->systems()) { if (!s.tags.isEmpty()) lists.append(s.tags); sysNodes(s.nodes); }
        if (memoriesStore)
            for (const auto& m : memoriesStore->memories()) if (!m.tags.isEmpty()) lists.append(m.tags);
        return ProjectTags::rank(lists);
    });
    memoryAddPopup = new MemoryAddPopup(this);
    connect(memoryAddPopup, &MemoryAddPopup::confirmed, this,
            [this](const QString& name, const QString& targetType, const QString& elementId,
                   const QStringList& tags) {
        if (!memoriesStore || !m_pendingMemory.has_value()) return;
        MemoriesStore::Memory mem = *m_pendingMemory;
        mem.name = name;
        mem.targetType = targetType;
        mem.elementId = (targetType == QStringLiteral("character")) ? elementId : QString();
        mem.tags = tags;
        memoriesStore->add(mem);
        const QString where = (mem.targetType == QStringLiteral("character"))
            ? tr("memória do personagem") : tr("memória do projeto");
        m_pendingMemory.reset();
        showReminderToast(tr("Memória salva"),
            tr("Trecho guardado na %1.").arg(where));
    });
    connect(memoryAddPopup, &MemoryAddPopup::cancelled, this,
            [this]() { m_pendingMemory.reset(); });
    // Persiste o sidecar sempre que o store muda e atualiza o RefMenu.
    connect(memoriesStore, &MemoriesStore::changed, this, [this]() {
        if (memoriesStore) memoriesStore->save();
        if (refMenuPanel) refMenuPanel->refresh();
        if (pensarioPanel && pensarioPanel->isPanelOpen()) {
            pensarioPanel->refresh();
        } else if (toolbar) {
            toolbar->pulsePensarioBadge();
            if (rightBar) rightBar->pulsePensarioBadge();
        }
    });

    // Ganchos: o store grava sozinho a cada mudança (ganchos.json).
    ganchoStore = new GanchoStore(this);
    ganchoPopup = new GanchoPopup(this);
    LampChrome::markPanel(ganchoPopup);   // na Luz de cabeceira: a folha acesa, como os menus
    connect(ganchoPopup, &GanchoPopup::createConfirmed, this, [this](const QString& name, int dueIn) {
        if (!ganchoStore || !m_pendingGancho.has_value()) return;
        const QString id = ganchoStore->add(name, *m_pendingGancho, dueIn);
        m_pendingGancho.reset();
        if (id.isEmpty()) return;
        showReminderToast(tr("Gancho marcado"), tr("“%1” está nos Ganchos.").arg(name));
        ganchoNoticeAfterChange(id);
    });
    connect(ganchoPopup, &GanchoPopup::fulfillChosen, this, [this](const QString& id, bool echo) {
        if (!ganchoStore || !m_pendingGancho.has_value()) return;
        const GanchoStore::Passage passage = *m_pendingGancho;
        m_pendingGancho.reset();
        const GanchoStore::Gancho* g = ganchoStore->find(id);
        if (!g) return;
        const QString name = g->name;
        const bool ok = echo ? ganchoStore->addEcho(id, passage) : ganchoStore->fulfill(id, passage);
        if (!ok) return;
        if (echo) showReminderToast(tr("Eco marcado"), tr("O trecho volta a “%1”.").arg(name));
        else showReminderToast(tr("Gancho cumprido"), tr("“%1” foi encerrado.").arg(name));
        ganchoNoticeAfterChange(id);
    });
    connect(ganchoPopup, &GanchoPopup::cancelled, this, [this]() { m_pendingGancho.reset(); });

    // Modelos de ficha: store (sidecar JSON), salvos a partir de uma ficha
    // existente e reaproveitados ao criar novos personagens.
    sheetTemplatesStore = new SheetTemplatesStore(this);
    connect(sheetTemplatesStore, &SheetTemplatesStore::changed, this, [this]() {
        if (sheetTemplatesStore) sheetTemplatesStore->save();
    });

    // Lembretes: store (sidecar JSON) + painel flutuante + polling de notificações.
    remindersStore = new RemindersStore(this);
    // o painel nasce mais abaixo, junto dos Ganchos (filho do container, como os outros painéis)
    connect(toolbar, &TopToolbar::reminderRequested, this, [this]() {
        updatePanelInsets();
        if (remindersPanel) remindersPanel->togglePanel();
    });
    connect(remindersStore, &RemindersStore::changed, this, [this]() {
        if (!remindersStore) return;
        remindersStore->save();
        if (toolbar) toolbar->setReminderBadge(remindersStore->hasActive());
        if (rightBar) rightBar->setReminderBadge(remindersStore->hasActive());
    });

    m_reminderPollTimer = new QTimer(this);
    m_reminderPollTimer->setInterval(60'000);
    connect(m_reminderPollTimer, &QTimer::timeout, this, [this]() {
        if (!remindersStore) return;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bool anyFired = false;
        for (const Reminder& r : remindersStore->all()) {
            if (r.completedAt != 0 || r.trashedAt != 0 || !r.notify || r.dueAt == 0 || r.notifiedAt != 0) continue;
            if (r.dueAt <= now) {
                remindersStore->markNotified(r.id);
                showReminderToast(tr("Lembrete"), r.text, r.id);
                anyFired = true;
            }
        }
        if (anyFired) remindersStore->save();
    });
    m_reminderPollTimer->start();

    // Backup completo de projeto (ver BackupService) — mesmo padrão de poll
    // a cada 60s acima, checando se já passou do intervalo configurado desde
    // o último backup/lembrete do projeto aberto agora.
    m_backupPollTimer = new QTimer(this);
    m_backupPollTimer->setInterval(60'000);
    connect(m_backupPollTimer, &QTimer::timeout, this, [this]() {
        if (projectRoot.isEmpty()) return;
        const BackupService::Settings s = BackupService::loadSettings();
        if (s.mode == BackupService::Mode::Off) return;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const qint64 intervalMs = qint64(s.intervalMinutes) * 60'000;
        const qint64 lastBackup = BackupService::lastBackupAt(projectRoot);
        if (now - lastBackup < intervalMs) return;
        // Nada mudou desde o último: não empilha zip igual (com backup de 20 em
        // 20 minutos, o projeto parado lotaria a pasta). Olha de novo em 5 min.
        if (now < m_backupNextCheckAt) return;
        if (!BackupService::changedSince(projectRoot, s.folder, lastBackup)) {
            m_backupNextCheckAt = now + 5 * 60'000;
            return;
        }

        if (s.mode == BackupService::Mode::Automatic) {
            startBackup(/*automatic=*/true);
        } else {
            // Modo lembrete: só reavisa depois de outro intervalo inteiro,
            // pra não repetir o toast a cada 60s enquanto o usuário ignora.
            const qint64 lastReminder = BackupService::lastReminderAt(projectRoot);
            if (now - lastReminder < intervalMs) return;
            BackupService::markReminderShown(projectRoot, now);
            const QString name = projectModel ? projectModel->projectName() : QString();
            showReminderToast(tr("Hora de fazer backup"),
                tr("Já faz um tempo desde o último backup de \"%1\". Abra "
                   "Configurações > Backup para salvar uma cópia.").arg(name));
        }
    });
    m_backupPollTimer->start();

    drawerListPanel->setElementsStore(elementsStore);
    wordCounter = new WordCounter(projectModel, docCache, editorHost, this);
    // Modo de página: o contador de páginas conta as folhas de verdade do editor.
    wordCounter->setSheetCounter(
        [this]() { return sheetStamp(); },
        [this]() { return editor ? editor->sheetCount() : 0; },
        [this](const QString& html, bool manuscript) { return sheetsLikeEditor(html, manuscript); });
    // O texto mudou: a contagem de cada termo do glossário pode ter mudado.
    connect(wordCounter, &WordCounter::countsChanged, this, [this]() {
        if (glossaryIndex) glossaryIndex->invalidate();
        if (pensarioPanel) pensarioPanel->glossaryTextChanged();
    });
    if (projectSaver) projectSaver->setWordCounter(wordCounter);
    if (manuscriptPanel) {
        manuscriptPanel->setWordCounter(wordCounter);
        manuscriptPanel->setDialogueStore(dialogueStore);
        manuscriptPanel->setElementsStore(elementsStore);
    }
    // Tracking de tempo: cursor/texto/seleção contam como atividade.
    connect(editor, &QTextEdit::cursorPositionChanged, wordCounter, &WordCounter::registerCursorActivity);
    connect(editor, &QTextEdit::textChanged, wordCounter, &WordCounter::registerCursorActivity);
    connect(editor, &QTextEdit::selectionChanged, wordCounter, &WordCounter::registerCursorActivity);
    connect(editor, &QTextEdit::cursorPositionChanged, this, &MainWindow::syncInlineFormatButtons);

    // Marker não contamina o que vem depois. Qualquer caractere digitado na
    // borda de saída de um trecho marcado herda o fundo/cor do marker (regra
    // do charFormat do QTextEdit) e propaga o highlight indefinidamente, até
    // por cima de parágrafos novos. Só insersão pura (removed == 0) entra
    // aqui: mudança de formato reemite contentsChange com removed == added e
    // apagaria markers legítimos. Deferido porque mexer no documento de dentro
    // do próprio contentsChange re-entra — mesmo padrão do MentionPopup.
    connect(editor->document(), &QTextDocument::contentsChange, this,
            [this](int pos, int removed, int added) {
        if (removed != 0 || added != 1) return;
        if (!markerStore || !editor) return;
        QTimer::singleShot(0, this, [this, pos]() {
            if (!markerStore || !editor) return;
            markerStore->stripInheritedMarker(editor->document(), pos, pos + 1);
            // Reescrita é onde se escreve: o que é digitado na ponta entra na versão.
            if (trechoStore) {
                const TrechoStore::Entry* te = trechoStore->find(TrechoStore::idAt(editor->document(), pos));
                if (!te || te->type != TrechoStore::Type::Reescrita)
                    TrechoStore::stripInherited(editor->document(), pos, pos + 1);
            }
        });
    });

    // Novo bloco criado (Enter): força alinhamento explícito no block format.
    // singleShot(0) garante que o cursor já está no novo bloco quando roda.
    connect(editor->document(), &QTextDocument::blockCountChanged, this, [this]() {
        QTimer::singleShot(0, this, [this]() {
            if (!projectModel || !editorHost || !editor) return;
            const auto vt = editorHost->viewMode().type;
            const bool isMs = (vt == EditorHost::ChapterDoc || vt == EditorHost::SceneDoc || vt == EditorHost::BookDoc);
            const int defAlign = isMs
                ? projectModel->defaultManuscriptAlignment()
                : projectModel->defaultDrawerAlignment();
            if (defAlign == 0) return;
            QTextCursor cur = editor->textCursor();
            if (static_cast<int>(cur.blockFormat().alignment()) == defAlign) return;
            QTextBlockFormat fmt;
            fmt.setAlignment(static_cast<Qt::Alignment>(defAlign));
            const bool was = editor->document()->isModified();
            cur.mergeBlockFormat(fmt);
            editor->document()->setModified(was);
            editor->setTextCursor(cur);
        });
    });


    // Título reflete estado modificado/salvando.
    auto updateTitle = [this]() {
        QString suffix;
        if (projectSaver && projectSaver->isSaving()) suffix = QStringLiteral(" — salvando…");
        else if (docCache && !docCache->dirtyKeys().isEmpty()) suffix = QStringLiteral(" •");
        setWindowTitle(baseWindowTitle + suffix);
    };
    connect(docCache, &DocCache::dirtyChanged, this, updateTitle);
    connect(projectSaver, &ProjectSaver::savingChanged, this, updateTitle);
    connect(projectSaver, &ProjectSaver::projectSaved, this, updateTitle);
    connect(projectSaver, &ProjectSaver::saveFailed, this, [this](const QString& err) {
        QMessageBox::warning(this, tr("Erro ao salvar"),
            tr("Não foi possível salvar o projeto:\n%1").arg(err));
    });

    // Restaura o modo foco como estava na sessão anterior.
    {
        const bool savedFocus = QSettings()
            .value(QStringLiteral("editor/focusMode"), false).toBool();
        if (savedFocus) {
            toolbar->setFocusModeChecked(true);
            setFocusMode(true);
        }
    }

    // Autoload do projeto marcado como "abrir automaticamente" (opt-in via
    // checkbox no Main Menu). Sem opt-in, o app abre direto no Main Menu.
    // Adiado pro próximo tick: painéis como o Pensário (ex: pensarioPanel)
    // só são construídos mais adiante neste construtor, e loadProjectFrom
    // já dispara setMemoriesStore/etc — rodar aqui direto deixaria esses
    // painéis com ponteiros nulos até a próxima troca de projeto.
    QTimer::singleShot(0, this, [this]() {
        const QString autoPath = QSettings()
            .value(QStringLiteral("autoOpenProject")).toString();
        if (!autoPath.isEmpty() && QDir(autoPath).exists()) {
            QString loadErr;
            if (!loadProjectFrom(autoPath, &loadErr)) {
                qWarning("Falha no autoload: %s", qUtf8Printable(loadErr));
                // Antes só ia pro log: a pessoa precisa saber que o projeto não abriu.
                QMessageBox::warning(this, tr("Erro ao abrir"),
                    tr("Não foi possível abrir o projeto:\n%1").arg(loadErr));
            }
        }
        // Sem projeto carregado? Abre o Main Menu — espera a window
        // aparecer pra o dialog ter parent visível.
        if (projectRoot.isEmpty()) {
            openMainMenu();
        }

        // Primeira abertura depois de atualizar: patch note por cima do que
        // abriu (Main Menu ou projeto). Um respiro de atraso pra janela de
        // baixo terminar de aparecer — senão a de novidades nasce atrás dela.
        if (WhatsNewDialog::shouldShow()) {
            QTimer::singleShot(500, this, [this]() {
                // Gravado ao abrir, não ao fechar: se o app cair com a janela
                // aberta, ela não volta a cada inicialização.
                WhatsNewDialog::markSeen();
                QWidget* host = (mainMenuDialog && mainMenuDialog->isVisible())
                    ? static_cast<QWidget*>(mainMenuDialog) : static_cast<QWidget*>(this);
                auto* dlg = new WhatsNewDialog(host);
                dlg->setAttribute(Qt::WA_DeleteOnClose);
                dlg->open();
            });
        }
    });

    // Voltar/Avançar entre os documentos abertos (15/11/2026): Alt+← e Alt+→, e os botões laterais do mouse.
    // No Mapa, na Lousa e na Timeline as teclas e os botões ficam com eles.
    const auto navBlocked = [this](QWidget* w) {
        if (!w || w->window() != this) return true;
        for (QWidget* p = w; p; p = p->parentWidget()) {
            if (p == cartoPanel || qobject_cast<QGraphicsView*>(p)) return true;
        }
        return false;
    };
    auto* navBackShortcut = new QShortcut(QKeySequence(Qt::ALT | Qt::Key_Left), this);
    connect(navBackShortcut, &QShortcut::activated, this, [this, navBlocked]() {
        if (editorHost && !navBlocked(QApplication::focusWidget() ? QApplication::focusWidget() : this)) editorHost->goBack();
    });
    auto* navForwardShortcut = new QShortcut(QKeySequence(Qt::ALT | Qt::Key_Right), this);
    connect(navForwardShortcut, &QShortcut::activated, this, [this, navBlocked]() {
        if (editorHost && !navBlocked(QApplication::focusWidget() ? QApplication::focusWidget() : this)) editorHost->goForward();
    });
    {
        class NavMouseFilter : public QObject {
        public:
            using QObject::QObject;
            std::function<bool(QWidget*, bool)> handle;
        protected:
            bool eventFilter(QObject* o, QEvent* e) override
            {
                if (e->type() != QEvent::MouseButtonPress) return false;
                const auto* me = static_cast<QMouseEvent*>(e);
                if (me->button() != Qt::BackButton && me->button() != Qt::ForwardButton) return false;
                auto* w = qobject_cast<QWidget*>(o);
                return w && handle && handle(w, me->button() == Qt::BackButton);
            }
        };
        auto* navMouse = new NavMouseFilter(this);
        navMouse->handle = [this, navBlocked](QWidget* w, bool back) {
            if (!editorHost || navBlocked(w)) return false;
            return back ? editorHost->goBack() : editorHost->goForward();
        };
        qApp->installEventFilter(navMouse);
    }

    // Ctrl+S → paulada.
    auto* saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, [this]() {
        triggerManualSave();
    });

    // Ctrl+Shift+N → novo capítulo no manuscrito ativo.
    auto* newChapterShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+N")), this);
    connect(newChapterShortcut, &QShortcut::activated, this, [this]() {
        if (!projectModel) return;
        QString msId = projectModel->activeManuscriptId();
        if (msId.isEmpty() && projectModel->manuscripts().isEmpty()) {
            // Projeto sem livro nenhum: o livro nasce sozinho, com o nome do projeto
            // (dá pra renomear depois), e a pessoa vai direto pro capítulo.
            msId = createDefaultManuscript();
            if (msId.isEmpty()) return;
        } else if (msId.isEmpty()) {
            QMessageBox::information(this, tr("Nenhum manuscrito"),
                tr("Você precisa criar um manuscrito antes de adicionar capítulos. Vamos criar um agora."));
            msId = promptCreateManuscript(this, projectModel);
            if (msId.isEmpty()) return;
        }
        QString title, marker, summary, type = QStringLiteral("chapter"), typeLabel;
        bool povOther = false, openAfter = true;
        QString pov;
        const bool showPov = elementsStore && elementsStore->hasNarrator();
        PageBackground background;
        if (!promptChapterDialog(this, false, projectModel, msId, QString(),
                                 &title, &marker, &summary, &type, &typeLabel,
                                 showPov ? &povOther : nullptr, &openAfter,
                                 &pov, povOptionsFor(msId, QString()), narratorElementId(), &background)) return;
        Chapter c;
        c.background = background;
        c.id = ProjectModel::uid();
        c.manuscriptId = msId;
        c.title = title;
        c.timeMarker = marker;
        c.summary = summary;
        c.povOther = povOther;
        c.pov = pov;
        c.type = type;
        c.typeLabel = typeLabel;
        if (!projectRoot.isEmpty()) {
            ProjectStorage::ensureManuscriptDirs(projectRoot, msId);
        }
        projectModel->addChapter(c);
        if (openAfter && editorHost && editorHost->isBook() && editorHost->viewMode().manuscriptId == msId) {
            // livro inteiro: o capítulo novo entra no livro (remontado na fila) e o cursor vai pra ele
            const QString newId = c.id;
            QTimer::singleShot(0, this, [this, newId]() {
                if (editorHost && editorHost->isBook()) editorHost->scrollToChapter(newId);
            });
        } else if (openAfter && editorHost) {
            // Enter na folha = criar e abrir: o capítulo novo já vai pro editor
            EditorHost::ViewMode vm;
            vm.type = EditorHost::ChapterDoc;
            vm.manuscriptId = msId;
            vm.chapterId = c.id;
            editorHost->setViewMode(vm);
            if (editor) editor->setFocus();
        }
    });

    // Ctrl+N → novo item na gaveta aberta (sem efeito quando nenhuma gaveta).
    auto* newItemShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+N")), this);
    connect(newItemShortcut, &QShortcut::activated, this, [this]() {
        if (!drawerListPanel || !drawerListPanel->isPanelOpen()) return;
        emit drawerListPanel->newItemRequested(drawerListPanel->currentDrawerKey(), QString());
    });

    // Ctrl+F10 → toggle Focus Mode.
    auto* focusShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+F10")), this);
    connect(focusShortcut, &QShortcut::activated, this, [this]() {
        setFocusMode(!focusModeEnabled);
    });

    // F11 → toggle Fullscreen.
    auto* fullscreenShortcut = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(fullscreenShortcut, &QShortcut::activated, this, [this]() {
        const bool entering = !isFullScreen();
        if (entering) showFullScreen(); else showMaximized();
        if (toolbar) toolbar->setFullscreenChecked(entering);
    });

    // Shift+PageDown / Shift+PageUp → próximo/anterior capítulo ou drawer item.
    // (PageUp/Down "puros" foram preservados pro QTextEdit fazer scroll nativo.)
    auto navigateRelative = [this](int delta) {
        if (!projectModel || !editorHost) return;
        const auto vm = editorHost->viewMode();
        if (vm.type == EditorHost::BookDoc) {
            // livro inteiro: o capítulo vizinho já está aberto, é só rolar até ele
            const auto parts = editorHost->bookParts();
            for (int i = 0; i < parts.size(); ++i) {
                if (parts.at(i).chapterId != editorHost->focusChapterId()) continue;
                const int next = i + delta;
                if (next >= 0 && next < parts.size()) editorHost->scrollToChapter(parts.at(next).chapterId);
                break;
            }
            return;
        }
        if (vm.type == EditorHost::ChapterDoc) {
            const QString msId = vm.manuscriptId;
            QList<Chapter> list;
            for (const auto& c : projectModel->chapters()) {
                if (c.manuscriptId == msId) list.append(c);
            }
            std::sort(list.begin(), list.end(), [](const Chapter& a, const Chapter& b) {
                return a.order < b.order;
            });
            int idx = -1;
            for (int i = 0; i < list.size(); ++i) if (list.at(i).id == vm.chapterId) { idx = i; break; }
            if (idx < 0) return;
            const int next = idx + delta;
            if (next < 0 || next >= list.size()) return;
            EditorHost::ViewMode nm;
            nm.type = EditorHost::ChapterDoc;
            nm.manuscriptId = msId;
            nm.chapterId = list.at(next).id;
            editorHost->setViewMode(nm);
        } else if (vm.type == EditorHost::DrawerDoc) {
            QString drawerKey;
            const DrawerItem* current = projectModel->findDrawerItem(vm.itemId, &drawerKey);
            if (!current) return;
            const Drawer* d = projectModel->findDrawer(drawerKey);
            if (!d) return;
            // Mantém só items na mesma pasta do atual (consistente com a UI).
            QList<QString> ids;
            for (const auto& it : d->items) {
                if (it.folderId == current->folderId) ids.append(it.id);
            }
            int idx = ids.indexOf(vm.itemId);
            if (idx < 0) return;
            const int next = idx + delta;
            if (next < 0 || next >= ids.size()) return;
            EditorHost::ViewMode nm;
            nm.type = EditorHost::DrawerDoc;
            nm.itemId = ids.at(next);
            editorHost->setViewMode(nm);
        }
    };
    auto* nextDocShortcut = new QShortcut(QKeySequence(QStringLiteral("Shift+PgDown")), this);
    connect(nextDocShortcut, &QShortcut::activated, this, [navigateRelative]() { navigateRelative(+1); });
    auto* prevDocShortcut = new QShortcut(QKeySequence(QStringLiteral("Shift+PgUp")), this);
    connect(prevDocShortcut, &QShortcut::activated, this, [navigateRelative]() { navigateRelative(-1); });

    auto *container = new QWidget(this);
    container->setObjectName(QStringLiteral("editorContainer"));
    editorContainer = container;
    container->setStyleSheet(QStringLiteral("#editorContainer { background: %1; }").arg(Theme::appBackground()));

    // Background pintado atrás de tudo. Filho da janela (não do container) pra
    // cobrir TAMBÉM a área da toolbar no topo — assim, no modo focado, a imagem
    // do tema aparece no lugar das barras escondidas (sem faixa sólida).
    backgroundWidget = new BackgroundWidget(this);
    backgroundWidget->setGeometry(rect());
    backgroundWidget->lower();
    backgroundWidget->hide(); // só ativa quando o tema atual tem imagem
    // Vidro dos painéis: o desfoque parte deste fundo (ver PanelGlass.h).
    PanelGlass::setWindow(this, backgroundWidget);

    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(10);
    layout->addWidget(leftBar);

    // Drawer/Manuscript panels não entram no layout — flutuam ao lado da
    // LeftBar pra não empurrar o editor.
    drawerListPanel->setParent(container);
    manuscriptPanel->setParent(container);
    drawerListPanel->hide();
    manuscriptPanel->hide();
    // Gaveta do projeto (botão Informações): capa, nome, autor, gêneros,
    // sinopse, números e os livros — editável no lugar.
    projectDrawerPanel = new ProjectDrawerPanel(projectModel, container);
    connect(projectDrawerPanel, &ProjectDrawerPanel::panelClosed, this, [this]() { leftBar->clearSelection(); });
    // Movimento "Gaveta": saem de trás da LeftBar e voltam pra ela.
    PanelMotion::setBarOnRightProvider([this]() { return leftBar && leftBar->barSide() == Qt::RightEdge; });
    PanelMotion::installDrawer(drawerListPanel, [this]() { drawerListPanel->playIntro(); });
    PanelMotion::installDrawer(manuscriptPanel, [this]() { manuscriptPanel->playIntro(); });
    PanelMotion::installDrawer(projectDrawerPanel, [this]() {
        PanelMotion::autoCascade(projectDrawerPanel, PanelMotion::barOnRight() ? Qt::RightEdge : Qt::LeftEdge);
    });
    // Janelas que abrem ao usar algo (criar memória, marcador, evento…).
    PanelMotion::installGlobalWindowMotion();

    // Coluna do editor: [editor | scrollbar externo]. VariationBar é popup
    // flutuante (aberto pelo botão na TopToolbar), não entra nesse layout.
    auto* editorColumnWidget = new QWidget(this);
    editorColumn = editorColumnWidget;
    auto* editorColumnLayout = new QVBoxLayout(editorColumnWidget);
    editorColumnLayout->setContentsMargins(0, 0, 0, 0);
    editorColumnLayout->setSpacing(8);

    // Linha do editor + scrollbar externa (fora da "folha").
    auto* editorRow = new QWidget(editorColumnWidget);
    auto* editorRowLayout = new QHBoxLayout(editorRow);
    editorRowLayout->setContentsMargins(0, 0, 0, 0);
    editorRowLayout->setSpacing(6);

    // Esconde o scrollbar nativo — o externo cuida do scroll.
    editor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // Scrollbar flutuante: filho do container (não do editorRow) para que sua
    // altura seja travada na viewport, independente do comprimento da página.
    externalScrollBar = new QScrollBar(Qt::Vertical, container);
    externalScrollBar->setObjectName(QStringLiteral("externalEditorScroll"));
    // Espelha o estado da scrollbar interna do editor.
    auto* innerSb = editor->verticalScrollBar();
    externalScrollBar->setRange(innerSb->minimum(), innerSb->maximum());
    externalScrollBar->setPageStep(innerSb->pageStep());
    externalScrollBar->setSingleStep(innerSb->singleStep());
    externalScrollBar->setValue(innerSb->value());
    // rangeChanged dispara depois que o editor recalcula o layout do documento
    // (mudança de conteúdo, fonte, ou tamanho do widget). É o momento certo pra
    // re-sincronizar range E pageStep/singleStep — daí o thumb fica sempre
    // proporcional ao conteúdo real.
    connect(innerSb, &QAbstractSlider::rangeChanged, this, [this, innerSb]() {
        externalScrollBar->setRange(innerSb->minimum(), innerSb->maximum());
        externalScrollBar->setPageStep(innerSb->pageStep());
        externalScrollBar->setSingleStep(innerSb->singleStep());
    });
    connect(innerSb, &QAbstractSlider::valueChanged, externalScrollBar, &QScrollBar::setValue);
    connect(externalScrollBar, &QAbstractSlider::valueChanged, innerSb, &QScrollBar::setValue);

    // Drag da scrollbar: ativa a zona de nav só enquanto o handle está pressionado
    // na borda. Soltar o handle cancela o carregamento se ele ainda não disparou.
    connect(externalScrollBar, &QAbstractSlider::sliderPressed, this, [this]() {
        m_sliderHeld = true;
        if (m_autoNavCooldown) return;
        auto* sb = editor->verticalScrollBar();
        const int v = sb->value(), max = sb->maximum();
        if (max <= 0) return;
        const auto vm = editorHost->viewMode();
        if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) return;
        if (v == 0)   activateNavZone(-1, vm);
        if (v == max) activateNavZone( 1, vm);
    });
    connect(externalScrollBar, &QAbstractSlider::sliderReleased, this, [this]() {
        m_sliderHeld = false;
        if (m_autoNavDir != 0) deactivateNavZone();
    });

    // Navegação automática entre capítulos: ao chegar na extremidade do scroll
    // e permanecer por 1,5 s (wheel ou arrastar) vai pro capítulo anterior/seguinte.
    m_autoNavTimer = new QTimer(this);
    m_autoNavTimer->setSingleShot(true);
    m_autoNavTimer->setInterval(2000);
    connect(m_autoNavTimer, &QTimer::timeout, this, [this]() {
        const int dir = m_autoNavDir;
        deactivateNavZone();
        navigateAdjacentChapter(dir);
    });

    // Hint widget: barra de progresso + label flutuante ao lado do scroll.
    m_autoNavHint = new AutoNavHint(container);
    m_autoNavHint->hide();

    m_autoNavProgressTimer = new QTimer(this);
    m_autoNavProgressTimer->setInterval(16);
    connect(m_autoNavProgressTimer, &QTimer::timeout, this, [this]() {
        m_autoNavProgressMs += 16;
        if (m_autoNavHint)
            m_autoNavHint->setProgress(qMin(1.0f, m_autoNavProgressMs / 2000.0f));
    });

    // valueChanged: drag ativa a zona; wheel usa o caminho do eventFilter.
    // Aqui apenas cancelamos se o valor saiu da borda.
    connect(innerSb, &QAbstractSlider::valueChanged, this, [this, innerSb]() {
        if (m_autoNavCooldown) return;
        const int v   = innerSb->value();
        const int max = innerSb->maximum();
        if (m_sliderHeld) {
            // Drag: ativa/cancela conforme posição atual do handle
            if (max <= 0) { deactivateNavZone(); return; }
            const auto vm = editorHost->viewMode();
            if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) {
                deactivateNavZone(); return;
            }
            int dir = 0;
            if (v == 0)   dir = -1;
            if (v == max) dir = 1;
            if (dir != 0) activateNavZone(dir, vm);
            else          deactivateNavZone();
        } else if (m_autoNavDir != 0) {
            // Sem drag: cancela zona ativa se o valor saiu da borda esperada
            const bool atEdge = (m_autoNavDir < 0 && v == 0) || (m_autoNavDir > 0 && v == max);
            if (!atEdge) deactivateNavZone();
        }
    });

    // A faixa de titulo e a pagina moram na MESMA coluna vertical. E isso, e nao
    // um alinhamento ou uma sincronia de largura, que garante que as duas
    // comecem no mesmo x e tenham exatamente a mesma largura: tentar acertar
    // isso por fora errou tres vezes seguidas, porque a coluna externa e mais
    // larga que a pagina (reserva o espaco da scrollbar externa) e o
    // QWidgetItem centraliza item sem flag de alinhamento.
    //
    // O pageStack nao precisa de largura propria: um QVBoxLayout tem largura
    // maxima igual a menor das maximas dos filhos, e o editor tem largura FIXA
    // (EditorLayout::pageWidth) — entao o stack inteiro fica travado no tamanho
    // da pagina, e a faixa preenche essa largura sozinha.
    auto* pageStack = new QWidget(editorRow);
    // Fixed na horizontal e obrigatorio, nao gosto: o QVBoxLayout ate limita a
    // largura ao menor maximo dos filhos (a pagina), mas isso NAO vira o
    // maximumSize do widget. Com a politica padrao (Preferred, que tem
    // GrowFlag), qSmartMaxSize deixa o stack esticar dentro do editorRow — o
    // editor fica travado em pageWidth e so a faixa acompanha o estiramento,
    // sobrando pra fora da folha. Fixed faz o maximo virar o sizeHint, que e a
    // largura da pagina.
    pageStack->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    auto* pageStackLayout = new QVBoxLayout(pageStack);
    pageStackLayout->setContentsMargins(0, 0, 0, 0);
    // Zero: a faixa pinta o mesmo fundo da folha pra parecer o topo da pagina,
    // e qualquer folga abriria uma emenda com o fundo do app no meio.
    pageStackLayout->setSpacing(0);
    // O halo da página (positionPageGlow) mede a folha por aqui: quando o
    // layout termina de assentar o pageStack, ele precisa ser refeito.
    pageStack->installEventFilter(this);

    // Faixa de titulo (ver DocHeaderBar) — o unico lugar onde o documento em
    // edicao aparece, nos DOIS modos de barra. A topbar horizontal ja mostrou
    // isso no meio dela, mas aquilo dependia de espaco reservado entre grupos
    // especificos: parou de fazer sentido quando os grupos viraram arrastaveis.
    docHeader = new DocHeaderBar(pageStack);
    pageStackLayout->addWidget(docHeader);
    // Voltar/Avançar: as setinhas no canto da faixa acompanham o histórico do editor
    connect(docHeader, &DocHeaderBar::navBackRequested, this, [this]() { if (editorHost) editorHost->goBack(); });
    connect(docHeader, &DocHeaderBar::navForwardRequested, this, [this]() { if (editorHost) editorHost->goForward(); });
    connect(editorHost, &EditorHost::historyChanged, docHeader, [this]() {
        docHeader->setNavState(editorHost->canGoBack(), editorHost->canGoForward());
    });
    // a faixa do título é o topo da mesma folha: o fundo passa por trás dela
    // (ela fica logo acima do editor, então o y do editor é o dela menos a altura)
    connect(docHeader, &DocHeaderBar::presenceClicked, this, &MainWindow::onPresenceClicked);
    docHeader->underlay = [this](QPainter& p, const QRect& clip) {
        const QList<PageBg::Region> regions = pageBackgroundRegions();
        if (regions.isEmpty()) return;
        const int h = docHeader->height();
        p.translate(0, h);
        PageBg::paint(p, editor->size(), editor->viewport()->y() - editor->verticalScrollBar()->value(), regions,
                      clip.translated(0, -h));
    };
    // Grupo do documento de gaveta aberto: ver e trocar sem sair do editor
    // (os territórios do mapa são grupos; o doc aparece no território no Explorar)
    m_docGroup = new GroupPicker(projectModel, docHeader, /*popup=*/true);
    docHeader->setGroupTag(m_docGroup->tag());
    m_docGroup->changed = [this]() { if (docHeader) docHeader->refreshGroupTag(); };
    m_docGroup->picked = [this](const QString& gid) {
        if (!editorHost || editorHost->viewMode().type != EditorHost::DrawerDoc) return;
        projectModel->setDrawerItemGroup(editorHost->viewMode().itemId, gid);
    };
    // Tags livres do doc de gaveta aberto: ver e trocar sem sair do editor (o Explorar do mapa filtra por elas)
    m_docTags = new DocTagsPicker(docHeader);
    docHeader->setTagsTag(m_docTags->tag());
    m_docTags->changed = [this]() { if (docHeader) docHeader->refreshGroupTag(); };
    m_docTags->picked = [this](const QStringList& tags) {
        if (!editorHost || editorHost->viewMode().type != EditorHost::DrawerDoc) return;
        projectModel->setDrawerItemTags(editorHost->viewMode().itemId, tags);
    };
    // Narrador do capítulo aberto: ver e trocar sem abrir a gaveta (POV à vista).
    // A lista segue o menu "Narrador" da gaveta: sugerido no topo, depois o elenco.
    m_docPov = new PovPicker(docHeader);
    docHeader->setPovTag(m_docPov->tag());
    m_docPov->changed = [this]() { if (docHeader) docHeader->refreshGroupTag(); };
    m_docPov->options = [this]() {
        if (!editorHost) return QList<PovPicker::Option>();
        const auto vm = headerViewMode();
        return povOptionsFor(vm.manuscriptId, vm.chapterId);
    };
    m_docPov->picked = [this](const QString& elementId) {
        if (!editorHost) return;
        const auto vm = headerViewMode();
        if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) return;
        projectModel->updateChapterPov(vm.chapterId, elementId);
    };
    // Guia do roteiro (elemento da linha + pra onde as teclas levam).
    connect(editor, &QTextEdit::cursorPositionChanged, this, &MainWindow::updateScreenplayGuide);
    connect(editor, &SpellEditor::screenplayElementChanged, this, &MainWindow::updateScreenplayGuide);
    connect(docHeader, &DocHeaderBar::sceneVarRequested, this, [this]() {
        if (!docHeader || !variationBar) return;
        // Qt::TopEdge (e nao o lado da barra): a faixa fica no topo do editor,
        // entao o popup tem que crescer pra BAIXO a partir dela.
        variationBar->toggleNear(docHeader->sceneVarButtonGlobalRect(), Qt::TopEdge);
    });
    // Duplo clique na foto do personagem/cenário: mesmo fluxo da ficha
    // (escolher + recortar). O ElementsStore avisa o cabeçalho sozinho via
    // changed(); a ficha, se estiver aberta, não escuta o store e é
    // atualizada na mão.
    // Duplo clique no título do capítulo (também na cena, onde o título é o
    // capítulo dela): a folha de Editar capítulo, com o "Quem narra".
    connect(docHeader, &DocHeaderBar::titleDoubleClicked, this, [this]() {
        if (!editorHost) return;
        const auto vm = headerViewMode();
        if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc) editChapterDetails(vm.chapterId);
    });
    connect(docHeader, &DocHeaderBar::titleMenuRequested, this, &MainWindow::showChapterOpeningMenu);
    connect(docHeader, &DocHeaderBar::sheetMenuRequested, this, [this]() {
        if (characterSheetPanel && characterSheetPanel->isVisible())
            characterSheetPanel->openMenu(docHeader->sheetMenuGlobalRect());
    });
    connect(docHeader, &DocHeaderBar::avatarChangeRequested, this, [this]() {
        if (!editorHost || !elementsStore) return;
        const auto vm = editorHost->viewMode();
        if (vm.type != EditorHost::DrawerDoc) return;
        const DrawerItem* it = projectModel->findDrawerItem(vm.itemId);
        if (!it || it->elementId.isEmpty()) return;
        const QString elementId = it->elementId;
        const Element* before = elementsStore->findElement(elementId);
        const QString dataUrl = ImageCropDialog::pickAndCropImage(this, before ? before->type : QString());
        if (dataUrl.isEmpty()) return;
        const Element* el = elementsStore->findElement(elementId);
        if (!el) return;
        Element copy = *el;
        copy.image = dataUrl;
        elementsStore->updateElement(elementId, copy);
        if (characterSheetPanel) characterSheetPanel->refreshPhoto();
    });
    // Aviso do Granna no cabeçalho: quem disse a fala que acabou de terminar,
    // e "Quem disse?" no clique (ver GrannaNotifier).
    {
        GrannaNotifier::Deps deps;
        deps.editor = editor;
        deps.host = editorHost;
        deps.model = projectModel;
        deps.elements = elementsStore;
        deps.dialogues = dialogueStore;
        deps.header = docHeader;
        deps.enabled = [this]() { return m_dialogueDetectionEnabled; };
        deps.scanNow = [this]() {
            if (dialogueDetectionTimer) dialogueDetectionTimer->stop();
            detectDialoguesInEditor();
        };
        grannaNotifier = new GrannaNotifier(deps, this);
        connect(editorHost, &EditorHost::viewModeChanged, grannaNotifier, &GrannaNotifier::reset);
        connect(editorHost, &EditorHost::contentLoaded, grannaNotifier, &GrannaNotifier::reset);
    }

    pageStackLayout->addWidget(editor, /*stretch=*/1);
    editorRowLayout->addWidget(pageStack, /*stretch=*/1);
    // externalScrollBar não entra no layout — é posicionado como overlay flutuante
    // por positionExternalScrollBar(), chamado em resizeEvent e positionSidePanels.

    editorColumnLayout->addWidget(editorRow, /*stretch=*/1);

    // Envelopa o editorColumn numa QScrollArea: garante centralização robusta
    // mesmo quando a página é mais larga que a janela (e nesse caso aparece
    // scroll horizontal em vez de empurrar a UI).
    editorScroll = new QScrollArea(container);
    editorScroll->setObjectName(QStringLiteral("editorScroll"));
    editorScroll->setWidget(editorColumnWidget);
    editorScroll->setWidgetResizable(false);
    // VCenter pra que, com comprimento fixo, a folha fique centrada na vertical
    // e a imagem de fundo apareça acima/abaixo. No modo "Automático" a coluna
    // tem a altura da viewport, então centralizar não muda nada.
    editorScroll->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    editorScroll->setFrameShape(QFrame::NoFrame);
    editorScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    editorScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    editorScroll->viewport()->setAutoFillBackground(false);
    editorScroll->setStyleSheet(QStringLiteral("QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: transparent; }"));
    layout->addWidget(editorScroll, /*stretch=*/1);

    // Penina Typist: a máquina mora por cima da viewport e acompanha a
    // folha. Quando o carro anda, a folha anda junto: halo, vidro e barra de
    // rolagem vão atrás.
    m_typist = new TypistOverlay(editorScroll, editorColumnWidget, editor);
    // O som da máquina fora do tema (ligado no Som Imersivo).
    TypistSound::instance()->attachEditor(editor);
    m_typist->setSheetMovedCallback([this]() {
        positionPageGlow();
        positionExternalScrollBar();
    });
    m_typist->setShadowBottomCallback([this](int y) {
        if (backgroundWidget) backgroundWidget->setSheetShadowBottom(y);
    });
    // Temas de roteiro (15/12/2026): a frente da folha do tema especial (ScriptOverlay.h).
    m_scriptOverlay = new ScriptOverlay(editorScroll, editorColumnWidget, editor);
    m_scriptOverlay->setSheetMovedCallback([this]() {
        positionPageGlow();
        positionExternalScrollBar();
    });
    m_scriptOverlay->setShadowBottomCallback([this](int y) {
        if (backgroundWidget) backgroundWidget->setSheetShadowBottom(y);
    });
    // O tema de roteiro pediu pra esconder a barra de rolagem (a Luz de cabeceira rola pela haste).
    m_scriptOverlay->setScrollbarHiddenCallback([this](bool hidden) {
        m_scriptHidesScrollbar = hidden;
        if (!externalScrollBar) return;
        if (hidden) externalScrollBar->hide();
        else if (!(characterSheetPanel && characterSheetPanel->isVisible())) {
            externalScrollBar->show();
            positionExternalScrollBar();
        }
    });

    // Largura e margens internas — vêm do EditorLayout (global, QSettings).
    applyEditorLayout();

    // Posiciona a LeftBar no lado salvo. Aqui, e não junto do setBarSide lá em
    // cima: applyLeftBarSide() mexe no layout do editorContainer, que só existe
    // a partir deste ponto.
    applyLeftBarSide();

    // Modo focado salvo. Diferido: setReadMode() mede a viewport, e neste ponto
    // do construtor a janela ainda nao foi mostrada — medir agora leria
    // geometria de placeholder (o mesmo erro que ja custou caro em outros
    // pontos deste arquivo).
    if (QSettings().value(QStringLiteral("ui/readMode"), false).toBool()) {
        QTimer::singleShot(0, this, [this]() {
            if (toolbar) toolbar->setReadModeChecked(true);
            setReadMode(true);
        });
    }

    setCentralWidget(container);

    // Toolbar flutua sobre o centralWidget: posicionar e levantar depois do
    // setCentralWidget, senão o resize do central a empurra pra baixo.
    if (toolbarHolder) {
        layoutToolbarHolder();
        toolbarHolder->raise();
    }
    updateEditorContainerMargins();

    // Painéis laterais flutuantes: ficam acima do conteúdo, à direita da LeftBar.
    drawerListPanel->raise();
    manuscriptPanel->raise();
    positionSidePanels();

    // Painel flutuante de word count — bottom-left, ao lado da LeftBar.
    wordCountPanel = new WordCountPanel(wordCounter, editorHost, projectModel, container);
    connect(wordCountPanel, &WordCountPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("contador")); });
    wordCountPanel->raise();
    connect(wordCountPanel, &WordCountPanel::geometryChanged, this, &MainWindow::positionWordCountPanel);

    // Palavras do trecho selecionado (ideia do Pe, 21/11/2026): o contador
    // mostra a seleção enquanto ela existir. Espera o arrasto assentar 120 ms
    // pra não recontar a cada pixel num livro inteiro aberto.
    if (editor) {
        auto* selTimer = new QTimer(this);
        selTimer->setSingleShot(true);
        selTimer->setInterval(120);
        connect(selTimer, &QTimer::timeout, this, [this]() {
            if (!editor || !wordCountPanel) return;
            const QTextCursor c = editor->textCursor();
            wordCountPanel->setSelectionWords(c.hasSelection()
                ? WordCounter::countWordsInPlain(c.selectedText()) : 0);
        });
        connect(editor, &QTextEdit::selectionChanged, selTimer, [selTimer]() { selTimer->start(); });
    }

    // Abas dos documentos abertos (15/11/2026, Abas Lab): escondidas no canto de baixo, sobem com o mouse.
    docTabs = new DocTabs(container);
    docTabs->activate = [this](int i) { if (editorHost) editorHost->openDocAt(i); };
    docTabs->close = [this](int i) { if (editorHost) editorHost->closeDocAt(i); };
    docTabs->showHidden = [this](QPoint at) {
        // as mais antigas que não couberam: uma lista pra escolher
        if (!editorHost || !docTabs) return;
        const int hidden = docTabs->tabCount() - 6;
        if (hidden <= 0) return;
        QMenu menu(this);
        const auto docs = editorHost->openDocs();
        for (int i = 0; i < hidden && i < docs.size(); ++i) {
            QString title;
            const auto& vm = docs[i];
            if (vm.type == EditorHost::DrawerDoc) { if (const DrawerItem* it = projectModel->findDrawerItem(vm.itemId)) title = it->title; }
            else if (const Chapter* ch = projectModel->findChapter(vm.chapterId)) title = ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title;
            menu.addAction(title.isEmpty() ? tr("(item sem título)") : title, this, [this, i]() { editorHost->openDocAt(i); });
        }
        menu.exec(at - QPoint(0, menu.sizeHint().height() + 4));
    };
    docTabs->hide();
    connect(editorHost, &EditorHost::historyChanged, this, &MainWindow::refreshDocTabs);
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &MainWindow::refreshDocTabs);
    positionWordCountPanel();

    // Painel flutuante de Referência — drag/resize livres, geometria persistida em QSettings.
    refMenuPanel = new RefMenuPanel(projectModel, editorHost, docCache, elementsStore, container);
    connect(refMenuPanel, &RefMenuPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("referencia")); });
    refMenuPanel->setConstrutorStore(construtorStore);
    refMenuPanel->setTerritorioStore(territorioStore);
    refMenuPanel->setProjectRoot(projectRoot);
    refMenuPanel->setEditorFontFamily(currentFontFamily);
    refMenuPanel->raise();
    connect(refMenuPanel, &RefMenuPanel::geometryChanged, this, &MainWindow::positionWordCountPanel);
    // Entra pela borda direita, como o Pensário (fica melhor que cair da barra).
    PanelMotion::installFromEdge(refMenuPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(refMenuPanel, Qt::RightEdge); });
    connect(refMenuPanel, &RefMenuPanel::selectedKeyChanged, this, &MainWindow::updateDocCachePinnedKeys);
    connect(toolbar, &TopToolbar::refMenuToggleRequested, this, [this]() {
        updatePanelInsets();
        if (refMenuPanel) refMenuPanel->togglePanel();
    });

    // Pensário — painel auxiliar criativo. Fatia 1: agregador de comentários.
    pensarioPanel = new PensarioPanel(markerStore, projectModel, notesStore, container);
    connect(pensarioPanel, &PensarioPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("pensario")); });
    // Vidro: cada painel ganha a placa desfocada atrás da forma VISÍVEL dele —
    // na Referência e no contador a raiz é transparente (alças, aba), então a
    // placa vai na moldura/corpo, senão o vidro vazaria pelas margens.
    for (QWidget* w : std::initializer_list<QWidget*>{ toolbar, leftBar, drawerListPanel, manuscriptPanel,
                                                        projectDrawerPanel, pensarioPanel })
        PanelGlass::attach(w);
    if (auto* frame = refMenuPanel->findChild<QWidget*>(QStringLiteral("refFrame"))) PanelGlass::attach(frame);
    // A barra da direita não tinha vidro; com material de metal o fundo QSS dela fica transparente e a placa pinta.
    if (rightBar) PanelGlass::attach(rightBar);
    // A Luz de cabeceira na página inteira (17/12): as barras viram tinta sem caixa e os
    // painéis ganham o fundo escuro com a lâmpada do lado (LampChrome.h).
    for (QWidget* w : std::initializer_list<QWidget*>{ toolbar, leftBar, rightBar })
        LampChrome::markBare(w);
    // a barra de cima é a única que fica com a luzinha do mouse: as arandelas não chegam nela
    toolbar->setProperty("lampCursorKeeps", true);
    // a luzinha do mouse acende as bordas da folha (perto das barras) e os cantos do fundo
    if (m_scriptOverlay) LampChrome::addLightSurface(m_scriptOverlay, 2);
    LampChrome::addLightSurface(backgroundWidget, 0);
    // A zona do editor, onde ela não acende (a regra do Lab): da lâmpada até perto da barra do outro
    // lado, de logo abaixo da barra de cima até o pé da janela.
    LampChrome::setEditorZone([this]() -> QRect {
        if (!editor || !editor->isVisible()) return QRect();
        QWidget* vp = editor->viewport();
        const QRect t(vp->mapTo(this, QPoint(0, 0)), vp->size());
        int top = (toolbarHolder && toolbarHolder->isVisible()) ? toolbarHolder->geometry().bottom() + 16 : 64;
        // luz em cima: a haste fica logo abaixo do cabeçalho, que ganha a luz que vaza da lâmpada;
        // a do mouse também acende nele (19/12), então a zona começa no editor, embaixo dele
        if (LampChrome::look().side == QLatin1String("emcima"))
            top = qMax(top, editor->mapTo(this, QPoint(0, 0)).y());
        const int leftEdge = (leftBar && leftBar->isVisible()) ? leftBar->mapTo(this, QPoint(leftBar->width(), 0)).x() : 0;
        const int rightEdge = (rightBar && rightBar->isVisible()) ? rightBar->mapTo(this, QPoint(0, 0)).x() : width();
        const QString side = LampChrome::look().side;
        int l = t.left() - 85, r = t.right() + 85;
        if (side == QLatin1String("direita")) l = qMin(l, leftEdge + 128);
        else if (side != QLatin1String("emcima") && side != QLatin1String("embaixo")) r = qMax(r, rightEdge - 128);
        return QRect(mapToGlobal(QPoint(l, top)), mapToGlobal(QPoint(r, height())));
    });
    LampChrome::setTextColumn([this]() -> QRect {
        if (!editor || !editor->isVisible()) return QRect();
        QWidget* vp = editor->viewport();
        return QRect(vp->mapToGlobal(QPoint(0, 0)), vp->size());
    });
    for (QWidget* w : std::initializer_list<QWidget*>{ drawerListPanel, manuscriptPanel, projectDrawerPanel, pensarioPanel })
        LampChrome::markDrawer(w);
    // a Referência é janela solta: na Luz de cabeceira vira ficha escura com a arandela dela (B do Lab, 19/12)
    if (auto* frame = refMenuPanel->findChild<QWidget*>(QStringLiteral("refFrame"))) LampChrome::markOwnLamp(frame);
    for (QWidget* w : wordCountPanel->findChildren<QWidget*>()) {
        if (w->objectName() == QLatin1String("wcpBody") || w->objectName() == QLatin1String("wcpFullBody")
            || w->inherits("MiniCounterWidget"))
            LampChrome::markBare(w);
    }
    for (QWidget* w : wordCountPanel->findChildren<QWidget*>()) {
        if (w->objectName() == QLatin1String("wcpBody") || w->objectName() == QLatin1String("wcpFullBody")
            || w->inherits("MiniCounterWidget"))
            PanelGlass::attach(w);
    }
    pensarioPanel->setMapPinsStore(mapPinsStore);
    // Levar pro texto: nota, memória ou fala entra no cursor do editor.
    connect(pensarioPanel, &PensarioPanel::insertTextRequested, this, [this](const QString& text) {
        if (!editorHost || !editor || text.trimmed().isEmpty()) return;
        const auto t = editorHost->viewMode().type;
        if (t == EditorHost::Disabled) return;
        QTextCursor cur = editor->textCursor();
        cur.insertText(text);
        editor->setTextCursor(cur);
        editor->setFocus();
    });
    pensarioPanel->setElementsStore(elementsStore);
    pensarioPanel->setGlossaryStore(glossaryStore);
    pensarioPanel->setGlossaryIndex(glossaryIndex);
    pensarioPanel->setGlossaryPopup(glossaryAddPopup);
    pensarioPanel->setTopInset(chromeInset(Qt::TopEdge));
    pensarioPanel->setRightInset(chromeInset(Qt::RightEdge));
    pensarioPanel->raise();
    PanelMotion::installFromEdge(pensarioPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(pensarioPanel, Qt::RightEdge); });
    connect(pensarioPanel, &PensarioPanel::openMarkerRequested,
            this, &MainWindow::openMarkerInEditor);
    connect(pensarioPanel, &PensarioPanel::openMemoryInEditorRequested,
            this, &MainWindow::openMemoryInEditor);
    connect(pensarioPanel, &PensarioPanel::openMemoryInRefRequested, this,
            [this](const MemoriesStore::Memory& mem) {
        if (refMenuPanel) refMenuPanel->openMemoryInRef(mem);
    });
    connect(pensarioPanel, &PensarioPanel::openDialogueInEditorRequested,
            this, &MainWindow::openDialogueInEditor);
    connect(pensarioPanel, &PensarioPanel::editDialogueRequested, this,
            [this](DialogueStore::Dialogue dialogue, QString replacement) {
        // O campo inline ainda está terminando o FocusOut/tecla que confirmou
        // a edição. A escrita reescaneia e reconstrói o Pensário, portanto só
        // começa depois que esse evento acabou e seus widgets podem morrer com
        // segurança. — Mira
        QTimer::singleShot(0, this, [this, dialogue = std::move(dialogue),
                                     replacement = std::move(replacement)]() {
            editDialogueFromPensario(dialogue, replacement);
        });
    });
    connect(pensarioPanel, &PensarioPanel::rescanAllDialoguesRequested,
            this, &MainWindow::rescanAllChapterDialogues);
    connect(pensarioPanel, &PensarioPanel::extraSpeakerAssigned, this,
            [this](const QString& extraLabel, const QString& characterId) {
        // Depois do clique, fora do popup que acabou de fechar.
        QTimer::singleShot(0, this, [this, extraLabel, characterId]() { offerExtraAsAlias(extraLabel, characterId); });
    });
    connect(toolbar, &TopToolbar::pensarioToggleRequested, this, [this]() {
        updatePanelInsets();
        if (pensarioPanel) pensarioPanel->togglePanel();
    });

    statsPanel = new StatsPanel(projectModel, elementsStore, container);
    LampChrome::markDrawer(statsPanel);   // na Luz de cabeceira: sem caixa, acesa pela arandela (19/12)
    statsPanel->setDocCache(docCache);
    statsPanel->setDialogueStore(dialogueStore);
    statsPanel->setTerritorioStore(territorioStore);
    statsPanel->setWordCounter(wordCounter);
    statsPanel->setPresenceProvider(m_presenceProvider);
    connect(statsPanel, &StatsPanel::sceneOpenRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex, bool chapterHasScenes) {
        // como no painel do manuscrito: o capítulo inteiro, já na cena
        EditorHost::ViewMode vm;
        vm.type = EditorHost::ChapterDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
        if (editorHost->viewMode() != vm) editorHost->setViewMode(vm);
        if (chapterHasScenes) editorHost->focusScene(sceneIndex);
    });
    statsPanel->setTopInset(chromeInset(Qt::TopEdge));
    statsPanel->setRightInset(chromeInset(Qt::RightEdge));
    statsPanel->raise();
    PanelMotion::installFromEdge(statsPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(statsPanel, Qt::RightEdge); });
    connect(toolbar, &TopToolbar::statisticsRequested, this, [this]() {
        updatePanelInsets();
        if (statsPanel) statsPanel->togglePanel();
    });

    ganchosPanel = new GanchosPanel(projectModel, ganchoStore, container);
    LampChrome::markDrawer(ganchosPanel);   // na Luz de cabeceira: a lampadinha no topo, como o Pensário
    connect(ganchosPanel, &GanchosPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("ganchos")); });
    ganchosPanel->setTopInset(chromeInset(Qt::TopEdge));
    ganchosPanel->setRightInset(chromeInset(Qt::RightEdge));
    ganchosPanel->raise();
    PanelMotion::installFromEdge(ganchosPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(ganchosPanel, Qt::RightEdge); });
    connect(ganchosPanel, &GanchosPanel::openPassageRequested, this, &MainWindow::openGanchoPassage);
    connect(toolbar, &TopToolbar::ganchosToggleRequested, this, [this]() {
        updatePanelInsets();
        if (ganchosPanel) ganchosPanel->togglePanel();
    });

    // Trechos (23/12/2026): loja, balão e painel (MainWindowTrechos.cpp).
    setupTrechos(container);

    // Lembretes (20/12, Lab "Lembretes de novo", E): painel como os Ganchos, ancorado à direita;
    // na Luz de cabeceira, gaveta acesa pela arandela
    remindersPanel = new RemindersPanel(remindersStore, container);
    LampChrome::markDrawer(remindersPanel);
    remindersPanel->setTopInset(chromeInset(Qt::TopEdge));
    remindersPanel->setRightInset(chromeInset(Qt::RightEdge));
    remindersPanel->raise();
    PanelMotion::installFromEdge(remindersPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(remindersPanel, Qt::RightEdge); });
    // Prazo dos ganchos: confere ao trocar de capítulo (inclusive andando pelo
    // livro inteiro), ao criar ou reordenar capítulos e ao mudar um prazo.
    {
        auto* dueTimer = new QTimer(this);
        dueTimer->setSingleShot(true);
        dueTimer->setInterval(600);
        connect(dueTimer, &QTimer::timeout, this, &MainWindow::checkGanchoDeadlines);
        auto kick = [dueTimer]() { dueTimer->start(); };
        if (editorHost) {
            connect(editorHost, &EditorHost::viewModeChanged, this, kick);
            connect(editorHost, &EditorHost::scopeChanged, this, kick);
        }
        if (projectModel) connect(projectModel, &ProjectModel::chaptersChanged, this, kick);
        if (ganchoStore) connect(ganchoStore, &GanchoStore::changed, this, kick);
    }

    aiChatPanel = new AIChatPanel(projectModel, elementsStore, docCache, container); LampChrome::watchFullPanel(aiChatPanel);
    PanelMotion::installFromEdge(aiChatPanel, []() { return Qt::RightEdge; },
        [this]() { PanelMotion::autoCascade(aiChatPanel, Qt::RightEdge); });
    aiChatPanel->setTopInset(chromeInset(Qt::TopEdge));
    aiChatPanel->setRightInset(chromeInset(Qt::RightEdge));
    aiChatPanel->setMarkerStore(markerStore);
    aiChatPanel->setNotesStore(notesStore);
    aiChatPanel->setWordCounter(wordCounter);
    aiChatPanel->setDialogueStore(dialogueStore);
    aiChatPanel->setConstrutorStore(construtorStore);
    aiChatPanel->setGlossaryStore(glossaryStore);
    aiChatPanel->setMapPinsStore(mapPinsStore);
    aiChatPanel->setDocOpener([this](const QString& docKey) { openDocKeyInEditor(docKey); });
    aiChatPanel->setCurrentDocTitleProvider([this]() { return currentEditorDocTitle(); });
    aiChatPanel->setActiveEditorProvider([this]() -> QTextEdit* {
        return editorHost ? editorHost->editor() : nullptr;
    });
    connect(aiChatPanel, &AIChatPanel::characterImageUpdated, this, [this](const QString& itemId) {
        if (characterSheetPanel && characterSheetPanel->currentItemId() == itemId) {
            characterSheetPanel->refreshPhoto();
        }
    });
    // Coluna de projetos/conversas (modo janela): abrir uma conversa de
    // outro projeto oferece "Abrir esse projeto" — mesmo padrão de troca de
    // projeto usado pela Biblioteca (confirmDiscardOrSave + loadProjectFrom).
    connect(aiChatPanel, &AIChatPanel::openProjectRequested, this, [this](const QString& root) {
        if (!confirmDiscardOrSave()) return;
        QString err;
        if (!loadProjectFrom(root, &err)) {
            QMessageBox::warning(this, tr("Erro ao abrir"),
                tr("Não foi possível abrir o projeto:\n%1").arg(err));
        }
    });
    aiChatPanel->raise();
    connect(toolbar, &TopToolbar::miraToggleRequested, this, [this]() {
        if (aiChatPanel && AiGate::enabled()) aiChatPanel->togglePanel();
    });
    // Apagou a chave: a assistente some da interface, então o que estiver
    // aberto dela fecha junto (o resto se esconde sozinho, ver AiGate.h).
    connect(AiGate::instance(), &AiGate::enabledChanged, this, [this](bool on) {
        if (on) return;
        if (aiChatPanel && aiChatPanel->isPanelOpen()) aiChatPanel->closePanel();
        closeAISelectionChat();
    });

    // O botão Construtor da TopToolbar abre o Criador de Mundos (a
    // Enciclopédia), no modo em que foi usado por último: Lugares ou Sistemas.
    connect(toolbar, &TopToolbar::construtorToggleRequested, this, [this]() {
        // Criador de Mundos 3.0: o botão abre a janela nova. A antiga continua
        // abrindo pelos atalhos de dentro (mapa, menções) até os artigos virem.
        CriadorWindow* w = ensureCriadorWindow();
        if (rightBar) rightBar->watchPanel(RightBar::Construtor, w);
        w->show();
        w->raise();
        w->activateWindow();
    });

    // RightBar: cada botão dispara o mesmo sinal do botão da barra de cima, então
    // os dois caminhos fazem exatamente a mesma coisa.
    if (rightBar) {
        connect(rightBar, &RightBar::toolTriggered, this, [this](RightBar::Tool t) {
            if (!toolbar) return;
            switch (t) {
            case RightBar::Construtor: emit toolbar->construtorToggleRequested(); break;
            case RightBar::Reference:  emit toolbar->refMenuToggleRequested(); break;
            case RightBar::Pensario:   emit toolbar->pensarioToggleRequested(); break;
            case RightBar::Reminders:  emit toolbar->reminderRequested(); break;
            case RightBar::Statistics: emit toolbar->statisticsRequested(); break;
            case RightBar::Assistant:  emit toolbar->miraToggleRequested(); break;
            case RightBar::Ganchos:    emit toolbar->ganchosToggleRequested(); break;
            case RightBar::Trechos:    emit toolbar->trechosToggleRequested(); break;
            }
        });
        rightBar->isToolOpen = [this](RightBar::Tool t) -> bool {
            switch (t) {
            case RightBar::Construtor: return territorioWindow && territorioWindow->isVisible();
            case RightBar::Reference:  return refMenuPanel && refMenuPanel->isVisible();
            case RightBar::Pensario:   return pensarioPanel && pensarioPanel->isPanelOpen();
            case RightBar::Reminders:  return remindersPanel && remindersPanel->isVisible();
            case RightBar::Statistics: return statsPanel && statsPanel->isPanelOpen();
            case RightBar::Assistant:  return aiChatPanel && aiChatPanel->isPanelOpen();
            case RightBar::Ganchos:    return ganchosPanel && ganchosPanel->isPanelOpen();
            case RightBar::Trechos:    return trechosPanel && trechosPanel->isPanelOpen();
            }
            return false;
        };
        rightBar->watchPanel(RightBar::Reference, refMenuPanel);
        rightBar->watchPanel(RightBar::Pensario, pensarioPanel);
        rightBar->watchPanel(RightBar::Reminders, remindersPanel);
        rightBar->watchPanel(RightBar::Statistics, statsPanel);
        rightBar->watchPanel(RightBar::Assistant, aiChatPanel);
        rightBar->watchPanel(RightBar::Ganchos, ganchosPanel);
        rightBar->watchPanel(RightBar::Trechos, trechosPanel);
        if (remindersStore) rightBar->setReminderBadge(remindersStore->hasActive());
    }
    if (markerStore) {
        connect(markerStore, &MarkerStore::markersChanged, this, [this](const QString&) {
            if (pensarioPanel && pensarioPanel->isPanelOpen()) {
                pensarioPanel->refresh();
            } else if (toolbar) {
                toolbar->pulsePensarioBadge();
                if (rightBar) rightBar->pulsePensarioBadge();
            }
        });
    }

    // FindBar (Ctrl+F) — busca no doc em edição.
    findBar = new FindBar(container);
    findBar->attachTo(editor);
    connect(findBar, &FindBar::selectionsChanged, this, [this]() {
        setEditorSelectionsLayer(QStringLiteral("find"), findBar->findSelections());
    });
    connect(findBar, &FindBar::closed, this, [this]() {
        if (editor) editor->setFocus();
    });
    connect(findBar, &FindBar::countChanged, this, [this](int active, int total) {
        if (toolbar) toolbar->setInlineFindCount(active, total);
    });

    // GlobalSearchPanel (Ctrl+Shift+F) — busca no projeto inteiro.
    globalSearchPanel = new GlobalSearchPanel(projectModel, docCache, projectRoot, container); LampChrome::watchFullPanel(globalSearchPanel);
    // Busca por tag (#guerra): tudo que tem tag no projeto, e como abrir cada um.
    globalSearchPanel->tagEntries = [this]() {
        QVector<GlobalSearchPanel::TagEntry> out;
        if (projectModel)
            for (const Drawer& d : projectModel->drawers())
                for (const DrawerItem& it : d.items) {
                    if (it.tags.isEmpty()) continue;
                    const QString itemId = it.id;
                    out.append({ it.title.isEmpty() ? tr("Documento") : it.title, d.title, it.tags, [this, itemId]() {
                        EditorHost::ViewMode vm;
                        vm.type = EditorHost::DrawerDoc;
                        vm.itemId = itemId;
                        if (editorHost) editorHost->setViewMode(vm);
                    } });
                }
        const QString criador = tr("Criador de Mundos");
        auto openPlace = [this](const QString& placeId, const QString& nodeId) { openCriadorPlace(placeId, nodeId); };
        auto openSystem = [this](const QString& systemId, const QString& nodeId) { openCriadorSystem(systemId, nodeId); };
        if (territorioStore)
            for (const auto& tr0 : territorioStore->territorios()) {
                const QString pid = tr0.id;
                if (!tr0.tags.isEmpty())
                    out.append({ tr0.name, tr("Lugar · %1").arg(criador), tr0.tags, [openPlace, pid]() { openPlace(pid, QString()); } });
                std::function<void(const QList<TerritorioStore::Node>&)> walk = [&](const QList<TerritorioStore::Node>& nodes) {
                    for (const auto& n : nodes) {
                        if (!n.tags.isEmpty()) {
                            const QString nid = n.id;
                            out.append({ n.name, QStringLiteral("%1 · %2").arg(tr0.name, criador), n.tags, [openPlace, pid, nid]() { openPlace(pid, nid); } });
                        }
                        walk(n.children);
                    }
                };
                walk(tr0.nodes);
            }
        if (construtorStore)
            for (const auto& s : construtorStore->systems()) {
                const QString sid = s.id;
                if (!s.tags.isEmpty())
                    out.append({ s.name, tr("Sistema · %1").arg(criador), s.tags, [openSystem, sid]() { openSystem(sid, QString()); } });
                std::function<void(const QList<ConstrutorStore::Node>&)> walk = [&](const QList<ConstrutorStore::Node>& nodes) {
                    for (const auto& n : nodes) {
                        if (!n.tags.isEmpty()) {
                            const QString nid = n.id;
                            out.append({ n.name, QStringLiteral("%1 · %2").arg(s.name, criador), n.tags, [openSystem, sid, nid]() { openSystem(sid, nid); } });
                        }
                        walk(n.children);
                    }
                };
                walk(s.nodes);
            }
        if (memoriesStore)
            for (const auto& m : memoriesStore->memories()) {
                if (m.tags.isEmpty()) continue;
                QString title = m.name.trimmed();
                if (title.isEmpty()) title = m.text.simplified().left(60);
                const MemoriesStore::Memory mem = m;
                out.append({ title, tr("Memória · Pensário"), m.tags, [this, mem]() { openMemoryInEditor(mem); } });
            }
        return out;
    };
    connect(globalSearchPanel, &GlobalSearchPanel::openRequested, this,
            [this](EditorHost::ViewMode vm, QString query) {
        // Fichas são DrawerDoc — o handler de viewModeChanged mostra o painel.
        // Livro inteiro aberto com o capítulo dentro: rola até ele em vez de sair do livro.
        if (editorHost) {
            const bool inBook = editorHost->isBook()
                && (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc)
                && editorHost->viewMode().manuscriptId == vm.manuscriptId
                && editorHost->scrollToChapter(vm.chapterId, vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1);
            if (!inBook) editorHost->setViewMode(vm);
        }
        // Veio do campo da barra de cima: ele mesmo passa a buscar no documento
        // aberto (desmarca o "Livro inteiro"), com as ocorrências na folha.
        if (toolbar && toolbar->inlineFindOpen()) {
            QTimer::singleShot(60, this, [this]() {
                if (toolbar && toolbar->inlineFindOpen()) toolbar->setInlineFindWholeBook(false);
            });
            return;
        }
        // Após carregar, dispara FindBar com a query pra mostrar onde está.
        if (!query.isEmpty() && findBar) {
            QTimer::singleShot(60, this, [this, query]() {
                if (!findBar) return;
                findBar->openBar();
                // Reabrir já chamou refreshMatches sem query; refletir a query
                // injetando via QLineEdit é o caminho — mas como o input do
                // FindBar é privado, faz-se via openBar+findChild:
                if (auto* in = findBar->findChild<QLineEdit*>(QStringLiteral("findBarInput"))) {
                    in->setText(query);
                }
            });
        }
    });

    // Atalhos das 3 buscas.
    auto* findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        // Com a ficha aberta, Ctrl+F busca dentro dos campos dela.
        if (characterSheetPanel && characterSheetPanel->isVisible()) {
            characterSheetPanel->openFind();
            return;
        }
        // Faixa de uma linha: o campo da própria barra.
        if (toolbar && toolbar->openInlineFind(false)) return;
        if (!findBar) return;
        positionFindBar();
        findBar->openBar();
    });
    auto* globalSearchShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F")), this);
    connect(globalSearchShortcut, &QShortcut::activated, this, [this]() {
        if (toolbar && toolbar->openInlineFind(true)) return;
        if (!globalSearchPanel) return;
        positionGlobalSearchPanel();
        globalSearchPanel->openPanel();
    });
    // Botão de busca da TopToolbar — emitia searchRequested mas nada escutava;
    // só o atalho Ctrl+Shift+F acima funcionava. Mesma ação dos dois agora.
    connect(toolbar, &TopToolbar::searchRequested, this, [this]() {
        if (!globalSearchPanel) return;
        positionGlobalSearchPanel();
        globalSearchPanel->openPanel();
    });
    // Campo de busca da barra de cima (19/11/2026, ideia do Pe): no documento,
    // a busca do FindBar (escondido); com "Livro inteiro", a do projeto,
    // pendurada embaixo do campo.
    connect(toolbar, &TopToolbar::inlineFindChanged, this, [this](const QString& text, bool wholeBook) {
        if (findBar && findBar->isVisible()) findBar->hide();   // a caixinha flutuante sai de cena
        if (wholeBook) {
            if (findBar) findBar->setQuery(QString());
            if (!globalSearchPanel) return;
            globalSearchPanel->setAttached(true);
            globalSearchPanel->setQuery(text);
            globalSearchPanel->show();
            positionGlobalSearchPanel();
        } else {
            if (globalSearchPanel && globalSearchPanel->isAttached()) globalSearchPanel->closePanel();
            if (findBar) findBar->setQuery(text);
        }
    });
    connect(toolbar, &TopToolbar::inlineFindStep, this, [this](int dir) {
        if (findBar) findBar->stepMatch(dir);
    });
    connect(toolbar, &TopToolbar::inlineFindNavKey, this, [this](int key) {
        if (globalSearchPanel && globalSearchPanel->isAttached() && globalSearchPanel->isVisible())
            globalSearchPanel->navKey(key);
    });
    connect(toolbar, &TopToolbar::inlineFindClosed, this, [this]() {
        if (findBar) findBar->setQuery(QString());
        if (globalSearchPanel && globalSearchPanel->isAttached()) {
            globalSearchPanel->closePanel();
            globalSearchPanel->setAttached(false);
        }
        if (editor) editor->setFocus();
    });
    toolbar->setInlineFindCompanion(globalSearchPanel);
    connect(globalSearchPanel, &GlobalSearchPanel::queryEdited, this, [this](const QString& q) {
        if (toolbar) toolbar->setInlineFindText(q);
    });
    auto* refSearchShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+F")), this);
    connect(refSearchShortcut, &QShortcut::activated, this, [this]() {
        if (refMenuPanel) refMenuPanel->openSearch();
    });
    auto* refPreviewFindShortcut = new QShortcut(QKeySequence(QStringLiteral("Alt+F")), this);
    connect(refPreviewFindShortcut, &QShortcut::activated, this, [this]() {
        if (refMenuPanel) refMenuPanel->openPreviewFind();
    });

    // Atalhos dos painéis principais (F2-F7, F12).
    auto* whiteboardShortcut = new QShortcut(QKeySequence(Qt::Key_F2), this);
    connect(whiteboardShortcut, &QShortcut::activated, this, [this]() {
        if (leftBar) leftBar->fixedActionTriggered(LeftBar::Whiteboard);
    });
    auto* timelineShortcut = new QShortcut(QKeySequence(Qt::Key_F3), this);
    connect(timelineShortcut, &QShortcut::activated, this, [this]() {
        if (leftBar) leftBar->fixedActionTriggered(LeftBar::Timeline);
    });
    auto* pensarioShortcut = new QShortcut(QKeySequence(Qt::Key_F4), this);
    connect(pensarioShortcut, &QShortcut::activated, this, [this]() {
        updatePanelInsets();
        if (pensarioPanel) pensarioPanel->togglePanel();
    });
    auto* mapShortcut = new QShortcut(QKeySequence(QStringLiteral("Shift+F4")), this);
    connect(mapShortcut, &QShortcut::activated, this, [this]() {
        if (pensarioPanel) pensarioPanel->openMap();
    });
    auto* groupsShortcut = new QShortcut(QKeySequence(Qt::Key_F5), this);
    connect(groupsShortcut, &QShortcut::activated, this, [this]() {
        if (leftBar) leftBar->fixedActionTriggered(LeftBar::Groups);
    });
    auto* refMenuShortcut = new QShortcut(QKeySequence(Qt::Key_F6), this);
    connect(refMenuShortcut, &QShortcut::activated, this, [this]() {
        updatePanelInsets();
        if (refMenuPanel) refMenuPanel->togglePanel();
    });
    auto* remindersShortcut = new QShortcut(QKeySequence(Qt::Key_F7), this);
    connect(remindersShortcut, &QShortcut::activated, this, [this]() {
        updatePanelInsets();
        if (remindersPanel) remindersPanel->togglePanel();
    });
    auto* homeShortcut = new QShortcut(QKeySequence(Qt::Key_F12), this);
    connect(homeShortcut, &QShortcut::activated, this, [this]() {
        openMainMenu();
    });
    auto* miraShortcut = new QShortcut(QKeySequence(Qt::Key_F9), this);
    connect(miraShortcut, &QShortcut::activated, this, [this]() {
        if (aiChatPanel && AiGate::enabled()) aiChatPanel->togglePanel();
    });
    setupMesa();   // F10 e o puxão da barra
    auto* readerPreviewShortcut = new QShortcut(QKeySequence(Qt::Key_F8), this);
    connect(readerPreviewShortcut, &QShortcut::activated, this, [this]() { openReaderPreview(QString()); });

    connect(leftBar, &LeftBar::drawerSelected, this, [this](const QString& key) {
        manuscriptPanel->closePanel();
        if (projectDrawerPanel && projectDrawerPanel->isPanelOpen()) projectDrawerPanel->hide();
        if (drawerListPanel->isPanelOpen() && drawerListPanel->currentDrawerKey() == key) {
            drawerListPanel->closePanel();
            leftBar->clearSelection();
        } else {
            drawerListPanel->openDrawer(key);
            refreshDrawerSceneStrip();
            positionSidePanels();
            drawerListPanel->raise();
            leftBar->setActiveDrawer(key);
        }
    });
    // Estilos da LeftBar (14/11/2026): a árvore da Barra com nomes abre o item
    // como o painel da gaveta abriria; a largura mexe nos painéis ao lado.
    connect(leftBar, &LeftBar::drawerItemActivated, this, [this](const QString& /*drawerKey*/, const QString& itemId) {
        EditorHost::ViewMode vm;
        vm.type = EditorHost::DrawerDoc;
        vm.itemId = itemId;
        editorHost->setViewMode(vm);
    });
    connect(leftBar, &LeftBar::widthChanged, this, [this]() {
        positionSidePanels();
        positionWordCountPanel();
    });
    connect(leftBar, &LeftBar::barStyleChanged, this, [this](LeftBar::BarStyle st) {
        drawerListPanel->setHeaderTint(st == LeftBar::BarStyle::Colors);
        if (settingsPanel) settingsPanel->setLeftBarLook(int(st), int(leftBar->barLength()));
        refreshLeftBarScene();
    });
    connect(leftBar, &LeftBar::barLengthChanged, this, [this](LeftBar::BarLength ln) {
        if (settingsPanel) settingsPanel->setLeftBarLook(int(leftBar->barStyle()), int(ln));
        positionSidePanels();
    });
    drawerListPanel->setHeaderTint(leftBar->barStyle() == LeftBar::BarStyle::Colors);
    connect(editorHost, &EditorHost::viewModeChanged, this, &MainWindow::refreshLeftBarScene);
    connect(editorHost, &EditorHost::scopeChanged, this, &MainWindow::refreshLeftBarScene);
    connect(elementsStore, &ElementsStore::changed, this, &MainWindow::refreshLeftBarScene);
    connect(projectModel, &ProjectModel::drawersChanged, this, &MainWindow::refreshLeftBarScene);
    refreshLeftBarScene();
    connect(leftBar, &LeftBar::fixedActionTriggered, this, [this](LeftBar::FixedAction action) {
        if (action == LeftBar::Manuscripts) {
            drawerListPanel->closePanel();
            if (projectDrawerPanel && projectDrawerPanel->isPanelOpen()) projectDrawerPanel->hide();
            if (manuscriptPanel->isPanelOpen()) {
                manuscriptPanel->closePanel();
                leftBar->clearSelection();
            } else {
                manuscriptPanel->open();
                positionSidePanels();
                manuscriptPanel->raise();
                leftBar->setActiveFixedAction(LeftBar::Manuscripts);
            }
        } else if (action == LeftBar::Info) {
            // Gaveta do projeto: uma gaveta por vez, como as outras.
            drawerListPanel->closePanel();
            manuscriptPanel->closePanel();
            if (projectDrawerPanel->isPanelOpen()) {
                projectDrawerPanel->closePanel();
                leftBar->clearSelection();
                return;
            }
            projectDrawerPanel->setWordCounter(wordCounter);
            projectDrawerPanel->open();
            positionSidePanels();
            projectDrawerPanel->raise();
            leftBar->setActiveFixedAction(LeftBar::Info);
        } else if (action == LeftBar::Whiteboard) {
            ensureLousaPanel();
            if (lousaPanel->isVisible()) {
                lousaPanel->hide();
                leftBar->clearSelection();
            } else {
                auto showLousa = [this]() {
                    lousaPanel->show();
                    lousaPanel->raise();
                    lousaPanel->activateWindow();
                    leftBar->setActiveFixedAction(LeftBar::Whiteboard);
                    // Primeira vez que a Lousa abre: as dicas dela, depois de ela assentar.
                    if (toolTipsDue(QStringLiteral("lousa")))
                        QTimer::singleShot(450, lousaPanel, [this]() {
                            if (lousaPanel && lousaPanel->isVisible() && toolTipsDue(QStringLiteral("lousa")))
                                lousaPanel->startTips();
                        });
                };
                const QVector<LousaBoardMeta> boards = lousaPanel->boardList();
                if (boards.size() > 1) {
                    // Mais de uma lousa no projeto: escolhe pela miniatura
                    // em vez de ir direto pra última usada.
                    const QString id = lousaPanel->pickBoard(this, QCursor::pos());
                    if (id.isEmpty()) {
                        leftBar->clearSelection();
                    } else {
                        lousaPanel->switchToBoard(id);
                        showLousa();
                    }
                } else {
                    showLousa();
                }
            }
        } else if (action == LeftBar::WorldMap) {
            CrashLogger::log("cartoPanelToggle");
            if (cartoPanel && cartoPanel->isVisible()) {
                cartoPanel->hide();
                leftBar->clearSelection();
            } else {
                showCartoPanel();
            }
        } else if (action == LeftBar::Timeline) {
            CrashLogger::log("timelinePanelToggle");
            ensureTimelinePanel();
            if (timelinePanel->isVisible()) {
                timelinePanel->hide();
                leftBar->clearSelection();
            } else {
                timelinePanel->show();
                timelinePanel->raise();
                timelinePanel->activateWindow();
                leftBar->setActiveFixedAction(LeftBar::Timeline);
            }
        } else if (action == LeftBar::Outline) {
            CrashLogger::log("outlinePanelToggle");
            ensureOutlinePanel();
            if (outlinePanel->isVisible()) {
                outlinePanel->hide();
                leftBar->clearSelection();
            } else {
                outlinePanel->show();
                outlinePanel->raise();
                outlinePanel->activateWindow();
                leftBar->setActiveFixedAction(LeftBar::Outline);
            }
        } else if (action == LeftBar::Groups) {
            if (!groupsPanel) {
                groupsPanel = new GroupsPanel(projectModel, this); LampChrome::watchFullPanel(groupsPanel);
                connect(groupsPanel, &GroupsPanel::closeRequested, this, [this]() {
                    if (groupsPanel) groupsPanel->hide();
                    leftBar->clearSelection();
                });
                connect(groupsPanel, &GroupsPanel::itemActivated, this,
                        [this](const QString& /*drawerKey*/, const QString& itemId) {
                    EditorHost::ViewMode vm;
                    vm.type   = EditorHost::DrawerDoc;
                    vm.itemId = itemId;
                    editorHost->setViewMode(vm);
                });
            }
            if (groupsPanel->isVisible()) {
                groupsPanel->hide();
                leftBar->clearSelection();
            } else {
                const QToolButton* btn = leftBar->fixedButton(LeftBar::Groups);
                const QRect anchor = btn
                    ? QRect(btn->mapToGlobal(QPoint(0, 0)), btn->size())
                    : QRect(mapToGlobal(QPoint(60, 200)), QSize(1, 1));
                groupsPanel->showNear(anchor);
                leftBar->setActiveFixedAction(LeftBar::Groups);
            }
        }
    });

    // Hover preview no botão Info da LeftBar (read-only). Igual Mira 1.
    if (auto* infoBtn = leftBar->fixedButton(LeftBar::Info)) {
        projectInfoHover = new ProjectInfoHover(projectModel, nullptr);
        // refreshFromModel() já roda do zero a cada presentNear(), então o
        // conteúdo fica correto sem isso — mas se o popup ficar visível
        // durante uma troca de manuscrito feita em outro painel, esconde em
        // vez de mostrar dado desatualizado (evita reposicionar sem âncora).
        connect(projectModel, &ProjectModel::activeManuscriptChanged, this, [this]() {
            if (projectInfoHover && projectInfoHover->isVisible()) projectInfoHover->hide();
        });
        projectInfoHoverOpenTimer = new QTimer(this);
        projectInfoHoverOpenTimer->setSingleShot(true);
        projectInfoHoverOpenTimer->setInterval(350);
        projectInfoHoverCloseTimer = new QTimer(this);
        projectInfoHoverCloseTimer->setSingleShot(true);
        projectInfoHoverCloseTimer->setInterval(220);

        connect(projectInfoHoverOpenTimer, &QTimer::timeout, this, [this, infoBtn]() {
            // Reaberto pela posição atual do botão (handles repaginação).
            const QPoint topRight = infoBtn->mapToGlobal(QPoint(infoBtn->width(), 0));
            projectInfoHover->presentNear(topRight);
        });
        connect(projectInfoHoverCloseTimer, &QTimer::timeout, this, [this]() {
            if (projectInfoHover && !projectInfoHover->underMouse()) projectInfoHover->hide();
        });
        connect(projectInfoHover, &ProjectInfoHover::hoverLeft, this, [this]() {
            if (projectInfoHover) projectInfoHover->hide();
        });

        // Sem hover: o Info agora só responde ao clique (o cartão brigava com
        // as Etiquetas da LeftBar). O cartão segue criado pra quem o usa em
        // outros lugares, mas o botão não dispara mais.
    }
    // Manuscrito completo: a chave da gaveta (e o menu do livro)
    connect(manuscriptPanel, &ManuscriptPanel::bookModeRequested, this, [this](const QString& manuscriptId, bool on) {
        if (!editorHost) return;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        // livro grande demora uns segundos pra montar: o aviso aparece antes,
        // como no abrir projeto, pra não parecer app travado
        LoadingToast* toast = nullptr;
        if (on) {
            toast = new LoadingToast(this, tr("Abrindo o livro inteiro…"));
            toast->show();
            toast->raise();
            toast->repaint();
            QApplication::processEvents();
        }
        if (on) editorHost->openBook(manuscriptId);
        else editorHost->leaveBook();
        if (toast) toast->deleteLater();
        QApplication::restoreOverrideCursor();
        if (editor) editor->setFocus();
    });
    connect(manuscriptPanel, &ManuscriptPanel::chapterActivated, this, [this](const QString& manuscriptId, const QString& chapterId) {
        // livro inteiro aberto: a gaveta vira o sumário, o clique rola até o capítulo
        if (editorHost->isBook() && editorHost->viewMode().manuscriptId == manuscriptId
            && editorHost->scrollToChapter(chapterId)) return;
        EditorHost::ViewMode vm;
        vm.type = EditorHost::ChapterDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
        editorHost->setViewMode(vm);
    });
    // Clicar numa cena abre o CAPÍTULO inteiro já nela (Pe, 18/12: ver a cena no meio do capítulo;
    // a cena sozinha fica pras variações e pro "Abrir só esta cena" do menu).
    connect(manuscriptPanel, &ManuscriptPanel::sceneActivated, this, [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex) {
        if (editorHost->isBook() && editorHost->viewMode().manuscriptId == manuscriptId
            && editorHost->scrollToChapter(chapterId, sceneIndex)) return;
        EditorHost::ViewMode vm;
        vm.type = EditorHost::ChapterDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
        if (editorHost->viewMode() != vm) editorHost->setViewMode(vm);
        editorHost->focusScene(sceneIndex);
    });
    connect(manuscriptPanel, &ManuscriptPanel::sceneAloneRequested, this, [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex) {
        EditorHost::ViewMode vm;
        vm.type = EditorHost::SceneDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
        vm.sceneIndex = sceneIndex;
        editorHost->setViewMode(vm);
    });
    connect(manuscriptPanel, &ManuscriptPanel::newManuscriptRequested, this, [this]() {
        promptCreateManuscript(this, projectModel);
    });
    connect(manuscriptPanel, &ManuscriptPanel::widthChanged, this, [this]() { positionSidePanels(); });
    connect(manuscriptPanel, &ManuscriptPanel::statsRequested, this, [this](const QString&) {
        if (statsPanel && !statsPanel->isPanelOpen()) statsPanel->togglePanel();
    });
    connect(manuscriptPanel, &ManuscriptPanel::switchVariationRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex, const QString& variationId) {
        EditorHost::ViewMode vm;
        vm.type = EditorHost::SceneDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
        vm.sceneIndex = sceneIndex;
        if (editorHost->viewMode() != vm) editorHost->setViewMode(vm);
        editorHost->switchVariationForCurrentScene(variationId);
    });
    connect(manuscriptPanel, &ManuscriptPanel::resumeRequested, this, &MainWindow::resumeAt);
    // Leitor: "Começar nova revisão" zera o quanto de cada capítulo já foi visto.
    connect(manuscriptPanel, &ManuscriptPanel::resetVisitedRequested, this, [this](const QString& manuscriptId) {
        if (projectRoot.isEmpty() || !projectModel) return;
        const QString key = resumeGroupFor(projectRoot) + QStringLiteral("/visited");
        QVariantMap map = QSettings().value(key).toMap();
        for (const auto& c : projectModel->chapters())
            if (c.manuscriptId == manuscriptId) map.remove(c.id);
        QSettings().setValue(key, map);
        QHash<QString, double> h;
        for (auto it = map.cbegin(); it != map.cend(); ++it) h.insert(it.key(), it.value().toDouble());
        manuscriptPanel->setVisitedProgress(h);
    });
    // Visão de cores trocada: os grifos do texto aberto vão pra cor da tela nova
    // (o arquivo guarda sempre a cor original — ver ColorVision).
    connect(ColorVision::notifier(), &ColorVision::Notifier::changed, this, [this]() {
        if (editor) ColorVision::recolorMarkers(editor->document());
    });
    // "Nova cena" da gaveta: o mesmo "----", no ponto do cursor do editor.
    connect(manuscriptPanel, &ManuscriptPanel::newSceneRequested, this, [this]() {
        if (!editorHost || !editor || projectModel->isScreenplay()) return;
        if (!editorHost->insertSceneBreakAtCursor()) {
            showEditorToast(tr("Abra um capítulo e ponha o cursor onde a cena nova começa."), 2600);
            return;
        }
        editor->setFocus();
        editor->ensureCursorVisible();
    });
    connect(manuscriptPanel, &ManuscriptPanel::newChapterRequested, this, [this](const QString& manuscriptId) {
        QString msId = manuscriptId;
        if (msId.isEmpty() && projectModel->manuscripts().isEmpty()) {
            // Projeto sem livro nenhum: o livro nasce sozinho, com o nome do projeto
            // (dá pra renomear depois), e a pessoa vai direto pro capítulo.
            msId = createDefaultManuscript();
            if (msId.isEmpty()) return;
        } else if (msId.isEmpty()) {
            QMessageBox::information(this, tr("Nenhum manuscrito"),
                tr("Você precisa criar um manuscrito antes de adicionar capítulos. Vamos criar um agora."));
            msId = promptCreateManuscript(this, projectModel);
            if (msId.isEmpty()) return;
        }
        QString title, marker, summary, type = QStringLiteral("chapter"), typeLabel;
        bool povOther = false, openAfter = true;
        QString pov;
        const bool showPov = elementsStore && elementsStore->hasNarrator();
        PageBackground background;
        if (!promptChapterDialog(this, false, projectModel, msId, QString(),
                                 &title, &marker, &summary, &type, &typeLabel,
                                 showPov ? &povOther : nullptr, &openAfter,
                                 &pov, povOptionsFor(msId, QString()), narratorElementId(), &background)) return;
        Chapter c;
        c.background = background;
        c.id = ProjectModel::uid();
        c.manuscriptId = msId;
        c.title = title;
        c.timeMarker = marker;
        c.summary = summary;
        c.povOther = povOther;
        c.pov = pov;
        c.type = type;
        c.typeLabel = typeLabel;
        if (!projectRoot.isEmpty()) {
            ProjectStorage::ensureManuscriptDirs(projectRoot, msId);
        }
        projectModel->addChapter(c);
        if (openAfter && editorHost && editorHost->isBook() && editorHost->viewMode().manuscriptId == msId) {
            // livro inteiro: o capítulo novo entra no livro (remontado na fila) e o cursor vai pra ele
            const QString newId = c.id;
            QTimer::singleShot(0, this, [this, newId]() {
                if (editorHost && editorHost->isBook()) editorHost->scrollToChapter(newId);
            });
        } else if (openAfter && editorHost) {
            // Enter na folha = criar e abrir: o capítulo novo já vai pro editor
            EditorHost::ViewMode vm;
            vm.type = EditorHost::ChapterDoc;
            vm.manuscriptId = msId;
            vm.chapterId = c.id;
            editorHost->setViewMode(vm);
            if (editor) editor->setFocus();
        }
    });

    // ---- Context menu / drag handlers do ManuscriptPanel ----
    connect(manuscriptPanel, &ManuscriptPanel::renameManuscriptRequested, this, [this](const QString& manuscriptId) {
        const Manuscript* ms = projectModel->findManuscript(manuscriptId);
        if (!ms) return;
        QString newTitle = ms->title.isEmpty() ? tr("(sem título)") : ms->title;
        QString newStoryStart = ms->storyStartMarker;
        QString newSynopsis = ms->synopsis;
        QString newCover = ms->coverDataUrl;
        if (!promptManuscriptDialog(this, true, &newTitle, &newStoryStart, &newSynopsis, &newCover)) return;
        projectModel->updateManuscriptTitle(manuscriptId, newTitle);
        projectModel->updateManuscriptStoryStart(manuscriptId, newStoryStart);
        projectModel->updateManuscriptSynopsis(manuscriptId, newSynopsis);
        projectModel->updateManuscriptCover(manuscriptId, newCover);
    });

    connect(manuscriptPanel, &ManuscriptPanel::deleteManuscriptRequested, this, [this](const QString& manuscriptId) {
        const auto& list = projectModel->manuscripts();
        const Manuscript* ms = nullptr;
        for (const auto& m : list) { if (m.id == manuscriptId) { ms = &m; break; } }
        if (!ms) return;
        const QString title = ms->title.isEmpty() ? tr("(sem título)") : ms->title;
        const auto ret = QMessageBox::question(this, tr("Excluir manuscrito"),
            tr("Excluir \"%1\"? Todos os capítulos serão removidos. Esta ação não pode ser desfeita.").arg(title),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;
        if (editorHost) {
            const auto vm = editorHost->viewMode();
            if ((vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc)
                && vm.manuscriptId == manuscriptId) {
                editorHost->disable();
            }
        }
        projectModel->removeManuscript(manuscriptId);
    });

    connect(manuscriptPanel, &ManuscriptPanel::previewEreaderRequested, this, &MainWindow::openReaderPreview);
    // Comando: o nome não achou — procura o texto no livro inteiro.
    connect(manuscriptPanel, &ManuscriptPanel::searchTextRequested, this, [this](const QString& query) {
        if (toolbar && toolbar->openInlineFind(true)) { toolbar->setInlineFindText(query); return; }
        if (!globalSearchPanel) return;
        positionGlobalSearchPanel();
        globalSearchPanel->openPanelWith(query);
    });

    connect(manuscriptPanel, &ManuscriptPanel::renameChapterRequested, this, &MainWindow::editChapterDetails);

    connect(manuscriptPanel, &ManuscriptPanel::elementsPresentRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId) {
        if (!elementsStore) return;
        const QString docKey = ElementsStore::elementDocKeyForChapter(manuscriptId, chapterId);
        auto* dlg = new ElementsPresentDialog(elementsStore, docKey, this);
        connect(dlg, &ElementsPresentDialog::elementRemoved, this,
                [this](const QString& elementId, const QString& key) {
            detectionRejectedKeys.insert(key + QLatin1Char(':') + elementId);
            saveDetectionState();
        });
        dlg->exec();
    });
    connect(manuscriptPanel, &ManuscriptPanel::sceneElementsPresentRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex) {
        if (!elementsStore) return;
        const Chapter* c = projectModel->findChapter(chapterId);
        if (!c || sceneIndex < 0 || sceneIndex >= c->scenes.size()) return;
        const QString docKey = ElementsStore::elementDocKeyForScene(
            manuscriptId, chapterId, c->scenes[sceneIndex].id);
        auto* dlg = new ElementsPresentDialog(elementsStore, docKey, this);
        connect(dlg, &ElementsPresentDialog::elementRemoved, this,
                [this](const QString& elementId, const QString& key) {
            detectionRejectedKeys.insert(key + QLatin1Char(':') + elementId);
            saveDetectionState();
        });
        dlg->exec();
    });
    connect(manuscriptPanel, &ManuscriptPanel::chapterStatsRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId, const QPoint& anchorGlobalPos) {
        auto* dlg = new ChapterStatsDialog(wordCounter, dialogueStore, elementsStore, projectModel,
                                            manuscriptId, chapterId, this);
        const QSize sz = dlg->size();
        // Por padrão abre encostada na borda direita do painel, alinhada com
        // a pilula clicada — só cai pra esquerda dela se não couber na tela.
        QPoint pos(anchorGlobalPos.x() + 8, anchorGlobalPos.y());
        if (QScreen* scr = QApplication::screenAt(anchorGlobalPos)) {
            const QRect avail = scr->availableGeometry();
            if (pos.x() + sz.width() > avail.right())
                pos.setX(anchorGlobalPos.x() - sz.width() - 8);
            if (pos.y() + sz.height() > avail.bottom()) pos.setY(avail.bottom() - sz.height());
            if (pos.x() < avail.left()) pos.setX(avail.left());
            if (pos.y() < avail.top()) pos.setY(avail.top());
        }
        dlg->move(pos);
        dlg->show();
    });

    connect(manuscriptPanel, &ManuscriptPanel::deleteChapterRequested, this, [this](const QString& chapterId) {
        const Chapter* c = projectModel->findChapter(chapterId);
        if (!c) return;
        const QString title = c->title.isEmpty() ? tr("(sem título)") : c->title;
        const auto ret = QMessageBox::question(this, tr("Excluir capítulo"),
            tr("Excluir \"%1\"? O texto do capítulo será removido. Esta ação não pode ser desfeita.").arg(title),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;

        // Se o capítulo está aberto no editor, desabilita primeiro.
        if (editorHost) {
            const auto vm = editorHost->viewMode();
            if ((vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc) && vm.chapterId == chapterId) {
                editorHost->disable();
            }
        }
        projectModel->removeChapter(chapterId);
        if (dialogueStore) dialogueStore->removeChapter(chapterId);
    });

    connect(manuscriptPanel, &ManuscriptPanel::renameSceneRequested, this, [this](const QString& chapterId, int sceneIndex) {
        const Scene* s = projectModel->findScene(chapterId, sceneIndex);
        if (!s) return;
        QString newTitle = s->title.isEmpty() ? tr("Cena %1").arg(sceneIndex + 1) : s->title;
        QString newMarker = s->timeMarker;
        QString newSummary = s->summary;
        bool newPovOther = s->povOther;
        PageBackground newBackground = s->background;
        const bool showPov = elementsStore && elementsStore->hasNarrator();
        if (!promptSceneDialog(this, true, &newTitle, &newMarker, &newSummary, nullptr,
                               showPov ? &newPovOther : nullptr, projectModel, chapterId, sceneIndex,
                               &newBackground)) return;
        projectModel->updateSceneBackground(chapterId, sceneIndex, newBackground);
        projectModel->updateSceneTitle(chapterId, sceneIndex, newTitle);
        projectModel->updateSceneTimeMarker(chapterId, sceneIndex, newMarker);
        projectModel->updateSceneSummary(chapterId, sceneIndex, newSummary);
        if (showPov) projectModel->updateScenePovOther(chapterId, sceneIndex, newPovOther);
    });

    connect(manuscriptPanel, &ManuscriptPanel::createVariationRequested, this, [this](const QString& chapterId, int sceneIndex) {
        projectModel->createSceneVariation(chapterId, sceneIndex, QString());
    });

    connect(manuscriptPanel, &ManuscriptPanel::openChapterInRefMenuRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId) {
        if (refMenuPanel) refMenuPanel->openForChapter(manuscriptId, chapterId);
    });

    connect(manuscriptPanel, &ManuscriptPanel::openSceneInRefMenuRequested, this,
            [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex) {
        if (refMenuPanel) refMenuPanel->openForScene(manuscriptId, chapterId, sceneIndex);
    });

    auto reloadActiveEditorIfMatches = [this](const QString& chapterId) {
        reloadEditorIfShowingChapter(chapterId);
    };

    connect(manuscriptPanel, &ManuscriptPanel::deleteSceneRequested, this, [this, reloadActiveEditorIfMatches](const QString& chapterId, int sceneIndex) {
        const Chapter* ch = projectModel->findChapter(chapterId);
        if (!ch) return;
        if (ch->scenes.size() <= 1) {
            QMessageBox::information(this, tr("Excluir cena"),
                tr("Não dá pra excluir a única cena de um capítulo. Apague o texto manualmente se quiser limpar."));
            return;
        }
        const auto ret = QMessageBox::question(this, tr("Excluir cena"),
            tr("Excluir esta cena? O texto da cena será removido."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;

        // Garante que o editor sincronizou pro cache antes de mexer.
        if (editorHost) editorHost->syncEditorToCache();

        const QString key = DocCache::chapterKey(ch->manuscriptId, chapterId);
        QString html = docCache && docCache->has(key) ? docCache->get(key) : QString();
        if (html.isEmpty() && !projectRoot.isEmpty()) {
            bool ok = false;
            html = ProjectStorage::readChapter(projectRoot, ch->file, &ok);
        }
        QStringList segments = SceneUtils::splitHtmlIntoScenes(html);
        if (sceneIndex < 0 || sceneIndex >= segments.size()) return;
        segments.removeAt(sceneIndex);
        const QString newHtml = SceneUtils::joinScenesHtml(segments);
        if (docCache) docCache->set(key, newHtml, /*markDirty=*/true);

        // Atualiza metadados de cenas no model.
        QList<Scene> remaining = ch->scenes;
        if (sceneIndex < remaining.size()) remaining.removeAt(sceneIndex);
        for (int i = 0; i < remaining.size(); ++i) remaining[i].order = i;
        projectModel->updateChapterScenes(chapterId, remaining);

        reloadActiveEditorIfMatches(chapterId);
    });

    connect(manuscriptPanel, &ManuscriptPanel::reorderChapterRequested, this, [this](const QString& chapterId, int targetIndex) {
        projectModel->reorderChapter(chapterId, targetIndex);
    });

    connect(manuscriptPanel, &ManuscriptPanel::reorderSceneRequested, this,
            [this](const QString& chapterId, int srcIdx, int targetIdx) {
        reorderSceneWithinChapter(chapterId, srcIdx, targetIdx);
    });

    connect(manuscriptPanel, &ManuscriptPanel::moveSceneToChapterRequested, this,
            [this](const QString& srcChapterId, int srcIdx,
                   const QString& dstChapterId, int dstIdx) {
        if (!moveSceneAcrossChapters(srcChapterId, srcIdx, dstChapterId, dstIdx)) {
            QMessageBox::information(this, tr("Mover cena"),
                tr("Não dá pra mover a única cena de um capítulo. O capítulo ficaria sem texto."));
        }
    });
    // Nova gaveta: o cartão rápido brota ao lado do "+", sem modal
    connect(leftBar, &LeftBar::newDrawerRequested, this, [this]() {
        m_drawerQuickKey.clear();
        const QStringList colors = DrawerCreateDialog::presetColors();
        // a cor vai girando pela paleta: gaveta nova não nasce igual à anterior
        const QString color = colors.value(int(projectModel->drawers().size()) % int(colors.size()));
        QWidget* plus = leftBar->newDrawerButton();
        const QRect anchor = plus ? QRect(plus->mapToGlobal(QPoint(0, 0)), plus->size())
                                  : QRect(QCursor::pos(), QSize(1, 1));
        ensureDrawerQuickPopup()->openCreate(anchor, color);
    });
    connect(drawerListPanel, &DrawerListPanel::newItemRequested, this, [this](const QString& drawerKey, const QString& folderId) {
        const Drawer* drawer = projectModel->findDrawer(drawerKey);
        const QString elemType = drawer ? drawer->drawerElementType : QString();
        const bool visual = elemType == QStringLiteral("character")
            || elemType == QStringLiteral("setting")
            || elemType == QStringLiteral("object");
        if (visual) {
            const QVector<SheetTemplate> templates = sheetTemplatesStore
                ? sheetTemplatesStore->all() : QVector<SheetTemplate>();
            // Abre ao lado da gaveta, sem modal e sem tirar o foco do editor: dá
            // pra criar o personagem que acabou de aparecer no texto sem parar
            // de escrever. O resto acontece quando a folha é confirmada.
            if (m_elementSheet) m_elementSheet->reject();
            auto* dlg = new ElementCreateDialog(elemType, this, templates);
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->enableGroups(projectModel);   // os territórios do mapa são grupos
            m_elementSheet = dlg;
            connect(dlg, &QDialog::accepted, this, [this, dlg, drawerKey, folderId, elemType]() {
            if (!projectModel->findDrawer(drawerKey)) return;   // a gaveta sumiu enquanto a folha estava aberta
            if (dlg->title().isEmpty()) return;
            if (!confirmNoDuplicateElementName(this, elementsStore, elemType, dlg->title())) return;
            // A escolha Ficha vs Documento livre vem do diálogo de cada tipo.
            const bool asSheet = dlg->createAsSheet();
            if (elemType != QStringLiteral("character")) ElementCreateDialog::setNewElementAsSheet(elemType, asSheet);
            const QString templateId = dlg->selectedTemplateId();
            // Cria registro em ElementsStore primeiro
            Element elem;
            elem.name = dlg->title();
            elem.type = elemType;
            elem.icon = elemType == QStringLiteral("character") ? QStringLiteral("user")
                      : elemType == QStringLiteral("setting") ? QStringLiteral("map")
                      : QStringLiteral("cube");
            elem.role = dlg->role();
            elem.image = dlg->imageDataUrl();
            elem.narrator = dlg->narrator();
            elem.gender = dlg->gender();
            elem.trackMode = dlg->trackMode();
            elem.aliases = dlg->aliases();
            const QString elementId = elementsStore->addElement(elem);
            // Cria drawer item vinculado
            DrawerItem it;
            it.id = ProjectModel::uid();
            it.title = dlg->title();
            it.folderId = folderId;
            it.elementType = elemType;
            it.elementId = elementId;
            it.role = dlg->role();
            if (projectModel->findGroup(dlg->groupId())) it.markerId = dlg->groupId();
            it.tags = dlg->tags();
            if (asSheet) {
                it.isSheet = true;
                const SheetTemplate* tmpl = (!templateId.isEmpty() && sheetTemplatesStore)
                    ? sheetTemplatesStore->findById(templateId) : nullptr;
                if (tmpl && tmpl->elementType == elemType) {
                    it.sheet = tmpl->sheet;
                    for (auto& f : it.sheet.fields) f.id = ProjectModel::uid();
                } else {
                    it.sheet = ProjectModel::defaultElementSheet(elemType);
                    it.sheet.layout = CharacterSheetPanel::defaultLayout(elemType);
                }
            } else {
                it.hasInlineHtml = true;
                it.html = QStringLiteral("<p></p>");
            }
            projectModel->addDrawerItem(drawerKey, it);
            });
            dlg->openBeside(drawerListPanel);
            return;
        }
        bool ok = false;
        QString groupId;
        QStringList tags;
        const QString title = Sheets::askTextInGroup(this, tr("Novo documento"), tr("Nome do documento"),
            projectModel, &groupId, &ok, tr("Criar"), &tags).trimmed();
        if (!ok || title.isEmpty()) return;
        DrawerItem it;
        it.id = ProjectModel::uid();
        it.title = title;
        it.folderId = folderId;
        if (projectModel->findGroup(groupId)) it.markerId = groupId;
        it.tags = tags;
        it.hasInlineHtml = true;
        it.html = QStringLiteral("<p></p>");
        projectModel->addDrawerItem(drawerKey, it);
    });
    connect(drawerListPanel, &DrawerListPanel::itemActivated, this, [this](const QString& /*drawerKey*/, const QString& itemId) {
        // Ficha e doc livre: ambos viram DrawerDoc no viewMode (assim o contador,
        // o restore etc. tratam a ficha como qualquer doc de gaveta). O handler
        // de viewModeChanged decide mostrar a ficha (se isSheet) ou o editor.
        EditorHost::ViewMode vm;
        vm.type = EditorHost::DrawerDoc;
        vm.itemId = itemId;
        editorHost->setViewMode(vm);
    });
    connect(drawerListPanel, &DrawerListPanel::newFolderRequested, this, [this](const QString& drawerKey, const QString& parentFolderId) {
        bool ok = false;
        const QString title = Sheets::askText(this, tr("Nova pasta"), tr("Nome da pasta"),
            QString(), &ok, tr("Criar")).trimmed();
        if (!ok || title.isEmpty()) return;
        Folder f;
        f.id = ProjectModel::uid();
        f.title = title;
        f.parentId = parentFolderId;
        projectModel->addDrawerFolder(drawerKey, f);
    });

    // ---- Context menu dos cards: editar / add+remove elemento / refMenu / excluir ----
    connect(drawerListPanel, &DrawerListPanel::editItemRequested, this,
            [this](const QString& drawerKey, const QString& itemId) {
        const DrawerItem* item = projectModel->findDrawerItem(itemId);
        if (!item) return;
        const QString elemType = item->elementType;
        // Mesma folha do "novo": ao lado da gaveta, sem modal, sem tirar o foco
        // do editor. As alterações entram quando ela é confirmada.
        if (m_elementSheet) m_elementSheet->reject();
        auto* dlg = new ElementCreateDialog(elemType, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        m_elementSheet = dlg;
        // Pré-preenche valores atuais — pega foto/role do Element vinculado se houver.
        QString imageDataUrl;
        QString role = item->role;
        bool narratorVal = false;
        QString trackModeVal;
        QStringList aliasesVal;
        QString genderVal;
        if (!item->elementId.isEmpty() && elementsStore) {
            if (const Element* e = elementsStore->findElement(item->elementId)) {
                imageDataUrl = e->image;
                if (role.isEmpty()) role = e->role;
                narratorVal = e->narrator;
                trackModeVal = e->trackMode;
                aliasesVal = e->aliases;
                genderVal = e->gender;
            }
        }
        dlg->setInitial(item->title, role, imageDataUrl, narratorVal, trackModeVal, aliasesVal, genderVal);
        dlg->setTags(item->tags);
        connect(dlg, &QDialog::accepted, this, [this, dlg, itemId, elemType]() {
        // o item pode ter mudado (ou sumido) enquanto a folha estava aberta
        const DrawerItem* item = projectModel->findDrawerItem(itemId);
        if (!item) return;
        const QString newTitle = dlg->title();
        const QString newRole = dlg->role();
        const QString newImage = dlg->imageDataUrl();
        const bool newNarrator = dlg->narrator();
        const QString newTrack = dlg->trackMode();
        const QStringList newAliases = dlg->aliases();
        const QString newGender = dlg->gender();

        // Guardados antes de qualquer escrita: updateDrawerItemMeta já grava o
        // nome novo, e a propagação precisa saber o que procurar.
        const QString oldTitle = item->title;
        const QString renameElementId = item->elementId;

        projectModel->updateDrawerItemMeta(itemId, newTitle, newRole);
        projectModel->setDrawerItemTags(itemId, dlg->tags());
        item = projectModel->findDrawerItem(itemId);   // as escritas acima podem ter mexido na lista
        if (!item) return;

        // Sincroniza Element vinculado, se houver. Foto só é editável quando há elementId.
        if (!item->elementId.isEmpty() && elementsStore) {
            if (const Element* existing = elementsStore->findElement(item->elementId)) {
                Element copy = *existing;
                copy.name = newTitle;
                copy.role = newRole;
                copy.image = newImage;
                copy.narrator = newNarrator;
                copy.gender = newGender;
                copy.trackMode = newTrack;
                copy.aliases = newAliases;
                elementsStore->updateElement(copy.id, copy);
            }
        } else if (!elemType.isEmpty() && !newImage.isEmpty() && elementsStore) {
            // Item tem tipo mas ainda não tinha Element vinculado e o usuário colocou foto agora —
            // cria Element novo e amarra ao item.
            Element elem;
            elem.name = newTitle;
            elem.type = elemType;
            elem.icon = elemType == QStringLiteral("character") ? QStringLiteral("user")
                      : elemType == QStringLiteral("setting") ? QStringLiteral("map")
                      : QStringLiteral("cube");
            elem.role = newRole;
            elem.image = newImage;
            elem.narrator = newNarrator;
            elem.gender = newGender;
            elem.trackMode = newTrack;
            elem.aliases = newAliases;
            const QString newElementId = elementsStore->addElement(elem);
            projectModel->setDrawerItemElement(itemId, elemType, item->elementIcon, newElementId);
        }

        // Renomear já é o gesto que o autor usa aqui — a propagação vem junto,
        // em vez de virar um comando separado que ele teria que descobrir.
        if (!renameElementId.isEmpty() && !oldTitle.isEmpty() && newTitle != oldTitle)
            offerProjectWideRename(renameElementId, oldTitle, newTitle);

        });
        dlg->openBeside(drawerListPanel);
        Q_UNUSED(drawerKey);
    });

    connect(drawerListPanel, &DrawerListPanel::addElementRequested, this,
            [this](const QString& /*drawerKey*/, const QString& itemId) {
        const DrawerItem* item = projectModel->findDrawerItem(itemId);
        if (!item) return;
        // Pergunta o tipo via menu pop-up
        QStringList typeIds;
        QStringList labels;
        if (elementsStore) {
            for (const auto& t : elementsStore->elementTypes()) {
                typeIds.append(t.id);
                labels.append(t.label);
            }
        }
        if (typeIds.isEmpty()) return;
        bool ok = false;
        const int chosenIdx = Sheets::askChoice(this, tr("Adicionar elemento"), labels, tr("Adicionar"));
        ok = chosenIdx >= 0;
        const QString chosenLabel = ok ? labels.value(chosenIdx) : QString();
        if (!ok || chosenLabel.isEmpty()) return;
        const int idx = labels.indexOf(chosenLabel);
        if (idx < 0) return;
        const QString chosenType = typeIds.at(idx);
        QString icon;
        if (elementsStore) {
            if (const ElementType* t = elementsStore->findType(chosenType)) icon = t->icon;
        }
        projectModel->setDrawerItemElement(itemId, chosenType, icon, QString());
    });

    connect(drawerListPanel, &DrawerListPanel::removeElementRequested, this,
            [this](const QString& /*drawerKey*/, const QString& itemId) {
        const DrawerItem* item = projectModel->findDrawerItem(itemId);
        if (!item) return;
        // Limpa elementType/Icon/Id — o doc puro permanece (html/file inalterados).
        // O Element no ElementsStore continua existindo (pode estar vinculado em outro lugar).
        projectModel->setDrawerItemElement(itemId, QString(), QString(), QString());
    });

    connect(drawerListPanel, &DrawerListPanel::generateCharacterImageRequested, this,
            [this](const QString& /*drawerKey*/, const QString& itemId) {
        if (!AiGate::enabled()) return;
        const DrawerItem* item = projectModel->findDrawerItem(itemId);
        if (!item || item->elementId.isEmpty() || !elementsStore) return;
        const Element* e = elementsStore->findElement(item->elementId);
        if (!e) return;

        // Funciona tanto pra ficha estruturada quanto pra documento livre —
        // resolveDrawerItemHtml já sintetiza a ficha em html quando isSheet,
        // ou devolve o html do documento livre quando não é.
        const QString html = DocPreview::resolveDrawerItemHtml(item, elementsStore, docCache,
            projectRoot, /*includePhoto=*/false);
        QTextDocument plainDoc;
        plainDoc.setHtml(html);
        const QString context = plainDoc.toPlainText().trimmed();
        CharacterImageGenDialog dlg(e->name, context, this);
        dlg.setProjectRoot(projectRoot);
        if (dlg.exec() != QDialog::Accepted) return;

        const QString dataUrl = ImageCropDialog::cropImage(dlg.resultImage(), this, item->elementType);
        if (dataUrl.isEmpty()) return;
        if (const Element* cur = elementsStore->findElement(item->elementId)) {
            Element copy = *cur;
            copy.image = dataUrl;
            elementsStore->updateElement(item->elementId, copy);
        }
        if (characterSheetPanel && characterSheetPanel->currentItemId() == itemId) {
            characterSheetPanel->refreshPhoto();
        }
    });

    connect(drawerListPanel, &DrawerListPanel::openInRefMenuRequested, this,
            [this](const QString& drawerKey, const QString& itemId) {
        if (refMenuPanel) refMenuPanel->openForDrawer(drawerKey, itemId);
    });

    // Excluir da gaveta = mandar pra lixeira (15/12/2026). Antes era de vez, depois de um "não pode ser
    // desfeita"; agora vai pra mesma lixeira do Criador de Mundos (data.drawerTrash), com o elemento e os
    // vínculos junto, um aviso de Desfazer no pé da gaveta e a lixeira no menu ⋯ dela.
    connect(drawerListPanel, &DrawerListPanel::deleteItemRequested, this,
            [this](const QString& drawerKey, const QString& itemId) {
        const DrawerItem* item = projectModel->findDrawerItem(itemId);
        if (!item) return;
        const QString title = item->title.isEmpty() ? tr("(sem título)") : item->title;
        // o que está no editor vai pro disco antes: o texto viaja com o item e volta inteiro
        if (projectSaver) projectSaver->saveProject();
        if (editorHost) {
            const auto docs = editorHost->openDocs();
            for (int i = docs.size() - 1; i >= 0; --i)
                if (docs[i].type == EditorHost::DrawerDoc && docs[i].itemId == itemId) editorHost->closeDocAt(i);
        }
        if (characterSheetPanel && characterSheetPanel->currentItemId() == itemId) hideCharacterSheet();
        if (!WorldCatalog::trashItem(projectModel, elementsStore, itemId)) return;
        if (projectSaver) projectSaver->saveProject();
        drawerListPanel->showToast(tr("\"%1\" foi pra lixeira.").arg(title), [this, drawerKey, itemId]() {
            if (WorldCatalog::restoreItem(projectModel, elementsStore, itemId, drawerKey) && projectSaver)
                projectSaver->saveProject();
        });
    });
    // Vários de uma vez (seleção da gaveta): um salvamento, um aviso e um Desfazer pra todos.
    connect(drawerListPanel, &DrawerListPanel::deleteItemsRequested, this,
            [this](const QString& drawerKey, const QStringList& itemIds) {
        if (projectSaver) projectSaver->saveProject();
        if (editorHost) {
            const auto docs = editorHost->openDocs();
            for (int i = docs.size() - 1; i >= 0; --i)
                if (docs[i].type == EditorHost::DrawerDoc && itemIds.contains(docs[i].itemId)) editorHost->closeDocAt(i);
        }
        if (characterSheetPanel && itemIds.contains(characterSheetPanel->currentItemId())) hideCharacterSheet();
        const auto places = projectModel->drawerItemPlaces(itemIds);
        // Cada um avisaria o app inteiro (e a gaveta se redesenharia a cada um): o aviso sai uma vez, no fim.
        auto quietly = [this](const std::function<void()>& work) {
            {
                const QSignalBlocker model(projectModel), elements(elementsStore);
                work();
            }
            emit elementsStore->changed();
            emit projectModel->characterBondsChanged();
            emit projectModel->drawersChanged();
            if (projectSaver) projectSaver->saveProject();
        };
        QStringList gone;
        quietly([&]() {
            for (const QString& id : itemIds)
                if (WorldCatalog::trashItem(projectModel, elementsStore, id)) gone << id;
        });
        if (gone.isEmpty()) return;
        drawerListPanel->showToast(tr("%1 itens foram pra lixeira.").arg(gone.size()), [this, drawerKey, gone, places, quietly]() {
            quietly([&]() {
                // de trás pra frente: o vínculo entre dois deles só volta quando os dois existem
                for (int i = gone.size() - 1; i >= 0; --i)
                    WorldCatalog::restoreItem(projectModel, elementsStore, gone.at(i), drawerKey);
                projectModel->restoreDrawerItemPlaces(places);
            });
        });
    });
    connect(drawerListPanel, &DrawerListPanel::restoreItemRequested, this,
            [this](const QString& drawerKey, const QString& itemId) {
        QString title;
        for (const auto& t : projectModel->trashedDrawerItems()) if (t.id == itemId) title = t.title;
        if (!WorldCatalog::restoreItem(projectModel, elementsStore, itemId, drawerKey)) return;
        if (projectSaver) projectSaver->saveProject();
        drawerListPanel->showToast(tr("\"%1\" voltou pra gaveta.").arg(title.isEmpty() ? tr("(sem título)") : title));
    });
    // "Excluir de vez": o único jeito de algo sumir, só de dentro da lixeira e com confirmação.
    connect(drawerListPanel, &DrawerListPanel::purgeItemRequested, this,
            [this](const QString& /*drawerKey*/, const QString& itemId) {
        QString title;
        for (const auto& t : projectModel->trashedDrawerItems()) if (t.id == itemId) title = t.title;
        if (title.isEmpty()) title = tr("(sem título)");
        const auto ret = QMessageBox::question(this, tr("Excluir de vez"),
            tr("Excluir \"%1\" de vez? Esse é o único jeito de algo sumir de verdade: o texto, a ficha e os vínculos não voltam mais.").arg(title),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;
        if (projectModel->purgeDrawerItem(itemId) && projectSaver) projectSaver->saveProject();
    });

    // ---- Vínculos: drag-to-create e clique numa linha ----
    connect(drawerListPanel, &DrawerListPanel::bondCreateRequested, this,
            [this](const QString& drawerKey, const QString& fromItemId,
                   const QString& toItemId, const QPoint& spawn) {
        // Se já existe bond entre os dois, abre o view em vez do popup de criação.
        for (const auto& b : projectModel->characterBonds()) {
            if (b.drawerKey != drawerKey) continue;
            if ((b.fromItemId == fromItemId && b.toItemId == toItemId) ||
                (b.fromItemId == toItemId && b.toItemId == fromItemId)) {
                openBondViewPanel(drawerKey, b.id, spawn);
                return;
            }
        }
        openBondCreatePopup(drawerKey, fromItemId, toItemId, spawn);
    });
    connect(drawerListPanel, &DrawerListPanel::bondViewRequested, this,
            [this](const QString& drawerKey, const QString& bondId, const QPoint& spawn) {
        openBondViewPanel(drawerKey, bondId, spawn);
    });
    // Re-render dos bonds quando a lista global mudar (criar/editar/excluir).
    connect(projectModel, &ProjectModel::characterBondsChanged, this, [this]() {
        if (drawerListPanel) drawerListPanel->refreshBonds();
    });
    // Quando uma gaveta é removida ou drawer items mudam, limpa bonds órfãos.
    connect(projectModel, &ProjectModel::drawersChanged, this, [this]() {
        // Bonds cujo from/to não existe mais somem silenciosamente.
        const auto allBonds = projectModel->characterBonds();
        for (const auto& b : allBonds) {
            const bool fromMissing = projectModel->findDrawerItem(b.fromItemId) == nullptr;
            const bool toMissing = projectModel->findDrawerItem(b.toItemId) == nullptr;
            if (fromMissing || toMissing) projectModel->removeCharacterBond(b.id);
        }
    });

    // ---- Context menu da gaveta (LeftBar) ----
    connect(leftBar, &LeftBar::drawerContextRequested, this,
            [this](const QString& drawerKey, const QPoint& globalPos) {
        const Drawer* drawer = projectModel->findDrawer(drawerKey);
        if (!drawer) return;

        QMenu menu(this);
        menu.setStyleSheet(Theme::qss(QStringLiteral(R"(
            QMenu {
                background: %1;
                color: %2;
                border: 1px solid %3;
                border-radius: @radius-panel;
                padding: 4px;
            }
            QMenu::item { padding: 6px 16px; border-radius: @radius-item; }
            QMenu::item:selected { background: %4; color: %5; }
            QMenu::separator { height: 1px; background: %3; margin: 4px 6px; }
        )")).arg(Theme::panelBackground(), Theme::textPrimary(), Theme::panelBorder(),
               Theme::hoverOverlay(), Theme::textBright()));

        auto* editAct = menu.addAction(tr("Editar gaveta…"));
        connect(editAct, &QAction::triggered, this, [this, drawerKey, globalPos]() {
            const Drawer* d = projectModel->findDrawer(drawerKey);
            if (!d) return;
            // o mesmo cartão rápido, brotando de onde foi o clique direito
            m_drawerQuickKey = drawerKey;
            ensureDrawerQuickPopup()->openEdit(QRect(globalPos, QSize(1, 1)), d->title, d->drawerIcon,
                                               d->color, d->drawerElementType);
        });

        menu.addSeparator();

        auto* deleteAct = menu.addAction(tr("Excluir gaveta"));
        connect(deleteAct, &QAction::triggered, this, [this, drawerKey]() {
            const Drawer* d = projectModel->findDrawer(drawerKey);
            if (!d) return;
            if (!projectModel->drawerIsEmpty(drawerKey)) {
                QMessageBox::information(this, tr("Excluir gaveta"),
                    tr("Esta gaveta não está vazia. Esvazie os itens e pastas antes de excluí-la."));
                return;
            }
            const QString title = d->title.isEmpty() ? tr("(sem nome)") : d->title;
            const auto ret = QMessageBox::question(this, tr("Excluir gaveta"),
                tr("Excluir a gaveta \"%1\"?").arg(title),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (ret != QMessageBox::Yes) return;
            projectModel->removeDrawer(drawerKey);
        });

        menu.exec(globalPos);
    });

    // Seed opcional pra screenshots e dev local: setar env MIRA_DEMO_SEED=1
    if (qEnvironmentVariableIntValue("MIRA_DEMO_SEED") == 1) {
        const QString seedRoot = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
            .absoluteFilePath(QStringLiteral("dev-project"));
        applyProjectRoot(seedRoot);
        Drawer d; d.key = QStringLiteral("demo-pers"); d.title = QStringLiteral("Personagens"); d.color = QStringLiteral("#8c5a3a");
        projectModel->addDrawer(d);
        Folder f; f.id = QStringLiteral("fld-1"); f.title = QStringLiteral("Protagonistas");
        projectModel->addDrawerFolder(d.key, f);
        Folder f2; f2.id = QStringLiteral("fld-2"); f2.title = QStringLiteral("Coadjuvantes"); f2.parentId = QString();
        projectModel->addDrawerFolder(d.key, f2);
        Folder f3; f3.id = QStringLiteral("fld-3"); f3.title = QStringLiteral("Família"); f3.parentId = QStringLiteral("fld-1");
        projectModel->addDrawerFolder(d.key, f3);

        DrawerItem it1; it1.id = QStringLiteral("itm-1"); it1.title = QStringLiteral("Marina"); it1.folderId = QStringLiteral("fld-1"); it1.hasInlineHtml = true;
        it1.html = QStringLiteral("<h2>Marina</h2><p>Vinte e oito anos. Cresceu em Florianópolis, sempre olhando o mar como quem aguarda alguém.</p>");
        DrawerItem it2; it2.id = QStringLiteral("itm-2"); it2.title = QStringLiteral("Lóris"); it2.folderId = QStringLiteral("fld-3"); it2.hasInlineHtml = true;
        it2.html = QStringLiteral("<h2>Lóris</h2><p>O irmão mais velho.</p>");
        DrawerItem it3; it3.id = QStringLiteral("itm-3"); it3.title = QStringLiteral("O Velho do Cais"); it3.folderId = QStringLiteral("fld-2"); it3.hasInlineHtml = true;
        it3.html = QStringLiteral("<h2>O Velho do Cais</h2><p>Ninguém sabe o nome dele.</p>");
        DrawerItem it4; it4.id = QStringLiteral("itm-4"); it4.title = QStringLiteral("Nota solta"); it4.folderId = QString(); it4.hasInlineHtml = true;
        it4.html = QStringLiteral("<p>Item na raiz da gaveta.</p>");
        projectModel->addDrawerItem(d.key, it1);
        projectModel->addDrawerItem(d.key, it2);
        projectModel->addDrawerItem(d.key, it3);
        projectModel->addDrawerItem(d.key, it4);

        Drawer d2; d2.key = QStringLiteral("demo-cen"); d2.title = QStringLiteral("Cenários"); d2.color = QStringLiteral("#3a8c7a");
        projectModel->addDrawer(d2);

        // Manuscrito de demo com 3 capítulos file-backed
        Manuscript ms; ms.id = QStringLiteral("demo-ms"); ms.title = QStringLiteral("A Motorista");
        projectModel->addManuscript(ms);
        projectModel->setActiveManuscriptId(ms.id);
        if (!projectRoot.isEmpty()) {
            ProjectStorage::ensureManuscriptDirs(projectRoot, ms.id);
        }
        struct Seed { QString id; QString title; QString body; };
        const QVector<Seed> seeds = {
            { QStringLiteral("ch-1"), QStringLiteral("Primeira corrida"),
              QStringLiteral("<h2>Primeira corrida</h2><p>Era madrugada quando o aplicativo apitou pela primeira vez. Marina respirou fundo e aceitou.</p>") },
            { QStringLiteral("ch-2"), QStringLiteral("Reflexos no asfalto"),
              QStringLiteral("<h2>Reflexos no asfalto</h2><p>A chuva fina cobriu as ruas como um véu.</p>"
                             "<hr>"
                             "<h3>O posto vazio</h3><p>Marina parou no posto e ficou olhando o céu por um tempo que não soube medir.</p>"
                             "<hr>"
                             "<h3>Encontro com Lóris</h3><p>O irmão apareceu na esquina, como se sempre estivesse esperando.</p>") },
            { QStringLiteral("ch-3"), QStringLiteral("O passageiro silencioso"),
              QStringLiteral("<h2>O passageiro silencioso</h2><p>Ele entrou sem dizer pra onde queria ir.</p>") },
        };
        for (const auto& s : seeds) {
            Chapter c; c.id = s.id; c.manuscriptId = ms.id; c.title = s.title;
            projectModel->addChapter(c);
            const Chapter* stored = projectModel->findChapter(c.id);
            if (stored && !projectRoot.isEmpty()) {
                ProjectStorage::writeChapter(projectRoot, stored->file, s.body);
            }
            // Popula cenas a partir do HTML
            const QList<Scene> scenes = ProjectModel::buildScenesFromHtml(s.body, {});
            if (!scenes.isEmpty()) {
                projectModel->updateChapterScenes(s.id, scenes);
            }
        }

        // Abre o painel de manuscritos
        manuscriptPanel->open();

        // Foca na Cena 1 do capítulo 2 e cria uma variação alternativa
        EditorHost::ViewMode vm;
        vm.type = EditorHost::SceneDoc;
        vm.manuscriptId = ms.id;
        vm.chapterId = QStringLiteral("ch-2");
        vm.sceneIndex = 0;
        editorHost->setViewMode(vm);
        editorHost->createVariationForCurrentScene(QStringLiteral("Versão noturna"));
    }
}

void MainWindow::setupToolbar()
{
    toolbar->setFontFamilies({QStringLiteral("Alegreya")}, currentFontFamily);
    toolbar->setFontSize(currentFontSize);
    toolbar->setLineHeightPercent(currentLineHeight);
    toolbar->setFirstLineIndentEnabled(firstLineIndentEnabled);
    toolbar->setParagraphSpacingBefore(paragraphSpacingBefore);
    toolbar->setParagraphSpacingAfter(paragraphSpacingAfter);

    connect(toolbar, &TopToolbar::fontFamilyChanged, this, &MainWindow::setFontFamily);
    connect(toolbar, &TopToolbar::trechoFontChanged, this, &MainWindow::setTrechoFont);
    // O seletor pergunta, ao abrir, se dá pra ter fonte de trecho aqui (texto
    // aberto, fora do roteiro) e se tem seleção, pra já vir na opção certa.
    toolbar->setFontScopeProbe([this]() {
        TopToolbar::FontScope s;
        if (!editor || !editorHost || editorHost->viewMode().type == EditorHost::Disabled) return s;
        const auto t = editorHost->viewMode().type;
        const bool ms = t == EditorHost::ChapterDoc || t == EditorHost::SceneDoc || t == EditorHost::BookDoc;
        if (ms && projectModel && projectModel->isScreenplay()) return s;
        if (editorHost->viewMode().type == EditorHost::DrawerDoc && projectModel) {
            const DrawerItem* it = projectModel->findDrawerItem(editorHost->viewMode().itemId);
            if (it && it->isSheet) return s;   // ficha de personagem: painel próprio
        }
        s.available = true;
        s.hasSelection = editor->textCursor().hasSelection();
        s.trechoFamily = TrechoFont::familyOf(editor->currentCharFormat());
        return s;
    });
    connect(toolbar, &TopToolbar::fontSizeChanged, this, &MainWindow::setFontSize);
    connect(toolbar, &TopToolbar::lineHeightChanged, this, &MainWindow::setLineHeight);
    connect(toolbar, &TopToolbar::alignmentRequested, this,
            [this](Qt::Alignment alignment, TopToolbar::AlignScope scope) {
        onAlignmentRequested(alignment, scope);
    });
    connect(toolbar, &TopToolbar::firstLineIndentToggled, this, &MainWindow::setFirstLineIndent);
    connect(toolbar, &TopToolbar::paragraphSpacingBeforeChanged, this, &MainWindow::setParagraphSpacingBefore);
    connect(toolbar, &TopToolbar::paragraphSpacingAfterChanged, this, &MainWindow::setParagraphSpacingAfter);
    connect(toolbar, &TopToolbar::focusModeToggled, this, &MainWindow::setFocusMode);
    connect(toolbar, &TopToolbar::fullscreenToggled, this, [this](bool enabled) {
        if (enabled) showFullScreen(); else showMaximized();
    });
    connect(toolbar, &TopToolbar::readModeToggled, this, &MainWindow::setReadMode);
    connect(toolbar, &TopToolbar::addImageRequested, this, &MainWindow::onAddImageRequested);
    connect(toolbar, &TopToolbar::mainMenuRequested, this, &MainWindow::openMainMenu);
    connect(toolbar, &TopToolbar::newProjectRequested, this, &MainWindow::onNewProjectRequested);
    connect(toolbar, &TopToolbar::openProjectRequested, this, &MainWindow::onOpenProjectRequested);
    connect(toolbar, &TopToolbar::saveProjectRequested, this, [this]() {
        triggerManualSave();
    });
    connect(toolbar, &TopToolbar::settingsRequested, this, &MainWindow::onSettingsRequested);
    connect(toolbar, &TopToolbar::exportRequested, this, &MainWindow::onExportRequested);
    connect(toolbar, &TopToolbar::themePanelRequested, this, &MainWindow::onThemePanelRequested);
    connect(toolbar, &TopToolbar::readEbookRequested, this, [this]() { openReaderPreview(QString()); });
    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged,
            this, &MainWindow::onThemeChanged);
    connect(EditorLayout::Manager::instance(), &EditorLayout::Manager::layoutChanged,
            this, &MainWindow::onEditorLayoutChanged);
    connect(UiScale::Manager::instance(), &UiScale::Manager::scaleChanged,
            this, &MainWindow::onUiScaleChanged);

    connect(toolbar, &TopToolbar::boldToggled, this, &MainWindow::setBold);
    connect(toolbar, &TopToolbar::italicToggled, this, &MainWindow::setItalic);
    connect(toolbar, &TopToolbar::underlineToggled, this, &MainWindow::setUnderline);
    connect(toolbar, &TopToolbar::strikethroughToggled, this, &MainWindow::setStrikethrough);
    connect(editor, &QTextEdit::currentCharFormatChanged, this, &MainWindow::syncInlineFormatButtons);

    auto* boldShortcut = new QShortcut(QKeySequence::Bold, this);
    connect(boldShortcut, &QShortcut::activated, this, [this]() {
        setBold(editor && editor->currentCharFormat().fontWeight() <= QFont::Normal);
        syncInlineFormatButtons();
    });
    auto* italicShortcut = new QShortcut(QKeySequence::Italic, this);
    connect(italicShortcut, &QShortcut::activated, this, [this]() {
        setItalic(editor && !editor->currentCharFormat().fontItalic());
        syncInlineFormatButtons();
    });
    auto* underlineShortcut = new QShortcut(QKeySequence::Underline, this);
    connect(underlineShortcut, &QShortcut::activated, this, [this]() {
        setUnderline(editor && !editor->currentCharFormat().fontUnderline());
        syncInlineFormatButtons();
    });
    auto* strikeShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")), this);
    connect(strikeShortcut, &QShortcut::activated, this, [this]() {
        setStrikethrough(editor && !editor->currentCharFormat().fontStrikeOut());
        syncInlineFormatButtons();
    });
    // Marcador pelo teclado (ideia do Pe, 09/12/2026): seleciona, Ctrl+M, e a janela do
    // marcador abre em cima do trecho, a mesma da barrinha da seleção. Só com o foco no texto,
    // pra não marcar o editor enquanto a pessoa digita em outro painel.
    // Gancho e memória pelo mesmo caminho (também pedido do Pe): Ctrl+G, Ctrl+Shift+G, Ctrl+Shift+L.
    auto selectionKey = [this](const QString& keys, std::function<void()> action) {
        auto* sc = new QShortcut(QKeySequence(keys), this);
        connect(sc, &QShortcut::activated, this, [this, action]() {
            if (!editor || QApplication::focusWidget() != editor) return;
            if (!editor->textCursor().hasSelection()) {
                showEditorToast(tr("Selecione um trecho do texto primeiro."), 2200);
                return;
            }
            if (selectionPopup) selectionPopup->hide();
            action();
        });
    };
    selectionKey(QStringLiteral("Ctrl+M"),       [this]() { openMarkerPickerForSelection(false); });
    selectionKey(QStringLiteral("Ctrl+Shift+M"), [this]() { openMarkerPickerForSelection(true); });
    selectionKey(QStringLiteral("Ctrl+G"),       [this]() { markSelectionAsGancho(); });
    selectionKey(QStringLiteral("Ctrl+Shift+G"), [this]() { fulfillGanchoFromSelection(); });
    selectionKey(QStringLiteral("Ctrl+Shift+L"), [this]() { addSelectionToMemory(); });

    auto* emDashShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+-")), this);
    connect(emDashShortcut, &QShortcut::activated, this, [this]() {
        if (editor) editor->textCursor().insertText(QStringLiteral("—"));
    });
}

void MainWindow::setAvailableFontFamilies(const QStringList &families)
{
    if (families.isEmpty()) {
        return;
    }
    availableFontFamilies = families;

    // Só aplica a cadeia de fallback se a fonte atual (default de fábrica ou já
    // restaurada de um projeto carregado antes desta chamada) não existir na
    // lista — não pisar numa fonte válida com o padrão "Alegreya".
    QString preferredDefault = currentFontFamily;
    if (!families.contains(preferredDefault, Qt::CaseInsensitive)) {
        if (families.contains(QStringLiteral("Alegreya"), Qt::CaseInsensitive)) {
            preferredDefault = QStringLiteral("Alegreya");
        } else if (families.contains(QStringLiteral("Lora"), Qt::CaseInsensitive)) {
            preferredDefault = QStringLiteral("Lora");
        } else if (families.contains(QStringLiteral("Crimson Text"), Qt::CaseInsensitive)) {
            preferredDefault = QStringLiteral("Crimson Text");
        } else {
            preferredDefault = families.first();
        }
    }
    currentFontFamily = preferredDefault;
    toolbar->setFontFamilies(families, currentFontFamily);
    applyEditorStyle();
    if (refMenuPanel) refMenuPanel->setEditorFontFamily(currentFontFamily);
}

void MainWindow::updateDocCachePinnedKeys()
{
    if (!docCache) return;
    QSet<QString> pinned;
    if (editorHost) {
        const QString k = editorHost->activeKey();
        if (!k.isEmpty()) pinned.insert(k);
        // livro inteiro: todos os capítulos dele ficam na memória enquanto ele estiver aberto
        for (const QString& bk : editorHost->bookKeys()) pinned.insert(bk);
    }
    if (refMenuPanel) {
        const QString k = refMenuPanel->selectedCacheKey();
        if (!k.isEmpty()) pinned.insert(k);
    }
    docCache->setPinnedKeys(pinned);
}

QList<PageBg::Region> MainWindow::pageBackgroundRegions() const
{
    QList<PageBg::Region> out;
    if (!editor || !editorHost || !projectModel || editor->isScreenplayMode()) return out;
    const EditorHost::ViewMode vm = editorHost->viewMode();
    constexpr int kEnd = 1 << 28;
    if (vm.type == EditorHost::Disabled) return out;
    // sem escolha nenhuma (livro, capítulo, cena) vale a imagem da folha do tema
    auto whole = [&out](const PageBackground& bg) {
        if (bg.isSet()) out << PageBg::Region{ 0, kEnd, bg };
        return out;
    };
    if (vm.type == EditorHost::ManuscriptDoc) {
        const Manuscript* ms = projectModel->findManuscript(vm.manuscriptId);
        return whole(PageBg::resolve(ms ? ms->background : PageBackground()));
    }
    if (vm.type == EditorHost::SceneDoc)
        return whole(PageBg::resolve(projectModel->effectiveBackground(vm.chapterId, vm.sceneIndex)));
    if (vm.type == EditorHost::BookDoc) {
        // livro inteiro: o fundo de cada capítulo (e de cada cena dele) no seu trecho
        auto bgFor = [this](const QString& chId, int k) {
            const Chapter* c = projectModel->findChapter(chId);
            const int scenes = c ? int(c->scenes.size()) : 0;
            return PageBg::resolve(projectModel->effectiveBackground(chId, scenes > 1 ? k : -1));
        };
        bool any = false;
        for (const Chapter* c : projectModel->orderedChaptersForManuscript(vm.manuscriptId)) {
            any = any || bgFor(c->id, -1).isSet();
            for (int i = 0; i < c->scenes.size() && !any; ++i) any = bgFor(c->id, i).isSet();
            if (any) break;
        }
        if (!any) return out;
        QTextDocument* doc = editor->document();
        QAbstractTextDocumentLayout* lay = doc->documentLayout();
        QString ch;
        int y = 0, k = 0;
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
            if (BookSeams::isSeam(b)) {
                // a virada de capítulo corta no meio do respiro antes da abertura
                const QRectF r = lay->blockBoundingRect(b);
                const int cut = qRound(r.top() - b.blockFormat().topMargin() / 2.0);
                if (!ch.isEmpty()) { out << PageBg::Region{ y, cut, bgFor(ch, k) }; y = cut; }
                ch = BookSeams::seamChapter(b);
                k = 0;
                continue;
            }
            if (!b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) continue;
            const int mid = qRound(lay->blockBoundingRect(b).center().y());
            out << PageBg::Region{ y, mid, bgFor(ch, k) };
            y = mid;
            ++k;
        }
        if (!ch.isEmpty()) out << PageBg::Region{ y, kEnd, bgFor(ch, k) };
        return out;
    }
    // gavetas, notas e o resto: só o do tema
    if (vm.type != EditorHost::ChapterDoc) return whole(PageBg::themeBackground());
    const Chapter* c = projectModel->findChapter(vm.chapterId);
    if (!c) return out;
    // nenhuma cena (nem o capítulo) com fundo: nem percorre o documento
    const int scenes = int(c->scenes.size());
    bool any = PageBg::resolve(projectModel->effectiveBackground(c->id)).isSet();
    for (int i = 0; i < scenes && !any; ++i) any = PageBg::resolve(projectModel->effectiveBackground(c->id, i)).isSet();
    if (!any) return out;
    // uma faixa por cena, cortada no meio de cada quebra (<hr>)
    QTextDocument* doc = editor->document();
    QAbstractTextDocumentLayout* lay = doc->documentLayout();
    int y = 0, k = 0;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        if (!b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) continue;
        const int mid = qRound(lay->blockBoundingRect(b).center().y());
        out << PageBg::Region{ y, mid, PageBg::resolve(projectModel->effectiveBackground(c->id, scenes > 1 ? k : -1)) };
        y = mid;
        ++k;
    }
    out << PageBg::Region{ y, kEnd, PageBg::resolve(projectModel->effectiveBackground(c->id, scenes > 1 ? k : -1)) };
    return out;
}

SceneBreaks::Info MainWindow::sceneBreakInfo(int breakIndex) const
{
    SceneBreaks::Info in;
    if (!editorHost || !projectModel) return in;
    const auto vm = editorHost->viewMode();
    QString chapterId = vm.chapterId;
    int local = breakIndex;
    if (vm.type == EditorHost::BookDoc) {
        // livro inteiro: a quebra k do livro é a quebra local de algum capítulo
        local = editorHost->bookBreakLocal(breakIndex, &chapterId);
        if (local < 0) return in;
    } else if (vm.type != EditorHost::ChapterDoc) {
        return in; // <hr> em gaveta não é cena
    }
    const Chapter* c = projectModel->findChapter(chapterId);
    in.scene = true;
    const int si = local + 1;                 // a quebra k abre a cena k+1
    in.number = si + 1;
    QString marker = c ? c->timeMarker.trimmed() : QString();
    if (c && si < c->scenes.size()) {
        const Scene& s = c->scenes[si];
        const QString title = s.title.trimmed();
        if (!title.isEmpty() && title != tr("Cena %1").arg(si + 1)) in.title = title;
        if (!s.timeMarker.trimmed().isEmpty()) marker = s.timeMarker.trimmed();
    }
    in.marker = marker;
    // Flashback: mesma regra da Timeline (antes da data-base do manuscrito)
    if (c && !marker.isEmpty())
        if (const Manuscript* ms = projectModel->findManuscript(c->manuscriptId)) {
            bool okB = false, okM = false;
            const qreal base = TimelineChrono::parse(ms->storyStartMarker, &okB);
            const qreal v = TimelineChrono::parse(marker, &okM);
            in.flashback = okB && okM && v < base;
        }
    return in;
}

// O texto colado (do Word, do navegador, de outro doc) traz a formatação de parágrafo
// de lá: recuo zero, outra entrelinha. Os blocos colados recebem a do projeto, igual
// a abrir o documento ou mexer no botão de recuo. Fica no mesmo passo do desfazer.
void MainWindow::formatPastedRange(int from, int to)
{
    if (!editor || !editorHost || to <= from) return;
    const bool isManuscriptDoc = editorHost->viewMode().type == EditorHost::ChapterDoc ||
                                 editorHost->viewMode().type == EditorHost::SceneDoc ||
                                 editorHost->viewMode().type == EditorHost::BookDoc;
    if (isManuscriptDoc && projectModel && projectModel->isScreenplay()) return;   // roteiro: cada linha tem o seu elemento
    QTextBlockFormat bf;
    bf.setLineHeight(currentLineHeight, QTextBlockFormat::ProportionalHeight);
    bf.setTextIndent(firstLineIndentEnabled ? 30 : 0);
    bf.setTopMargin(paragraphSpacingBefore);
    bf.setBottomMargin(paragraphSpacingAfter);
    if (projectModel) {
        const int defAlign = isManuscriptDoc ? projectModel->defaultManuscriptAlignment() : projectModel->defaultDrawerAlignment();
        if (defAlign != 0) bf.setAlignment(static_cast<Qt::Alignment>(defAlign));
    }
    QTextCursor c(editor->document());
    c.setPosition(from);
    c.setPosition(to, QTextCursor::KeepAnchor);
    c.joinPreviousEditBlock();
    c.mergeBlockFormat(bf);
    // Fonte: o colado de fora (Word, site) entra na fonte do projeto na hora,
    // em vez de só na próxima vez que o capítulo abrir. O que veio de um
    // trecho com fonte própria do Qenna (copiado de outro capítulo) fica.
    {
        QTextCharFormat projFont;
        projFont.setFontFamilies({ currentFontFamily });
        QVector<QPair<int, int>> runs;
        for (QTextBlock b = editor->document()->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (!f.isValid()) continue;
                const int a = qMax(from, f.position()), z = qMin(to, f.position() + f.length());
                if (z <= a || TrechoFont::isTrecho(f.charFormat())) continue;
                if (!f.charFormat().hasProperty(QTextFormat::FontFamilies)
                    || f.charFormat().fontFamilies().toStringList() == QStringList{ currentFontFamily }) continue;
                runs.append({ a, z });
            }
        }
        for (const auto& r : std::as_const(runs)) {
            QTextCursor rc(editor->document());
            rc.setPosition(r.first);
            rc.setPosition(r.second, QTextCursor::KeepAnchor);
            rc.mergeCharFormat(projFont);
        }
    }
    c.endEditBlock();
    // a quebra de cena perde o recuo e ganha o espaço dela (como no applyEditorStyle)
    SceneBreaks::applySpacing(editor->document(), false);
}

void MainWindow::applyEditorStyle()
{
    // Suspende o spell checker durante as operações em massa — sem isso, cada
    // mergeCharFormat dispara highlightBlock em todos os blocos afetados.
    if (spellHighlighter) spellHighlighter->suspend();

    const bool isManuscriptDoc = editorHost &&
        (editorHost->viewMode().type == EditorHost::ChapterDoc ||
         editorHost->viewMode().type == EditorHost::SceneDoc ||
         editorHost->viewMode().type == EditorHost::BookDoc);
    const bool msScreenplay = isManuscriptDoc && projectModel && projectModel->isScreenplay();
    if (editor) editor->setScreenplayMode(msScreenplay);
    const QString fontToUse = msScreenplay ? QStringLiteral("Courier New") : currentFontFamily;
    const qreal   sizeToUse = msScreenplay ? 12.0 : currentFontSize;
    QFont font = sizedFont(fontToUse, sizeToUse);
    editor->setFont(font);
    // Trocar a fonte padrão manda o Qt refazer o layout do documento inteiro aos
    // poucos (em segundo plano); as mudanças de formato logo abaixo saem baratas
    // por causa disso. Não pular quando "já é a mesma" (no livro inteiro, pular
    // deixou a carga duas vezes mais lenta — medido em 16/11/2026).
    editor->document()->setDefaultFont(font);

    // Alinhamento padrão do documento: novos parágrafos herdam esse valor naturalmente.
    // Isso faz o Enter criar blocos já com o alinhamento correto, sem lambdas extras.
    {
        // Roteiro: o alinhamento é de cada elemento (a Transição vai à direita).
        const int defAlign = (projectModel && !msScreenplay)
            ? (isManuscriptDoc ? projectModel->defaultManuscriptAlignment()
                               : projectModel->defaultDrawerAlignment())
            : 0;
        QTextOption opt = editor->document()->defaultTextOption();
        opt.setAlignment(defAlign != 0
            ? static_cast<Qt::Alignment>(defAlign)
            : Qt::AlignLeft);
        editor->document()->setDefaultTextOption(opt);
    }

    // Cor de texto do tema é a base; baseTextColor segue o tema atual.
    baseTextColor = QColor(Theme::editorTextColor());
    QPalette p = editor->palette();
    p.setColor(QPalette::Base, QColor(Theme::editorBackground()));
    editor->setPalette(p);
    // O Qt pinta o traço do <hr> numa cor da paleta que o tema não controla
    // (invisível em tema claro). Quem desenha a quebra de cena é o SceneBreaks.
    SceneBreaks::hideQtRuler(editor);

    // Fundo da "página" via stylesheet — palette sozinha não vence o styling
    // padrão do QTextEdit/viewport. NÃO setamos `color` aqui: o focus mode
    // depende de mexer em QPalette::Text pra fazer o dim dos blocos não focados,
    // e CSS-color sobrepõe palette, quebrando o efeito.
    const int opacity = qBound(0, Theme::editorOpacity(), 100);
    const QColor baseBg = QColor(Theme::editorBackground());
    QColor pageBg = baseBg;
    pageBg.setAlpha((opacity * 255) / 100);
    m_editorPageBgCss = QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(pageBg.red()).arg(pageBg.green()).arg(pageBg.blue())
        .arg(QString::number(pageBg.alphaF(), 'f', 3));
    const bool paged = pageModeEnabled();
    editor->setStyleSheet(editorPageCss());
    editor->setPaperColor(pageBg);
    editor->setPageMode(paged);
    // a contagem de folhas segue a cara da folha (fonte, entrelinha, modo ligado ou não)
    if (wordCounter) wordCounter->refreshSheets();
    if (editor->viewport()) {
        // Viewport precisa ser transparente pro QSS (com alpha) aparecer;
        // se autoFillBackground=true, ele pinta a cor opaca por baixo.
        const bool wantTranslucent = opacity < 100 || paged;
        editor->viewport()->setAutoFillBackground(!wantTranslucent);
        QPalette vp = editor->viewport()->palette();
        vp.setColor(QPalette::Base, wantTranslucent ? Qt::transparent : baseBg);
        vp.setColor(QPalette::Window, wantTranslucent ? Qt::transparent : baseBg);
        editor->viewport()->setPalette(vp);
    }

    // Tudo abaixo num passo só do documento: cada mudança grande refazia o
    // layout na hora (no livro inteiro, centenas de ms cada); juntas, uma vez.
    QTextCursor styleStep(editor->document());
    styleStep.beginEditBlock();
    QTextBlockFormat blockFormat;
    blockFormat.setLineHeight(currentLineHeight, QTextBlockFormat::ProportionalHeight);
    // Roteiro nunca usa recuo de primeira linha (convenção de prosa) — ignora
    // a preferência global nesse caso, mesmo que o usuário tenha ligado.
    blockFormat.setTextIndent((firstLineIndentEnabled && !msScreenplay) ? 30 : 0);
    // Roteiro: o espaço entre linhas é do elemento (Personagem colado na fala,
    // linha em branco antes da ação) — ScreenplayFormat cuida, logo abaixo.
    if (!msScreenplay) {
        blockFormat.setTopMargin(paragraphSpacingBefore);
        blockFormat.setBottomMargin(paragraphSpacingAfter);
    }
    // Aplica alinhamento default do projeto (0 = não definido = não sobrescreve).
    if (projectModel && !msScreenplay) {
        const int defAlign = isManuscriptDoc
            ? projectModel->defaultManuscriptAlignment()
            : projectModel->defaultDrawerAlignment();
        if (defAlign != 0)
            blockFormat.setAlignment(static_cast<Qt::Alignment>(defAlign));
    }
    mergeBlockFormatWhereNeeded(editor->document(), blockFormat);
    // O bloco da quebra de cena ganha espaço próprio e perde o recuo (senão o
    // desenho sai torto). Margem do <hr> não vai pro arquivo. No roteiro a
    // quebra é invisível: o cabeçalho de cena já separa.
    if (msScreenplay) ScreenplayFormat::compactSceneBreaks(editor->document(), false);
    else SceneBreaks::applySpacing(editor->document(), false);
    // livro inteiro: a abertura de capítulo volta a ter o respiro dela
    if (editorHost && editorHost->isBook()) BookSeams::applySpacing(editor->document(), false);

    // Aplica a cor de texto do tema em todo o documento (charFormat foreground
    // sobrepõe palette nos blocos já existentes; sem isso, texto fica preso na
    // cor antiga ao trocar de tema).
    applyTextColor();

    // Força fonte/tamanho em todos os fragmentos — charFormats inline do HTML
    // (carregados do Mira 1) sobrepõem setDefaultFont e ignoram a escolha do usuário.
    applyEditorFont();
    styleStep.endEditBlock();

    // Documento vazio de roteiro: já entra formatado como Cena, pronto pro
    // usuário digitar "INT. ..." sem precisar dar Tab antes. Com texto, cada
    // linha recebe a geometria do seu elemento.
    if (msScreenplay) {
        const bool wasModified = editor->document()->isModified();
        if (editor->document()->isEmpty()) {
            QTextCursor c(editor->document());
            ScreenplayFormat::applyBlockFormat(c, ScreenplayElement::Scene);
        } else {
            ScreenplayFormat::normalizeDocument(editor->document());
        }
        editor->document()->setModified(wasModified);
        // Roteiro aberto pela primeira vez (ou escrito antes desta versão): os
        // cabeçalhos viram cenas do Qenna. Depois do carregamento terminar —
        // aqui ainda pode ser o meio da troca de documento.
        QTimer::singleShot(0, this, [this]() {
            if (!editor || !editor->isScreenplayMode() || !editorHost) return;
            if (ScreenplayFormat::ensureSceneBreaks(editor->document(), false) <= 0) return;
            ScreenplayFormat::compactSceneBreaks(editor->document(), true);
            editorHost->syncEditorToCache();
            sceneDetectTimer->stop();
            const QStringList keys = editorHost->isBook() ? editorHost->bookKeys() : QStringList{ editorHost->activeKey() };
            for (const QString& k : keys) { sceneDetectKey = k; detectScenesForPending(); }
        });
        const QHash<QString, QString> cast = screenplayCastCues();
        QSet<QString> cues;
        for (auto it = cast.cbegin(); it != cast.cend(); ++it) cues.insert(it.key());
        editor->setScreenplayCues(cues);
        if (screenplayCompleter) {
            screenplayCompleter->setCast(cast);
            screenplayCompleter->setLocations(screenplayLocations());
        }
    }
    updateScreenplayGuide();

    if (spellHighlighter) spellHighlighter->resume();
}

void MainWindow::applyTextColor()
{
    if (!editor || !editor->document()) return;

    QColor textColor = baseTextColor;
    textColor.setAlpha(focusModeEnabled ? 100 : 255);

    QPalette p = editor->palette();
    p.setColor(QPalette::Text, textColor);
    editor->setPalette(p);
    if (spellHighlighter) spellHighlighter->setTypistInk(textColor);

    const bool wasModified = editor->document()->isModified();
    QTextDocument* doc = editor->document();

    // Fast path: sem markers salvos para este doc, aplica foreground globalmente
    // num único mergeCharFormat em vez de iterar fragmento por fragmento.
    const QString activeKey = editorHost ? editorHost->activeKey() : QString();
    bool hasMarkers = markerStore && markerStore->hasMarkersForKey(activeKey);
    if (markerStore && editorHost && editorHost->isBook())
        for (const QString& k : editorHost->bookKeys()) hasMarkers = hasMarkers || markerStore->hasMarkersForKey(k);
    // Com marcadores, o trecho marcado ganha o preto/branco que contrasta com o
    // destaque; sem eles, tudo na cor do tema. Só muda o que ainda não está.
    mergeCharFormatsWhereNeeded(doc, [&](const QTextCharFormat& existing) {
        QColor fg = textColor;
        if (hasMarkers) {
            const QBrush bgBrush = existing.background();
            if (bgBrush.style() != Qt::NoBrush && bgBrush.color().alpha() > 0)
                fg = MarkerStore::pickContrastingFg(bgBrush.color());
        }
        QTextCharFormat fmt;
        fmt.setForeground(fg);
        return fmt;
    });
    doc->setModified(wasModified);

    if (editor->viewport()) editor->viewport()->update();
}

// A "cara" da folha no modo de página: o que muda onde o texto quebra de folha.
// Vazia = modo de página desligado (o contador volta a ser palavras / 250).
QString MainWindow::sheetStamp() const
{
    if (!editor || !editor->isPageMode()) return QString();
    const int msAlign = projectModel ? projectModel->defaultManuscriptAlignment() : 0;
    const int drAlign = projectModel ? projectModel->defaultDrawerAlignment() : 0;
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9")
        .arg(currentFontFamily).arg(currentFontSize).arg(currentLineHeight)
        .arg(int(firstLineIndentEnabled)).arg(paragraphSpacingBefore).arg(paragraphSpacingAfter)
        .arg(qRound(editor->document()->pageSize().width())).arg(editor->pagePitch())
        .arg(QStringLiteral("%1/%2").arg(msAlign).arg(drAlign));
}

// Monta o HTML num documento por fora do jeito que o applyEditorStyle monta o
// do editor (fonte, entrelinha, recuo, espaço entre parágrafos, alinhamento,
// quebra de cena e a folha do modo de página) e conta as folhas.
int MainWindow::sheetsLikeEditor(const QString& html, bool manuscript) const
{
    if (!editor) return 0;
    QTextDocument d;
    d.setUndoRedoEnabled(false);
    d.setDefaultFont(sizedFont(currentFontFamily, currentFontSize));
    const int defAlign = projectModel
        ? (manuscript ? projectModel->defaultManuscriptAlignment() : projectModel->defaultDrawerAlignment())
        : 0;
    QTextOption opt = editor->document()->defaultTextOption();
    opt.setAlignment(defAlign != 0 ? static_cast<Qt::Alignment>(defAlign) : Qt::AlignLeft);
    d.setDefaultTextOption(opt);
    d.setIndentWidth(editor->document()->indentWidth());
    d.setHtml(html);
    d.setDocumentMargin(editor->document()->documentMargin());
    d.setPageSize(QSizeF(editor->document()->pageSize().width(), editor->pagePitch()));
    QTextCursor c(&d);
    c.select(QTextCursor::Document);
    QTextBlockFormat bf;
    bf.setLineHeight(currentLineHeight, QTextBlockFormat::ProportionalHeight);
    bf.setTextIndent(firstLineIndentEnabled ? 30 : 0);
    bf.setTopMargin(paragraphSpacingBefore);
    bf.setBottomMargin(paragraphSpacingAfter);
    if (defAlign != 0) bf.setAlignment(static_cast<Qt::Alignment>(defAlign));
    c.mergeBlockFormat(bf);
    SceneBreaks::applySpacing(&d, false);
    QTextCharFormat cf;
    cf.setFontFamilies({currentFontFamily});
    cf.setFontPointSize(currentFontSize);
    QTextCharFormat sizeOnly;
    sizeOnly.setFontPointSize(currentFontSize);
    mergeCharFormatsWhereNeeded(&d, [&cf, &sizeOnly](const QTextCharFormat& have) {
        return TrechoFont::isTrecho(have) ? sizeOnly : cf;
    });
    return SpellEditor::sheetsIn(&d, editor->pagePitch());
}

void MainWindow::applyEditorFont()
{
    if (!editor || !editor->document()) return;
    const bool wasModified = editor->document()->isModified();
    QTextDocument* doc = editor->document();
    QTextCharFormat fmt;
    const bool isMs = editorHost &&
        (editorHost->viewMode().type == EditorHost::ChapterDoc ||
         editorHost->viewMode().type == EditorHost::SceneDoc ||
         editorHost->viewMode().type == EditorHost::BookDoc);
    const bool scrpl = isMs && projectModel && projectModel->isScreenplay();
    fmt.setFontFamilies({scrpl ? QStringLiteral("Courier New") : currentFontFamily});
    fmt.setFontPointSize(scrpl ? 12.0 : currentFontSize);
    // Trecho com fonte própria (a carta, a mensagem) fica com a dele: só o
    // tamanho acompanha o projeto.
    QTextCharFormat sizeOnly;
    sizeOnly.setFontPointSize(fmt.fontPointSize());
    mergeCharFormatsWhereNeeded(doc, [&fmt, &sizeOnly](const QTextCharFormat& have) {
        return TrechoFont::isTrecho(have) ? sizeOnly : fmt;
    });
    doc->setModified(wasModified);
}

void MainWindow::importFountainIntoProject(const QString& path)
{
    // Projeto de roteiro recém-criado + um .fountain: cada seção (#) vira uma
    // sequência (capítulo), cada cabeçalho vira cena, e quem tem 2 falas ou
    // mais entra no elenco (figurante de uma fala só continua figurante).
    QFile f(path);
    if (!projectModel || !f.open(QIODevice::ReadOnly)) return;
    const Fountain::Document doc = Fountain::parse(QString::fromUtf8(f.readAll()));
    if (doc.chapters.isEmpty()) return;

    Manuscript ms;
    ms.id = ProjectModel::uid();
    ms.title = projectModel->projectName();
    ms.html = QStringLiteral("<p></p>");
    projectModel->addManuscript(ms);
    projectModel->setActiveManuscriptId(ms.id);
    ProjectStorage::ensureManuscriptDirs(projectRoot, ms.id);

    QString firstChapter;
    for (int i = 0; i < doc.chapters.size(); ++i) {
        const Fountain::Chapter& fc = doc.chapters.at(i);
        Chapter c;
        c.id = ProjectModel::uid();
        c.manuscriptId = ms.id;
        c.title = fc.title.isEmpty() ? tr("Sequência %1").arg(i + 1) : fc.title;
        c.order = i;
        c.file = ProjectModel::chapterDefaultFile(ms.id, c.id);
        const QString html = Fountain::chapterHtml(fc.lines);
        c.scenes = ProjectModel::buildScenesFromHtml(html, {});
        const QStringList segs = SceneUtils::splitHtmlIntoScenes(html);
        for (int k = 0; k < c.scenes.size() && k < segs.size(); ++k) {
            const QString heading = ScreenplayFormat::firstSceneHeading(segs.at(k));
            if (!heading.isEmpty()) c.scenes[k].title = heading;
        }
        projectModel->addChapter(c);
        ProjectStorage::writeChapter(projectRoot, c.file, html);
        if (firstChapter.isEmpty()) firstChapter = c.id;
    }
    projectModel->setActiveChapterId(firstChapter);

    if (!elementsStore) return;
    QString charDrawer;
    for (const Drawer& d : projectModel->drawers())
        if (d.drawerElementType == QLatin1String("character")) { charDrawer = d.key; break; }
    if (charDrawer.isEmpty()) return;   // modelo em branco: sem gaveta de personagens
    for (const auto& cue : doc.characters()) {
        if (cue.second < 2) continue;
        // "DONA CIDA" → "Dona Cida"
        QStringList words = cue.first.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (QString& w : words) w[0] = w.at(0).toUpper();
        Element e;
        e.name = words.join(QLatin1Char(' '));
        e.type = QStringLiteral("character");
        e.icon = QStringLiteral("user");
        const QString id = elementsStore->addElement(e);
        DrawerItem it;
        it.id = ProjectModel::uid();
        it.title = e.name;
        it.elementType = e.type;
        it.elementId = id;
        it.hasInlineHtml = true;
        it.html = QStringLiteral("<p></p>");
        projectModel->addDrawerItem(charDrawer, it);
    }
    elementsStore->save();
}

void MainWindow::updateScreenplayGuide()
{
    if (!docHeader) return;
    if (!editor || !editor->isScreenplayMode()) {
        docHeader->setScreenplayGuide(false);
        return;
    }
    const QTextCursor c = editor->textCursor();
    const QString text = c.block().text();
    docHeader->setScreenplayGuide(true, ScreenplayFormat::detect(c.blockFormat(), text),
                                  text.trimmed().isEmpty());
}

QHash<QString, QString> MainWindow::screenplayCastCues() const
{
    // Nome completo, primeiro nome e apelidos do elenco, em caixa alta, cada um
    // apontando pro nome do personagem: é o que faz "CIDA" numa linha de ação
    // virar Personagem no Enter, e o que o autocompletar mostra do lado.
    QHash<QString, QString> cues;
    if (!elementsStore) return cues;
    for (const Element& e : elementsStore->elements()) {
        if (e.type != QLatin1String("character")) continue;
        const QString name = e.name.simplified();
        const QString full = name.toUpper();
        if (full.isEmpty()) continue;
        cues.insert(full, QString());
        const QString first = full.section(QLatin1Char(' '), 0, 0);
        if (first != full && !cues.contains(first)) cues.insert(first, name);
        for (const QString& a : e.aliases) {
            const QString alias = a.simplified().toUpper();
            if (!alias.isEmpty() && alias != full) cues.insert(alias, name);
        }
    }
    return cues;
}

QMap<QString, int> MainWindow::screenplayLocations() const
{
    // Locais de todos os cabeçalhos de cena do roteiro, com quantas cenas cada
    // um tem. O documento aberto fica de fora: o autocompletar lê ele ao vivo.
    QMap<QString, int> locs;
    if (!projectModel || !projectModel->isScreenplay()) return locs;
    const auto vm = editorHost ? editorHost->viewMode() : EditorHost::ViewMode();
    for (const Chapter& ch : projectModel->chapters()) {
        if (ch.id == vm.chapterId) continue;
        const QString key = DocCache::chapterKey(ch.manuscriptId, ch.id);
        QString html;
        if (docCache && docCache->has(key)) html = docCache->get(key);
        else if (!ch.file.isEmpty()) html = ProjectStorage::readChapter(projectRoot, ch.file);
        if (html.isEmpty()) continue;
        QTextDocument doc;
        doc.setHtml(html);
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
            if (ScreenplayFormat::detect(b.blockFormat(), b.text()) != ScreenplayElement::Scene) continue;
            const QString loc = ScreenplayFormat::sceneLocation(b.text());
            if (!loc.isEmpty()) locs[loc] += 1;
        }
    }
    return locs;
}

void MainWindow::applyProjectTypeDefaults()
{
    if (!projectModel) return;
    // Antes centralizava todo o manuscrito em roteiro (aproximação crua, sem
    // elementos de verdade). Agora Cena/Ação já nascem flush-left via
    // ScreenplayFormat — o alinhamento padrão de bloco (0 = Qt::AlignLeft)
    // já está certo, não precisa mais forçar nada aqui.
    applyEditorStyle();
}

void MainWindow::onAlignmentRequested(Qt::Alignment alignment, TopToolbar::AlignScope scope)
{
    if (!editor || !projectModel) return;

    // Aplica ao documento inteiro (seleção existente é preservada depois).
    // Roteiro fica de fora: cada elemento tem o seu alinhamento.
    auto applyToCurrentDoc = [this, alignment]() {
        if (editor->isScreenplayMode()) return;
        const QTextCursor saved = editor->textCursor();
        QTextCursor cur(editor->document());
        cur.select(QTextCursor::Document);
        QTextBlockFormat fmt;
        fmt.setAlignment(alignment);
        cur.mergeBlockFormat(fmt);
        editor->setTextCursor(saved);   // restaura posição/seleção original
    };

    switch (scope) {
    case TopToolbar::AlignScope::ThisDoc:
        applyToCurrentDoc();
        break;

    case TopToolbar::AlignScope::AllDocs:
        projectModel->setDefaultManuscriptAlignment(static_cast<int>(alignment));
        projectModel->setDefaultDrawerAlignment(static_cast<int>(alignment));
        applyToCurrentDoc();
        break;

    case TopToolbar::AlignScope::Manuscript:
        projectModel->setDefaultManuscriptAlignment(static_cast<int>(alignment));
        applyToCurrentDoc();
        break;

    case TopToolbar::AlignScope::Drawers:
        projectModel->setDefaultDrawerAlignment(static_cast<int>(alignment));
        // Não altera o doc atual (pode ser manuscrito).
        break;
    }

    if (toolbar) toolbar->setCurrentAlignment(alignment);
    if (projectSaver) projectSaver->saveProject();
}

void MainWindow::setFontFamily(const QString &family)
{
    currentFontFamily = family;
    if (projectModel) projectModel->setFontFamily(family);
    applyEditorStyle();
    if (characterSheetPanel && characterSheetPanel->isVisible())
        characterSheetPanel->setContentFont(sizedFont(currentFontFamily, currentFontSize));
    if (refMenuPanel) refMenuPanel->setEditorFontFamily(currentFontFamily);
}

void MainWindow::setTrechoFont(const QString &family)
{
    if (!editor) return;
    QTextCharFormat fmt;
    const bool toProject = family.isEmpty() || family == currentFontFamily;
    fmt.setFontFamilies(toProject
        ? QStringList{ currentFontFamily }          // escolher a do projeto = voltar a ela
        : TrechoFont::familiesFor(family));
    // "Voltar à fonte do projeto" com o cursor dentro de uma carta, sem
    // seleção: a carta inteira volta (o trecho contínuo com aquela fonte,
    // mesmo atravessando parágrafos), não só o que for digitado depois.
    const QString here = TrechoFont::familyOf(editor->currentCharFormat());
    if (toProject && !editor->textCursor().hasSelection() && !here.isEmpty()) {
        QTextDocument* doc = editor->document();
        struct Frag { int from, to; bool match; };
        QVector<Frag> frags;
        for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (f.isValid() && f.length() > 0)
                    frags.append({ f.position(), f.position() + f.length(),
                                   TrechoFont::familyOf(f.charFormat()) == here });
            }
        const int pos = editor->textCursor().position();
        int at = -1;
        for (int i = 0; i < frags.size(); ++i)
            if (frags[i].match && frags[i].from < pos && pos <= frags[i].to) { at = i; break; }
        if (at < 0)
            for (int i = 0; i < frags.size(); ++i)
                if (frags[i].match && frags[i].from <= pos && pos < frags[i].to) { at = i; break; }
        if (at >= 0) {
            int lo = at, hi = at;
            // vizinho colado (ou separado só pela quebra de parágrafo)
            while (lo > 0 && frags[lo - 1].match && frags[lo].from - frags[lo - 1].to <= 1) --lo;
            while (hi + 1 < frags.size() && frags[hi + 1].match && frags[hi + 1].from - frags[hi].to <= 1) ++hi;
            QTextCursor c(doc);
            c.setPosition(frags[lo].from);
            c.setPosition(frags[hi].to, QTextCursor::KeepAnchor);
            c.mergeCharFormat(fmt);
        }
    }
    // Com seleção: só ela. Sem seleção: o que for digitado daqui em diante.
    editor->mergeCurrentCharFormat(fmt);
    editor->setFocus();
    syncInlineFormatButtons();
}

void MainWindow::setFontSize(qreal pt)
{
    currentFontSize = pt;
    if (projectModel) projectModel->setFontSize(pt);
    applyEditorStyle();
    if (characterSheetPanel && characterSheetPanel->isVisible())
        characterSheetPanel->setContentFont(sizedFont(currentFontFamily, currentFontSize));
}

void MainWindow::setLineHeight(int percent)
{
    currentLineHeight = percent;
    if (projectModel) projectModel->setLineHeightPercent(percent);
    applyEditorStyle();
}

void MainWindow::setFirstLineIndent(bool enabled)
{
    firstLineIndentEnabled = enabled;
    if (projectModel) projectModel->setFirstLineIndentEnabled(enabled);
    applyEditorStyle();
}

void MainWindow::setParagraphSpacingBefore(int px)
{
    paragraphSpacingBefore = px;
    if (projectModel) projectModel->setParagraphSpacingBefore(px);
    applyEditorStyle();
}

void MainWindow::setParagraphSpacingAfter(int px)
{
    paragraphSpacingAfter = px;
    if (projectModel) projectModel->setParagraphSpacingAfter(px);
    applyEditorStyle();
}

void MainWindow::setBold(bool enabled)
{
    if (!editor) return;
    QTextCharFormat fmt;
    fmt.setFontWeight(enabled ? QFont::Bold : QFont::Normal);
    QTextCursor cursor = editor->textCursor();
    if (!cursor.hasSelection()) cursor.select(QTextCursor::WordUnderCursor);
    cursor.mergeCharFormat(fmt);
    editor->mergeCurrentCharFormat(fmt);
}

void MainWindow::setItalic(bool enabled)
{
    if (!editor) return;
    QTextCharFormat fmt;
    fmt.setFontItalic(enabled);
    QTextCursor cursor = editor->textCursor();
    if (!cursor.hasSelection()) cursor.select(QTextCursor::WordUnderCursor);
    cursor.mergeCharFormat(fmt);
    editor->mergeCurrentCharFormat(fmt);
}

void MainWindow::setUnderline(bool enabled)
{
    if (!editor) return;
    QTextCharFormat fmt;
    fmt.setFontUnderline(enabled);
    QTextCursor cursor = editor->textCursor();
    if (!cursor.hasSelection()) cursor.select(QTextCursor::WordUnderCursor);
    cursor.mergeCharFormat(fmt);
    editor->mergeCurrentCharFormat(fmt);
}

void MainWindow::setStrikethrough(bool enabled)
{
    if (!editor) return;
    QTextCharFormat fmt;
    fmt.setFontStrikeOut(enabled);
    QTextCursor cursor = editor->textCursor();
    if (!cursor.hasSelection()) cursor.select(QTextCursor::WordUnderCursor);
    cursor.mergeCharFormat(fmt);
    editor->mergeCurrentCharFormat(fmt);
}

void MainWindow::syncInlineFormatButtons()
{
    if (!editor) return;
    const QTextCharFormat fmt = editor->currentCharFormat();
    const bool b = fmt.fontWeight() > QFont::Normal;
    const bool i = fmt.fontItalic();
    const bool u = fmt.fontUnderline();
    const bool s = fmt.fontStrikeOut();
    if (toolbar) {
        toolbar->setBoldChecked(b);
        toolbar->setItalicChecked(i);
        toolbar->setUnderlineChecked(u);
        toolbar->setStrikethroughChecked(s);
        Qt::Alignment curAlign = editor->textCursor().blockFormat().alignment();
        if (!curAlign) curAlign = editor->document()->defaultTextOption().alignment();
        if (!curAlign) curAlign = Qt::AlignLeft;
        toolbar->setCurrentAlignment(curAlign);
        toolbar->setTrechoFontFamily(TrechoFont::familyOf(fmt));
    }
    if (selBoldBtn)      selBoldBtn->setChecked(b);
    if (selItalicBtn)    selItalicBtn->setChecked(i);
    if (selUnderlineBtn) selUnderlineBtn->setChecked(u);
    if (selStrikeBtn)    selStrikeBtn->setChecked(s);
}

void MainWindow::setFocusMode(bool enabled)
{
    focusModeEnabled = enabled;

    // Persiste a preferência — ao reabrir o app, o modo foco volta como estava.
    QSettings().setValue(QStringLiteral("editor/focusMode"), enabled);

    // Atualiza a cor base do texto em todo o documento (dim ou full).
    applyTextColor();

    if (enabled) {
        connect(editor, &QTextEdit::cursorPositionChanged, this, &MainWindow::updateFocusedBlock);
        connect(editor, &QTextEdit::textChanged, this, &MainWindow::updateFocusedBlock);
        connect(editor, &QTextEdit::selectionChanged, this, &MainWindow::updateFocusedBlock);
        updateFocusedBlock();
    } else {
        disconnect(editor, &QTextEdit::cursorPositionChanged, this, &MainWindow::updateFocusedBlock);
        disconnect(editor, &QTextEdit::textChanged, this, &MainWindow::updateFocusedBlock);
        disconnect(editor, &QTextEdit::selectionChanged, this, &MainWindow::updateFocusedBlock);
        setEditorSelectionsLayer(QStringLiteral("focus"), {});
    }
}

void MainWindow::updateFocusedBlock()
{
    // Com o Ctrl segurado ("ver os links"), o foco fica suspenso — não recompõe.
    if (refHighlightActive) { setEditorSelectionsLayer(QStringLiteral("focus"), {}); return; }

    QList<QTextEdit::ExtraSelection> selections;
    QTextBlock block = editor->textCursor().block();
    if (!block.isValid()) {
        setEditorSelectionsLayer(QStringLiteral("focus"), selections);
        return;
    }

    QColor focused = baseTextColor;
    focused.setAlpha(255);

    // Funde fragmentos contíguos numa única seleção, pulando (e quebrando o run em)
    // fragmentos com background de marker — senão o foreground da ExtraSelection
    // sobrepõe o foreground de contraste do marker e o texto highlighted vira a cor
    // do tema, invisível contra o fundo claro do marker.
    // A fusão também conserta o foco depois de uma menção: uma ExtraSelection que
    // começa EXATAMENTE no fim de um anchor não renderizava (o Qt não aplicava o
    // foreground ali). Cobrindo o trecho inteiro sem fronteira no limite do anchor,
    // o foco pega na linha toda.
    int runStart = -1;
    int runEnd = -1;
    auto flushRun = [&]() {
        if (runStart < 0) return;
        QTextEdit::ExtraSelection sel;
        sel.format.setForeground(focused);
        sel.cursor = QTextCursor(editor->document());
        sel.cursor.setPosition(runStart);
        sel.cursor.setPosition(runEnd, QTextCursor::KeepAnchor);
        selections.append(sel);
        runStart = runEnd = -1;
    };
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment frag = it.fragment();
        if (!frag.isValid() || frag.length() == 0) continue;
        const QBrush bg = frag.charFormat().background();
        const bool skipped = (bg.style() != Qt::NoBrush && bg.color().alpha() > 0);
        if (skipped) { flushRun(); continue; }

        if (runStart < 0) runStart = frag.position();
        runEnd = frag.position() + frag.length();
    }
    flushRun();
    setEditorSelectionsLayer(QStringLiteral("focus"), selections);
}

void MainWindow::navigateAdjacentChapter(int dir)
{
    if (!projectModel) return;
    const EditorHost::ViewMode vm = editorHost->viewMode();
    if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) return;

    // Capítulos do manuscrito ativo em ordem de lista
    QList<Chapter> chapters;
    for (const auto& c : projectModel->chapters())
        if (c.manuscriptId == vm.manuscriptId) chapters.append(c);
    if (chapters.isEmpty()) return;

    int idx = -1;
    for (int i = 0; i < chapters.size(); ++i)
        if (chapters[i].id == vm.chapterId) { idx = i; break; }
    if (idx == -1) return;

    const int target = idx + dir;
    if (target < 0 || target >= chapters.size()) return;

    EditorHost::ViewMode next;
    next.type        = EditorHost::ChapterDoc;
    next.manuscriptId = vm.manuscriptId;
    next.chapterId   = chapters[target].id;

    m_autoNavCooldown = true;
    editorHost->setViewMode(next);

    // Ao ir para frente, o doc já carrega no topo (padrão do QTextEdit).
    // Ao ir para trás, aguarda o layout finalizar via documentSizeChanged para
    // rolar até o final — evita o delay visível de singleShot com valor fixo.
    if (dir < 0) {
        connect(editor->document()->documentLayout(),
                &QAbstractTextDocumentLayout::documentSizeChanged,
                this, [this](const QSizeF&) {
            QTimer::singleShot(0, this, [this]() {
                editor->verticalScrollBar()->setValue(
                    editor->verticalScrollBar()->maximum());
                m_autoNavCooldown = false;
            });
        }, Qt::SingleShotConnection);
    } else {
        QTimer::singleShot(0, this, [this]() { m_autoNavCooldown = false; });
    }
}

void MainWindow::setReadMode(bool enabled)
{
    if (mesaPanel) mesaPanel->snapClosed();   // a barra vai sumir ou voltar
    readModeEnabled = enabled;
    // Preferencia, nao estado de sessao: o modo focado fica ligado ate o usuario
    // desligar, inclusive entre aberturas do app.
    QSettings().setValue(QStringLiteral("ui/readMode"), enabled);

    // Painéis flutuantes que somem no modo focado.
    if (drawerListPanel) drawerListPanel->hide();
    if (manuscriptPanel) manuscriptPanel->hide();
    if (projectDrawerPanel) projectDrawerPanel->hide();
    if (refMenuPanel && refMenuPanel->isVisible()) refMenuPanel->hide();
    if (leftBar) leftBar->clearSelection();

    if (enabled) {
        // Toolbar flutuante: esconder o holder inteiro libera o topo da janela.
        if (toolbarHolder) toolbarHolder->hide();
        if (leftBar) leftBar->setChromeHidden(true);
        if (rightBar) rightBar->setAutoHide(true);
        if (wordCountPanel) wordCountPanel->hide();

        // Hotzones finas e transparentes pra revelar cada barra no hover.
        if (!readModeHotTop) {
            readModeHotTop = new QWidget(this);
            readModeHotTop->setObjectName(QStringLiteral("readModeHotTop"));
            readModeHotTop->setAttribute(Qt::WA_NoSystemBackground, true);
            readModeHotTop->installEventFilter(this);
        }
        if (!readModeHotLeft && editorContainer) {
            readModeHotLeft = new QWidget(editorContainer);
            readModeHotLeft->setObjectName(QStringLiteral("readModeHotLeft"));
            readModeHotLeft->setAttribute(Qt::WA_NoSystemBackground, true);
            readModeHotLeft->installEventFilter(this);
        }
        positionReadModeHotzones();
        if (readModeHotTop) { readModeHotTop->show(); readModeHotTop->raise(); }
        if (readModeHotLeft) { readModeHotLeft->show(); readModeHotLeft->raise(); }
    } else {
        if (toolbarHolder) {
            toolbarHolder->show();
            toolbarHolder->raise();
        }
        if (leftBar) leftBar->setChromeHidden(false);
        if (rightBar) rightBar->setAutoHide(false);
        if (wordCountPanel && hasProjectLoaded()) {
            wordCountPanel->show();
            positionWordCountPanel();
        }
        if (readModeHotTop) readModeHotTop->hide();
        if (readModeHotLeft) readModeHotLeft->hide();
        // Recuos agendados nao fazem mais sentido fora do modo focado.
        cancelChromeHide(toolbarHolder);
        cancelChromeHide(leftBar);
    }

    // Aqui, e nao dentro dos ramos: a chrome ja terminou de sumir/voltar, entao
    // a folha e medida contra a viewport definitiva. Antes so a margem era
    // atualizada e a coluna do editor ficava com a altura da configuracao
    // anterior — a pagina "encolhia" e o QScrollArea a centralizava, deixando
    // faixas vazias em cima e embaixo.
    relayoutEditorForChrome();

    if (editor) editor->setFocus();
}

void MainWindow::positionReadModeHotzones()
{
    if (readModeHotTop) {
        // Hotzone de revelar a TopToolbar escondida no modo focado — cobre o
        // lado onde ela mora (topo, ou a lateral direita se estiver vertical).
        if (toolbar && toolbar->isVertical())
            readModeHotTop->setGeometry(width() - 6, 0, 6, height());
        else
            readModeHotTop->setGeometry(0, 0, width(), 6);
        readModeHotTop->raise();
    }
    if (readModeHotLeft && editorContainer) {
        // A faixa que revela a barra no modo focado tem que ficar na borda ONDE A
        // BARRA ESTA, senao encostar no canto errado nao revela nada.
        const bool onRight = (leftBar && leftBar->barSide() == Qt::RightEdge);
        readModeHotLeft->setGeometry(onRight ? editorContainer->width() - 6 : 0, 0,
                                     6, editorContainer->height());
        readModeHotLeft->raise();
    }
}

void MainWindow::runRepetitionScan()
{
    if (!editor) return;
    if (!repetitionsOn) {
        setEditorSelectionsLayer(QStringLiteral("repetitions"), {});
        return;
    }

    RepetitionDetector det;
    det.setProximity(repetitionProximity);

    QString lang = projectModel ? projectModel->spellLanguage() : QString();
    if (lang.isEmpty()) lang = QStringLiteral("pt_BR");
    det.setLanguage(lang);

    // ── Advérbio em -mente/-ment: PT, ES, IT e FR, e só com corretor ──
    // Nas quatro línguas o advérbio é o adjetivo + sufixo ("lenta" ->
    // "lentamente", "lente" -> "lentement"), então a pergunta é se o dicionário
    // reconhece a base. Testado contra o hunspell: 16/16 advérbios e 0/24 falsos
    // em português, 6/6 e 0/8 em espanhol, 38/39 e 0/17 em italiano, 32/34 e
    // 0/38 em francês. IT e FR têm regra própria — ver adverbioItalianoOuFrances.
    //
    // FORA de propósito:
    //  - inglês: o -ly forma advérbio ("quick" -> "quickly") E adjetivo
    //    ("friend" -> "friendly"); nenhuma regra olhando só a palavra separa os
    //    dois. Lá o detector fica só com repetição de palavra idêntica.
    //  - corretor desligado: SpellChecker::isCorrect() responde VERDADEIRO para
    //    qualquer coisa, e a regra aceitaria "experi" como palavra.
    const QString lang2 = lang.left(2).toLower();
    SpellChecker* sc = editor->spellChecker();
    const bool italianoOuFrances = lang2 == QLatin1String("it") || lang2 == QLatin1String("fr");
    if (sc && sc->isEnabled()
        && (lang2 == QLatin1String("pt") || lang2 == QLatin1String("es") || italianoOuFrances)) {
        if (adverbCacheLang != sc->language()) {
            adverbCache.clear();
            adverbCacheLang = sc->language();
        }
        det.setAdverbTest([this, sc, lang2, italianoOuFrances](const QString& w) -> bool {
            const QString sufixo = lang2 == QLatin1String("fr") ? QStringLiteral("ment")
                                                                : QStringLiteral("mente");
            if (!w.endsWith(sufixo)) return false;
            const auto emCache = adverbCache.constFind(w);
            if (emCache != adverbCache.constEnd()) return emCache.value();

            if (italianoOuFrances) {
                const bool r = adverbioItalianoOuFrances(sc, w, lang2);
                adverbCache.insert(w, r);
                return r;
            }

            bool adverbio = false;
            // Forma verbal nunca é advérbio: "atormente" tem a base "ator", que
            // existe, mas o dicionário sabe que a palavra vem de "atormentar".
            // Sem esta checagem ela passava — foi pega testando antes de ligar.
            bool verbo = false;
            for (const QString& raiz : sc->stemsOf(w)) {
                if (raiz == w || raiz.size() < 3) continue;
                if (raiz.endsWith(QLatin1String("ar")) || raiz.endsWith(QLatin1String("er"))
                    || raiz.endsWith(QLatin1String("ir"))) {
                    verbo = true;
                    break;
                }
            }
            const QString base = w.left(w.size() - sufixo.size());
            // Base com 4+ letras: abaixo disso sobra "se" (semente), "de"
            // (demente), "ali" (alimente) — palavras reais que não são o
            // adjetivo de advérbio nenhum.
            if (!verbo && base.size() >= 4) {
                if (sc->isCorrect(base)) {
                    adverbio = true;
                } else {
                    // O português tira o acento ao formar o advérbio ("rápida"
                    // -> "rapidamente"); a base crua não existe, mas o corretor
                    // sugere a forma acentuada.
                    auto semAcento = [](const QString& s) {
                        const QString d = s.toLower().normalized(QString::NormalizationForm_D);
                        QString o;
                        for (const QChar& c : d)
                            if (c.category() != QChar::Mark_NonSpacing) o.append(c);
                        return o;
                    };
                    const QString alvo = semAcento(base);
                    for (const QString& sug : sc->suggest(base)) {
                        if (semAcento(sug) == alvo) { adverbio = true; break; }
                    }
                }
            }
            adverbCache.insert(w, adverbio);
            return adverbio;
        });
    }

    // Nome de personagem/lugar repete por necessidade — a alternativa seria
    // encher o texto de pronome. Grifar isso seria só ruído azul, e o projeto
    // já sabe quais são esses nomes.
    QSet<QString> ignorar;
    if (elementsStore) {
        for (const Element& e : elementsStore->elements()) {
            const QString nome = e.name.trimmed().toLower();
            if (!nome.isEmpty()) {
                ignorar.insert(nome);
                // "Klara Castelo" também precisa entrar como "klara" e
                // "castelo": o texto corrido usa o primeiro nome sozinho.
                for (const QString& parte : nome.split(QLatin1Char(' '), Qt::SkipEmptyParts))
                    if (parte.size() >= RepetitionDetector::kMinWordLength) ignorar.insert(parte);
            }
            for (const QString& alias : e.aliases) {
                const QString a = alias.trimmed().toLower();
                if (!a.isEmpty()) ignorar.insert(a);
            }
        }
    }
    det.setIgnoredWords(ignorar);

    // Texto do EDITOR, não do disco: o autor quer ver a repetição que acabou
    // de escrever, antes de salvar.
    const auto grupos = det.analyze(editor->toPlainText());

    // Grifo azul, em camada própria — o Modo Foco, os links de menção e a busca
    // têm as suas, e o helper soma todas sem um atropelar o outro.
    const int docLast = editor->document()->characterCount() - 1;
    QList<QTextEdit::ExtraSelection> sels;
    for (const RepetitionDetector::Group& g : grupos) {
        for (int i = 0; i < g.hits.size(); ++i) {
            const RepetitionDetector::Occurrence& o = g.hits.at(i);
            // A PRIMEIRA vez não é repetição — é o uso original da palavra.
            // Grifar as duas faz o texto parecer duas vezes mais problemático
            // do que é, e ainda esconde qual delas o autor deveria trocar.
            // No acúmulo de advérbios a PRIMEIRA também é grifada: ali o
            // defeito é o conjunto, não uma ocorrência culpada.
            if (i == 0 && g.kind != RepetitionDetector::AdverbPileup) continue;
            if (o.position < 0 || o.position + o.length > docLast) continue;
            QTextEdit::ExtraSelection sel;
            sel.cursor = QTextCursor(editor->document());
            sel.cursor.setPosition(o.position);
            sel.cursor.setPosition(o.position + o.length, QTextCursor::KeepAnchor);
            // Mesma armadilha do realce de leitura: accentInfoSoft é CSS e
            // QColor(rgba(...)) sai inválido = preto. Daí o grifo ter saído
            // escuro em vez de azul no primeiro teste.
            QColor grifo(Theme::accentInfo());
            grifo.setAlpha(70);
            sel.format.setBackground(grifo);
            // A cor do texto fica como está: fundo colorido JUNTO com texto
            // colorido é o que deixava a marca pesada e difícil de ler.
            // Tooltip diz POR QUE aquilo está grifado: sem isso o autor vê a
            // marca e precisa caçar sozinho a outra ocorrência.
            // Diz POR QUE está grifado. Sem isso o autor vê a marca e não tem
            // como saber o motivo: a outra metade do par está atrás, fora da
            // vista e sem grifo. Foi a primeira dúvida real no uso.
            if (g.kind == RepetitionDetector::AdverbPileup) {
                sel.format.setToolTip(tr("%1 advérbios em -mente neste trecho")
                                          .arg(g.hits.size()));
            } else {
                sel.format.setToolTip(tr("repete \"%1\", %2 palavras atrás")
                                          .arg(g.hits.at(i - 1).word)
                                          .arg(o.wordsSincePrevious));
            }
            sels.append(sel);
        }
    }
    // ── Parágrafos longos ──
    // Trazido do "Revisor Mira" do app antigo (ver a busca em C:/mira-writing),
    // que marcava o bloco inteiro com faixa laranja e tooltip "considere
    // dividir". Aqui vira fundo laranja bem fraco: o ExtraSelection não desenha
    // borda lateral, e fundo forte no parágrafo inteiro competiria com a
    // leitura. Laranja, não azul, pra não confundir com repetição.
    QColor aviso(Theme::accentWarning());
    // 10% de opacidade era invisivel na pratica. O CSS do app antigo usava
    // fundo a 8% MAIS uma faixa lateral de 3px a 60% — a faixa era o que
    // dava o sinal, e ela nao tem equivalente em ExtraSelection. Sem a
    // faixa, o fundo precisa carregar o recado sozinho.
    aviso.setAlpha(55);
    for (QTextBlock blk = editor->document()->begin(); blk.isValid(); blk = blk.next()) {
        // Conta palavras a mao, sem regex: a versao anterior usava um
        // padrao escrito com uma barra so, que em C++ nao e escape valido —
        // virava a LETRA "s", e o paragrafo era dividido nos "s" em vez dos
        // espacos. Contagem de ficcao, e o compilador nao reclama alto.
        int palavras = 0;
        bool dentroDePalavra = false;
        for (const QChar& c : blk.text()) {
            if (c.isLetterOrNumber()) {
                if (!dentroDePalavra) { ++palavras; dentroDePalavra = true; }
            } else {
                dentroDePalavra = false;
            }
        }
        if (palavras < kLongParagraphWords) continue;
        QTextEdit::ExtraSelection sel;
        sel.cursor = QTextCursor(editor->document());
        sel.cursor.setPosition(blk.position());
        sel.cursor.setPosition(blk.position() + blk.length() - 1, QTextCursor::KeepAnchor);
        sel.format.setBackground(aviso);
        sel.format.setToolTip(tr("Parágrafo longo (%1 palavras). Considere dividir.")
                                  .arg(palavras));
        sels.append(sel);
    }

    setEditorSelectionsLayer(QStringLiteral("repetitions"), sels);
}

void MainWindow::readAloudSelectionOrFromCursor()
{
    if (!editor) return;
    // Botão e popup são "toggle": clicar de novo durante a leitura para. Sem
    // isso o gesto natural de "clicar pra calar a boca" reiniciaria a leitura.
    if (readAloud && readAloud->isSpeaking()) {
        CrashLogger::log("readAloud toggle: parando");
        readAloud->stop();
        setEditorSelectionsLayer(QStringLiteral("readAloud"), {});
        if (readAloudPanel) readAloudPanel->hide();
        return;
    }
    const QTextCursor cur = editor->textCursor();
    if (cur.hasSelection()) startReadAloud(cur.selectionStart(), cur.selectionEnd());
    else startReadAloud(cur.position(), -1);
}

void MainWindow::startReadAloud(int start, int end)
{
    if (!readAloud || !readAloud->isAvailable() || !editor) return;
    readAloudExternal = false;

    // Idioma acompanha o do corretor: ouvir a própria prosa com a voz de outro
    // idioma não revisa nada. Sem voz instalada pro idioma, o controller
    // mantém a do sistema em vez de emudecer.
    QString lang = projectModel ? projectModel->spellLanguage() : QString();
    if (lang.isEmpty()) lang = QStringLiteral("pt_BR");
    readAloud->setLanguageCode(lang);

    if (readAloudPanel) {
        readAloudPanel->setStatusText(QString());
        // Ancora na linha do cursor, não numa barra: a leitura nasce de um
        // ponto do texto, e o painel perto dele é o que o olho procura.
        QRect anchor = editor->cursorRect();
        anchor.moveTopLeft(editor->viewport()->mapToGlobal(anchor.topLeft()));
        readAloudPanel->showNear(anchor, Qt::TopEdge);
        if (!readAloud->supportsWordProgress()) {
            readAloudPanel->setStatusText(
                tr("Esta voz não marca palavra por palavra — o realce acompanha a frase."));
        }
    }

    readAloudDocChars = editor->document()->characterCount();
    CrashLogger::log(QStringLiteral("readAloud inicia start=%1 end=%2 idioma=%3 docChars=%4")
                     .arg(start).arg(end).arg(lang).arg(readAloudDocChars));
    if (end >= 0) readAloud->speakRange(editor->document(), start, end);
    else readAloud->speakDocument(editor->document(), start);
}

void MainWindow::setEditorSelectionsLayer(const QString& layer,
                                          const QList<QTextEdit::ExtraSelection>& sels)
{
    if (!editor) return;
    if (sels.isEmpty()) editorSelectionLayers.remove(layer);
    else editorSelectionLayers[layer] = sels;
    QList<QTextEdit::ExtraSelection> total;
    for (auto it = editorSelectionLayers.constBegin();
         it != editorSelectionLayers.constEnd(); ++it) {
        total += it.value();
    }
    editor->setExtraSelections(total);
}

void MainWindow::onAddImageRequested()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        tr("Selecionar imagem"),
        QString(),
        tr("Imagens (*.png *.jpg *.jpeg *.gif *.bmp *.webp)") + QStringLiteral(";;")
            + tr("Todos os arquivos (*)"));
    if (path.isEmpty()) return;
    {
        // Arquivo que não abre (corrompido, extensão trocada): avisa com o
        // motivo, em vez de abrir o diálogo vazio.
        QImageReader probe(path);
        if (!probe.canRead()) {
            QMessageBox::warning(this, tr("Inserir imagem"),
                tr("O Qenna não conseguiu abrir:\n\n%1")
                    .arg(QFileInfo(path).fileName() + QStringLiteral(" (")
                         + probe.errorString() + QStringLiteral(")")));
            return;
        }
    }

    ImageInsertDialog dialog(path, this);
    if (dialog.exec() != QDialog::Accepted) return;

    // Sem recorte, a foto é copiada pra pasta de imagens do projeto (apontar pro
    // original deixava a imagem pra trás quando o projeto mudava de PC ou ia pra
    // nuvem). Com recorte, o arquivo novo, que já nasce no projeto, é o que vai.
    QString imageFile;
    const QImage cropped = dialog.croppedImage();
    if (!cropped.isNull()) {
        const QString savedPath = saveCroppedImage(cropped, path, projectRoot);
        if (savedPath.isEmpty()) {
            QMessageBox::warning(this, tr("Inserir imagem"),
                tr("Não foi possível salvar a imagem recortada. "
                   "A imagem original será inserida sem o recorte."));
        } else {
            imageFile = savedPath;
        }
    }
    if (imageFile.isEmpty()) imageFile = ProjectImages::importIntoProject(path, projectRoot);

    const QString fileUrl = QUrl::fromLocalFile(imageFile).toString();
    const int w = dialog.width();

    QTextImageFormat imgFmt;
    imgFmt.setName(fileUrl);
    imgFmt.setWidth(w);

    QTextCursor cursor = editor->textCursor();
    cursor.beginEditBlock();

    // Garantir que estamos numa linha vazia para hospedar a imagem.
    if (!cursor.block().text().isEmpty()) {
        cursor.movePosition(QTextCursor::EndOfBlock);
        cursor.insertBlock();
    }

    if (dialog.alignment() == ImageInsertDialog::Center) {
        QTextBlockFormat bf;
        bf.setAlignment(Qt::AlignHCenter);
        bf.setTextIndent(0);
        bf.setTopMargin(EditorImages::kCenterGap);
        bf.setBottomMargin(EditorImages::kCenterGap);
        cursor.setBlockFormat(bf);
        cursor.insertImage(imgFmt);

        cursor.insertBlock();
        QTextBlockFormat normalBf;
        normalBf.setAlignment(Qt::AlignLeft);
        normalBf.setTextIndent(firstLineIndentEnabled ? 30 : 0);
        cursor.setBlockFormat(normalBf);
    } else {
        QTextFrameFormat ff;
        applyFloatFrameStyle(ff, dialog.alignment() == ImageInsertDialog::Left, w);
        cursor.insertFrame(ff);
        cursor.insertImage(imgFmt);
    }

    cursor.endEditBlock();

    // Pré-registra o pixmap suavemente redimensionado para que Qt não precise
    // escalar sem SmoothPixmapTransform na hora de pintar.
    refreshImageResource(editor, QUrl(fileUrl), w);
    EditorImages::reflow(editor->document());
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // Saída de incêndio do OpenGL do Mapa (pedido do Pe): fechar segurando Shift desliga, e o app volta sem ele
    if ((QGuiApplication::queryKeyboardModifiers() & Qt::ShiftModifier) && carto::GlSpin::enabled()) {
        carto::GlSpin::setEnabled(false);
        CrashLogger::log("OpenGL do Mapa desligado: o app fechou com Shift");
    }
    // O editor do mapa grava com calma: antes de decidir se há o que salvar, o que está na espera entra.
    if (cartoPanel) cartoPanel->flushPending();
    if (criadorWindow) criadorWindow->flushGalaxy();
    if (characterSheetPanel) characterSheetPanel->flushArticles();
    if (worldStore) worldStore->flush();
    flushMesa();
    if (!projectSaver) {
        QMainWindow::closeEvent(event);
        return;
    }
    // Garante que tudo que está no editor vai pro cache antes de avaliar dirty.
    if (editorHost) editorHost->syncEditorToCache();

    // "Nova Ideia" sem projeto formalizado: salvar seria no-op (não há pra
    // onde escrever), então aqui só cabe avisar e descartar — nunca oferecer
    // "salvar" no dialog de fechamento.
    if (m_ideaDraftActive && projectRoot.isEmpty()) {
        if (!projectSaver->hasDirtyContent()) {
            QMainWindow::closeEvent(event);
            return;
        }
        const auto choice = QMessageBox::question(this, tr("Descartar rascunho?"),
            tr("Você tem uma ideia não salva. Se sair agora, o texto será perdido. "
               "Descartar mesmo assim?"),
            QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);
        if (choice != QMessageBox::Discard) {
            event->ignore();
            return;
        }
        QMainWindow::closeEvent(event);
        return;
    }

    if (!projectSaver->hasDirtyContent() && !projectSaver->isSaving()) {
        if (backupBeforeClose(event)) return;
        QMainWindow::closeEvent(event);
        return;
    }
    // Salva síncrono antes de fechar. Se falhar, oferece sair mesmo assim.
    const bool ok = projectSaver->saveProject();
    if (!ok) {
        const auto choice = QMessageBox::question(this, tr("Salvar projeto"),
            tr("Falha ao salvar o projeto:\n%1\n\nFechar mesmo assim?").arg(projectSaver->lastError()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (choice != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    if (backupBeforeClose(event)) return;
    QMainWindow::closeEvent(event);
}

namespace {
// Descanso antes da barra recuar quando o mouse sai. Sem ele a barra some no
// instante em que o ponteiro cruza a borda — inclusive quando ele so estava
// passando a caminho de um botao dela.
constexpr int kChromeHideDelayMs = 600;
constexpr int kChromeFadeMs = 160;
}

// Enquanto houver painel, menu ou popup aberto a barra NAO recua: some por baixo
// do proprio menu que ela abriu, e o usuario fica olhando pra um menu flutuando
// sozinho no meio da tela.
bool MainWindow::chromeBusy() const
{
    if (mesaPanel && mesaPanel->isOut()) return true;   // a barra é quem segura a Mesa
    // Cobre menus de QToolButton, o seletor de fonte e qualquer popup nativo,
    // sem precisar enumerar um por um.
    if (QApplication::activePopupWidget()) return true;

    const QList<const QWidget*> panels = {
        drawerListPanel, manuscriptPanel, projectDrawerPanel, refMenuPanel, pensarioPanel, statsPanel,
        ganchosPanel, trechosPanel, aiChatPanel, ambiencePanel, helpPanel, remindersPanel, settingsPanel,
        themesPanel, projectInfoPanel, characterSheetPanel, globalSearchPanel,
        timelinePanel, lousaPanel, groupsPanel, bondViewPanel,
        // Abertos pela LeftBar, mas filhos da janela (não são popup): sem eles
        // aqui, a barra recuava no modo focado com o cartão da Nova gaveta ou
        // a prévia do Info ainda em uso.
        drawerQuickPopup, projectInfoHover,
    };
    for (const QWidget* w : panels)
        if (w && w->isVisible()) return true;
    return false;
}

// Fade de opacidade. Guardamos o ponteiro da animacao pra poder cancelar uma em
// curso (mouse entrando e saindo rapido), e ele e ZERADO no finished(): com
// DeleteWhenStopped a animacao se autodestroi, e um ponteiro membro apontando
// pra ela viraria lixo. Ver o mesmo padrao em ShelfBookItem::animateYawTo.
void MainWindow::fadeChrome(QWidget* target, bool appearing, std::function<void()> onFinished)
{
    if (!target) { if (onFinished) onFinished(); return; }

    QPointer<QPropertyAnimation>& slot = (target == toolbarHolder) ? m_toolbarFade : m_leftBarFade;
    if (slot) { slot->stop(); slot.clear(); }

    auto* effect = qobject_cast<QGraphicsOpacityEffect*>(target->graphicsEffect());
    if (!effect) {
        effect = new QGraphicsOpacityEffect(target);
        target->setGraphicsEffect(effect);
    }
    effect->setOpacity(appearing ? 0.0 : effect->opacity());

    auto* anim = new QPropertyAnimation(effect, "opacity", this);
    anim->setDuration(kChromeFadeMs);
    anim->setStartValue(appearing ? 0.0 : effect->opacity());
    anim->setEndValue(appearing ? 1.0 : 0.0);
    anim->setEasingCurve(QEasingCurve::InOutQuad);
    slot = anim;
    connect(anim, &QPropertyAnimation::finished, this, [this, target, appearing, onFinished]() {
        QPointer<QPropertyAnimation>& s = (target == toolbarHolder) ? m_toolbarFade : m_leftBarFade;
        s.clear(); // a animacao se autodestroi logo em seguida
        if (!appearing) {
            if (onFinished) onFinished();
            // Opacidade de volta ao normal: quem foi escondido some por outro
            // meio (hide() ou setChromeHidden), nao por continuar transparente.
            if (auto* e = qobject_cast<QGraphicsOpacityEffect*>(target->graphicsEffect()))
                e->setOpacity(1.0);
        } else if (onFinished) {
            onFinished();
        }
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::cancelChromeHide(QWidget* bar)
{
    QTimer* t = (bar == toolbarHolder) ? m_toolbarHideTimer : m_leftBarHideTimer;
    if (t) t->stop();
}

void MainWindow::scheduleChromeHide(QWidget* bar)
{
    QTimer*& t = (bar == toolbarHolder) ? m_toolbarHideTimer : m_leftBarHideTimer;
    if (!t) {
        t = new QTimer(this);
        t->setSingleShot(true);
        t->setInterval(kChromeHideDelayMs);
        const bool isToolbar = (bar == toolbarHolder);
        connect(t, &QTimer::timeout, this, [this, isToolbar]() {
            if (isToolbar) hideToolbarChrome();
            else           hideLeftBarChrome();
        });
    }
    t->start();
}

void MainWindow::revealToolbarChrome()
{
    cancelChromeHide(toolbarHolder);
    if (!toolbarHolder || toolbarHolder->isVisible()) return;
    toolbarHolder->show();
    toolbarHolder->raise();
    fadeChrome(toolbarHolder, /*appearing=*/true);
}

void MainWindow::hideToolbarChrome()
{
    if (!readModeEnabled) return; // saiu do modo focado com recuo agendado
    if (!toolbarHolder || !toolbarHolder->isVisible()) return;
    if (chromeBusy()) { scheduleChromeHide(toolbarHolder); return; } // tenta de novo depois
    // Mouse voltou pra cima da barra no meio do caminho.
    if (toolbar && toolbar->rect().contains(toolbar->mapFromGlobal(QCursor::pos()))) return;
    fadeChrome(toolbarHolder, /*appearing=*/false, [this]() { toolbarHolder->hide(); });
}

void MainWindow::revealLeftBarChrome()
{
    cancelChromeHide(leftBar);
    if (!leftBar || !leftBar->chromeHidden()) return;
    leftBar->setChromeHidden(false);
    fadeChrome(leftBar, /*appearing=*/true);
}

void MainWindow::hideLeftBarChrome()
{
    if (!readModeEnabled) return;
    if (!leftBar || leftBar->chromeHidden()) return;
    if (chromeBusy()) { scheduleChromeHide(leftBar); return; }
    if (leftBar->rect().contains(leftBar->mapFromGlobal(QCursor::pos()))) return;
    // Mouse na faixa de etiquetas: ela é continuação da barra. Tenta de novo
    // depois, porque sair da faixa não gera Leave na barra.
    if (leftBar->labelsUnderMouse()) { scheduleChromeHide(leftBar); return; }
    fadeChrome(leftBar, /*appearing=*/false, [this]() { leftBar->setChromeHidden(true); });
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // A barra horizontal tem a largura do CONTEUDO, e o holder e dimensionado a
    // partir dela (ver layoutToolbarHolder). Varias coisas mudam essa largura
    // depois do arranque: o nome da fonte que chega quando o projeto carrega, o
    // valor do tamanho ("15.5" e mais largo que "12"), um botao colapsando pro
    // menu "...". Escutar o LayoutRequest do proprio Qt cobre todas de uma vez —
    // a alternativa seria chamar layoutToolbarHolder() em cada um desses pontos,
    // que e exatamente como se esquece o quarto. Sem isso o holder ficava com a
    // largura velha, a barra era espremida e os botoes se sobrepunham.
    if (toolbar && watched == toolbar && event->type() == QEvent::LayoutRequest)
        layoutToolbarHolder();

    // A folha assentou num lugar novo (o layout roda depois do resize da
    // coluna): o halo acompanha a folha de verdade.
    if (editor && watched == editor->parentWidget()
        && (event->type() == QEvent::Move || event->type() == QEvent::Resize)) {
        positionPageGlow();
        if (characterSheetPanel && characterSheetPanel->isVisible()) positionCharacterSheet();
        syncRibbonPageCenter();
    }
    // O DocHeader mudou de altura (etiquetas aparecendo) e a página encolheu:
    // a ficha, que mora no lugar dela, acompanha.
    if (editor && watched == editor->viewport() && event->type() == QEvent::Resize
        && characterSheetPanel && characterSheetPanel->isVisible())
        positionCharacterSheet();

    // Modo focado: a hotzone revela a barra (o conteúdo reaparece no espaço
    // já reservado, sem reflow); sair da barra a esconde de novo.
    if (readModeEnabled) {
        if (watched == readModeHotTop && event->type() == QEvent::Enter) {
            revealToolbarChrome();
            return false;
        }
        if (watched == readModeHotLeft && event->type() == QEvent::Enter) {
            revealLeftBarChrome();
            return false;
        }
        // Entrar na propria barra cancela um recuo agendado — o mouse "voltou".
        if (toolbar && watched == toolbar && event->type() == QEvent::Enter)
            cancelChromeHide(toolbarHolder);
        if (leftBar && watched == leftBar && event->type() == QEvent::Enter)
            cancelChromeHide(leftBar);

        // Sair NAO esconde na hora: agenda. Ver kChromeHideDelayMs.
        if (toolbar && watched == toolbar && event->type() == QEvent::Leave)
            scheduleChromeHide(toolbarHolder);
        if (leftBar && watched == leftBar && event->type() == QEvent::Leave)
            scheduleChromeHide(leftBar);
    }

    // Hover preview do botão Info da LeftBar.
    if (leftBar && watched == leftBar->fixedButton(LeftBar::Info)) {
        const QEvent::Type t = event->type();
        if (t == QEvent::Enter) {
            if (projectInfoHoverCloseTimer) projectInfoHoverCloseTimer->stop();
            // Não abre o hover enquanto o painel de edição está aberto.
            if (!projectInfoPanel || !projectInfoPanel->isVisible()) {
                if (projectInfoHoverOpenTimer) projectInfoHoverOpenTimer->start();
            }
        } else if (t == QEvent::Leave) {
            if (projectInfoHoverOpenTimer) projectInfoHoverOpenTimer->stop();
            if (projectInfoHoverCloseTimer) projectInfoHoverCloseTimer->start();
        }
    }

    if (watched == editor->viewport()) {
        if (handleImageMouse(event)) return true;
        if (event->type() == QEvent::MouseButtonPress) {
            hideOverlay();
            trechoHoverAt(QPoint(-1, -1));   // clique fora fecha o balão do trecho
        } else if (event->type() == QEvent::MouseButtonRelease) {
            // Clique (sem selecionar) num trecho marcado abre o balão dele, como no Lab.
            auto *me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton && !editor->textCursor().hasSelection()
                && !trechoHiddenClick(me->pos()) && !trechoChipClick(me->pos()))
                trechoHoverAt(me->pos());
        } else if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent*>(event);
            trechoHiddenHover(me->pos());
            QString id;
            QRect boundsGlobal;
            if (markerStore && markerAtViewportPos(me->pos(), id, boundsGlobal)) {
                const MarkerStore::Entry e = markerStore->findById(
                    markerKeyFor(markerStore, editorHost, id, editor->cursorForPosition(me->pos()).position()), id);
                if (!e.id.isEmpty() && !e.comment.trimmed().isEmpty()) {
                    if (markerHoverPopup && id != markerHoverId) {
                        markerHoverId = id;
                        markerHoverPopup->showFor(id, QColor(e.color), e.comment, boundsGlobal);
                    } else if (markerHoverPopup) {
                        markerHoverPopup->cancelClose();
                    }
                }
            } else {
                // Mouse fora de qualquer marker — limpa o id sentinela mesmo
                // que o popup não esteja visível (caso contrário, o id ficaria
                // travado depois de criar um marker e o hover nunca abriria).
                if (!markerHoverId.isEmpty()) markerHoverId.clear();
                if (markerHoverPopup && markerHoverPopup->isVisible()) {
                    markerHoverPopup->scheduleClose();
                }
            }
        } else if (event->type() == QEvent::Leave) {
            if (markerHoverPopup && markerHoverPopup->isVisible()) {
                markerHoverPopup->scheduleClose();
                markerHoverId.clear();
            }
        } else if (event->type() == QEvent::Resize) {
            hideOverlay();
        } else if (event->type() == QEvent::Wheel) {
            // Wheel: exige 2 ticks extras além do limite para ativar a zona de nav.
            // Rolar na direção oposta cancela e zera o acúmulo.
            // (Um tick padrão de mouse = 120 unidades de angleDelta; threshold = 240.)
            if (!m_autoNavCooldown && m_autoNavTimer && !m_sliderHeld) {
                const auto vm = editorHost->viewMode();
                if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc) {
                    auto* sb  = editor->verticalScrollBar();
                    const int max = sb->maximum();
                    if (max > 0) {
                        const int dy = static_cast<QWheelEvent*>(event)->angleDelta().y();
                        const int v  = sb->value();
                        if (dy > 0 && v == 0) {
                            m_wheelOverscroll += qAbs(dy);
                            if (m_wheelOverscroll >= 240) activateNavZone(-1, vm);
                        } else if (dy < 0 && v == max) {
                            m_wheelOverscroll += qAbs(dy);
                            if (m_wheelOverscroll >= 240) activateNavZone( 1, vm);
                        } else if (dy != 0) {
                            if (m_autoNavDir != 0) deactivateNavZone();
                            else m_wheelOverscroll = 0;
                        }
                    }
                }
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::detectScenesForPending()
{
    detectScenesForPendingAt(-1);
}

void MainWindow::detectScenesForPendingAt(int insertedAt)
{
    if (sceneDetectKey.isEmpty()) return;
    const QStringList parts = sceneDetectKey.split(QLatin1Char(':'));
    if (parts.size() < 3) return;
    const QString chId = parts.at(2);
    const Chapter* ch = projectModel->findChapter(chId);
    if (!ch) return;
    const QString html = docCache->get(sceneDetectKey);
    QList<Scene> scenes;
    const int segments = SceneUtils::countSceneDelimiters(html) + 1;
    if (insertedAt > 0 && ch->scenes.size() >= 2 && segments == ch->scenes.size() + 1
        && insertedAt < segments) {
        // A quebra nova entrou no meio: a cena nova nasce ali, as de baixo descem uma casa.
        scenes = ch->scenes;
        Scene fresh;
        fresh.id = ProjectModel::uid();
        scenes.insert(insertedAt, fresh);
        for (int i = 0; i < scenes.size(); ++i) {
            Scene& s = scenes[i];
            // título automático ("Cena 3") acompanha a posição nova
            const int before = (i < insertedAt) ? i : i - 1;
            if (i == insertedAt || (i > insertedAt && s.title == tr("Cena %1").arg(before + 1)))
                s.title = tr("Cena %1").arg(i + 1);
            s.order = i;
        }
    } else if (insertedAt < 0 && ch->scenes.size() >= 3 && segments == ch->scenes.size() - 1) {
        // Uma quebra sumiu (apagada ou Ctrl+Z): sai a cena de depois dela, não a última.
        const int gone = editorHost ? editorHost->takeRemovedBreakScene(chId) : -1;
        if (gone >= 1 && gone < ch->scenes.size()) {
            scenes = ch->scenes;
            scenes.removeAt(gone);
            for (int i = 0; i < scenes.size(); ++i) {
                Scene& s = scenes[i];
                if (i >= gone && s.title == tr("Cena %1").arg(i + 2)) s.title = tr("Cena %1").arg(i + 1);
                s.order = i;
            }
        } else {
            scenes = ProjectModel::buildScenesFromHtml(html, ch->scenes);
        }
    } else {
        scenes = ProjectModel::buildScenesFromHtml(html, ch->scenes);
    }
    // Roteiro: o nome da cena é o cabeçalho dela ("INT. LANCHONETE - NOITE").
    if (projectModel->isScreenplay()) {
        const QStringList segs = SceneUtils::splitHtmlIntoScenes(html);
        for (int i = 0; i < scenes.size() && i < segs.size(); ++i) {
            const QString heading = ScreenplayFormat::firstSceneHeading(segs.at(i));
            if (!heading.isEmpty()) scenes[i].title = heading;
        }
    }
    projectModel->updateChapterScenes(chId, scenes);
}

// O detector de personagem (timer acima) só sabe marcar presença no CAPÍTULO
// inteiro (uma docKey só pro texto todo). Isso deriva, a partir de quem já
// está confirmado/auto-marcado no capítulo, em quais cenas especificamente
// o nome aparece — sem popup de confirmação próprio (a confirmação já
// aconteceu no capítulo; aqui é só localizar onde dentro dele).
void MainWindow::rescanAllChapterScenesPresence()
{
    if (!projectModel || !elementsStore) return;

    QStringList chapterIds;
    for (const Chapter& c : projectModel->chapters()) chapterIds << c.id;
    if (chapterIds.isEmpty()) return;

    if (settingsPanel) settingsPanel->setRescanScenesButtonEnabled(false);

    auto ids = std::make_shared<QStringList>(chapterIds);
    auto idx = std::make_shared<int>(0);
    auto* timer = new QTimer(this);
    timer->setInterval(0);
    connect(timer, &QTimer::timeout, this, [this, ids, idx, timer]() {
        if (*idx >= ids->size()) {
            timer->stop();
            timer->deleteLater();
            if (settingsPanel) {
                settingsPanel->setRescanScenesButtonText(tr("Rodar"));
                settingsPanel->setRescanScenesButtonEnabled(true);
            }
            return;
        }
        syncScenePresenceForChapter(ids->at(*idx));
        ++(*idx);
        if (settingsPanel) {
            settingsPanel->setRescanScenesButtonText(
                tr("Escaneando… (%1/%2)").arg(*idx).arg(ids->size()));
        }
    });
    timer->start();
}

void MainWindow::onPresenceClicked(const QString& elementId, const QRect& globalRect)
{
    if (!elementsStore || !editorHost || !docHeader) return;
    const Element* e = elementsStore->findElement(elementId);
    if (!e) return;
    const QString docKey = editorHost->scopeKey();
    if (!docKey.startsWith(QStringLiteral("ch:"))) return;
    // a foto do popup: o mesmo quadradinho do aviso, um pouco maior
    const int side = qRound(36 * UiScale::scale());
    const qreal dpr = devicePixelRatioF();
    QPixmap face(QSize(side, side) * dpr);
    face.setDevicePixelRatio(dpr);
    face.fill(Qt::transparent);
    {
        QPainter p(&face);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(0, 0, side, side), side * 0.26, side * 0.26);
        p.setClipPath(clip);
        QImage img;
        const int comma = e->image.indexOf(QLatin1Char(','));
        if (comma > 0) img.loadFromData(QByteArray::fromBase64(e->image.mid(comma + 1).toLatin1()));
        if (!img.isNull()) {
            img = img.scaled(QSize(side, side) * dpr, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            p.drawImage(QRectF(0, 0, side, side), img,
                        QRectF((img.width() - side * dpr) / 2, (img.height() - side * dpr) / 2, side * dpr, side * dpr));
        } else {
            p.fillRect(QRect(0, 0, side, side), DialogueVoices::color(int(qHash(e->id) % 8)));
            p.setPen(Qt::white);
            QFont f = font();
            f.setPixelSize(side * 4 / 10);
            f.setWeight(QFont::Bold);
            p.setFont(f);
            p.drawText(QRect(0, 0, side, side), Qt::AlignCenter, e->name.left(1).toUpper());
        }
    }
    auto* pop = new PresenceUndoPopup(face, e->name, this);
    docHeader->holdPresence(true);
    connect(pop, &PresenceUndoPopup::closed, this, [this]() { if (docHeader) docHeader->holdPresence(false); });
    // tira do capítulo e das cenas dele (a presença por cena é derivada daqui)
    auto removeHere = [this, docKey, elementId]() {
        elementsStore->removeDocElement(docKey, elementId);
        const QStringList parts = docKey.split(QLatin1Char(':'));
        if (parts.size() >= 3 && projectModel)
            if (const Chapter* ch = projectModel->findChapter(parts.at(2)))
                for (const Scene& sc : ch->scenes)
                    elementsStore->removeDocElement(ElementsStore::elementDocKeyForScene(ch->manuscriptId, ch->id, sc.id), elementId);
    };
    connect(pop, &PresenceUndoPopup::notHereChosen, this, [this, docKey, elementId, removeHere]() {
        detectionRejectedKeys.insert(docKey + QLatin1Char(':') + elementId);
        removeHere();
        saveDetectionState();
    });
    connect(pop, &PresenceUndoPopup::neverChosen, this, [this, elementId, removeHere]() {
        detectionNeverIds.insert(elementId);
        removeHere();
        saveDetectionState();
    });
    pop->popupBelow(globalRect);
}

void MainWindow::saveDetectionState()
{
    if (projectRoot.isEmpty()) return;
    QSettings qs;
    qs.beginGroup(QStringLiteral("detectionState"));
    qs.beginGroup(QString::fromLatin1(
        QCryptographicHash::hash(projectRoot.toUtf8(), QCryptographicHash::Md5).toHex()));
    qs.setValue(QStringLiteral("neverIds"),
                QStringList(detectionNeverIds.cbegin(), detectionNeverIds.cend()));
    qs.setValue(QStringLiteral("rejectedKeys"),
                QStringList(detectionRejectedKeys.cbegin(), detectionRejectedKeys.cend()));
    qs.endGroup();
    qs.endGroup();
}

void MainWindow::syncScenePresenceForChapter(const QString& chapterId)
{
    if (!projectModel || !elementsStore) return;
    const Chapter* ch = projectModel->findChapter(chapterId);
    if (!ch || ch->scenes.size() <= 1) return; // capítulo de cena única: nada a derivar

    const QString chapterKey = DocCache::chapterKey(ch->manuscriptId, chapterId);
    QString html;
    if (docCache && docCache->has(chapterKey)) {
        html = docCache->get(chapterKey);
    } else {
        bool ok = false;
        html = ProjectStorage::readChapter(projectRoot, ch->file, &ok);
    }
    if (html.isEmpty()) return;

    const QStringList sceneHtmls = SceneUtils::splitHtmlIntoScenes(html);
    if (sceneHtmls.size() <= 1) return;

    const QStringList presentIds = elementsStore->docElementIds(chapterKey);
    if (presentIds.isEmpty()) return;

    const QRegularExpression tagRe(QStringLiteral("<[^>]+>"));
    auto stripHtml = [&](const QString& h) -> QString {
        QString t = h;
        t.remove(tagRe);
        t.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
        t.replace(QStringLiteral("&amp;"),  QStringLiteral("&"));
        t.replace(QStringLiteral("&lt;"),   QStringLiteral("<"));
        t.replace(QStringLiteral("&gt;"),   QStringLiteral(">"));
        return t;   // com maiúsculas: o nome conta só escrito como nome
    };
    QStringList sceneLower;
    sceneLower.reserve(sceneHtmls.size());
    for (const QString& seg : sceneHtmls) sceneLower.append(stripHtml(seg));

    const QList<Element>& allElements = elementsStore->elements();
    const QSet<QString> shared = CharacterDetector::sharedNameParts(allElements);
    QHash<QString, QStringList> byScene; // sceneDocKey -> elementIds
    for (const QString& elemId : presentIds) {
        const Element* elem = nullptr;
        for (const auto& e : allElements) if (e.id == elemId) { elem = &e; break; }
        if (!elem || elem->type != QStringLiteral("character") || elem->narrator) continue;

        const QStringList tokens = CharacterDetector::buildTokens(*elem, shared);
        if (tokens.isEmpty()) continue;

        for (int si = 0; si < sceneLower.size() && si < ch->scenes.size(); ++si) {
            bool found = false;
            for (const QString& tok : tokens) {
                if (tok.size() < 3) continue;
                // Duas vezes na cena (09/12/2026, pedido do Pe): uma citação de passagem num
                // diálogo ("a Klara me contou") não põe ninguém na cena.
                if (CharacterDetector::countNamed(CharacterDetector::tokenRegex(tok), sceneLower[si],
                                                  CharacterDetector::kSceneMinMentions) >= CharacterDetector::kSceneMinMentions) { found = true; break; }
            }
            if (found) {
                const QString sceneKey = ElementsStore::elementDocKeyForScene(
                    ch->manuscriptId, chapterId, ch->scenes[si].id);
                // Respeita remoção manual via "Elementos presentes": se o
                // usuário já tirou esse personagem dessa cena, não deriva de
                // volta só porque o nome ainda bate no texto (citação, etc.).
                if (!detectionRejectedKeys.contains(sceneKey + QLatin1Char(':') + elemId))
                    byScene[sceneKey].append(elemId);
            }
        }
    }
    for (auto it = byScene.cbegin(); it != byScene.cend(); ++it)
        elementsStore->addManyDocElements(it.key(), it.value());
}

void MainWindow::detectDialoguesInEditor()
{
    if (!m_dialogueDetectionEnabled || !dialogueStore || !elementsStore || !editorHost
        || !editor || !projectModel) return;
    const EditorHost::ViewMode vm = editorHost->scopeViewMode();   // no livro: o capítulo do cursor
    if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) return;

    const Chapter* ch = projectModel->findChapter(vm.chapterId);
    if (!ch) return;

    CrashLogger::log(QStringLiteral("detectDialogue chapterId=%1 scenes=%2")
                      .arg(vm.chapterId).arg(ch->scenes.size()));

    if (vm.type == EditorHost::SceneDoc) {
        // Só a cena aberta foi lida: o store não mexe nas outras cenas
        // (antes, a fala nova sobrescrevia uma fala de outra cena).
        const Scene* sc = projectModel->findScene(vm.chapterId, vm.sceneIndex);
        const QString chTitle = !ch->title.isEmpty() ? ch->title : projectModel->chapterDisplayLabel(*ch);
        const QString scTitle = (sc && !sc->title.isEmpty())
            ? sc->title : tr("Cena %1").arg(vm.sceneIndex + 1);
        runDialogueScan(*ch, { { editor->toHtml(), vm.sceneIndex, tr("%1 — %2").arg(chTitle, scTitle) } },
                        vm.sceneIndex);
    } else {
        QString html;
        if (editorHost->isBook()) {
            // o capítulo sozinho, recém-gravado do livro
            editorHost->syncEditorToCache();
            html = docCache->get(DocCache::chapterKey(vm.manuscriptId, vm.chapterId));
        } else {
            html = editor->toHtml();
        }
        runDialogueScan(*ch, dialogueScenesFromChapterHtml(*ch, html), DialogueStore::kWholeChapter);
    }
}

void MainWindow::scanChapterDialogues(const QString& chapterId)
{
    if (!projectModel || !elementsStore || !dialogueStore) return;
    const Chapter* ch = projectModel->findChapter(chapterId);
    if (!ch) return;

    // Capítulo aberto no editor: o texto vivo manda (o cache pode estar
    // atrás do que acabou de ser digitado, e o scan do capítulo inteiro
    // apaga do arquivo o que não encontra).
    QString html;
    int liveScene = -2;
    QString liveSceneHtml;
    if (editorHost && editor) {
        const EditorHost::ViewMode vm = editorHost->viewMode();
        // livro inteiro: grava o livro e o capítulo sai do cache, já atualizado
        if (editorHost->isBook() && editorHost->showsKey(DocCache::chapterKey(ch->manuscriptId, chapterId)))
            editorHost->syncEditorToCache();
        if (vm.type == EditorHost::ChapterDoc && vm.chapterId == chapterId) html = editor->toHtml();
        if (vm.type == EditorHost::SceneDoc && vm.chapterId == chapterId) {
            liveScene = vm.sceneIndex;
            liveSceneHtml = editor->toHtml();
        }
    }
    if (html.isEmpty()) {
        const QString chapterKey = DocCache::chapterKey(ch->manuscriptId, chapterId);
        if (docCache && docCache->has(chapterKey)) {
            html = docCache->get(chapterKey);
        } else {
            bool ok = false;
            html = ProjectStorage::readChapter(projectRoot, ch->file, &ok);
            if (!ok) return; // sem ler o capítulo, não dá pra dizer o que saiu dele
        }
    }

    QVector<DialogueSceneInput> scenes = dialogueScenesFromChapterHtml(*ch, html);
    if (liveScene >= 0)
        for (DialogueSceneInput& in : scenes)
            if (in.sceneIndex == liveScene) in.html = liveSceneHtml;
    runDialogueScan(*ch, scenes, DialogueStore::kWholeChapter);
}

void MainWindow::learnDialogueGender(const QString& chapterId)
{
    if (!projectModel || !elementsStore || !dialogueStore || projectModel->isScreenplay()) return;
    const Chapter* ch = projectModel->findChapter(chapterId);
    if (!ch) return;
    if (!m_dialogueTokensCacheValid) {
        m_dialogueCastCache = DialogueDetector::buildCast(elementsStore->elements());
        m_dialogueTokensCacheValid = true;
    }
    if (m_dialogueCastCache.isEmpty()) return;

    QString html;
    const QString chapterKey = DocCache::chapterKey(ch->manuscriptId, chapterId);
    if (docCache && docCache->has(chapterKey)) {
        html = docCache->get(chapterKey);
    } else {
        bool ok = false;
        html = ProjectStorage::readChapter(projectRoot, ch->file, &ok);
        if (!ok) return;
    }
    QTextDocument doc;
    doc.setHtml(html);
    const QString text = doc.toPlainText();
    DialogueDetector::GenderVotes votes;
    DialogueDetector::addGenderVotes(text, m_dialogueCastCache,
                                     DialogueLang::detect(text, projectModel->spellLanguage()), votes);
    dialogueStore->setChapterGenderVotes(chapterId, votes);
}

QVector<MainWindow::DialogueSceneInput> MainWindow::dialogueScenesFromChapterHtml(const Chapter& ch,
                                                                                  const QString& html) const
{
    QVector<DialogueSceneInput> out;
    const QString chTitle = !ch.title.isEmpty() ? ch.title
                          : (projectModel ? projectModel->chapterDisplayLabel(ch) : QString());
    if (ch.scenes.isEmpty()) {
        out.append({ html, -1, chTitle });
        return out;
    }
    const QStringList sceneHtmls = SceneUtils::splitHtmlIntoScenes(html);
    for (int si = 0; si < sceneHtmls.size() && si < ch.scenes.size(); ++si) {
        const Scene& sc = ch.scenes.at(si);
        const QString scTitle = !sc.title.isEmpty() ? sc.title : tr("Cena %1").arg(si + 1);
        out.append({ sceneHtmls.at(si), si, tr("%1 — %2").arg(chTitle, scTitle) });
    }
    return out;
}

void MainWindow::runDialogueScan(const Chapter& ch, const QVector<DialogueSceneInput>& scenes, int sceneScope)
{
    if (!projectModel || !elementsStore || !dialogueStore) return;

    // Elenco compilado uma vez e reaproveitado até ElementsStore::changed.
    if (!m_dialogueTokensCacheValid) {
        m_dialogueCastCache = DialogueDetector::buildCast(elementsStore->elements());
        m_dialogueTokensCacheValid = true;
    }
    const DialogueDetector::Cast& cast = m_dialogueCastCache;
    // Sem elenco não há a quem atribuir — e um elenco vazio por falha de
    // leitura não pode apagar as atribuições salvas.
    if (cast.isEmpty()) return;

    const bool screenplay = projectModel->isScreenplay();

    // Narrador: o POV do capítulo (gaveta de Manuscritos); sem ele, o
    // personagem marcado como narrador do projeto.
    QString narratorId = cast.ids.contains(ch.pov) ? ch.pov : QString();
    if (narratorId.isEmpty()) {
        for (const Element& e : elementsStore->elements())
            if (e.narrator && cast.ids.contains(e.id)) { narratorId = e.id; break; }
    }

    struct Read { QStringList paragraphs; QVector<DetectedDialogueLine> screenplayLines; };
    QVector<Read> reads;
    reads.reserve(scenes.size());
    for (const DialogueSceneInput& in : scenes) {
        QTextDocument doc;
        doc.setHtml(in.html);
        Read r;
        if (screenplay) r.screenplayLines = DialogueDetector::scanScreenplay(doc, cast);
        else r.paragraphs = DialogueDetector::paragraphsOf(doc.toPlainText());
        reads.append(r);
    }

    // Idioma pelo texto do próprio capítulo; o do corretor do projeto só
    // desempata (projeto sem idioma marcado segue o idioma do app).
    QString sample;
    for (const Read& r : reads) sample += r.paragraphs.join(QLatin1Char('\n')) + QLatin1Char('\n');
    const DialogueLang& lang = DialogueLang::detect(sample, projectModel->spellLanguage());

    // Gênero aprendido pelo texto — só com o capítulo inteiro em mãos, senão
    // o voto do capítulo encolheria pra uma cena.
    bool votesChanged = false;
    if (!screenplay && sceneScope == DialogueStore::kWholeChapter) {
        DialogueDetector::GenderVotes votes;
        for (const Read& r : reads)
            DialogueDetector::addGenderVotes(r.paragraphs.join(QLatin1Char('\n')), cast, lang, votes);
        votesChanged = dialogueStore->setChapterGenderVotes(ch.id, votes);
    }
    QHash<QString, QChar> gender = DialogueDetector::genderFromVotes(dialogueStore->genderVotes());
    // Forma de tratamento marcada na folha do personagem vale mais que a
    // dedução pelo texto.
    for (const Element& e : elementsStore->elements()) {
        if (e.gender == QLatin1String("m")) gender.insert(e.id, QLatin1Char('m'));
        else if (e.gender == QLatin1String("f")) gender.insert(e.id, QLatin1Char('f'));
    }

    QVector<DialogueStore::ScannedLine> found;
    for (int i = 0; i < scenes.size(); ++i) {
        const QVector<DetectedDialogueLine> lines = screenplay
            ? reads.at(i).screenplayLines
            : DialogueDetector::scanScene(reads.at(i).paragraphs, cast, lang, narratorId, gender);
        for (const DetectedDialogueLine& l : lines) {
            DialogueStore::ScannedLine s;
            s.text = l.text;
            s.speech = l.speech;
            s.characterId = l.characterId;
            s.confidence = l.confidence;
            s.extraLabel = l.extraLabel;
            s.sceneIndex = scenes.at(i).sceneIndex;
            s.sourceLabel = scenes.at(i).label;
            found.append(s);
        }
    }

    bool storeChanged = false;
    const auto conn = connect(dialogueStore, &DialogueStore::changed, this, [&storeChanged]() { storeChanged = true; });
    QString legacyNarratorId;
    for (const Element& e : elementsStore->elements())
        if (e.narrator && cast.ids.contains(e.id)) { legacyNarratorId = e.id; break; }
    dialogueStore->applyChapterScan(ch.manuscriptId, ch.id, found, sceneScope, cast, legacyNarratorId);
    disconnect(conn);
    // applyChapterScan só avisa (e grava) quando as falas mudam; voto de
    // gênero novo sozinho precisa de gravação própria.
    if (votesChanged && !storeChanged) dialogueStore->save();
}

void MainWindow::offerExtraAsAlias(const QString& extraLabel, const QString& characterId)
{
    if (!elementsStore || !dialogueStore || extraLabel.trimmed().isEmpty()) return;
    const Element* el = elementsStore->findElement(characterId);
    if (!el) return;
    const QString label = extraLabel.trimmed();
    for (const QString& a : el->aliases)
        if (a.compare(label, Qt::CaseInsensitive) == 0) return;
    if (el->name.compare(label, Qt::CaseInsensitive) == 0) return;

    if (!Sheets::confirm(this, tr("Figurante"),
            tr("Sempre que o texto disser \"%1\", quem fala é %2?").arg(label, el->name),
            tr("\"%1\" vira apelido de %2, e as outras falas com essa tag se resolvem sozinhas.")
                .arg(label, el->name),
            tr("Sim, é %1").arg(el->name)))
        return;

    // Capítulos com fala desse figurante — reescaneados depois do apelido.
    QStringList chapters;
    for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
        if (d.extraLabel.compare(label, Qt::CaseInsensitive) == 0 && !chapters.contains(d.chapterId))
            chapters.append(d.chapterId);

    Element updated = *el;
    updated.aliases.append(label);
    elementsStore->updateElement(updated.id, updated);
    elementsStore->save();
    for (const QString& chId : chapters) scanChapterDialogues(chId);
}

// Botão no Pensário > Diálogos: mesmo padrão de rescanAllChapterScenesPresence
// (fila de capítulos + QTimer de intervalo 0, um capítulo por tick) aplicado
// ao motor de diálogos, pra não travar a UI em projetos grandes.
void MainWindow::rescanAllChapterDialogues()
{
    if (!projectModel || !elementsStore || !dialogueStore) return;
    if (dialogueScanRunning) return; // já rodando: ignora clique duplicado

    QStringList chapterIds;
    for (const Chapter& c : projectModel->chapters()) chapterIds << c.id;
    if (chapterIds.isEmpty()) return;

    dialogueScanRunning = true;
    const int total = chapterIds.size();
    if (pensarioPanel) pensarioPanel->setDialogueScanState(true, 0, total);
    hideDialogueScanToast();
    m_dialogueScanNew = m_dialogueScanChanged = m_dialogueScanRemoved = 0;
    updateDialogueScanToast(0, total);

    auto ids = std::make_shared<QStringList>(chapterIds);
    auto idx = std::make_shared<int>(0);
    // 1ª passada: aprende o gênero lendo TODOS os capítulos, um por tick.
    // Sem ela, o gênero era aprendido durante a leitura, e os primeiros
    // capítulos eram atribuídos sabendo só deles mesmos ("ele perguntou"
    // descartava o Bram porque um voto ruidoso o deu como mulher).
    auto learned = std::make_shared<int>(0);
    auto* timer = new QTimer(this);
    timer->setInterval(0);
    connect(timer, &QTimer::timeout, this, [this, ids, idx, learned, timer, total]() {
        if (*learned < ids->size()) {
            learnDialogueGender(ids->at(*learned));
            ++(*learned);
            if (m_dialogueScanToastLabel)
                m_dialogueScanToastLabel->setText(tr("Conhecendo o elenco… (%1/%2 capítulos)").arg(*learned).arg(total));
            if (*learned == ids->size() && dialogueStore) dialogueStore->save();
            return;
        }
        if (*idx >= ids->size()) {
            timer->stop();
            timer->deleteLater();
            dialogueScanRunning = false;
            if (dialogueStore && projectModel) {
                QSet<QString> valid;
                for (const Chapter& c : projectModel->chapters()) valid.insert(c.id);
                QHash<QString, DialogueStore::Dialogue> orphans;
                for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
                    if (!valid.contains(d.chapterId)) orphans.insert(d.id, d);
                dialogueStore->pruneChapters(valid);
                for (const DialogueStore::Dialogue& d : orphans) {
                    ++m_dialogueScanRemoved;
                    appendDialogueScanEntry(QStringLiteral("gone"), d,
                                            tr("%1 · capítulo que não existe mais").arg(dialogueScanSpeaker(d)));
                }
            }
            if (pensarioPanel) pensarioPanel->setDialogueScanState(false, total, total);
            finishDialogueScanToast(total);
            return;
        }
        const QString chapterId = ids->at(*idx);
        QHash<QString, DialogueStore::Dialogue> before;
        if (dialogueStore)
            for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
                if (d.chapterId == chapterId) before.insert(d.id, d);
        scanChapterDialogues(chapterId);
        logDialogueScanDiff(before, chapterId);
        ++(*idx);
        updateDialogueScanToast(*idx, total);
        if (pensarioPanel) pensarioPanel->setDialogueScanState(true, *idx, total);
    });
    timer->start();
}

void MainWindow::updateDialogueScanToast(int done, int total)
{
    if (!m_dialogueScanToast) {
        auto* toast = new QFrame(this);
        toast->setObjectName(QStringLiteral("dlgScanToast"));
        auto* shadow = new QGraphicsDropShadowEffect(toast);
        shadow->setBlurRadius(18);
        shadow->setColor(QColor(0, 0, 0, 160));
        shadow->setOffset(0, 3);
        toast->setGraphicsEffect(shadow);

        auto* lay = new QVBoxLayout(toast);
        lay->setContentsMargins(16, 12, 16, 12);
        lay->setSpacing(7);

        auto* head = new QHBoxLayout();
        head->setContentsMargins(0, 0, 0, 0);
        m_dialogueScanToastLabel = new QLabel(toast);
        m_dialogueScanToastLabel->setObjectName(QStringLiteral("dstLabel"));
        head->addWidget(m_dialogueScanToastLabel, 1);
        m_dialogueScanClose = new QToolButton(toast);
        m_dialogueScanClose->setObjectName(QStringLiteral("dstClose"));
        m_dialogueScanClose->setText(QStringLiteral("×"));
        m_dialogueScanClose->setCursor(Qt::PointingHandCursor);
        m_dialogueScanClose->setToolTip(tr("Fechar"));
        m_dialogueScanClose->hide(); // só no fim: fechar no meio não para o scan
        connect(m_dialogueScanClose, &QToolButton::clicked, this, [this]() { hideDialogueScanToast(); });
        head->addWidget(m_dialogueScanClose, 0, Qt::AlignTop);
        lay->addLayout(head);

        m_dialogueScanCounts = new QLabel(toast);
        m_dialogueScanCounts->setObjectName(QStringLiteral("dstCounts"));
        m_dialogueScanCounts->setTextFormat(Qt::RichText);
        lay->addWidget(m_dialogueScanCounts);

        m_dialogueScanToastBar = new QProgressBar(toast);
        m_dialogueScanToastBar->setObjectName(QStringLiteral("dstBar"));
        m_dialogueScanToastBar->setTextVisible(false);
        m_dialogueScanToastBar->setFixedHeight(6);
        lay->addWidget(m_dialogueScanToastBar);

        m_dialogueScanLog = new QTextBrowser(toast);
        m_dialogueScanLog->setObjectName(QStringLiteral("dstLog"));
        m_dialogueScanLog->setOpenLinks(false);
        m_dialogueScanLog->setFrameShape(QFrame::NoFrame);
        m_dialogueScanLog->setFixedHeight(280);
        m_dialogueScanLog->document()->setDocumentMargin(2);
        m_dialogueScanLog->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
        m_dialogueScanLog->hide(); // aparece com a primeira mudança
        connect(m_dialogueScanLog, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
            if (url.scheme() != QLatin1String("dlg") || !dialogueStore) return;
            const QString id = url.path();
            for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
                if (d.id == id) { openDialogueInEditor(d); break; }
        });
        lay->addWidget(m_dialogueScanLog);

        // O padding global do QTextEdit (80px 100px, papel do editor) vaza
        // em qualquer QTextBrowser: zerado aqui.
        toast->setStyleSheet(Theme::qss(QStringLiteral(
            "QFrame#dlgScanToast {"
            "  background: %1; border: 1px solid %2; border-radius: @radius-panel;"
            "}"
            "QLabel#dstLabel { color: %3; font-size: 12px; font-weight: 600; }"
            "QLabel#dstCounts { color: %5; font-size: 11px; }"
            "QToolButton#dstClose { color: %5; background: transparent; border: none; font-size: 15px; padding: 0 4px; }"
            "QToolButton#dstClose:hover { color: %3; }"
            "QProgressBar#dstBar { background: %2; border: none; border-radius: 3px; }"
            "QProgressBar#dstBar::chunk { background: %4; border-radius: 3px; }"
            "QTextBrowser#dstLog { background: transparent; border: none; padding: 0; margin: 0; color: %3; font-size: 12px; }"
        ).arg(Theme::panelBackground(), Theme::panelBorder(),
              Theme::textPrimary(), Theme::accentInfo(), Theme::textMuted())));

        m_dialogueScanToast = toast;
    }

    m_dialogueScanToastLabel->setText(
        tr("Escaneando diálogos… (%1/%2 capítulos)").arg(done).arg(total));
    m_dialogueScanToastBar->setRange(0, qMax(1, total));
    m_dialogueScanToastBar->setValue(done);
    m_dialogueScanCounts->setText(
        tr("<span style='color:%1'>+%2 novas</span> · <span style='color:%3'>%4 trocaram de locutor</span> · "
           "<span style='color:%5'>−%6 saíram</span>")
            .arg(Theme::accentSuccess()).arg(m_dialogueScanNew)
            .arg(Theme::accentWarning()).arg(m_dialogueScanChanged)
            .arg(Theme::accentDanger()).arg(m_dialogueScanRemoved));

    m_dialogueScanToast->setFixedWidth(qMin(520, width() - 40));
    m_dialogueScanToast->adjustSize();
    const QRect r = rect();
    const int margin = 28;
    m_dialogueScanToast->move(r.center().x() - m_dialogueScanToast->width() / 2,
                              r.bottom() - m_dialogueScanToast->height() - margin);
    m_dialogueScanToast->show();
    m_dialogueScanToast->raise();
}

void MainWindow::hideDialogueScanToast()
{
    if (!m_dialogueScanToast) return;
    m_dialogueScanToast->hide();
    m_dialogueScanToast->deleteLater();
    m_dialogueScanToast = nullptr;
    m_dialogueScanToastLabel = nullptr;
    m_dialogueScanToastBar = nullptr;
    m_dialogueScanCounts = nullptr;
    m_dialogueScanLog = nullptr;
    m_dialogueScanClose = nullptr;
}

QString MainWindow::dialogueScanSpeaker(const DialogueStore::Dialogue& d) const
{
    if (!d.characterId.isEmpty()) {
        const Element* el = elementsStore ? elementsStore->findElement(d.characterId) : nullptr;
        const QString name = (el && !el->name.isEmpty()) ? el->name : tr("Personagem");
        return d.isProbable() ? tr("%1 (provável)").arg(name) : name;
    }
    if (d.isExtra() && !d.extraLabel.isEmpty()) return tr("%1 (figurante)").arg(d.extraLabel);
    return tr("sem locutor");
}

void MainWindow::appendDialogueScanEntry(const QString& kind, const DialogueStore::Dialogue& d, const QString& who)
{
    if (!m_dialogueScanLog) return;
    QString mark, color;
    if (kind == QLatin1String("new"))          { mark = QStringLiteral("+"); color = Theme::accentSuccess(); }
    else if (kind == QLatin1String("changed")) { mark = QStringLiteral("↻"); color = Theme::accentWarning(); }
    else                                       { mark = QStringLiteral("−"); color = Theme::accentDanger(); }

    QString quote = d.spokenText().simplified();
    if (quote.size() > 120) quote = quote.left(117) + QStringLiteral("…");
    // Fala que saiu não existe mais no texto: sem link.
    const QString quoteHtml = kind == QLatin1String("gone")
        ? QStringLiteral("<span style='color:%1'>“%2”</span>").arg(Theme::textMuted(), quote.toHtmlEscaped())
        : QStringLiteral("<a href='dlg:%1' style='color:%2; text-decoration:none;'>“%3”</a>")
              .arg(d.id, Theme::textPrimary(), quote.toHtmlEscaped());

    m_dialogueScanLog->append(QStringLiteral(
        "<p style='margin:0 0 6px 0;'><span style='color:%1; font-weight:700;'>%2</span> "
        "<b>%3</b> <span style='color:%4'>· %5</span><br>%6</p>")
        .arg(color, mark, who.toHtmlEscaped(), Theme::textMuted(),
             d.sourceLabel.toHtmlEscaped(), quoteHtml));
    if (m_dialogueScanLog->isHidden()) {
        m_dialogueScanLog->show();
        if (m_dialogueScanToast) {
            m_dialogueScanToast->adjustSize();
            const QRect r = rect();
            m_dialogueScanToast->move(r.center().x() - m_dialogueScanToast->width() / 2,
                                      r.bottom() - m_dialogueScanToast->height() - 28);
        }
    }
}

void MainWindow::logDialogueScanDiff(const QHash<QString, DialogueStore::Dialogue>& before,
                                     const QString& chapterId)
{
    if (!dialogueStore) return;
    QSet<QString> seen;
    for (const DialogueStore::Dialogue& d : dialogueStore->dialogues()) {
        if (d.chapterId != chapterId) continue;
        seen.insert(d.id);
        const auto it = before.constFind(d.id);
        if (it == before.constEnd()) {
            ++m_dialogueScanNew;
            appendDialogueScanEntry(QStringLiteral("new"), d, dialogueScanSpeaker(d));
            continue;
        }
        const DialogueStore::Dialogue& old = it.value();
        const QString was = dialogueScanSpeaker(old);
        const QString now = dialogueScanSpeaker(d);
        if (old.characterId != d.characterId || old.extraLabel != d.extraLabel || was != now) {
            ++m_dialogueScanChanged;
            appendDialogueScanEntry(QStringLiteral("changed"), d, tr("%1 → %2").arg(was, now));
        }
    }
    for (const DialogueStore::Dialogue& old : before) {
        if (seen.contains(old.id)) continue;
        ++m_dialogueScanRemoved;
        // Versão antiga de uma fala editada (a atual continua salva) ou fala
        // que saiu do texto de verdade?
        bool edited = false;
        for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
            if (d.chapterId == chapterId && DialogueStore::textSimilarity(old.text, d.text) >= 0.6) {
                edited = true;
                break;
            }
        appendDialogueScanEntry(QStringLiteral("gone"), old,
            edited ? tr("%1 · versão antiga de uma fala editada").arg(dialogueScanSpeaker(old))
                   : tr("%1 · saiu do texto").arg(dialogueScanSpeaker(old)));
    }
}

void MainWindow::finishDialogueScanToast(int total)
{
    updateDialogueScanToast(total, total);
    if (!m_dialogueScanToast) return;
    m_dialogueScanToastLabel->setText(tr("Pronto: %1 de %1 capítulos lidos").arg(total));
    if (m_dialogueScanNew + m_dialogueScanChanged + m_dialogueScanRemoved == 0) {
        // Nada pra ler: some sozinho, como antes.
        m_dialogueScanCounts->setText(tr("Nada mudou: as falas salvas já batiam com o texto."));
        QPointer<QWidget> shown = m_dialogueScanToast;
        QTimer::singleShot(3500, this, [this, shown]() { if (shown && shown == m_dialogueScanToast) hideDialogueScanToast(); });
    } else {
        m_dialogueScanClose->show();
    }
    m_dialogueScanToast->adjustSize();
    const QRect r = rect();
    m_dialogueScanToast->move(r.center().x() - m_dialogueScanToast->width() / 2,
                              r.bottom() - m_dialogueScanToast->height() - 28);
}

bool MainWindow::findImageAt(const QPoint &viewportPos, QTextCursor &imageCursor) const
{
    // Retângulo exato da imagem (antes era o parágrafo inteiro: clicar do lado
    // de uma imagem centralizada selecionava ela).
    return EditorImages::imageAt(editor, viewportPos, imageCursor);
}

int MainWindow::detectAlignmentForImage(const QTextCursor &imageCursor) const
{
    QTextFrame *frame = imageCursor.currentFrame();
    QTextFrame *root = editor->document()->rootFrame();
    if (frame && frame != root) {
        const QTextFrameFormat::Position pos = frame->frameFormat().position();
        if (pos == QTextFrameFormat::FloatLeft) return ImageOverlay::Left;
        if (pos == QTextFrameFormat::FloatRight) return ImageOverlay::Right;
    }
    if (imageCursor.blockFormat().alignment() & Qt::AlignHCenter) {
        return ImageOverlay::Center;
    }
    return ImageOverlay::Left;
}

void MainWindow::showOverlayForImage(const QTextCursor &imageCursor)
{
    selectedImageCursor = imageCursor;

    QTextImageFormat fmt = imageCursor.charFormat().toImageFormat();
    const int imgW = static_cast<int>(fmt.width() > 0 ? fmt.width() : 320);
    const ImageOverlay::Alignment align =
        static_cast<ImageOverlay::Alignment>(detectAlignmentForImage(imageCursor));

    imageOverlay->setCurrentWidth(imgW);
    imageOverlay->setCurrentAlignment(align);

    const QRectF exact = EditorImages::imageRect(editor, imageCursor.selectionStart());
    QRect visRect;
    if (exact.isValid()) {
        visRect = exact.toAlignedRect();
        if (imageHandles) imageHandles->showSelection(exact);
    } else {
        auto *layout = editor->document()->documentLayout();
        QTextFrame *root = editor->document()->rootFrame();
        QTextFrame *parentFrame = imageCursor.currentFrame();
        if (parentFrame && parentFrame != root) {
            visRect = layout->frameBoundingRect(parentFrame).toRect();
        } else {
            visRect = layout->blockBoundingRect(imageCursor.block()).toRect();
        }
        visRect.translate(0, -editor->verticalScrollBar()->value());
    }

    imageOverlay->adjustSize();
    int x = visRect.center().x() - imageOverlay->width() / 2;
    // A barrinha fica em cima da imagem (sem tampar a foto); sem espaço lá
    // em cima, entra por dentro, no topo.
    int y = visRect.top() - imageOverlay->height() - 8;
    if (y < 4) y = visRect.top() + 8;

    if (x + imageOverlay->width() > editor->viewport()->width() - 4) {
        x = editor->viewport()->width() - imageOverlay->width() - 4;
    }
    if (x < 4) x = 4;
    if (y < 4) y = 4;

    imageOverlay->move(x, y);
    imageOverlay->show();
    imageOverlay->raise();
}

void MainWindow::hideOverlay()
{
    if (imageOverlay) imageOverlay->hide();
    if (imageHandles) imageHandles->clearSelection();
    if (m_imgHoverCursor && editor) {
        editor->viewport()->setCursor(Qt::IBeamCursor);
        m_imgHoverCursor = false;
    }
    m_imgDrag = ImgDrag::None;
}

int MainWindow::imageMaxWidth() const
{
    QTextDocument *doc = editor->document();
    qreal tw = doc->textWidth();
    if (tw <= 0) tw = editor->viewport()->width();
    return qMax(60, int(tw - 2 * doc->documentMargin()));
}

static bool imageCursorAlive(const QTextCursor &c, QTextDocument *doc)
{
    return !c.isNull() && c.document() == doc
        && c.selectionEnd() - c.selectionStart() == 1
        && c.charFormat().isImageFormat();
}

void MainWindow::repositionImageUi()
{
    if (!imageHandles || !imageHandles->hasSelection()) {
        if (imageOverlay && imageOverlay->isVisible()) hideOverlay();
        return;
    }
    if (!imageCursorAlive(selectedImageCursor, editor->document())) { hideOverlay(); return; }
    if (m_imgDrag == ImgDrag::None) {
        showOverlayForImage(selectedImageCursor);
    } else {
        const QRectF r = EditorImages::imageRect(editor, selectedImageCursor.selectionStart());
        if (r.isValid()) imageHandles->showSelection(r);
    }
}

// Mouse em cima das imagens: clicar seleciona (alças nos cantos), arrastar a
// imagem leva ela pra outro parágrafo (o terço da página onde ela cai decide
// esquerda, centro ou direita), arrastar uma alça muda o tamanho.
bool MainWindow::handleImageMouse(QEvent *event)
{
    const QEvent::Type t = event->type();
    if (t != QEvent::MouseButtonPress && t != QEvent::MouseMove
        && t != QEvent::MouseButtonRelease)
        return false;
    if (!imageHandles) return false;
    auto *me = static_cast<QMouseEvent*>(event);
    const QPoint pos = me->position().toPoint();
    QWidget *vp = editor->viewport();
    QTextDocument *doc = editor->document();

    if (t == QEvent::MouseButtonPress) {
        if (me->button() == Qt::LeftButton && imageHandles->hasSelection()
            && imageCursorAlive(selectedImageCursor, doc)) {
            const int h = imageHandles->handleAt(pos);
            if (h >= 0) {
                const QTextImageFormat f = selectedImageCursor.charFormat().toImageFormat();
                m_imgDrag = ImgDrag::Resize;
                m_imgHandle = h;
                m_imgPressPos = pos;
                m_imgStartRect = imageHandles->selection();
                m_imgAlign = EditorImages::alignmentOf(doc, selectedImageCursor.selectionStart());
                m_imgPreviewW = int(f.width() > 0 ? f.width() : m_imgStartRect.width());
                m_imgDragPixmap = EditorImages::pixmapFor(doc, selectedImageCursor.selectionStart());
                imageOverlay->hide();
                return true;
            }
        }
        QTextCursor ic;
        if (findImageAt(pos, ic)) {
            showOverlayForImage(ic);
            editor->setFocus(Qt::MouseFocusReason);
            if (me->button() == Qt::LeftButton) {
                m_imgDrag = ImgDrag::Pending;
                m_imgPressPos = pos;
                m_imgStartRect = imageHandles->selection();
            }
            return true;
        }
        return false;
    }

    if (t == QEvent::MouseMove) {
        if (m_imgDrag == ImgDrag::Pending) {
            if ((pos - m_imgPressPos).manhattanLength() < 6) return true;
            if (!imageCursorAlive(selectedImageCursor, doc)) { m_imgDrag = ImgDrag::None; return true; }
            m_imgDrag = ImgDrag::Move;
            m_imgDragPixmap = EditorImages::pixmapFor(doc, selectedImageCursor.selectionStart());
            m_imgDropAlign = EditorImages::alignmentOf(doc, selectedImageCursor.selectionStart());
            imageOverlay->hide();
            vp->setCursor(Qt::ClosedHandCursor);
            m_imgHoverCursor = true;
        }
        if (m_imgDrag == ImgDrag::Move) {
            // Perto da borda de cima/baixo, a página rola sozinha.
            auto *sb = editor->verticalScrollBar();
            if (pos.y() < 28) sb->setValue(sb->value() - (28 - pos.y()));
            else if (pos.y() > vp->height() - 28) sb->setValue(sb->value() + (pos.y() - (vp->height() - 28)));

            const QRectF ghost(QPointF(pos) - (QPointF(m_imgPressPos) - m_imgStartRect.topLeft()),
                               m_imgStartRect.size());
            const EditorImages::Drop d = EditorImages::dropTarget(editor, pos);
            int align = EditorImages::Center;
            const qreal L = d.left, R = d.right;
            if (R - L > 30) {
                const qreal tt = (ghost.center().x() - L) / (R - L);
                align = tt < 1.0 / 3 ? EditorImages::Left
                      : tt > 2.0 / 3 ? EditorImages::Right : EditorImages::Center;
            }
            m_imgDropAlign = align;
            const qreal w = qMin(ghost.width(), qMax<qreal>(20, R - L));
            const qreal x = align == EditorImages::Left ? L
                          : align == EditorImages::Right ? R - w : (L + R) / 2 - w / 2;
            const QRectF landing(x, d.lineY, w, ghost.height() * w / qMax<qreal>(1, ghost.width()));
            imageHandles->setMovePreview(ghost, m_imgDragPixmap, d, landing);
            return true;
        }
        if (m_imgDrag == ImgDrag::Resize) {
            const int dx = pos.x() - m_imgPressPos.x();
            const bool rightSide = m_imgHandle == ImageHandlesOverlay::TopRight
                                || m_imgHandle == ImageHandlesOverlay::BottomRight;
            const qreal factor = m_imgAlign == EditorImages::Center ? 2.0 : 1.0;
            const qreal w0 = qMax<qreal>(1, m_imgStartRect.width());
            const qreal h0 = m_imgStartRect.height();
            int nw = qRound(w0 + (rightSide ? dx : -dx) * factor);
            nw = qBound(60, nw, imageMaxWidth());
            const qreal nh = h0 * nw / w0;
            QRectF r;
            if (m_imgAlign == EditorImages::Right)
                r = QRectF(m_imgStartRect.right() - nw, m_imgStartRect.top(), nw, nh);
            else if (m_imgAlign == EditorImages::Center)
                r = QRectF(m_imgStartRect.center().x() - nw / 2.0, m_imgStartRect.top(), nw, nh);
            else
                r = QRectF(m_imgStartRect.left(), m_imgStartRect.top(), nw, nh);
            m_imgPreviewW = nw;
            imageHandles->setResizePreview(r, m_imgDragPixmap, nw);
            return true;
        }
        // Só passando o mouse: mãozinha na imagem, setas nas alças.
        if (me->buttons() == Qt::NoButton) {
            bool want = false;
            Qt::CursorShape shape = Qt::OpenHandCursor;
            if (imageHandles->hasSelection()) {
                const int h = imageHandles->handleAt(pos);
                if (h >= 0) {
                    want = true;
                    shape = (h == ImageHandlesOverlay::TopLeft || h == ImageHandlesOverlay::BottomRight)
                        ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor;
                }
            }
            if (!want) {
                QTextCursor ic;
                want = findImageAt(pos, ic);
            }
            if (want) {
                vp->setCursor(shape);
                m_imgHoverCursor = true;
            } else if (m_imgHoverCursor) {
                vp->setCursor(Qt::IBeamCursor);
                m_imgHoverCursor = false;
            }
        }
        return false;
    }

    // Soltou o botão.
    if (m_imgDrag == ImgDrag::None) return false;
    const ImgDrag was = m_imgDrag;
    m_imgDrag = ImgDrag::None;
    imageHandles->clearPreview();
    m_imgDragPixmap = QPixmap();
    if (!imageCursorAlive(selectedImageCursor, doc)) { hideOverlay(); return true; }

    if (was == ImgDrag::Resize) {
        const QTextImageFormat f = selectedImageCursor.charFormat().toImageFormat();
        const int curW = int(f.width() > 0 ? f.width() : m_imgStartRect.width());
        if (m_imgPreviewW > 0 && m_imgPreviewW != curW)
            changeSelectedImageWidth(m_imgPreviewW - curW);
        else
            showOverlayForImage(selectedImageCursor);
    } else if (was == ImgDrag::Move) {
        const EditorImages::Drop d = EditorImages::dropTarget(editor, pos);
        if (d.valid) {
            const int np = EditorImages::moveImage(editor, selectedImageCursor.selectionStart(),
                                                   d, m_imgDropAlign);
            if (np >= 0) {
                QTextCursor c(doc);
                c.setPosition(np);
                c.setPosition(np + 1, QTextCursor::KeepAnchor);
                selectedImageCursor = c;
            }
        }
        vp->setCursor(Qt::OpenHandCursor);
        QTimer::singleShot(0, this, [this]() {
            if (imageCursorAlive(selectedImageCursor, editor->document()))
                showOverlayForImage(selectedImageCursor);
        });
    }
    return true;
}

// Ctrl+V de imagem (print, "Copiar imagem") ou arquivo de imagem colado ou
// solto no texto. Entra centralizada, num parágrafo só dela, já selecionada
// (com as alças) pra pessoa ajustar o tamanho na hora.
bool MainWindow::insertImagesFromMime(const QMimeData *mime)
{
    struct Item { QString path; QSize size; };
    QList<Item> items;
    QStringList failed;

    const QStringList files = EditorImages::imageFiles(mime);
    for (const QString &f : files) {
        QImageReader r(f);
        r.setAutoTransform(true);
        QSize sz = r.size();
        if (!r.canRead() || !sz.isValid()) {
            failed << QFileInfo(f).fileName() + QStringLiteral(" (") + r.errorString() + QStringLiteral(")");
            continue;
        }
        if (r.transformation() & QImageIOHandler::TransformationRotate90) sz.transpose();
        // Arrastada ou colada como arquivo: vai pra dentro do projeto também.
        items.append({ProjectImages::importIntoProject(f, projectRoot), sz});
    }
    if (files.isEmpty() && EditorImages::hasRawImage(mime)) {
        const QImage img = qvariant_cast<QImage>(mime->imageData());
        if (img.isNull()) return false;
        // Imagem colada não tem arquivo: vira um dentro da pasta do projeto.
        const QString saved = saveCroppedImage(img, QStringLiteral("imagem-colada"), projectRoot);
        if (saved.isEmpty()) {
            QMessageBox::warning(this, tr("Inserir imagem"),
                                 tr("Não foi possível salvar a imagem colada."));
            return true;
        }
        items.append({saved, img.size()});
    }

    if (items.isEmpty()) {
        if (!failed.isEmpty())
            QMessageBox::warning(this, tr("Inserir imagem"),
                                 tr("O Qenna não conseguiu abrir:\n\n%1").arg(failed.join(QLatin1Char('\n'))));
        return !failed.isEmpty();
    }

    QTextCursor c = editor->textCursor();
    int pos = 0;
    bool before = true;
    EditorImages::insertionPointForCursor(c, pos, before);
    c.beginEditBlock();
    int lastPos = -1;
    QList<QPair<QString, int>> loaded;
    for (const Item &it : items) {
        const int w = qBound(40, qMin(it.size.width(), 320), imageMaxWidth());
        QTextImageFormat f;
        f.setName(QUrl::fromLocalFile(it.path).toString());
        f.setWidth(w);
        lastPos = EditorImages::insertAt(c, pos, before, f, EditorImages::Center, w);
        const QTextBlock b = editor->document()->findBlock(lastPos);
        pos = b.position() + b.length() - 1;
        before = false;
        loaded.append({f.name(), w});
    }
    c.endEditBlock();
    for (const auto &l : loaded) EditorImages::refreshResource(editor, QUrl(l.first), l.second);
    EditorImages::reflow(editor->document());

    // O cursor vai pra linha de baixo da imagem, pronto pra continuar escrevendo.
    QTextCursor after(editor->document());
    after.setPosition(lastPos + 1);
    if (after.movePosition(QTextCursor::NextBlock)) editor->setTextCursor(after);
    editor->setFocus();
    QTimer::singleShot(0, this, [this, lastPos]() {
        QTextCursor ic(editor->document());
        ic.setPosition(lastPos);
        ic.setPosition(lastPos + 1, QTextCursor::KeepAnchor);
        if (ic.charFormat().isImageFormat()) {
            editor->ensureCursorVisible();
            showOverlayForImage(ic);
        }
    });

    if (!failed.isEmpty())
        QMessageBox::warning(this, tr("Inserir imagem"),
                             tr("O Qenna não conseguiu abrir:\n\n%1").arg(failed.join(QLatin1Char('\n'))));
    return true;
}

void MainWindow::changeSelectedImageWidth(int delta)
{
    if (selectedImageCursor.isNull() || !selectedImageCursor.charFormat().isImageFormat()) return;
    QTextImageFormat fmt = selectedImageCursor.charFormat().toImageFormat();
    int newWidth = static_cast<int>(fmt.width() > 0 ? fmt.width() : 320) + delta;
    newWidth = qBound(60, newWidth, 1000);
    fmt.setWidth(newWidth);
    selectedImageCursor.setCharFormat(fmt);

    // Se a imagem está num frame float, manter a largura do frame em sincronia.
    QTextFrame *frame = selectedImageCursor.currentFrame();
    QTextFrame *root = editor->document()->rootFrame();
    if (frame && frame != root) {
        QTextFrameFormat ff = frame->frameFormat();
        const QTextFrameFormat::Position pos = ff.position();
        if (pos == QTextFrameFormat::FloatLeft || pos == QTextFrameFormat::FloatRight) {
            ff.setWidth(QTextLength(QTextLength::FixedLength, newWidth));
            frame->setFrameFormat(ff);
            const int frameStart = frame->firstPosition();
            const int docEnd = editor->document()->characterCount();
            Q_UNUSED(frameStart); Q_UNUSED(docEnd);
        }
    }

    imageOverlay->setCurrentWidth(newWidth);
    showOverlayForImage(selectedImageCursor);

    // Atualiza o cache de recurso com a nova largura para manter qualidade suave.
    refreshImageResource(editor, QUrl(fmt.name()), newWidth);
    EditorImages::reflow(editor->document());
}

void MainWindow::changeSelectedImageAlignment(int alignment)
{
    if (selectedImageCursor.isNull() || !selectedImageCursor.charFormat().isImageFormat()) return;

    QTextImageFormat fmt = selectedImageCursor.charFormat().toImageFormat();
    const QString fileUrl = fmt.name();
    const int w = static_cast<int>(fmt.width() > 0 ? fmt.width() : 320);

    QTextFrame *rootFrame = editor->document()->rootFrame();
    QTextFrame *currentFrame = selectedImageCursor.currentFrame();
    const bool inFloatFrame = (currentFrame && currentFrame != rootFrame &&
        (currentFrame->frameFormat().position() == QTextFrameFormat::FloatLeft ||
         currentFrame->frameFormat().position() == QTextFrameFormat::FloatRight));

    // Caminho rápido: Left <-> Right só altera o atributo do frame existente.
    // Operação atômica, sem mexer no fluxo do texto — nada de creep vertical.
    if (inFloatFrame && alignment != ImageOverlay::Center) {
        QTextFrameFormat ff = currentFrame->frameFormat();
        applyFloatFrameStyle(ff, alignment == ImageOverlay::Left, w);
        currentFrame->setFrameFormat(ff);
        // Forçar relayout do texto ao redor — Qt não reflowa sozinho após mudar o frame.
        const int frameStart = currentFrame->firstPosition();
        const int docEnd = editor->document()->characterCount();
        Q_UNUSED(frameStart); Q_UNUSED(docEnd);
        EditorImages::reflow(editor->document());
        imageOverlay->setCurrentAlignment(static_cast<ImageOverlay::Alignment>(alignment));
        showOverlayForImage(selectedImageCursor);
        return;
    }

    // Transição Center <-> Float: precisa remover e reconstruir.
    QTextCursor c(editor->document());
    c.beginEditBlock();

    if (inFloatFrame) {
        // Remover o frame inteiro, incluindo as marcas de fronteira.
        c.setPosition(currentFrame->firstPosition() - 1);
        c.setPosition(currentFrame->lastPosition() + 1, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    } else {
        // Imagem em bloco solitário (modo center). Limpa o bloco preservando-o.
        QTextBlock block = selectedImageCursor.block();
        c.setPosition(block.position());
        c.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }

    QTextImageFormat imgFmt;
    imgFmt.setName(fileUrl);
    imgFmt.setWidth(w);

    int newImagePos = -1;

    if (alignment == ImageOverlay::Center) {
        QTextBlockFormat bf;
        bf.setAlignment(Qt::AlignHCenter);
        bf.setTextIndent(0);
        bf.setTopMargin(EditorImages::kCenterGap);
        bf.setBottomMargin(EditorImages::kCenterGap);
        c.setBlockFormat(bf);
        c.insertImage(imgFmt);
        newImagePos = c.position() - 1;
    } else {
        QTextFrameFormat ff;
        applyFloatFrameStyle(ff, alignment == ImageOverlay::Left, w);
        c.insertFrame(ff);
        c.insertImage(imgFmt);
        newImagePos = c.position() - 1;
    }

    c.endEditBlock();
    EditorImages::reflow(editor->document());

    if (newImagePos >= 0) {
        QTextCursor found(editor->document());
        found.setPosition(newImagePos);
        found.setPosition(newImagePos + 1, QTextCursor::KeepAnchor);
        if (found.charFormat().isImageFormat()) {
            selectedImageCursor = found;
        }
    }
    imageOverlay->setCurrentAlignment(static_cast<ImageOverlay::Alignment>(alignment));
    showOverlayForImage(selectedImageCursor);
}

void MainWindow::applyProjectRoot(const QString& root)
{
    m_discardedForMenu = false;
    // folha de personagem aberta ao lado da gaveta é do projeto anterior
    if (m_elementSheet) m_elementSheet->reject();
    if (quickSavePopup) quickSavePopup->hide();
    if (drawerQuickPopup) drawerQuickPopup->hide();
    unloadMesa();   // grava a do projeto que sai, antes de os stores trocarem
    projectRoot = root;
    QString err;
    // Raiz vazia = fechar o projeto (closeProject): nada de criar pastas.
    if (!root.isEmpty()) ProjectStorage::ensureProjectDirs(root, &err);
    if (editorHost) editorHost->setProjectRoot(root);
    if (projectSaver) projectSaver->setProjectRoot(root);
    if (drawerListPanel) drawerListPanel->setProjectRoot(root);
    if (wordCounter) wordCounter->setProjectRoot(root);
    if (refMenuPanel) refMenuPanel->setProjectRoot(root);
    if (statsPanel) statsPanel->setProjectRoot(root);
    if (aiChatPanel) {
        aiChatPanel->setProjectRoot(root);
        aiChatPanel->setKnownProjects(loadRecentProjects());
    }
    if (characterSheetPanel) characterSheetPanel->setProjectRoot(root);
    if (globalSearchPanel) globalSearchPanel->setProjectRoot(root);
    if (elementsStore) elementsStore->setProjectRoot(root);
    PhotoOriginals::setProjectRoot(root);
    ImageCropDialog::setElements(elementsStore);
    if (spellChecker) spellChecker->setProjectRoot(root);
    if (markerStore) {
        markerStore->setProjectRoot(root);
        markerStore->load();
    }
    if (trechoStore) {
        trechoStore->setProjectRoot(root);
        trechoStore->load();
    }
    if (notesStore) {
        notesStore->setProjectRoot(root);
        notesStore->load();
    }
    if (mapPinsStore) {
        mapPinsStore->setProjectRoot(root);
        mapPinsStore->load();
    }
    if (pensarioPanel) pensarioPanel->refresh();
    if (glossaryStore) {
        glossaryStore->setProjectRoot(root);
        if (glossaryIndex) glossaryIndex->setProjectRoot(root);
        glossaryStore->load();
        if (glossaryInText) glossaryInText->scheduleRefresh();
        if (spellChecker) spellChecker->setGlossaryWords(glossaryStore->terms());
    }
    if (memoriesStore) {
        memoriesStore->setProjectRoot(root);
        if (pensarioPanel) pensarioPanel->setMemoriesStore(memoriesStore);
        memoriesStore->load();
    }
    if (ganchoStore) {
        ganchoStore->setProjectRoot(root);
        ganchoStore->load();
    }
    if (dialogueStore) {
        dialogueStore->setProjectRoot(root);
        if (pensarioPanel) {
            pensarioPanel->resetDialogueFilterState();
            pensarioPanel->setDialogueStore(dialogueStore);
        }
        dialogueStore->load();
    }
    if (construtorStore) {
        construtorStore->setProjectRoot(root);
        construtorStore->load();
        // O Construtor embutido é reconstruído aqui via setConstrutorStore()
        // (que já lida com o mesmo ponteiro sendo reaproveitado entre
        // projetos) — não tem mais janela própria pra recarregar em separado.
        if (territorioWindow) territorioWindow->setConstrutorStore(construtorStore);
    }
    if (territorioStore) {
        territorioStore->setProjectRoot(root);
        territorioStore->load();
        if (territorioWindow) territorioWindow->setStore(territorioStore);
    }
    if (worldStore) {
        if (characterSheetPanel) characterSheetPanel->flushArticles();   // artigo digitado na ficha
        worldStore->setProjectRoot(root);   // grava o pendente do projeto anterior antes
        worldStore->load();
    }
    if (criadorWindow) syncCriadorSources();
    if (lousaPanel) {
        lousaPanel->setProjectModel(projectModel);
        lousaPanel->setElementsStore(elementsStore);
        lousaPanel->setProjectRoot(root);
    }
    if (cartoPanel) { cartoPanel->setProjectRoot(root); connectCartoProject(); }
    if (timelinePanel) {
        timelinePanel->setProjectModel(projectModel);
        timelinePanel->setProjectRoot(root);
    }

    if (sheetTemplatesStore) {
        sheetTemplatesStore->setProjectRoot(root);
        sheetTemplatesStore->load();
    }

    if (remindersStore) {
        remindersStore->setProjectRoot(root);
        remindersStore->load();
        if (toolbar) toolbar->setReminderBadge(remindersStore->hasActive());
        if (rightBar) rightBar->setReminderBadge(remindersStore->hasActive());
        // Toast de boas-vindas: lista os lembretes ativos ao abrir o projeto.
        if (remindersStore->hasActive()) {
            QTimer::singleShot(800, this, [this]() {
                if (!remindersStore) return;
                const QVector<Reminder> actives = remindersStore->active();
                if (actives.isEmpty()) return;
                const int n = actives.size();
                const QString title = n == 1
                    ? tr("Lembrete")
                    : tr("Lembretes (%1)").arg(n);
                QStringList lines;
                for (int i = 0; i < qMin(n, 3); ++i)
                    lines << actives[i].text;
                if (n > 3) lines << tr("+ %1 mais").arg(n - 3);
                showReminderToast(title, lines.join(QStringLiteral("\n")));
            });
        }
    }
    loadMesa();   // por último: os Recentes leem os stores já carregados
    // Atualiza o título com o nome da pasta do projeto.
    const QString name = root.isEmpty() ? QString() : QDir(root).dirName();   // sem projeto: QDir("") dá "."
    baseWindowTitle = name.isEmpty() ? tr("Qenna Writer") : tr("Qenna Writer — %1").arg(name);
    setWindowTitle(baseWindowTitle);
    armToolTips();   // dicas das ferramentas ainda devendo (Tutorial Lab 2)
}

bool MainWindow::confirmDiscardOrSave(bool* discarded)
{
    if (discarded) *discarded = false;
    if (!projectSaver) return true;
    if (m_discardedForMenu) return true;   // já respondeu "Descartar" ao ir pro menu
    if (editorHost) editorHost->syncEditorToCache();
    if (!projectSaver->hasDirtyContent()) return true;

    const bool isDraft = m_ideaDraftActive && projectRoot.isEmpty();
    // a folha aparece em cima de quem está na tela (editor ou menu principal)
    QWidget* host = (mainMenuDialog && mainMenuDialog->isVisible()) ? static_cast<QWidget*>(mainMenuDialog)
                                                                    : static_cast<QWidget*>(this);
    const Sheets::SaveChoice choice = Sheets::askSaveChanges(host,
        isDraft ? tr("Você tem uma ideia não salva. Salvar antes de continuar?")
                : tr("Há alterações no projeto atual. Salvar antes de continuar?"));
    if (choice == Sheets::SaveChoice::Cancel) return false;
    if (discarded) *discarded = choice == Sheets::SaveChoice::Discard;
    if (choice == Sheets::SaveChoice::Save) {
        // No modo rascunho não há projeto ainda pra salvar — formaliza
        // primeiro (wizard enxuto). Se o usuário cancelar o wizard, trata
        // como cancelamento da ação original também (não segue descartando).
        if (isDraft) {
            formalizeIdeaDraft();
            if (m_ideaDraftActive) return false;
        } else if (!projectSaver->saveProject()) {
            return false;
        }
    }
    return true;
}

bool MainWindow::loadProjectFrom(const QString& root, QString* errorOut)
{
    if (root.isEmpty()) {
        if (errorOut) *errorOut = tr("Caminho do projeto vazio.");
        return false;
    }
    if (!QDir(root).exists()) {
        if (errorOut) *errorOut = tr("Pasta do projeto não existe: %1").arg(root);
        return false;
    }
    QString guardReason;
    if (SystemFolderGuard::isProtected(root, &guardReason)) {
        if (errorOut) {
            *errorOut = tr("Esta pasta é %1, não um projeto — abri-la aqui criaria "
                           "arquivos do Qenna Writer dentro dela e depois excluí-la "
                           "apagaria tudo que já existe lá. Escolha (ou crie) uma "
                           "subpasta dedicada ao projeto.").arg(guardReason);
        }
        return false;
    }
    QString ensureErr;
    if (!ProjectStorage::ensureProjectDirs(root, &ensureErr)) {
        if (errorOut) *errorOut = ensureErr;
        return false;
    }

    // Lê o índice ANTES de esvaziar a memória e apontar tudo pro projeto: se
    // a leitura falhar, nada muda e nada é gravado. (06/12/2026: a luz caiu,
    // o índice do A Motorista não abriu, o projeto ficou aberto vazio e o
    // salvamento automático gravou o vazio por cima.)
    const QString indexPath = ProjectStorage::indexPath(root);
    bool hasIndex = QFile::exists(indexPath);
    QJsonObject indexObj;
    QString recoveredNote;
    // Sem índice mas com a cópia anterior ao lado: o índice sumiu (não é
    // projeto novo). Cai no mesmo resgate de quando ele está ilegível.
    const bool indexMissing = !hasIndex && QFile::exists(ProjectStorage::previousIndexPath(root));
    if (hasIndex || indexMissing) {
        bool ok = false;
        QString readErr = tr("O arquivo project.mira.json sumiu da pasta do projeto.");
        if (hasIndex) indexObj = ProjectStorage::readIndex(root, &ok, &readErr);
        if (!ok) {
            // Índice ilegível: volta pra gravação anterior, guardada ao lado.
            // O ilegível não é apagado: muda de nome e fica na pasta.
            const QString prevPath = ProjectStorage::previousIndexPath(root);
            bool prevOk = false;
            QJsonObject prevObj;
            if (QFile::exists(prevPath)) {
                QFile pf(prevPath);
                if (pf.open(QIODevice::ReadOnly)) {
                    QJsonParseError pe;
                    const QJsonDocument pd = QJsonDocument::fromJson(pf.readAll(), &pe);
                    prevOk = pe.error == QJsonParseError::NoError && pd.isObject()
                          && !ProjectStorage::indexLooksEmpty(pd.object());
                    if (prevOk) prevObj = pd.object();
                }
            }
            const QString when = QFileInfo(prevPath).lastModified().toString(QStringLiteral("dd/MM/yyyy HH:mm"));
            const QString keptName = QStringLiteral("project.mira.json.ilegivel-%1")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd-HHmmss")));
            if (!prevOk || (hasIndex && !QFile::rename(indexPath, ProjectStorage::joinPath(root, keptName)))) {
                if (errorOut) {
                    *errorOut = tr("O Qenna não conseguiu ler o índice deste projeto (project.mira.json) e não "
                                   "mexeu em nada. Se o computador acabou de ligar, espere um pouco e tente de "
                                   "novo. Se continuar, restaure o índice de um backup do projeto.\n\n%1").arg(readErr);
                }
                return false;
            }
            indexObj = prevObj;
            const bool wasMissing = !hasIndex;
            hasIndex = true;
            if (wasMissing) {
                recoveredNote = tr("O índice deste projeto (project.mira.json) tinha sumido da pasta. O Qenna abriu "
                                   "a cópia da gravação anterior, de %1: o texto dos capítulos não é afetado, mas "
                                   "uma mudança feita nos últimos instantes pode não estar aí.").arg(when);
            } else recoveredNote = tr("O índice deste projeto estava ilegível (isso acontece quando a luz cai ou o "
                               "computador desliga no meio de uma gravação). O Qenna abriu a cópia da gravação "
                               "anterior, de %1: o texto dos capítulos não é afetado, mas uma mudança feita nos "
                               "últimos instantes antes do problema pode não estar aí.\n\nO arquivo ilegível foi "
                               "guardado na pasta do projeto como %2.").arg(when, keptName);
        }
    }

    // Limpa estado em memória.
    if (editorHost) editorHost->disable();
    if (docCache) docCache->clear();
    if (projectModel) projectModel->clear();
    if (elementsStore) elementsStore->clear();
    m_ideaDraftActive = false;
    m_ideaDraftChapterId.clear();

    // A partir daqui é I/O síncrono pesado (project.mira.json + todos os
    // stores) — em projetos grandes trava a thread por vários segundos com
    // cara de app travado. Toast antes + processEvents força o repaint na
    // unha (mesmo padrão do onThemePanelRequested). Centraliza no Main Menu
    // quando ele está na tela (é a janela visível durante o clique de abrir
    // projeto); cai pro MainWindow nos outros 2 chamadores (autoload no
    // startup e "abrir esse projeto" vindo do AIChatPanel), onde o Main Menu
    // não está em cena.
    QWidget* loadingHost = (mainMenuDialog && mainMenuDialog->isVisible())
        ? static_cast<QWidget*>(mainMenuDialog) : static_cast<QWidget*>(this);
    auto* loadingToast = new LoadingToast(loadingHost, tr("Carregando…"));
    loadingToast->show();
    loadingToast->raise();
    loadingToast->repaint();
    QApplication::processEvents();

    applyProjectRoot(root);

    // Carrega o índice lido lá em cima, se existir.
    if (hasIndex) {
        projectModel->loadFromJson(indexObj);
        applyProjectTypeDefaults();
    }

    if (elementsStore) elementsStore->load();
    // Trava das fichas e das falas (09/12/2026): se o arquivo não abriu, o store fica só leitura e o
    // usuário fica sabendo; se veio da cópia .anterior, entra no aviso de recuperação.
    QString lockedNote;
    if (elementsStore) {
        if (!elementsStore->recoveryNote().isEmpty()) {
            if (!recoveredNote.isEmpty()) recoveredNote += QStringLiteral("\n\n");
            recoveredNote += elementsStore->recoveryNote();
            elementsStore->save();
        } else if (elementsStore->loadFailed()) {
            lockedNote = tr("O arquivo das fichas (elements.json) não abriu. Para não apagar nada, o Qenna não vai "
                            "gravar mudanças nas fichas até você reabrir o projeto. Se ele estiver numa pasta de "
                            "nuvem ou o antivírus estiver segurando o arquivo, feche o Qenna, espere um pouco e abra de novo.");
        }
    }
    if (dialogueStore && dialogueStore->loadFailed()) {
        if (!lockedNote.isEmpty()) lockedNote += QStringLiteral("\n\n");
        lockedNote += tr("O arquivo das falas detectadas (dialogs.json) não abriu. As correções de falas não serão "
                         "gravadas até você reabrir o projeto, para não apagar as que já existem.");
    }

    // Restaura estado de detecção (nunca/ignorados) salvo por projeto —
    // decisão do usuário nunca deve precisar ser repetida (ver saveDetectionState).
    {
        QSettings qs;
        qs.beginGroup(QStringLiteral("detectionState"));
        const QString phash = QString::fromLatin1(
            QCryptographicHash::hash(root.toUtf8(), QCryptographicHash::Md5).toHex());
        qs.beginGroup(phash);
        const QStringList neverList = qs.value(QStringLiteral("neverIds")).toStringList();
        detectionNeverIds = QSet<QString>(neverList.cbegin(), neverList.cend());
        const QStringList rejectedList = qs.value(QStringLiteral("rejectedKeys")).toStringList();
        detectionRejectedKeys = QSet<QString>(rejectedList.cbegin(), rejectedList.cend());
        qs.endGroup();
        qs.endGroup();
    }

    rememberLastProject(root);
    restoreLastDocFor(root);
    loadResumeTrail();

    loadingToast->deleteLater();

    // Mostra a janela principal agora que tem projeto pra editar. Útil quando
    // o app começou escondido (sem autoOpen) e o user escolheu pelo menu.
    if (!isVisible()) show();
    if (!recoveredNote.isEmpty()) {
        // Grava já o índice recuperado, pra o projeto não ficar sem project.mira.json.
        if (projectSaver) projectSaver->saveProject();
        QTimer::singleShot(0, this, [this, recoveredNote]() {
            QMessageBox::information(this, tr("Projeto recuperado"), recoveredNote);
        });
    }
    if (!lockedNote.isEmpty()) {
        QTimer::singleShot(0, this, [this, lockedNote]() {
            QMessageBox::warning(this, tr("Arquivo do projeto não abriu"), lockedNote);
        });
    }
    maybeShowMapMoved();
    return true;
}

void MainWindow::rememberLastProject(const QString& root)
{
    QSettings settings;
    settings.setValue(QStringLiteral("lastProjectPath"), root);

    // Atualiza lista de recentes: move/insere no topo, limita a 12.
    QStringList list = settings.value(QStringLiteral("recentProjects/list"))
                           .toStringList();
    const QString clean = QDir::cleanPath(root);
    list.removeAll(clean);
    for (int i = list.size() - 1; i >= 0; --i) {
        if (QDir::cleanPath(list.at(i)) == clean) list.removeAt(i);
    }
    list.prepend(clean);
    while (list.size() > 12) list.removeLast();
    settings.setValue(QStringLiteral("recentProjects/list"), list);
}

QString MainWindow::loadLastProjectPath() const
{
    QSettings settings;
    return settings.value(QStringLiteral("lastProjectPath")).toString();
}

QStringList MainWindow::loadRecentProjects() const
{
    QSettings settings;
    QStringList list = settings.value(QStringLiteral("recentProjects/list"))
                           .toStringList();
    // Compat: se a lista não existir, semeia com o último projeto, se houver.
    if (list.isEmpty()) {
        const QString last = settings.value(QStringLiteral("lastProjectPath")).toString();
        if (!last.isEmpty()) list << QDir::cleanPath(last);
    }
    // Filtra paths que não existem mais — não regrava (deixa pro próximo save).
    QStringList alive;
    for (const QString& p : list) {
        if (!p.isEmpty() && QDir(p).exists()) alive << p;
    }
    return alive;
}

void MainWindow::saveRecentProjects(const QStringList& list)
{
    QSettings settings;
    settings.setValue(QStringLiteral("recentProjects/list"), list);
}

void MainWindow::showReminderToast(const QString& title, const QString& body, const QString& reminderId)
{
    // Constrói o widget na primeira chamada.
    if (!m_reminderToast) {
        m_reminderToast = new QFrame(this);
        m_reminderToast->setObjectName(QStringLiteral("reminderToast"));
        m_reminderToast->setAttribute(Qt::WA_TransparentForMouseEvents, false);
        m_reminderToast->setFixedWidth(300);

        auto* shadow = new QGraphicsDropShadowEffect(m_reminderToast);
        shadow->setBlurRadius(18);
        shadow->setColor(QColor(0, 0, 0, 160));
        shadow->setOffset(0, 3);
        m_reminderToast->setGraphicsEffect(shadow);

        auto* root = new QVBoxLayout(m_reminderToast);
        root->setContentsMargins(14, 10, 14, 10);
        root->setSpacing(4);

        auto* topRow = new QHBoxLayout();
        topRow->setSpacing(6);
        m_reminderToastTitle = new QLabel(m_reminderToast);
        m_reminderToastTitle->setObjectName(QStringLiteral("rtTitle"));
        topRow->addWidget(m_reminderToastTitle, 1);
        auto* closeBtn = new QToolButton(m_reminderToast);
        closeBtn->setText(QStringLiteral("×"));
        closeBtn->setObjectName(QStringLiteral("rtClose"));
        closeBtn->setCursor(Qt::PointingHandCursor);
        connect(closeBtn, &QToolButton::clicked, m_reminderToast, &QFrame::hide);
        topRow->addWidget(closeBtn);
        root->addLayout(topRow);

        m_reminderToastBody = new QLabel(m_reminderToast);
        m_reminderToastBody->setObjectName(QStringLiteral("rtBody"));
        m_reminderToastBody->setWordWrap(true);
        root->addWidget(m_reminderToastBody);

        // aviso de um lembrete (20/12): resolve dali mesmo
        m_reminderToastActions = new QWidget(m_reminderToast);
        auto* ar = new QHBoxLayout(m_reminderToastActions);
        ar->setContentsMargins(0, 4, 0, 0);
        ar->setSpacing(4);
        auto* doneBtn = new QToolButton(m_reminderToastActions);
        doneBtn->setObjectName(QStringLiteral("rtAction"));
        doneBtn->setText(tr("Feito"));
        doneBtn->setCursor(Qt::PointingHandCursor);
        connect(doneBtn, &QToolButton::clicked, this, [this]() {
            if (remindersStore && !m_reminderToastId.isEmpty()) remindersStore->complete(m_reminderToastId);
            m_reminderToast->hide();
        });
        auto* laterBtn = new QToolButton(m_reminderToastActions);
        laterBtn->setObjectName(QStringLiteral("rtAction"));
        laterBtn->setText(tr("Adiar 10 min"));
        laterBtn->setCursor(Qt::PointingHandCursor);
        connect(laterBtn, &QToolButton::clicked, this, [this]() {
            if (remindersStore && !m_reminderToastId.isEmpty())
                remindersStore->setDue(m_reminderToastId, QDateTime::currentMSecsSinceEpoch() + 10 * 60 * 1000, true);
            m_reminderToast->hide();
        });
        ar->addWidget(doneBtn);
        ar->addWidget(laterBtn);
        ar->addStretch(1);
        root->addWidget(m_reminderToastActions);

        m_reminderToastTimer = new QTimer(this);
        m_reminderToastTimer->setSingleShot(true);
        connect(m_reminderToastTimer, &QTimer::timeout,
                m_reminderToast, &QFrame::hide);

        m_reminderToast->hide();
    }

    // Aplica tema.
    m_reminderToast->setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#reminderToast {"
        "  background: %1; border: 1px solid %2; border-radius: @radius-panel;"
        "}"
        "QLabel#rtTitle { color: %3; font-size: 13px; font-weight: 600; }"
        "QLabel#rtBody  { color: %4; font-size: 12px; }"
        "QToolButton#rtClose {"
        "  background: transparent; border: none;"
        "  color: %4; font-size: 16px; font-weight: 300;"
        "}"
        "QToolButton#rtClose:hover { color: %3; }"
        "QToolButton#rtAction {"
        "  background: transparent; border: 1px solid %2; border-radius: 11px;"
        "  color: %3; font-size: 12px; padding: 3px 10px;"
        "}"
        "QToolButton#rtAction:hover { border-color: %4; }"
    ).arg(Theme::panelBackground(),
         Theme::panelBorder(),
         Theme::textPrimary(),
         Theme::textMuted())));

    m_reminderToastTitle->setText(title);
    m_reminderToastBody->setText(body);
    m_reminderToastBody->setVisible(!body.isEmpty());
    m_reminderToastId = reminderId;
    m_reminderToastActions->setVisible(!reminderId.isEmpty());

    m_reminderToast->adjustSize();
    positionReminderToast();
    m_reminderToast->show();
    m_reminderToast->raise();
    m_reminderToastTimer->start(reminderId.isEmpty() ? 5000 : 30000);   // com botões, dá tempo de resolver
}

void MainWindow::positionReminderToast()
{
    const int margin = 16;
    const QRect r = rect();
    int bottom = r.bottom() - margin;
    if (m_reminderToast) {
        m_reminderToast->move(r.right() - m_reminderToast->width() - margin,
                              bottom - m_reminderToast->height());
        if (m_reminderToast->isVisible()) bottom -= m_reminderToast->height() + 10;
    }
    // Um lembrete pode chegar no meio do backup: um fica em cima do outro.
    if (m_backupToast)
        m_backupToast->move(r.right() - m_backupToast->width() - margin, bottom - m_backupToast->height());
}

void MainWindow::startBackup(bool automatic, bool closing)
{
    if (m_backupJob || projectRoot.isEmpty()) return;

    auto* job = new BackupService::Job(projectRoot, BackupService::loadSettings().folder, this);
    m_backupJob = job;
    refreshBackupStatusLabel();

    // O automático roda em segundo plano (21/12/2026, com os intervalos de 20
    // minutos): sem aviso de "fazendo" nem de "pronto". Só a falha aparece, e uma
    // vez por sessão; repetindo depois disso, tenta em silêncio.
    const bool silent = automatic;
    const bool quiet = automatic && m_backupFailWarnedThisSession;

    connect(job, &BackupService::Job::progress, this, [this, silent](int percent, int done, int total) {
        if (silent || !m_backupToast) return;
        m_backupToastBody->setText(tr("%1 de %2 arquivos · %3%").arg(done).arg(total).arg(percent));
        m_backupToastBar->setValue(percent);
    });
    connect(job, &BackupService::Job::finished, this,
            [this, job, automatic, quiet, closing](bool ok, const QString& zipPath, const QString& error) {
        m_backupJob = nullptr;
        job->deleteLater();
        refreshBackupStatusLabel();

        if (closing) { finishCloseBackup(ok, zipPath, error); return; }

        const QString saved = tr("Projeto salvo em:\n%1").arg(zipPath);
        if (ok && automatic) {
            m_backupFailWarnedThisSession = false;
        } else if (ok) {
            showBackupToast(tr("Backup concluído"), saved, BackupToastState::Done);
        } else if (error.isEmpty() || quiet) {
            if (m_backupToast && !automatic) m_backupToast->hide();
        } else if (!zipPath.isEmpty()) {
            // Arquivo que não deu pra ler: cópia parcial guardada como "(incompleto)".
            if (automatic) m_backupFailWarnedThisSession = true;
            showBackupToast(tr("Backup incompleto"), error, BackupToastState::Failed);
        } else if (automatic) {
            m_backupFailWarnedThisSession = true;
            showBackupToast(tr("Backup automático falhou"), error, BackupToastState::Failed);
        } else {
            showBackupToast(tr("Erro ao fazer backup"), error, BackupToastState::Failed);
        }
    });

    if (closing)
        showBackupToast(tr("Fazendo backup antes de fechar…"), tr("Preparando os arquivos"), BackupToastState::Working);
    else if (!silent)
        showBackupToast(tr("Fazendo backup…"), tr("Preparando os arquivos"), BackupToastState::Working);
    job->start();
}

// Backup ao fechar o Qenna (21/12/2026, pedido do Pe; o Mira 1 fazia). Chamado
// no closeEvent depois do salvamento: true = o fechamento ficou esperando o
// backup (a janela fecha sozinha quando ele acabar).
bool MainWindow::backupBeforeClose(QCloseEvent* event)
{
    if (m_closeBackupDone || projectRoot.isEmpty()) return false;
    if (m_closeBackupPending) { event->ignore(); return true; }   // já esperando
    const BackupService::Settings s = BackupService::loadSettings();
    if (!s.onClose || s.folder.trimmed().isEmpty()) return false;
    // Nada mudou desde o último backup inteiro: o zip sairia igual, fecha direto.
    if (!m_backupJob && !BackupService::changedSince(projectRoot, s.folder, BackupService::lastBackupAt(projectRoot)))
        return false;
    event->ignore();
    m_closeBackupPending = true;
    // Um automático no meio do caminho: para e começa o de fechar, que é o que vale.
    if (m_backupJob) m_backupJob->cancel();
    startBackup(/*automatic=*/false, /*closing=*/true);
    return true;
}

void MainWindow::finishCloseBackup(bool ok, const QString& zipPath, const QString& error)
{
    m_closeBackupPending = false;
    // Pronto, ou a pessoa clicou em Cancelar no aviso: fecha.
    const bool cancelled = !ok && error.isEmpty() && zipPath.isEmpty();
    if (!ok && !cancelled) {
        if (m_backupToast) m_backupToast->hide();
        const auto choice = QMessageBox::question(this, tr("Backup ao fechar"),
            tr("O backup antes de fechar não deu certo:\n\n%1\n\nFechar mesmo assim?").arg(error),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (choice != QMessageBox::Yes) return;
    }
    m_closeBackupDone = true;
    QTimer::singleShot(0, this, &QWidget::close);
}

void MainWindow::showBackupToast(const QString& title, const QString& body, BackupToastState state)
{
    if (!m_backupToast) {
        m_backupToast = new QFrame(this);
        m_backupToast->setObjectName(QStringLiteral("backupToast"));
        m_backupToast->setFixedWidth(300);

        auto* shadow = new QGraphicsDropShadowEffect(m_backupToast);
        shadow->setBlurRadius(18);
        shadow->setColor(QColor(0, 0, 0, 160));
        shadow->setOffset(0, 3);
        m_backupToast->setGraphicsEffect(shadow);

        auto* root = new QVBoxLayout(m_backupToast);
        root->setContentsMargins(14, 10, 14, 12);
        root->setSpacing(6);

        auto* topRow = new QHBoxLayout();
        topRow->setSpacing(6);
        m_backupToastTitle = new QLabel(m_backupToast);
        m_backupToastTitle->setObjectName(QStringLiteral("btTitle"));
        topRow->addWidget(m_backupToastTitle, 1);
        m_backupToastCancel = new QToolButton(m_backupToast);
        m_backupToastCancel->setText(tr("Cancelar"));
        m_backupToastCancel->setObjectName(QStringLiteral("btCancel"));
        m_backupToastCancel->setCursor(Qt::PointingHandCursor);
        connect(m_backupToastCancel, &QToolButton::clicked, this, [this]() {
            if (m_backupJob) m_backupJob->cancel();
        });
        topRow->addWidget(m_backupToastCancel);
        m_backupToastClose = new QToolButton(m_backupToast);
        m_backupToastClose->setText(QStringLiteral("×"));
        m_backupToastClose->setObjectName(QStringLiteral("btClose"));
        m_backupToastClose->setCursor(Qt::PointingHandCursor);
        connect(m_backupToastClose, &QToolButton::clicked, m_backupToast, &QFrame::hide);
        topRow->addWidget(m_backupToastClose);
        root->addLayout(topRow);

        m_backupToastBody = new QLabel(m_backupToast);
        m_backupToastBody->setObjectName(QStringLiteral("btBody"));
        m_backupToastBody->setWordWrap(true);
        root->addWidget(m_backupToastBody);

        m_backupToastBar = new QProgressBar(m_backupToast);
        m_backupToastBar->setObjectName(QStringLiteral("btBar"));
        m_backupToastBar->setRange(0, 100);
        m_backupToastBar->setTextVisible(false);
        m_backupToastBar->setFixedHeight(5);
        root->addWidget(m_backupToastBar);

        m_backupToastTimer = new QTimer(this);
        m_backupToastTimer->setSingleShot(true);
        connect(m_backupToastTimer, &QTimer::timeout, m_backupToast, &QFrame::hide);
    }

    m_backupToast->setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#backupToast { background: %1; border: 1px solid %2; border-radius: @radius-panel; }"
        "QLabel#btTitle { color: %3; font-size: 13px; font-weight: 600; }"
        "QLabel#btBody  { color: %4; font-size: 12px; }"
        "QToolButton#btClose { background: transparent; border: none; color: %4; font-size: 16px; font-weight: 300; }"
        "QToolButton#btCancel { background: transparent; border: none; color: %4; font-size: 12px; }"
        "QToolButton#btClose:hover, QToolButton#btCancel:hover { color: %3; }"
        "QProgressBar#btBar { background: %2; border: none; border-radius: 2px; }"
        "QProgressBar#btBar::chunk { background: %5; border-radius: 2px; }"
    ).arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textPrimary(),
          Theme::textMuted(), Theme::accentDefault())));

    const bool working = state == BackupToastState::Working;
    m_backupToastTitle->setText(title);
    m_backupToastBody->setText(body);
    m_backupToastCancel->setVisible(working);
    m_backupToastClose->setVisible(!working);
    m_backupToastBar->setVisible(working);
    if (working) m_backupToastBar->setValue(0);

    m_backupToast->adjustSize();
    m_backupToast->show();
    m_backupToast->raise();
    positionReminderToast();

    // Erro fica até a pessoa fechar: é o aviso de que não existe cópia nova.
    m_backupToastTimer->stop();
    if (state == BackupToastState::Done) m_backupToastTimer->start(6000);
}

static QString formatUpdateNotes(const QString& markdown, int maxChars = 6000)
{
    QStringList out;
    for (const QString& raw : markdown.split(QLatin1Char('\n'))) {
        QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('#'))) continue; // pula headings
        // Bullets: "- " ou "* " → "•"
        if ((line.startsWith(QStringLiteral("- ")) || line.startsWith(QStringLiteral("* "))))
            line = QStringLiteral("• ") + line.mid(2);
        // Remove marcadores **bold** e *italic*
        static const QRegularExpression boldRe(QStringLiteral("\\*{1,3}([^*\\n]+)\\*{1,3}"));
        line.replace(boldRe, QStringLiteral("\\1"));
        out.append(line);
    }
    while (!out.isEmpty() && out.first().isEmpty()) out.removeFirst();
    while (!out.isEmpty() && out.last().isEmpty())  out.removeLast();

    QString text = out.join(QLatin1Char('\n'));
    // Colapsa 3+ quebras de linha em 2
    static const QRegularExpression blankRe(QStringLiteral("\\n{3,}"));
    text.replace(blankRe, QStringLiteral("\n\n"));
    text = text.trimmed();

    if (text.length() <= maxChars) return text;
    int pos = text.lastIndexOf(QLatin1Char('\n'), maxChars);
    if (pos < maxChars / 2) pos = maxChars;
    return text.left(pos).trimmed() + QStringLiteral("\n…");
}

void MainWindow::showUpdateToast(const QString& version, const QString& downloadUrl,
                                 const QString& releaseNotes)
{
    m_updateVersion = version;
    m_updateDownloadUrl = downloadUrl;
    if (!downloadUrl.isEmpty() && version != m_appUpdateVersion) {
        m_appUpdateVersion = version;
        m_appUpdateUrl = downloadUrl;
        m_appUpdateNotes = formatUpdateNotes(releaseNotes);
        m_appUpdateDismissed = false;
    }
    // Parou no meio = a versão oferecida é a mesma que o exe já diz ser.
    m_appUpdateIncomplete = !m_installIncompleteVersion.isEmpty()
        && UpdateChecker::compareVersions(version, QStringLiteral(APP_VERSION)) == 0;
    m_appUpdateReady = !cachedUpdateSetup(version).isEmpty();
    syncMenuUpdateBanner();

    if (!m_updateToast) {
        m_updateToast = new QFrame(this);
        m_updateToast->setObjectName(QStringLiteral("updateToast"));
        m_updateToast->setFixedWidth(300);

        auto* shadow = new QGraphicsDropShadowEffect(m_updateToast);
        shadow->setBlurRadius(18);
        shadow->setColor(QColor(0, 0, 0, 160));
        shadow->setOffset(0, 3);
        m_updateToast->setGraphicsEffect(shadow);

        auto* root = new QVBoxLayout(m_updateToast);
        root->setContentsMargins(14, 10, 14, 10);
        root->setSpacing(8);

        auto* topRow = new QHBoxLayout();
        topRow->setSpacing(6);
        m_updateToastLabel = new QLabel(m_updateToast);
        m_updateToastLabel->setObjectName(QStringLiteral("utTitle"));
        m_updateToastLabel->setWordWrap(true);
        topRow->addWidget(m_updateToastLabel, 1);
        auto* closeBtn = new QToolButton(m_updateToast);
        closeBtn->setText(QStringLiteral("×"));
        closeBtn->setObjectName(QStringLiteral("utClose"));
        closeBtn->setCursor(Qt::PointingHandCursor);
        connect(closeBtn, &QToolButton::clicked, m_updateToast, &QFrame::hide);
        topRow->addWidget(closeBtn);
        root->addLayout(topRow);

        m_updateToastNotes = new QLabel(m_updateToast);
        m_updateToastNotes->setObjectName(QStringLiteral("utNotes"));
        m_updateToastNotes->setWordWrap(true);
        m_updateToastNotes->setAlignment(Qt::AlignTop | Qt::AlignLeft);

        m_updateToastNotesScroll = new QScrollArea(m_updateToast);
        m_updateToastNotesScroll->setObjectName(QStringLiteral("utNotesScroll"));
        m_updateToastNotesScroll->setWidget(m_updateToastNotes);
        m_updateToastNotesScroll->setWidgetResizable(true);
        m_updateToastNotesScroll->setFrameShape(QFrame::NoFrame);
        m_updateToastNotesScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        // Sem isso, o viewport (widget interno do scroll area) não herda o
        // "background: transparent" do QSS — fica com o fundo padrão do SO
        // por cima do fundo do toast (mesmo bug de QAbstractScrollArea que já
        // mordeu StatsPanel/AIChatPanel; ver memória qt-viewport-transparent-bg-bug).
        m_updateToastNotesScroll->viewport()->setStyleSheet(QStringLiteral("background: transparent;"));
        // Cresce com o conteúdo até um teto — notas curtas não sobram espaço
        // vazio, notas longas (patch notes com várias seções) rolam em vez de
        // cortar o texto ou empurrar o toast pra fora da tela.
        m_updateToastNotesScroll->setMaximumHeight(260);
        m_updateToastNotesScroll->hide();
        root->addWidget(m_updateToastNotesScroll);

        m_updateToastError = new QLabel(m_updateToast);
        m_updateToastError->setObjectName(QStringLiteral("utError"));
        m_updateToastError->setWordWrap(true);
        m_updateToastError->hide();
        root->addWidget(m_updateToastError);

        m_updateToastProgress = new QProgressBar(m_updateToast);
        m_updateToastProgress->setObjectName(QStringLiteral("utProgress"));
        m_updateToastProgress->setRange(0, 100);
        m_updateToastProgress->setTextVisible(false);
        m_updateToastProgress->setFixedHeight(6);
        m_updateToastProgress->hide();
        root->addWidget(m_updateToastProgress);

        auto* actionRow = new QHBoxLayout();
        actionRow->setSpacing(6);

        m_updateToastBtn = new QToolButton(m_updateToast);
        m_updateToastBtn->setObjectName(QStringLiteral("utAction"));
        m_updateToastBtn->setCursor(Qt::PointingHandCursor);
        connect(m_updateToastBtn, &QToolButton::clicked, this, &MainWindow::startUpdateDownload);
        actionRow->addWidget(m_updateToastBtn, 1);

        m_updateToastCancelBtn = new QToolButton(m_updateToast);
        m_updateToastCancelBtn->setObjectName(QStringLiteral("utCancel"));
        m_updateToastCancelBtn->setCursor(Qt::PointingHandCursor);
        m_updateToastCancelBtn->setText(tr("Cancelar"));
        m_updateToastCancelBtn->hide();
        connect(m_updateToastCancelBtn, &QToolButton::clicked, this, &MainWindow::cancelUpdateDownload);
        actionRow->addWidget(m_updateToastCancelBtn);

        root->addLayout(actionRow);

        m_updateToast->hide();
    }

    m_updateToast->setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#updateToast {"
        "  background: %1; border: 1px solid %2; border-radius: @radius-panel;"
        "}"
        "QLabel#utTitle { color: %3; font-size: 13px; font-weight: 600; }"
        "QScrollArea#utNotesScroll { background: transparent; border: none; }"
        "QLabel#utNotes { color: %4; font-size: 11px; background: transparent; }"
        "QLabel#utError { color: %8; font-size: 11px; font-weight: 600; }"
        "QToolButton#utClose {"
        "  background: transparent; border: none;"
        "  color: %4; font-size: 16px; font-weight: 300;"
        "}"
        "QToolButton#utClose:hover { color: %3; }"
        "QToolButton#utAction {"
        "  background: %5; color: %6; border: none; border-radius: @radius-control;"
        "  padding: 6px 10px; font-size: 12px; font-weight: 600;"
        "}"
        "QToolButton#utAction:hover { background: %7; }"
        "QToolButton#utCancel {"
        "  background: transparent; color: %4; border: 1px solid %2;"
        "  border-radius: @radius-control; padding: 6px 10px; font-size: 12px;"
        "}"
        "QToolButton#utCancel:hover { color: %3; border-color: %3; }"
        "QProgressBar#utProgress {"
        "  background: %2; border: none; border-radius: @radius-item;"
        "}"
        "QProgressBar#utProgress::chunk { background: %5; border-radius: 3px; }"
    ).arg(Theme::panelBackground(),
         Theme::panelBorder(),
         Theme::textPrimary(),
         Theme::textMuted(),
         Theme::accentInfo(),
         Theme::panelBackground(),
         Theme::accentInfo(),
         Theme::accentDanger())));

    m_updateToastLabel->setText(m_appUpdateIncomplete
        ? tr("A atualização pra %1 não terminou").arg(version)
        : tr("Nova versão disponível: %1").arg(version));

    const QString notes = formatUpdateNotes(releaseNotes);
    if (!notes.isEmpty()) {
        m_updateToastNotes->setText(notes);
        m_updateToastNotesScroll->show();
    } else {
        m_updateToastNotesScroll->hide();
    }

    m_updateToastError->hide();
    m_updateToastBtn->setText(updateActionText());
    m_updateToastBtn->setEnabled(true);
    if (m_updateToastCancelBtn) m_updateToastCancelBtn->hide();
    m_updateToastProgress->setValue(0);
    m_updateToastProgress->hide();

    m_updateToast->adjustSize();
    positionUpdateToast();
    m_updateToast->show();
    m_updateToast->raise();
}

void MainWindow::positionUpdateToast()
{
    if (!m_updateToast) return;
    // No centro de baixo (15/11/2026, pedido do Pe): o canto de baixo à direita é das abas dos documentos.
    const int margin = 16;
    const QRect r = rect();
    m_updateToast->move(
        r.center().x() - m_updateToast->width() / 2,
        r.bottom() - margin - m_updateToast->height());
}

QString MainWindow::updateActionText() const
{
    if (m_appUpdateIncomplete) return m_appUpdateReady ? tr("Concluir instalação") : tr("Baixar e concluir");
    return m_appUpdateReady ? tr("Instalar") : tr("Baixar e instalar");
}

UpdateBanner* MainWindow::menuUpdateBanner() const
{
    return mainMenuDialog ? mainMenuDialog->updateBanner() : nullptr;
}

void MainWindow::syncMenuUpdateBanner()
{
    UpdateBanner* b = menuUpdateBanner();
    if (!b || m_appUpdateVersion.isEmpty() || m_appUpdateDismissed) return;
    b->showAvailable(m_appUpdateVersion, m_appUpdateNotes, m_appUpdateIncomplete, m_appUpdateReady);
    if (m_updateReply) b->setDownloading(m_updateToastProgress ? m_updateToastProgress->value() : 0);
}

void MainWindow::resetUpdateToastIdle()
{
    if (m_updateToastBtn) {
        m_updateToastBtn->setEnabled(true);
        m_updateToastBtn->setText(updateActionText());
    }
    if (m_updateToastCancelBtn) m_updateToastCancelBtn->hide();
    if (m_updateToastProgress) {
        m_updateToastProgress->setValue(0);
        m_updateToastProgress->hide();
    }
    if (m_updateToastError) m_updateToastError->hide();
    if (m_updateToast) {
        m_updateToast->adjustSize();
        positionUpdateToast();
    }
    if (UpdateBanner* b = menuUpdateBanner()) b->resetIdle();
}

void MainWindow::showUpdateDownloadError(const QString& message)
{
    if (m_updateToastBtn) {
        m_updateToastBtn->setEnabled(true);
        m_updateToastBtn->setText(tr("Tentar novamente"));
    }
    if (m_updateToastCancelBtn) m_updateToastCancelBtn->hide();
    if (m_updateToastProgress) m_updateToastProgress->hide();
    if (m_updateToastError) {
        m_updateToastError->setText(message);
        m_updateToastError->show();
    }
    if (UpdateBanner* b = menuUpdateBanner()) b->showError(message);
    if (m_updateToast) {
        m_updateToast->adjustSize();
        positionUpdateToast();
    }
}

void MainWindow::cancelUpdateDownload()
{
    if (!m_updateReply) return;
    m_updateCancelledByUser = true;
    m_updateReply->abort();
}

void MainWindow::startUpdateDownload()
{
#ifdef Q_OS_MACOS
    // No Mac não tem instalador pra rodar: o navegador baixa o .dmg e a pessoa
    // arrasta o app pra Aplicativos, como em qualquer app de Mac.
    if (!m_updateDownloadUrl.isEmpty()) QDesktopServices::openUrl(QUrl(m_updateDownloadUrl));
    if (m_updateToast) m_updateToast->hide();
    return;
#endif
#ifdef Q_OS_LINUX
    // No Linux o app é um AppImage (um arquivo só, que se troca pelo novo) ou
    // o nosso .deb (baixa o novo e o sistema instala, pedindo a senha). Fora
    // disso (compilado na mão, pacote de outra pessoa) ou numa pasta sem
    // permissão de escrita, não tem o que trocar: abre a página.
    if (!linuxSelfUpdatePossible() && !linuxDebUpdatePossible()) {
        if (!m_updateDownloadUrl.isEmpty()) QDesktopServices::openUrl(QUrl(m_updateDownloadUrl));
        if (m_updateToast) m_updateToast->hide();
        return;
    }
#endif
    {
        const QString cached = cachedUpdateSetup(m_updateVersion);
        if (!cached.isEmpty()) { launchDownloadedInstaller(cached); return; }
    }
    if (m_updateDownloadUrl.isEmpty() || !m_updateToastBtn || !m_updateToastProgress) return;

    if (m_updateToastError) m_updateToastError->hide();
    m_updateToastBtn->setEnabled(false);
    m_updateToastBtn->setText(tr("Baixando…"));
    if (m_updateToastCancelBtn) m_updateToastCancelBtn->show();
    m_updateToastProgress->setValue(0);
    m_updateToastProgress->show();
    m_updateToast->adjustSize();
    positionUpdateToast();
    if (UpdateBanner* b = menuUpdateBanner()) b->setDownloading(0);

    if (!m_updateNam) m_updateNam = new QNetworkAccessManager(this);

    const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
#ifdef Q_OS_LINUX
    const QString fileName = linuxDebUpdatePossible()
        ? QStringLiteral("qenna-writer-%1.deb").arg(m_updateVersion)
        : QStringLiteral("qenna-writer-%1.AppImage").arg(m_updateVersion);
#else
    const QString fileName = QStringLiteral("qenna-writer-setup-%1.exe").arg(m_updateVersion);
#endif
    const QString destPath = QDir(tempDir).filePath(fileName);

    auto* file = new QFile(destPath, this);
    if (!file->open(QIODevice::WriteOnly)) {
        delete file;
        showUpdateDownloadError(tr("Não foi possível salvar o instalador no disco."));
        return;
    }

    QNetworkRequest req{QUrl(m_updateDownloadUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QByteArray("mira-writing-update-checker"));
    // Aborta a conexão se ficar 30s sem receber nenhum byte — sem isso, uma
    // rede instável deixa o QNetworkReply pendurado pra sempre (nunca emite
    // finished nem erro) e o download "morre na metade" sem feedback.
    req.setTransferTimeout(30000);
    QNetworkReply* reply = m_updateNam->get(req);
    m_updateReply = reply;
    m_updateCancelledByUser = false;

    connect(reply, &QNetworkReply::readyRead, this, [reply, file]() {
        file->write(reply->readAll());
    });
    connect(reply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
                if (total <= 0 || !m_updateToastProgress) return;
                const int pct = static_cast<int>(received * 100 / total);
                m_updateToastProgress->setValue(pct);
                if (UpdateBanner* b = menuUpdateBanner()) b->setDownloading(pct);
            });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, destPath]() {
        file->write(reply->readAll());
        const qint64 expected = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        const qint64 actual = file->size();
        file->close();
        const bool networkOk = reply->error() == QNetworkReply::NoError;
        const bool sizeOk = expected <= 0 || actual == expected;
        const QString errorString = reply->errorString();
        const bool wasCancelled = m_updateCancelledByUser;
        m_updateCancelledByUser = false;
        m_updateReply = nullptr;
        reply->deleteLater();
        file->deleteLater();

        if (!networkOk || !sizeOk) {
            QFile::remove(destPath);
            if (wasCancelled) {
                resetUpdateToastIdle();
                return;
            }
            const QString reason = !networkOk
                ? errorString
                : tr("arquivo incompleto (conexão interrompida).");
            showUpdateDownloadError(tr("Falha ao baixar atualização: %1").arg(reason));
            return;
        }

        // Guarda o instalador baixado: se a instalação falhar, o próximo
        // "Instalar" não baixa 250 MB de novo.
        {
            QSettings qs;
            qs.setValue(QStringLiteral("update/setupVersion"), m_updateVersion);
            qs.setValue(QStringLiteral("update/setupPath"), destPath);
            qs.setValue(QStringLiteral("update/setupSize"), actual);
        }
        launchDownloadedInstaller(destPath);
    });
}

// Fecha o Qenna e solta o instalador já baixado (download novo ou guardado).
void MainWindow::launchDownloadedInstaller(const QString& destPath)
{
    // O quit() lá embaixo NÃO passa pelo closeEvent — sem isto, o que o
    // autosave ainda não tinha gravado se perdia no update. Mesmo salvamento
    // do fechamento normal; se falhar, não fecha o app.
    if (characterSheetPanel) characterSheetPanel->flushArticles();
    if (worldStore) worldStore->flush();
    flushMesa();
    if (projectSaver) {
        if (editorHost) editorHost->syncEditorToCache();
        if ((projectSaver->hasDirtyContent() || projectSaver->isSaving())
            && !projectSaver->saveProject()) {
            showUpdateDownloadError(tr("Não consegui salvar o projeto antes de atualizar: %1")
                                        .arg(projectSaver->lastError()));
            return;
        }
    }

    // Lançar o instalador direto daqui não funciona: ele começa a extrair
    // com este app ainda vivo, segurando o exe, as DLLs do Qt e as fontes
    // carregadas por addApplicationFont. O Inno então ou falha em
    // substituir o arquivo ou, com CloseApplications ligado, tenta fechar
    // o app e não consegue a tempo — porque somos justamente quem o
    // chamou, ainda no meio do próprio encerramento. Nos dois casos o
    // usuário recebe um diálogo com "Ignorar", e arquivo ignorado nunca é
    // escrito: foi assim que atualizações saíram sem as imagens dos temas.
    //
    // Adiar com QTimer também não serve — o event loop morre no quit() e
    // o timer nunca dispara. Então quem espera é um processo de fora:
    // um cmd que dorme alguns segundos e só depois solta o instalador,
    // quando este processo já morreu e soltou todos os arquivos.
#ifdef Q_OS_WIN
    // setNativeArguments, não setArguments: o Qt escapa aspas internas
    // como \" (convenção do C runtime), que o cmd.exe não entende — o
    // start recebia "\\" como programa e o Windows dizia "O caminho da
    // rede não foi encontrado" (v0.18.0). /s /c "..." faz o cmd tirar só
    // as aspas de fora e rodar o resto como está. ping em vez de timeout
    // porque o timeout aborta na hora quando não tem console de entrada.
    QProcess launcher;
    launcher.setProgram(QStringLiteral("cmd.exe"));
    launcher.setNativeArguments(
        QStringLiteral("/d /s /c \"ping -n 5 127.0.0.1 >nul & start \"\" \"%1\"\"")
            .arg(QDir::toNativeSeparators(destPath)));
    // Sem isso, uma janela preta de console pisca na cara do usuário.
    launcher.setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) {
            args->flags |= CREATE_NO_WINDOW;
        });
    launcher.startDetached();
    // Cão de guarda (1.4.3): num note lento o Qenna às vezes não terminava
    // de sair depois do quit() — a janela sumia e o processo ficava, sem
    // janela, segurando exe, DLLs e fontes, e o instalador batia em "arquivo
    // em uso". O projeto já foi salvo acima; se em 5 s ainda estivermos
    // vivos, o processo se encerra. Saindo normal antes disso, a thread
    // morre junto.
    std::thread([]() {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        ::TerminateProcess(::GetCurrentProcess(), 0);
    }).detach();
#elif defined(Q_OS_LINUX)
    if (linuxDebUpdatePossible()) { installDebUpdate(destPath); return; }
    // O AppImage novo entra no lugar do que está rodando. No Linux dá pra
    // trocar um arquivo em uso: o processo atual segue com o antigo (que só
    // some do disco quando ele fecha) e quem abrir o caminho já pega o novo.
    // Copia primeiro pra uma vizinha na mesma pasta e só então renomeia por
    // cima, porque o rename na mesma pasta é tudo ou nada: se faltar disco
    // no meio da cópia, o app que a pessoa tem continua inteiro.
    {
        const QString target = qEnvironmentVariable("APPIMAGE");
        const QString staged = target + QStringLiteral(".novo");
        const QFileDevice::Permissions exe = QFileDevice::ReadOwner | QFileDevice::WriteOwner
            | QFileDevice::ExeOwner | QFileDevice::ReadGroup | QFileDevice::ExeGroup
            | QFileDevice::ReadOther | QFileDevice::ExeOther;
        QFile::remove(staged);
        if (!QFile::copy(destPath, staged) || !QFile::setPermissions(staged, exe)
            || ::rename(QFile::encodeName(staged).constData(), QFile::encodeName(target).constData()) != 0) {
            QFile::remove(staged);
            showUpdateDownloadError(tr("Não consegui substituir o aplicativo pela versão nova."));
            return;
        }
        QFile::remove(destPath);
        QSettings().remove(QStringLiteral("update/setupVersion"));
        QProcess::startDetached(target, {});
    }
#else
    QProcess::startDetached(destPath, {});
#endif
    qApp->quit();
}

#ifdef Q_OS_LINUX
// Rodando de dentro de um AppImage que a pessoa pode sobrescrever?
bool MainWindow::linuxSelfUpdatePossible() const
{
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    if (appImage.isEmpty()) return false;
    const QFileInfo fi(appImage);
    return fi.isFile() && QFileInfo(fi.absolutePath()).isWritable();
}

bool MainWindow::linuxDebUpdatePossible() const
{
    if (!qEnvironmentVariableIsEmpty("APPIMAGE")) return false;
    if (!QCoreApplication::applicationDirPath().startsWith(QLatin1String("/opt/qenna-writer"))) return false;
    return !QStandardPaths::findExecutable(QStringLiteral("pkexec")).isEmpty()
        && !QStandardPaths::findExecutable(QStringLiteral("apt-get")).isEmpty();
}

// O .deb novo, instalado pelo apt com a senha de administrador (a janela de
// senha é a do próprio sistema, via pkexec). O app segue aberto enquanto
// isso: o Linux deixa trocar os arquivos de um programa em uso, e o que está
// rodando continua com os antigos até fechar. Deu certo, reabre na versão
// nova. Senha cancelada: volta pro aviso, sem erro.
void MainWindow::installDebUpdate(const QString& debPath)
{
    if (m_updateToastBtn) {
        m_updateToastBtn->setEnabled(false);
        m_updateToastBtn->setText(tr("Instalando…"));
    }
    if (m_updateToastCancelBtn) m_updateToastCancelBtn->hide();
    if (m_updateToastProgress) m_updateToastProgress->hide();
    if (m_updateToast) { m_updateToast->adjustSize(); positionUpdateToast(); }

    auto* proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    connect(proc, &QProcess::finished, this, [this, proc, debPath](int code, QProcess::ExitStatus st) {
        const QString out = QString::fromLocal8Bit(proc->readAll()).trimmed();
        proc->deleteLater();
        // 126: a pessoa fechou a janela de senha; 127: senha não autorizada
        if (st == QProcess::NormalExit && (code == 126 || code == 127)) {
            resetUpdateToastIdle();
            return;
        }
        if (st != QProcess::NormalExit || code != 0) {
            // as duas últimas linhas do apt costumam dizer o porquê
            const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            QString why = lines.mid(qMax(0, int(lines.size()) - 2)).join(QLatin1Char(' '));
            if (why.isEmpty()) why = tr("erro %1").arg(code);
            if (why.contains(QLatin1String("lock"), Qt::CaseInsensitive))
                why = tr("o sistema está instalando outra coisa agora. Tente de novo em alguns minutos.");
            showUpdateDownloadError(tr("Não consegui instalar a versão nova: %1").arg(why));
            return;
        }
        QFile::remove(debPath);
        QSettings().remove(QStringLiteral("update/setupVersion"));
        QProcess::startDetached(QStringLiteral("/opt/qenna-writer/bin/qenna-writer"), {});
        qApp->quit();
    });
    proc->start(QStringLiteral("pkexec"),
                { QStringLiteral("apt-get"), QStringLiteral("install"), QStringLiteral("-y"),
                  QStringLiteral("--allow-downgrades"), QFileInfo(debPath).absoluteFilePath() });
}
#endif

// O instalador dessa versão já foi baixado inteiro numa tentativa anterior?
QString MainWindow::cachedUpdateSetup(const QString& version) const
{
    QSettings qs;
    if (qs.value(QStringLiteral("update/setupVersion")).toString() != version) return QString();
    const QString path = qs.value(QStringLiteral("update/setupPath")).toString();
    const qint64 size = qs.value(QStringLiteral("update/setupSize")).toLongLong();
    const QFileInfo fi(path);
    return (fi.exists() && size > 0 && fi.size() == size) ? path : QString();
}

void MainWindow::openMainMenu()
{
    // Salvar ou descartar ANTES de sair do editor (cancelar = fica nele)
    if (hasProjectLoaded() && isVisible()) {
        bool discarded = false;
        if (!confirmDiscardOrSave(&discarded)) return;
        m_discardedForMenu = discarded;
    }
    if (!mainMenuDialog) {
        // Sem parent: garante que vire uma janela top-level real do Windows
        // (item de taskbar próprio, minimizar/restaurar nativos). Quando o
        // dialog tem parent, o Windows o trata como "owned window" e ele só
        // aparece na taskbar do dono — o que falha se o MainWindow estiver
        // hidden, deixando o menu impossível de recuperar após minimizar.
        mainMenuDialog = new MainMenuDialog(nullptr); LampChrome::watchFullPanel(mainMenuDialog);
        LampChrome::keepInkFor(mainMenuDialog);   // na Luz de cabeceira o menu tem a lâmpada dele (LampMenu)

        connect(mainMenuDialog, &QDialog::finished, this, [this]() { restoreEditorAfterMenu(); });

        // Faixa de versão nova: baixa a versão do APP.
        UpdateBanner* banner = mainMenuDialog->updateBanner();
        connect(banner, &UpdateBanner::downloadRequested, this, [this]() {
            if (m_updateReply || m_appUpdateUrl.isEmpty()) return;
            if (m_updateVersion != m_appUpdateVersion)
                showUpdateToast(m_appUpdateVersion, m_appUpdateUrl, QString());
            startUpdateDownload();
        });
        connect(banner, &UpdateBanner::cancelRequested, this, &MainWindow::cancelUpdateDownload);
        connect(banner, &UpdateBanner::dismissed, this, [this]() {
            // "Depois" vale pro editor também: o toast não reaparece lá.
            if (!m_appUpdateVersion.isEmpty()) m_appUpdateDismissed = true;
            if (m_updateToast && !m_updateReply) m_updateToast->hide();
        });

        connect(mainMenuDialog, &MainMenuDialog::autoOpenChanged,
                this, [this](const QString& path, bool enabled) {
                    QSettings s;
                    if (enabled) {
                        s.setValue(QStringLiteral("autoOpenProject"),
                                   QDir::cleanPath(path));
                        QMessageBox::information(mainMenuDialog,
                            tr("Abertura automática ativada"),
                            tr("O app agora sempre abrirá esse projeto de forma "
                               "automática. Caso queira desabilitar isso depois, "
                               "basta desmarcar essa opção."));
                    } else {
                        s.remove(QStringLiteral("autoOpenProject"));
                    }
                });

        connect(mainMenuDialog, &MainMenuDialog::newProjectRequested,
                this, [this]() {
                    onNewProjectRequested();
                    if (mainMenuDialog && !projectRoot.isEmpty()) {
                        mainMenuDialog->accept();
                    }
                });
        connect(mainMenuDialog, &MainMenuDialog::newIdeaRequested,
                this, [this]() { onNewIdeaRequested(); });
        connect(mainMenuDialog, &MainMenuDialog::loadProjectRequested,
                this, [this]() {
                    if (!confirmDiscardOrSave()) return;
                    const QString startDir = QStandardPaths::writableLocation(
                        QStandardPaths::DocumentsLocation);
                    const QString chosen = QFileDialog::getExistingDirectory(
                        mainMenuDialog,
                        tr("Abrir projeto"),
                        startDir,
                        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
                    if (chosen.isEmpty()) return;
                    QString err;
                    if (!loadProjectFrom(chosen, &err)) {
                        QMessageBox::warning(mainMenuDialog, tr("Erro ao abrir"),
                            tr("Não foi possível abrir o projeto:\n%1").arg(err));
                        return;
                    }
                    if (mainMenuDialog) mainMenuDialog->accept();
                });
        // Abrir um recente; com resume, volta pro último ponto do "Onde parei"
        // (botão Continuar do menu) depois que o projeto carregou.
        auto openRecent = [this](const QString& path, bool resume) {
            if (!m_discardedForMenu && !projectRoot.isEmpty()
                && QDir::cleanPath(path) == QDir::cleanPath(projectRoot)) {
                // é o projeto que já está aberto (escondido atrás do menu): só volta
                if (mainMenuDialog) mainMenuDialog->accept();
                restoreEditorAfterMenu();
                if (!resume) return;
                QTimer::singleShot(0, this, [this]() {
                    const QList<ManuscriptPanel::ResumeEntry> trail = readResumeTrail(projectRoot);
                    if (trail.isEmpty()) return;
                    const auto& e = trail.first();
                    resumeAt(e.manuscriptId, e.chapterId, e.sceneIndex, e.sentence, e.position);
                });
                return;
            }
            if (!confirmDiscardOrSave()) return;
            QString err;
            if (!loadProjectFrom(path, &err)) {
                // Path caiu — remove dos recentes e atualiza a lista.
                QStringList list = loadRecentProjects();
                list.removeAll(path);
                list.removeAll(QDir::cleanPath(path));
                saveRecentProjects(list);
                if (mainMenuDialog) mainMenuDialog->setRecentProjects(list);
                QMessageBox::warning(mainMenuDialog, tr("Erro ao abrir"),
                    tr("Não foi possível abrir o projeto:\n%1").arg(err));
                return;
            }
            if (mainMenuDialog) mainMenuDialog->accept();
            if (!resume) return;
            QTimer::singleShot(0, this, [this]() {
                const QList<ManuscriptPanel::ResumeEntry> trail = readResumeTrail(projectRoot);
                if (trail.isEmpty()) return;
                const auto& e = trail.first();
                resumeAt(e.manuscriptId, e.chapterId, e.sceneIndex, e.sentence, e.position);
            });
        };
        connect(mainMenuDialog, &MainMenuDialog::openRecentRequested,
                this, [openRecent](const QString& path) { openRecent(path, false); });
        connect(mainMenuDialog, &MainMenuDialog::resumeRequested,
                this, [openRecent](const QString& path) { openRecent(path, true); });

        // Remover dos recentes — só tira da lista, não toca no disco.
        connect(mainMenuDialog, &MainMenuDialog::removeRecentRequested,
                this, [this](const QString& path) {
                    QStringList list = loadRecentProjects();
                    list.removeAll(path);
                    list.removeAll(QDir::cleanPath(path));
                    saveRecentProjects(list);
                    if (mainMenuDialog) mainMenuDialog->setRecentProjects(list);
                });

        // Excluir projeto — move a pasta pra Lixeira (ver TrashService) em vez
        // de apagar de vez, e atualiza recentes + autoOpen. A confirmação com
        // countdown já passou no MainMenuDialog.
        connect(mainMenuDialog, &MainMenuDialog::deleteProjectRequested,
                this, [this](const QString& path) {
                    const QString clean = QDir::cleanPath(path);
                    // Bloqueia excluir o projeto que está aberto agora.
                    if (!projectRoot.isEmpty()
                        && QDir::cleanPath(projectRoot) == clean) {
                        QMessageBox::warning(mainMenuDialog, tr("Não é possível excluir"),
                            tr("Este é o projeto aberto no momento. Feche-o antes de excluí-lo."));
                        return;
                    }
                    QString trashErr;
                    if (QDir(path).exists() && !TrashService::trashProject(path, &trashErr)) {
                        QMessageBox::warning(mainMenuDialog, tr("Erro ao excluir"),
                            tr("Não foi possível mover o projeto para a lixeira.\n%1").arg(trashErr));
                        return;
                    }
                    QStringList list = loadRecentProjects();
                    list.removeAll(path);
                    list.removeAll(clean);
                    saveRecentProjects(list);
                    QSettings s;
                    if (QDir::cleanPath(s.value(QStringLiteral("autoOpenProject")).toString()) == clean) {
                        s.remove(QStringLiteral("autoOpenProject"));
                    }
                    if (mainMenuDialog) mainMenuDialog->setRecentProjects(list);
                });
            connect(mainMenuDialog, &MainMenuDialog::checkUpdatesRequested,
                this, [this]() {
                    if (!m_updateChecker) return;

                    auto* hadUpdate = new bool(false);

                    auto onDone = [this, hadUpdate]() {
                        if (!*hadUpdate) {
                            // Quem pede é o menu: a resposta aparece nele (o
                            // toast mora no editor, escondido atrás do menu).
                            const QString title = tr("Tudo atualizado");
                            const QString body = tr("O Qenna Writer está na versão mais recente.");
                            UpdateBanner* b = menuUpdateBanner();
                            if (b && mainMenuDialog->isVisible()) b->showInfo(title, body);
                            else showReminderToast(title, body);
                        }
                        delete hadUpdate;
                    };

                    connect(m_updateChecker, &UpdateChecker::updateAvailable,
                            this, [this, hadUpdate](const QString&,const QString&,const QString&,const QString&) {
                                *hadUpdate = true;
                                // Pediu pra verificar: mostra de novo mesmo
                                // se antes tinha clicado em "Depois".
                                m_appUpdateDismissed = false;
                                syncMenuUpdateBanner();
                            }, Qt::SingleShotConnection);
                    connect(m_updateChecker, &UpdateChecker::checkFinished,
                            this, onDone, Qt::SingleShotConnection);

                    m_updateChecker->check();
                });
    }
    mainMenuDialog->setRecentProjects(loadRecentProjects());
    mainMenuDialog->setAutoOpenPath(
        QSettings().value(QStringLiteral("autoOpenProject")).toString());
    // Uma janela de cada vez: o editor sai de cena enquanto o menu está aberto
    // (o projeto continua carregado). O finished do menu traz ele de volta.
    if (isVisible()) {
        m_editorWasMaximized = isMaximized();
        m_editorHiddenForMenu = true;
        hide();
    }
    syncMenuUpdateBanner();
    mainMenuDialog->showMaximized();
    mainMenuDialog->raise();
    mainMenuDialog->activateWindow();
}

void MainWindow::restoreEditorAfterMenu()
{
    // sem projeto não há editor pra mostrar (fechar o menu fecha o app)
    if (!hasProjectLoaded() || isVisible()) { m_editorHiddenForMenu = false; return; }
    if (m_discardedForMenu) {
        // as alterações foram descartadas: o projeto volta como está no disco
        QString err;
        if (!loadProjectFrom(projectRoot, &err))
            qWarning("Falha ao reler o projeto: %s", qUtf8Printable(err));
    }
    if (m_editorHiddenForMenu && !m_editorWasMaximized) show();
    else showMaximized();
    m_editorHiddenForMenu = false;
    raise();
    activateWindow();
}

static QString lastDocGroupFor(const QString& root)
{
    const QByteArray hash = QCryptographicHash::hash(
        QDir::cleanPath(root).toUtf8(), QCryptographicHash::Md5).toHex();
    return QStringLiteral("lastDoc/") + QString::fromLatin1(hash);
}

void MainWindow::rememberLastDocFor(const QString& root)
{
    if (!editorHost || root.isEmpty()) return;
    const EditorHost::ViewMode vm = editorHost->viewMode();
    QSettings s;
    s.beginGroup(lastDocGroupFor(root));
    s.setValue(QStringLiteral("type"), int(vm.type));
    s.setValue(QStringLiteral("manuscriptId"), vm.manuscriptId);
    s.setValue(QStringLiteral("chapterId"), vm.chapterId);
    s.setValue(QStringLiteral("sceneIndex"), vm.sceneIndex);
    s.setValue(QStringLiteral("itemId"), vm.itemId);
    s.endGroup();
}

// ---- "Onde parei" (gaveta de Manuscritos) --------------------------------

static QString resumeGroupFor(const QString& root)
{
    const QByteArray hash = QCryptographicHash::hash(
        QDir::cleanPath(root).toUtf8(), QCryptographicHash::Md5).toHex();
    return QStringLiteral("resume/") + QString::fromLatin1(hash);
}

static QList<ManuscriptPanel::ResumeEntry> readResumeTrail(const QString& root)
{
    QList<ManuscriptPanel::ResumeEntry> out;
    if (root.isEmpty()) return out;
    const QVariantList list = QSettings().value(resumeGroupFor(root) + QStringLiteral("/trail")).toList();
    for (const QVariant& v : list) {
        const QVariantMap m = v.toMap();
        ManuscriptPanel::ResumeEntry e;
        e.manuscriptId = m.value(QStringLiteral("ms")).toString();
        e.chapterId = m.value(QStringLiteral("ch")).toString();
        e.sceneIndex = m.value(QStringLiteral("scene"), -1).toInt();
        e.sentence = m.value(QStringLiteral("sentence")).toString();
        e.position = m.value(QStringLiteral("pos"), -1).toInt();
        e.when = m.value(QStringLiteral("when")).toDateTime();
        if (!e.chapterId.isEmpty()) out.append(e);
    }
    return out;
}

static QHash<QString, double> readVisited(const QString& root)
{
    QHash<QString, double> out;
    if (root.isEmpty()) return out;
    const QVariantMap map = QSettings().value(resumeGroupFor(root) + QStringLiteral("/visited")).toMap();
    for (auto it = map.cbegin(); it != map.cend(); ++it) out.insert(it.key(), it.value().toDouble());
    return out;
}

void MainWindow::loadResumeTrail()
{
    if (!manuscriptPanel) return;
    manuscriptPanel->setVisitedProgress(readVisited(projectRoot));
    manuscriptPanel->setResumeTrail(readResumeTrail(projectRoot));
}

void MainWindow::recordResumePoint()
{
    if (!editorHost || !manuscriptPanel || !projectModel || projectRoot.isEmpty()) return;
    // livro inteiro: o lugar é o capítulo do cursor, com posição contada dentro dele
    const bool book = editorHost->isBook();
    const EditorHost::ViewMode vm = editorHost->scopeViewMode();
    if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc) return;
    QTextEdit* ed = editorHost->editor();
    if (!ed) return;
    const QTextCursor cur = ed->textCursor();
    const int base = book ? editorHost->scopeStart() : 0;
    const int span = book ? editorHost->scopeEnd() - base : ed->document()->characterCount() - 1;
    int scene = (vm.type == EditorHost::SceneDoc) ? vm.sceneIndex : -1;
    if (vm.type == EditorHost::ChapterDoc) {
        const Chapter* c = projectModel->findChapter(vm.chapterId);
        if (c && c->scenes.size() > 1) {
            if (book) {
                scene = 0;
                for (QTextBlock b = ed->document()->findBlock(base); b.isValid() && b.blockNumber() < cur.blockNumber(); b = b.next())
                    if (b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) ++scene;
            } else {
                scene = SceneUtils::sceneIndexForBlock(ed->document(), cur.blockNumber());
            }
        }
    }
    // A última frase antes do cursor (ou do último parágrafo com texto).
    QString txt = cur.block().text().left(cur.positionInBlock());
    if (txt.trimmed().isEmpty()) {
        for (QTextBlock b = cur.block().previous(); b.isValid(); b = b.previous())
            if (!b.text().trimmed().isEmpty()) { txt = b.text(); break; }
    }
    txt = txt.trimmed();
    static const QRegularExpression reEnd(QStringLiteral("[.!?\u2026][\"\u201d\u00bb')]*\\s+"));
    int start = 0;
    for (auto it = reEnd.globalMatch(txt); it.hasNext();) {
        const auto m = it.next();
        if (m.capturedEnd() < txt.size()) start = m.capturedEnd();
    }
    QString sentence = txt.mid(start).trimmed();
    if (sentence.size() > 200) sentence = sentence.right(200);

    // Leitor: até onde o cursor já chegou no capítulo (0…1). Numa cena solta,
    // conta as cenas de antes pelo tamanho delas.
    {
        const int chars = std::max(1, span);
        const double inDoc = std::clamp((cur.position() - base) / double(chars), 0.0, 1.0);
        double frac = inDoc;
        if (vm.type == EditorHost::SceneDoc && wordCounter) {
            const int total = wordCounter->countChapter(vm.chapterId);
            int before = 0;
            for (int k = 0; k < vm.sceneIndex; ++k) before += wordCounter->countScene(vm.chapterId, k);
            const int sw = wordCounter->countScene(vm.chapterId, vm.sceneIndex);
            if (total > 0) frac = std::clamp((before + inDoc * sw) / double(total), 0.0, 1.0);
        }
        const QString key = resumeGroupFor(projectRoot) + QStringLiteral("/visited");
        QVariantMap map = QSettings().value(key).toMap();
        if (frac > map.value(vm.chapterId, 0.0).toDouble() + 0.005) {
            map.insert(vm.chapterId, frac);
            QSettings().setValue(key, map);
            QHash<QString, double> h;
            for (auto it = map.cbegin(); it != map.cend(); ++it) h.insert(it.key(), it.value().toDouble());
            manuscriptPanel->setVisitedProgress(h);
        }
    }

    QList<ManuscriptPanel::ResumeEntry> trail = readResumeTrail(projectRoot);
    trail.erase(std::remove_if(trail.begin(), trail.end(), [&](const ManuscriptPanel::ResumeEntry& e) {
        return e.chapterId == vm.chapterId && e.sceneIndex == scene;
    }), trail.end());
    ManuscriptPanel::ResumeEntry e;
    e.manuscriptId = vm.manuscriptId;
    e.chapterId = vm.chapterId;
    e.sceneIndex = scene;
    e.sentence = sentence;
    e.position = cur.position() - base;
    e.when = QDateTime::currentDateTime();
    trail.prepend(e);
    while (trail.size() > 3) trail.removeLast();
    QVariantList list;
    for (const auto& t : trail) {
        QVariantMap m;
        m.insert(QStringLiteral("ms"), t.manuscriptId);
        m.insert(QStringLiteral("ch"), t.chapterId);
        m.insert(QStringLiteral("scene"), t.sceneIndex);
        m.insert(QStringLiteral("sentence"), t.sentence);
        m.insert(QStringLiteral("pos"), t.position);
        m.insert(QStringLiteral("when"), t.when);
        list.append(m);
    }
    QSettings().setValue(resumeGroupFor(projectRoot) + QStringLiteral("/trail"), list);
    manuscriptPanel->setResumeTrail(trail);
}

// A folha de Editar capítulo (clique direito na gaveta ou duplo clique no título
// do DocHeader): título, tipo, tempo, resumo e quem narra.
void MainWindow::editChapterDetails(const QString& chapterId)
{
    const Chapter* c = projectModel->findChapter(chapterId);
    if (!c) return;
    QString newTitle = c->title;
    QString newMarker = c->timeMarker;
    QString newSummary = c->summary;
    QString newType = c->type;
    QString newTypeLabel = c->typeLabel;
    bool newPovOther = c->povOther;
    QString newPov = c->pov;
    PageBackground newBackground = c->background;
    const bool showPov = elementsStore && elementsStore->hasNarrator();
    if (!promptChapterDialog(this, true, projectModel, c->manuscriptId, chapterId,
                             &newTitle, &newMarker, &newSummary, &newType, &newTypeLabel,
                             showPov ? &newPovOther : nullptr, nullptr,
                             &newPov, povOptionsFor(c->manuscriptId, chapterId), narratorElementId(),
                             &newBackground)) return;
    projectModel->updateChapterBackground(chapterId, newBackground);
    projectModel->updateChapterTitle(chapterId, newTitle);
    projectModel->updateChapterTimeMarker(chapterId, newMarker);
    projectModel->updateChapterSummary(chapterId, newSummary);
    projectModel->updateChapterType(chapterId, newType, newTypeLabel);
    if (showPov) projectModel->updateChapterPovOther(chapterId, newPovOther);
    projectModel->updateChapterPov(chapterId, newPov);
}

// O elenco pra "Quem narra" (DocHeader e folha de capítulo), nas regras do menu
// "Narrador" da gaveta: o sugerido no topo, depois os personagens em ordem.
QList<PovPicker::Option> MainWindow::povOptionsFor(const QString& manuscriptId, const QString& chapterId) const
{
    QList<PovPicker::Option> out;
    if (!elementsStore || !manuscriptPanel) return out;
    const QString sug = manuscriptPanel->suggestedPovFor(chapterId);
    auto option = [&](const Element& e) {
        PovPicker::Option o;
        o.id = e.id; o.name = e.name; o.image = e.image;
        o.color = manuscriptPanel->povColorFor(manuscriptId, e.id);
        o.suggested = e.id == sug;
        return o;
    };
    if (const Element* e = sug.isEmpty() ? nullptr : elementsStore->findElement(sug)) out << option(*e);
    QList<Element> chars;
    for (const auto& e : elementsStore->elements())
        if (e.type == QStringLiteral("character") && e.id != sug) chars.append(e);
    std::sort(chars.begin(), chars.end(), [](const Element& a, const Element& b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    for (const auto& e : chars) out << option(e);
    return out;
}

QString MainWindow::narratorElementId() const
{
    if (elementsStore)
        for (const auto& e : elementsStore->elements())
            if (e.narrator && e.type == QStringLiteral("character")) return e.id;
    return QString();
}

void MainWindow::resumeAt(const QString& manuscriptId, const QString& chapterId, int sceneIndex,
                          const QString& sentence, int position)
{
    if (!editorHost || !projectModel) return;
    const Chapter* c = projectModel->findChapter(chapterId);
    if (!c) return;
    // livro inteiro aberto: continua dentro dele, no capítulo certo
    if (editorHost->isBook() && editorHost->showsKey(DocCache::chapterKey(manuscriptId, chapterId))) {
        QTextEdit* ed = editorHost->editor();
        if (!ed) return;
        editorHost->scrollToChapter(chapterId, sceneIndex >= 0 && c->scenes.size() > 1 ? sceneIndex : -1);
        const QTextCursor from = ed->textCursor();
        QTextCursor place = from;
        const QTextCursor found = sentence.trimmed().isEmpty() ? QTextCursor()
            : ed->document()->find(sentence.trimmed(), from);
        if (!found.isNull() && editorHost->chapterAt(found.position()) == chapterId) place.setPosition(found.selectionEnd());
        else if (position >= 0) place.setPosition(qBound(0, from.position() + position, ed->document()->characterCount() - 1));
        ed->setTextCursor(place);
        ed->ensureCursorVisible();
        ed->setFocus();
        return;
    }
    // Como o clique na cena da gaveta (18/12): o CAPÍTULO inteiro, já na
    // cena. Antes o "Continuar" abria a cena sozinha, e ao reabrir o projeto
    // pelo menu a pessoa caía fora do capítulo.
    EditorHost::ViewMode vm;
    vm.manuscriptId = manuscriptId;
    vm.chapterId = chapterId;
    vm.type = EditorHost::ChapterDoc;
    if (projectModel->activeManuscriptId() != manuscriptId) projectModel->setActiveManuscriptId(manuscriptId);
    if (editorHost->viewMode() != vm) editorHost->setViewMode(vm);
    QTextEdit* ed = editorHost->editor();
    if (!ed) return;
    const bool inScene = sceneIndex > 0 && c->scenes.size() > 1 && editorHost->focusScene(sceneIndex);
    // a frase é procurada a partir da cena (a mesma frase pode existir antes)
    const QTextCursor sceneStart = inScene ? ed->textCursor() : QTextCursor(ed->document());
    QTextCursor found;
    if (!sentence.trimmed().isEmpty()) {
        found = ed->document()->find(sentence.trimmed(), sceneStart);
        if (found.isNull()) found = ed->document()->find(sentence.trimmed());
    }
    QTextCursor place(ed->document());
    if (!found.isNull()) place.setPosition(found.selectionEnd());
    // a posição guardada conta do começo do capítulo (recordResumePoint com o capítulo aberto)
    else if (position >= 0 && !inScene) place.setPosition(qBound(0, position, ed->document()->characterCount() - 1));
    else if (inScene) place = sceneStart;
    else place.movePosition(QTextCursor::End);
    ed->setTextCursor(place);
    ed->ensureCursorVisible();
    ed->setFocus();
}

void MainWindow::restoreLastDocFor(const QString& root)
{
    if (!editorHost || root.isEmpty()) return;
    QSettings s;
    s.beginGroup(lastDocGroupFor(root));
    if (!s.contains(QStringLiteral("type"))) {
        s.endGroup();
        return;
    }
    EditorHost::ViewMode vm;
    vm.type = static_cast<EditorHost::ViewModeType>(
        s.value(QStringLiteral("type"), int(EditorHost::Disabled)).toInt());
    vm.manuscriptId = s.value(QStringLiteral("manuscriptId")).toString();
    vm.chapterId    = s.value(QStringLiteral("chapterId")).toString();
    vm.sceneIndex   = s.value(QStringLiteral("sceneIndex"), -1).toInt();
    vm.itemId       = s.value(QStringLiteral("itemId")).toString();
    s.endGroup();
    if (vm.type == EditorHost::Disabled) return;
    // o livro inteiro volta aberto (se o livro ainda existir e tiver capítulos)
    if (vm.type == EditorHost::BookDoc) { editorHost->openBook(vm.manuscriptId); return; }
    // Cena sozinha volta como o clique na gaveta (18/12): o capítulo inteiro,
    // já na cena. Antes o projeto reabria só com a cena (o "Continuar" abria
    // a cena sozinha e ela ficava guardada como o último documento).
    if (vm.type == EditorHost::SceneDoc) {
        const int scene = vm.sceneIndex;
        vm.type = EditorHost::ChapterDoc;
        vm.sceneIndex = -1;
        editorHost->setViewMode(vm);
        if (scene > 0) editorHost->focusScene(scene);
        return;
    }
    // EditorHost valida IDs e cai pra Disabled se não conseguir resolver — ok.
    // Se for uma ficha (DrawerDoc isSheet), o handler de viewModeChanged abre o
    // painel; showCharacterSheet adia sozinho se a janela ainda não está visível.
    editorHost->setViewMode(vm);
}

void MainWindow::onNewProjectRequested()
{
    if (!confirmDiscardOrSave()) return;

    // Uma folha só: capa (e capa rápida), detalhes, template e pasta.
    NewProjectSheet detailsDlg(QuickCover::bundledFamilies(), this);
    if (detailsDlg.exec() != QDialog::Accepted) return;
    const QString templateId = detailsDlg.templateId();
    const QString fullPath = detailsDlg.fullPath();

    if (QDir(fullPath).exists() && !QDir(fullPath).isEmpty()) {
        const auto answer = QMessageBox::question(this, tr("Pasta já existe"),
            tr("A pasta '%1' já existe e não está vazia. Usar mesmo assim?\n"
               "Conteúdo existente pode ser sobrescrito.").arg(fullPath),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;
    }

    QString err;
    if (!ProjectStorage::ensureProjectDirs(fullPath, &err)) {
        QMessageBox::warning(this, tr("Erro"),
            tr("Falha ao criar o projeto:\n%1").arg(err));
        return;
    }

    // Monta o projeto em memória.
    if (editorHost) editorHost->disable();
    if (docCache) docCache->clear();
    if (projectModel) projectModel->clear();
    if (elementsStore) elementsStore->clear();
    m_ideaDraftActive = false;
    m_ideaDraftChapterId.clear();
    projectModel->setProjectName(detailsDlg.projectName());
    projectModel->seedFromTemplate(templateId);
    projectModel->setProjectType(detailsDlg.projectType());
    projectModel->setProjectDetails(
        detailsDlg.projectName(),
        detailsDlg.author(),
        detailsDlg.genres(),
        detailsDlg.synopsis(),
        detailsDlg.coverDataUrl());
    // a capa rápida: a versão sem texto (textura do menu principal) e os ajustes
    projectModel->setProjectCoverExtras(detailsDlg.coverBgDataUrl(), detailsDlg.quickCoverJson());
    applyProjectRoot(fullPath);
    if (detailsDlg.projectType() == QLatin1String("screenplay") && !detailsDlg.importPath().isEmpty())
        importFountainIntoProject(detailsDlg.importPath());
    // Projeto novo já nasce com o livro e o Capítulo 1 (ou a Sequência 1) aberto:
    // antes abria só com as gavetas, e muita gente não achava onde escrever (10/12/2026).
    const bool seededChapter = projectModel->manuscripts().isEmpty() && seedFirstChapter();
    applyProjectTypeDefaults();
    // Projeto novo não passa pelo loaded(): sem isto, o corretor ficaria no
    // idioma do projeto que estava aberto antes.
    applySpellLanguageFromModel();

    if (projectSaver && !projectSaver->saveProject()) {
        QMessageBox::warning(this, tr("Erro"),
            tr("Projeto criado, mas falha ao salvar índice inicial:\n%1")
                .arg(projectSaver->lastError()));
    }
    rememberLastProject(fullPath);

    // Fecha o Main Menu se estiver aberto e mostra a janela principal.
    if (mainMenuDialog && mainMenuDialog->isVisible()) mainMenuDialog->accept();
    if (!isVisible()) show();
    if (seededChapter && editor) editor->setFocus();
    maybeOfferThemeWelcome();
    maybeOfferTour();
}

QString MainWindow::createDefaultManuscript()
{
    if (!projectModel) return QString();
    Manuscript ms;
    ms.id = ProjectModel::uid();
    ms.title = projectModel->projectName();
    ms.html = QStringLiteral("<p></p>");
    projectModel->addManuscript(ms);
    projectModel->setActiveManuscriptId(ms.id);
    if (!projectRoot.isEmpty()) ProjectStorage::ensureManuscriptDirs(projectRoot, ms.id);
    return ms.id;
}

bool MainWindow::seedFirstChapter()
{
    if (!projectModel || !editorHost) return false;
    const QString msId = createDefaultManuscript();
    if (msId.isEmpty()) return false;
    Chapter c;
    c.id = ProjectModel::uid();
    c.manuscriptId = msId;   // título vazio: a gaveta mostra "Capítulo 1" (ou "Sequência 1"), no idioma do app
    projectModel->addChapter(c);
    projectModel->setActiveChapterId(c.id);
    EditorHost::ViewMode vm;
    vm.type = EditorHost::ChapterDoc;
    vm.manuscriptId = msId;
    vm.chapterId = c.id;
    editorHost->setViewMode(vm);
    return true;
}

// Fecha o projeto (ou a ideia sem pasta) e deixa o app como quando acaba de
// abrir: nenhum projeto, memória vazia, todas as partes sem endereço. Quem
// chama já perguntou se salva ou descarta (o openMainMenu pergunta ao sair
// do editor). Antes não existia: o app só sabia trocar um projeto por outro,
// e o "Nova ideia" com um projeto aberto atrás do menu não fazia nada.
void MainWindow::closeProject()
{
    if (!hasProjectLoaded() && !m_ideaDraftActive) return;
    if (editorHost) editorHost->disable();
    if (docCache) docCache->clear();
    if (projectModel) projectModel->clear();
    if (elementsStore) elementsStore->clear();
    m_ideaDraftActive = false;
    m_ideaDraftChapterId.clear();
    detectionNeverIds.clear();
    detectionRejectedKeys.clear();
    // Cada parte grava o que tinha pendente no projeto que sai e fica sem
    // endereço (sem endereço, nenhuma grava nada).
    applyProjectRoot(QString());
}

void MainWindow::onNewIdeaRequested()
{
    if (!projectModel || !editorHost) return;
    // Com um projeto (ou outra ideia) aberto atrás do menu: fecha antes. A
    // pergunta de salvar já veio ao sair do editor.
    const bool wasMaximized = m_editorHiddenForMenu && m_editorWasMaximized;
    closeProject();

    Chapter c;
    c.id = ProjectModel::uid();
    c.file = ProjectModel::chapterDefaultFile(QString(), c.id);
    projectModel->addChapter(c);
    projectModel->setActiveChapterId(c.id);

    if (docCache) {
        docCache->set(DocCache::chapterKey(QString(), c.id), QString(), /*markDirty=*/false);
    }

    m_ideaDraftActive = true;
    m_ideaDraftChapterId = c.id;

    EditorHost::ViewMode vm;
    vm.type = EditorHost::ChapterDoc;
    vm.chapterId = c.id;
    editorHost->setViewMode(vm);

    if (mainMenuDialog && mainMenuDialog->isVisible()) mainMenuDialog->accept();
    m_editorHiddenForMenu = false;
    if (!isVisible()) { if (wasMaximized) showMaximized(); else show(); }
    raise();
    activateWindow();
    maybeOfferThemeWelcome();
    maybeOfferTour();
}

// Primeiro projeto ou primeira ideia: a janela de escolher o tema (uma vez só).
// A marca só é gravada na escolha; fechou o app no meio, ela volta no próximo.
void MainWindow::maybeOfferThemeWelcome()
{
    if (QSettings().value(QStringLiteral("onboarding/themeChosen"), false).toBool()) return;
    QTimer::singleShot(250, this, [this]() {
        if (findChild<ThemeWelcome*>()) return;
        auto* w = new ThemeWelcome(this);
        connect(w, &ThemeWelcome::chosen, this, [this](const QString& id, bool random) {
            QSettings().setValue(QStringLiteral("onboarding/themeChosen"), true);
            Theme::Manager::instance()->setCurrent(id);
            if (random)
                showEditorToast(tr("O sorteio escolheu %1.").arg(Theme::Manager::instance()->current().name), 2600);
        });
        w->open();
    });
}

void MainWindow::formalizeIdeaDraft()
{
    if (!m_ideaDraftActive || !projectRoot.isEmpty()) return;
    if (!projectModel || !projectSaver) return;

    if (editorHost) editorHost->syncEditorToCache();

    NewIdeaNameDialog nameDlg(this);
    if (nameDlg.exec() != QDialog::Accepted) return;

    NewProjectFolderDialog folderDlg(nameDlg.projectName(), this);
    if (folderDlg.exec() != QDialog::Accepted) return;
    const QString fullPath = folderDlg.fullPath();

    if (QDir(fullPath).exists() && !QDir(fullPath).isEmpty()) {
        const auto answer = QMessageBox::question(this, tr("Pasta já existe"),
            tr("A pasta '%1' já existe e não está vazia. Usar mesmo assim?\n"
               "Conteúdo existente pode ser sobrescrito.").arg(fullPath),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;
    }

    QString err;
    if (!ProjectStorage::ensureProjectDirs(fullPath, &err)) {
        QMessageBox::warning(this, tr("Erro"),
            tr("Falha ao criar o projeto:\n%1").arg(err));
        return;
    }

    projectModel->setProjectName(nameDlg.projectName());
    projectModel->seedFromTemplate(QStringLiteral("blank"));
    applySpellLanguageFromModel();
    projectModel->setProjectDetails(nameDlg.projectName(), QString(), QString(), QString(), QString());

    Manuscript m;
    m.id = ProjectModel::uid();
    m.title = nameDlg.projectName();
    projectModel->addManuscript(m);
    projectModel->setActiveManuscriptId(m.id);

    // Adota o capítulo solto do rascunho pro manuscrito recém-criado, movendo
    // o conteúdo já digitado (que está no DocCache sob a chave "solta") pra
    // chave definitiva do capítulo dentro do manuscrito.
    if (!m_ideaDraftChapterId.isEmpty()) {
        const QString oldKey = DocCache::chapterKey(QString(), m_ideaDraftChapterId);
        const QString html = (docCache && docCache->has(oldKey)) ? docCache->get(oldKey) : QString();

        projectModel->reassignChapterManuscript(m_ideaDraftChapterId, m.id);
        projectModel->setActiveChapterId(m_ideaDraftChapterId);

        if (docCache) {
            docCache->set(DocCache::chapterKey(m.id, m_ideaDraftChapterId), html, /*markDirty=*/true);
        }

        EditorHost::ViewMode vm;
        vm.type = EditorHost::ChapterDoc;
        vm.manuscriptId = m.id;
        vm.chapterId = m_ideaDraftChapterId;
        if (editorHost) editorHost->setViewMode(vm);
    }

    applyProjectRoot(fullPath);
    applyProjectTypeDefaults();

    if (!projectSaver->saveProject()) {
        QMessageBox::warning(this, tr("Erro"),
            tr("Projeto criado, mas falha ao salvar o conteúdo:\n%1")
                .arg(projectSaver->lastError()));
    }
    rememberLastProject(fullPath);

    m_ideaDraftActive = false;
    m_ideaDraftChapterId.clear();
}

void MainWindow::triggerManualSave()
{
    // O corpus de ranking dos sinônimos vira pó a cada save: é a hora natural de
    // reconhecer que o texto mudou, sem pagar a remontagem a cada consulta.
    rankCorpusCache.clear();

    if (m_ideaDraftActive && projectRoot.isEmpty()) {
        formalizeIdeaDraft();
        return;
    }
    if (projectSaver) projectSaver->saveProject();
}

void MainWindow::positionWordCountPanel()
{
    if (!wordCountPanel || !wordCountPanel->parentWidget()) return;
    QWidget* parent = wordCountPanel->parentWidget();

    // Altura disponível entre a base da TopToolbar e a base do container. O painel
    // (scroll interno) é limitado a isso, então o conteúdo nunca passa atrás da
    // toolbar — quando é maior, rola (e abre já mostrando o calendário no fim).
    // chromeInset já é 0 quando a toolbar está vertical (não ocupa o topo) —
    // mapeado a partir da própria MainWindow (não do toolbarHolder, que em
    // modo vertical tem a altura da janela inteira, não a espessura da barra).
    const int topSafe = parent->mapFromGlobal(
        this->mapToGlobal(QPoint(0, chromeInset(Qt::TopEdge)))).y();
    const int bottomMargin = 10;
    const int toggleH = 18;   // altura do botão ▼ que fica fora do scroll
    const int avail = parent->height() - topSafe - bottomMargin - toggleH;
    wordCountPanel->setAvailableHeight(avail);

    wordCountPanel->adjustSize();
    // Logo depois da LeftBar (ou da borda, com ela na direita), com o mesmo respiro.
    int x = 10;
    if (leftBar && leftBar->isVisible() && leftBar->barSide() != Qt::RightEdge)
        x = parent->mapFrom(leftBar->parentWidget(), leftBar->outerGeometry().topRight()).x() + 1 + 10;
    const int y = parent->height() - wordCountPanel->height() - bottomMargin;
    wordCountPanel->move(x, y);
    positionDocTabs();
}

void MainWindow::positionDocTabs()
{
    if (!docTabs || !docTabs->parentWidget()) return;
    QWidget* parent = docTabs->parentWidget();
    const bool show = docTabs->tabCount() >= 2;   // com um documento só, aba não tem serventia
    docTabs->setVisible(show);
    if (!show) return;
    const QSize sz = docTabs->zoneSize();
    // no canto da RightBar: a direita, a não ser que a LeftBar tenha ido pra lá (aí encosta nela)
    int right = parent->width();
    if (leftBar && leftBar->isVisible() && leftBar->barSide() == Qt::RightEdge)
        right = parent->mapFrom(leftBar->parentWidget(), leftBar->outerGeometry().topLeft()).x() - 4;
    docTabs->setGeometry(right - sz.width(), parent->height() - sz.height(), sz.width(), sz.height());
    docTabs->raise();
}

void MainWindow::refreshDocTabs()
{
    if (!docTabs || !editorHost || !projectModel) return;
    const auto docs = editorHost->openDocs();
    const QString curKey = EditorHost::keyFor(editorHost->viewMode());
    QVector<DocTabs::Tab> tabs;
    for (const auto& vm : docs) {
        DocTabs::Tab t;
        t.active = EditorHost::keyFor(vm) == curKey;
        if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc) {
            const Chapter* ch = projectModel->findChapter(vm.chapterId);
            if (!ch) continue;
            t.kind = DocTabs::Tab::Chapter;
            t.title = ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title;
            t.mono = projectModel->chapterNumberLabel(*ch);
            if (t.mono.isEmpty()) t.mono = projectModel->chapterTypeName(*ch).left(1);
        } else if (vm.type == EditorHost::DrawerDoc) {
            QString drawerKey;
            const DrawerItem* it = projectModel->findDrawerItem(vm.itemId, &drawerKey);
            if (!it) continue;
            const Drawer* d = projectModel->findDrawer(drawerKey);
            t.title = it->title.isEmpty() ? tr("(item sem título)") : it->title;
            t.color = QColor(d && !d->color.isEmpty() ? d->color : Theme::accentDefault());
            const Element* el = (elementsStore && !it->elementId.isEmpty()) ? elementsStore->findElement(it->elementId) : nullptr;
            if (el) {
                t.kind = DocTabs::Tab::Element;
                if (!el->image.isEmpty()) t.icon = AvatarUtils::decodeDataUrl(el->image).scaled(40, 40, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            } else {
                t.kind = DocTabs::Tab::Doc;
                const QString iconId = d ? (!d->drawerIcon.isEmpty() ? d->drawerIcon : d->drawerElementIcon) : QString();
                const QString path = iconId.isEmpty() ? QStringLiteral(":/icons/elements/file.svg") : QStringLiteral(":/icons/elements/%1.svg").arg(iconId);
                const qreal dpr = devicePixelRatioF();
                const int px = qRound(20 * dpr);
                t.icon = IconUtils::loadToolbarIcon(path, t.color, t.color, t.color, QSize(px, px)).pixmap(px, px);
            }
        } else if (vm.type == EditorHost::BookDoc) {
            // o livro inteiro: uma aba só, com o livrinho
            const Manuscript* ms = projectModel->findManuscript(vm.manuscriptId);
            if (!ms) continue;
            t.kind = DocTabs::Tab::Doc;
            t.title = ms->title.isEmpty() ? tr("Livro inteiro") : ms->title;
            t.color = QColor(Theme::accentDefault());
            const qreal dpr = devicePixelRatioF();
            const int px = qRound(20 * dpr);
            t.icon = IconUtils::loadToolbarIcon(QStringLiteral(":/icons/manuscriptbook.svg"), t.color, t.color, t.color,
                                                QSize(px, px)).pixmap(px, px);
        } else continue;
        tabs.append(t);
    }
    docTabs->setTabs(tabs);
    positionDocTabs();
}

void MainWindow::positionFindBar()
{
    if (!findBar || !editorContainer) return;
    findBar->adjustSize();
    const int margin = 12;
    const int topInset = chromeInset(Qt::TopEdge);
    const int rightInset = chromeInset(Qt::RightEdge);
    const int w = qMax(360, findBar->sizeHint().width());
    findBar->resize(w, findBar->height());
    const int x = editorContainer->width() - rightInset - w - margin;
    const int y = topInset + margin;
    findBar->move(qMax(margin, x), y);
    if (findBar->isVisible()) findBar->raise();
}

void MainWindow::positionGlobalSearchPanel()
{
    if (!globalSearchPanel || !editorContainer) return;
    // Pendurada no campo da barra de cima: logo embaixo dele, da largura dele.
    if (globalSearchPanel->isAttached()) {
        const QRect field = toolbar ? toolbar->inlineFindGlobalRect() : QRect();
        if (field.isEmpty()) return;
        const int margin = 12;
        const QPoint at = editorContainer->mapFromGlobal(field.bottomLeft());
        const int w = qBound(420, field.width(), qMax(420, editorContainer->width() - margin * 2));
        const int x = qBound(margin, at.x(), qMax(margin, editorContainer->width() - w - margin));
        const int y = at.y() + 6;
        const int h = qMax(160, qMin(460, editorContainer->height() - y - margin));
        globalSearchPanel->setFixedWidth(w);
        globalSearchPanel->resize(w, h);
        globalSearchPanel->move(x, y);
        if (globalSearchPanel->isVisible()) globalSearchPanel->raise();
        return;
    }
    globalSearchPanel->adjustSize();
    const int margin = 12;
    const int topInset = chromeInset(Qt::TopEdge);
    const int rightInset = chromeInset(Qt::RightEdge);
    const int availW = editorContainer->width() - rightInset;
    const int w = globalSearchPanel->width();
    const int h = qMin(520, editorContainer->height() - topInset - margin * 2);
    globalSearchPanel->resize(w, h);
    const int x = qMax(margin, (availW - w) / 2);
    const int y = topInset + margin + 8;
    globalSearchPanel->move(x, y);
    if (globalSearchPanel->isVisible()) globalSearchPanel->raise();
}

void MainWindow::activateNavZone(int dir, const EditorHost::ViewMode& vm)
{
    if (!m_autoNavEnabled) return;
    if (dir == m_autoNavDir) return; // já ativo nesta direção — timer continua
    m_autoNavDir = dir;
    m_autoNavTargetTitle.clear();
    QList<Chapter> filtered;
    for (const auto& c : projectModel->chapters())
        if (c.manuscriptId == vm.manuscriptId) filtered.append(c);
    for (int i = 0; i < filtered.size(); ++i) {
        if (filtered[i].id == vm.chapterId) {
            const int ti = i + dir;
            if (ti >= 0 && ti < filtered.size())
                m_autoNavTargetTitle = filtered[ti].title;
            break;
        }
    }
    if (m_autoNavHint) {
        const QString verb = (dir < 0) ? tr("Voltando para") : tr("Avançando para");
        const QString lbl  = m_autoNavTargetTitle.isEmpty()
            ? verb
            : QStringLiteral("%1: %2").arg(verb, m_autoNavTargetTitle);
        m_autoNavHint->setText(lbl);
        m_autoNavHint->setProgress(0.0f);
        m_autoNavProgressMs = 0;
        positionAutoNavHint();
        m_autoNavHint->show();
        m_autoNavHint->raise();
    }
    if (m_autoNavTimer)        m_autoNavTimer->start();
    if (m_autoNavProgressTimer) m_autoNavProgressTimer->start();
}

void MainWindow::deactivateNavZone()
{
    if (m_autoNavTimer)        m_autoNavTimer->stop();
    if (m_autoNavProgressTimer) m_autoNavProgressTimer->stop();
    if (m_autoNavHint)         m_autoNavHint->hide();
    m_autoNavDir      = 0;
    m_wheelOverscroll = 0;
}

void MainWindow::positionExternalScrollBar()
{
    if (!externalScrollBar || !editorScroll || !editorContainer || !editorColumn) return;
    QWidget* vp = editorScroll->viewport();
    // Coloca a scrollbar imediatamente à direita da página. Como a largura da
    // página é configurável, usamos mapTo para seguir a posição real do editorColumn.
    const QPoint colRight      = editorColumn->mapTo(vp, QPoint(editorColumn->width(), 0));
    const QPoint vpInContainer = vp->mapTo(editorContainer, QPoint(0, 0));
    const int sbW = style()->pixelMetric(QStyle::PM_ScrollBarExtent);

    // O track tem altura FIXA (máx 800px), centralizado verticalmente na viewport
    // — desacoplado do comprimento da página. Se ficasse do tamanho da página, com
    // página comprida o fundo do track sairia da tela e arrastar até o fundo
    // visível não chegava ao fim do conteúdo. O thumb deriva de range/pageStep do
    // scroll interno do editor (que cobre o documento inteiro), então arrastar o
    // thumb por todo o track de 800px percorre o documento todo, qualquer que seja
    // o comprimento da página.
    constexpr int kMaxScrollTrack = 800;
    const int sbH = qMin(kMaxScrollTrack, vp->height());
    const int sbY = vpInContainer.y() + (vp->height() - sbH) / 2;
    externalScrollBar->setGeometry(
        vpInContainer.x() + colRight.x(),
        sbY,
        sbW,
        sbH
    );
    externalScrollBar->raise();
    // Penina Typist: a máquina passa na frente da barra.
    if (m_typist && m_typist->isVisible()) externalScrollBar->stackUnder(m_typist);
    if (m_scriptOverlay && m_scriptOverlay->isVisible()) externalScrollBar->stackUnder(m_scriptOverlay);
    // externalScrollBar é filho de container, mesmo pai dos painéis flutuantes
    // (Pensário, RefMenu, Estatísticas...) — o raise() acima venceria o z-order
    // deles toda vez que o editor rolasse/redimensionasse (ex.: usuário rolando
    // o texto com o painel de Estatísticas aberto por cima). Reafirma esses
    // painéis por cima da scrollbar sempre que ela é reposicionada.
    // O halo da página segue a folha: mesmo gatilho, mesma conta de geometria.
    positionPageGlow();
    if (pensarioPanel && pensarioPanel->isVisible()) pensarioPanel->raise();
    if (refMenuPanel && refMenuPanel->isVisible()) refMenuPanel->raise();
    if (statsPanel && statsPanel->isVisible()) statsPanel->raise();
    if (ganchosPanel && ganchosPanel->isVisible()) ganchosPanel->raise();
    if (trechosPanel && trechosPanel->isVisible()) trechosPanel->raise();
    positionAutoNavHint();
}

void MainWindow::positionAutoNavHint()
{
    if (!m_autoNavHint || !externalScrollBar) return;
    // Sem guard isVisible(): precisa posicionar antes do show() em activateNavZone.
    // externalScrollBar e m_autoNavHint são filhos diretos de editorContainer,
    // então geometry() já está no sistema de coordenadas correto.
    const QRect sb   = externalScrollBar->geometry();
    const int hintW  = m_autoNavHint->width();
    const int hintH  = m_autoNavHint->height();
    const int x      = sb.right() + 4;
    const int y      = (m_autoNavDir < 0)
        ? sb.top()    + 6
        : sb.bottom() - hintH - 6;
    m_autoNavHint->setGeometry(x, y, hintW, hintH);
    m_autoNavHint->raise();
}

// chromeInset() depende de toolbarHolder->isVisible(), que ainda e FALSO
// durante a construcao da janela. Os paineis recebiam o inset uma unica vez, na
// criacao, quando ele valia 0 — e o unico lugar que recalculava era o
// onUiScaleChanged(). Resultado: abriam atras da barra lateral ate alguem mexer
// no slider de escala. Por isso isto virou um metodo chamado de todo lugar que
// reposiciona chrome, e nao um calculo feito uma vez so.
void MainWindow::updatePanelInsets()
{
    const int top = chromeInset(Qt::TopEdge);
    const int right = chromeInset(Qt::RightEdge);
    if (pensarioPanel) { pensarioPanel->setTopInset(top); pensarioPanel->setRightInset(right); }
    if (statsPanel)    { statsPanel->setTopInset(top);    statsPanel->setRightInset(right); }
    if (ganchosPanel)  { ganchosPanel->setTopInset(top);  ganchosPanel->setRightInset(right); }
    if (trechosPanel)  { trechosPanel->setTopInset(top);  trechosPanel->setRightInset(right); }
    if (remindersPanel) { remindersPanel->setTopInset(top); remindersPanel->setRightInset(right); }
    if (aiChatPanel)   { aiChatPanel->setTopInset(top);   aiChatPanel->setRightInset(right); }
    // RefMenu e janela propria: so guarda o valor e se afasta quando for abrir.
    if (refMenuPanel)  { refMenuPanel->setRightInset(right); }
}

void MainWindow::positionSidePanels()
{
    updatePanelInsets();
    // Posiciona o DrawerListPanel e o ManuscriptPanel como overlays flutuantes
    // logo à direita da LeftBar — não entram no layout pra não empurrar o editor.
    if (!leftBar) return;
    QWidget* parent = drawerListPanel ? drawerListPanel->parentWidget() : nullptr;
    if (!parent) return;
    const int margin = 10;
    const int topInset = chromeInset(Qt::TopEdge);
    const int y = topInset + margin;
    const int maxH = qMax(0, parent->height() - topInset - margin * 2);
    // Os paineis abrem colados na LeftBar, do lado de DENTRO da tela — com a
    // barra na direita eles crescem pra esquerda, senao sairiam pela borda.
    const bool leftBarOnRight = (leftBar->barSide() == Qt::RightEdge);
    auto panelX = [&](const QWidget* panel) {
        // Pela posição real da barra: ela encosta na borda, e a margem do
        // layout não é mais a mesma dos dois lados.
        const QRect outer = leftBar->outerGeometry();
        const QRect bar(parent->mapFrom(leftBar->parentWidget(), outer.topLeft()), outer.size());
        if (!leftBarOnRight) return bar.right() + 1 + margin;
        return bar.left() - margin - panel->width();
    };

    // DrawerListPanel: respeita altura escolhida pelo usuário (se houver),
    // só clampa pra caber. Senão, expande full-height (comportamento antigo).
    if (drawerListPanel) {
        drawerListPanel->move(panelX(drawerListPanel), y);
        int targetH;
        if (drawerListPanel->heightIsUserSet()) {
            // Usa desiredHeight, não height() — pode ter sido encolhido por show().
            const int desired = drawerListPanel->desiredHeight();
            targetH = qMin(desired > 0 ? desired : drawerListPanel->height(), maxH);
        } else {
            targetH = maxH;
        }
        drawerListPanel->resize(drawerListPanel->width(), targetH);
        if (drawerListPanel->isVisible()) drawerListPanel->raise();
    }

    // ManuscriptPanel: altura toda, a não ser que o usuário tenha arrastado a
    // borda de baixo (aí respeita, só limitando pra caber).
    if (manuscriptPanel) {
        manuscriptPanel->move(panelX(manuscriptPanel), y);
        const int msH = manuscriptPanel->heightIsUserSet() ? qMin(manuscriptPanel->desiredHeight(), maxH) : maxH;
        manuscriptPanel->resize(manuscriptPanel->width(), msH);
        if (manuscriptPanel->isVisible()) manuscriptPanel->raise();
    }
    if (projectDrawerPanel) {
        projectDrawerPanel->move(panelX(projectDrawerPanel), y);
        projectDrawerPanel->resize(projectDrawerPanel->width(), maxH);
        if (projectDrawerPanel->isVisible()) projectDrawerPanel->raise();
    }

    positionExternalScrollBar();
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        if (toolbar)
            toolbar->setFullscreenChecked(isFullScreen());
        if (isMinimized())
            suspendFloatingPopups();
        else if (qApp->applicationState() == Qt::ApplicationActive)
            restoreFloatingPopups();
    }
}

void MainWindow::suspendFloatingPopups()
{
    const QWidgetList tops = QApplication::topLevelWidgets();
    for (QWidget* w : tops) {
        if (w == this || !w->isVisible()) continue;
        const Qt::WindowType type = w->windowType();
        if (type != Qt::Tool && type != Qt::ToolTip) continue;
        if (!w->windowFlags().testFlag(Qt::WindowStaysOnTopHint)) continue;
        w->hide();
        if (type == Qt::Tool && !w->property("qennaNoRestore").toBool()
            && !m_suspendedPopups.contains(w))
            m_suspendedPopups.append(w);
    }
}

void MainWindow::restoreFloatingPopups()
{
    const QList<QPointer<QWidget>> pending = std::exchange(m_suspendedPopups, {});
    for (const QPointer<QWidget>& w : pending) {
        if (w && !w->isVisible())
            w->show();
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    PanelGlass::invalidate();
    if (backgroundWidget) {
        backgroundWidget->setGeometry(rect());
        backgroundWidget->lower();
    }
    relayoutChrome();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    // Primeira exibição de verdade da janela — é só agora que width()/height()
    // refletem o tamanho MAXIMIZADO real (no construtor, resize(1100,800) +
    // setWindowState(Maximized) ainda não tinham sido processados pelo window
    // manager). A TopToolbar vertical usa height() pra se dimensionar; sem
    // este recálculo aqui, ela ficava montada pra uma altura menor que a
    // real até o usuário mexer manualmente na janela (o que dispara
    // resizeEvent de verdade e resolve sozinho) — sintoma: botões
    // "espremidos" no primeiro load, normais depois de qualquer resize.
    relayoutChrome();
}

void MainWindow::relayoutChrome()
{
    if (toolbarHolder && toolbarHolder->isVisible()) {
        layoutToolbarHolder();
        toolbarHolder->raise();
    }
    updateEditorContainerMargins();
    resizeEditorColumnToViewport();
    positionWordCountPanel();
    positionSidePanels();
    if (characterSheetPanel && characterSheetPanel->isVisible()) positionCharacterSheet();
    positionExternalScrollBar();
    positionFindBar();
    positionGlobalSearchPanel();
    positionReminderToast();
    if (m_updateToast && m_updateToast->isVisible()) positionUpdateToast();
    if (readModeEnabled) positionReadModeHotzones();
    if (mesaPanel) mesaPanel->syncGeometry();   // barra escondida: o holder não avisou
    // RefMenuPanel: drag/resize livres. O showEvent dele já mantém dentro do pai
    // quando reaberto, e a geometria persiste em QSettings.
}

void MainWindow::onOpenProjectRequested()
{
    // Botão "Carregar" da TopToolbar agora abre o Main Menu, que lista os
    // recentes e tem os botões Novo/Carregar lá dentro — entrega mais
    // informação do que o QFileDialog puro.
    openMainMenu();
}

namespace {
QString backupStatusLabelText(qint64 lastRunMs)
{
    if (lastRunMs <= 0) return MainWindow::tr("Nunca fez backup deste projeto.");
    const qint64 mins = (QDateTime::currentMSecsSinceEpoch() - lastRunMs) / 60'000;
    if (mins < 1) return MainWindow::tr("Último backup: agora mesmo.");
    if (mins < 60) return MainWindow::tr("Último backup: há %1 min.").arg(mins);
    const qint64 hours = mins / 60;
    if (hours < 24) return MainWindow::tr("Último backup: há %1h.").arg(hours);
    const qint64 days = hours / 24;
    return MainWindow::tr("Último backup: há %1 dia(s).").arg(days);
}
} // namespace

// Tudo que precisa acompanhar uma troca de lado da barra que NAO mora dentro da
// propria TopToolbar. Chamado no fim da construcao e a cada barSideChanged.
// Refaz a geometria do editor depois que a CHROME muda: barra trocou de lado,
// apareceu, sumiu, ou mudou de largura.
//
// Existe como funcao unica porque a MESMA sequencia ja foi esquecida em tres
// lugares diferentes, sempre com o mesmo sintoma: mudar a margem nao muda a
// geometria na hora — isso so acontece quando o layout roda. Medir a viewport
// na mesma funcao que acabou de mexer na margem le o tamanho ANTIGO, e a folha
// fica dimensionada pra configuracao anterior. Como o QScrollArea centraliza a
// coluna, o resultado aparece como faixas vazias em volta da pagina.
void MainWindow::relayoutEditorForChrome()
{
    updateEditorContainerMargins();
    // Sincrono: poe a margem nova em vigor ANTES de qualquer medida.
    if (editorContainer && editorContainer->layout()) editorContainer->layout()->activate();

    applyEditorLayout();
    resizeEditorColumnToViewport();
    updatePanelInsets();
    positionExternalScrollBar();

    // Diferido: o sizeHint do holder e a viewport do QScrollArea so assentam na
    // volta seguinte do event loop. Barato, e evita depender de adivinhar
    // quantos activate() sincronos seriam suficientes.
    QTimer::singleShot(0, this, [this]() {
        updateEditorContainerMargins();
        resizeEditorColumnToViewport();
        positionExternalScrollBar();
        // A barra segue o centro da pagina (ver layoutToolbarHolder), entao
        // qualquer mudanca de geometria do editor a reposiciona junto.
        layoutToolbarHolder();
    });
}

// Ordem da LeftBar no QHBoxLayout do editorContainer e tudo que assumia que
// ela mora na esquerda.
void MainWindow::applyLeftBarSide()
{
    if (!leftBar || !editorContainer) return;
    auto* lay = qobject_cast<QHBoxLayout*>(editorContainer->layout());
    if (!lay) return;

    const bool onRight = (leftBar->barSide() == Qt::RightEdge);
    // Tirar e reinserir e o que move a barra de lado: no QHBoxLayout, quem esta
    // no indice 0 fica na esquerda e quem esta no fim fica na direita.
    lay->removeWidget(leftBar);
    if (rightBar) lay->removeWidget(rightBar);
    if (onRight) lay->addWidget(leftBar);
    else         lay->insertWidget(0, leftBar);
    leftBar->show(); // removeWidget nao esconde, mas insertWidget apos reparent sim
    leftBar->syncLayoutAlignment(); // recolhida, a barra precisa continuar presa no topo

    // RightBar: sempre do lado oposto ao da LeftBar.
    if (rightBar) {
        const bool rbOn = RightBar::enabledInSettings();
        if (rbOn) {
            rightBar->setBarSide(onRight ? Qt::LeftEdge : Qt::RightEdge);
            // Plaquinha do tamanho dos ícones, no alto: começa na mesma altura
            // da LeftBar (pedido do Pe, 13/11).
            if (onRight) lay->insertWidget(0, rightBar, 0, Qt::AlignTop);
            else         lay->addWidget(rightBar, 0, Qt::AlignTop);
            rightBar->show();
            if (readModeEnabled) rightBar->setAutoHide(true);
        } else {
            rightBar->hide();
        }
        if (toolbar) {
            toolbar->setProjectButtonsInRightBar(rbOn);
            rightBar->setJoinedTop(toolbar->barEdgeToEdge());
        }
    }

    relayoutEditorForChrome();
    positionSidePanels();
    if (characterSheetPanel && characterSheetPanel->isVisible()) positionCharacterSheet();
    positionReadModeHotzones();
}

void MainWindow::applyToolbarSide()
{
    if (!toolbar) return;
    const bool vertical = toolbar->isVertical();

    if (toolbarHolder) {
        if (auto* hl = qobject_cast<QBoxLayout*>(toolbarHolder->layout())) {
            hl->setDirection(vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
            if (toolbar->barEdgeToEdge()) hl->setContentsMargins(0, 0, 0, 0);   // barra: teto da janela
            else hl->setContentsMargins(vertical ? 0 : 12, vertical ? 12 : 0,
                                        vertical ? 4 : 12, vertical ? 12 : 4);
        }
    }
    // A faixa vai de ponta a ponta e a LeftBar desce emendada nela.
    if (leftBar) leftBar->setJoinedTop(toolbar->barEdgeToEdge());
    if (rightBar) rightBar->setJoinedTop(toolbar->barEdgeToEdge());
    if (toolbarHolder) {
        layoutToolbarHolder();
        toolbarHolder->raise();
    }

    relayoutEditorForChrome();
    positionSidePanels();
    positionWordCountPanel();
    positionFindBar();
    positionGlobalSearchPanel();
    QTimer::singleShot(0, this, [this]() { layoutToolbarHolder(); });
}

// Fichário de ponta a ponta: a barra centraliza abas e botões com a folha.
// A faixa começa na beira da janela (holder em x = 0), então a coordenada da
// janela serve direto pra barra.
void MainWindow::syncRibbonPageCenter()
{
    if (!toolbar || !toolbar->ribbonEdgeToEdge()) return;
    int cx = 0;
    if (editor && editor->isVisible() && editor->width() > 0)
        cx = editor->mapTo(this, QPoint(editor->width() / 2, 0)).x();
    toolbar->setRibbonPageCenter(cx);
}

void MainWindow::layoutToolbarHolder()
{
    if (!toolbarHolder) return;
    // Com a Mesa puxada, a barra está lá embaixo com ela.
    const int mesaY = mesaPanel ? mesaPanel->barOffset() : 0;
    if (toolbar && toolbar->isVertical()) {
        toolbar->setClassicSpan(0, -1);   // largura de barra deitada não vale de pé
        const int w = toolbarHolder->sizeHint().width();
        toolbarHolder->setGeometry(width() - w, 0, w, height());
        if (mesaPanel) mesaPanel->syncGeometry();
    } else {
        // O holder acompanha a LARGURA DA BARRA, nao a da janela. Enquanto a
        // barra ocupava a tela toda os dois coincidiam; depois que ela virou uma
        // faixa centralizada, um holder de ponta a ponta ficou aparecendo como
        // um "fantasma" da barra antiga — e, sendo opaco e por cima, ainda
        // bloqueava o clique no pedaco da LeftBar que cobria (visivel no modo
        // focado, com as duas barras reveladas ao mesmo tempo).
        // Este metodo roda no filtro do LayoutRequest, ANTES de a barra processar
        // o evento: sem o updateGeometry o holder le o tamanho antigo dela.
        // Faixa estilo Word: o teto da janela, de ponta a ponta, como no Word.
        // Margens do holder e emenda da LeftBar conferidas AQUI, e não só na
        // troca de estilo: abrindo o app já com a faixa salva, a troca nunca
        // acontece e o holder ficava com o respiro de 12 px da clássica.
        if (auto* hl = qobject_cast<QBoxLayout*>(toolbarHolder->layout())) {
            const QMargins want = toolbar->barEdgeToEdge() ? QMargins(0, 0, 0, 0) : QMargins(12, 0, 12, 4);
            if (hl->contentsMargins() != want) hl->setContentsMargins(want);
        }
        if (leftBar) leftBar->setJoinedTop(toolbar->barEdgeToEdge());
        if (rightBar) rightBar->setJoinedTop(toolbar->barEdgeToEdge());
        // Largura da barra flutuante escolhida nas Configurações (0 = a do estilo).
        const int pageWNow = (editor && editor->isVisible()) ? editor->width() : 0;
        auto floatingWidth = [&](int natural) {
            int w = natural;
            if (m_barWidthMode == 1) w = pageWNow;
            else if (m_barWidthMode == 2) w = m_barWidthPx;
            return w > 0 ? qMax(0, qMin(w, width() - 26)) : 0;
        };
        // Clássica de ponta a ponta: a janela inteira, com os botões centralizados na folha.
        if (toolbar->classicEdgeToEdge()) {
            int cx = width() / 2;
            if (editor && editor->isVisible() && editor->width() > 0)
                cx = editor->mapTo(this, QPoint(editor->width() / 2, 0)).x();
            toolbar->setClassicSpan(width(), cx);
            toolbar->updateGeometry();
            toolbarHolder->setGeometry(0, mesaY, width(), toolbarHolder->sizeHint().height());
            if (mesaPanel) mesaPanel->syncGeometry();
            return;
        }
        toolbar->setClassicSpan(toolbar->ribbonActive() ? 0 : floatingWidth(0), -1);
        // Faixa flutuante: da largura da folha, centralizada nela (o resto do
        // caminho é o mesmo da clássica, logo abaixo).
        if (toolbar->ribbonActive() && !toolbar->ribbonEdgeToEdge()) {
            const int pageW = (editor && editor->isVisible()) ? editor->width() : 0;
            toolbar->setRibbonSideInsets(0, 0);
            // Fichário: largura do conteúdo, como a clássica (0 = sem mínimo).
            toolbar->setRibbonTargetWidth(floatingWidth(toolbar->ribbonHugsContent() ? 0 : pageW));
        }
        if (toolbar->ribbonEdgeToEdge()) {
            // O conteúdo começa alinhado com a borda da LeftBar emendada embaixo.
            const int lbW = (leftBar && leftBar->isVisibleTo(this)) ? leftBar->width() : 0;
            const bool lbRight = leftBar && leftBar->barSide() == Qt::RightEdge;
            const int rbW = rightBarShown() ? rightBar->width() : 0;
            toolbar->setRibbonSideInsets(lbRight ? rbW : lbW, lbRight ? lbW : rbW);
            toolbar->setRibbonTargetWidth(width());
            syncRibbonPageCenter();
            toolbar->updateGeometry();
            toolbarHolder->setGeometry(0, mesaY, width(), toolbarHolder->sizeHint().height());
            if (mesaPanel) mesaPanel->syncGeometry();
            return;
        }
        toolbar->updateGeometry();
        const QSize hint = toolbarHolder->sizeHint();
        const int w = qMin(hint.width(), width());
        // Centralizada na PAGINA, nao na janela. A pagina e centralizada dentro
        // da area do editor, que exclui a LeftBar — entao centralizar a barra na
        // janela deixava as duas desalinhadas pela metade da largura da LeftBar.
        // A barra e chrome do editor: quem manda na posicao e a folha.
        int centerX = width() / 2;
        if (editor && editor->isVisible() && editor->width() > 0)
            centerX = editor->mapTo(this, QPoint(editor->width() / 2, 0)).x();
        const int x = qBound(0, centerX - w / 2, qMax(0, width() - w));
        toolbarHolder->setGeometry(x, mesaY, w, hint.height());
        if (mesaPanel) mesaPanel->syncGeometry();
    }
}

// Chrome que FLUTUA por cima do conteudo — hoje so a TopToolbar, que e filha
// da janela e nao entra em layout nenhum. E ela que exige margem reservada,
// senao o editor passaria por baixo.
//
// A LeftBar NAO entra aqui de proposito: ela e membro do QHBoxLayout do
// editorContainer e ja ocupa o proprio espaco. Somar a largura dela na margem
// reservaria o dobro — foi exatamente isso que descolou a barra da borda da
// tela quando ela ganhou a opcao de ir pra direita.
int MainWindow::floatingChromeInset(Qt::Edge edge) const
{
    const bool toolbarShown = toolbarHolder && toolbarHolder->isVisible();
    if (toolbarShown && toolbar && toolbar->barSide() == edge) return toolbar->thickness();
    return 0;
}

// Chrome TOTAL naquela borda, incluindo a LeftBar. E o que interessa pra quem
// se posiciona por cima do editorContainer (paineis flutuantes, barra de busca,
// ficha de personagem): esses precisam desviar da LeftBar tambem.
int MainWindow::chromeInset(Qt::Edge edge) const
{
    int inset = 0;
    const bool toolbarShown = toolbarHolder && toolbarHolder->isVisible();
    if (toolbarShown && toolbar && toolbar->barSide() == edge) inset += toolbar->thickness();
    if (leftBar && leftBar->isVisible() && leftBar->barSide() == edge) inset += leftBar->outerGeometry().width();
    if (rightBar && rightBar->isVisible() && rightBar->barSide() == edge) inset += rightBar->width();
    return inset;
}

bool MainWindow::rightBarShown() const
{
    return rightBar && !rightBar->isHidden() && RightBar::enabledInSettings();
}

// Onde o painel de Lembretes abre: no botão da RightBar quando ela está ligada,
// senão no da barra de cima.
QRect MainWindow::reminderAnchor(Qt::Edge* side) const
{
    if (rightBarShown()) {
        if (side) *side = rightBar->barSide();
        return rightBar->toolGlobalRect(RightBar::Reminders);
    }
    if (side && toolbar) *side = toolbar->barSide();
    return toolbar ? toolbar->reminderButtonGlobalRect() : QRect();
}

void MainWindow::refreshBackupStatusLabel()
{
    if (!settingsPanel) return;
    settingsPanel->setBackupStatusText(
        projectRoot.isEmpty() ? QString() : backupStatusLabelText(BackupService::lastBackupAt(projectRoot)));
    settingsPanel->setBackupRunButtonEnabled(!projectRoot.isEmpty() && !m_backupJob);
}

void MainWindow::onSettingsRequested()
{
    if (!settingsPanel) {
        settingsPanel = new SettingsPanel(this); LampChrome::watchFullPanel(settingsPanel);
        settingsPanel->setAvailableSpellLanguages(SpellChecker::availableLanguages(),
                                                  SpellChecker::downloadableLanguages());
        connect(settingsPanel, &SettingsPanel::themesRequested, this, &MainWindow::onThemePanelRequested);

        connect(settingsPanel, &SettingsPanel::glossaryInTextChanged, this, [this](bool on) {
            if (glossaryInText) glossaryInText->setEnabled(on);
        });
        connect(settingsPanel, &SettingsPanel::spellEnabledChanged, this, [this](bool enabled) {
            if (!projectModel || !spellChecker) return;
            CrashLogger::log(QStringLiteral("SettingsPanel::spellEnabledChanged enabled=%1").arg(enabled ? "sim" : "nao"));
            if (enabled) {
                // Liga com o idioma mostrado no combo; sem nada escolhido,
                // acompanha o idioma do app (antes caía no primeiro da lista em
                // ordem alfabética — inglês — até pra quem escreve em português).
                QString code = settingsPanel->spellLanguage();
                if (code.isEmpty()) code = SpellChecker::followAppValue();
                projectModel->setSpellLanguage(code);
                spellChecker->setLanguage(SpellChecker::resolveLanguage(code));
                settingsPanel->setSpellLanguage(code);
            } else {
                projectModel->setSpellLanguage(QString());
                spellChecker->setLanguage(QString());
            }
        });
        connect(settingsPanel, &SettingsPanel::spellLanguageChanged, this, [this](const QString& code) {
            if (!projectModel || !spellChecker) return;
            projectModel->setSpellLanguage(code);
            spellChecker->setLanguage(SpellChecker::resolveLanguage(code));
        });
        connect(settingsPanel, &SettingsPanel::dialogueDetectionEnabledChanged, this, [this](bool enabled) {
            m_dialogueDetectionEnabled = enabled;
            if (!enabled && dialogueDetectionTimer) dialogueDetectionTimer->stop();
        });
        connect(settingsPanel, &SettingsPanel::detectionEnabledChanged, this, [this](bool enabled) {
            detectionEnabled = enabled;
            QSettings().setValue(QStringLiteral("editor/detectionEnabled"), enabled);
            if (!enabled && detectionTimer) detectionTimer->stop();
        });
        connect(settingsPanel, &SettingsPanel::pageModeChanged, this, &MainWindow::setPageModeEnabled);
        connect(settingsPanel, &SettingsPanel::autoNavEnabledChanged, this, [this](bool enabled) {
            m_autoNavEnabled = enabled;
            QSettings().setValue(QStringLiteral("editor/autoNavEnabled"), enabled);
            if (!enabled) deactivateNavZone();
        });
        connect(settingsPanel, &SettingsPanel::unifiedGoalEnabledChanged, this, [this](bool enabled) {
            // WordCounter é dono do QSettings dessa preferência (precisa relê-la
            // sozinho ao trocar de projeto e no timer de sincronização entre
            // instâncias) — só repassa a chamada, sem escrever QSettings aqui.
            if (wordCounter) wordCounter->setUnifiedGoalEnabled(enabled);
        });
        connect(settingsPanel, &SettingsPanel::maxDocsChanged, this, [this](int n) {
            QSettings().setValue(QStringLiteral("docCache/maxDocs"), n);
            if (docCache) docCache->setMaxDocs(n);
        });
        connect(settingsPanel, &SettingsPanel::mentionManuscriptsEnabledChanged, this, [this](bool enabled) {
            QSettings().setValue(QStringLiteral("mention/includeManuscripts"), enabled);
            if (mentionPopup) mentionPopup->setIncludeManuscripts(enabled);
        });
        connect(settingsPanel, &SettingsPanel::showScenePopupOnHrChanged, this, [this](bool enabled) {
            if (projectModel) projectModel->setShowScenePopupOnHr(enabled);
        });
        connect(settingsPanel, &SettingsPanel::romanChapterNumbersChanged, this, [this](bool enabled) {
            if (projectModel) projectModel->setRomanChapterNumbers(enabled);
        });
        connect(settingsPanel, &SettingsPanel::rescanAllScenesRequested,
                this, &MainWindow::rescanAllChapterScenesPresence);
        connect(settingsPanel, &SettingsPanel::topToolbarSideChanged, this, [this](int value) {
            const Qt::Edge newSide = (value == 1) ? Qt::RightEdge : Qt::TopEdge;
            if (!toolbar || toolbar->barSide() == newSide) return; // sem mudança real
            // Troca AO VIVO. Antes isto relançava o app inteiro (e o usuário
            // voltava na tela inicial, tendo que reabrir o projeto) — nada aqui
            // toca em documento, então também não precisa mais do fluxo de
            // "salvar ou descartar" que o relançamento exigia.
            QSettings().setValue(QStringLiteral("ui/topToolbarSide"), int(newSide));
            toolbar->setBarSide(newSide);
        });
        connect(settingsPanel, &SettingsPanel::topToolbarStyleChanged, this, [this](int value) {
            if (toolbar) toolbar->setBarStyle(TopToolbar::BarStyle(qBound(0, value, 6)));
        });
        connect(settingsPanel, &SettingsPanel::ribbonFloatingChanged, this, [this](bool floating) {
            if (toolbar) toolbar->setRibbonFloating(floating);
        });
        connect(settingsPanel, &SettingsPanel::rightBarToggled, this, [this](bool) { applyLeftBarSide(); });
        connect(settingsPanel, &SettingsPanel::leftBarStyleChanged, this, [this](int value) {
            if (leftBar) leftBar->setBarStyle(LeftBar::BarStyle(qBound(0, value, LeftBar::kLastStyle)));
        });
        connect(settingsPanel, &SettingsPanel::leftBarLengthChanged, this, [this](int value) {
            if (leftBar) leftBar->setBarLength(value == 1 ? LeftBar::BarLength::Plate : LeftBar::BarLength::Full);
        });
        connect(settingsPanel, &SettingsPanel::topToolbarWidthChanged, this, [this](int mode, int px) {
            m_barWidthMode = qBound(0, mode, 2);
            m_barWidthPx = qBound(400, px, 2400);
            QSettings().setValue(QStringLiteral("ui/topToolbarWidthMode"), m_barWidthMode);
            QSettings().setValue(QStringLiteral("ui/topToolbarWidthPx"), m_barWidthPx);
            layoutToolbarHolder();
        });
        connect(settingsPanel, &SettingsPanel::leftBarSideChanged, this, [this](int value) {
            const Qt::Edge newSide = (value == 1) ? Qt::RightEdge : Qt::LeftEdge;
            if (!leftBar || leftBar->barSide() == newSide) return;
            QSettings().setValue(QStringLiteral("ui/leftBarSide"), int(newSide));
            leftBar->setBarSide(newSide); // dispara applyLeftBarSide()
        });
        connect(settingsPanel, &SettingsPanel::backupModeChanged, this, [this](int mode) {
            BackupService::Settings s = BackupService::loadSettings();
            s.mode = static_cast<BackupService::Mode>(mode);
            BackupService::saveSettings(s);
            m_backupFailWarnedThisSession = false;
        });
        connect(settingsPanel, &SettingsPanel::backupIntervalMinutesChanged, this, [this](int minutes) {
            BackupService::Settings s = BackupService::loadSettings();
            s.intervalMinutes = minutes;
            BackupService::saveSettings(s);
        });
        connect(settingsPanel, &SettingsPanel::backupFolderChanged, this, [this](const QString& folder) {
            BackupService::Settings s = BackupService::loadSettings();
            s.folder = folder;
            BackupService::saveSettings(s);
        });
        connect(settingsPanel, &SettingsPanel::backupRunNowRequested, this, [this]() {
            if (projectRoot.isEmpty()) return;
            const BackupService::Settings s = BackupService::loadSettings();
            if (s.folder.trimmed().isEmpty()) {
                QMessageBox::information(settingsPanel, tr("Escolha uma pasta"),
                    tr("Escolha primeiro uma pasta de destino para o backup."));
                return;
            }
            startBackup(/*automatic=*/false);
        });
        // Lê preferências globais (não por projeto)
        m_autoNavEnabled = QSettings().value(QStringLiteral("editor/autoNavEnabled"), true).toBool();
    }

    // Atualiza a UI do painel com o estado atual antes de mostrar.
    const QString lang = projectModel ? projectModel->spellLanguageSetting() : QString();
    settingsPanel->setSpellEnabled(!lang.isEmpty());
    if (!lang.isEmpty()) settingsPanel->setSpellLanguage(lang);
    settingsPanel->setDetectionEnabled(detectionEnabled);
    settingsPanel->setAutoNavEnabled(m_autoNavEnabled);
    settingsPanel->setUnifiedGoalEnabled(wordCounter
        ? wordCounter->isUnifiedGoalEnabled()
        : QSettings().value(QStringLiteral("wordCounter/unifiedGoal"), false).toBool());
    settingsPanel->setMaxDocs(QSettings().value(QStringLiteral("docCache/maxDocs"), 6).toInt());
    settingsPanel->setMentionManuscriptsEnabled(
        QSettings().value(QStringLiteral("mention/includeManuscripts"), false).toBool());
    settingsPanel->setShowScenePopupOnHr(projectModel ? projectModel->showScenePopupOnHr() : true);
    settingsPanel->setRomanChapterNumbers(projectModel ? projectModel->romanChapterNumbers() : false);
    // Teto do comprimento de página = altura útil da folha visível. Acima disso a
    // folha seria cortada fora da janela; no máximo, ela bate exatamente na tela.
    settingsPanel->setPageHeightMaximum(availableSheetHeight());
    settingsPanel->setTopToolbarSide(toolbar && toolbar->barSide() == Qt::RightEdge ? 1 : 0);
    if (toolbar) settingsPanel->setTopToolbarStyle(int(toolbar->barStyle()));
    if (toolbar) settingsPanel->setRibbonFloating(toolbar->ribbonFloating());
    settingsPanel->setLeftBarSide(leftBar && leftBar->barSide() == Qt::RightEdge ? 1 : 0);
    if (leftBar) settingsPanel->setLeftBarLook(int(leftBar->barStyle()), int(leftBar->barLength()));
    {
        const BackupService::Settings bs = BackupService::loadSettings();
        settingsPanel->setBackupMode(static_cast<int>(bs.mode));
        settingsPanel->setBackupFolder(bs.folder);
        settingsPanel->setBackupIntervalMinutes(bs.intervalMinutes);
    }
    refreshBackupStatusLabel();

    settingsPanel->show();
    settingsPanel->raise();
    settingsPanel->activateWindow();
}

Exporter::DocStyle MainWindow::exportDocStyle() const
{
    Exporter::DocStyle style;
    style.fontFamily = currentFontFamily;
    style.fontSize = currentFontSize;
    style.lineHeightPercent = currentLineHeight;
    style.firstLineIndent = firstLineIndentEnabled;
    style.spacingBefore = paragraphSpacingBefore;
    style.spacingAfter = paragraphSpacingAfter;
    return style;
}

void MainWindow::runExport(const Exporter::Selection& sel)
{
    Exporter exporter(projectModel, projectRoot, exportDocStyle());
    exporter.setElements(elementsStore);
    QString err;
    bool nothing = false;
    const bool ok = sel.formats.size() > 1 ? exporter.runMany(sel, this, &err, &nothing)
                                           : exporter.run(sel, this, &err, &nothing);
    if (ok) {
        // Toast flutuante de sucesso (mesmo padrão da "Nova cena criada").
        if (editorContainer) {
            auto* toast = new QLabel(tr("Exportado com sucesso"), editorContainer);
            toast->setObjectName(QStringLiteral("sceneToast"));
            toast->setAlignment(Qt::AlignCenter);
            toast->setStyleSheet(Theme::qss(QStringLiteral(
                "QLabel#sceneToast { background: %1; color: %2; border: 1px solid %3;"
                " border-radius: @radius-control; padding: 6px 16px;"
                " font-family: 'Lora','Crimson Text',serif; font-size: 12px; }")
                .arg(Theme::panelBackground(), Theme::textBright(), Theme::panelBorder())));
            toast->adjustSize();
            const QPoint center = editorContainer->rect().center();
            toast->move(center.x() - toast->width() / 2,
                        editorContainer->height() - toast->height() - 32);
            toast->show();
            toast->raise();
            QTimer::singleShot(1800, toast, [toast]() { toast->deleteLater(); });
        }
    } else if (!nothing && !err.isEmpty()) {
        QMessageBox::warning(this, tr("Exportar"), err);
    }
    // Cancelado no diálogo de destino: silêncio.
}

void MainWindow::onExportRequested()
{
    if (!projectModel || !hasProjectLoaded()) return;

    // Garante que o disco reflete as edições atuais antes de ler pra exportar.
    if (projectSaver) projectSaver->saveProject();

    auto* panel = new ExportPanel(projectModel, this);
    panel->setAttribute(Qt::WA_DeleteOnClose);
    // A folha da prévia é montada pelo exportador de verdade, com o estilo de
    // parágrafo do projeto; as palavras vêm do contador do app.
    panel->chapterWords = [this](const QString& id) { return wordCounter ? wordCounter->countChapter(id) : 0; };
    panel->setPreviewSource(projectRoot, exportDocStyle(), elementsStore);
    connect(panel, &ExportPanel::bibleRequested, this, [this](Exporter::Format fmt) {
        Exporter::BibleSources src;
        src.glossary = glossaryStore;
        src.construtor = construtorStore;
        src.territorios = territorioStore;
        src.mapPins = mapPinsStore;

        Exporter exporter(projectModel, projectRoot, exportDocStyle());
        QString err;
        if (exporter.runBible(src, fmt, this, &err)) {
            showEditorToast(tr("Bíblia do universo exportada"));
        } else if (!err.isEmpty()) {
            QMessageBox::warning(this, tr("Exportar"), err);
        }
    });
    connect(panel, &ExportPanel::exportRequested, this, &MainWindow::runExport);
    panel->exec();
}

void MainWindow::onThemePanelRequested()
{
    // O painel pinta as miniaturas numa widget só (sem um preview por tema),
    // então abre na hora — não precisa mais do toast de "Carregando…".
    // As prévias vestem as barras da pessoa (estilo, posição, lado e barra da
    // direita). Se ela mudou isso nas Configurações desde que o painel nasceu,
    // ele é refeito do zero e as prévias saem todas certas de uma vez (antes
    // iam se atualizando aos poucos). Sem mudança, o painel volta como estava:
    // quem fecha e abre pra testar tema continua de onde parou (Pe, 17/11/2026).
    static QString chromeAtBirth;
    const QSettings st;
    const QString chromeNow = QStringLiteral("%1|%2|%3|%4")
        .arg(st.value(QStringLiteral("ui/topToolbarStyle"), 6).toInt())
        .arg(st.value(QStringLiteral("ui/topToolbarRibbonFloating")).toString())
        .arg(st.value(QStringLiteral("ui/topToolbarSide"), int(Qt::TopEdge)).toInt())
        .arg(st.value(QStringLiteral("ui/rightBarEnabled"), true).toBool());
    if (themesPanel && !themesPanel->isVisible() && chromeNow != chromeAtBirth) {
        themesPanel->deleteLater();
        themesPanel = nullptr;
    }
    if (!themesPanel) {
        themesPanel = new ThemesPanel(this); LampChrome::watchFullPanel(themesPanel);
        chromeAtBirth = chromeNow;
    }
    themesPanel->show();
    themesPanel->raise();
    themesPanel->activateWindow();
}

void MainWindow::onThemeChanged()
{
    // Tema cuida só de cores/aparência. Largura/margens são do EditorLayout.
    // Stylesheet global (QMainWindow, QMenu, QScrollBar, TopToolbar, popups
    // de imagem/fonte) é derivada do tema e precisa ser reaplicada.
    if (auto* a = qobject_cast<QApplication*>(QApplication::instance())) {
        a->setStyleSheet(Theme::globalStyleSheet());
        Theme::applyToolTipPalette();
    }

    applyBackgroundFromTheme();

    applyEditorStyle();
    applyPageShadow();

    // Reposiciona painéis flutuantes.
    positionSidePanels();
    positionWordCountPanel();
}

void MainWindow::onEditorLayoutChanged()
{
    applyEditorLayout();
    applyPageShadow();
    positionSidePanels();
    positionWordCountPanel();
}

// TopToolbar e LeftBar mudam de altura/largura quando a escala da UI muda —
// como toolbarHolder é posicionado manualmente (setGeometry, fora de qualquer
// layout do MainWindow), precisa de um reposicionamento explícito aqui em vez
// de confiar no relayout automático do Qt.
void MainWindow::onUiScaleChanged()
{
    if (toolbarHolder) {
        layoutToolbarHolder();
        toolbarHolder->raise();
    }
    updateEditorContainerMargins();
    resizeEditorColumnToViewport();
    positionSidePanels();
    positionWordCountPanel();
    positionExternalScrollBar();
    positionFindBar();
    positionGlobalSearchPanel();
    if (characterSheetPanel && characterSheetPanel->isVisible()) positionCharacterSheet();

    updatePanelInsets();

}

void MainWindow::updateEditorContainerMargins()
{
    if (!editorContainer) return;
    auto* lay = qobject_cast<QHBoxLayout*>(editorContainer->layout());
    if (!lay) return;
    // Sem respiro vertical: a folha começa colada na base/lado da toolbar e
    // vai até o fim da janela. Assim, no comprimento máximo (ou "Tela cheia"),
    // a página bate exatamente nos limites da janela — sem folgas.
    // A LeftBar encosta na borda da janela (pedido do Pe, 09/11). Do outro lado
    // fica o respiro de sempre. Subir até o topo também foi testado e não casou.
    const bool barOnRight = leftBar && leftBar->barSide() == Qt::RightEdge;
    // A RightBar também encosta na borda dela.
    const bool rb = rightBarShown();
    lay->setContentsMargins((barOnRight && !rb) ? 10 : 0, floatingChromeInset(Qt::TopEdge),
                            ((barOnRight || rb) ? 0 : 10) + floatingChromeInset(Qt::RightEdge), 0);
}

bool MainWindow::pageModeEnabled() const
{
    if (m_pageMode < 0) m_pageMode = QSettings().value(QStringLiteral("editor/pageMode"), false).toBool() ? 1 : 0;
    return m_pageMode == 1;
}

void MainWindow::setPageModeEnabled(bool on)
{
    if (pageModeEnabled() == on) return;
    m_pageMode = on ? 1 : 0;
    QSettings().setValue(QStringLiteral("editor/pageMode"), on);
    if (settingsPanel) settingsPanel->setPageModeChecked(on);
    applyEditorLayout();
    applyEditorStyle();
    applyPageShadow();
}

// O QSS global dá "padding: 80px 100px" a todo QTextEdit (Theme.cpp): é o
// respiro de verdade da folha, e numa folha larga fica elegante. Mas ele é fixo
// e não aparece nas Configurações: numa tela pequena a folha encolhe, ele não, e
// o texto virava uma coluninha no meio (560 de folha, 272 de texto). Ele cede
// primeiro, até o texto ter uma largura confortável; a margem que o usuário
// escolheu não é tocada.
int MainWindow::editorSidePadding() const
{
    constexpr int kFullSidePadding = 100;
    constexpr int kComfortableTextWidth = 620;
    constexpr int kQtDocumentMargin = 4;
    constexpr int kMinBreathing = 40; // o texto nunca encosta na borda da folha
    const int margin = EditorLayout::horizontalMargin();
    const int room = EditorLayout::pageWidth() / 2 - margin - kQtDocumentMargin - kComfortableTextWidth / 2;
    return qBound(qMax(0, kMinBreathing - margin), room, kFullSidePadding);
}

QString MainWindow::editorPageCss() const
{
    // Modo de página: o editor fica transparente e pinta só as folhas (com a
    // mesma cor e opacidade), pra mesa aparecer no vão entre uma e outra.
    const bool paged = pageModeEnabled();
    const int side = editorSidePadding();
    QString padding;
    if (paged) {
        // O de cima/baixo sai (senão abre um buraco entre a faixa do título e a
        // 1ª folha, e cada folha seria deslocada) e o dos lados desconta a
        // margem da folha, pro texto ficar no mesmo x nos dois modos:
        // 100 + 4 (margem do Qt) = 28 + 76.
        padding = QStringLiteral(" padding: 0px %1px;").arg(qMax(0, side + 4 - SpellEditor::kPageMargin));
    } else if (side < 100) {
        padding = QStringLiteral(" padding: %1px %2px;").arg(qMax(40, 80 * side / 100)).arg(side);
    }
    // Luz de cabeceira numa folha escura (20/12): a seleção é um véu da tinta clara, e a letra continua
    // a mesma (a seleção cheia da tinta, com letra branca por cima, apagava o que está selecionado)
    // (pela folha do tema, não pela casca: com o painel de temas aberto a casca descansa e a folha fica)
    QString sel = Theme::accentDefault();
    if (Theme::Manager::instance()->current().id == ScriptTheme::kBedsideId
        && QColor(Theme::editorBackground()).lightness() < 128) {
        const QColor ink(Theme::editorTextColor());
        sel = QStringLiteral("rgba(%1,%2,%3,0.26); selection-color: %4").arg(ink.red()).arg(ink.green()).arg(ink.blue()).arg(ink.name());
    }
    return QStringLiteral(
        "QTextEdit { background-color: %1; selection-background-color: %2;%3 }")
        .arg(paged ? QStringLiteral("transparent") : m_editorPageBgCss, sel, padding);
}

void MainWindow::applyEditorLayout()
{
    // O respiro depende da largura da folha. Pelo caminho inteiro, e não só
    // trocando o QSS: repolir o editor zera a cor do texto na paleta (branco), e
    // é o applyEditorStyle que a devolve.
    if (editor && !m_editorPageBgCss.isEmpty() && editor->styleSheet() != editorPageCss())
        applyEditorStyle();
    const int pw = EditorLayout::pageWidth();
    // 0 = automático (preenche viewport). No modo de página a folha tem a
    // altura dela (A4) e a coluna sempre preenche a janela.
    const int ph = pageModeEnabled() ? 0 : EditorLayout::pageHeight();
    const int hm = EditorLayout::horizontalMargin();
    const int vm = EditorLayout::verticalMargin();

    if (editor) {
        editor->setFixedWidth(pw);
        // Margens internas entre a borda da "página" e o texto.
        editor->setPageMargins(hm, vm, hm, vm);
        // Comprimento fixo: a folha vira uma página de altura definida; em
        // "Automático" (0) volta a preencher a viewport.
        if (ph > 0) {
            editor->setFixedHeight(ph);
        } else {
            editor->setMinimumHeight(0);
            editor->setMaximumHeight(QWIDGETSIZE_MAX);
        }
    }
    if (editorColumn) {
        // editorColumn = página + scrollbar externa (fora da folha).
        const int scrollExtra = externalScrollBar
            ? (externalScrollBar->sizeHint().width() + 6 /*spacing*/)
            : 0;
        editorColumn->setFixedWidth(pw + scrollExtra);
    }

    // editorColumn vive dentro de uma QScrollArea (widgetResizable=false), então
    // sua altura precisa ser ajustada manualmente ao tamanho da viewport.
    resizeEditorColumnToViewport();

    // A barra horizontal e centralizada na PAGINA (ver layoutToolbarHolder): se
    // a largura da pagina muda, ela tem que acompanhar. Diferido porque a
    // geometria nova do editor so vale depois que o layout roda.
    QTimer::singleShot(0, this, [this]() { layoutToolbarHolder(); });
}

void MainWindow::resizeEditorColumnToViewport()
{
    if (!editorScroll || !editorColumn) return;
    const int vpH = editorScroll->viewport()->height();
    const int colW = editorColumn->width();
    const int ph = pageModeEnabled() ? 0 : EditorLayout::pageHeight();
    // Comprimento "Automático" (0): a coluna preenche a viewport (folha rola o
    // conteúdo internamente). Comprimento fixo: a coluna usa a altura da folha;
    // o QScrollArea a centraliza verticalmente, e a imagem de fundo aparece em
    // volta. VariationBar agora é popup flutuante (não mais widget de layout),
    // não entra mais nessa conta.
    int colH;
    if (ph > 0) {
        // Folha de altura fixa — mas NUNCA mais alta que a área visível. Um editor
        // mais alto que a viewport rola o documento dentro de um viewport interno
        // maior do que o que aparece na tela; o fim do documento fica renderizado
        // na faixa do editor cortada fora da janela, e o thumb chega ao limite com
        // conteúdo ainda embaixo. Limitar a folha à viewport mantém o scroll
        // interno coerente com o visível.
        const int avail = availableSheetHeight();
        const int effPh = (avail > 0) ? qMin(ph, avail) : ph;
        if (editor) editor->setFixedHeight(effPh);
        // Altura da coluna = folha. Calculada direto (NÃO via sizeHint):
        // acabamos de mudar a altura fixa do editor e o sizeHint do layout ainda
        // não recalculou — leria um valor velho e a coluna ficaria do tamanho
        // errado (folha encolhida e centralizada, com folgas em cima e embaixo).
        // A folha foi limitada a availableSheetHeight(), que ja desconta a
        // faixa; a COLUNA precisa somar as duas de volta.
        colH = effPh + docHeaderExtent();
    } else {
        colH = vpH;
    }
    editorColumn->resize(colW, colH);
}

int MainWindow::availableSheetHeight() const
{
    if (!editorScroll) return 0;
    return qMax(0, editorScroll->viewport()->height() - docHeaderExtent());
}

// Zero quando a faixa nao existe (barra no topo) — e e por isso que o modo
// horizontal nao sente nada dessa conta.
EditorHost::ViewMode MainWindow::headerViewMode() const
{
    if (!editorHost) return EditorHost::ViewMode();
    EditorHost::ViewMode vm = editorHost->scopeViewMode();
    if (!editorHost->isBook() || !editor) return vm;
    // da linha no topo da folha pra trás até a abertura do capítulo dela
    for (QTextBlock b = editor->cursorForPosition(QPoint(2, 2)).block(); b.isValid(); b = b.previous())
        if (BookSeams::isSeam(b)) {
            vm.chapterId = BookSeams::seamChapter(b);
            break;
        }
    return vm;
}

BookSeams::Info MainWindow::bookSeamInfo(const QString& chapterId) const
{
    BookSeams::Info in;
    if (const Chapter* c = projectModel ? projectModel->findChapter(chapterId) : nullptr) {
        in.label = projectModel->chapterDisplayLabel(*c);
        in.kind = projectModel->chapterTypeName(*c);
        // o número como o projeto mostra ("15" ou "XV"), e o valor dele
        if (in.label.size() > in.kind.size() && in.label.startsWith(in.kind)) {
            in.number = in.label.mid(in.kind.size()).trimmed();
            bool ok = false;
            in.numberInt = in.number.toInt(&ok);
            if (!ok) {
                static const QHash<QChar, int> val = { { 'I', 1 }, { 'V', 5 }, { 'X', 10 }, { 'L', 50 },
                                                        { 'C', 100 }, { 'D', 500 }, { 'M', 1000 } };
                int total = 0, prev = 0;
                for (int i = in.number.size() - 1; i >= 0; --i) {
                    const int v = val.value(in.number.at(i).toUpper(), 0);
                    total += v < prev ? -v : v;
                    prev = qMax(prev, v);
                }
                in.numberInt = total;
            }
        }
        in.title = BookSeams::ownTitle(c->title, in.label);
    }
    in.focus = editorHost && editorHost->focusChapterId() == chapterId;
    return in;
}

void MainWindow::showChapterOpeningMenu(const QPoint& globalPos)
{
    QMenu menu(this);
    menu.setToolTipsVisible(true);
    QAction* caption = menu.addAction(tr("Estilo da abertura"));
    caption->setEnabled(false);
    auto* group = new QActionGroup(&menu);
    group->setExclusive(true);
    for (int i = 0; i < BookSeams::kStyleCount; ++i) {
        const auto s = BookSeams::Style(i);
        QAction* a = menu.addAction(BookSeams::styleName(s));
        a->setCheckable(true);
        a->setChecked(BookSeams::style() == s);
        a->setToolTip(BookSeams::styleHint(s));
        group->addAction(a);
        connect(a, &QAction::triggered, this, [s]() { BookSeams::setStyle(s); });
    }
    menu.addSeparator();
    QAction* inHeader = menu.addAction(tr("Usar o nó na faixa de cima"));
    inHeader->setCheckable(true);
    inHeader->setChecked(BookSeams::nodeInHeader());
    inHeader->setToolTip(tr("Desligado, a faixa de cima volta a mostrar só o nome do documento."));
    connect(inHeader, &QAction::toggled, this, [](bool on) { BookSeams::setNodeInHeader(on); });
    menu.exec(globalPos);
}

int MainWindow::docHeaderExtent() const
{
    return (docHeader && !docHeader->isHidden()) ? docHeader->height() : 0;
}

// Posiciona o halo da página por cima das barras. Ver a classe PageGlow.
//
// Só entra em cena nos temas que PEDEM halo (t.pageGlowEnabled). Deduzir isso
// da cor clara da sombra não funciona: 12 temas antigos — Firefly, Halo, Stage,
// Terminal, Radioactive, Oil Lamp... — já usavam sombra clara sem querer brilho
// nenhum, e ganhavam um halo que ninguém pediu. A geometria acompanha a folha
// pelo mesmo mapTo que positionExternalScrollBar já usa.
void MainWindow::positionPageGlow()
{
    if (!editorScroll || !editorColumn) return;

    // A folha de verdade é o pageStack (faixa do título + editor), pai do
    // editor. Medir pela editorColumn errava: ela é mais larga que a folha (o
    // espaço da scrollbar externa) e a folha fica CENTRADA nela, 8 px pra
    // dentro de um lado; na altura, o mesmo com uns 4 px. O halo parava na
    // borda da coluna e sobrava uma faixa escura entre a luz e a página.
    QWidget* page = (editor && editor->parentWidget()) ? editor->parentWidget() : editorColumn;
    QWidget* vp = editorScroll->viewport();
    const QRect sheet = QRect(page->mapTo(vp, QPoint(0, 0)), page->size()).intersected(vp->rect());

    // O vidro dos painéis desfoca a folha junto com o fundo: manda o lugar e a
    // cor dela (mesma conta do halo, logo abaixo) a cada mudança de layout.
    {
        QColor fill = parseColor(Theme::editorBackground());
        fill.setAlpha(qBound(0, Theme::editorOpacity(), 100) * 255 / 100);
        PanelGlass::setPage(sheet.isEmpty() ? QRect() : QRect(vp->mapTo(this, sheet.topLeft()), sheet.size()), fill);
    }
    // Temas Animados: a mesa não repinta em cima da folha e pinta a sombra dela.
    // No modo de página a folha não é um retângulo só: a mesa aparece (e anima)
    // nos vãos entre as folhas, então ela não pode pular a área da coluna.
    if (backgroundWidget)
        backgroundWidget->setSheetRect(sheet.isEmpty() || pageModeEnabled() ? QRect() : QRect(vp->mapTo(this, sheet.topLeft()), sheet.size()));
    syncDeskPages();
    if (m_typist) m_typist->sync();
    if (m_scriptOverlay) m_scriptOverlay->sync();

    const QColor c = parseColor(Theme::pageShadowColor());
    if (!Theme::pageGlowEnabled() || c.alpha() == 0) {
        if (m_pageGlow) m_pageGlow->hide();
        return;
    }

    if (!m_pageGlow) m_pageGlow = new PageGlow(this);
    if (sheet.isEmpty()) { m_pageGlow->hide(); return; }

    const QRect sheetInWindow(vp->mapTo(this, sheet.topLeft()), sheet.size());
    m_pageGlow->setSource(sheetInWindow, c, Theme::pageShadowRadius(),
                          Theme::pageShadowOffset(), Theme::panelRadius());
    m_pageGlow->show();
    m_pageGlow->raise();
}

void MainWindow::syncDeskPages()
{
    if (!backgroundWidget) return;
    if (!pageModeEnabled() || !editor || !editor->isVisible() || !editorScroll) {
        backgroundWidget->setSheetPages({}, QRect());
        return;
    }
    // Faixa onde as folhas aparecem: na altura, o editor recortado pelo que a
    // rolagem de fora mostra (folha escondida não faz sombra); na largura, livre,
    // senão a sombra das laterais (que passa da folha) seria cortada.
    QWidget* vp = editorScroll->viewport();
    const QRect editorInWin(editor->mapTo(this, QPoint(0, 0)), editor->size());
    const QRect vpInWin(vp->mapTo(this, QPoint(0, 0)), vp->size());
    const QRect band = editorInWin.intersected(vpInWin);
    const QRect clip(0, band.top(), width(), band.height());
    QList<QRect> pages;
    const QRect area = QRect(QPoint(0, 0), editor->size());
    for (const QRect& r : editor->paperRects(area))
        pages << r.translated(editorInWin.topLeft());
    backgroundWidget->setSheetPages(pages, clip);
}

// No Mac a sombra da folha é pintada pela mesa (BackgroundWidget), como nos
// temas Animados, e não por um QGraphicsDropShadowEffect na coluna do editor.
// O efeito guarda uma foto da coluna e, no Mac com tela Retina, nem sempre
// percebe o que mudou por dentro: relato da Marley/Lady Oscar (14/11/2026) de
// riscos depois de arrastar a largura do texto ou fechar painéis, e do Enter
// que só aparecia na segunda vez. QENNA_DESK_SHADOW=1 força o caminho no
// Windows, pra conferir.
static bool deskPaintsPageShadow()
{
    // Em todos os sistemas desde 25/11/2026: o QGraphicsDropShadowEffect refazia
    // o desfoque da folha inteira a cada tecla e a cada piscada do cursor (o
    // texto tremia e a digitação arrastava num Pentium T3400 no Linux).
    // QENNA_DESK_SHADOW=0 volta ao efeito antigo, para comparar.
    static const bool legacy = qEnvironmentVariableIsSet("QENNA_DESK_SHADOW")
                               && qEnvironmentVariableIntValue("QENNA_DESK_SHADOW") == 0;
    return !legacy && Theme::pageShadowEnabled();
}

void MainWindow::applyPageShadow()
{
    if (!editorColumn) return;
    positionPageGlow();
    // Nos temas Animados a sombra é pintada pelo BackgroundWidget: o efeito do
    // Qt refaria o desfoque da página inteira a cada quadro da animação.
    const bool animated = !Theme::Manager::instance()->current().animScene.isEmpty();
    const bool desk = deskPaintsPageShadow();
    if (backgroundWidget) backgroundWidget->setPaintsSheetShadow(desk && !animated);
    if (Theme::pageShadowEnabled() && !animated && !desk) {
        auto* effect = qobject_cast<QGraphicsDropShadowEffect*>(editorColumn->graphicsEffect());
        if (!effect) {
            effect = new QGraphicsDropShadowEffect(editorColumn);
            editorColumn->setGraphicsEffect(effect);
        }
        effect->setBlurRadius(Theme::pageShadowRadius());
        effect->setOffset(0, Theme::pageShadowOffset());
        effect->setColor(parseColor(Theme::pageShadowColor()));
    } else {
        editorColumn->setGraphicsEffect(nullptr);
    }
}

void MainWindow::applyBackgroundFromTheme()
{
    if (!editorContainer) return;
    const QString img = Theme::backgroundImage();
    const int mode = Theme::backgroundMode();
    const bool hasImage = !img.isEmpty();
    // Degradê ou grão na mesa também precisam do fundo pintado por baixo de
    // tudo, mesmo sem foto: tratam-se como a imagem daqui pra baixo.
    const bool animated = !Theme::Manager::instance()->current().animScene.isEmpty();
    const bool painted = hasImage || animated || BackgroundOverlay::active(Theme::Manager::instance()->current())
                         || !Theme::deskMaterial().isEmpty()   // mesa de metal
                         || deskPaintsPageShadow(); // a mesa pinta a sombra da folha (Mac)

    if (backgroundWidget) {
        backgroundWidget->setBackground(hasImage ? img : QString(), mode);
        backgroundWidget->setFillColor(QColor(Theme::appBackground()));
        backgroundWidget->setGeometry(rect());
        backgroundWidget->setVisible(painted);
        backgroundWidget->lower();
        backgroundWidget->refreshAnimation();
        backgroundWidget->update();
    }

    // Quando há imagem ou overlay: deixa o container transparente pro fundo
    // aparecer. Sem nenhum dos dois: cor sólida normal (comportamento antigo).
    if (painted) {
        editorContainer->setStyleSheet(
            QStringLiteral("#editorContainer { background: transparent; }"));
    } else {
        editorContainer->setStyleSheet(
            QStringLiteral("#editorContainer { background: %1; }").arg(Theme::appBackground()));
    }
    if (toolbarHolder) {
        // Com a barra translúcida o holder também precisa sair da frente: ele
        // fica entre a TopToolbar e o fundo, e pintaria appBackground opaco
        // justamente onde a transparência deveria mostrar a foto ou o halo.
        const bool holderTransparent = painted || Theme::panelOpacity() < 100;
        toolbarHolder->setStyleSheet(
            QStringLiteral("#topToolbarHolder { background: %1; }")
                .arg(holderTransparent ? QStringLiteral("transparent")
                                       : Theme::appBackground()));
    }

    // a barra de título no tema (a mesma função pinta todas as janelas do app)
    WindowChrome::apply(this);
}

void MainWindow::showEditorToast(const QString& text, int durationMs)
{
    if (!editorContainer) return;
    auto* toast = new QLabel(text, editorContainer);
    toast->setObjectName(QStringLiteral("sceneToast"));
    toast->setAlignment(Qt::AlignCenter);
    toast->setStyleSheet(Theme::qss(QStringLiteral(
        "QLabel#sceneToast { background: %1; color: %2; border: 1px solid %3;"
        " border-radius: @radius-control; padding: 6px 16px;"
        " font-family: 'Lora','Crimson Text',serif; font-size: 12px; }")
        .arg(Theme::panelBackground(), Theme::textBright(), Theme::panelBorder())));
    toast->adjustSize();
    const QPoint center = editorContainer->rect().center();
    toast->move(center.x() - toast->width() / 2,
                editorContainer->height() - toast->height() - 32);
    toast->show();
    toast->raise();
    QTimer::singleShot(durationMs, toast, [toast]() { toast->deleteLater(); });
}

void MainWindow::applySpellLanguageFromModel()
{
    if (!projectModel || !spellChecker) return;
    const QString setting = projectModel->spellLanguageSetting();
    spellChecker->setLanguage(SpellChecker::resolveLanguage(setting));
    if (settingsPanel) {
        settingsPanel->setSpellEnabled(!setting.isEmpty());
        if (!setting.isEmpty()) settingsPanel->setSpellLanguage(setting);
    }
}

void MainWindow::openMarkerPickerForSelection(bool withComment)
{
    if (!editor || !markerPickPopup || !editor->textCursor().hasSelection()) return;
    if (markerHoverPopup) markerHoverPopup->hide();
    markerEditId.clear();

    // Captura o range AGORA — o popup vai ativar e a seleção visual do editor
    // perde efeito quando outro top-level rouba foco. apply usa essas posições.
    QTextCursor cur = editor->textCursor();
    markerPendingStart = cur.selectionStart();
    markerPendingEnd = cur.selectionEnd();

    // Cor inicial: do char format atual da seleção, se já tem marker;
    // senão amarelo padrão. Marker é background (igual marca-texto).
    QColor seed = cur.charFormat().background().color();
    if (!seed.isValid() || seed.alpha() == 0) {
        seed = QColor(QStringLiteral("#FFD54F"));
    }
    markerPickPopup->setMode(withComment ? MarkerPickPopup::WithComment
                                         : MarkerPickPopup::ColorOnly);
    markerPickPopup->setColor(seed);
    markerPickPopup->setComment(QString());
    markerPickPopup->setTask(false);

    // Anchor: retângulo da seleção em coords globais.
    QTextCursor a(editor->document()); a.setPosition(markerPendingStart);
    QTextCursor b(editor->document()); b.setPosition(markerPendingEnd);
    QRect ra = editor->cursorRect(a);
    QRect rb = editor->cursorRect(b);
    QRect bounds = ra.united(rb);
    QPoint topLeft = editor->viewport()->mapToGlobal(bounds.topLeft());
    QPoint bottomRight = editor->viewport()->mapToGlobal(bounds.bottomRight());
    markerPickPopup->showAbove(QRect(topLeft, bottomRight));
}

void MainWindow::openMarkerPickerForEdit(const QString& markerId)
{
    if (!markerStore || !editor || !editorHost || !markerPickPopup) return;
    const MarkerStore::Entry e = markerStore->findById(markerKeyFor(markerStore, editorHost, markerId, -1), markerId);
    if (e.id.isEmpty()) return;

    markerEditId = markerId;
    markerPickPopup->setMode(MarkerPickPopup::WithComment);
    markerPickPopup->setColor(QColor(e.color));
    markerPickPopup->setComment(e.comment);
    markerPickPopup->setTask(e.task);

    // Anchor no range do marker.
    QTextCursor a(editor->document()); a.setPosition(e.start);
    QTextCursor b(editor->document()); b.setPosition(e.end);
    QRect ra = editor->cursorRect(a);
    QRect rb = editor->cursorRect(b);
    QRect bounds = ra.united(rb);
    QPoint topLeft = editor->viewport()->mapToGlobal(bounds.topLeft());
    QPoint bottomRight = editor->viewport()->mapToGlobal(bounds.bottomRight());
    markerPickPopup->showAbove(QRect(topLeft, bottomRight));
}

void MainWindow::applyMarkerFromPicker(const QColor& color, const QString& comment)
{
    if (!markerStore || !editor || !editorHost) return;
    // livro inteiro: o marcador é do capítulo onde o trecho começa
    const QString key = !markerEditId.isEmpty()
        ? markerKeyFor(markerStore, editorHost, markerEditId, -1)
        : (editorHost->isBook() && markerPendingStart >= 0 ? editorHost->keyAt(markerPendingStart) : editorHost->activeKey());
    if (key.isEmpty()) return;

    QString appliedId;

    if (!markerEditId.isEmpty()) {
        markerStore->updateMarker(key, editor->document(), markerEditId, color, comment);
        appliedId = markerEditId;
        markerEditId.clear();
        if (markerPickPopup) markerStore->setTask(key, appliedId, markerPickPopup->isTask());
    } else {
        // Usa range capturado em openMarkerPickerForSelection — não confia na
        // seleção atual do editor (popup ativo pode tê-la perdido).
        int s = markerPendingStart;
        int e = markerPendingEnd;
        markerPendingStart = -1;
        markerPendingEnd = -1;
        if (s < 0 || e <= s) return;
        const int docLen = editor->document()->characterCount();
        s = qBound(0, s, docLen);
        e = qBound(0, e, docLen);
        if (e <= s) return;
        // Usa um cursor "ativo" do editor e devolve com setTextCursor — força
        // o QTextEdit a invalidar a region e repintar com o novo charFormat.
        // QTextCursor(doc) "solto" modifica o documento mas o editor pode não
        // perceber pra repaint imediato.
        QTextCursor cur = editor->textCursor();
        cur.setPosition(s);
        cur.setPosition(e, QTextCursor::KeepAnchor);
        // Em modo cena o documento é a cena isolada (sem <hr>); passa a cena
        // conhecida pelo viewMode pro store não inferir errado.
        const int sceneHint = (editorHost->viewMode().type == EditorHost::SceneDoc)
            ? editorHost->viewMode().sceneIndex : -1;
        appliedId = markerStore->applyMarkerToSelection(key, cur, color, comment, sceneHint);
        if (!appliedId.isEmpty() && markerPickPopup && markerPickPopup->isTask())
            markerStore->setTask(key, appliedId, true);
        // Colapsa no fim do trecho JÁ com o formato de digitação limpo. Se o
        // cursor voltar pro editor com a seleção marcada, o QTextEdit adota o
        // charFormat do último caractere marcado como formato do que vier a
        // ser digitado — e o marker vaza pra todo o texto seguinte. Mantém o
        // resto do formato (negrito/itálico/fonte) intacto.
        cur.setPosition(qMin(e, editor->document()->characterCount() - 1));
        QTextCharFormat typing = cur.charFormat();
        typing.clearProperty(MarkerStore::MarkerIdProperty);
        typing.clearBackground();
        typing.clearForeground();
        cur.setCharFormat(typing);
        editor->setTextCursor(cur);
        editor->viewport()->update();
    }

    // Esconde o hover popup e marca o id atual — assim ele não reaparece
    // grudado em cima do trecho recém-marcado. Só abre quando o user sai e
    // volta com o mouse.
    if (markerHoverPopup) {
        markerHoverPopup->hide();
    }
    if (!appliedId.isEmpty()) {
        markerHoverId = appliedId;
    } else {
        markerHoverId.clear();
    }
}

void MainWindow::removeMarkerFromPicker()
{
    if (!markerStore || !editor || !editorHost) return;
    const QString key = !markerEditId.isEmpty()
        ? markerKeyFor(markerStore, editorHost, markerEditId, -1)
        : (editorHost->isBook() && markerPendingStart >= 0 ? editorHost->keyAt(markerPendingStart) : editorHost->activeKey());
    if (key.isEmpty()) return;

    if (!markerEditId.isEmpty()) {
        // Editando um marcador comentado existente (veio do hover popup) —
        // remoção direta por id, igual ao "Excluir marcador" do hover.
        markerStore->removeMarker(key, editor->document(), markerEditId);
        markerEditId.clear();
    } else {
        // Mesmo range capturado em openMarkerPickerForSelection usado pra
        // aplicar cor — reaproveita pra remover.
        int s = markerPendingStart;
        int e = markerPendingEnd;
        markerPendingStart = -1;
        markerPendingEnd = -1;
        if (s < 0 || e <= s) return;
        const int docLen = editor->document()->characterCount();
        s = qBound(0, s, docLen);
        e = qBound(0, e, docLen);
        if (e <= s) return;
        QTextCursor cur = editor->textCursor();
        cur.setPosition(s);
        cur.setPosition(e, QTextCursor::KeepAnchor);
        markerStore->clearRange(key, cur);
        editor->setTextCursor(cur);
        editor->viewport()->update();
    }

    if (markerHoverPopup) markerHoverPopup->hide();
    markerHoverId.clear();
}

bool MainWindow::markerAtViewportPos(const QPoint& viewportPos, QString& outId,
                                     QRect& outBoundsGlobal) const
{
    if (!editor) return false;
    QTextCursor probe = editor->cursorForPosition(viewportPos);
    const int pos = probe.position();
    QTextBlock block = editor->document()->findBlock(pos);
    if (!block.isValid()) return false;

    for (auto it = block.begin(); !it.atEnd(); ++it) {
        QTextFragment frag = it.fragment();
        if (!frag.isValid()) continue;
        if (pos < frag.position() || pos >= frag.position() + frag.length()) continue;
        const QString id = frag.charFormat().property(MarkerStore::MarkerIdProperty).toString();
        if (id.isEmpty()) return false;

        // Estende pra todos os fragments contíguos com mesmo id no bloco.
        int rangeStart = frag.position();
        int rangeEnd = frag.position() + frag.length();
        for (auto jt = block.begin(); !jt.atEnd(); ++jt) {
            QTextFragment f = jt.fragment();
            if (!f.isValid()) continue;
            if (f.charFormat().property(MarkerStore::MarkerIdProperty).toString() != id) continue;
            rangeStart = qMin(rangeStart, f.position());
            rangeEnd = qMax(rangeEnd, f.position() + f.length());
        }

        QTextCursor a(editor->document()); a.setPosition(rangeStart);
        QTextCursor b(editor->document()); b.setPosition(rangeEnd);
        QRect ra = editor->cursorRect(a);
        QRect rb = editor->cursorRect(b);
        QRect bounds = ra.united(rb);
        QPoint topLeft = editor->viewport()->mapToGlobal(bounds.topLeft());
        QPoint bottomRight = editor->viewport()->mapToGlobal(bounds.bottomRight());
        outBoundsGlobal = QRect(topLeft, bottomRight);
        outId = id;
        return true;
    }
    return false;
}

void MainWindow::closeBondPopup()
{
    if (bondPopup) {
        bondPopup->hide();
        bondPopup->deleteLater();
        bondPopup = nullptr;
    }
}

void MainWindow::closeBondViewPanel()
{
    if (bondViewPanel) {
        bondViewPanel->hide();
        bondViewPanel->deleteLater();
        bondViewPanel = nullptr;
    }
}

namespace {
// Posiciona o popup à direita da gaveta (drawerListPanel), respeitando o
// container central. Espelha o getDrawerSpawn() do Mira 1.
QPoint computeBondSpawnPos(QWidget* container, QWidget* anchor, int popupW, int popupH) {
    if (!container) return QPoint(80, 80);
    int x, y;
    if (anchor) {
        const QPoint right = anchor->mapTo(container, QPoint(anchor->width() + 16, 20));
        x = right.x();
        y = right.y();
    } else {
        x = 80;
        y = 80;
    }
    const int maxX = container->width() - popupW - 10;
    const int maxY = container->height() - popupH - 10;
    if (x > maxX) x = maxX;
    if (y > maxY) y = maxY;
    if (x < 10) x = 10;
    if (y < 10) y = 10;
    return QPoint(x, y);
}
}

void MainWindow::openBondCreatePopup(const QString& drawerKey, const QString& fromItemId,
                                     const QString& toItemId, const QPoint& /*spawnGlobal*/)
{
    if (!projectModel) return;
    const DrawerItem* fromIt = projectModel->findDrawerItem(fromItemId);
    const DrawerItem* toIt = projectModel->findDrawerItem(toItemId);
    if (!fromIt || !toIt) return;

    closeBondPopup();
    closeBondViewPanel();

    CharacterBond seed;
    seed.color = QStringLiteral("#4a9eff");
    bondPopup = new BondPopup(editorContainer, BondPopup::Create,
                              fromIt->title, toIt->title, seed);
    bondPopup->setAttribute(Qt::WA_DeleteOnClose, false);
    const QPoint p = computeBondSpawnPos(editorContainer, drawerListPanel,
                                         bondPopup->width(), bondPopup->minimumHeight());
    bondPopup->move(p);
    bondPopup->show();
    bondPopup->raise();

    connect(bondPopup, &BondPopup::closeRequested, this, &MainWindow::closeBondPopup);
    connect(bondPopup, &BondPopup::confirmed, this,
            [this, drawerKey, fromItemId, toItemId](const QString& type, const QString& desc, const QString& color) {
        projectModel->addCharacterBond(drawerKey, fromItemId, toItemId, type, desc, color);
        closeBondPopup();
    });
}

void MainWindow::openBondViewPanel(const QString& drawerKey, const QString& bondId,
                                   const QPoint& /*spawnGlobal*/)
{
    if (!projectModel) return;
    const CharacterBond* bond = projectModel->findCharacterBond(bondId);
    if (!bond) return;
    const DrawerItem* fromIt = projectModel->findDrawerItem(bond->fromItemId);
    const DrawerItem* toIt = projectModel->findDrawerItem(bond->toItemId);
    if (!fromIt || !toIt) return;

    closeBondViewPanel();
    closeBondPopup();

    bondViewPanel = new BondViewPanel(editorContainer, *bond, fromIt->title, toIt->title);
    const QPoint p = computeBondSpawnPos(editorContainer, drawerListPanel,
                                         bondViewPanel->width(), bondViewPanel->minimumHeight());
    bondViewPanel->move(p);
    bondViewPanel->show();
    bondViewPanel->raise();

    connect(bondViewPanel, &BondViewPanel::closeRequested, this, &MainWindow::closeBondViewPanel);
    connect(bondViewPanel, &BondViewPanel::editRequested, this,
            [this, drawerKey, bondId]() {
        const QPoint dummy(0, 0);
        openBondEditPopup(drawerKey, bondId, dummy);
    });
    connect(bondViewPanel, &BondViewPanel::deleteRequested, this,
            [this, bondId]() {
        const auto ret = QMessageBox::question(this, tr("Excluir vínculo"),
            tr("Excluir este vínculo? Esta ação não pode ser desfeita."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;
        projectModel->removeCharacterBond(bondId);
        closeBondViewPanel();
    });
    connect(bondViewPanel, &BondViewPanel::createDocRequested, this,
            [this, drawerKey, bondId]() {
        createDocFromBond(drawerKey, bondId);
        closeBondViewPanel();
    });
}

void MainWindow::openBondEditPopup(const QString& drawerKey, const QString& bondId,
                                   const QPoint& /*spawnGlobal*/)
{
    if (!projectModel) return;
    const CharacterBond* bond = projectModel->findCharacterBond(bondId);
    if (!bond) return;
    const DrawerItem* fromIt = projectModel->findDrawerItem(bond->fromItemId);
    const DrawerItem* toIt = projectModel->findDrawerItem(bond->toItemId);
    if (!fromIt || !toIt) return;

    closeBondPopup();
    closeBondViewPanel();

    bondPopup = new BondPopup(editorContainer, BondPopup::Edit,
                              fromIt->title, toIt->title, *bond);
    const QPoint p = computeBondSpawnPos(editorContainer, drawerListPanel,
                                         bondPopup->width(), bondPopup->minimumHeight());
    bondPopup->move(p);
    bondPopup->show();
    bondPopup->raise();

    connect(bondPopup, &BondPopup::closeRequested, this, &MainWindow::closeBondPopup);
    connect(bondPopup, &BondPopup::confirmed, this,
            [this, bondId](const QString& type, const QString& desc, const QString& color) {
        projectModel->updateCharacterBond(bondId, type, desc, color);
        closeBondPopup();
    });
    connect(bondPopup, &BondPopup::deleteRequested, this,
            [this, bondId]() {
        const auto ret = QMessageBox::question(this, tr("Excluir vínculo"),
            tr("Excluir este vínculo? Esta ação não pode ser desfeita."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;
        projectModel->removeCharacterBond(bondId);
        closeBondPopup();
    });
    Q_UNUSED(drawerKey);
}

QString MainWindow::currentSceneCharacterNames() const
{
    if (!elementsStore || !editorHost || !projectModel) return QString();

    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    QString docKey;
    if (vm.type == EditorHost::SceneDoc) {
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        if (!ch || vm.sceneIndex < 0 || vm.sceneIndex >= ch->scenes.size()) return QString();
        docKey = ElementsStore::elementDocKeyForScene(vm.manuscriptId, vm.chapterId,
                                                       ch->scenes[vm.sceneIndex].id);
    } else if (vm.type == EditorHost::ChapterDoc) {
        docKey = ElementsStore::elementDocKeyForChapter(vm.manuscriptId, vm.chapterId);
    } else {
        return QString();
    }
    if (docKey.isEmpty()) return QString();

    const QStringList ids = elementsStore->docElementIds(docKey);
    if (ids.isEmpty()) return QString();

    const QList<Element>& all = elementsStore->elements();
    QStringList names;
    for (const QString& id : ids) {
        for (const auto& e : all) {
            if (e.id == id) { names.append(e.name); break; }
        }
    }
    return names.join(QStringLiteral(", "));
}

void MainWindow::refreshLeftBarScene()
{
    if (!leftBar) return;
    if (leftBar->barStyle() != LeftBar::BarStyle::Scene || !elementsStore || !editorHost || !projectModel) {
        leftBar->setSceneElements({}, QString());
        refreshDrawerSceneStrip();
        return;
    }
    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    QString docKey, heading;
    if (vm.type == EditorHost::SceneDoc) {
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        if (ch && vm.sceneIndex >= 0 && vm.sceneIndex < ch->scenes.size()) {
            docKey = ElementsStore::elementDocKeyForScene(vm.manuscriptId, vm.chapterId, ch->scenes[vm.sceneIndex].id);
            heading = tr("Nesta cena");
        }
    } else if (vm.type == EditorHost::ChapterDoc) {
        docKey = ElementsStore::elementDocKeyForChapter(vm.manuscriptId, vm.chapterId);
        heading = tr("Neste capítulo");
    }
    const QStringList ids = docKey.isEmpty() ? QStringList() : elementsStore->docElementIds(docKey);
    leftBar->setSceneElements(ids, heading);
    refreshDrawerSceneStrip();
}

void MainWindow::refreshDrawerSceneStrip()
{
    if (!drawerListPanel || !leftBar) return;
    const QString key = drawerListPanel->currentDrawerKey();
    if (key.isEmpty() || leftBar->barStyle() != LeftBar::BarStyle::Scene) {
        drawerListPanel->setSceneHighlight(QString(), {});
        return;
    }
    drawerListPanel->setSceneHighlight(leftBar->sceneHeading(), leftBar->sceneItems(key));
}

void MainWindow::openAISelectionChat()
{
    if (!editor || !AiGate::enabled()) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString text = raw.trimmed();
    if (text.isEmpty()) return;

    closeAISelectionChat();

    const QString charactersCtx = currentSceneCharacterNames();
    const int selStart = cur.selectionStart();
    const int selEnd = cur.selectionEnd();

    aiSelectionChat = new AISelectionChat(editorContainer, editor, selStart, selEnd,
        text, charactersCtx,
        [this]() { return editor ? editor->toPlainText() : QString(); });
    const QPoint p = computeBondSpawnPos(editorContainer, drawerListPanel,
                                         aiSelectionChat->width(), aiSelectionChat->minimumHeight());
    aiSelectionChat->move(p);
    aiSelectionChat->show();
    aiSelectionChat->raise();

    connect(aiSelectionChat, &AISelectionChat::closeRequested, this, &MainWindow::closeAISelectionChat);
}

void MainWindow::closeAISelectionChat()
{
    if (aiSelectionChat) {
        aiSelectionChat->hide();
        aiSelectionChat->deleteLater();
        aiSelectionChat = nullptr;
    }
}

void MainWindow::createDocFromBond(const QString& drawerKey, const QString& bondId)
{
    if (!projectModel) return;
    const CharacterBond* bond = projectModel->findCharacterBond(bondId);
    if (!bond) return;
    const DrawerItem* fromIt = projectModel->findDrawerItem(bond->fromItemId);
    const DrawerItem* toIt = projectModel->findDrawerItem(bond->toItemId);
    if (!fromIt || !toIt) return;

    const QString suggested = QStringLiteral("%1 ↔ %2").arg(fromIt->title, toIt->title);

    // Dialog próprio: campo de nome + combo de gaveta destino.
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Documento do vínculo"));
    dlg.setModal(true);
    dlg.setMinimumWidth(380);

    auto* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(16, 16, 16, 12);
    root->setSpacing(10);

    auto* nameLab = new QLabel(tr("Nome do documento:"), &dlg);
    root->addWidget(nameLab);
    auto* nameEdit = new QLineEdit(suggested, &dlg);
    nameEdit->selectAll();
    root->addWidget(nameEdit);

    auto* drawerLab = new QLabel(tr("Gaveta de destino:"), &dlg);
    root->addWidget(drawerLab);
    auto* drawerCombo = new QComboBox(&dlg);
    int defaultIdx = 0;
    int i = 0;
    for (const auto& d : projectModel->drawers()) {
        const QString label = d.title.isEmpty() ? tr("(sem nome)") : d.title;
        drawerCombo->addItem(label, d.key);
        if (d.key == drawerKey) defaultIdx = i;
        ++i;
    }
    drawerCombo->setCurrentIndex(defaultIdx);
    root->addWidget(drawerCombo);

    root->addStretch();

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* cancel = new QPushButton(tr("Cancelar"), &dlg);
    auto* ok = new QPushButton(tr("Criar"), &dlg);
    ok->setDefault(true);
    btnRow->addWidget(cancel);
    btnRow->addWidget(ok);
    root->addLayout(btnRow);

    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);

    if (dlg.exec() != QDialog::Accepted) return;
    const QString title = nameEdit->text().trimmed();
    if (title.isEmpty()) return;
    const QString destKey = drawerCombo->currentData().toString();
    if (destKey.isEmpty()) return;

    QString html = QStringLiteral("<h2>%1</h2>").arg(title.toHtmlEscaped());
    if (!bond->type.isEmpty()) {
        html += QStringLiteral("<p><em>%1</em></p>")
            .arg(tr("%1 — %2 de %3").arg(bond->type, fromIt->title, toIt->title).toHtmlEscaped());
    }
    if (!bond->description.isEmpty()) {
        const QStringList paras = bond->description.split(QChar('\n'), Qt::SkipEmptyParts);
        for (const auto& p : paras) {
            html += QStringLiteral("<p>%1</p>").arg(p.toHtmlEscaped());
        }
    } else {
        html += QStringLiteral("<p></p>");
    }

    DrawerItem it;
    it.id = ProjectModel::uid();
    it.title = title;
    it.folderId = QString();
    it.hasInlineHtml = true;
    it.html = html;
    projectModel->addDrawerItem(destKey, it);
}

CharacterSheetPanel* MainWindow::ensureCharacterSheetPanel()
{
    if (!characterSheetPanel) {
        characterSheetPanel = new CharacterSheetPanel(projectModel, elementsStore, editorContainer); LampChrome::watchFullPanel(characterSheetPanel); LampChrome::keepInkFor(characterSheetPanel);
        characterSheetPanel->setTemplatesStore(sheetTemplatesStore);
        characterSheetPanel->setWorldStore(worldStore);   // os artigos do Criador depois da ficha (21/12)
        characterSheetPanel->hide();
        // Duplo clique no nome da ficha: a mesma folha de editar da gaveta.
        connect(characterSheetPanel, &CharacterSheetPanel::editCharacterRequested, this, [this](const QString& itemId) {
            if (!drawerListPanel || !projectModel) return;
            for (const Drawer& d : projectModel->drawers())
                for (const DrawerItem& it : d.items)
                    if (it.id == itemId) { emit drawerListPanel->editItemRequested(d.key, itemId); return; }
        });
        connect(characterSheetPanel, &CharacterSheetPanel::edited, this, [this]() {
            if (projectSaver) projectSaver->saveProject();
            // Reconta a ficha em foco pra o contador acompanhar a edição.
            if (wordCounter && characterSheetPanel && !characterSheetPanel->currentItemId().isEmpty())
                wordCounter->setActiveSheetItem(characterSheetPanel->currentItemId());
        });
    }
    return characterSheetPanel;
}

void MainWindow::showCharacterSheet(const QString& itemId)
{
    // Abrir o overlay antes da janela existir faria o Qt criá-lo como janela
    // top-level. Se ainda não estamos visíveis (ex.: restore no load), adia.
    if (!isVisible()) {
        QTimer::singleShot(0, this, [this, itemId]() { showCharacterSheet(itemId); });
        return;
    }
    auto* panel = ensureCharacterSheetPanel();
    // Conteúdo dos campos na fonte de escrita atual do editor (pegada "documento").
    panel->setContentFont(sizedFont(currentFontFamily, currentFontSize));
    panel->openItem(itemId);
    // O contador passa a refletir a ficha em foco.
    if (wordCounter) wordCounter->setActiveSheetItem(itemId);
    // A ficha não é datilografada: a máquina do Typist sai de cena.
    if (m_typist) m_typist->setSuspended(true);
    // Na Página inteira (tinta) a folha continua viva e acende inteira pra ficha (o tema
    // decide, por app.characterSheet); nos outros temas a frente descansa como sempre.
    if (m_scriptOverlay) {
        const bool keep = LampChrome::ink();
        m_scriptOverlay->setCharacterSheet(keep);
        m_scriptOverlay->setSuspended(!keep);
    }
    // O texto do editor sai de cena: em tema de folha transparente (a Luz) a ficha não tem
    // fundo próprio, e o documento antigo do item aparecia atrás dela como um fantasma.
    if (editor) editor->viewport()->hide();
    positionCharacterSheet();
    panel->show();
    panel->raise();
    // Mantém a navegação acessível por cima da ficha.
    if (leftBar) leftBar->raise();
    if (drawerListPanel && drawerListPanel->isVisible()) drawerListPanel->raise();
    if (manuscriptPanel && manuscriptPanel->isVisible()) manuscriptPanel->raise();
    if (toolbarHolder) toolbarHolder->raise();
    if (externalScrollBar) externalScrollBar->hide();
    // O contador fica no canto, sobre tudo — garante visível e acima da ficha.
    if (wordCountPanel && hasProjectLoaded() && !readModeEnabled) {
        wordCountPanel->show();
        positionWordCountPanel();
        wordCountPanel->raise();
    }
}

void MainWindow::hideCharacterSheet()
{
    if (characterSheetPanel && characterSheetPanel->isVisible())
        characterSheetPanel->hide();
    if (editor) editor->viewport()->show();
    if (m_typist) m_typist->setSuspended(false);
    if (m_scriptOverlay) { m_scriptOverlay->setCharacterSheet(false); m_scriptOverlay->setSuspended(false); }
    // Contador volta ao escopo normal.
    if (wordCounter) wordCounter->setActiveSheetItem(QString());
    // Espelha o hide de showCharacterSheet() — sem isso a barra flutuante
    // ficava escondida pro resto da sessão depois da primeira ficha aberta,
    // mesmo voltando pra capítulo/cena normal (só reaparecia reabrindo o app).
    if (externalScrollBar && !m_scriptHidesScrollbar) {
        externalScrollBar->show();
        positionExternalScrollBar();
    }
}

void MainWindow::positionCharacterSheet()
{
    if (!characterSheetPanel || !editorContainer || !editor || !editorScroll) return;
    // A ficha toma o lugar da página do editor: mesmo x e largura, logo abaixo
    // do DocHeader. Antes ela cobria o vão inteiro entre as chromes com a cor
    // da chrome, e num tema claro parecia uma segunda folha, maior, atrás da
    // ficha e por cima do DocHeader (relato da Marley no Mac, 30/10).
    QWidget* vp = editorScroll->viewport();
    const QRect page = QRect(editor->mapTo(vp, QPoint(0, 0)), editor->size()).intersected(vp->rect());
    if (page.isEmpty()) return;
    const QPoint tl = vp->mapTo(editorContainer, page.topLeft());
    // A barra de rolagem fica fora da folha, como a do editor.
    const int w = qMin(page.width() + characterSheetPanel->scrollBarRoom(),
                       editorContainer->width() - tl.x());
    characterSheetPanel->setGeometry(tl.x(), tl.y(), w, page.height());
}

QString MainWindow::chapterHtmlForEdit(const Chapter* chapter) const
{
    if (!chapter) return QString();
    const QString key = DocCache::chapterKey(chapter->manuscriptId, chapter->id);
    QString html = docCache && docCache->has(key) ? docCache->get(key) : QString();
    if (html.isEmpty() && !projectRoot.isEmpty()) {
        bool ok = false;
        html = ProjectStorage::readChapter(projectRoot, chapter->file, &ok);
    }
    return html;
}

void MainWindow::reloadEditorIfShowingChapter(const QString& chapterId)
{
    if (!editorHost) return;
    const auto vm = editorHost->viewMode();
    if ((vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc)
        && vm.chapterId == chapterId) {
        editorHost->reloadFromCache();
    } else if (editorHost->isBook() && projectModel) {
        // livro inteiro: o capítulo mudou por fora, o livro é remontado
        const Chapter* c = projectModel->findChapter(chapterId);
        if (c && editorHost->showsKey(DocCache::chapterKey(c->manuscriptId, chapterId))) editorHost->reloadFromCache();
    }
}

void MainWindow::reorderSceneWithinChapter(const QString& chapterId, int srcIndex, int targetIndex)
{
    const Chapter* ch = projectModel->findChapter(chapterId);
    if (!ch) return;

    if (editorHost) editorHost->syncEditorToCache();

    const QString key = DocCache::chapterKey(ch->manuscriptId, chapterId);
    QStringList segments = SceneUtils::splitHtmlIntoScenes(chapterHtmlForEdit(ch));
    if (srcIndex < 0 || srcIndex >= segments.size()) return;
    if (targetIndex < 0) targetIndex = 0;
    if (targetIndex > segments.size()) targetIndex = segments.size();
    // Tirar o item antes de inserir desloca em um tudo que vem depois dele.
    if (srcIndex < targetIndex) --targetIndex;
    if (srcIndex == targetIndex) return;
    const QString moved = segments.takeAt(srcIndex);
    segments.insert(targetIndex, moved);
    if (docCache) docCache->set(key, SceneUtils::joinScenesHtml(segments), /*markDirty=*/true);

    // Metadados seguem o texto (mantém títulos/variations).
    QList<Scene> scenes = ch->scenes;
    if (srcIndex < scenes.size()) {
        Scene movedScene = scenes.takeAt(srcIndex);
        const int insertAt = qBound(0, targetIndex, scenes.size());
        scenes.insert(insertAt, movedScene);
        for (int i = 0; i < scenes.size(); ++i) scenes[i].order = i;
        projectModel->updateChapterScenes(chapterId, scenes);
    }

    reloadEditorIfShowingChapter(chapterId);
}

bool MainWindow::moveSceneAcrossChapters(const QString& srcChapterId, int srcIndex,
                                         const QString& dstChapterId, int dstIndex)
{
    if (srcChapterId == dstChapterId) {
        reorderSceneWithinChapter(srcChapterId, srcIndex, dstIndex);
        return true;
    }

    const Chapter* src = projectModel->findChapter(srcChapterId);
    const Chapter* dst = projectModel->findChapter(dstChapterId);
    if (!src || !dst) return false;

    // O editor pode estar com alterações não sincronizadas em qualquer um dos
    // dois capítulos — sincroniza antes de ler o HTML dos dois.
    if (editorHost) editorHost->syncEditorToCache();

    QStringList srcSegments = SceneUtils::splitHtmlIntoScenes(chapterHtmlForEdit(src));
    if (srcIndex < 0 || srcIndex >= srcSegments.size()) return false;
    // Mesma recusa do modelo, checada aqui também: mover o único pedaço
    // deixaria o capítulo de origem sem texto nenhum.
    if (srcSegments.size() <= 1) return false;

    QStringList dstSegments = SceneUtils::splitHtmlIntoScenes(chapterHtmlForEdit(dst));

    // Ordem importa: o modelo é quem decide se o movimento é válido e já
    // normaliza as duas listas de cena (ver moveSceneMetaToChapter). Só depois
    // que ele aceita é que o texto se mexe — assim uma recusa nunca deixa
    // metadado e HTML em estados diferentes.
    if (!projectModel->moveSceneMetaToChapter(srcChapterId, srcIndex, dstChapterId, dstIndex))
        return false;

    const QString movedHtml = srcSegments.takeAt(srcIndex);
    const int insertAt = qBound(0, dstIndex, dstSegments.size());
    dstSegments.insert(insertAt, movedHtml);

    if (docCache) {
        docCache->set(DocCache::chapterKey(src->manuscriptId, srcChapterId),
                      SceneUtils::joinScenesHtml(srcSegments), /*markDirty=*/true);
        docCache->set(DocCache::chapterKey(dst->manuscriptId, dstChapterId),
                      SceneUtils::joinScenesHtml(dstSegments), /*markDirty=*/true);
    }

    reloadEditorIfShowingChapter(srcChapterId);
    reloadEditorIfShowingChapter(dstChapterId);
    return true;
}

OutlinePanel* MainWindow::ensureOutlinePanel()
{
    if (!outlinePanel) {
        outlinePanel = new OutlinePanel(projectModel, this); LampChrome::watchFullPanel(outlinePanel);
        connect(outlinePanel, &OutlinePanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("outline")); });
        PanelGlass::attach(outlinePanel);
        outlinePanel->setWordCounter(wordCounter);
        outlinePanel->setDialogueStore(dialogueStore);
        outlinePanel->setElementsStore(elementsStore);
        outlinePanel->tipsDue = [this](const QString& id) { return toolTipsDue(id); };
        outlinePanel->tipsSeen = [this](const QString& id) { markToolTipsSeen(id); };
        outlinePanel->setDocTextResolver([this](const QString& key) {
            return docTextForLink(key);
        });
        outlinePanel->setDocHtmlResolver([this](const QString& key) -> QString {
            // Mesmas chaves do resolvedor de texto, só que sem converter pra
            // texto puro: o painel de leitura mostra a formatação de verdade.
            if (key.startsWith(QStringLiteral("ch:"))) {
                const Chapter* ch = projectModel->findChapter(key.mid(3));
                return ch ? chapterHtmlForEdit(ch) : QString();
            }
            if (key.startsWith(QStringLiteral("sc:"))) {
                const QString sceneId = key.mid(3);
                for (const Chapter& ch : projectModel->chapters()) {
                    for (int i = 0; i < ch.scenes.size(); ++i) {
                        if (ch.scenes.at(i).id != sceneId) continue;
                        return SceneUtils::getSceneHtml(chapterHtmlForEdit(&ch), i);
                    }
                }
            }
            return QString();
        });
        outlinePanel->setProjectRoot(projectRoot);
        if (editorHost) {
            const auto vm = editorHost->scopeViewMode();
            if (vm.type == EditorHost::SceneDoc || vm.type == EditorHost::ChapterDoc)
                outlinePanel->setEditorLocation(vm.manuscriptId, vm.chapterId,
                                                vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1);
        }

        connect(outlinePanel, &OutlinePanel::closeRequested, this, [this]() {
            leftBar->clearSelection();
        });
        connect(outlinePanel, &OutlinePanel::openRequested, this,
                [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex) {
            EditorHost::ViewMode vm;
            vm.type = sceneIndex >= 0 ? EditorHost::SceneDoc : EditorHost::ChapterDoc;
            vm.manuscriptId = manuscriptId;
            vm.chapterId = chapterId;
            vm.sceneIndex = sceneIndex;
            editorHost->setViewMode(vm);
        });

        connect(outlinePanel, &OutlinePanel::openInRefMenuRequested, this,
                [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex) {
            if (!refMenuPanel) return;
            if (sceneIndex >= 0) refMenuPanel->openForScene(manuscriptId, chapterId, sceneIndex);
            else refMenuPanel->openForChapter(manuscriptId, chapterId);
        });
        connect(outlinePanel, &OutlinePanel::chapterDialoguesRequested, this,
                [this](const QString&, const QString& chapterId) {
            // A aba Diálogos do Pensário já acompanha o capítulo corrente —
            // basta apontar o capítulo e abrir nela, sem tela nova.
            if (!pensarioPanel) return;
            pensarioPanel->openDialoguesForChapter(chapterId);
        });

        // Os mesmos três caminhos que o painel de Manuscritos usa — a regra
        // mora aqui, não na UI, então os dois painéis chamam o mesmo código.
        connect(outlinePanel, &OutlinePanel::reorderChapterRequested, this,
                [this](const QString& chapterId, int targetIndex) {
            projectModel->reorderChapter(chapterId, targetIndex);
        });
        connect(outlinePanel, &OutlinePanel::reorderSceneRequested, this,
                [this](const QString& chapterId, int srcIdx, int targetIdx) {
            reorderSceneWithinChapter(chapterId, srcIdx, targetIdx);
        });
        connect(outlinePanel, &OutlinePanel::moveSceneToChapterRequested, this,
                [this](const QString& srcChapterId, int srcIdx,
                       const QString& dstChapterId, int dstIdx) {
            if (!moveSceneAcrossChapters(srcChapterId, srcIdx, dstChapterId, dstIdx)) {
                QMessageBox::information(this, tr("Mover cena"),
                    tr("Não dá pra mover a única cena de um capítulo. O capítulo ficaria sem texto."));
            }
        });
    }
    return outlinePanel;
}

LousaPanel* MainWindow::ensureLousaPanel()
{
    if (!lousaPanel) {
        lousaPanel = new LousaPanel(this); LampChrome::watchFullPanel(lousaPanel);
        connect(lousaPanel, &LousaPanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("lousa")); });
        connect(lousaPanel, &LousaPanel::closeRequested, this, [this]() {
            leftBar->clearSelection();
        });
        connect(lousaPanel, &LousaPanel::createTimelineEventRequested, this,
                [this](const QString& title, const QString& description) {
            auto* panel = ensureTimelinePanel();
            panel->show();
            panel->raise();
            panel->activateWindow();
            if (leftBar) leftBar->setActiveFixedAction(LeftBar::Timeline);
            panel->promptNewEvent(description, QString(), title, QStringLiteral("lousa"));
        });
        connect(lousaPanel, &LousaPanel::openDocKeyRequested, this, [this](const QString& key) {
            // O card "abrir" leva o documento/capítulo pro editor e
            // traz a janela principal pra frente.
            openDocKeyInEditor(key);
            raise();
            activateWindow();
        });
        lousaPanel->setHtmlProvider([this](const QString& key) -> QString {
            if (docCache && docCache->has(key)) return docCache->get(key);
            if (!projectModel) return QString();
            if (key.startsWith(QStringLiteral("ch:"))) {
                const Chapter* ch = projectModel->findChapter(key.section(QLatin1Char(':'), -1));
                return ch ? chapterHtmlForEdit(ch) : QString();
            }
            if (key.startsWith(QStringLiteral("it:")))
                if (const DrawerItem* it = projectModel->findDrawerItem(key.mid(3)))
                    return it->html;
            return QString();
        });
        lousaPanel->setProjectModel(projectModel);
        lousaPanel->setElementsStore(elementsStore);
        // Dicas da Lousa: viu até o fim ou pulou, não voltam (a Ajuda religa).
        connect(lousaPanel, &LousaPanel::tipsFinished, this, [this](bool) {
            markToolTipsSeen(QStringLiteral("lousa"));
        });
        if (!projectRoot.isEmpty())
            lousaPanel->setProjectRoot(projectRoot);
        // Recentes: post-it novo, e o texto dele quando muda.
        connect(lousaPanel, &LousaPanel::cardCreated, this, [this](const QString& id) {
            if (recentesFeed) recentesFeed->logLousa(id, lousaPanel->activeBoardId(), lousaPanel->cardText(id));
        });
        connect(lousaPanel, &LousaPanel::boardSaved, this, [this]() {
            if (recentesFeed) recentesFeed->refreshLogged(QStringLiteral("lousa"), lousaPanel->activeBoardId(),
                                                          [this](const QString& id) { return lousaPanel->cardText(id); });
        });
    }
    return lousaPanel;
}

TimelinePanel* MainWindow::ensureTimelinePanel()
{
    if (!timelinePanel) {
        timelinePanel = new TimelinePanel(this); LampChrome::watchFullPanel(timelinePanel);
        connect(timelinePanel, &TimelinePanel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("timeline")); });
        connect(timelinePanel, &TimelinePanel::closeRequested, this, [this]() {
            leftBar->clearSelection();
        });
        timelinePanel->setProjectModel(projectModel);
        timelinePanel->setElementsStore(elementsStore);
        timelinePanel->setTerritorioStore(territorioStore);
        timelinePanel->setPresenceProvider(m_presenceProvider);
        timelinePanel->tipsDue = [this](const QString& id) { return toolTipsDue(id); };
        timelinePanel->tipsSeen = [this](const QString& id) { markToolTipsSeen(id); };
        timelinePanel->setDocTextResolver([this](const QString& key) {
            // "full:" = capítulo inteiro, pro resumo pela IA no Preencher
            if (key.startsWith(QStringLiteral("full:"))) return docTextForLink(key.mid(5), 0);
            return docTextForLink(key);
        });
        connect(timelinePanel, &TimelinePanel::openInEditorRequested, this,
                [this](const QString& manuscriptId, const QString& chapterId, int sceneIndex, int textPos) {
            if (!editorHost) return;
            EditorHost::ViewMode vm;
            vm.type = sceneIndex >= 0 ? EditorHost::SceneDoc : EditorHost::ChapterDoc;
            vm.manuscriptId = manuscriptId;
            vm.chapterId = chapterId;
            vm.sceneIndex = sceneIndex;
            editorHost->setViewMode(vm);
            if (textPos >= 0 && editor) {
                QTextCursor cur(editor->document());
                cur.setPosition(qBound(0, textPos, editor->document()->characterCount() - 1));
                editor->setTextCursor(cur);
                editor->ensureCursorVisible();
            }
            raise();
            activateWindow();
            if (editor) editor->setFocus();
        });
        if (editorHost) {
            const auto vm = editorHost->viewMode();
            if (vm.type == EditorHost::SceneDoc || vm.type == EditorHost::ChapterDoc)
                timelinePanel->setEditorLocation(vm.manuscriptId, vm.chapterId,
                                                 vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1);
        }
        if (!projectRoot.isEmpty())
            timelinePanel->setProjectRoot(projectRoot);
        // Recentes: evento novo, e o título dele quando muda (ligado só depois de carregar).
        connect(timelinePanel, &TimelinePanel::eventCreated, this, [this](const QString& id, const QString& title) {
            if (recentesFeed) recentesFeed->logEvent(id, title);
        });
        connect(timelinePanel, &TimelinePanel::saved, this, [this]() {
            if (recentesFeed) recentesFeed->refreshLogged(QStringLiteral("event"), QString(),
                                                          [this](const QString& id) { return timelinePanel->eventTitle(id); });
        });
    }
    return timelinePanel;
}

void MainWindow::syncCriadorSources()
{
    if (!criadorWindow) return;
    WorldCatalog::Sources s;
    s.world = worldStore;
    s.places = territorioStore;
    s.project = projectModel;
    s.elements = elementsStore;
    // Eventos = os da Timeline (fonte única).
    s.events = [this]() {
        QList<WorldCatalog::EventRef> out;
        for (const auto& ev : ensureTimelinePanel()->allEvents()) out.append({ev.id, ev.title, ev.placeId});
        return out;
    };
    // Artigos: o texto do personagem é o documento da gaveta. Mesmo caminho do
    // Explorar do Mapa: o editor descarrega no cache, o cache recebe o texto
    // novo, o editor recarrega se estiver mostrando aquele documento.
    s.cache = docCache;
    s.root = projectRoot;
    s.syncEditor = [this]() { if (editorHost) editorHost->syncEditorToCache(); };
    s.itemEdited = [this](const QString& itemId) {
        if (editorHost) {
            const auto vm = editorHost->viewMode();
            if (vm.type == EditorHost::DrawerDoc && vm.itemId == itemId) editorHost->reloadFromCache();
        }
        if (projectSaver) projectSaver->saveProject();
    };
    s.memories = memoriesStore;
    s.spell = spellChecker;
    // Calendário do mundo: "+ novo evento neste dia" cria o evento na Timeline (fonte única).
    s.createEvent = [this](const QString& marker) { return ensureTimelinePanel()->promptWorldEvent(marker); };
    s.setEventPlace = [this](const QString& eventId, const QString& placeId) { ensureTimelinePanel()->setEventPlace(eventId, placeId); };
    s.saveProject = [this]() { if (projectSaver) projectSaver->saveProject(); };
    s.renamed = [this](const QString& elementId, const QString& oldName, const QString& newName) {
        offerProjectWideRename(elementId, oldName, newName);
    };
    s.presence = m_presenceProvider;
    s.systems = construtorStore;   // Sistemas (04/12): o Construtor mora no Criador 3.0
    criadorWindow->setSources(s);
    criadorWindow->setGalaxyLink(cartoProjectLink());
}

// Sistema (e regra) também abre no Criador de Mundos novo (04/12/2026): a regra pisca na coluna das Regras.
void MainWindow::openCriadorSystem(const QString& systemId, const QString& nodeId)
{
    CriadorWindow* w = ensureCriadorWindow();
    if (rightBar) rightBar->watchPanel(RightBar::Construtor, w);
    w->show();
    w->raise();
    w->activateWindow();
    w->openSystem(systemId, nodeId);
}

// Lugar e artigo de lugar abrem no Criador de Mundos novo.
void MainWindow::openCriadorPlace(const QString& placeId, const QString& nodeId)
{
    CriadorWindow* w = ensureCriadorWindow();
    if (rightBar) rightBar->watchPanel(RightBar::Construtor, w);
    w->show();
    w->raise();
    w->activateWindow();
    w->openPlaceArticle(placeId, nodeId);
}

CriadorWindow* MainWindow::ensureCriadorWindow()
{
    if (!criadorWindow) {
        criadorWindow = new CriadorWindow(WorldCatalog::Sources{}, this); LampChrome::watchFullPanel(criadorWindow);
        connect(criadorWindow, &CriadorWindow::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("criador")); });
        connect(criadorWindow, &CriadorWindow::openCharacterSheetRequested, this,
                [this](const QString& drawerKey, const QString& itemId) {
                    if (refMenuPanel) refMenuPanel->openForDrawer(drawerKey, itemId);
                });
        // Porta pro Mapa (decisão do Pe, 30/11): abre o Explorar já no território.
        connect(criadorWindow, &CriadorWindow::openOnMapRequested, this, [this](const QString& placeId) {
            // Projeto sem mapa nenhum: nem abre o Mapa, o Criador avisa.
            carto::Store maps;
            maps.setProjectRoot(projectRoot);
            maps.loadManifest();
            if (maps.maps().isEmpty()) {
                criadorWindow->flash(tr("Este projeto ainda não tem mapa. Crie um no Mapa e desenhe os territórios pra usar o \"ver no mapa\"."));
                return;
            }
            showCartoPanel();
            QTimer::singleShot(0, this, [this, placeId]() {
                if (cartoPanel) cartoPanel->revealPlace(placeId);   // se não achar, o Mapa avisa
            });
        });
        connect(criadorWindow, &CriadorWindow::newEarthMapRequested, this, [this]() {
            showCartoPanel();
            QTimer::singleShot(0, this, [this]() { if (cartoPanel) cartoPanel->newMapWindow(); });
        });
        // Mesa do cartógrafo: as ferramentas de pintar abrem o Mapa em tela inteira já com elas
        connect(criadorWindow, &CriadorWindow::openMapToolRequested, this, [this](const QString& placeId, const QString& tool) {
            showCartoPanel();
            QTimer::singleShot(0, this, [this, placeId, tool]() {
                if (!cartoPanel) return;
                if (!placeId.isEmpty()) cartoPanel->revealPlace(placeId);
                cartoPanel->useTool(tool);
            });
        });
        syncCriadorSources();
    }
    return criadorWindow;
}

TerritorioWindow* MainWindow::ensureTerritorioWindow()
{
    if (!territorioWindow) {
        territorioWindow = new TerritorioWindow(territorioStore, this); LampChrome::watchFullPanel(territorioWindow);
        territorioWindow->setConstrutorStore(construtorStore);
        territorioWindow->setProjectModel(projectModel);
        territorioWindow->setElementsStore(elementsStore);
        territorioWindow->setPlaceEventsProvider([this](const QString& territorioId) {
            QStringList out;
            for (const auto& ev : ensureTimelinePanel()->eventsForPlace(territorioId))
                out << (ev.title.isEmpty() ? tr("(evento sem título)") : ev.title);
            return out;
        });
        territorioWindow->setPlaceReferenceCleaner([this](const QString& territorioId) {
            ensureTimelinePanel()->clearPlaceReferences(territorioId);
        });
        connect(territorioWindow, &TerritorioWindow::openMentionInEditorRequested,
                this, &MainWindow::openConstrutorMentionInEditor);
        // "Gente daqui": consultar a ficha no Menu de Referência.
        connect(territorioWindow, &TerritorioWindow::openCharacterRequested,
                this, [this](const QString& drawerKey, const QString& itemId) {
                    if (refMenuPanel) refMenuPanel->openForDrawer(drawerKey, itemId);
                });
        // A porta do Qenna Map dentro do Criador de Mundos.
        connect(territorioWindow, &TerritorioWindow::openWorldMapRequested, this, &MainWindow::showCartoPanel);
    }
    return territorioWindow;
}

// Explorar do Mapa: o que o mapa precisa do projeto. Documento de gaveta editado
// por fora segue o mesmo caminho do resto do app: o editor descarrega no cache,
// o cache recebe o texto novo, o editor recarrega se estiver mostrando ele.
void MainWindow::connectCartoProject()
{
    if (cartoPanel) cartoPanel->setProjectLink(cartoProjectLink());
}
carto::ProjectLink MainWindow::cartoProjectLink()
{
    carto::ProjectLink l;
    l.model = projectModel;
    l.elements = elementsStore;
    l.places = territorioStore;
    l.systems = construtorStore;
    l.cache = docCache;
    l.root = projectRoot;
    l.syncEditor = [this]() { if (editorHost) editorHost->syncEditorToCache(); };
    l.itemEdited = [this](const QString& itemId) {
        if (editorHost) {
            const auto vm = editorHost->viewMode();
            if (vm.type == EditorHost::DrawerDoc && vm.itemId == itemId) editorHost->reloadFromCache();
        }
        if (projectSaver) projectSaver->saveProject();
    };
    l.itemReload = [this](const QString& itemId) {
        if (!editorHost) return;
        const auto vm = editorHost->viewMode();
        if (vm.type == EditorHost::DrawerDoc && vm.itemId == itemId) editorHost->reloadFromCache();
    };
    l.openItem = [this](const QString& itemId) {
        if (!editorHost) return;
        EditorHost::ViewMode vm;
        vm.type = EditorHost::DrawerDoc;
        vm.itemId = itemId;
        editorHost->setViewMode(vm);
        raise(); activateWindow();
    };
    l.openPlace = [this](const QString& placeId, const QString& nodeId) { openCriadorPlace(placeId, nodeId); };
    // a folha da Criação Livre usa o mesmo corretor, sinônimos, glossário, leitura em voz alta e fontes
    l.spell = spellChecker;
    l.synonyms = [this](const QString& w) -> QStringList { return editor && editor->synonymProvider() ? editor->synonymProvider()(w) : QStringList(); };
    l.addGlossary = [this](const QString& w, QPoint gp) { if (glossaryAddPopup) glossaryAddPopup->presentAt(gp, w); };
    l.readAloud = [this](QTextDocument* doc, int start, int end, QRect anchor) {
        if (!readAloud || !readAloud->isAvailable() || !doc) return;
        // uma cópia: a folha pode trocar de documento enquanto a voz lê
        delete readAloudExternalDoc;
        readAloudExternalDoc = doc->clone(this);
        readAloudExternal = true;
        QString lang = projectModel ? projectModel->spellLanguage() : QString();
        if (lang.isEmpty()) lang = QStringLiteral("pt_BR");
        readAloud->setLanguageCode(lang);
        if (readAloudPanel) { readAloudPanel->setStatusText(QString()); readAloudPanel->showNear(anchor, Qt::TopEdge); }
        if (end >= 0) readAloud->speakRange(readAloudExternalDoc, start, end);
        else readAloud->speakDocument(readAloudExternalDoc, start);
    };
    l.fonts = [this]() { return availableFontFamilies; };
    l.openSystem = [this](const QString& systemId, const QString& nodeId) { openCriadorSystem(systemId, nodeId); };
    l.save = [this]() { if (projectSaver) projectSaver->saveProject(); };
    l.openHelp = [this](const QString& topic) { if (helpPanel) helpPanel->openTopic(topic); };
    return l;
}

// O Mapa (Qenna Map): a mesma janela pela LeftBar e pelo Criador de Mundos.
void MainWindow::showCartoPanel()
{
    if (!cartoPanel) {
        cartoPanel = new carto::Panel(this); LampChrome::watchFullPanel(cartoPanel);
        connect(cartoPanel, &carto::Panel::tipsRequested, this, [this]() { showPanelTips(QStringLiteral("mapa")); });
        connect(cartoPanel, &carto::Panel::closeRequested, this, [this]() { leftBar->clearSelection(); });
        // Dicas do Mapa (Tutorial Lab 4): na primeira vez que o editor abre com um mundo.
        cartoPanel->tipsDue = [this]() { return toolTipsDue(QStringLiteral("mapa")); };
        connect(cartoPanel, &carto::Panel::tipsFinished, this, [this](bool) { markToolTipsSeen(QStringLiteral("mapa")); });
        if (!projectRoot.isEmpty()) cartoPanel->setProjectRoot(projectRoot);
        connectCartoProject();
    }
    if (cartoPanel->isMinimized()) cartoPanel->showNormal();
    else cartoPanel->show();
    cartoPanel->raise();
    cartoPanel->activateWindow();
    leftBar->setActiveFixedAction(LeftBar::WorldMap);
}

void MainWindow::openReaderPreview(const QString& manuscriptId)
{
    if (!projectModel || !hasProjectLoaded()) return;
    QString msId = manuscriptId;
    if (msId.isEmpty() && editorHost) msId = editorHost->viewMode().manuscriptId;
    if (msId.isEmpty()) {
        for (const Manuscript& ms : projectModel->manuscripts())
            if (!projectModel->orderedChaptersForManuscript(ms.id).isEmpty()) { msId = ms.id; break; }
    }
    if (msId.isEmpty()) {
        showEditorToast(tr("Escreva um capítulo pra ler como e-book"));
        return;
    }
    // Garante que o disco reflete as edições atuais antes de ler.
    if (projectSaver) projectSaver->saveProject();

    // O manuscrito inteiro, como sai no EPUB.
    Exporter::Selection sel;
    sel.format = Exporter::Format::Epub;
    sel.dropCap = QSettings().value(QStringLiteral("ui/exportDropCap"), true).toBool();
    const QList<const Chapter*> chs = projectModel->orderedChaptersForManuscript(msId);
    for (const Chapter* c : chs) sel.chapterIds.insert(c->id);
    QString title = projectModel->manuscriptEffectiveTitle(msId);
    if (title.trimmed().isEmpty()) title = tr("Manuscrito");
    const QString subtitle = chs.size() == 1 ? tr("%1 · 1 capítulo").arg(title)
                                             : tr("%1 · %2 capítulos").arg(title).arg(chs.size());
    auto exporter = std::make_shared<Exporter>(projectModel, projectRoot, exportDocStyle());
    auto* room = new EbookRoom(exporter, sel, subtitle, QStringLiteral("ebook/lastPos/%1").arg(msId), this);
    room->setAttribute(Qt::WA_DeleteOnClose);
    connect(room, &EbookRoom::exportRequested, this, &MainWindow::runExport);
    room->open();
}

QString MainWindow::docTextForLink(const QString& linkKey, int maxWords)
{
    if (!projectModel || linkKey.isEmpty()) return QString();

    // 1. obtém o HTML do alvo (preferindo o DocCache, que tem edições ao vivo)
    QString html;
    if (linkKey.startsWith(QStringLiteral("ch:"))) {
        const QString chId = linkKey.mid(3);
        if (const Chapter* ch = projectModel->findChapter(chId)) {
            const QString key = DocCache::chapterKey(ch->manuscriptId, ch->id);
            if (docCache && docCache->has(key)) html = docCache->get(key);
            else { bool ok = false; html = ProjectStorage::readChapter(projectRoot, ch->file, &ok); if (!ok) html.clear(); }
        }
    } else if (linkKey.startsWith(QStringLiteral("sc:"))) {
        const QString scId = linkKey.mid(3);
        const Chapter* foundCh = nullptr; int idx = -1;
        for (const Chapter& ch : projectModel->chapters()) {
            for (int i = 0; i < ch.scenes.size(); ++i)
                if (ch.scenes[i].id == scId) { foundCh = &ch; idx = i; break; }
            if (foundCh) break;
        }
        if (foundCh && idx >= 0) {
            const QString key = DocCache::chapterKey(foundCh->manuscriptId, foundCh->id);
            QString chHtml = (docCache && docCache->has(key)) ? docCache->get(key) : QString();
            if (chHtml.isEmpty()) { bool ok = false; chHtml = ProjectStorage::readChapter(projectRoot, foundCh->file, &ok); if (!ok) chHtml.clear(); }
            const QStringList segs = SceneUtils::splitHtmlIntoScenes(chHtml);
            if (idx < segs.size()) html = segs[idx];
        }
    } else if (linkKey.startsWith(QStringLiteral("doc:"))) {
        const QString itemId = linkKey.mid(4);
        const QString key = DocCache::itemKey(itemId);
        if (docCache && docCache->has(key)) html = docCache->get(key);
        else if (const DrawerItem* it = projectModel->findDrawerItem(itemId)) {
            if (it->hasInlineHtml) html = it->html;
        }
    }
    if (html.isEmpty()) return QString();

    // 2. HTML → texto puro
    QTextDocument doc;
    doc.setHtml(html);
    const QString text = doc.toPlainText().trimmed();
    if (text.isEmpty()) return QString();

    // 3. limite de ~600 palavras; acima disso, começo + aviso
    if (maxWords <= 0) return text;
    const int kMaxWords = maxWords;
    const QStringList words = text.split(QRegularExpression(QStringLiteral("\\s+")),
                                         Qt::SkipEmptyParts);
    if (words.size() <= kMaxWords) return text;
    return words.mid(0, kMaxWords).join(QChar(' '))
         + QStringLiteral("\n\n[…] (trecho dos primeiros %1 de %2 mil palavras — "
                          "abra o documento original para ler tudo)")
               .arg(kMaxWords).arg(QString::number(words.size() / 1000.0, 'f', 1));
}

static QString suggestNameFromText(const QString& text);

void MainWindow::createTimelineEventFromSelection()
{
    if (!editor || !projectModel || !editorHost) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString text = raw.trimmed();
    if (text.isEmpty()) return;

    // Marcador do contexto: a cena onde está a seleção (se tiver marcador),
    // senão o capítulo. Para gavetas, fica sem marcador.
    QString marker;
    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    if (vm.type == EditorHost::SceneDoc) {
        if (const Scene* sc = projectModel->findScene(vm.chapterId, vm.sceneIndex))
            marker = sc->timeMarker;
        if (marker.isEmpty())
            if (const Chapter* ch = projectModel->findChapter(vm.chapterId))
                marker = ch->timeMarker;
    } else if (vm.type == EditorHost::ChapterDoc) {
        if (const Chapter* ch = projectModel->findChapter(vm.chapterId))
            marker = ch->timeMarker;
    }

    // Jogo rápido: a lista das linhas embaixo do trecho, sem abrir a Timeline e
    // sem tirar o foco do texto. Um clique salva (ver QuickSavePopup).
    auto* panel = ensureTimelinePanel();   // cria escondido, se ainda não existe
    const bool fromText = vm.type == EditorHost::SceneDoc || vm.type == EditorHost::ChapterDoc;
    m_quickKind = QuickKind::Event;
    m_quickEvent = QuickEvent{};
    m_quickEvent.description = text;
    m_quickEvent.marker = marker;
    if (fromText) {
        m_quickEvent.chapterId = vm.chapterId;
        m_quickEvent.sceneIndex = vm.type == EditorHost::SceneDoc ? vm.sceneIndex : -1;
        m_quickEvent.textPos = cur.selectionStart();
        m_quickEvent.paragraph = editor->document()->findBlock(cur.selectionStart()).blockNumber() + 1
            - (editorHost->isBook() ? editor->document()->findBlock(editorHost->scopeStart()).blockNumber() : 0);
    }
    QString sceneLane;
    const auto lanes = panel->quickEventLanes(m_quickEvent.chapterId, m_quickEvent.sceneIndex, &sceneLane);
    QVector<QuickSavePopup::Target> targets;
    m_quickEvent.laneNames.clear();
    for (const auto& L : lanes) {
        targets.append({ L.id, L.name, L.color.name(), QString(), L.id == sceneLane ? tr("da cena") : QString() });
        m_quickEvent.laneNames.insert(L.id, L.name);
    }
    if (targets.isEmpty()) {
        targets.append({ QStringLiteral("story:main"), tr("Narrativa"), QString(), QString(), QString() });
        m_quickEvent.laneNames.insert(QStringLiteral("story:main"), tr("Narrativa"));
    }
    QString footer;
    if (!fromText) footer = tr("sem capítulo: vai pros Soltos");
    else if (marker.isEmpty()) footer = tr("sem data: fica onde a cena está");
    else footer = tr("quando: <b>%1</b> · %2").arg(marker.toHtmlEscaped(),
                     vm.type == EditorHost::SceneDoc ? tr("da cena") : tr("do capítulo"));
    QTextCursor end(editor->document());
    end.setPosition(cur.selectionEnd());
    const QPoint gp = editor->viewport()->mapToGlobal(editor->cursorRect(end).bottomLeft()) + QPoint(0, 6);
    ensureQuickSavePopup()->presentAt(gp, tr("Evento “%1” na linha"), suggestNameFromText(text), targets, footer);
}

void MainWindow::saveSelectionEventTo(const QString& laneId)
{
    if (!timelinePanel) { quickSavePopup->hide(); return; }
    const QuickEvent q = m_quickEvent;
    const QString id = timelinePanel->addEventFromEditor(quickSavePopup->name(), q.description, q.marker,
                                                         q.chapterId, q.sceneIndex, q.textPos, q.paragraph, laneId);
    const QString lane = q.laneNames.value(laneId, tr("Narrativa"));
    const QString msg = q.marker.isEmpty() ? tr("✓ Na Timeline · %1").arg(lane)
                                           : tr("✓ Na Timeline · %1, %2").arg(lane, q.marker);
    quickSavePopup->flash(msg, tr("ver"), [this, id]() {
        auto* panel = ensureTimelinePanel();
        panel->show();
        panel->raise();
        panel->activateWindow();
        if (leftBar) leftBar->setActiveFixedAction(LeftBar::Timeline);
        panel->revealEvent(id);
    });
}

void MainWindow::addSelectionToMemory()
{
    if (!editor || !projectModel || !editorHost || !memoryAddPopup) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString text = raw.trimmed();
    if (text.isEmpty()) return;

    // Monta a fonte (de onde o trecho veio) + um rótulo legível.
    MemoriesStore::Memory mem;
    mem.text = text;
    QString sourceLabel;
    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    if (vm.type == EditorHost::SceneDoc) {
        mem.sourceType = QStringLiteral("scene");
        mem.chapterId = vm.chapterId;
        mem.sceneIndex = vm.sceneIndex;
        mem.manuscriptId = vm.manuscriptId;
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        const Scene* sc = projectModel->findScene(vm.chapterId, vm.sceneIndex);
        const QString chTitle = ch
            ? (ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title)
            : tr("Capítulo");
        const QString scTitle = (sc && !sc->title.isEmpty())
            ? sc->title : tr("Cena %1").arg(vm.sceneIndex + 1);
        sourceLabel = tr("%1 — %2").arg(chTitle, scTitle);
    } else if (vm.type == EditorHost::ChapterDoc) {
        mem.sourceType = QStringLiteral("chapter");
        mem.chapterId = vm.chapterId;
        mem.manuscriptId = vm.manuscriptId;
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        sourceLabel = ch
            ? (ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title)
            : tr("Capítulo");
    } else if (vm.type == EditorHost::DrawerDoc) {
        mem.sourceType = QStringLiteral("drawer");
        mem.itemId = vm.itemId;
        const DrawerItem* it = projectModel->findDrawerItem(vm.itemId);
        sourceLabel = (it && !it->title.isEmpty()) ? it->title : tr("Documento");
    }
    mem.sourceLabel = sourceLabel;
    m_pendingMemory = mem;

    // Lista de personagens (elementos do tipo "character") pro seletor.
    QVector<QPair<QString, QString>> characters;
    if (elementsStore) {
        for (const Element& el : elementsStore->elements()) {
            if (el.type == QStringLiteral("character"))
                characters.append({ el.id, el.name.isEmpty() ? tr("(sem nome)") : el.name });
        }
    }

    // Posiciona o popup logo abaixo do fim da seleção.
    QTextCursor end(editor->document());
    end.setPosition(cur.selectionEnd());
    const QRect r = editor->cursorRect(end);
    const QPoint gp = editor->viewport()->mapToGlobal(r.bottomLeft()) + QPoint(0, 6);
    memoryAddPopup->presentAt(gp, text, sourceLabel, characters,
                               memoriesStore ? memoriesStore->allTags() : QStringList());
}

void MainWindow::addSelectionToConstrutorMention()
{
    if (!editor || !projectModel || !editorHost || !construtorMentionAddPopup || !construtorStore) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString text = raw.trimmed();
    if (text.isEmpty()) return;

    // Monta a fonte (de onde o trecho veio) + um rótulo legível — mesmo bloco
    // de addSelectionToMemory(), só preenchendo Mention em vez de Memory.
    ConstrutorStore::Mention men;
    men.text = text;
    QString sourceLabel;
    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    if (vm.type == EditorHost::SceneDoc) {
        men.sourceType = QStringLiteral("scene");
        men.chapterId = vm.chapterId;
        men.sceneIndex = vm.sceneIndex;
        men.manuscriptId = vm.manuscriptId;
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        const Scene* sc = projectModel->findScene(vm.chapterId, vm.sceneIndex);
        const QString chTitle = ch
            ? (ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title)
            : tr("Capítulo");
        const QString scTitle = (sc && !sc->title.isEmpty())
            ? sc->title : tr("Cena %1").arg(vm.sceneIndex + 1);
        sourceLabel = tr("%1 — %2").arg(chTitle, scTitle);
    } else if (vm.type == EditorHost::ChapterDoc) {
        men.sourceType = QStringLiteral("chapter");
        men.chapterId = vm.chapterId;
        men.manuscriptId = vm.manuscriptId;
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        sourceLabel = ch
            ? (ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title)
            : tr("Capítulo");
    } else if (vm.type == EditorHost::DrawerDoc) {
        men.sourceType = QStringLiteral("drawer");
        men.itemId = vm.itemId;
        const DrawerItem* it = projectModel->findDrawerItem(vm.itemId);
        sourceLabel = (it && !it->title.isEmpty()) ? it->title : tr("Documento");
    }
    men.sourceLabel = sourceLabel;
    m_pendingMention = men;

    QVector<QPair<QString, QString>> systems;
    for (const auto& sys : construtorStore->systems())
        systems.append({ sys.id, sys.name });

    // Posiciona o popup logo abaixo do fim da seleção.
    QTextCursor end(editor->document());
    end.setPosition(cur.selectionEnd());
    const QRect r = editor->cursorRect(end);
    const QPoint gp = editor->viewport()->mapToGlobal(r.bottomLeft()) + QPoint(0, 6);
    construtorMentionAddPopup->presentAt(gp, text, sourceLabel, systems);
}

void MainWindow::addSelectionToTerritorioMention()
{
    if (!editor || !projectModel || !editorHost || !territorioMentionAddPopup || !territorioStore) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString text = raw.trimmed();
    if (text.isEmpty()) return;

    TerritorioStore::Mention men;
    men.text = text;
    QString sourceLabel;
    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    if (vm.type == EditorHost::SceneDoc) {
        men.sourceType = QStringLiteral("scene");
        men.chapterId = vm.chapterId;
        men.sceneIndex = vm.sceneIndex;
        men.manuscriptId = vm.manuscriptId;
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        const Scene* sc = projectModel->findScene(vm.chapterId, vm.sceneIndex);
        const QString chTitle = ch
            ? (ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title)
            : tr("Capítulo");
        const QString scTitle = (sc && !sc->title.isEmpty())
            ? sc->title : tr("Cena %1").arg(vm.sceneIndex + 1);
        sourceLabel = tr("%1 — %2").arg(chTitle, scTitle);
    } else if (vm.type == EditorHost::ChapterDoc) {
        men.sourceType = QStringLiteral("chapter");
        men.chapterId = vm.chapterId;
        men.manuscriptId = vm.manuscriptId;
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        sourceLabel = ch
            ? (ch->title.isEmpty() ? projectModel->chapterDisplayLabel(*ch) : ch->title)
            : tr("Capítulo");
    } else if (vm.type == EditorHost::DrawerDoc) {
        men.sourceType = QStringLiteral("drawer");
        men.itemId = vm.itemId;
        const DrawerItem* it = projectModel->findDrawerItem(vm.itemId);
        sourceLabel = (it && !it->title.isEmpty()) ? it->title : tr("Documento");
    }
    men.sourceLabel = sourceLabel;
    m_pendingTerritorioMention = men;

    QVector<QPair<QString, QString>> territorios;
    for (const auto& t : territorioStore->territorios())
        territorios.append({ t.id, t.name });

    QTextCursor end(editor->document());
    end.setPosition(cur.selectionEnd());
    const QRect r = editor->cursorRect(end);
    const QPoint gp = editor->viewport()->mapToGlobal(r.bottomLeft()) + QPoint(0, 6);
    territorioMentionAddPopup->presentAt(gp, text, sourceLabel, territorios);
}

void MainWindow::reopenSourceLocation(const QString& sourceType, const QString& chapterId,
                                       int sceneIndex, const QString& manuscriptId,
                                       const QString& itemId, const QString& searchText)
{
    if (!editorHost || !editor) return;

    EditorHost::ViewMode vm;
    if (sourceType == QStringLiteral("scene") && !chapterId.isEmpty()) {
        vm.type = EditorHost::SceneDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
        vm.sceneIndex = sceneIndex;
    } else if (sourceType == QStringLiteral("chapter") && !chapterId.isEmpty()) {
        vm.type = EditorHost::ChapterDoc;
        vm.manuscriptId = manuscriptId;
        vm.chapterId = chapterId;
    } else if (sourceType == QStringLiteral("drawer") && !itemId.isEmpty()) {
        vm.type = EditorHost::DrawerDoc;
        vm.itemId = itemId;
    } else {
        return;
    }
    editorHost->setViewMode(vm);

    // "Ctrl+F" automático: depois do doc carregar, leva o cursor ao início e
    // seleciona o 1º casamento do trecho (1ª linha, até ~60 chars).
    QString query = searchText;
    query.replace(QChar(0x2029), QChar('\n'));
    const QStringList lines = query.split(QChar('\n'), Qt::SkipEmptyParts);
    query = lines.isEmpty() ? query.trimmed() : lines.first().trimmed();
    if (query.size() > 60) query = query.left(60);

    QTimer::singleShot(140, this, [this, query]() {
        if (!editor || query.isEmpty()) return;
        editor->moveCursor(QTextCursor::Start);
        if (editor->find(query))
            editor->ensureCursorVisible();
        editor->setFocus();
    });
}

void MainWindow::openMemoryInEditor(const MemoriesStore::Memory& mem)
{
    reopenSourceLocation(mem.sourceType, mem.chapterId, mem.sceneIndex,
                          mem.manuscriptId, mem.itemId, mem.text);
}

void MainWindow::openConstrutorMentionInEditor(const ConstrutorStore::Mention& mention)
{
    reopenSourceLocation(mention.sourceType, mention.chapterId, mention.sceneIndex,
                          mention.manuscriptId, mention.itemId, mention.text);
}

namespace {

// Espaço duro vira espaço comum, como no toPlainText() que alimenta o scan.
QString dialogueComparable(QString text)
{
    text.replace(QChar::Nbsp, QLatin1Char(' '));
    return text.trimmed();
}

// Acha no documento o trecho exato de uma fala do DialogueStore. O Store não
// guarda posição (ela muda a cada tecla): a identidade da fala é texto + cena
// + ordem entre falas repetidas, e a régua de "parágrafo" é a mesma do
// DialogueDetector::paragraphsOf (quebra também em Shift+Enter, texto aparado).
// Só devolve o trecho quando o documento tem exatamente as cópias que o Store
// conhece: se a mesma frase aparece também como narração, a ordem fica ambígua
// e é melhor não apontar nada. wholeChapter = o documento é o capítulo inteiro,
// então as cópias das outras cenas também contam.
bool locateDialogueRange(const QTextDocument* doc, const DialogueStore::Dialogue& dlg,
                         const QVector<DialogueStore::Dialogue>& all, bool wholeChapter,
                         int* pos, int* len)
{
    const QString wanted = dialogueComparable(dlg.text);
    if (!doc || wanted.isEmpty()) return false;

    int copies = 0, occurrence = 0;
    bool reached = false;
    for (const DialogueStore::Dialogue& d : all) {
        if (d.chapterId != dlg.chapterId || dialogueComparable(d.text) != wanted) continue;
        const bool sameScene = d.sceneIndex == dlg.sceneIndex;
        if (!wholeChapter && !sameScene) continue;
        ++copies;
        if (d.id == dlg.id) { reached = true; continue; }
        if (sameScene ? !reached : d.sceneIndex < dlg.sceneIndex) ++occurrence;
    }
    if (!reached) return false;

    static const QRegularExpression lineBreak(QStringLiteral("[\\n\\x{2028}]"));
    QVector<QPair<int, int>> found;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const QString text = b.text();
        int start = 0;
        while (start <= text.size()) {
            int end = text.indexOf(lineBreak, start);
            if (end < 0) end = text.size();
            int a = start, z = end;
            while (a < z && text.at(a).isSpace()) ++a;
            while (z > a && text.at(z - 1).isSpace()) --z;
            if (z > a && dialogueComparable(text.mid(a, z - a)) == wanted)
                found.append({ b.position() + a, z - a });
            start = end + 1;
        }
    }
    if (found.size() != copies || occurrence >= found.size()) return false;
    *pos = found.at(occurrence).first;
    *len = found.at(occurrence).second;
    return true;
}

// Troca só o miolo que mudou: o começo e o fim iguais ficam intactos, com o
// itálico e o negrito que tiverem. O texto novo herda o formato do caractere
// vizinho, igual a digitar no editor. Um só passo de desfazer.
void replaceKeepingFormat(QTextDocument* doc, int pos, int len, const QString& newText)
{
    QTextCursor cursor(doc);
    cursor.setPosition(pos);
    cursor.setPosition(pos + len, QTextCursor::KeepAnchor);
    const QString oldText = cursor.selectedText();
    if (oldText == newText) return;

    const int shorter = qMin(oldText.size(), newText.size());
    int prefix = 0;
    while (prefix < shorter && oldText.at(prefix) == newText.at(prefix)) ++prefix;
    int suffix = 0;
    while (suffix < shorter - prefix
           && oldText.at(oldText.size() - 1 - suffix) == newText.at(newText.size() - 1 - suffix))
        ++suffix;

    cursor.beginEditBlock();
    cursor.setPosition(pos + prefix);
    cursor.setPosition(pos + len - suffix, QTextCursor::KeepAnchor);
    cursor.insertText(newText.mid(prefix, newText.size() - prefix - suffix));
    cursor.endEditBlock();
}

} // namespace

void MainWindow::openDialogueInEditor(const DialogueStore::Dialogue& dlg)
{
    if (!editorHost || !editor || dlg.chapterId.isEmpty()) return;

    // livro inteiro aberto com o capítulo dentro: rola até ele e procura a fala ali
    if (editorHost->isBook() && editorHost->viewMode().manuscriptId == dlg.manuscriptId
        && editorHost->scrollToChapter(dlg.chapterId, dlg.sceneIndex >= 0 ? dlg.sceneIndex : -1)) {
        QString q = dlg.text;
        q.replace(QChar(0x2029), QChar('\n'));
        const QStringList ls = q.split(QChar('\n'), Qt::SkipEmptyParts);
        q = ls.isEmpty() ? q.trimmed() : ls.first().trimmed();
        if (q.size() > 60) q = q.left(60);
        if (!q.isEmpty() && editor->find(q)) editor->ensureCursorVisible();
        editor->setFocus();
        return;
    }

    EditorHost::ViewMode vm;
    vm.manuscriptId = dlg.manuscriptId;
    vm.chapterId = dlg.chapterId;
    if (dlg.sceneIndex >= 0) {
        vm.type = EditorHost::SceneDoc;
        vm.sceneIndex = dlg.sceneIndex;
    } else {
        vm.type = EditorHost::ChapterDoc;
    }
    editorHost->setViewMode(vm);

    // Reserva: "Ctrl+F" pelo começo da fala, mesma lógica de openMemoryInEditor.
    QString query = dlg.text;
    query.replace(QChar(0x2029), QChar('\n'));
    const QStringList lines = query.split(QChar('\n'), Qt::SkipEmptyParts);
    query = lines.isEmpty() ? query.trimmed() : lines.first().trimmed();
    if (query.size() > 60) query = query.left(60);

    QTimer::singleShot(140, this, [this, dlg, query]() {
        if (!editor || !editorHost) return;
        // Seleciona a fala inteira, e a ocorrência certa quando a frase se
        // repete no capítulo. Usa o registro atual do Store (a cópia do card
        // pode ser de antes da última edição). Se a fala não bate mais com o
        // texto, cai na busca pelo começo dela.
        DialogueStore::Dialogue current = dlg;
        if (dialogueStore)
            for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
                if (d.id == dlg.id) { current = d; break; }
        const EditorHost::ViewMode shown = editorHost->viewMode();
        int pos = 0, len = 0;
        const bool sameScope = shown.chapterId == current.chapterId
            && (shown.type == EditorHost::ChapterDoc || shown.sceneIndex == current.sceneIndex);
        if (dialogueStore && sameScope
            && locateDialogueRange(editor->document(), current, dialogueStore->dialogues(),
                                   shown.type == EditorHost::ChapterDoc, &pos, &len)) {
            // Cursor no começo da fala: numa fala longa, é o começo que tem
            // que aparecer na tela.
            QTextCursor cursor(editor->document());
            cursor.setPosition(pos + len);
            cursor.setPosition(pos, QTextCursor::KeepAnchor);
            editor->setTextCursor(cursor);
            editor->ensureCursorVisible();
        } else if (!query.isEmpty()) {
            editor->moveCursor(QTextCursor::Start);
            if (editor->find(query))
                editor->ensureCursorVisible();
        }
        editor->setFocus();
    });
}

void MainWindow::editDialogueFromPensario(const DialogueStore::Dialogue& requested,
                                          const QString& replacement)
{
    if (!editorHost || !docCache || !projectModel || !dialogueStore
        || requested.id.isEmpty() || requested.chapterId.isEmpty()) return;
    // A fala é um parágrafo: quebra de linha colada na caixa vira espaço.
    QString newText = replacement;
    newText.replace(QRegularExpression(QStringLiteral("[\\r\\n\\x{2028}\\x{2029}]+")),
                    QStringLiteral(" "));
    newText = newText.trimmed();
    if (newText.isEmpty()) return;

    // A fala no Pensário pode ter sido mostrada antes de alguém editar o
    // capítulo. Primeiro leva o editor vivo ao cache e reanalisa: o id é
    // preservado pelo casamento texto/semelhança do DialogueStore; se não
    // sobreviveu, recusamos a escrita em vez de trocar uma ocorrência errada. — Mira
    editorHost->syncEditorToCache();
    scanChapterDialogues(requested.chapterId);

    const DialogueStore::Dialogue* current = nullptr;
    for (const DialogueStore::Dialogue& d : dialogueStore->dialogues())
        if (d.id == requested.id) { current = &d; break; }
    if (!current) {
        QMessageBox::information(this, tr("Editar fala"),
            tr("Esta fala mudou ou saiu do texto desde que o Pensário foi aberto. "
               "Atualize a lista e tente de novo."));
        return;
    }
    const DialogueStore::Dialogue dialogue = *current;
    const Chapter* chapter = projectModel->findChapter(dialogue.chapterId);
    if (!chapter) return;

    auto refuseAmbiguous = [this]() {
        QMessageBox::information(this, tr("Editar fala"),
            tr("Não foi possível localizar esta fala com segurança no texto de origem. "
               "Ela não foi alterada; abra o texto para conferir a ocorrência."));
    };

    // Capítulo (ou essa mesma cena) aberto no editor: a troca acontece no
    // documento vivo. Entra no Ctrl+Z como uma edição qualquer, e nada é
    // recarregado — cursor, rolagem e histórico de desfazer ficam onde estavam.
    const EditorHost::ViewMode vm = editorHost->viewMode();
    const bool liveChapter = vm.type == EditorHost::ChapterDoc && vm.chapterId == chapter->id;
    const bool liveScene = vm.type == EditorHost::SceneDoc && vm.chapterId == chapter->id
                        && vm.sceneIndex == dialogue.sceneIndex;
    if (editor && (liveChapter || liveScene)) {
        int pos = 0, len = 0;
        if (!locateDialogueRange(editor->document(), dialogue, dialogueStore->dialogues(),
                                 liveChapter, &pos, &len)) {
            refuseAmbiguous();
            return;
        }
        replaceKeepingFormat(editor->document(), pos, len, newText);
        editorHost->syncEditorToCache();
        scanChapterDialogues(chapter->id);
        return;
    }

    // Fora do editor: a troca vai direto no HTML do cache. Se outra cena desse
    // capítulo está aberta, ela não precisa recarregar — o sync dela regrava só
    // a própria cena por cima do cache já alterado.
    const QString fullHtml = chapterHtmlForEdit(chapter);
    if (fullHtml.isEmpty()) {
        QMessageBox::warning(this, tr("Editar fala"),
            tr("Não foi possível abrir o texto de origem desta fala. Nada foi alterado."));
        return;
    }

    QString scopeHtml = fullHtml;
    if (dialogue.sceneIndex >= 0)
        scopeHtml = SceneUtils::getSceneHtml(fullHtml, dialogue.sceneIndex);
    QTextDocument source;
    // Mesma fonte-padrão do editor: o HTML sai igual ao que o editor gravaria,
    // sem a fonte da interface entrar no <body> do capítulo.
    if (editor) source.setDefaultFont(editor->document()->defaultFont());
    source.setHtml(scopeHtml);

    int pos = 0, len = 0;
    if (!locateDialogueRange(&source, dialogue, dialogueStore->dialogues(),
                             /*wholeChapter=*/false, &pos, &len)) {
        refuseAmbiguous();
        return;
    }
    replaceKeepingFormat(&source, pos, len, newText);

    QString newHtml = source.toHtml();
    if (dialogue.sceneIndex >= 0)
        newHtml = SceneUtils::replaceSceneHtml(fullHtml, dialogue.sceneIndex, newHtml);
    const QString key = DocCache::chapterKey(chapter->manuscriptId, chapter->id);
    docCache->set(key, newHtml, /*markDirty=*/true);
    // livro inteiro com esse capítulo dentro: remonta, senão o livro regravaria a fala velha
    if (editorHost->isBook() && editorHost->showsKey(key)) editorHost->reloadFromCache();
    scanChapterDialogues(chapter->id);
}

EditorHost::ViewMode MainWindow::viewModeForDocKey(const QString& docKey) const
{
    EditorHost::ViewMode vm;
    if (!projectModel || docKey.isEmpty()) return vm;

    for (const Chapter& ch : projectModel->chapters()) {
        if (DocCache::chapterKey(ch.manuscriptId, ch.id) == docKey) {
            vm.type = EditorHost::ChapterDoc;
            vm.manuscriptId = ch.manuscriptId;
            vm.chapterId = ch.id;
            return vm;
        }
    }
    for (const Drawer& d : projectModel->drawers()) {
        for (const DrawerItem& it : d.items) {
            if (DocCache::itemKey(it.id) == docKey) {
                vm.type = EditorHost::DrawerDoc;
                vm.itemId = it.id;
                return vm;
            }
        }
    }
    for (const Manuscript& ms : projectModel->manuscripts()) {
        if (QStringLiteral("ms:%1").arg(ms.id) == docKey) {
            vm.type = EditorHost::ManuscriptDoc;
            vm.manuscriptId = ms.id;
            return vm;
        }
        if (QStringLiteral("book:%1").arg(ms.id) == docKey) {   // o livro inteiro
            vm.type = EditorHost::BookDoc;
            vm.manuscriptId = ms.id;
            return vm;
        }
    }
    return vm; // Disabled — docKey órfão (doc removido)
}

void MainWindow::openMarkerInEditor(const QString& docKey, int start, int end, const QString& text)
{
    if (!editorHost || !editor) return;
    EditorHost::ViewMode vm = viewModeForDocKey(docKey);
    if (vm.type == EditorHost::Disabled) return;
    editorHost->setViewMode(vm);

    QString query = text;
    query.replace(QChar(0x2029), QChar(' '));
    query = query.trimmed();
    if (query.size() > 60) query = query.left(60);

    // Depois do doc carregar: prioriza busca pelo trecho (robusta a mudança de
    // posição); cai pro intervalo absoluto guardado se o trecho não casar.
    QTimer::singleShot(140, this, [this, query, start, end]() {
        if (!editor) return;
        if (!query.isEmpty()) {
            editor->moveCursor(QTextCursor::Start);
            if (editor->find(query)) {
                editor->ensureCursorVisible();
                editor->setFocus();
                return;
            }
        }
        QTextCursor c = editor->textCursor();
        const int docLen = editor->document()->characterCount();
        const int from = qBound(0, start, qMax(0, docLen - 1));
        const int to = qBound(from, end, qMax(0, docLen - 1));
        c.setPosition(from);
        c.setPosition(to, QTextCursor::KeepAnchor);
        editor->setTextCursor(c);
        editor->ensureCursorVisible();
        editor->setFocus();
    });
}

QString MainWindow::manuscriptCorpusForRanking()
{
    if (!rankCorpusCache.isEmpty()) return rankCorpusCache;
    if (!projectModel) return QString();

    static const QRegularExpression kBreaks(
        QStringLiteral("</p>|</h[1-6]>|<br[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kTags(QStringLiteral("<[^>]*>"));

    QString all;
    const QString msId = projectModel->activeManuscriptId();
    for (const Chapter* ch : projectModel->orderedChaptersForManuscript(msId)) {
        if (!ch) continue;
        QString html;
        const QString key = DocCache::chapterKey(ch->manuscriptId, ch->id);
        if (docCache && docCache->has(key)) {
            html = docCache->get(key);
        } else if (!ch->file.isEmpty()) {
            bool ok = false;
            html = ProjectStorage::readChapter(projectRoot, ch->file, &ok);
            if (!ok) continue;
        }
        if (html.isEmpty()) continue;

        // Fim de parágrafo vira quebra de linha: o ranker mede vizinhança por
        // parágrafo, então perder essa fronteira misturaria assuntos distantes.
        html.replace(kBreaks, QStringLiteral("\n"));
        html.remove(kTags);
        html.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
        html.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
        html.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
        html.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
        html.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
        all += html;
        all += QLatin1Char('\n');
    }

    rankCorpusCache = all;
    return rankCorpusCache;
}

void MainWindow::offerProjectWideRename(const QString& elementId, const QString& oldName,
                                        const QString& newName) {
    if (!projectModel || !elementsStore || projectRoot.isEmpty()) return;

    // O motor lê e grava direto no disco. Sem descarregar editor -> cache ->
    // disco antes, ele varreria conteúdo velho — e o save seguinte desfaria a
    // troca por cima.
    if (editorHost) editorHost->syncEditorToCache();
    triggerManualSave();

    RenameService svc(projectModel, elementsStore, projectRoot);
    svc.setDialogueStore(dialogueStore);
    svc.setMemoriesStore(memoriesStore);
    svc.setGanchoStore(ganchoStore);
    svc.setMapPinsStore(mapPinsStore);
    svc.setConstrutorStore(construtorStore);
    svc.setTerritorioStore(territorioStore);
    // A varredura lê todos os capítulos, variações e documentos do disco: em
    // projeto grande ela segura a interface por alguns segundos.
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const RenameService::Plan plan = svc.scan(elementId, oldName, newName);
    QApplication::restoreOverrideCursor();
    if (plan.isEmpty()) return;

    RenameDialog dlg(plan, this);
    if (dlg.exec() != QDialog::Accepted) return;

    // O editor precisa LARGAR o documento antes da troca. Só limpar o DocCache
    // não basta: o texto antigo continua vivo no QTextDocument e volta pro disco
    // no save seguinte. E reabrir depois também não resolve sozinho, porque
    // openDocKeyInEditor() chama setViewMode() com o mesmo modo que já está
    // ativo — o que não recarrega nada. Sintoma real disso: de 13 capítulos,
    // exatamente o que estava aberto ficava com o nome velho.
    const QString reopenKey = editorHost ? editorHost->activeKey() : QString();
    if (editorHost) editorHost->disable();

    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = svc.apply(dlg.resultPlan(), &error);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        if (!reopenKey.isEmpty()) openDocKeyInEditor(reopenKey);
        QMessageBox::warning(this, tr("Renomear"),
                             error.isEmpty() ? tr("Não foi possível renomear.") : error);
        return;
    }

    if (docCache) docCache->clear();
    // Os regexes de detecção são chaveados por nome, não por id — com o nome
    // velho ali dentro a presença continuaria casando com quem não existe mais.
    m_presenceRegexCache.clear();

    if (!reopenKey.isEmpty()) openDocKeyInEditor(reopenKey);
    triggerManualSave();
}

void MainWindow::openDocKeyInEditor(const QString& docKey)
{
    if (!editorHost || docKey.isEmpty()) return;
    EditorHost::ViewMode vm = viewModeForDocKey(docKey);
    if (vm.type == EditorHost::Disabled) return;
    // livro inteiro aberto com esse capítulo dentro: só rola até ele
    if (vm.type == EditorHost::ChapterDoc && editorHost->isBook() && editorHost->showsKey(docKey)
        && editorHost->scrollToChapter(vm.chapterId)) return;
    editorHost->setViewMode(vm);
}

QString MainWindow::currentEditorDocTitle() const
{
    if (!editorHost || !projectModel) return QString();

    const auto vm = editorHost->scopeViewMode();   // livro inteiro: o capítulo do cursor
    if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc) {
        const Chapter* ch = projectModel->findChapter(vm.chapterId);
        return ch ? (ch->title.isEmpty() ? tr("Capítulo sem título") : ch->title) : QString();
    }
    if (vm.type == EditorHost::DrawerDoc) {
        const DrawerItem* item = projectModel->findDrawerItem(vm.itemId);
        return item ? (item->title.isEmpty() ? tr("Documento sem título") : item->title) : QString();
    }
    return QString();
}

void MainWindow::generateImageFromSelection()
{
    if (!editor || !AiGate::enabled()) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    // Texto bruto: Qt usa U+2029 como separador de parágrafo no selectedText().
    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) return;

    // Sem personagem alvo nesse gatilho — geração livre.
    CharacterImageGenDialog dlg(QString(), QString(), this);
    dlg.setInitialDescription(trimmed.left(600));
    dlg.setProjectRoot(projectRoot);
    if (dlg.exec() != QDialog::Accepted) return;

    // Exporta direto pra arquivo em vez de tentar associar a um personagem
    // (exigiria um picker extra sem lugar natural nesse fluxo) — sem crop,
    // o usuário já escolheu o tamanho/proporção que quis no diálogo.
    const QString path = QFileDialog::getSaveFileName(this, tr("Salvar imagem gerada"),
        QString(), tr("PNG (*.png)"));
    if (path.isEmpty()) return;
    dlg.resultImage().save(path, "PNG");
}

// Nome a partir das primeiras palavras de um trecho (limite ~48 chars, máx 8 palavras).
static QString suggestNameFromText(const QString& text)
{
    QString flat = text;
    flat.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    flat = flat.trimmed();
    const QStringList words = flat.split(QChar(' '), Qt::SkipEmptyParts);
    QStringList picked;
    int total = 0;
    for (const QString& w : words) {
        if (picked.size() >= 8) break;
        if (total + w.size() + (picked.isEmpty() ? 0 : 1) > 48) break;
        picked.append(w);
        total += w.size() + (picked.isEmpty() ? 0 : 1);
    }
    QString s = picked.join(QChar(' '));
    if (s.isEmpty()) s = flat.left(48);
    return s;
}

DrawerQuickPopup* MainWindow::ensureDrawerQuickPopup()
{
    if (!drawerQuickPopup) {
        drawerQuickPopup = new DrawerQuickPopup(elementsStore, this);
        connect(drawerQuickPopup, &DrawerQuickPopup::confirmed, this,
                [this](const QString& title, const QString& icon, const QString& color, const QString& type) {
            // com tipo de elemento, herda o ícone canônico do tipo (compat Mira 1)
            QString elementIcon;
            if (!type.isEmpty() && elementsStore)
                if (const ElementType* t = elementsStore->findType(type)) elementIcon = t->icon;
            if (m_drawerQuickKey.isEmpty()) {
                Drawer d;
                d.key = ProjectModel::uid();
                d.title = title;
                d.color = color;
                d.drawerElementType = type;
                d.drawerIcon = icon;
                d.drawerElementIcon = elementIcon;
                projectModel->addDrawer(d);
            } else if (projectModel->findDrawer(m_drawerQuickKey)) {
                projectModel->updateDrawer(m_drawerQuickKey, title, color, icon, type, elementIcon);
            }
        });
    }
    return drawerQuickPopup;
}

QuickSavePopup* MainWindow::ensureQuickSavePopup()
{
    if (!quickSavePopup) {
        quickSavePopup = new QuickSavePopup(editor, this);
        connect(quickSavePopup, &QuickSavePopup::chosen, this, [this](const QString& key) {
            if (m_quickKind == QuickKind::Event) saveSelectionEventTo(key);
            else saveSelectionDocTo(key);
        });
    }
    return quickSavePopup;
}

void MainWindow::createDocFromSelection()
{
    if (!editor || !projectModel) return;
    QTextCursor cur = editor->textCursor();
    if (!cur.hasSelection()) return;

    // Texto bruto: Qt usa U+2029 como separador de parágrafo no selectedText().
    QString raw = cur.selectedText();
    raw.replace(QChar(0x2029), QChar('\n'));
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) return;

    if (projectModel->drawers().isEmpty()) {
        QMessageBox::warning(this, tr("Criar documento"),
            tr("Crie uma gaveta antes de usar este recurso."));
        return;
    }

    const QString suggested = suggestNameFromText(trimmed);

    // HTML a partir do texto selecionado: parágrafos separados por linhas em
    // branco, quebras simples viram <br>.
    QString html;
    {
        const QString normalized = QString(raw).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        const QStringList paras = normalized.split(QRegularExpression(QStringLiteral("\n{2,}")),
                                                   Qt::SkipEmptyParts);
        for (const QString& p : paras) {
            QString chunk = p.trimmed();
            if (chunk.isEmpty()) continue;
            chunk = chunk.toHtmlEscaped();
            chunk.replace(QChar('\n'), QStringLiteral("<br/>"));
            html += QStringLiteral("<p>%1</p>").arg(chunk);
        }
        if (html.isEmpty()) html = QStringLiteral("<p></p>");
    }
    m_quickKind = QuickKind::Doc;
    m_quickSaveHtml = html;

    // Sem folha e sem tirar o foco do texto: uma listinha das gavetas embaixo
    // da seleção. Um clique salva e a pessoa segue escrevendo.
    QVector<QuickSavePopup::Target> targets;
    for (const auto& d : projectModel->drawers())
        targets.append({ d.key, d.title, d.color, !d.drawerIcon.isEmpty() ? d.drawerIcon : d.drawerElementIcon, QString() });
    QTextCursor end(editor->document());
    end.setPosition(cur.selectionEnd());
    const QPoint gp = editor->viewport()->mapToGlobal(editor->cursorRect(end).bottomLeft()) + QPoint(0, 6);
    ensureQuickSavePopup()->presentAt(gp, tr("Salvar “%1” em"), suggested, targets);
}

void MainWindow::saveSelectionDocTo(const QString& destKey)
{
    const Drawer* destDrawer = projectModel ? projectModel->findDrawer(destKey) : nullptr;
    if (!destDrawer) {
        quickSavePopup->hide();
        return;
    }
    const QString drawerTitle = destDrawer->title;
    const QString elemType = destDrawer->drawerElementType;
    const QString title = quickSavePopup->name();
    const QString html = m_quickSaveHtml;
    const bool isVisual = elemType == QStringLiteral("character")
        || elemType == QStringLiteral("setting")
        || elemType == QStringLiteral("object");

    if (isVisual) {
        quickSavePopup->hide();
        // O pôster abre ao lado da gaveta (ou da LeftBar, com a gaveta fechada),
        // sem modal e sem tirar o foco do editor — igual ao "+" da gaveta.
        if (m_elementSheet) m_elementSheet->reject();
        auto* dlg = new ElementCreateDialog(elemType, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->presetTitle(title);
        dlg->hidePageChoice();   // o texto selecionado é a página
        m_elementSheet = dlg;
        connect(dlg, &QDialog::accepted, this, [this, dlg, destKey, elemType, html]() {
            if (!projectModel->findDrawer(destKey)) return;   // a gaveta sumiu enquanto a folha estava aberta
            const QString finalTitle = dlg->title().trimmed();
            if (finalTitle.isEmpty()) return;
            if (!confirmNoDuplicateElementName(this, elementsStore, elemType, finalTitle)) return;
            Element elem;
            elem.name = finalTitle;
            elem.type = elemType;
            elem.icon = elemType == QStringLiteral("character") ? QStringLiteral("user")
                      : elemType == QStringLiteral("setting")   ? QStringLiteral("map")
                      : QStringLiteral("cube");
            elem.role = dlg->role();
            elem.image = dlg->imageDataUrl();
            elem.narrator = dlg->narrator();
            elem.gender = dlg->gender();
            elem.trackMode = dlg->trackMode();
            elem.aliases = dlg->aliases();
            const QString elementId = elementsStore->addElement(elem);

            DrawerItem it;
            it.id = ProjectModel::uid();
            it.title = finalTitle;
            it.folderId = QString();
            it.hasInlineHtml = true;
            it.html = html;
            it.elementType = elemType;
            it.elementId = elementId;
            it.role = elem.role;
            it.tags = dlg->tags();
            projectModel->addDrawerItem(destKey, it);
        });
        QWidget* anchor = (drawerListPanel && drawerListPanel->isVisible()) ? static_cast<QWidget*>(drawerListPanel)
                        : (leftBar && leftBar->isVisible())                 ? static_cast<QWidget*>(leftBar)
                        : nullptr;
        dlg->openBeside(anchor);
        return;
    }

    DrawerItem it;
    it.id = ProjectModel::uid();
    it.title = title;
    it.folderId = QString();
    it.hasInlineHtml = true;
    it.html = html;
    projectModel->addDrawerItem(destKey, it);
    quickSavePopup->flash(tr("✓ Salvo em %1").arg(drawerTitle.isEmpty() ? tr("(sem nome)") : drawerTitle));
}
