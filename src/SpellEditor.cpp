#include "SpellEditor.h"
#include "EditorImages.h"
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include "DropCap.h"
#include "Typist.h"
#include "TypewriterMode.h"
#include <QInputMethodEvent>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QPaintEvent>
#include <QToolTip>

#include "PanelMotion.h"
#include "ScreenplayFormat.h"
#include "SpellChecker.h"

#include <QAbstractTextDocumentLayout>
#include <QAction>
#include <QContextMenuEvent>
#include <QFile>
#include <QFocusEvent>
#include <QFont>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QScrollBar>
#include <QPixmap>
#include <QPointer>
#include <QRegion>
#include <QTextLayout>
#include <QFontMetricsF>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextFrame>
#include <QTextImageFormat>
#include <QTextObjectInterface>
#include <QTimer>
#include <QtMath>
#include <QVariantAnimation>
#include <qmath.h>

namespace {
bool isRefHref(const QString& href) {
    return href.startsWith(QStringLiteral("ref:"));
}

// Substitui o QTextImageHandler padrão do Qt para ativar SmoothPixmapTransform
// no painter antes de desenhar cada imagem. Sem isso, o QTextEdit escala imagens
// com interpolação de baixa qualidade (FastTransformation), causando serrilhado.
class SmoothImageHandler : public QObject, public QTextObjectInterface {
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)

    // Cache das dimensões naturais das imagens para evitar leitura repetida de disco.
    QHash<QUrl, QSize> m_sizeCache;

public:
    explicit SmoothImageHandler(QObject* parent = nullptr) : QObject(parent) {}

    // Retorna o tamanho de exibição da imagem (em px lógicos) a partir do formato.
    // Qt chama isso para o layout; deve concordar com o que drawObject vai pintar.
    QSizeF intrinsicSize(QTextDocument* /*doc*/, int /*pos*/, const QTextFormat& format) override {
        const QTextImageFormat fmt = format.toImageFormat();
        const bool hasW = fmt.hasProperty(QTextFormat::ImageWidth);
        const bool hasH = fmt.hasProperty(QTextFormat::ImageHeight);

        if (hasW && hasH)
            return QSizeF(fmt.width(), fmt.height());

        // Precisa das dimensões naturais para calcular o lado faltante.
        const QUrl url(fmt.name());
        if (!m_sizeCache.contains(url)) {
            QSize sz;
            const QString path = url.toLocalFile();
            if (!path.isEmpty()) {
                QImageReader reader(path);
                sz = reader.size();   // lê só o header — rápido
            }
            m_sizeCache[url] = sz.isEmpty() ? QSize(100, 100) : sz;
        }

        const QSize nat = m_sizeCache.value(url, QSize(100, 100));
        if (hasW && nat.height() > 0)
            return QSizeF(fmt.width(), fmt.width() * nat.height() / nat.width());
        if (hasH && nat.width() > 0)
            return QSizeF(fmt.height() * nat.width() / nat.height(), fmt.height());
        return QSizeF(nat);
    }

    // Desenha a imagem com SmoothPixmapTransform — o ponto central do fix.
    void drawObject(QPainter* painter, const QRectF& rect, QTextDocument* doc,
                    int /*pos*/, const QTextFormat& format) override {
        const QUrl url(format.toImageFormat().name());
        const QVariant data = doc->resource(QTextDocument::ImageResource, url);

        QImage image;
        if (data.userType() == QMetaType::QPixmap)
            image = qvariant_cast<QPixmap>(data).toImage();
        else if (data.userType() == QMetaType::QImage)
            image = qvariant_cast<QImage>(data);
        else if (data.userType() == QMetaType::QByteArray)
            image.loadFromData(data.toByteArray());

        if (image.isNull()) return;

        painter->save();
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->drawImage(rect, image, image.rect());
        painter->restore();
    }
};
// moc precisa ver Q_OBJECT numa translation unit — inclui o moc gerado inline.
#include "SpellEditor.moc"
}

namespace {
constexpr int kMaxSuggestions = 6;
}

namespace {
// A margem que o layout usa de verdade (a do quadro raiz).
qreal liveMargin(const QTextDocument* d) { return d->rootFrame()->frameFormat().topMargin(); }
}

SpellEditor::SpellEditor(QWidget* parent)
    : QTextEdit(parent)
{
    // Leitor de tela: o campo onde se escreve anuncia o que é (issue #4). Quem cria pode trocar.
    setAccessibleName(tr("Texto"));
    // Registra nosso handler que substitui o padrão do Qt para imagens.
    // O padrão não seta SmoothPixmapTransform, causando escala com baixa qualidade.
    document()->documentLayout()->registerHandler(
        QTextFormat::ImageObject, new SmoothImageHandler(this));
    connect(this, &QTextEdit::cursorPositionChanged, this, &SpellEditor::onScreenplayCursorMoved);
    // Modo de página: o QTextEdit mede a rolagem até a última linha; a folha
    // vai além dela (até o pé da página). Toda vez que ele refaz a conta, estica.
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this]() { extendScrollToLastPage(); });
    connect(TypewriterMode::notifier(), &TypewriterMode::Notifier::changed, this, &SpellEditor::typewriterToggled);
    // Rolagem curta (bug do Pe no livro inteiro, 16/11/2026): ao chegar no fim da
    // rolagem, e logo depois que o layout assenta, confere se o documento é mais
    // alto do que a barra acha.
    m_scrollRangeCheck = new QTimer(this);
    m_scrollRangeCheck->setSingleShot(true);
    m_scrollRangeCheck->setInterval(250);
    connect(m_scrollRangeCheck, &QTimer::timeout, this, &SpellEditor::syncScrollRangeToDocument);
    connect(document()->documentLayout(), &QAbstractTextDocumentLayout::update, m_scrollRangeCheck,
            qOverload<>(&QTimer::start));
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int v) {
        if (v >= verticalScrollBar()->maximum() - 2) syncScrollRangeToDocument();
    });
    // Ao rolar, o Qt só arrasta os pixels do viewport; as faixas das folhas
    // que caem nas margens em volta dele (o padding dos lados) ficavam paradas,
    // com o vão entre as folhas no lugar antigo. Repinta essas faixas também.
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() {
        if (m_pageMode) update(QRegion(rect()) - QRegion(viewport()->geometry()));
    });
}

