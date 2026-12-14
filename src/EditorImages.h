#pragma once

// Imagens no editor: colar (Ctrl+V), soltar arquivo arrastado, achar o
// retângulo exato de cada imagem na tela, mover pra outro ponto do texto e
// a camada que desenha as alças de redimensionar e o "fantasma" do arraste.
//
// O documento guarda a imagem de três jeitos, todos herdados do botão
// "Inserir imagem":
//   - Centro: bloco só dela, alinhado ao centro.
//   - Esquerda/Direita: um QTextFrame flutuante (FloatLeft/FloatRight) com a
//     imagem dentro; o texto contorna.
//   - Em linha: imagem no meio de um parágrafo (vinda de HTML colado).

#include <QPixmap>
#include <QPointer>
#include <QRectF>
#include <QStringList>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextImageFormat>
#include <QWidget>

class QMimeData;
class QTextEdit;
class QTextDocument;
class QTextFrameFormat;

namespace EditorImages {

enum Align { Left = 0, Center = 1, Right = 2 };   // mesma ordem do ImageOverlay

bool isImageFileName(const QString& path);
// Arquivos de imagem locais dentro do mime (arraste do Explorer, arquivo copiado).
QStringList imageFiles(const QMimeData* mime);
// Imagem "crua" na área de transferência (print, "Copiar imagem" do navegador)
// sem texto junto. Texto com imagem (Word) continua sendo colado como texto.
bool hasRawImage(const QMimeData* mime);
bool canInsert(const QMimeData* mime);

// Respiro entre imagem e texto: na lateral (imagem flutuante) e em cima/embaixo
// da imagem centralizada.
constexpr int kSideGap = 8;
constexpr int kCenterGap = 3;
void applyFloatFrameStyle(QTextFrameFormat& ff, bool isLeft, int w);
QTextBlockFormat centerBlockFormat();
// Traz imagens de documentos antigos pro respiro atual. true se mexeu.
bool normalizeSpacing(QTextDocument* doc);
// Refaz o layout do ponto até o fim (texto contornar a imagem flutuante).
void reflow(QTextDocument* doc, int from = 0);
// Mesma coisa, só em volta das imagens flutuantes perto de uma edição.
void reflowNear(QTextDocument* doc, int pos);
// Relê o arquivo e guarda no cache do documento já escalado suave.
void refreshResource(QTextEdit* editor, const QUrl& url, int displayW);

// Tamanho natural da imagem (pixels lógicos), pelo cache ou pelo cabeçalho.
QSizeF naturalSize(QTextDocument* doc, const QTextImageFormat& fmt);

// Retângulo da imagem em coordenadas do viewport. Vazio se não achar.
QRectF imageRect(QTextEdit* editor, int imagePos);
bool imageAt(QTextEdit* editor, const QPoint& viewportPos, QTextCursor& out);
int alignmentOf(QTextDocument* doc, int imagePos);
// Pixmap da imagem pra desenhar a prévia (cache do documento ou o arquivo).
QPixmap pixmapFor(QTextDocument* doc, int imagePos);

// Onde a imagem cai se soltar aqui: entre dois parágrafos de primeiro nível.
struct Drop {
    bool valid = false;
    bool before = true;   // antes do bloco (pos = início) ou depois (pos = fim do texto)
    int pos = -1;
    int gap = -1;         // posição "entre blocos" (pra saber se é o mesmo lugar)
    qreal lineY = 0;      // viewport
    qreal left = 0, right = 0;
};
Drop dropTarget(QTextEdit* editor, const QPoint& viewportPos);

// Insere uma imagem num parágrafo novo no ponto do Drop. Usa o cursor dado
// (quem chama abre o beginEditBlock). Devolve a posição da imagem.
int insertAt(QTextCursor& c, int pos, bool before, const QTextImageFormat& img,
             int align, int width);

// Move a imagem pro ponto do Drop com o alinhamento pedido, num passo só de
// desfazer. Devolve a posição nova (-1 se não mexeu).
int moveImage(QTextEdit* editor, int imagePos, const Drop& drop, int align);

// Apaga a imagem (Delete/Backspace com ela selecionada), num passo de desfazer.
// O arquivo no disco fica: só sai do texto. Devolve onde o cursor ficou.
int deleteImage(QTextEdit* editor, int imagePos);

// Ponto de inserção pra imagem colada/solta no cursor: depois do parágrafo
// atual (ou antes, se o cursor está no começo de um parágrafo com texto).
void insertionPointForCursor(const QTextCursor& cursor, int& pos, bool& before);

} // namespace EditorImages

// Camada transparente ao mouse por cima do viewport do editor: contorno e
// alças da imagem selecionada, prévia do redimensionar e fantasma do arraste.
class ImageHandlesOverlay : public QWidget {
public:
    explicit ImageHandlesOverlay(QWidget* viewport);

    enum Handle { None = -1, TopLeft = 0, TopRight, BottomLeft, BottomRight };

    void showSelection(const QRectF& r);
    void clearSelection();
    bool hasSelection() const { return m_sel.isValid(); }
    QRectF selection() const { return m_sel; }
    Handle handleAt(const QPointF& p) const;

    void setResizePreview(const QRectF& r, const QPixmap& pm, int widthPx);
    void setMovePreview(const QRectF& ghost, const QPixmap& pm,
                        const EditorImages::Drop& drop, const QRectF& landing);
    void clearPreview();

protected:
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    QRectF handleRect(int i) const;

    QRectF m_sel;
    enum Mode { Idle, Resizing, Moving } m_mode = Idle;
    QRectF m_preview;
    QPixmap m_pm;
    int m_widthPx = 0;
    EditorImages::Drop m_drop;
    QRectF m_landing;
};
