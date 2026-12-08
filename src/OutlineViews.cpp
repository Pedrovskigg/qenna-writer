#include "OutlineViews.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>
#include <cmath>

using Tracks::alpha;
using Tracks::mix;

namespace {

QString num(int n) { return QLocale().toString(n); }

int dialoguePct(const OutlineCardData& d)
{
    if (d.dialogueWords < 0 || d.words <= 0) return 0;
    return qRound(100.0 * qBound(0, d.dialogueWords, d.words) / d.words);
}

// Texto com o ascent centrado na faixa [top, top+h].
void drawTextMid(QPainter* p, qreal x, qreal top, qreal h, const QString& s, const QFont& f)
{
    const QFontMetricsF fm(f);
    p->setFont(f);
    p->drawText(QPointF(x, top + (h + fm.ascent() - fm.descent()) / 2.0), s);
}

} // namespace

namespace OutlineDraw {

Colors Colors::current()
{
    const Tracks::Palette pal = Tracks::Palette::onPanels();
    Colors c;
    c.page = pal.page;
    c.panel = pal.panel;
    c.ink = pal.ink;
    c.bright = pal.bright;
    c.mute = pal.muted;
    c.dim = pal.dim;
    c.accent = pal.accent;
    // Bordas neutras, tiradas da tinta: a borda de painel de alguns temas é
    // colorida (a do Grace é laranja) e, repetida em cada cartão e bloco,
    // vira uma grade de contornos berrando.
    c.edge = mix(pal.ink, pal.page, 0.13);
    c.edge2 = mix(pal.ink, pal.page, 0.26);
    c.card = mix(pal.ink, pal.page, 0.055);
    c.soft = mix(pal.ink, pal.page, 0.88);
    // Diálogo: um tom entre o destaque e o vermelho do tema, pra não
    // confundir com nenhuma cor de status (que usa aviso/info/sucesso).
    c.dial = mix(pal.accent, pal.danger, 0.55);
    // "Parte clara" da régua: clareia o segmento em qualquer tema.
    c.light = pal.page.lightnessF() > 0.55 ? QColor(255, 255, 255, 150) : QColor(255, 255, 255, 50);
    return c;
}

QString pillText(const OutlineCardData& d)
{
    return d.statusLabel.isEmpty() ? QCoreApplication::translate("OutlinePanel", "sem estágio") : d.statusLabel;
}

qreal pillWidth(const OutlineCardData& d)
{
    const QFontMetricsF fm(Tracks::uiFont(11));
    return 16 + (d.statusLabel.isEmpty() ? 0 : 11) + fm.horizontalAdvance(pillText(d));
}

void drawPill(QPainter* p, const QRectF& r, const OutlineCardData& d, const Colors& c)
{
    const bool none = d.statusLabel.isEmpty();
    const QColor col = none ? c.dim : QColor(d.statusColor);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    QPen pen(col, 1);
    if (none) pen.setStyle(Qt::DashLine);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
    const QRectF rr = r.adjusted(0.5, 0.5, -0.5, -0.5);
    p->drawRoundedRect(rr, rr.height() / 2, rr.height() / 2);
    qreal x = r.left() + 8;
    if (!none) {
        p->setPen(Qt::NoPen);
        p->setBrush(col);
        p->drawEllipse(QPointF(x + 3, r.center().y()), 3, 3);
        x += 11;
    }
    p->setPen(col);
    drawTextMid(p, x, r.top(), r.height(), pillText(d), Tracks::uiFont(11));
    p->restore();
}

qreal metaFlow(QPainter* p, const QRectF& r, const OutlineCardData& d, MetaStyle st, const Colors& c)
{
    struct It { int kind; QString text; qreal w; };
    const QFont mono = Tracks::monoFont(11.5);
    const QFont ui = Tracks::uiFont(12);
    QList<It> items;
    if (!d.timeMarker.isEmpty())
        items << It{ 0, d.timeMarker, QFontMetricsF(mono).horizontalAdvance(d.timeMarker) };
    const QString w = st == MetaStyle::Card ? QCoreApplication::translate("OutlinePanel", "%1 pal.").arg(num(d.words))
                                            : QCoreApplication::translate("OutlinePanel", "%1 palavras").arg(num(d.words));
    items << It{ 1, w, QFontMetricsF(ui).horizontalAdvance(w) };
    if (st == MetaStyle::Wide && d.dialogueWords >= 0 && d.words > 0) {
        const QString s = QCoreApplication::translate("OutlinePanel", "%1% diálogo").arg(dialoguePct(d));
        items << It{ 1, s, QFontMetricsF(ui).horizontalAdvance(s) };
    }
    items << It{ 2, pillText(d), pillWidth(d) };

    constexpr qreal h = 18, hgap = 10, vgap = 4;
    qreal x = r.left(), y = r.top();
    for (const It& it : items) {
        const qreal iw = qMin(it.w, r.width());
        if (x > r.left() && x + iw > r.right()) { x = r.left(); y += h + vgap; }
        if (p) {
            if (it.kind == 2) {
                drawPill(p, QRectF(x, y, iw, h), d, c);
            } else {
                const QFont& f = it.kind == 0 ? mono : ui;
                p->setPen(c.mute);
                drawTextMid(p, x, y, h, QFontMetricsF(f).elidedText(it.text, Qt::ElideRight, iw), f);
            }
        }
        x += iw + hgap;
    }
    return y + h - r.top();
}

qreal drawCast(QPainter* p, const QPointF& tl, const QList<Tracks::Character>& cast,
               qreal size, const QColor& ring, int maxShown)
{
    const int shown = qMin(int(cast.size()), maxShown);
    const qreal step = size - 4;
    for (int i = 0; i < shown; ++i) {
        const QRectF r(tl.x() + i * step, tl.y(), size, size);
        if (p) {
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(Qt::NoPen);
            p->setBrush(ring);
            p->drawEllipse(r.adjusted(-2, -2, 2, 2));
            p->restore();
            Tracks::drawAvatar(p, r, cast.at(i), ring.lightnessF() > 0.5 ? QColor(Qt::white) : QColor(22, 22, 30));
        }
    }
    qreal w = shown > 0 ? (shown - 1) * step + size : 0;
    if (cast.size() > shown) {
        const QString more = QStringLiteral("+%1").arg(cast.size() - shown);
        const QFont f = Tracks::uiFont(11);
        if (p) {
            p->setPen(Colors::current().mute);
            drawTextMid(p, tl.x() + w + 8, tl.y(), size, more, f);
        }
        w += 8 + QFontMetricsF(f).horizontalAdvance(more);
    }
    return w;
}

QString sceneMime() { return QStringLiteral("application/x-qenna-outline-scene"); }
QString chapterMime() { return QStringLiteral("application/x-qenna-outline-chapter"); }

QByteArray packScene(const QString& chapterId, int sceneIndex)
{
    return (chapterId + QLatin1Char('|') + QString::number(sceneIndex)).toUtf8();
}

bool unpackScene(const QByteArray& raw, QString* chapterId, int* sceneIndex)
{
    const QString s = QString::fromUtf8(raw);
    const int bar = s.lastIndexOf(QLatin1Char('|'));
    if (bar <= 0) return false;
    bool ok = false;
    const int idx = s.mid(bar + 1).toInt(&ok);
    if (!ok) return false;
    *chapterId = s.left(bar);
    *sceneIndex = idx;
    return true;
}

} // namespace OutlineDraw

