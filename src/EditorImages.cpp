#include "EditorImages.h"
#include "Theme.h"

#include <QAbstractTextDocumentLayout>
#include <functional>
#include <QEvent>
#include <QFileInfo>
#include <QImageReader>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFrame>
#include <QTextLayout>
#include <QUrl>

namespace EditorImages {

bool isImageFileName(const QString& path)
{
    static const QStringList exts = {
        QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
        QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("webp"),
        QStringLiteral("jfif"), QStringLiteral("tif"), QStringLiteral("tiff"),
    };
    return exts.contains(QFileInfo(path).suffix().toLower());
}

QStringList imageFiles(const QMimeData* mime)
{
    QStringList out;
    if (!mime || !mime->hasUrls()) return out;
    for (const QUrl& u : mime->urls()) {
        if (!u.isLocalFile()) continue;
        const QString p = u.toLocalFile();
        if (isImageFileName(p) && QFileInfo(p).isFile()) out << p;
    }
    return out;
}

bool hasRawImage(const QMimeData* mime)
{
    if (!mime || !mime->hasImage()) return false;
    // Word e companhia mandam uma "foto" da seleção junto com o texto: aí o
    // que a pessoa quer é o texto. Só vale como imagem quando não vem texto.
    return mime->text().trimmed().isEmpty();
}

bool canInsert(const QMimeData* mime)
{
    return !imageFiles(mime).isEmpty() || hasRawImage(mime);
}

void applyFloatFrameStyle(QTextFrameFormat& ff, bool isLeft, int w)
{
    ff.setPosition(isLeft ? QTextFrameFormat::FloatLeft : QTextFrameFormat::FloatRight);
    ff.setBorder(0);
    ff.setPadding(0);
    // Respiro entre a imagem e o texto que contorna (era 16, o Pe achou
    // largo demais em 13/12).
    ff.setLeftMargin(isLeft ? 0 : kSideGap);
    ff.setRightMargin(isLeft ? kSideGap : 0);
    ff.setTopMargin(2);
    ff.setBottomMargin(2);
    ff.setWidth(QTextLength(QTextLength::FixedLength, w));
}

void refreshResource(QTextEdit* editor, const QUrl& url, int displayW)
{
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

QSizeF naturalSize(QTextDocument* doc, const QTextImageFormat& fmt)
{
    const QVariant v = doc->resource(QTextDocument::ImageResource, QUrl(fmt.name()));
    if (v.typeId() == QMetaType::QPixmap) {
        const QPixmap pm = v.value<QPixmap>();
        if (!pm.isNull()) return pm.deviceIndependentSize();
    } else if (v.typeId() == QMetaType::QImage) {
        const QImage im = v.value<QImage>();
        if (!im.isNull()) return im.deviceIndependentSize();
    } else if (v.typeId() == QMetaType::QByteArray) {
        const QImage im = QImage::fromData(v.toByteArray());
        if (!im.isNull()) return im.size();
    }
    QImageReader r(QUrl(fmt.name()).toLocalFile());
    r.setAutoTransform(true);
    QSize s = r.size();
    if (s.isValid() && (r.transformation() & QImageIOHandler::TransformationRotate90))
        s.transpose();
    return s.isValid() ? QSizeF(s) : QSizeF();
}

static QTextImageFormat imageFormatAt(QTextDocument* doc, int pos)
{
    if (pos < 0 || pos + 1 >= doc->characterCount()) return {};
    QTextCursor c(doc);
    c.setPosition(pos);
    c.setPosition(pos + 1, QTextCursor::KeepAnchor);
    const QTextCharFormat cf = c.charFormat();
    return cf.isImageFormat() ? cf.toImageFormat() : QTextImageFormat();
}

QRectF imageRect(QTextEdit* editor, int imagePos)
{
    QTextDocument* doc = editor->document();
    const QTextImageFormat fmt = imageFormatAt(doc, imagePos);
    if (!fmt.isValid()) return {};
    const QTextBlock b = doc->findBlock(imagePos);
    if (!b.isValid() || !b.layout()) return {};

    qreal w = fmt.width(), h = fmt.height();
    if (w <= 0 || h <= 0) {
        const QSizeF nat = naturalSize(doc, fmt);
        if (nat.isValid() && nat.width() > 0) {
            if (w <= 0 && h <= 0) { w = nat.width(); h = nat.height(); }
            else if (h <= 0) h = w * nat.height() / nat.width();
            else w = h * nat.width() / nat.height();
        }
    }

    QTextLayout* tl = b.layout();
    const int rel = imagePos - b.position();
    const QTextLine line = tl->lineForTextPosition(rel);
    if (!line.isValid()) return {};
    if (h <= 0) h = line.ascent();
    if (w <= 0) w = h;

    const QPointF origin = doc->documentLayout()->blockBoundingRect(b).topLeft();
    const qreal x = origin.x() + line.cursorToX(rel);
    const qreal baseline = origin.y() + line.y() + line.ascent();
    QRectF r(x, baseline - h, w, h);
    r.translate(-editor->horizontalScrollBar()->value(), -editor->verticalScrollBar()->value());
    return r;
}

bool imageAt(QTextEdit* editor, const QPoint& viewportPos, QTextCursor& out)
{
    QTextDocument* doc = editor->document();
    const int vs = editor->verticalScrollBar()->value();
    const int vh = editor->viewport()->height();
    auto* lay = doc->documentLayout();
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        // Só olha os blocos perto da tela: documento grande tem milhares.
        const QRectF br = lay->blockBoundingRect(block);
        if (br.bottom() < vs - 2000 || br.top() > vs + vh + 2000) {
            // Bloco dentro de frame flutuante pode ter retângulo estranho:
            // só pula os do fluxo principal.
            if (doc->frameAt(block.position()) == doc->rootFrame()) continue;
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid() || !frag.charFormat().isImageFormat()) continue;
            for (int i = 0; i < frag.length(); ++i) {
                const int p = frag.position() + i;
                const QRectF r = imageRect(editor, p);
                if (r.isValid() && r.adjusted(-3, -3, 3, 3).contains(viewportPos)) {
                    out = QTextCursor(doc);
                    out.setPosition(p);
                    out.setPosition(p + 1, QTextCursor::KeepAnchor);
                    return true;
                }
            }
        }
    }
    return false;
}

