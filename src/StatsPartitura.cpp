#include "StatsPartitura.h"

#include "Theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>
#include <QToolTip>

#include <cmath>

namespace {
constexpr int kLabelW = 122;   // coluna do nome (linhas) / reserva na lombada
constexpr int kPctW = 42;      // coluna da porcentagem
constexpr int kColGap = 8;     // entre as colunas acima e a fita
constexpr int kSegGap = 2;     // entre um capítulo e outro
constexpr int kLombadaH = 58;
constexpr int kNumbersH = 18;
constexpr int kRowH = 30;
constexpr int kRowGap = 2;

QColor withAlpha(QColor c, qreal a)
{
    c.setAlphaF(qBound(0.0, c.alphaF() * a, 1.0));
    return c;
}
}

StatsPartitura::StatsPartitura(Mode mode, QWidget* parent)
    : QWidget(parent)
    , m_mode(mode)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    updateHeight();
}

QString StatsPartitura::shortNameFor(const QString& fullName)
{
    // Lab: a coluna mostra só o primeiro nome ("Inês", "Tomás"). Tratamento e
    // artigo não contam como nome: "Dona Celeste" vira "Celeste", "O Faroleiro"
    // vira "Faroleiro".
    static const QStringList kSkip = {
        QStringLiteral("o"), QStringLiteral("a"), QStringLiteral("os"), QStringLiteral("as"),
        QStringLiteral("the"), QStringLiteral("el"), QStringLiteral("la"), QStringLiteral("le"),
        QStringLiteral("il"), QStringLiteral("dona"), QStringLiteral("dom"), QStringLiteral("seu"),
        QStringLiteral("sr."), QStringLiteral("sra."), QStringLiteral("dr."), QStringLiteral("dra."),
        QStringLiteral("sir"), QStringLiteral("lady"), QStringLiteral("lord"), QStringLiteral("mestre"),
        QStringLiteral("mestra"), QStringLiteral("don"), QStringLiteral("doña"), QStringLiteral("mr."),
        QStringLiteral("mrs."), QStringLiteral("ms."), QStringLiteral("miss"),
    };
    const QStringList parts = fullName.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString& p : parts)
        if (!kSkip.contains(p.toLower())) return p;
    return fullName.trimmed();
}

void StatsPartitura::setChapters(const QVector<ChapterCol>& chapters)
{
    m_chapters = chapters;
    m_hoverChapter = -1;
    update();
}

void StatsPartitura::setRows(const QVector<Row>& rows)
{
    m_rows = rows;
    m_hoverRow = -1;
    updateHeight();
    update();
}

void StatsPartitura::setFocusRow(const Row& row)
{
    m_focus = row;
    update();
}

void StatsPartitura::setDimmed(const QSet<QString>& elementIds)
{
    m_dimmed = elementIds;
    update();
}

void StatsPartitura::setReserveColumns(bool on)
{
    m_reserve = on;
    update();
}

void StatsPartitura::updateHeight()
{
    int h = 0;
    if (m_mode == Mode::Rows)
        h = qMax(1, int(m_rows.size())) * (kRowH + kRowGap);
    else
        h = kLombadaH + kNumbersH;
    setFixedHeight(h);
}

QRectF StatsPartitura::trackRect() const
{
    const bool cols = (m_mode == Mode::Rows) || m_reserve;
    const qreal left = cols ? kLabelW + kColGap : 0;
    const qreal right = cols ? kPctW + kColGap : 0;
    const qreal h = (m_mode == Mode::Rows) ? height() : kLombadaH;
    return QRectF(left, 0, qMax<qreal>(10, width() - left - right), h);
}

QVector<QRectF> StatsPartitura::columns(const QRectF& track) const
{
    QVector<QRectF> out;
    const int n = int(m_chapters.size());
    if (n == 0) return out;
    // Peso = palavras; capítulo vazio ainda ganha um fio, pra não sumir.
    qint64 total = 0;
    for (const ChapterCol& c : m_chapters) total += qMax(0, c.words);
    QVector<qreal> w(n);
    for (int i = 0; i < n; ++i)
        w[i] = (total > 0) ? qMax<qreal>(m_chapters[i].words, total * 0.004) : 1.0;
    qreal sum = 0;
    for (qreal v : w) sum += v;
    const qreal gap = (n > 1 && track.width() / n > 6) ? kSegGap : 0;
    const qreal avail = qMax<qreal>(1, track.width() - gap * (n - 1));
    qreal x = track.left();
    for (int i = 0; i < n; ++i) {
        const qreal cw = avail * w[i] / sum;
        out.append(QRectF(x, track.top(), cw, track.height()));
        x += cw + gap;
    }
    return out;
}