using namespace OutlineDraw;

// ---------------------------------------------------------------------------
// OutlineMetaRow / OutlineCastRow
// ---------------------------------------------------------------------------

OutlineMetaRow::OutlineMetaRow(QWidget* parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void OutlineMetaRow::setCard(const OutlineCardData& d)
{
    m_d = d;
    updateGeometry();
    update();
}

int OutlineMetaRow::heightForWidth(int w) const
{
    return qCeil(metaFlow(nullptr, QRectF(0, 0, qMax(40, w), 1000), m_d, MetaStyle::Wide, Colors::current()));
}

QSize OutlineMetaRow::sizeHint() const { return { 300, heightForWidth(300) }; }

void OutlineMetaRow::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::TextAntialiasing);
    metaFlow(&p, QRectF(rect()), m_d, MetaStyle::Wide, Colors::current());
}

OutlineCastRow::OutlineCastRow(QWidget* parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void OutlineCastRow::setCast(const QList<Tracks::Character>& cast)
{
    m_cast = cast;
    QStringList names;
    for (const auto& c : cast) names << c.name;
    setToolTip(names.join(QStringLiteral(", ")));
    setVisible(!cast.isEmpty());
    updateGeometry();
    update();
}

QSize OutlineCastRow::sizeHint() const
{
    return { qCeil(drawCast(nullptr, QPointF(2, 2), m_cast, 20, QColor(), 10)) + 4, 24 };
}

void OutlineCastRow::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    drawCast(&p, QPointF(2, 2), m_cast, 20, Colors::current().card, 10);
}

// ---------------------------------------------------------------------------
// OutlineRuler
// ---------------------------------------------------------------------------

namespace {
constexpr qreal kRulerPadX = 18;
constexpr qreal kRulerPadTop = 14;
constexpr qreal kRulerLabelH = 16;
constexpr qreal kRulerGapLabel = 8;
constexpr qreal kRulerRowH = 74;
constexpr qreal kRulerPadBottom = 12;
constexpr qreal kBlockTitleH = 22;
} // namespace