void SpellEditor::syncScrollRangeToDocument()
{
    QAbstractTextDocumentLayout* lay = document()->documentLayout();
    if (!lay) return;
    // A montagem preguiçosa do Qt às vezes se dá por terminada no meio de um documento grande
    // (bug de 18/12, "o scroll chega no fim, mas o documento não; corta metade"): os parágrafos
    // dali pra baixo ficam sem linha nenhuma, com altura zero, e o tamanho que ele informa acaba
    // ali também. Medir o último parágrafo termina o que estiver na fila; se mesmo assim ele não
    // tiver linhas, acha onde a montagem parou e manda remontar dali até o fim.
    const QTextBlock last = document()->lastBlock();
    if (last.isValid() && last.isVisible()) {
        lay->blockBoundingRect(last);
        if (last.layout() && last.layout()->lineCount() == 0) {
            int lo = 0, hi = last.blockNumber();   // o primeiro sem linhas (os montados vêm antes)
            while (lo < hi) {
                const int mid = (lo + hi) / 2;
                const QTextBlock b = document()->findBlockByNumber(mid);
                if (b.isVisible() && b.layout() && b.layout()->lineCount() == 0) hi = mid; else lo = mid + 1;
            }
            const int from = document()->findBlockByNumber(lo).position();
            document()->markContentsDirty(from, document()->characterCount() - from);
        }
    }
    const QSizeF size = lay->documentSize();
    // o QTextEdit refaz a conta da barra quando ouve este sinal (é o mesmo que o
    // layout manda; aqui só é reenviado quando a barra ficou curta)
    if (qCeil(size.height()) - viewport()->height() > verticalScrollBar()->maximum() + 1)
        emit lay->documentSizeChanged(size);
}

void SpellEditor::setPageMargins(int left, int top, int right, int bottom)
{
    m_pageMargins = QMargins(left, top, right, bottom);
    updateScreenplayColumn();
}

void SpellEditor::setTypistInset(int extraTop, int bottom)
{
    extraTop = qMax(0, extraTop);
    if (extraTop == m_typistTop && bottom == m_typistBottom) return;
    m_typistTop = extraTop;
    m_typistBottom = bottom;
    updateScreenplayColumn();
}

// ── Modo de página ───────────────────────────────────────────────────────────

int SpellEditor::paperHeight() const
{
    // A4 (210 × 297) na largura da página.
    return qMax(400, qRound(width() * 297.0 / 210.0));
}

int SpellEditor::sheetsIn(const QTextDocument* d, int pitch)
{
    if (pitch <= 0) pitch = qRound(d->pageSize().height());
    if (pitch <= 0) return 1;
    const qreal docH = d->documentLayout()->documentSize().height();
    // Última linha de texto = altura do documento menos a margem de baixo.
    const int lastText = qMax(0, int(docH) - kPageMargin - 1);
    return lastText / pitch + 1;
}

void SpellEditor::setPageMode(bool on)
{
    if (m_pageMode == on) { applyPageLayout(); return; }
    m_pageMode = on;
    updateScreenplayColumn();
    applyPageLayout();
    viewport()->update();
    update();
}

void SpellEditor::applyPageLayout()
{
    QTextDocument* doc = document();
    // 4 px é a margem padrão do Qt (a que o editor sempre usou).
    const qreal margin = m_pageMode ? kPageMargin : 4.0;
    if (!qFuzzyCompare(liveMargin(doc), margin)) setMarginOutsideHistory(margin);
    const qreal h = m_pageMode ? pagePitch() : -1.0;
    if (!qFuzzyCompare(doc->pageSize().height(), h))
        doc->setPageSize(QSizeF(doc->pageSize().width(), h));
    extendScrollToLastPage();
}

// A margem da folha mora no documento (documentMargin) e o Qt põe a troca no
// histórico do Ctrl+Z: desfazer logo depois de ligar o modo de página tirava a
// margem da folha. O Qt não deixa pausar o histórico sem apagá-lo, e juntar a
// troca ao passo anterior prende o Ctrl+Z (testado em 15/11/2026). Então trocar
// o modo zera o histórico do capítulo aberto, como abrir outro capítulo já faz.
// O texto não muda; só o "desfazer" anterior à troca deixa de existir.
void SpellEditor::setMarginOutsideHistory(qreal margin)
{
    QTextDocument* doc = document();
    const bool wasModified = doc->isModified();
    m_fixingMargin = true;
    // documentMargin() é um número guardado à parte que o desfazer não atualiza;
    // a margem que vale é a do quadro raiz. Acerta os dois.
    auto apply = [doc, margin]() {
        doc->setDocumentMargin(margin);
        if (!qFuzzyCompare(liveMargin(doc), margin)) {
            QTextFrameFormat f = doc->rootFrame()->frameFormat();
            f.setMargin(margin);
            doc->rootFrame()->setFrameFormat(f);
        }
    };
    apply();
    doc->clearUndoRedoStacks();
    doc->setModified(wasModified);   // margem de vista não é edição do texto
    m_fixingMargin = false;
}

