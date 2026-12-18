#pragma once

#include <QList>
#include <QMargins>
#include <QPair>
#include <QSet>
#include <QTextCursor>
#include <QTextEdit>
#include <QVector>
#include <functional>

#include "NameAutocorrect.h"

class SpellChecker;
class QContextMenuEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QMimeData;
class QVariantAnimation;

class SpellEditor : public QTextEdit {
    Q_OBJECT
public:
    explicit SpellEditor(QWidget* parent = nullptr);

    void setSpellChecker(SpellChecker* checker);
    SpellChecker* spellChecker() const { return m_checker; }

    // Devolve uma lista CURTA de sinônimos para o submenu rápido do menu de
    // contexto (o gesto do Word: botão direito, Sinônimos, clica, pronto).
    // Injetado de fora pra não amarrar o editor ao dicionário.
    using SynonymProvider = std::function<QStringList(const QString&)>;
    void setSynonymProvider(SynonymProvider fn) { m_synProvider = std::move(fn); }
    SynonymProvider synonymProvider() const { return m_synProvider; }
    // Sem o painel grande de sinônimos (ele mora no editor principal): fica só o submenu rápido.
    void setFullSynonyms(bool on) { m_fullSynonyms = on; }

    // Imagem colada (Ctrl+V) ou arquivo de imagem solto no texto. Quem cuida
    // é a MainWindow (sabe onde fica a pasta do projeto); devolve true se tratou.
    using ImageMimeHandler = std::function<bool(const QMimeData*)>;
    void setImageMimeHandler(ImageMimeHandler fn) { m_imageMimeHandler = std::move(fn); }
    // Tecla que a MainWindow quer tratar antes do editor (Delete com imagem
    // selecionada). Devolve true se consumiu.
    using KeyInterceptor = std::function<bool(QKeyEvent*)>;
    void setKeyInterceptor(KeyInterceptor fn) { m_keyInterceptor = std::move(fn); }

    // Expõe setViewportMargins (protected em QAbstractScrollArea) para a
    // MainWindow ajustar o respiro interno da "página" de escrita.
    // Em roteiro, a margem cresce dos dois lados até sobrar a coluna de 60
    // caracteres da página-padrão (senão o diálogo esparrama na tela larga).
    void setPageMargins(int left, int top, int right, int bottom);
    // Penina Typist: a linha que se escreve fica na altura da máquina.
    // extraTop = respiro a mais em cima (documento curto: o papel ainda está
    // entrando); bottom >= 0 troca o de baixo (a área de texto acaba no rolo).
    void setTypistInset(int extraTop, int bottom);
    // Tema de roteiro (Luz de cabeceira, 18/12): a linha do cursor fica nessa altura do
    // viewport, como no modo máquina de escrever: a rolagem ganha folga em cima e embaixo
    // em vez de a folha encurtar (o texto de baixo continua à vista). -1 = solta.
    void setHoldLine(int viewportY);
    int holdLine() const { return m_holdLineY; }
    void centerHeldLine(bool animate) { typewriterCenter(animate); }
    int typistTop() const { return m_typistTop; }
    int typistBottom() const { return m_typistBottom; }

    // Modo de página (o "Layout de Impressão" do Word): o texto corre em folhas
    // de altura fixa (A4 na largura da página), com um vão entre elas. Quem
    // empurra pra folha seguinte a linha que cruza a borda é o próprio Qt
    // (QTextDocument com pageSize de altura finita); aqui só se pintam as folhas
    // e se estica a rolagem até o pé da última. A margem da folha vai na
    // documentMargin, que o toHtml() não grava (margem no rootFrame faria o
    // capítulo ser salvo embrulhado numa <table>).
    void setPageMode(bool on);
    bool isPageMode() const { return m_pageMode; }
    // Cor da folha (com a opacidade do tema): no modo de página o editor é
    // transparente e pinta só as folhas, pra mesa aparecer nos vãos.
    void setPaperColor(const QColor& c) { m_paperColor = c; viewport()->update(); update(); }
    // Reaplica a geometria das folhas no documento atual (o QTextEdit zera a
    // altura da página a cada resize).
    void applyPageLayout();
    // Folhas visíveis, em coordenadas do editor (inclui as margens em volta do viewport).
    QList<QRect> paperRects(const QRect& area) const;
    int pagePitch() const { return paperHeight() + kPageGap; }
    int paperHeight() const;
    // Quantas folhas o documento ocupa no modo de página: a mesma conta das folhas
    // pintadas (o contador de páginas usa, também num documento montado por fora).
    // pitch 0 = a altura da página do próprio documento.
    static int sheetsIn(const QTextDocument* d, int pitch = 0);
    int sheetCount() const { return sheetsIn(document(), pagePitch()); }
    static constexpr int kPageGap = 28;      // vão entre uma folha e a seguinte
    static constexpr int kPageMargin = 76;   // margem da folha (em cima e dos lados)