OutlineRuler::OutlineRuler(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAcceptDrops(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(int(kRulerPadTop + kRulerLabelH + kRulerGapLabel + kRulerRowH + kRulerPadBottom));
}

QSize OutlineRuler::sizeHint() const { return { qMax(800, minimumWidth()), height() }; }
QSize OutlineRuler::minimumSizeHint() const { return { minimumWidth(), height() }; }

void OutlineRuler::setChapters(const QList<OutlineChapterData>& chapters, int current, int editor,
                               const QList<LegendItem>& legend)
{
    m_ch = chapters;
    m_current = current;
    m_editor = editor;
    m_legend = legend;
    if (m_hover >= m_ch.size()) m_hover = -1;
    computeMinWidths();
    relayout();
    update();
}

QRect OutlineRuler::blockRect(int index) const
{
    if (index < 0 || index >= m_blocks.size()) return {};
    return m_blocks.at(index).toAlignedRect();
}

namespace {
constexpr qreal kBlockGap = 4;
constexpr qreal kBlockMinFloor = 56;    // mesmo título curto: dá pra apontar e ler o número
constexpr qreal kBlockMinCeil = 240;    // título enorme não vira um bloco de meia tela
} // namespace

void OutlineRuler::computeMinWidths()
{
    // Cada bloco precisa caber número + ✎ + título inteiro (pedido do Pe,
    // 08/12: "não deixa eles quebrarem"). Se a soma passar da janela, a régua
    // fica mais larga que ela e rola pro lado.
    m_minW.clear();
    const QFontMetricsF nf(Tracks::monoFont(11));
    const QFontMetricsF tf(Tracks::serifFont(12.5, QFont::DemiBold));
    qreal total = 0;
    for (int i = 0; i < m_ch.size(); ++i) {
        const OutlineCardData& c = m_ch.at(i).card;
        QString numTxt = c.number;
        if (i == m_editor) numTxt += QStringLiteral("✎");
        qreal w = 8 + (numTxt.isEmpty() ? 0 : nf.horizontalAdvance(numTxt) + 5) + tf.horizontalAdvance(c.title) + 10;
        w = qBound(kBlockMinFloor, std::ceil(w), kBlockMinCeil);
        m_minW << w;
        total += w;
    }
    if (!m_ch.isEmpty()) total += kBlockGap * (m_ch.size() - 1);
    setMinimumWidth(int(std::ceil(total + 2 * kRulerPadX)));
}

void OutlineRuler::relayout()
{
    m_blocks.clear();
    const int n = m_ch.size();
    if (n == 0 || m_minW.size() != n) return;
    const QRectF row(kRulerPadX, kRulerPadTop + kRulerLabelH + kRulerGapLabel,
                     qMax(10.0, width() - 2 * kRulerPadX), kRulerRowH);
    const qreal avail = row.width() - kBlockGap * (n - 1);

    // Largura = palavras, respeitando o mínimo de cada um: acha a escala s em
    // que soma(max(mínimo, s × palavras)) enche a régua. Assim a proporção só
    // é sacrificada onde o título não caberia.
    auto fill = [&](qreal s) {
        qreal t = 0;
        for (int i = 0; i < n; ++i) t += qMax(m_minW.at(i), s * qMax(0, m_ch.at(i).card.words));
        return t;
    };
    qreal minSum = 0;
    for (qreal w : m_minW) minSum += w;
    qreal scale = 0;
    if (minSum < avail) {
        qreal lo = 0, hi = 1;
        while (fill(hi) < avail && hi < 1e9) hi *= 2;
        if (fill(hi) >= avail) {
            for (int k = 0; k < 50; ++k) {
                const qreal mid = (lo + hi) / 2;
                (fill(mid) < avail ? lo : hi) = mid;
            }
            scale = hi;
        }
    }
    QList<qreal> widths;
    qreal used = 0;
    for (int i = 0; i < n; ++i) {
        widths << qMax(m_minW.at(i), scale * qMax(0, m_ch.at(i).card.words));
        used += widths.last();
    }
    // livro sem palavras nenhuma: divide a sobra por igual
    if (used < avail) {
        const qreal add = (avail - used) / n;
        for (qreal& w : widths) w += add;
    }
    qreal x = row.left();
    for (int i = 0; i < n; ++i) {
        m_blocks << QRectF(x, row.top(), widths.at(i), row.height());
        x += widths.at(i) + kBlockGap;
    }
}

void OutlineRuler::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    relayout();
}

int OutlineRuler::indexAt(const QPointF& pos) const
{
    for (int i = 0; i < m_blocks.size(); ++i)
        if (m_blocks.at(i).adjusted(-2, 0, 2, 0).contains(pos)) return i;
    return -1;
}

int OutlineRuler::insertIndexAt(const QPointF& pos) const
{
    for (int i = 0; i < m_blocks.size(); ++i)
        if (pos.x() < m_blocks.at(i).center().x()) return i;
    return m_blocks.size();
}

void OutlineRuler::setHover(int index)
{
    if (index == m_hover) return;
    m_hover = index;
    setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
    emit hovered(index);
}