static QTextFrame* floatFrameOf(QTextDocument* doc, int imagePos)
{
    QTextFrame* f = doc->frameAt(imagePos);
    if (!f || f == doc->rootFrame()) return nullptr;
    const auto p = f->frameFormat().position();
    return (p == QTextFrameFormat::FloatLeft || p == QTextFrameFormat::FloatRight) ? f : nullptr;
}

int alignmentOf(QTextDocument* doc, int imagePos)
{
    if (QTextFrame* f = floatFrameOf(doc, imagePos))
        return f->frameFormat().position() == QTextFrameFormat::FloatRight ? Right : Left;
    const QTextBlock b = doc->findBlock(imagePos);
    if (b.blockFormat().alignment() & Qt::AlignHCenter) return Center;
    if (b.blockFormat().alignment() & Qt::AlignRight) return Right;
    return Left;
}

QPixmap pixmapFor(QTextDocument* doc, int imagePos)
{
    const QTextImageFormat fmt = imageFormatAt(doc, imagePos);
    if (!fmt.isValid()) return {};
    const QVariant v = doc->resource(QTextDocument::ImageResource, QUrl(fmt.name()));
    if (v.typeId() == QMetaType::QPixmap) return v.value<QPixmap>();
    if (v.typeId() == QMetaType::QImage) return QPixmap::fromImage(v.value<QImage>());
    QImageReader r(QUrl(fmt.name()).toLocalFile());
    r.setAutoTransform(true);
    return QPixmap::fromImage(r.read());
}

