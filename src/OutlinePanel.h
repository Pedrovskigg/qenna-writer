#pragma once

#include "OutlineViews.h"

#include <QHash>
#include <QList>
#include <QPair>
#include <QPoint>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>

class QLabel;
class QPushButton;
class QScrollArea;
class QTextBrowser;
class QTimer;
class QToolButton;
class QVariantAnimation;
class ProjectModel;
class WordCounter;
class DialogueStore;
class ElementsStore;

// Outline Mode, "Régua do livro" (Outline Lab, aprovado em 08/12/2026).
//
// Em cima, o livro inteiro numa régua: cada capítulo é um bloco do tamanho das
// palavras dele, cortado nas cenas, na cor do status, com a parte clara sendo
// o diálogo. O capítulo aparece num cartão quando o mouse para no bloco (ideia
// do Pe). Embaixo, só as cenas do capítulo escolhido, numa grade fixa. A
// leitura abre numa gaveta à direita, só quando se clica.
//
// Nenhum dado é próprio daqui: resumo, marcador de tempo, POV e status já
// viviam em Chapter/Scene; palavras vêm do WordCounter, diálogos do
// DialogueStore e quem está em cena do ElementsStore. O resumo é o MESMO campo
// da descrição do evento na Timeline: editar aqui muda lá.
class OutlinePanel final : public QWidget {
    Q_OBJECT
public:
    explicit OutlinePanel(ProjectModel* model, QWidget* parent = nullptr);

    void setWordCounter(WordCounter* counter);
    void setDialogueStore(DialogueStore* store);
    void setElementsStore(ElementsStore* store);

    // Texto puro de um doc, por chave "ch:<chapterId>" / "sc:<sceneId>": é o
    // que dá conteúdo a um cartão sem o usuário ter escrito descrição.
    using DocTextResolver = std::function<QString(const QString&)>;
    void setDocTextResolver(DocTextResolver fn) { m_docTextResolver = std::move(fn); }
    // HTML de um doc, mesmas chaves: alimenta a gaveta de leitura.
    using DocHtmlResolver = std::function<QString(const QString&)>;
    void setDocHtmlResolver(DocHtmlResolver fn) { m_docHtmlResolver = std::move(fn); }
    // Pasta do projeto: a leitura acha as imagens do HTML por caminho relativo.
    void setProjectRoot(const QString& root);

    // Capítulo/cena aberto no editor: selo "✎" na régua e nos cartões, e o
    // capítulo que o Outline mostra ao abrir.
    void setEditorLocation(const QString& manuscriptId, const QString& chapterId, int sceneIndex);

    // Dicas da primeira vez (Tutorial Lab 6, aprovado 08/12/2026): "outline"
    // com capítulos, "outlineEmpty" (um balão só) sem. A MainWindow liga as
    // duas funções nas chaves de onboarding.
    std::function<bool(const QString&)> tipsDue;
    std::function<void(const QString&)> tipsSeen;
    void startTips();
    bool tipsRunning() const;

signals:
    // O "?" do cabeçalho: o passo a passo deste painel (10/12/2026).
    void tipsRequested();
    void closeRequested();
    // sceneIndex < 0 = o capítulo inteiro.
    void openRequested(QString manuscriptId, QString chapterId, int sceneIndex);
    void openInRefMenuRequested(QString manuscriptId, QString chapterId, int sceneIndex);
    void chapterDialoguesRequested(QString manuscriptId, QString chapterId);
    void reorderChapterRequested(QString chapterId, int targetIndex);
    void reorderSceneRequested(QString chapterId, int srcIndex, int targetIndex);
    void moveSceneToChapterRequested(QString srcChapterId, int srcIndex,
                                     QString dstChapterId, int dstIndex);

protected:
    void closeEvent(class QCloseEvent* event) override;
    void showEvent(class QShowEvent* event) override;
    void hideEvent(class QHideEvent* event) override;
    void resizeEvent(class QResizeEvent* event) override;
    void keyPressEvent(class QKeyEvent* event) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private slots:
    void applyTheme();

private:
    void buildUi();
    void rebuild();
    // Agenda uma reconstrução pro próximo giro do event loop, coalescendo
    // várias numa só. Reconstruir na hora seria use-after-free: uma edição
    // chama o modelo, o modelo emite chaptersChanged e a reconstrução
    // destruiria o que disparou a edição com a pilha ainda dentro dele.
    void scheduleRebuild();
    QString activeManuscriptId() const;
    void rebuildManuscriptMenu();

    OutlineCardData buildChapterCard(const class Chapter& chapter, int position, int count, bool plainNumbering) const;
    OutlineCardData buildSceneCard(const class Chapter& chapter, int sceneIndex, bool withSummary) const;
    // Quem aparece no doc, já com cor e foto, do mais presente no livro ao menos.
    QList<Tracks::Character> castForDoc(const QString& docKey) const;
    void rebuildCast(const QString& manuscriptId);
    QString previewText(const QString& linkKey, int words, int maxChars) const;
    mutable QHash<QString, QString> m_previewCache;