void OutlineRuler::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const Colors c = Colors::current();

    // --- rótulo e legenda --------------------------------------------------
    // A régua pode ser mais larga que a janela (rola): rótulo e legenda ficam
    // presos à parte visível.
    const QRect vis = visibleRegion().boundingRect().isEmpty() ? rect() : visibleRegion().boundingRect();
    const qreal visL = vis.left(), visR = vis.left() + vis.width();
    QFont lab = Tracks::uiFont(11);
    lab.setLetterSpacing(QFont::PercentageSpacing, 104);
    const QFont legF = Tracks::uiFont(11.5);
    const QFontMetricsF lfm(legF);
    qreal legW = 0;
    for (const auto& it : m_legend) legW += 12 + lfm.horizontalAdvance(QStringLiteral("■ ") + it.label);
    qreal lx = visR - kRulerPadX - legW;
    for (const auto& it : m_legend) {
        lx += 12;
        const QString s = QStringLiteral("■ ") + it.label;
        p.setPen(it.color);
        drawTextMid(&p, lx, kRulerPadTop, kRulerLabelH, s, legF);
        lx += lfm.horizontalAdvance(s);
    }
    p.setPen(c.dim);
    const QString caption = m_script
        ? tr("O ROTEIRO INTEIRO · LARGURA = PALAVRAS · PARTE CLARA = DIÁLOGO · PASSE O MOUSE NUMA SEQUÊNCIA")
        : tr("O LIVRO INTEIRO · LARGURA = PALAVRAS · PARTE CLARA = DIÁLOGO · PASSE O MOUSE NUM CAPÍTULO");
    drawTextMid(&p, visL + kRulerPadX, kRulerPadTop, kRulerLabelH,
                QFontMetricsF(lab).elidedText(caption, Qt::ElideRight,
                                              qMax(0.0, visR - visL - 2 * kRulerPadX - legW - 16)), lab);

    if (m_ch.isEmpty()) {
        p.setPen(c.dim);
        drawTextMid(&p, kRulerPadX, kRulerPadTop + kRulerLabelH + kRulerGapLabel, kRulerRowH,
                    m_script ? tr("Este roteiro ainda não tem sequências.")
                             : tr("Este manuscrito ainda não tem capítulos."), Tracks::uiFont(13));
        return;
    }

    // --- blocos ------------------------------------------------------------
    const QFont numF = Tracks::monoFont(11);
    const QFont titF = Tracks::serifFont(12.5, QFont::DemiBold);
    for (int i = 0; i < m_blocks.size() && i < m_ch.size(); ++i) {
        const QRectF r = m_blocks.at(i);
        const OutlineChapterData& ch = m_ch.at(i);
        const QRectF rr = r.adjusted(0.5, 0.5, -0.5, -0.5);
        const qreal rad = qMin(7.0, r.width() / 2);

        p.setPen(Qt::NoPen);
        p.setBrush(alpha(c.ink, 0.035));
        p.drawRoundedRect(rr, rad, rad);

        // título: número (mono), ✎ se é o capítulo aberto no editor, e o título
        const bool roomy = r.width() >= 30;
        if (roomy) {
            qreal x = r.left() + 8;
            const qreal right = r.right() - 6;
            QString numTxt = ch.card.number;
            if (i == m_editor) numTxt += QStringLiteral("✎");
            if (!numTxt.isEmpty()) {
                const QFontMetricsF nf(numF);
                const QString s = nf.elidedText(numTxt, Qt::ElideRight, right - x);
                p.setPen(i == m_editor ? c.accent : c.mute);
                drawTextMid(&p, x, r.top() + 3, kBlockTitleH - 4, s, numF);
                x += nf.horizontalAdvance(s) + 5;
            }
            if (right - x > 14) {
                p.setPen(i == m_current ? c.bright : c.soft);
                drawTextMid(&p, x, r.top() + 3, kBlockTitleH - 4,
                            QFontMetricsF(titF).elidedText(ch.card.title, Qt::ElideRight, right - x), titF);
            }
        }

        // segmentos das cenas
        const QRectF seg = roomy ? QRectF(r.left() + 4, r.top() + kBlockTitleH, r.width() - 8, r.height() - kBlockTitleH - 4)
                                 : QRectF(r.left() + 1, r.top() + kBlockTitleH, r.width() - 2, r.height() - kBlockTitleH - 4);
        QList<const OutlineCardData*> parts;
        for (const auto& s : ch.scenes) parts << &s;
        if (parts.isEmpty()) parts << &ch.card;
        qreal total = 0;
        for (const auto* s : parts) total += qMax(0, s->words);
        const qreal sgap = parts.size() * 4 < seg.width() ? 2 : 0;
        const qreal sw = seg.width() - sgap * (parts.size() - 1);
        qreal sx = seg.left();
        for (const auto* s : parts) {
            const qreal w = total > 0 ? sw * qMax(0, s->words) / total : sw / parts.size();
            if (w > 0.2) {
                const QRectF sr(sx, seg.top(), w, seg.height());
                QPainterPath clip;
                const qreal srad = qMin(3.0, w / 2);
                clip.addRoundedRect(sr, srad, srad);
                p.save();
                p.setClipPath(clip);
                p.fillRect(sr, s->statusColor.isEmpty() ? alpha(c.ink, 0.09) : alpha(QColor(s->statusColor), 0.34));
                const int pct = dialoguePct(*s);
                if (pct > 0) {
                    const qreal dh = sr.height() * pct / 100.0;
                    p.fillRect(QRectF(sr.left(), sr.bottom() - dh, sr.width(), dh), c.light);
                }
                p.restore();
            }
            sx += w + sgap;
        }

        // borda: atual > alvo de soltar > hover > normal
        p.setBrush(Qt::NoBrush);
        if (i == m_dropTarget) {
            QPen pen(c.accent, 1.5, Qt::DashLine);
            p.setPen(pen);
        } else if (i == m_current) {
            p.setPen(QPen(c.accent, 1.6));
        } else if (i == m_hover) {
            p.setPen(QPen(c.edge2, 1));
        } else {
            p.setPen(QPen(c.edge, 1));
        }
        p.drawRoundedRect(rr, rad, rad);
    }

    // marcador de onde o capítulo arrastado cai
    if (m_dropInsert >= 0 && !m_blocks.isEmpty()) {
        const qreal x = m_dropInsert < m_blocks.size() ? m_blocks.at(m_dropInsert).left() - 2.5
                                                       : m_blocks.last().right() + 2.5;
        const QRectF row = m_blocks.first();
        p.setPen(Qt::NoPen);
        p.setBrush(c.accent);
        p.drawRoundedRect(QRectF(x - 1, row.top() - 3, 2, row.height() + 6), 1, 1);
    }
}