Drop dropTarget(QTextEdit* editor, const QPoint& viewportPos)
{
    Drop d;
    QTextDocument* doc = editor->document();
    auto* lay = doc->documentLayout();
    const qreal vs = editor->verticalScrollBar()->value();
    const qreal hs = editor->horizontalScrollBar()->value();
    const qreal y = viewportPos.y() + vs;

    QTextBlock target, last;
    QRectF targetR, lastR;
    QTextFrame* root = doc->rootFrame();
    for (QTextFrame::iterator it = root->begin(); !it.atEnd(); ++it) {
        const QTextBlock b = it.currentBlock();
        if (!b.isValid()) continue;     // frame filho (imagem flutuante, tabela)
        const QRectF r = lay->blockBoundingRect(b);
        last = b; lastR = r;
        if (y < r.bottom()) { target = b; targetR = r; break; }
    }
    if (!target.isValid()) {
        if (!last.isValid()) return d;
        target = last; targetR = lastR;
        d.before = false;
    } else {
        d.before = y < targetR.center().y();
    }
    d.valid = true;
    d.pos = d.before ? target.position() : target.position() + target.length() - 1;
    d.gap = d.before ? target.position() : target.position() + target.length();
    d.lineY = (d.before ? targetR.top() : targetR.bottom()) - vs;
    d.left = targetR.left() - hs;
    d.right = targetR.right() - hs;
    // Bloco contornando uma imagem flutuante fica mais estreito: a linha da
    // prévia usa a largura do texto inteiro, que é onde a imagem vai morar.
    const qreal margin = doc->documentMargin();
    const qreal tw = doc->textWidth() > 0 ? doc->textWidth() : lay->documentSize().width();
    if (tw > 2 * margin + 40) {
        d.left = qMin(d.left, margin - hs);
        d.right = qMax(d.right, tw - margin - hs);
    }
    return d;
}

QTextBlockFormat centerBlockFormat()
{
    QTextBlockFormat bf;
    bf.setAlignment(Qt::AlignHCenter);
    bf.setTextIndent(0);
    bf.setTopMargin(kCenterGap);
    bf.setBottomMargin(kCenterGap);
    return bf;
}

int insertAt(QTextCursor& c, int pos, bool before, const QTextImageFormat& img,
             int align, int width)
{
    QTextDocument* doc = c.document();
    c.setPosition(qBound(0, pos, doc->characterCount() - 1));
    const QTextBlockFormat hostFmt = c.blockFormat();
    const QTextCharFormat hostChar = c.block().charFormat();
    const bool wasLast = !before && !c.block().next().isValid();

    // Parágrafo novo e vazio só pra imagem.
    c.insertBlock(hostFmt, hostChar);
    if (before) c.movePosition(QTextCursor::PreviousBlock);

    int imagePos = -1;
    if (align == Center) {
        c.setBlockFormat(centerBlockFormat());
        c.insertImage(img);
        imagePos = c.position() - 1;
    } else {
        // O parágrafo vazio vira o "pé" do frame: sem recuo nem margem, pra não
        // abrir um buraco de uma linha antes da imagem.
        QTextBlockFormat foot = hostFmt;
        foot.setTextIndent(0);
        c.setBlockFormat(foot);
        QTextFrameFormat ff;
        applyFloatFrameStyle(ff, align == Left, width);
        c.insertFrame(ff);
        c.insertImage(img);
        imagePos = c.position() - 1;
    }

    // Imagem no fim do documento: deixa uma linha normal depois pra continuar
    // escrevendo sem herdar o centralizado.
    if (wasLast && align == Center) {
        QTextCursor e(doc);
        e.movePosition(QTextCursor::End);
        if (e.block().position() <= imagePos) e.insertBlock(hostFmt, hostChar);
    }
    return imagePos;
}