    // Modo roteiro: Tab/Shift+Tab ciclam o elemento do bloco atual (Cena/Ação/
    // Personagem/Diálogo/Parênteses/Transição) e Enter avança pro elemento
    // lógico seguinte. Setado pela MainWindow via applyEditorStyle() — só true
    // quando o doc é manuscrito (capítulo/cena) de um projeto tipo roteiro.
    void setScreenplayMode(bool on);
    bool isScreenplayMode() const { return m_screenplayMode; }
    // Nomes (em MAIÚSCULAS) que fazem uma linha de Ação virar Personagem no
    // Enter: elenco do projeto + apelidos. Os já usados no documento contam sozinhos.
    void setScreenplayCues(const QSet<QString>& cues) { m_screenplayCues = cues; }

    // Nomes do projeto (personagens, cenários, objetos e apelidos) pra
    // autocorreção: palavra errada a 1-2 letras de um deles vira o nome quando
    // termina. Ver NameAutocorrect.
    void setAutocorrectNames(const QStringList& names);

    // Desenho por cima do texto, depois da pintura normal (a quebra de cena,
    // ver SceneBreaks). Devolve as áreas desenhadas com o texto do tooltip.
    using OverlayPainter = std::function<QList<QPair<QRect, QString>>(QPainter&, const QRect&)>;
    void setOverlayPainter(OverlayPainter fn) { m_overlay = std::move(fn); }
    // Botão direito: quem devolver true já tratou o clique (a abertura de
    // capítulo do livro inteiro abre o menu do estilo dela) e o menu do texto
    // não aparece.
    void setContextMenuOverride(std::function<bool(const QPoint& pos, const QPoint& globalPos)> fn) { m_contextOverride = std::move(fn); }
    // Roda logo antes da pintura normal (ex.: garantir a paleta que esconde o
    // traço do <hr> do Qt, que troca de tema e folha de estilo podem desfazer).
    void setBeforePaint(std::function<void()> fn) { m_beforePaint = std::move(fn); }
    // Pinta ANTES do texto (o fundo da folha): por cima da cor da página, por
    // baixo das letras. Em coordenadas do editor inteiro: cobre a área de texto
    // e as margens em volta dela, numa peça só.
    void setUnderlayPainter(std::function<void(QPainter&, const QRect&)> fn) { m_underlay = std::move(fn); }
    bool event(QEvent* e) override;

signals:
    // Disparado quando o usuário escolhe "Adicionar ao Glossário..." no menu de
    // contexto. word = texto selecionado (ou WordUnderCursor), pos = global.
    void addToGlossaryRequested(QString word, QPoint globalPos);

    // "Sinônimos" no menu de contexto — abre a lista completa. Só dispara para
    // uma palavra única.
    void synonymsRequested(QString word, QPoint globalPos);

    // Troca direta pelo submenu rápido, sem abrir painel nenhum.
    void synonymChosen(QString replacement);

    // "Ler em voz alta" no menu de contexto. Com seleção, lê só o trecho
    // (start/end em posições de documento); sem seleção, end = -1 e a leitura
    // vai do cursor até o fim.
    void readAloudRequested(int start, int end);

    // Ctrl+clique sobre um link de referência (menção @ ou nome do Codex).
    // href no formato "ref:<drawerKey>:<itemId>".
    void refActivated(QString href);

    // Ctrl pressionado/solto — pede pra realçar/ocultar os links de referência.
    void refHighlightRequested(bool on);