void SpellEditor::extendScrollToLastPage()
{
    if (m_adjustingRange) return;
    const bool tw = lineHeld();
    if (!m_pageMode && !tw) return;
    QScrollBar* sb = verticalScrollBar();
    // Onde a rolagem termina sem o modo máquina: no pé da última folha (modo de
    // página) ou na última linha. Calculado do zero, nunca a partir da barra
    // (que já pode estar esticada por nós).
    int natural;
    if (m_pageMode) {
        const int pitch = pagePitch();
        natural = qMax(0, sheetsIn(document(), pitch) * pitch - viewport()->height());
    } else {
        natural = qMax(0, qCeil(document()->documentLayout()->documentSize().height()) - viewport()->height());
    }
    if (!tw) {
        if (sb->maximum() >= natural) return;
        m_adjustingRange = true;
        sb->setRange(0, natural);
        m_adjustingRange = false;
        return;
    }
    // Meia tela antes do começo e depois do fim: a primeira e a última linha
    // também chegam ao meio. O vazio rola junto com o texto (valor negativo da
    // barra = o texto desce), sem faixa parada na tela.
    const int reach = holdY();
    const int lo = -reach, hi = natural + qMax(0, viewport()->height() - reach);
    if (sb->minimum() == lo && sb->maximum() == hi) return;
    m_adjustingRange = true;
    sb->setRange(lo, hi);
    m_adjustingRange = false;
}

bool SpellEditor::typewriterOn() const
{
    // Com a Penina (ou um tema de roteiro) a máquina já faz isso do jeito dela.
    return TypewriterMode::enabled() && !TypewriterMode::blockedByTheme();
}

void SpellEditor::typewriterCenter(bool animate)
{
    if (!lineHeld() || !isVisible()) return;
    extendScrollToLastPage();
    QScrollBar* sb = verticalScrollBar();
    const QRect cr = cursorRect();
    const int target = qBound(sb->minimum(), sb->value() + cr.center().y() - holdY(), sb->maximum());
    if (m_twAnim) m_twAnim->stop();
    if (qAbs(target - sb->value()) < 2) return;
    // Pulo grande (Ctrl+Home, outra página): vai direto. Linha a linha: desliza.
    if (!animate || qAbs(target - sb->value()) > viewport()->height()) {
        sb->setValue(target);
        return;
    }
    if (!m_twAnim) {
        m_twAnim = new QVariantAnimation(this);
        m_twAnim->setDuration(120);
        m_twAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_twAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            verticalScrollBar()->setValue(v.toInt());
        });
    }
    m_twAnim->setStartValue(sb->value());
    m_twAnim->setEndValue(target);
    m_twAnim->start();
}

void SpellEditor::typewriterToggled()
{
    if (m_twAnim) m_twAnim->stop();
    if (lineHeld()) {
        typewriterCenter(true);
        return;
    }
    dropExtendedRange();
}

void SpellEditor::setHoldLine(int viewportY)
{
    viewportY = viewportY < 0 ? -1 : viewportY;
    if (viewportY == m_holdLineY) return;
    m_holdLineY = viewportY;
    if (m_twAnim && !lineHeld()) m_twAnim->stop();
    if (lineHeld()) extendScrollToLastPage();
    else dropExtendedRange();
}

void SpellEditor::dropExtendedRange()
{
    // Desligou: a barra volta à conta do Qt (o valor negativo é cortado sozinho).
    if (QAbstractTextDocumentLayout* lay = document()->documentLayout())
        emit lay->documentSizeChanged(lay->documentSize());
    QScrollBar* sb = verticalScrollBar();
    if (sb->minimum() < 0) {
        m_adjustingRange = true;
        sb->setRange(0, qMax(0, sb->maximum()));
        m_adjustingRange = false;
    }
    extendScrollToLastPage();
}

QList<QRect> SpellEditor::paperRects(const QRect& area) const
{
    QList<QRect> out;
    if (!m_pageMode) return out;
    const int pitch = pagePitch();
    const int paperH = paperHeight();
    // y do documento → y do editor.
    const int off = viewport()->y() - verticalScrollBar()->value();
    const int first = qMax(0, (area.top() - off) / pitch);
    const int last = (area.bottom() - off) / pitch;
    for (int k = first; k <= last; ++k) {
        const QRect r(0, off + k * pitch, width(), paperH);
        if (r.intersects(area)) out << r;
    }
    return out;
}

void SpellEditor::paintPaper(QPainter& p, const QRect& area)
{
    const QList<QRect> pages = paperRects(area);
    for (const QRect& r : pages) p.fillRect(r.intersected(area), m_paperColor);
    // O fundo da folha (imagem/cor do capítulo ou do tema) só dentro das folhas.
    if (m_underlay && !pages.isEmpty()) {
        QRegion clip;
        for (const QRect& r : pages) clip += r;
        p.save();
        p.setClipRegion(clip.intersected(area), Qt::IntersectClip);
        m_underlay(p, area);
        p.restore();
    }
}

void SpellEditor::changeEvent(QEvent* event)
{
    QTextEdit::changeEvent(event);
    if (m_pageMode && (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange))
        applyPageLayout();
}

void SpellEditor::setScreenplayMode(bool on)
{
    // Documento trocado (applyEditorStyle roda a cada abertura): a linha
    // digitada era do documento anterior.
    m_typedBlock = QTextCursor();
    if (m_screenplayMode == on) return;
    m_screenplayMode = on;
    updateScreenplayColumn();
}

void SpellEditor::resizeEvent(QResizeEvent* event)
{
    QTextEdit::resizeEvent(event);
    updateScreenplayColumn();
    // O QTextEdit acabou de pôr a altura da página em -1 (sem folhas).
    if (m_pageMode) applyPageLayout();
}