void OutlineRuler::mouseMoveEvent(QMouseEvent* e)
{
    const QPointF pos = e->position();
    if (m_press >= 0 && (e->buttons() & Qt::LeftButton)) {
        if ((e->pos() - m_pressPos).manhattanLength() < QApplication::startDragDistance()) return;
        const int idx = m_press;
        m_press = -1;
        if (idx >= m_ch.size()) return;
        emit dragStarted();
        auto* mime = new QMimeData();
        mime->setData(chapterMime(), m_ch.at(idx).card.chapterId.toUtf8());
        auto* drag = new QDrag(this);
        drag->setMimeData(mime);
        const QRect br = blockRect(idx);
        drag->setPixmap(grab(br));
        drag->setHotSpot(m_pressPos - br.topLeft());
        drag->exec(Qt::MoveAction);
        return;
    }
    setHover(indexAt(pos));
}

void OutlineRuler::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_press = indexAt(e->position());
        m_pressPos = e->pos();
    }
    e->accept();
}

void OutlineRuler::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && m_press >= 0 && indexAt(e->position()) == m_press)
        emit picked(m_press);
    m_press = -1;
    e->accept();
}

void OutlineRuler::leaveEvent(QEvent* e)
{
    QWidget::leaveEvent(e);
    setHover(-1);
}

void OutlineRuler::contextMenuEvent(QContextMenuEvent* e)
{
    const int idx = indexAt(e->pos());
    if (idx >= 0) emit menuRequested(idx, e->globalPos());
    e->accept();
}

void OutlineRuler::dragEnterEvent(QDragEnterEvent* e)
{
    const QMimeData* m = e->mimeData();
    if (m->hasFormat(chapterMime()) || m->hasFormat(sceneMime())) e->acceptProposedAction();
    else e->ignore();
}

void OutlineRuler::dragMoveEvent(QDragMoveEvent* e)
{
    const QMimeData* m = e->mimeData();
    {
        const QRect vis = visibleRegion().boundingRect();
        const qreal x = e->position().x();
        if (!vis.isEmpty() && vis.width() < width()) {
            if (x < vis.left() + 40) emit edgeScrollRequested(-14);
            else if (x > vis.right() - 40) emit edgeScrollRequested(14);
        }
    }
    if (m->hasFormat(chapterMime())) {
        m_dropInsert = insertIndexAt(e->position());
        m_dropTarget = -1;
    } else if (m->hasFormat(sceneMime())) {
        m_dropTarget = indexAt(e->position());
        m_dropInsert = -1;
    } else {
        e->ignore();
        return;
    }
    update();
    e->acceptProposedAction();
}

void OutlineRuler::dragLeaveEvent(QDragLeaveEvent*)
{
    m_dropInsert = m_dropTarget = -1;
    update();
}

void OutlineRuler::dropEvent(QDropEvent* e)
{
    const QMimeData* m = e->mimeData();
    const int insert = insertIndexAt(e->position());
    const int target = indexAt(e->position());
    m_dropInsert = m_dropTarget = -1;
    update();
    if (m->hasFormat(chapterMime())) {
        emit chapterDropped(QString::fromUtf8(m->data(chapterMime())), insert);
        e->acceptProposedAction();
    } else if (m->hasFormat(sceneMime()) && target >= 0) {
        QString src;
        int idx = -1;
        if (unpackScene(m->data(sceneMime()), &src, &idx)) emit sceneDropped(src, idx, target);
        e->acceptProposedAction();
    }
}

// ---------------------------------------------------------------------------
// OutlineSceneGrid
// ---------------------------------------------------------------------------

namespace {
constexpr qreal kGridGap = 10;
constexpr qreal kCardPadX = 14;
constexpr qreal kCardPadY = 12;
constexpr qreal kMinCardW = 165;
constexpr qreal kWholeNoteH = 30;
QFont sceneTitleFont() { return Tracks::serifFont(14.5, QFont::DemiBold); }
QFont sceneSumFont(bool italic) { QFont f = Tracks::uiFont(12.5); f.setItalic(italic); return f; }
constexpr qreal kTitleLineH = 19;
constexpr qreal kSumLineH = 17.5;
} // namespace