    // Roteiro: o elemento da linha do cursor pode ter mudado sem o cursor
    // andar (Tab, Shift+Tab, "(", Enter na linha vazia) — pro guia do DocHeader.
    void screenplayElementChanged();
    // Roteiro: a pessoa saiu de uma linha (Enter, clique, setas). É a hora de
    // transformar o cabeçalho recém-escrito em cena do Qenna.
    void screenplayLineFinished();
    // Algo foi colado (ou solto) entre from e to: o MainWindow põe a formatação
    // de parágrafo do projeto nesses blocos (o que vem do Word traz recuo zero).
    void pasted(int from, int to);

protected:
    void paintEvent(QPaintEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void insertFromMimeData(const QMimeData* source) override;
    bool canInsertFromMimeData(const QMimeData* source) const override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    // Autocorreção de nomes. A troca acontece depois da tecla que termina a
    // palavra (espaço, pontuação, Enter), num passo de desfazer só dela, e o
    // primeiro Backspace logo em seguida devolve o que foi digitado e ensina a
    // palavra ao dicionário do projeto.
    struct NameFix { int start = -1; QString typed; QString fixed; int cursorAfter = -1; };
    NameFix nameFixBeforeKey(QKeyEvent* event) const;
    void applyNameFix(const NameFix& fix);
    bool revertNameFix(QKeyEvent* event);
    void rebuildAutocorrectNames();
    void pulseRange(int start, int length);
    void handleKey(QKeyEvent* event);

    bool screenplayKeyPress(QKeyEvent* event);
    void onScreenplayCursorMoved();
    void updateScreenplayColumn();
    QSet<QString> screenplayCuesWithDocument() const;

    SpellChecker* m_checker = nullptr;
    SynonymProvider m_synProvider;
    ImageMimeHandler m_imageMimeHandler;
    KeyInterceptor m_keyInterceptor;
    bool m_fullSynonyms = true;
    bool m_screenplayMode = false;
    QSet<QString> m_screenplayCues;
    // Última linha digitada à mão: ao sair dela (Enter, clique, setas) a Cena,
    // o Personagem e a Transição vão pra caixa alta.
    QTextCursor m_typedBlock;
    bool m_uppercasing = false;
    QMargins m_pageMargins;
    int m_typistTop = 0;
    int m_typistBottom = -1;
    bool m_pageMode = false;
    bool m_fixingMargin = false;
    bool m_adjustingRange = false;
    QColor m_paperColor = Qt::white;
    void paintPaper(QPainter& p, const QRect& area);
    void extendScrollToLastPage();
    // Modo máquina de escrever (TypewriterMode): a rolagem vai meia tela além de
    // cada ponta e a linha do cursor é puxada pro meio depois de cada tecla.
    bool typewriterOn() const;
    // A linha presa: a do modo máquina (meio da tela) ou a de um tema de roteiro (setHoldLine).
    bool lineHeld() const { return typewriterOn() || m_holdLineY >= 0; }
    int holdY() const { return m_holdLineY >= 0 ? qBound(0, m_holdLineY, viewport()->height()) : viewport()->height() / 2; }
    void typewriterCenter(bool animate = true);
    void dropExtendedRange();
    int m_holdLineY = -1;
    void typewriterToggled();
    class QVariantAnimation* m_twAnim = nullptr;
    // O Qt às vezes perde o aviso da altura final de um documento grande (fica
    // pendente e uma mudança pequena logo depois o cancela): a rolagem parava
    // antes do fim, com texto embaixo, até a próxima edição. Confere e reenvia.
    void syncScrollRangeToDocument();
    class QTimer* m_scrollRangeCheck = nullptr;
    // Troca a margem da folha sem deixar o Ctrl+Z tirá-la (ver o .cpp).
    void setMarginOutsideHistory(qreal margin);
    OverlayPainter m_overlay;
    std::function<bool(const QPoint&, const QPoint&)> m_contextOverride;
    std::function<void()> m_beforePaint;
    std::function<void(QPainter&, const QRect&)> m_underlay;
    QList<QPair<QRect, QString>> m_overlayTips;
    // Onde a letra capitular foi desenhada da última vez (pra limpar quando ela muda).
    QVector<QRect> m_dropCapRects;
    QVector<QRgb> m_dropCapColors;
    void paintDropCaps(const QRect& area);

    QStringList m_autocorrectSource;
    NameAutocorrect m_autocorrect;
    NameFix m_lastNameFix;
    // Pulsar sutil em cima do nome corrigido.
    int m_pulseStart = -1;
    int m_pulseLength = 0;
    QString m_pulseText;
    qreal m_pulse = 0;
    QVariantAnimation* m_pulseAnim = nullptr;
};