void SpellEditor::updateScreenplayColumn()
{
    QMargins m = m_pageMargins;
    if (m_pageMode) {
        // As folhas rolam de ponta a ponta: sem respiro em cima e embaixo (a
        // margem da folha é a do documento). Dos lados fica a margem escolhida:
        // a MainWindow troca o padding do QSS pra o texto não mudar de lugar.
        m.setTop(0);
        m.setBottom(0);
    } else {
        m.setTop(m.top() + m_typistTop);
        if (m_typistBottom >= 0) m.setBottom(m_typistBottom);
    }
    if (m_screenplayMode) {
        // Largura que o texto teria só com a margem da página.
        const QMargins cur = viewportMargins();
        const int baseWidth = viewport()->width() + cur.left() + cur.right() - m.left() - m.right();
        const int column = qCeil(ScreenplayFormat::columnWidthPx() + 2 * document()->documentMargin());
        const int extra = qMax(0, baseWidth - column);
        m.setLeft(m.left() + extra / 2);
        m.setRight(m.right() + extra - extra / 2);
    }
    if (m != viewportMargins()) setViewportMargins(m);
}

void SpellEditor::setSpellChecker(SpellChecker* checker)
{
    if (m_checker) disconnect(m_checker, nullptr, this, nullptr);
    m_checker = checker;
    // Idioma trocado ou palavra aprendida: "nome que também é palavra comum"
    // depende do dicionário.
    if (m_checker) connect(m_checker, &SpellChecker::changed, this, &SpellEditor::rebuildAutocorrectNames);
    rebuildAutocorrectNames();
}

void SpellEditor::setAutocorrectNames(const QStringList& names)
{
    if (names == m_autocorrectSource) return;
    m_autocorrectSource = names;
    rebuildAutocorrectNames();
}

void SpellEditor::rebuildAutocorrectNames()
{
    SpellChecker* checker = m_checker;
    m_autocorrect.setNames(m_autocorrectSource, [checker](const QString& w) {
        return checker && checker->isEnabled() && checker->isCorrect(w);
    });
}

namespace {
// Letra de palavra pra autocorreção: letras, acentos soltos e o apóstrofo do
// possessivo ("Wallidon's").
bool isNameChar(QChar c)
{
    return c.isLetter() || c.isMark() || c == QLatin1Char('\'') || c == QChar(0x2019);
}
}

SpellEditor::NameFix SpellEditor::nameFixBeforeKey(QKeyEvent* event) const
{
    if (!NameAutocorrect::enabledSetting() || m_autocorrect.isEmpty()) return {};
    if (!m_checker || !m_checker->isEnabled() || isReadOnly() || event->isAutoRepeat()) return {};
    if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) return {};

    // Só a tecla que TERMINA a palavra: espaço, Enter, pontuação, travessão,
    // aspas. Apóstrofo e hífen continuam a palavra.
    bool ends = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (!ends && event->text().size() == 1) {
        const QChar c = event->text().at(0);
        ends = !isNameChar(c) && !c.isDigit() && c != QLatin1Char('-') && c != QLatin1Char('_')
               && (c.isSpace() || c.isPunct() || c.isSymbol());
    }
    if (!ends) return {};

    const QTextCursor cur = textCursor();
    if (cur.hasSelection()) return {};
    const QString text = cur.block().text();
    const int end = cur.positionInBlock();
    if (end < text.size() && isNameChar(text.at(end))) return {};   // cursor no meio da palavra
    int start = end;
    while (start > 0 && isNameChar(text.at(start - 1))) --start;
    // Aspas simples abrindo a fala não fazem parte do nome.
    while (start < end && (text.at(start) == QLatin1Char('\'') || text.at(start) == QChar(0x2019))) ++start;
    if (end - start < 3) return {};
    if (start > 0 && (text.at(start - 1).isDigit() || text.at(start - 1) == QLatin1Char('-'))) return {};

    const QString word = text.mid(start, end - start);
    if (m_checker->isCorrect(word)) return {};
    const QString fixed = m_autocorrect.correctionFor(word);
    if (fixed.isEmpty()) return {};
    return { cur.block().position() + start, word, fixed, -1 };
}

void SpellEditor::applyNameFix(const NameFix& fix)
{
    QTextCursor c(document());
    c.setPosition(fix.start);
    c.setPosition(fix.start + fix.typed.size(), QTextCursor::KeepAnchor);
    const QString now = c.selectedText();
    // A tecla pode ter mexido na palavra (o roteiro põe o Personagem em caixa
    // alta no Enter): segue valendo se for a mesma palavra.
    if (now.compare(fix.typed, Qt::CaseInsensitive) != 0) return;
    QString fixed = fix.fixed;
    if (now != fix.typed && now.size() > 1 && now == now.toUpper()) fixed = fixed.toUpper();

    c.beginEditBlock();
    c.insertText(fixed);
    c.endEditBlock();
    m_lastNameFix = { fix.start, now, fixed, textCursor().position() };
    m_pulseText = fixed;
    pulseRange(fix.start, fixed.size());
}

bool SpellEditor::revertNameFix(QKeyEvent* event)
{
    if (m_lastNameFix.start < 0) return false;
    if (event->key() != Qt::Key_Backspace || event->modifiers() != Qt::NoModifier) return false;
    const NameFix fix = m_lastNameFix;
    m_lastNameFix = NameFix();
    const QTextCursor cur = textCursor();
    if (cur.hasSelection() || cur.position() != fix.cursorAfter) return false;

    QTextCursor c(document());
    c.setPosition(fix.start);
    c.setPosition(fix.start + fix.fixed.size(), QTextCursor::KeepAnchor);
    if (c.selectedText() != fix.fixed) return false;
    c.beginEditBlock();
    c.insertText(fix.typed);
    c.endEditBlock();
    m_pulseLength = 0;
    if (m_pulseAnim) m_pulseAnim->stop();
    viewport()->update();
    // A pessoa quis essa palavra: o projeto passa a aceitá-la, sem sublinhado
    // vermelho e sem nova correção.
    if (m_checker) m_checker->addToPersonalDictionary(NameAutocorrect::withoutPossessive(fix.typed));
    return true;
}

