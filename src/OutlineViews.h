#pragma once
// Peças pintadas do Outline novo, a "Régua do livro" (Outline Lab, aprovado
// pelo Pe em 08/12/2026): a régua com o livro inteiro, a grade de cenas do
// capítulo escolhido e o cartão do capítulo que aparece com o mouse em cima
// do bloco (ideia dele). Só desenham e devolvem intenções por sinal; quem
// mexe no modelo é o OutlinePanel.

#include "TimelineTracksTypes.h"

#include <QList>
#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;

// Tudo que um cartão mostra, já resolvido. Quem monta (o painel) junta
// ProjectModel + WordCounter + DialogueStore + ElementsStore e entrega pronto.
struct OutlineCardData {
    QString chapterId;
    int sceneIndex = -1;      // -1 = o capítulo inteiro
    QString unit;             // "CAPÍTULO 3 DE 5" / "CENA 2"
    QString number;           // só capítulo: "3" na régua (vazio = não numerado)
    QString title;
    QString summary;
    // O texto de `summary` não é descrição escrita pelo usuário, e sim o começo
    // do próprio texto: pinta em itálico e apagado, pra não passar por resumo.
    bool summaryIsPreview = false;
    QString statusId;
    QString statusLabel;
    QString statusColor;
    QString timeMarker;
    int words = 0;
    int dialogues = 0;
    // Palavras de fala. -1 = desconhecido (sem DialogueStore): a barra some
    // em vez de mentir um zero.
    int dialogueWords = -1;
    bool povOther = false;
    QList<Tracks::Character> cast;
};

struct OutlineChapterData {
    OutlineCardData card;
    QList<OutlineCardData> scenes;
};

namespace OutlineDraw {

struct Colors {
    QColor page, panel, card, edge, edge2, ink, bright, soft, mute, dim, accent, dial, light;
    static Colors current();
};

// "Final" com bolinha, contornada na cor do status; sem status = tracejada.
qreal pillWidth(const OutlineCardData& d);
void drawPill(QPainter* p, const QRectF& r, const OutlineCardData& d, const Colors& c);
QString pillText(const OutlineCardData& d);

// Data · palavras · % diálogo · pílula, quebrando linha se não couber.
// `p` nulo só mede. Devolve a altura usada.
enum class MetaStyle { Card, Wide };
qreal metaFlow(QPainter* p, const QRectF& r, const OutlineCardData& d, MetaStyle style, const Colors& c);

// Avatares sobrepostos (como no Lab). Devolve a largura.
qreal drawCast(QPainter* p, const QPointF& topLeft, const QList<Tracks::Character>& cast,
               qreal size, const QColor& ring, int maxShown = 6);

// Arrastar: cena = "capítulo|índice", capítulo = o id.
QString sceneMime();
QString chapterMime();
QByteArray packScene(const QString& chapterId, int sceneIndex);
bool unpackScene(const QByteArray& raw, QString* chapterId, int* sceneIndex);

} // namespace OutlineDraw

// Linha de metadados como widget (cartão do mouse e gaveta de leitura).
class OutlineMetaRow final : public QWidget {
    Q_OBJECT
public:
    explicit OutlineMetaRow(QWidget* parent = nullptr);
    void setCard(const OutlineCardData& d);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent*) override;
private:
    OutlineCardData m_d;
};

// Quem está no capítulo/cena, em bolinhas; o nome vai no tooltip.
class OutlineCastRow final : public QWidget {
    Q_OBJECT
public:
    explicit OutlineCastRow(QWidget* parent = nullptr);
    void setCast(const QList<Tracks::Character>& cast);
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QList<Tracks::Character> m_cast;
};

// A régua: o livro inteiro, um bloco por capítulo do tamanho das palavras
// dele, cortado nas cenas na cor do status; a parte clara é o diálogo.
class OutlineRuler final : public QWidget {
    Q_OBJECT
public:
    explicit OutlineRuler(QWidget* parent = nullptr);