void insertionPointForCursor(const QTextCursor& cursor, int& pos, bool& before)
{
    QTextDocument* doc = cursor.document();
    QTextFrame* root = doc->rootFrame();
    QTextBlock b = cursor.block();

    // Cursor dentro de uma imagem flutuante: vai pro parágrafo seguinte a ela.
    QTextFrame* f = doc->frameAt(cursor.position());
    if (f && f != root) {
        while (f->parentFrame() && f->parentFrame() != root) f = f->parentFrame();
        QTextCursor after(doc);
        after.setPosition(f->lastPosition() + 1);
        b = after.block();
        if (b.isValid() && doc->frameAt(b.position()) == root) {
            pos = b.position(); before = true; return;
        }
        QTextBlock lastB = doc->lastBlock();
        pos = lastB.position() + lastB.length() - 1; before = false; return;
    }

    if (b.text().isEmpty() || cursor.atBlockStart()) {
        // Linha vazia: a imagem entra em cima e a linha fica embaixo pra
        // continuar escrevendo. Começo de parágrafo: entra antes dele.
        pos = b.position(); before = true;
    } else {
        pos = b.position() + b.length() - 1; before = false;
    }
}

// Tira a imagem do documento com a estrutura que a hospeda (frame flutuante
// e o parágrafo vazio dele, ou o parágrafo só dela), sem deixar buraco.
static void removeStructure(QTextCursor& c, QTextDocument* doc, int imagePos,
                            QTextFrame* ff, const QTextBlock& sb, bool alone)
{
    QTextFrame* root = doc->rootFrame();
    if (ff) {
        // Frame flutuante + o parágrafo vazio que o hospeda, se for só dele.
        const int a = ff->firstPosition() - 1;
        const int z = ff->lastPosition() + 1;
        c.setPosition(a);
        c.setPosition(z, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        const QTextBlock host = c.block();
        if (host.isValid() && host.text().isEmpty() && host.next().isValid()
            && doc->frameAt(host.position()) == root
            && doc->characterAt(host.position() + host.length() - 1) == QChar::ParagraphSeparator) {
            c.setPosition(host.position());
            c.setPosition(host.position() + host.length(), QTextCursor::KeepAnchor);
            const QTextBlockFormat nextFmt = host.next().blockFormat();
            c.removeSelectedText();
            c.setBlockFormat(nextFmt);
        }
    } else if (alone) {
        const int p = sb.position();
        const int len = sb.length();
        if (p > 0 && doc->characterAt(p - 1) == QChar::ParagraphSeparator) {
            c.setPosition(p - 1);
            c.setPosition(p + len - 1, QTextCursor::KeepAnchor);
            c.removeSelectedText();
        } else if (sb.next().isValid() && doc->frameAt(sb.next().position()) == root
                   && doc->characterAt(p + len - 1) == QChar::ParagraphSeparator) {
            const QTextBlockFormat nextFmt = sb.next().blockFormat();
            c.setPosition(p);
            c.setPosition(p + len, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            c.setBlockFormat(nextFmt);
        } else {
            c.setPosition(p);
            c.setPosition(p + len - 1, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            c.setBlockFormat(QTextBlockFormat());
        }
    } else {
        c.setPosition(imagePos);
        c.setPosition(imagePos + 1, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }
}

void reflow(QTextDocument* doc, int from)
{
    // O layout do Qt é preguiçoso: depois de mexer numa imagem flutuante, ele
    // refaz só o trecho mexido e os parágrafos de baixo continuam passando por
    // cima da imagem. Refaz do ponto até o fim.
    from = qBound(0, from, doc->characterCount() - 1);
    doc->markContentsDirty(from, doc->characterCount() - from);
}

void reflowNear(QTextDocument* doc, int pos)
{
    // Digitou do lado de uma imagem flutuante: refaz só da imagem até o fim
    // da altura dela (mais uma folga), em vez do capítulo inteiro a cada tecla.
    auto* lay = doc->documentLayout();
    QTextFrame* root = doc->rootFrame();
    const QList<QTextFrame*> frames = root->childFrames();
    if (frames.isEmpty()) return;
    const QTextBlock changed = doc->findBlock(pos);
    if (!changed.isValid()) return;
    const QRectF cr = lay->blockBoundingRect(changed);
    int from = -1, to = -1;
    for (QTextFrame* f : frames) {
        const auto p = f->frameFormat().position();
        if (p != QTextFrameFormat::FloatLeft && p != QTextFrameFormat::FloatRight) continue;
        const QRectF fr = lay->frameBoundingRect(f);
        // A mudança precisa estar na faixa de altura da imagem (ou logo acima,
        // que empurra a imagem). Muito longe: não interessa.
        if (cr.top() > fr.bottom() + 4 || cr.bottom() < fr.top() - 400) continue;
        const int a = qMin(f->firstPosition() - 1, changed.position());
        QTextBlock b = doc->findBlock(f->lastPosition() + 1);
        int extra = 0;
        while (b.isValid()) {
            const QRectF br = lay->blockBoundingRect(b);
            if (br.top() > fr.bottom() + 4 && ++extra > 2) break;
            b = b.next();
        }
        const int z = b.isValid() ? b.position() + b.length() : doc->characterCount();
        from = from < 0 ? a : qMin(from, a);
        to = qMax(to, z);
    }
    if (from < 0) return;
    from = qBound(0, from, doc->characterCount() - 1);
    to = qBound(from + 1, to, doc->characterCount());
    doc->markContentsDirty(from, to - from);
}

bool normalizeSpacing(QTextDocument* doc)
{
    // Documentos antigos guardaram o respiro largo dentro do próprio texto:
    // ajusta na abertura pra toda imagem ficar igual às novas.
    QList<QTextFrame*> frames;
    std::function<void(QTextFrame*)> walk = [&](QTextFrame* f) {
        for (QTextFrame* c : f->childFrames()) { frames << c; walk(c); }
    };
    walk(doc->rootFrame());
    bool changed = false;
    for (QTextFrame* f : frames) {
        QTextFrameFormat ff = f->frameFormat();
        const auto p = ff.position();
        if (p != QTextFrameFormat::FloatLeft && p != QTextFrameFormat::FloatRight) continue;
        const bool isLeft = p == QTextFrameFormat::FloatLeft;
        const qreal side = isLeft ? ff.rightMargin() : ff.leftMargin();
        if (qFuzzyCompare(side, qreal(kSideGap)) && qFuzzyCompare(ff.topMargin(), qreal(2))) continue;
        const int w = int(ff.width().rawValue());
        applyFloatFrameStyle(ff, isLeft, w > 0 ? w : 320);
        f->setFrameFormat(ff);
        changed = true;
    }
    QTextCursor c(doc);
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        if (b.length() != 2 || !(b.blockFormat().alignment() & Qt::AlignHCenter)) continue;
        if (!b.begin().fragment().charFormat().isImageFormat()) continue;
        QTextBlockFormat bf = b.blockFormat();
        if (bf.topMargin() <= kCenterGap && bf.bottomMargin() <= kCenterGap) continue;
        bf.setTopMargin(kCenterGap);
        bf.setBottomMargin(kCenterGap);
        c.setPosition(b.position());
        c.setBlockFormat(bf);
        changed = true;
    }
    return changed;
}

int deleteImage(QTextEdit* editor, int imagePos)
{
    QTextDocument* doc = editor->document();
    if (!imageFormatAt(doc, imagePos).isValid()) return -1;
    QTextFrame* ff = floatFrameOf(doc, imagePos);
    const QTextBlock sb = doc->findBlock(imagePos);
    const bool alone = !ff && sb.length() == 2 && doc->frameAt(imagePos) == doc->rootFrame();
    QTextCursor c(doc);
    c.beginEditBlock();
    removeStructure(c, doc, imagePos, ff, sb, alone);
    c.endEditBlock();
    const int at = c.position();
    reflow(doc, doc->findBlock(at).previous().isValid() ? doc->findBlock(at).previous().position() : 0);
    return at;
}

int moveImage(QTextEdit* editor, int imagePos, const Drop& drop, int align)
{
    QTextDocument* doc = editor->document();
    const QTextImageFormat img = imageFormatAt(doc, imagePos);
    if (!img.isValid() || !drop.valid) return -1;
    const int width = int(img.width() > 0 ? img.width() : 320);
    QTextFrame* root = doc->rootFrame();

    QTextFrame* ff = floatFrameOf(doc, imagePos);
    const QTextBlock sb = doc->findBlock(imagePos);
    const bool alone = !ff && sb.length() == 2 && doc->frameAt(imagePos) == root;
    const int curAlign = alignmentOf(doc, imagePos);

    // Mesmo lugar e mesmo alinhamento: nada a fazer.
    int srcStart, srcEnd;
    if (ff) { srcStart = ff->firstPosition() - 1; srcEnd = ff->lastPosition() + 2; }
    else if (alone) { srcStart = sb.position(); srcEnd = sb.position() + sb.length(); }
    else { srcStart = srcEnd = -10; }
    const bool samePlace = drop.gap >= srcStart && drop.gap <= srcEnd;
    if (samePlace && align == curAlign) return -1;

    QTextCursor c(doc);
    c.beginEditBlock();

    // O alvo anda junto com o texto enquanto a imagem sai do lugar antigo.
    // Mesmo lugar (só trocou o alinhamento): ancora no parágrafo logo depois
    // da imagem, que não é apagado junto. Sem parágrafo depois, ancora no fim
    // do de antes.
    QTextCursor target(doc);
    bool before = drop.before;
    if (samePlace) {
        const QTextBlock nb = doc->findBlock(srcEnd);
        if (srcEnd < doc->characterCount() - 1 && nb.isValid() && nb.position() == srcEnd) {
            target.setPosition(srcEnd);
            before = true;
        } else {
            target.setPosition(qMax(0, srcStart - 1));
            before = false;
        }
    } else {
        target.setPosition(drop.pos);
    }

    removeStructure(c, doc, imagePos, ff, sb, alone);

    int pos = target.position();
    if (before) {
        // "Antes do bloco" precisa cair no começo de um bloco.
        QTextBlock tb = doc->findBlock(pos);
        if (tb.isValid()) pos = tb.position();
    } else {
        QTextBlock tb = doc->findBlock(pos);
        if (tb.isValid()) pos = tb.position() + tb.length() - 1;
    }
    const int newPos = insertAt(c, pos, before, img, align, width);
    c.endEditBlock();
    reflow(doc, 0);

    refreshResource(editor, QUrl(img.name()), width);
    return newPos;
}

} // namespace EditorImages

// ---------------------------------------------------------------------------

ImageHandlesOverlay::ImageHandlesOverlay(QWidget* viewport)
    : QWidget(viewport)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    setGeometry(viewport->rect());
    viewport->installEventFilter(this);
    hide();
}

bool ImageHandlesOverlay::eventFilter(QObject* o, QEvent* e)
{
    if (o == parentWidget() && e->type() == QEvent::Resize)
        setGeometry(parentWidget()->rect());
    return false;
}

QRectF ImageHandlesOverlay::handleRect(int i) const
{
    const QRectF r = m_mode == Resizing ? m_preview : m_sel;
    const QPointF c = i == TopLeft ? r.topLeft() : i == TopRight ? r.topRight()
                    : i == BottomLeft ? r.bottomLeft() : r.bottomRight();
    return QRectF(c.x() - 5, c.y() - 5, 10, 10);
}

ImageHandlesOverlay::Handle ImageHandlesOverlay::handleAt(const QPointF& p) const
{
    if (!m_sel.isValid()) return None;
    for (int i = 0; i < 4; ++i)
        if (handleRect(i).adjusted(-4, -4, 4, 4).contains(p)) return Handle(i);
    return None;
}

void ImageHandlesOverlay::showSelection(const QRectF& r)
{
    m_sel = r;
    setGeometry(parentWidget()->rect());
    show();
    raise();
    update();
}

void ImageHandlesOverlay::clearSelection()
{
    m_sel = QRectF();
    m_mode = Idle;
    m_pm = QPixmap();
    hide();
}

void ImageHandlesOverlay::setResizePreview(const QRectF& r, const QPixmap& pm, int widthPx)
{
    m_mode = Resizing;
    m_preview = r;
    m_pm = pm;
    m_widthPx = widthPx;
    update();
}

void ImageHandlesOverlay::setMovePreview(const QRectF& ghost, const QPixmap& pm,
                                         const EditorImages::Drop& drop, const QRectF& landing)
{
    m_mode = Moving;
    m_preview = ghost;
    m_pm = pm;
    m_drop = drop;
    m_landing = landing;
    update();
}

void ImageHandlesOverlay::clearPreview()
{
    m_mode = Idle;
    m_pm = QPixmap();
    update();
}

void ImageHandlesOverlay::paintEvent(QPaintEvent*)
{
    if (!m_sel.isValid()) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QColor accent = Theme::toColor(Theme::accentDefault());
    if (!accent.isValid()) accent = QColor(217, 119, 87);

    auto drawHandles = [&](const QRectF&) {
        for (int i = 0; i < 4; ++i) {
            const QRectF h = handleRect(i);
            p.setPen(QPen(accent, 1.5));
            p.setBrush(Qt::white);
            p.drawRoundedRect(h, 2.5, 2.5);
        }
    };

    if (m_mode == Moving) {
        // Lugar de origem esmaecido.
        QColor veil = accent; veil.setAlpha(46);
        p.setPen(QPen(accent, 1, Qt::DashLine));
        p.setBrush(veil);
        p.drawRect(m_sel.adjusted(0.5, 0.5, -0.5, -0.5));

        if (m_drop.valid) {
            QColor faint = accent; faint.setAlpha(110);
            p.setPen(QPen(faint, 1.5));
            p.drawLine(QPointF(m_drop.left, m_drop.lineY), QPointF(m_drop.right, m_drop.lineY));
            // Trecho grosso = onde a imagem vai ficar (esquerda, centro, direita).
            p.setPen(QPen(accent, 4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(m_landing.left() + 2, m_drop.lineY),
                       QPointF(m_landing.right() - 2, m_drop.lineY));
            QColor land = accent; land.setAlpha(28);
            p.setPen(QPen(faint, 1, Qt::DashLine));
            p.setBrush(land);
            p.drawRoundedRect(m_landing, 3, 3);
        }
        if (!m_pm.isNull()) {
            p.setOpacity(0.62);
            p.drawPixmap(m_preview, m_pm, QRectF(QPointF(0, 0), m_pm.size()));
            p.setOpacity(1.0);
        }
        p.setPen(QPen(accent, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawRect(m_preview);
        return;
    }

    if (m_mode == Resizing) {
        if (!m_pm.isNull()) {
            p.setOpacity(0.85);
            p.drawPixmap(m_preview, m_pm, QRectF(QPointF(0, 0), m_pm.size()));
            p.setOpacity(1.0);
        }
        p.setPen(QPen(accent, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawRect(m_preview);
        drawHandles(m_preview);

        // Etiqueta com a largura.
        const QString label = QStringLiteral("%1 px").arg(m_widthPx);
        QFont f = font();
        f.setPointSizeF(9);
        f.setBold(true);
        p.setFont(f);
        const QFontMetricsF fm(f);
        const QSizeF sz(fm.horizontalAdvance(label) + 16, fm.height() + 8);
        QPointF at(m_preview.right() - sz.width() - 6, m_preview.bottom() - sz.height() - 6);
        if (at.x() < m_preview.left() + 4) at.setX(m_preview.left() + 4);
        const QRectF chip(at, sz);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 20, 20, 210));
        p.drawRoundedRect(chip, sz.height() / 2, sz.height() / 2);
        p.setPen(Qt::white);
        p.drawText(chip, Qt::AlignCenter, label);
        return;
    }

    p.setPen(QPen(accent, 1.5));
    p.setBrush(Qt::NoBrush);
    p.drawRect(m_sel.adjusted(-1, -1, 1, 1));
    drawHandles(m_sel);
}