void SpellEditor::pulseRange(int start, int length)
{
    m_pulseStart = start;
    m_pulseLength = length;
    if (!m_pulseAnim) {
        m_pulseAnim = new QVariantAnimation(this);
        m_pulseAnim->setStartValue(0.0);
        m_pulseAnim->setEndValue(1.0);
        m_pulseAnim->setDuration(700);
        connect(m_pulseAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            // Sobe rápido e apaga devagar.
            const qreal t = v.toReal();
            m_pulse = t < 0.18 ? t / 0.18 : 1.0 - (t - 0.18) / 0.82;
            viewport()->update();
        });
        connect(m_pulseAnim, &QVariantAnimation::finished, this, [this]() {
            m_pulseLength = 0;
            viewport()->update();
        });
    }
    m_pulseAnim->stop();
    if (PanelMotion::enabled()) {
        m_pulseAnim->start();
    } else {
        // Sem animações: o realce aparece e some, sem esmaecer.
        m_pulse = 0.8;
        viewport()->update();
        QTimer::singleShot(450, this, [this]() { m_pulseLength = 0; viewport()->update(); });
    }
}

bool SpellEditor::canInsertFromMimeData(const QMimeData* source) const
{
    if (m_imageMimeHandler && EditorImages::canInsert(source)) return true;
    return QTextEdit::canInsertFromMimeData(source);
}

// Arquivo arrastado do Explorer: sempre COPIAR. Se o editor aceitasse como
// "mover", o Windows poderia apagar o arquivo de origem depois de soltar.
void SpellEditor::dragEnterEvent(QDragEnterEvent* event)
{
    QTextEdit::dragEnterEvent(event);
    if (m_imageMimeHandler && EditorImages::canInsert(event->mimeData())) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void SpellEditor::dragMoveEvent(QDragMoveEvent* event)
{
    QTextEdit::dragMoveEvent(event);
    if (m_imageMimeHandler && EditorImages::canInsert(event->mimeData())) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void SpellEditor::dropEvent(QDropEvent* event)
{
    if (m_imageMimeHandler && EditorImages::canInsert(event->mimeData())) {
        QDragLeaveEvent leave;
        QTextEdit::dragLeaveEvent(&leave);   // apaga o cursor de arraste
        setTextCursor(cursorForPosition(event->position().toPoint()));
        insertFromMimeData(event->mimeData());
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }
    QTextEdit::dropEvent(event);
}

void SpellEditor::insertFromMimeData(const QMimeData* source)
{
    if (m_imageMimeHandler && EditorImages::canInsert(source)
        && m_imageMimeHandler(source)) {
        return;
    }
    const int from = textCursor().selectionStart();
    QTextEdit::insertFromMimeData(source);
    emit pasted(from, textCursor().position());
}

void SpellEditor::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_contextOverride && m_contextOverride(event->pos(), event->globalPos())) {
        event->accept();
        return;
    }
    QMenu* menu = createStandardContextMenu(event->pos());

    // Marcador de inserção — tudo que adicionamos (spell + glossário) vai antes
    // das ações padrão (Undo, Cut, Copy...).
    QAction* stdAnchor = menu->actions().isEmpty() ? nullptr : menu->actions().first();

    if (m_checker && m_checker->isEnabled()) {
        QTextCursor cursor = cursorForPosition(event->pos());
        cursor.select(QTextCursor::WordUnderCursor);
        const QString word = cursor.selectedText();

        if (!word.isEmpty() && !m_checker->isCorrect(word)) {
            const QStringList suggestions = m_checker->suggest(word);

            QAction* firstStandardAction = menu->actions().isEmpty()
                ? nullptr : menu->actions().first();

            QFont boldFont;
            boldFont.setBold(true);

            // Insere as sugestões no topo do menu, em ordem.
            if (suggestions.isEmpty()) {
                QAction* noSugg = new QAction(tr("(sem sugestões)"), menu);
                noSugg->setEnabled(false);
                menu->insertAction(firstStandardAction, noSugg);
            } else {
                const int n = qMin(kMaxSuggestions, suggestions.size());
                for (int i = 0; i < n; ++i) {
                    const QString suggestion = suggestions.at(i);
                    QAction* act = new QAction(suggestion, menu);
                    act->setFont(boldFont);
                    connect(act, &QAction::triggered, this, [this, cursor, suggestion]() mutable {
                        cursor.beginEditBlock();
                        cursor.insertText(suggestion);
                        cursor.endEditBlock();
                    });
                    menu->insertAction(firstStandardAction, act);
                }
            }

            // Ações específicas da palavra: adicionar / ignorar (uma vez nesta sessão).
            menu->insertSeparator(firstStandardAction);

            QAction* addAct = new QAction(tr("Adicionar \"%1\" ao dicionário").arg(word), menu);
            connect(addAct, &QAction::triggered, this, [this, word]() {
                if (m_checker) m_checker->addToPersonalDictionary(word);
            });
            menu->insertAction(firstStandardAction, addAct);

            menu->insertSeparator(firstStandardAction);
        }
    }

    // "Sinônimos de..." — só faz sentido para UMA palavra: o dicionário é
    // indexado por verbete, não por expressão.
    {
        QString word;
        QTextCursor target = textCursor();
        const bool hadSelection = target.hasSelection();
        if (!hadSelection) {
            target = cursorForPosition(event->pos());
            target.select(QTextCursor::WordUnderCursor);
        }
        word = target.selectedText().trimmed();
        word.remove(QChar(0x2029));

        if (!word.isEmpty() && !word.contains(QLatin1Char(' '))) {
            const QPoint globalPos = event->globalPos();
            // Selecionar antes de qualquer ação: o autor vê o que vai ser
            // trocado, e quem recebe o sinal só mexe no cursor atual em vez de
            // recalcular a posição do clique.
            auto ensureSelected = [this, target, hadSelection]() {
                if (!hadSelection) setTextCursor(target);
            };

            const QStringList quick = m_synProvider ? m_synProvider(word) : QStringList();

            auto* synMenu = new QMenu(tr("Sinônimos"), menu);
            for (const QString& s : quick) {
                QAction* a = synMenu->addAction(s);
                connect(a, &QAction::triggered, this, [this, s, ensureSelected]() {
                    ensureSelected();
                    emit synonymChosen(s);
                });
            }
            if (!quick.isEmpty() && m_fullSynonyms) synMenu->addSeparator();

            if (m_fullSynonyms) {
            QAction* moreAct = synMenu->addAction(
                quick.isEmpty() ? tr("Procurar sinônimos...") : tr("Todos os sinônimos..."));
            connect(moreAct, &QAction::triggered, this, [this, word, globalPos, ensureSelected]() {
                ensureSelected();
                emit synonymsRequested(word, globalPos);
            });
            }

            if (!synMenu->actions().isEmpty()) menu->insertMenu(stdAnchor, synMenu);
        }
    }

    // "Adicionar ao Glossário..." — SEMPRE disponível, mesmo sem seleção.
    // Usa a seleção atual ou, se vazia, a palavra sob o cursor. Inserido logo
    // antes das ações padrão (Undo, Cut, Copy...). Trim de paragraph-separator
    // ( ) e whitespace pra label não vir vazia com "lixo".
    {
        QString glossarySeed;
        QTextCursor selCursor = textCursor();
        if (selCursor.hasSelection()) {
            glossarySeed = selCursor.selectedText();
        } else {
            QTextCursor probe = cursorForPosition(event->pos());
            probe.select(QTextCursor::WordUnderCursor);
            glossarySeed = probe.selectedText();
        }
        glossarySeed = glossarySeed.trimmed();
        glossarySeed.remove(QChar(0x2029));

        const QString label = glossarySeed.isEmpty()
            ? tr("Adicionar ao Glossário...")
            : tr("Adicionar \"%1\" ao Glossário...").arg(glossarySeed.left(40));
        QAction* glsAct = new QAction(label, menu);
        const QPoint globalPos = event->globalPos();
        const QString seedCopy = glossarySeed;
        connect(glsAct, &QAction::triggered, this, [this, seedCopy, globalPos]() {
            emit addToGlossaryRequested(seedCopy, globalPos);
        });
        menu->insertAction(stdAnchor, glsAct);
        menu->insertSeparator(stdAnchor);
    }

    // "Ler em voz alta" — ferramenta de revisão: ouvir o texto denuncia frase
    // truncada e diálogo que não soa natural. Com seleção lê só o trecho; sem
    // seleção, lê do clique até o fim (não do começo do documento — quem está
    // revisando quer continuar de onde parou).
    {
        QTextCursor sel = textCursor();
        const bool hasSel = sel.hasSelection();
        const int start = hasSel ? sel.selectionStart()
                                 : cursorForPosition(event->pos()).position();
        const int end = hasSel ? sel.selectionEnd() : -1;

        QAction* readAct = new QAction(
            hasSel ? tr("Ler seleção em voz alta") : tr("Ler em voz alta a partir daqui"),
            menu);
        connect(readAct, &QAction::triggered, this, [this, start, end]() {
            emit readAloudRequested(start, end);
        });
        menu->insertAction(stdAnchor, readAct);
        menu->insertSeparator(stdAnchor);
    }

    menu->exec(event->globalPos());
    delete menu;
}