OutlineSceneGrid::OutlineSceneGrid(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAcceptDrops(true);
    QSizePolicy sp(QSizePolicy::Expanding, QSizePolicy::Preferred);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

void OutlineSceneGrid::setCards(const QList<OutlineCardData>& cards, int selected, int editorScene, bool wholeChapter)
{
    m_cards = cards;
    m_selected = selected;
    m_editorScene = editorScene;
    m_whole = wholeChapter;
    if (m_hover >= m_cards.size()) m_hover = -1;
    m_layout = computeLayout(width());
    updateGeometry();
    update();
}

void OutlineSceneGrid::setSelected(int index)
{
    if (m_selected == index) return;
    m_selected = index;
    update();
}

QRect OutlineSceneGrid::cardRect(int index) const
{
    if (index < 0 || index >= m_layout.rects.size()) return {};
    return m_layout.rects.at(index).toAlignedRect();
}

qreal OutlineSceneGrid::cardHeight(const OutlineCardData& d, qreal w) const
{
    const qreal inner = qMax(40.0, w - 2 * kCardPadX);
    qreal h = kCardPadY + 15;
    if (!d.title.isEmpty())
        h += 2 + kTitleLineH * Tracks::wrapLines(d.title, sceneTitleFont(), inner, 2).size();
    const QString sum = d.summary.isEmpty() ? tr("Sem descrição") : d.summary;
    h += 4 + kSumLineH * Tracks::wrapLines(sum, sceneSumFont(d.summaryIsPreview || d.summary.isEmpty()), inner, 3).size();
    h += 8 + metaFlow(nullptr, QRectF(0, 0, inner, 1000), d, MetaStyle::Card, Colors::current());
    if (!d.cast.isEmpty()) h += 8 + 20;
    h += 10 + 3 + kCardPadY;
    return h;
}

OutlineSceneGrid::Layout OutlineSceneGrid::computeLayout(int width) const
{
    Layout L;
    const qreal W = qMax(100, width);
    int cols = 4;
    while (cols > 1 && (W - kGridGap * (cols - 1)) / cols < kMinCardW) --cols;
    L.cols = cols;
    const qreal cw = (W - kGridGap * (cols - 1)) / cols;
    qreal y = 0;
    const int n = m_cards.size();
    for (int r0 = 0; r0 < n; r0 += cols) {
        qreal rh = 0;
        for (int i = r0; i < qMin(n, r0 + cols); ++i) rh = qMax(rh, cardHeight(m_cards.at(i), cw));
        for (int i = r0; i < qMin(n, r0 + cols); ++i)
            L.rects << QRectF((i - r0) * (cw + kGridGap), y, cw, rh);
        y += rh + kGridGap;
    }
    L.height = n ? y - kGridGap : 0;
    if (m_whole) L.height += kWholeNoteH;
    return L;
}

int OutlineSceneGrid::heightForWidth(int w) const
{
    return qCeil(computeLayout(w).height) + 4;
}

QSize OutlineSceneGrid::sizeHint() const
{
    const int w = qMax(400, width());
    return { w, heightForWidth(w) };
}

void OutlineSceneGrid::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    m_layout = computeLayout(width());
}

void OutlineSceneGrid::paintCard(QPainter* p, const QRectF& r, int i, const Colors& c) const
{
    const OutlineCardData& d = m_cards.at(i);
    const QRectF rr = r.adjusted(0.5, 0.5, -0.5, -0.5);
    p->setPen(Qt::NoPen);
    p->setBrush(c.card);
    p->drawRoundedRect(rr, 10, 10);
    p->setBrush(Qt::NoBrush);
    if (i == m_selected) p->setPen(QPen(c.accent, 1.6));
    else if (i == m_hover) p->setPen(QPen(c.edge2, 1));
    else p->setPen(QPen(c.edge, 1));
    p->drawRoundedRect(rr, 10, 10);

    const qreal x = r.left() + kCardPadX;
    const qreal inner = r.width() - 2 * kCardPadX;
    qreal y = r.top() + kCardPadY;

    // unidade: "CENA 2" (+ ✎ se é a cena aberta no editor)
    const QFont unitF = Tracks::monoFont(11);
    p->setPen(c.mute);
    drawTextMid(p, x, y, 15, d.unit, unitF);
    const bool inEditor = (m_whole && m_editorScene == -1) || (!m_whole && m_editorScene == d.sceneIndex);
    if (inEditor) {
        p->setPen(c.accent);
        drawTextMid(p, x + QFontMetricsF(unitF).horizontalAdvance(d.unit) + 6, y, 15, QStringLiteral("✎"), unitF);
    }
    y += 15;

    if (!d.title.isEmpty()) {
        y += 2;
        const QFont tf = sceneTitleFont();
        p->setPen(c.ink);
        for (const QString& line : Tracks::wrapLines(d.title, tf, inner, 2)) {
            drawTextMid(p, x, y, kTitleLineH, line, tf);
            y += kTitleLineH;
        }
    }

    y += 4;
    const bool faded = d.summaryIsPreview || d.summary.isEmpty();
    const QFont sf = sceneSumFont(faded);
    p->setPen(d.summary.isEmpty() ? c.dim : c.mute);
    for (const QString& line : Tracks::wrapLines(d.summary.isEmpty() ? tr("Sem descrição") : d.summary, sf, inner, 3)) {
        drawTextMid(p, x, y, kSumLineH, line, sf);
        y += kSumLineH;
    }

    y += 8;
    y += metaFlow(p, QRectF(x, y, inner, 1000), d, MetaStyle::Card, c);

    if (!d.cast.isEmpty()) {
        y += 8;
        drawCast(p, QPointF(x + 2, y), d.cast, 20, c.card, qMax(1, int((inner - 30) / 16)));
        y += 20;
    }

    // barra de diálogo, sempre no pé do cartão (alinha entre cartões da linha)
    const QRectF bar(x, r.bottom() - kCardPadY - 3, inner, 3);
    p->setPen(Qt::NoPen);
    p->setBrush(alpha(c.ink, 0.07));
    p->drawRoundedRect(bar, 1.5, 1.5);
    const int pct = dialoguePct(d);
    if (pct > 0) {
        p->setBrush(c.dial);
        p->drawRoundedRect(QRectF(bar.left(), bar.top(), bar.width() * pct / 100.0, bar.height()), 1.5, 1.5);
    }
}