    int currentIndex() const;
    void setCurrent(int index, bool closeReading = true);
    void refreshDetail();          // cabeçalho do capítulo + grade

    // Gaveta de leitura.
    void openReading(const QString& chapterId, int sceneIndex);
    void closeReading();
    void setReadingOpen(bool open);
    void loadPreview(const QString& chapterId, int sceneIndex);

    // Cartão do capítulo no mouse.
    void onRulerHover(int index);
    void showHoverCard(int index);
    void hideHoverCard();

    void showCardMenu(const QString& chapterId, int sceneIndex, const QPoint& globalPos);
    void promptRename(const QString& chapterId, int sceneIndex);
    void promptSummary(const QString& chapterId, int sceneIndex);

    ProjectModel* m_model;
    WordCounter* m_wordCounter = nullptr;
    DialogueStore* m_dialogueStore = nullptr;
    ElementsStore* m_elementsStore = nullptr;
    DocTextResolver m_docTextResolver;
    DocHtmlResolver m_docHtmlResolver;
    QString m_projectRoot;

    // --- barra de cima ---
    QWidget* m_top = nullptr;
    QLabel* m_topTitle = nullptr;
    QToolButton* m_msBtn = nullptr;
    QLabel* m_stats = nullptr;
    QToolButton* m_closeBtn = nullptr;

    // --- corpo ---
    QWidget* m_main = nullptr;
    OutlineRuler* m_ruler = nullptr;
    QScrollArea* m_rulerScroll = nullptr;   // a régua rola pro lado quando não cabe
    void fitRulerScroll();
    void revealBlock(int index);
    QScrollArea* m_scroll = nullptr;
    QWidget* m_detail = nullptr;
    QToolButton* m_prevBtn = nullptr;
    QToolButton* m_nextBtn = nullptr;
    QLabel* m_unitLbl = nullptr;
    QPushButton* m_chTitle = nullptr;
    QLabel* m_edTag = nullptr;
    QLabel* m_countLbl = nullptr;
    OutlineSceneGrid* m_grid = nullptr;

    // --- gaveta de leitura ---
    QWidget* m_readHolder = nullptr;
    QWidget* m_reader = nullptr;
    QWidget* m_readHead = nullptr;
    QLabel* m_rUnit = nullptr;
    QLabel* m_rEdTag = nullptr;
    QToolButton* m_rClose = nullptr;
    QLabel* m_rTitle = nullptr;
    OutlineMetaRow* m_rMeta = nullptr;
    QPushButton* m_rOpen = nullptr;
    QPushButton* m_rMore = nullptr;
    QTextBrowser* m_preview = nullptr;
    QVariantAnimation* m_readAnim = nullptr;
    // Largura da leitura: a pessoa arrasta a borda esquerda (a alça) e a
    // escolha fica salva.
    int m_readerW = 400;
    QWidget* m_readGrip = nullptr;
    int m_gripStartX = 0, m_gripStartW = 0;
    bool m_gripDrag = false;
    int clampReaderW(int w) const;

    // --- cartão do mouse ---
    OutlineHoverCard* m_hover = nullptr;
    QTimer* m_hoverShow = nullptr;
    QTimer* m_hoverHide = nullptr;
    int m_hoverPending = -1;
    int m_hoverShown = -1;

    // --- estado ---
    QString m_msId;
    QList<OutlineChapterData> m_chapters;
    QString m_curId;
    QString m_previewChapterId;
    int m_previewSceneIndex = -1;
    QString m_editorMsId, m_editorChapterId;
    int m_editorScene = -1;
    QString m_lastShowEditorCh;    // pra pular pro capítulo do editor só quando ele mudou
    struct CastInfo { Tracks::Character ch; int presence = 0; };
    QHash<QString, CastInfo> m_castInfo;   // id do elemento -> cor/foto/presença
    QHash<QString, QImage> m_avatarCache;
    // Falas somadas numa passada só por reconstrução: (quantas, palavras de
    // fala), por "capítulo|cena" e por capítulo.
    void tallyDialogues();
    QHash<QString, QPair<int, int>> m_dlgScene;
    QHash<QString, QPair<int, int>> m_dlgChapter;

    // Dicas (OutlineTips.cpp)
    void maybeStartTips();
    QRect tipRect(const QList<QWidget*>& ws) const;
    QRect tipRulerBlock(int index) const;   // bloco à vista na faixa (vazio = rolou pra fora)
    QRect tipGridRow(bool firstOnly) const;  // primeira linha de cartões (ou só o 1º)
    QPointer<class OnboardingTour> m_tips;
    int m_tipBlock = -1;
    QRect m_tipHoverRect;           // bloco + cartão, guardado depois do ✓

    bool m_script = false;          // roteiro: a UI fala sequência
    void applyScriptWords();

    bool m_rebuilding = false;
    bool m_rebuildScheduled = false;
};