void SpellEditor::mousePressEvent(QMouseEvent* event)
{
    m_lastNameFix = NameFix();
    // Ctrl+clique num link de referência abre o doc no RefMenu (não posiciona cursor).
    if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ControlModifier)) {
        const QString href = anchorAt(event->pos());
        if (isRefHref(href)) {
            emit refHighlightRequested(false);   // o clique vai tirar o foco; limpa o realce
            emit refActivated(href);
            event->accept();
            return;
        }
    }
    QTextEdit::mousePressEvent(event);
}

// As margens em volta da área de texto são do próprio editor (o viewport é
// filho): o fundo da folha é pintado nelas depois da cor da página, sem
// passar por cima do viewport (ele pinta o seu pedaço sozinho).
bool SpellEditor::event(QEvent* e)
{
    const bool r = QTextEdit::event(e);
    if (e->type() == QEvent::Paint && (m_underlay || m_pageMode)) {
        const QRegion margins = static_cast<QPaintEvent*>(e)->region() - QRegion(viewport()->geometry());
        if (!margins.isEmpty()) {
            QPainter p(this);
            p.setClipRegion(margins);
            if (m_pageMode) paintPaper(p, margins.boundingRect());
            else m_underlay(p, margins.boundingRect());
        }
    }
    return r;
}