int StatsPartitura::chapterAt(const QPoint& p) const
{
    const QVector<QRectF> cols = columns(trackRect());
    for (int i = 0; i < cols.size(); ++i) {
        const QRectF& r = cols[i];
        if (p.x() >= r.left() - 1 && p.x() <= r.right() + 1) {
            if (m_mode == Mode::Rows) return i;
            if (p.y() <= kLombadaH + kNumbersH) return i;
        }
    }
    return -1;
}

int StatsPartitura::rowAt(const QPoint& p) const
{
    if (m_mode != Mode::Rows) return -1;
    const int i = p.y() / (kRowH + kRowGap);
    return (i >= 0 && i < m_rows.size()) ? i : -1;
}

void StatsPartitura::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QColor ink = Theme::toColor(Theme::textPrimary());
    const QColor muted = Theme::toColor(Theme::textMuted());
    const QColor accent = Theme::toColor(Theme::accentDefault());
    const QColor hover = Theme::toColor(Theme::hoverOverlay());
    const QColor nar = withAlpha(ink, 0.18);
    const QColor line = withAlpha(ink, 0.10);

    const QRectF track = trackRect();
    const QVector<QRectF> cols = columns(track);

    if (m_mode != Mode::Rows) {
        // ---- a fita ----
        for (int i = 0; i < cols.size(); ++i) {
            const QRectF r = cols[i];
            const ChapterCol& ch = m_chapters[i];
            QPainterPath clip;
            const qreal rad = qMin<qreal>(4, r.width() / 2);
            clip.addRoundedRect(r, rad, rad);
            p.save();
            p.setClipPath(clip);
            p.fillRect(r, nar);
            qreal frac = 0;
            QColor fill = accent;
            if (m_mode == Mode::Lombada) {
                frac = qBound(0, ch.dialoguePct, 100) / 100.0;
            } else {
                const int v = (i < m_focus.perChapter.size()) ? m_focus.perChapter[i] : 0;
                frac = qBound(0.0, double(v) / qMax(1, ch.scenes), 1.0);
                fill = m_focus.color.isValid() ? m_focus.color : accent;
            }
            if (frac > 0) {
                const qreal fh = qMax<qreal>(2, r.height() * frac);
                p.fillRect(QRectF(r.left(), r.bottom() - fh, r.width(), fh), fill);
            }
            p.restore();
            if (i == m_hoverChapter) {
                p.setPen(QPen(accent, 1.5));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), rad, rad);
            }
        }
        // ---- números embaixo, sem encavalar ----
        QFont f = font();
        f.setPixelSize(11);
        p.setFont(f);
        const QFontMetrics fm(f);
        p.setPen(withAlpha(muted, 0.85));
        qreal lastRight = -1e9;
        for (int i = 0; i < cols.size(); ++i) {
            const QString t = QString::number(i + 1);
            const qreal tw = fm.horizontalAdvance(t);
            const qreal cx = cols[i].center().x();
            if (cx - tw / 2 < lastRight + 4) continue;
            p.drawText(QRectF(cx - tw / 2 - 2, kLombadaH + 2, tw + 4, kNumbersH - 2),
                       Qt::AlignHCenter | Qt::AlignTop, t);
            lastRight = cx + tw / 2;
        }
        return;
    }

    // ---- linhas do elenco ----
    QFont nameFont = font();
    nameFont.setPixelSize(13);
    nameFont.setWeight(QFont::DemiBold);
    QFont pctFont = font();
    pctFont.setPixelSize(12);

    for (int ri = 0; ri < m_rows.size(); ++ri) {
        const Row& row = m_rows[ri];
        const qreal y = ri * (kRowH + kRowGap);
        const QRectF rowRect(0, y, width(), kRowH);
        const qreal cy = rowRect.center().y();

        if (ri == m_hoverRow) {
            p.setPen(Qt::NoPen);
            p.setBrush(hover);
            p.drawRoundedRect(rowRect, 6, 6);
        }

        p.save();
        if (m_dimmed.contains(row.elementId)) p.setOpacity(0.16);

        // nome
        if (!row.avatar.isNull())
            p.drawPixmap(QPointF(4, cy - kAvatar / 2.0), row.avatar);
        p.setFont(nameFont);
        p.setPen(ink);
        const qreal nx = 4 + kAvatar + 8;
        const QFontMetrics nfm(nameFont);
        p.drawText(QRectF(nx, y, kLabelW - nx, kRowH), Qt::AlignVCenter | Qt::AlignLeft,
                   nfm.elidedText(row.shortName, Qt::ElideRight, int(kLabelW - nx)));

        // fio de fundo e bolinhas
        const QColor dot = row.color.isValid() ? row.color : accent;
        for (int i = 0; i < cols.size(); ++i) {
            const QRectF c = cols[i];
            p.setPen(QPen(line, 1));
            p.drawLine(QPointF(c.left(), cy), QPointF(c.right(), cy));
            const int v = (i < row.perChapter.size()) ? row.perChapter[i] : 0;
            if (v <= 0) continue;
            qreal d = 5 + 4 * qMin(v, 5);
            d = qMin(d, qMin<qreal>(kRowH - 6, qMax<qreal>(4, c.width() - 1)));
            p.setPen(Qt::NoPen);
            p.setBrush(dot);
            p.drawEllipse(QPointF(c.center().x(), cy), d / 2, d / 2);
        }

        // porcentagem
        p.setFont(pctFont);
        p.setPen(muted);
        p.drawText(QRectF(width() - kPctW, y, kPctW - 6, kRowH), Qt::AlignVCenter | Qt::AlignRight,
                   QStringLiteral("%1%").arg(row.pct));
        p.restore();
    }
}