    struct LegendItem { QString label; QColor color; };
    void setChapters(const QList<OutlineChapterData>& chapters, int current, int editor,
                     const QList<LegendItem>& legend);
    QRect blockRect(int index) const;
    int hoverIndex() const { return m_hover; }
    void setScript(bool on) { m_script = on; update(); }   // roteiro: sequência
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void picked(int index);
    void hovered(int index);          // -1 = saiu de todos
    void menuRequested(int index, QPoint globalPos);
    void dragStarted();
    // Arrastando perto da borda visível (régua maior que a janela): rolar.
    void edgeScrollRequested(int dx);
    void chapterDropped(QString chapterId, int insertIndex);
    void sceneDropped(QString srcChapterId, int srcIndex, int dstIndex);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dragMoveEvent(QDragMoveEvent*) override;
    void dragLeaveEvent(QDragLeaveEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    void relayout();
    void computeMinWidths();
    int indexAt(const QPointF& pos) const;
    int insertIndexAt(const QPointF& pos) const;
    void setHover(int index);

    QList<OutlineChapterData> m_ch;
    QList<LegendItem> m_legend;
    QList<QRectF> m_blocks;
    QList<qreal> m_minW;     // largura mínima de cada bloco (o título cabe inteiro)
    int m_current = -1;
    int m_editor = -1;
    int m_hover = -1;
    int m_press = -1;
    QPoint m_pressPos;
    bool m_script = false;
    int m_dropInsert = -1;   // capítulo arrastado: onde cai
    int m_dropTarget = -1;   // cena arrastada: em qual capítulo
};

// As cenas do capítulo escolhido, numa grade fixa: abrir a leitura estreita
// os cartões, não rearruma.
class OutlineSceneGrid final : public QWidget {
    Q_OBJECT
public:
    explicit OutlineSceneGrid(QWidget* parent = nullptr);

    // wholeChapter: o capítulo não tem cenas e o único cartão é ele mesmo.
    void setCards(const QList<OutlineCardData>& cards, int selected, int editorScene, bool wholeChapter);
    void setSelected(int index);
    void setScript(bool on) { m_script = on; update(); }
    QRect cardRect(int index) const;
    int count() const { return m_cards.size(); }

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;

signals:
    void cardClicked(int index);
    void cardMenuRequested(int index, QPoint globalPos);
    void emptyClicked();
    void dragStarted();
    void sceneDropped(QString srcChapterId, int srcIndex, int insertIndex);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dragMoveEvent(QDragMoveEvent*) override;
    void dragLeaveEvent(QDragLeaveEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    struct Layout { QList<QRectF> rects; qreal height = 0; int cols = 4; };
    Layout computeLayout(int width) const;
    qreal cardHeight(const OutlineCardData& d, qreal w) const;
    void paintCard(QPainter* p, const QRectF& r, int i, const OutlineDraw::Colors& c) const;
    int indexAt(const QPointF& pos) const;
    int insertIndexAt(const QPointF& pos) const;

    QList<OutlineCardData> m_cards;
    Layout m_layout;
    int m_selected = -1;
    int m_editorScene = -2;
    int m_hover = -1;
    int m_press = -1;
    QPoint m_pressPos;
    int m_dropAt = -1;
    bool m_whole = false;
    bool m_script = false;
};

// O cartão do capítulo que aparece com o mouse parado no bloco da régua.
class OutlineHoverCard final : public QWidget {
    Q_OBJECT
public:
    explicit OutlineHoverCard(QWidget* parent = nullptr);
    static constexpr int kShadow = 16;   // margem transparente da sombra (lados e baixo)
    static constexpr int kWidth = 360;   // largura do cartão em si

    void setCard(const OutlineCardData& d, bool inEditor);
    void setScript(bool on);
    const OutlineCardData& card() const { return m_d; }
    void applyTheme();

signals:
    void readRequested();
    void openRequested();
    void menuRequested(QPoint globalPos);
    void entered();
    void left();

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    OutlineCardData m_d;
    QLabel* m_unit = nullptr;
    QLabel* m_edTag = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_summary = nullptr;
    OutlineMetaRow* m_meta = nullptr;
    OutlineCastRow* m_cast = nullptr;
    QPushButton* m_read = nullptr;
    QPushButton* m_open = nullptr;
    QPushButton* m_more = nullptr;
};