// Letra capitular: o realce deixou no texto um espaço invisível marcado
// (DropCap::MarkProperty); aqui a letra grande é desenhada por cima, na linha
// de base da primeira linha do parágrafo.
void SpellEditor::paintDropCaps(const QRect& area)
{
    QVector<QRect> painted;
    QVector<QRgb> paintedColors;
    const int top = verticalScrollBar()->value();
    const QTextBlock first = cursorForPosition(QPoint(0, 0)).block();
    const QTextBlock last = cursorForPosition(QPoint(0, viewport()->height())).block();
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QTextLayout* layout = b.layout();
        if (layout && layout->lineCount() > 0) {
            for (const QTextLayout::FormatRange& r : layout->formats()) {
                if (!r.format.boolProperty(DropCap::MarkProperty)) continue;
                const QFont font = qvariant_cast<QFont>(r.format.property(DropCap::FontProperty));
                const QString text = r.format.stringProperty(DropCap::TextProperty);
                // A cor do texto como ele aparece: a do trecho, ou a que uma camada
                // por cima pinta (o modo foco acende o parágrafo atual assim).
                const int at = b.position() + r.start;
                QTextCursor c(b);
                c.setPosition(at + 1);
                QBrush ink = c.charFormat().foreground();
                for (const QTextEdit::ExtraSelection& sel : extraSelections()) {
                    if (sel.cursor.selectionStart() <= at && at < sel.cursor.selectionEnd()
                        && sel.format.hasProperty(QTextFormat::ForegroundBrush))
                        ink = sel.format.foreground();
                }
                const QColor color = ink.style() != Qt::NoBrush ? ink.color() : palette().color(QPalette::Text);
                const QTextLine line = layout->lineForTextPosition(r.start);
                if (!line.isValid()) break;
                const QRectF blockRect = document()->documentLayout()->blockBoundingRect(b);
                const QPointF origin(blockRect.left() + line.cursorToX(r.start) - horizontalScrollBar()->value(),
                                     blockRect.top() + line.y() + line.ascent() - top);
                const QRect box = QFontMetricsF(font).boundingRect(text).translated(origin).toAlignedRect().adjusted(-2, -2, 2, 2);
                painted.append(box);
                paintedColors.append(color.rgba());
                if (!box.intersects(area)) break;
                p.setFont(font);
                p.setPen(color);
                p.drawText(origin, text);
                break;
            }
        }
        if (b == last) break;
    }
    // A letra passa do alto da linha: se ela mudou de lugar, o pedaço antigo
    // fora da linha não seria repintado sozinho.
    // Idem quando muda a cor (o modo foco acende outro parágrafo).
    if (painted != m_dropCapRects || paintedColors != m_dropCapColors) {
        m_dropCapColors = paintedColors;
        QRegion dirty;
        for (const QRect& r : std::as_const(m_dropCapRects)) dirty += r;
        for (const QRect& r : std::as_const(painted)) dirty += r;
        m_dropCapRects = painted;
        if (!dirty.isEmpty()) QTimer::singleShot(0, viewport(), [vp = QPointer<QWidget>(viewport()), dirty]() {
            if (vp) vp->update(dirty);
        });
    }
}

void SpellEditor::paintEvent(QPaintEvent* event)
{
    if (m_beforePaint) m_beforePaint();
    if (m_pageMode) {
        QPainter under(viewport());
        const QPoint at = viewport()->pos();
        under.translate(-at);
        paintPaper(under, event->rect().translated(at));
    } else if (m_underlay) {
        QPainter under(viewport());
        const QPoint at = viewport()->pos();
        under.translate(-at);
        m_underlay(under, event->rect().translated(at));
    }
    QTextEdit::paintEvent(event);
    paintDropCaps(event->rect());
    if (m_pulseLength > 0 && m_pulse > 0
        && m_pulseStart + m_pulseLength < document()->characterCount()) {
        QTextCursor a(document());
        a.setPosition(m_pulseStart);
        a.setPosition(m_pulseStart + m_pulseLength, QTextCursor::KeepAnchor);
        // Texto trocado no meio do pulsar (outro capítulo, desfazer): não pinta.
        if (a.selectedText() != m_pulseText) m_pulseLength = 0;
        a.setPosition(m_pulseStart);
        const QRect r1 = cursorRect(a);
        a.setPosition(m_pulseStart + m_pulseLength);
        const QRect r2 = cursorRect(a);
        if (m_pulseLength > 0 && r1.top() == r2.top() && r2.left() > r1.left()) {
            QPainter p(viewport());
            p.setRenderHint(QPainter::Antialiasing);
            QColor c = palette().color(QPalette::Highlight);
            c.setAlphaF(0.38 * m_pulse);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawRoundedRect(QRectF(r1.left() - 2, r1.top(), r2.left() - r1.left() + 4, r1.height()), 3, 3);
        }
    }
    if (!m_overlay) return;
    QPainter p(viewport());
    m_overlayTips = m_overlay(p, event->rect());
}

void SpellEditor::mouseMoveEvent(QMouseEvent* event)
{
    // Tooltip das quebras de cena ("Cena 2 · A carta · Dia 4, noite").
    for (const auto& t : std::as_const(m_overlayTips))
        if (t.first.contains(event->pos())) { QToolTip::showText(event->globalPosition().toPoint(), t.second, viewport(), t.first); break; }

    // Com Ctrl segurado, mostra a mãozinha sobre links de referência.
    if (event->modifiers() & Qt::ControlModifier) {
        const QString href = anchorAt(event->pos());
        viewport()->setCursor(isRefHref(href) ? Qt::PointingHandCursor : Qt::IBeamCursor);
    }
    QTextEdit::mouseMoveEvent(event);
}

namespace {
// Maiusculiza o texto do bloco ao sair dele (Cena/Personagem/Transição são
// sempre em caixa alta na convenção de roteiro) — no momento de sair da linha,
// não a cada tecla.
void uppercaseBlockIfNeeded(const QTextBlock& block, ScreenplayElement element)
{
    if (!block.isValid() || !ScreenplayFormat::isUppercaseElement(element)) return;
    const QString text = block.text();
    const QString upper = text.toUpper();
    if (text.isEmpty() || text == upper) return;
    QTextCursor c(block);
    c.movePosition(QTextCursor::StartOfBlock);
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    c.insertText(upper);
}
}

QSet<QString> SpellEditor::screenplayCuesWithDocument() const
{
    QSet<QString> cues = m_screenplayCues;
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        if (ScreenplayFormat::detect(b.blockFormat(), b.text()) == ScreenplayElement::Character) {
            const QString cue = ScreenplayFormat::cueName(b.text()).toUpper();
            if (!cue.isEmpty()) cues.insert(cue);
        }
    }
    return cues;
}