void OutlineSceneGrid::paintEvent(QPaintEvent*)
{
    if (m_layout.rects.size() != m_cards.size()) m_layout = computeLayout(width());
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const Colors c = Colors::current();
    for (int i = 0; i < m_cards.size(); ++i) paintCard(&p, m_layout.rects.at(i), i, c);

    if (m_whole && !m_layout.rects.isEmpty()) {
        p.setPen(c.dim);
        QFont f = Tracks::uiFont(12);
        f.setItalic(true);
        drawTextMid(&p, 2, m_layout.rects.last().bottom() + 8, kWholeNoteH - 8,
                    m_script ? tr("Esta sequência não é dividida em cenas.")
                             : tr("Este capítulo não é dividido em cenas."), f);
    }

    if (m_dropAt >= 0 && !m_layout.rects.isEmpty()) {
        p.setPen(Qt::NoPen);
        p.setBrush(c.accent);
        if (m_whole) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(c.accent, 1.5, Qt::DashLine));
            p.drawRoundedRect(m_layout.rects.first().adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
        } else {
            const bool after = m_dropAt >= m_layout.rects.size();
            const QRectF r = m_layout.rects.at(after ? m_layout.rects.size() - 1 : m_dropAt);
            const qreal x = after ? r.right() + kGridGap / 2 : r.left() - kGridGap / 2;
            p.drawRoundedRect(QRectF(x - 1, r.top(), 2, r.height()), 1, 1);
        }
    }
}

int OutlineSceneGrid::indexAt(const QPointF& pos) const
{
    for (int i = 0; i < m_layout.rects.size(); ++i)
        if (m_layout.rects.at(i).contains(pos)) return i;
    return -1;
}

int OutlineSceneGrid::insertIndexAt(const QPointF& pos) const
{
    for (int i = 0; i < m_layout.rects.size(); ++i) {
        const QRectF& r = m_layout.rects.at(i);
        if (pos.y() < r.top() - kGridGap / 2) return i;          // acima desta linha
        if (pos.y() <= r.bottom() + kGridGap / 2 && pos.x() < r.center().x()) return i;
    }
    return m_layout.rects.size();
}

void OutlineSceneGrid::mouseMoveEvent(QMouseEvent* e)
{
    if (m_press >= 0 && (e->buttons() & Qt::LeftButton)) {
        if ((e->pos() - m_pressPos).manhattanLength() < QApplication::startDragDistance()) return;
        const int idx = m_press;
        m_press = -1;
        if (m_whole || idx >= m_cards.size()) return;   // capítulo sem cenas: nada a reordenar
        emit dragStarted();
        auto* mime = new QMimeData();
        mime->setData(sceneMime(), packScene(m_cards.at(idx).chapterId, m_cards.at(idx).sceneIndex));
        auto* drag = new QDrag(this);
        drag->setMimeData(mime);
        const QRect cr = cardRect(idx);
        drag->setPixmap(grab(cr));
        drag->setHotSpot(m_pressPos - cr.topLeft());
        drag->exec(Qt::MoveAction);
        return;
    }
    const int h = indexAt(e->position());
    if (h != m_hover) {
        m_hover = h;
        setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void OutlineSceneGrid::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_press = indexAt(e->position());
        m_pressPos = e->pos();
    }
    e->accept();
}

void OutlineSceneGrid::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        const int idx = indexAt(e->position());
        if (m_press >= 0 && idx == m_press) emit cardClicked(idx);
        else if (m_press < 0 && idx < 0) emit emptyClicked();
    }
    m_press = -1;
    e->accept();
}

void OutlineSceneGrid::leaveEvent(QEvent* e)
{
    QWidget::leaveEvent(e);
    if (m_hover >= 0) { m_hover = -1; update(); }
}

void OutlineSceneGrid::contextMenuEvent(QContextMenuEvent* e)
{
    const int idx = indexAt(e->pos());
    if (idx >= 0) emit cardMenuRequested(idx, e->globalPos());
    e->accept();
}

void OutlineSceneGrid::dragEnterEvent(QDragEnterEvent* e)
{
    if (e->mimeData()->hasFormat(sceneMime())) e->acceptProposedAction();
    else e->ignore();
}

void OutlineSceneGrid::dragMoveEvent(QDragMoveEvent* e)
{
    if (!e->mimeData()->hasFormat(sceneMime())) { e->ignore(); return; }
    const int at = m_whole ? 0 : insertIndexAt(e->position());
    if (at != m_dropAt) { m_dropAt = at; update(); }
    e->acceptProposedAction();
}

void OutlineSceneGrid::dragLeaveEvent(QDragLeaveEvent*)
{
    m_dropAt = -1;
    update();
}

void OutlineSceneGrid::dropEvent(QDropEvent* e)
{
    const int at = m_whole ? 0 : insertIndexAt(e->position());
    m_dropAt = -1;
    update();
    QString src;
    int idx = -1;
    if (!unpackScene(e->mimeData()->data(sceneMime()), &src, &idx)) return;
    emit sceneDropped(src, idx, at);
    e->acceptProposedAction();
}