void StatsPartitura::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    const int ch = chapterAt(pos);
    const int row = rowAt(pos);
    const bool clickable = (m_mode == Mode::Rows) ? (row >= 0) : (ch >= 0);
    setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);

    if (m_mode == Mode::Rows) {
        if (row != m_hoverRow) { m_hoverRow = row; update(); }
        QString tip;
        if (row >= 0) {
            const Row& r = m_rows[row];
            const bool inTrack = pos.x() >= trackRect().left() && pos.x() <= trackRect().right();
            if (inTrack && ch >= 0) {
                const int v = ch < r.perChapter.size() ? r.perChapter[ch] : 0;
                const ChapterCol& c = m_chapters[ch];
                tip = tr("%1 · cap. %2, %3: %4 de %5 cena(s)")
                          .arg(r.name).arg(ch + 1).arg(c.title).arg(v).arg(c.scenes);
            } else {
                tip = r.name;
            }
        }
        if (tip.isEmpty()) QToolTip::hideText();
        else QToolTip::showText(event->globalPosition().toPoint(), tip, this);
        return;
    }

    if (ch != m_hoverChapter) {
        m_hoverChapter = ch;
        update();
        emit chapterHovered(ch);
        if (m_mode == Mode::CharacterLombada && ch >= 0) {
            const int v = ch < m_focus.perChapter.size() ? m_focus.perChapter[ch] : 0;
            const ChapterCol& c = m_chapters[ch];
            QToolTip::showText(event->globalPosition().toPoint(),
                tr("Cap. %1 · %2: %3 de %4 cena(s)").arg(ch + 1).arg(c.title).arg(v).arg(c.scenes), this);
        } else if (ch < 0) {
            QToolTip::hideText();
        }
    }
}

void StatsPartitura::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return QWidget::mouseReleaseEvent(event);
    const QPoint pos = event->position().toPoint();
    if (m_mode == Mode::Rows) {
        const int row = rowAt(pos);
        if (row >= 0) emit rowClicked(m_rows[row].elementId);
        return;
    }
    const int ch = chapterAt(pos);
    if (ch >= 0) emit chapterClicked(m_chapters[ch].manuscriptId, m_chapters[ch].id);
}

void StatsPartitura::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    if (m_hoverChapter != -1 || m_hoverRow != -1) {
        m_hoverChapter = -1;
        m_hoverRow = -1;
        update();
        emit chapterHovered(-1);
    }
    QToolTip::hideText();
}