void SpellEditor::onScreenplayCursorMoved()
{
    if (!m_screenplayMode || m_uppercasing || m_typedBlock.isNull()) return;
    if (m_typedBlock.document() != document()) { m_typedBlock = QTextCursor(); return; }
    const QTextBlock typed = m_typedBlock.block();
    if (typed == textCursor().block()) return;
    m_typedBlock = QTextCursor();
    m_uppercasing = true;
    const ScreenplayElement el = ScreenplayFormat::detect(typed.blockFormat(), typed.text());
    const ScreenplayElement finished = ScreenplayFormat::refineOnEnter(
        el, typed.text(), el == ScreenplayElement::Action ? screenplayCuesWithDocument() : QSet<QString>());
    if (finished != el) {
        QTextCursor tc(typed);
        ScreenplayFormat::applyBlockFormat(tc, finished);
    }
    uppercaseBlockIfNeeded(typed, finished);
    m_uppercasing = false;
    emit screenplayLineFinished();
}

bool SpellEditor::screenplayKeyPress(QKeyEvent* event)
{
    if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier)) return false;
    QTextCursor cur = textCursor();
    const ScreenplayElement current = ScreenplayFormat::detect(cur.blockFormat(), cur.block().text());

    if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
        const bool back = event->key() == Qt::Key_Backtab || (event->modifiers() & Qt::ShiftModifier);
        ScreenplayFormat::applyBlockFormat(cur, ScreenplayFormat::cycleElement(current, back));
        setTextCursor(cur);
        emit screenplayElementChanged();
        return true;
    }

    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && !(event->modifiers() & Qt::ShiftModifier)) {
        // Enter numa linha vazia que não é Ação só troca a linha pra Ação — é
        // a saída quando o Enter anterior abriu um elemento que você não quer.
        if (!cur.hasSelection() && cur.block().text().trimmed().isEmpty()
            && current != ScreenplayElement::Action) {
            ScreenplayFormat::applyBlockFormat(cur, ScreenplayElement::Action);
            setTextCursor(cur);
            emit screenplayElementChanged();
            return true;
        }
        ScreenplayElement finished = ScreenplayFormat::refineOnEnter(
            current, cur.block().text(),
            current == ScreenplayElement::Action ? screenplayCuesWithDocument() : QSet<QString>());
        if (finished != current) ScreenplayFormat::applyBlockFormat(cur, finished);
        m_uppercasing = true;
        uppercaseBlockIfNeeded(cur.block(), finished);
        m_uppercasing = false;
        m_typedBlock = QTextCursor();
        QTextEdit::keyPressEvent(event); // insere a quebra de bloco
        QTextCursor after = textCursor();
        ScreenplayFormat::applyBlockFormat(after, ScreenplayFormat::nextElement(finished));
        setTextCursor(after);
        emit screenplayElementChanged();
        if (finished == ScreenplayElement::Scene) emit screenplayLineFinished();
        return true;
    }

    // "(" no começo de uma fala vazia abre os Parênteses, como nos programas de roteiro.
    if (event->text() == QLatin1String("(") && current == ScreenplayElement::Dialogue
        && cur.block().text().isEmpty()) {
        ScreenplayFormat::applyBlockFormat(cur, ScreenplayElement::Parenthetical);
        setTextCursor(cur);
        emit screenplayElementChanged();
    }
    return false;
}

void SpellEditor::keyPressEvent(QKeyEvent* event)
{
    if (m_keyInterceptor && m_keyInterceptor(event)) return;
    if (event->key() == Qt::Key_Control && !event->isAutoRepeat())
        emit refHighlightRequested(true);   // "modo ver os links"

    if (revertNameFix(event)) return;
    // Qualquer outra tecla (fora Shift/Ctrl/Alt sozinhos) encerra a chance de desfazer.
    const int k = event->key();
    if (k != Qt::Key_Shift && k != Qt::Key_Control && k != Qt::Key_Alt && k != Qt::Key_Meta && k != Qt::Key_AltGr)
        m_lastNameFix = NameFix();

    const NameFix fix = nameFixBeforeKey(event);
    const int posBefore = textCursor().position();
    const int revBefore = document()->revision();
    handleKey(event);
    if (fix.start >= 0) applyNameFix(fix);
    // Modo máquina de escrever: a tecla que escreveu ou andou com o cursor puxa a linha pro meio.
    if (lineHeld() && (textCursor().position() != posBefore || document()->revision() != revBefore))
        typewriterCenter(true);
}

void SpellEditor::inputMethodEvent(QInputMethodEvent* event)
{
    QTextEdit::inputMethodEvent(event);
    // O ditado do Windows (Win+H) e os acentos compostos chegam por aqui.
    if (lineHeld() && !event->commitString().isEmpty()) typewriterCenter(true);
}

void SpellEditor::wheelEvent(QWheelEvent* event)
{
    // A roda manda: a linha só volta pro meio na próxima tecla.
    if (m_twAnim) m_twAnim->stop();
    QTextEdit::wheelEvent(event);
}

void SpellEditor::handleKey(QKeyEvent* event)
{
    if (m_screenplayMode) {
        if (screenplayKeyPress(event)) return;
        QTextEdit::keyPressEvent(event);
        if (!event->text().isEmpty() && event->text().at(0).isPrint())
            m_typedBlock = QTextCursor(textCursor().block());
        return;
    }

    QTextEdit::keyPressEvent(event);
}

void SpellEditor::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Control && !event->isAutoRepeat())
        emit refHighlightRequested(false);
    QTextEdit::keyReleaseEvent(event);
}

void SpellEditor::focusOutEvent(QFocusEvent* event)
{
    // Sem foco, o keyRelease do Ctrl não chega — limpa o realce pra não ficar preso.
    emit refHighlightRequested(false);
    m_lastNameFix = NameFix();
    QTextEdit::focusOutEvent(event);
}