// ---------------------------------------------------------------------------
// OutlineHoverCard
// ---------------------------------------------------------------------------

OutlineHoverCard::OutlineHoverCard(QWidget* parent) : QWidget(parent)
{
    setFixedWidth(kWidth + 2 * kShadow);
    setAttribute(Qt::WA_NoSystemBackground);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(kShadow + 16, 14, kShadow + 16, kShadow + 14);
    lay->setSpacing(0);

    auto* row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(6);
    m_unit = new QLabel(this);
    m_unit->setFont(Tracks::monoFont(11));
    m_edTag = new QLabel(tr("✎ no editor"), this);
    m_edTag->setFont(Tracks::monoFont(11));
    row->addWidget(m_unit);
    row->addWidget(m_edTag);
    row->addStretch();
    lay->addLayout(row);

    m_title = new QLabel(this);
    m_title->setFont(Tracks::serifFont(22, QFont::DemiBold));
    m_title->setWordWrap(true);
    lay->addSpacing(4);
    lay->addWidget(m_title);

    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    lay->addSpacing(6);
    lay->addWidget(m_summary);

    m_meta = new OutlineMetaRow(this);
    lay->addSpacing(10);
    lay->addWidget(m_meta);

    m_cast = new OutlineCastRow(this);
    lay->addSpacing(8);
    lay->addWidget(m_cast);

    auto* btns = new QHBoxLayout();
    btns->setContentsMargins(0, 0, 0, 0);
    btns->setSpacing(8);
    m_read = new QPushButton(tr("Ler o capítulo"), this);
    m_open = new QPushButton(tr("Abrir no editor"), this);
    m_more = new QPushButton(QStringLiteral("⋯"), this);
    m_more->setToolTip(tr("Mais opções"));
    for (QPushButton* b : { m_read, m_open, m_more }) {
        b->setObjectName(QStringLiteral("olBtn"));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        btns->addWidget(b);
    }
    btns->addStretch();
    lay->addSpacing(12);
    lay->addLayout(btns);

    connect(m_read, &QPushButton::clicked, this, &OutlineHoverCard::readRequested);
    connect(m_open, &QPushButton::clicked, this, &OutlineHoverCard::openRequested);
    connect(m_more, &QPushButton::clicked, this, [this]() {
        emit menuRequested(m_more->mapToGlobal(QPoint(0, m_more->height() + 4)));
    });

    applyTheme();
}

void OutlineHoverCard::setCard(const OutlineCardData& d, bool inEditor)
{
    m_d = d;
    m_unit->setText(d.unit);
    m_edTag->setVisible(inEditor);
    m_title->setText(d.title);
    const bool faded = d.summaryIsPreview || d.summary.isEmpty();
    QFont sf = Tracks::serifFont(15, QFont::Normal, faded);
    m_summary->setFont(sf);
    m_summary->setText(d.summary.isEmpty() ? tr("Sem descrição") : d.summary);
    m_summary->setProperty("faded", faded);
    m_meta->setCard(d);
    m_cast->setCast(d.cast);
    applyTheme();
    // a altura segue o texto: o layout responde por heightForWidth
    resize(width(), layout()->heightForWidth(width()) > 0 ? layout()->heightForWidth(width())
                                                          : sizeHint().height());
}

void OutlineHoverCard::setScript(bool on)
{
    m_read->setText(on ? tr("Ler a sequência") : tr("Ler o capítulo"));
}

void OutlineHoverCard::applyTheme()
{
    const Colors c = Colors::current();
    m_unit->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(c.mute.name()));
    m_edTag->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(c.accent.name()));
    m_title->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(c.bright.name()));
    m_summary->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                                 .arg((m_summary->property("faded").toBool() ? c.mute : c.soft).name()));
    setStyleSheet(QStringLiteral(
        "QPushButton#olBtn { background: transparent; color: %1; border: 1px solid %2; border-radius: 6px;"
        " padding: 4px 10px; font-size: 12px; min-height: 18px; }"
        "QPushButton#olBtn:hover { border-color: %3; color: %4; }")
        .arg(c.soft.name(), c.edge2.name(), c.accent.name(), c.bright.name()));
    update();
}

void OutlineHoverCard::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const Colors c = Colors::current();
    const QRectF card(kShadow, 0.5, kWidth, height() - kShadow - 0.5);
    // sombra: camadas que se abrem pra baixo e pros lados
    p.setPen(Qt::NoPen);
    for (int i = 8; i >= 1; --i) {
        const qreal g = i * 2.0;
        p.setBrush(QColor(0, 0, 0, 9));
        p.drawRoundedRect(card.adjusted(-g * 0.7, 4, g * 0.7, g * 0.9), 10 + g * 0.6, 10 + g * 0.6);
    }
    p.setBrush(c.card);
    p.setPen(QPen(c.edge2, 1));
    p.drawRoundedRect(card, 10, 10);
}

void OutlineHoverCard::enterEvent(QEnterEvent* e)
{
    QWidget::enterEvent(e);
    emit entered();
}

void OutlineHoverCard::leaveEvent(QEvent* e)
{
    QWidget::leaveEvent(e);
    emit left();
}
