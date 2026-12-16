#include "SheetPrint.h"

#include "TimelineTracksTypes.h"
#include "AvatarUtils.h"
#include "ZipWriter.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRawFont>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QTextTable>
#include <QHash>
#include <QSet>
#include <functional>
#include <QUrl>
#include <QtMath>

namespace SheetPrint {
namespace {

// As medidas da tela vêm em px; no papel o corpo de 17 px vira 12 pt, o mesmo
// do texto exportado, e o resto acompanha na mesma proporção.
constexpr qreal kPtPerPx = 12.0 / 17.0;
qreal pt(qreal px) { return px * kPtPerPx; }

const QString kUi = QStringLiteral("Segoe UI");
const QString kDisplay = QStringLiteral("Playfair Display");

qreal luminance(const QColor& c)
{
    auto ch = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
}

// A cor de destaque do tema, escurecida até ler no papel branco.
QColor paperAccent()
{
    QColor a = Tracks::Palette::onPage().accent;
    if (!a.isValid()) a = QColor(0xc0, 0x5a, 0x34);
    a.setAlpha(255);
    for (int i = 0; i < 12 && (1.05 / (luminance(a) + 0.05)) < 3.6; ++i) a = a.darker(112);
    return a;
}

struct Ink {
    QColor ink { 0x1b, 0x1a, 0x18 };
    QColor dim, accent, rule, box;
    QColor paper { Qt::white };
    QString family;
    Ink()
    {
        dim = Tracks::mix(ink, paper, 0.58);
        rule = Tracks::mix(ink, paper, 0.16);
        box = Tracks::mix(ink, paper, 0.04);
        accent = paperAccent();
    }
};

QTextCharFormat charFmt(const QString& family, qreal px, const QColor& color,
                        int weight = QFont::Normal, bool italic = false, qreal spacingPx = 0)
{
    QTextCharFormat f;
    f.setFontFamilies({ family });
    f.setFontPointSize(pt(px));
    f.setFontWeight(weight);
    f.setFontItalic(italic);
    f.setForeground(color);
    if (spacingPx > 0) {
        f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        f.setFontLetterSpacing(spacingPx);
    }
    return f;
}

QTextBlockFormat blockFmt(qreal top = 0, qreal bottom = 0, Qt::Alignment al = Qt::AlignLeft, qreal left = 0)
{
    QTextBlockFormat b;
    b.setTopMargin(top);
    b.setBottomMargin(bottom);
    b.setLeftMargin(left);
    b.setAlignment(al);
    return b;
}

// Escreve no lugar de um cursor: a primeira linha usa o bloco vazio que já
// está ali (o começo da célula, o que sobra depois de uma tabela).
struct Writer {
    QTextCursor c;
    bool fresh = true;

    explicit Writer(const QTextCursor& at) : c(at) {}

    void para(const QTextBlockFormat& bf, const QTextCharFormat& cf)
    {
        if (fresh) {
            c.setBlockFormat(bf);
            // ARMADILHA DO QT: o formato de caractere do primeiro bloco de uma
            // célula É o formato da célula (fundo, fios, respiro). Escrever
            // por cima apagava a caixa inteira.
            if (!firstInCell()) c.setBlockCharFormat(cf);
            c.setCharFormat(cf);
            fresh = false;
        } else {
            c.insertBlock(bf, cf);
        }
    }
    bool firstInCell() const
    {
        QTextTable* t = c.currentTable();
        return t && t->cellAt(c).firstPosition() == c.block().position();
    }
    void line(const QString& text, const QTextCharFormat& cf, const QTextBlockFormat& bf)
    {
        para(bf, cf);
        QString t = text;
        t.replace(QLatin1Char('\n'), QChar::LineSeparator);
        c.insertText(t, cf);
    }
    QTextTable* table(int rows, int cols, const QTextTableFormat& f)
    {
        QTextTable* t = c.insertTable(rows, cols, f);
        return t;
    }
    // Volta pro bloco que fica depois da tabela.
    void after(QTextTable* t)
    {
        c = t->lastCursorPosition();
        c.movePosition(QTextCursor::NextBlock);
        fresh = true;
    }
    // O bloco vazio que segue uma tabela vira só um respiro de hpx. A altura
    // fixa de linha o Qt ignora em bloco vazio: vai na margem, que o PDF e o
    // Word respeitam, com a linha de 1 pt.
    void gap(qreal hpx)
    {
        QTextBlockFormat bf;
        bf.setTopMargin(qMax<qreal>(0.0, hpx - 1.5));
        QTextCharFormat tiny;
        tiny.setFontPointSize(1);
        para(bf, tiny);
    }
};

QTextTableFormat tableFmt(const QList<QTextLength>& cols)
{
    QTextTableFormat f;
    f.setBorder(0);
    f.setBorderStyle(QTextFrameFormat::BorderStyle_None);
    f.setBorderCollapse(true);
    f.setCellSpacing(0);
    f.setCellPadding(0);
    f.setMargin(0);
    f.setWidth(QTextLength(QTextLength::PercentageLength, 100));
    f.setColumnWidthConstraints(cols);
    return f;
}

QTextTableCellFormat cellFmt(qreal top, qreal right, qreal bottom, qreal left)
{
    QTextTableCellFormat c;
    c.setTopPadding(top);
    c.setRightPadding(right);
    c.setBottomPadding(bottom);
    c.setLeftPadding(left);
    c.setVerticalAlignment(QTextCharFormat::AlignTop);
    return c;
}

enum Side { Top = 1, Right = 2, Bottom = 4, Left = 8 };

void border(QTextTableCellFormat& c, int sides, const QColor& color, qreal px = 1)
{
    const QBrush b(color);
    if (sides & Top)    { c.setTopBorder(px);    c.setTopBorderBrush(b);    c.setTopBorderStyle(QTextFrameFormat::BorderStyle_Solid); }
    if (sides & Right)  { c.setRightBorder(px);  c.setRightBorderBrush(b);  c.setRightBorderStyle(QTextFrameFormat::BorderStyle_Solid); }
    if (sides & Bottom) { c.setBottomBorder(px); c.setBottomBorderBrush(b); c.setBottomBorderStyle(QTextFrameFormat::BorderStyle_Solid); }
    if (sides & Left)   { c.setLeftBorder(px);   c.setLeftBorderBrush(b);   c.setLeftBorderStyle(QTextFrameFormat::BorderStyle_Solid); }
}

// A foto cortada como na tela (preenche o quadro, corte puxado pro terço de
// cima), cantos arredondados na cor do fundo. JPEG: o papel não tem alfa.
QString photoUrl(const QString& dataUrl, const QSizeF& size, qreal radius, const QColor& bg, QImage* out)
{
    const QPixmap pm = AvatarUtils::decodeDataUrl(dataUrl);
    if (pm.isNull()) return QString();
    constexpr qreal kScale = 3.0;   // ~290 dpi no papel
    const QSize target = (size * kScale).toSize();
    const QImage src = pm.toImage().scaled(target, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const int dx = (src.width() - target.width()) / 2;
    const int dy = int((src.height() - target.height()) * 0.25);
    QImage img(target, QImage::Format_RGB32);
    img.fill(bg);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(QPointF(0, 0), QSizeF(target)), radius * kScale, radius * kScale);
        p.setClipPath(clip);
        p.drawImage(QPoint(0, 0), src, QRect(dx, dy, target.width(), target.height()));
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 90);
    if (out) *out = img;
    return QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(bytes.toBase64());
}

QString innerBody(const QString& full)
{
    const int bs = full.indexOf(QLatin1String("<body"), 0, Qt::CaseInsensitive);
    if (bs < 0) return full;
    const int gt = full.indexOf(QLatin1Char('>'), bs);
    const int be = full.lastIndexOf(QLatin1String("</body>"), -1, Qt::CaseInsensitive);
    if (gt < 0 || be < 0) return full;
    return full.mid(gt + 1, be - gt - 1);
}

bool filled(const SheetField& f)
{
    if (f.kind == QStringLiteral("data")) return !f.value.trimmed().isEmpty();
    return !QTextDocumentFragment::fromHtml(f.value).toPlainText().trimmed().isEmpty();
}

QString label(const SheetField& f)
{
    const QString l = f.label.trimmed();
    return l.isEmpty() ? QCoreApplication::translate("CharacterSheetPanel", "Sem título") : l;
}

class Builder {
public:
    Builder(QTextDocument& doc, const Source& s, qreal width)
        : m_doc(doc), m_s(s), m_w(width)
    {
        m_ink.family = s.family.isEmpty() ? QStringLiteral("Lora") : s.family;
        for (const SheetField& f : s.sheet.fields) {
            if (!filled(f)) continue;
            (f.kind == QStringLiteral("data") ? m_facts : m_secs).append(f);
        }
    }

    void run()
    {
        QFont base(m_ink.family);
        base.setPointSizeF(12);
        m_doc.setDefaultFont(base);
        m_doc.setDocumentMargin(0);
        Writer w{ QTextCursor(&m_doc) };
        const QString l = m_s.layout;
        if (l == QStringLiteral("infobox")) infobox(w);
        else if (l == QStringLiteral("prontuario")) prontuario(w);
        else if (l == QStringLiteral("revista")) revista(w);
        else if (l == QStringLiteral("abas")) abas(w);
        else dossie(w);
    }

private:
    QTextDocument& m_doc;
    const Source& m_s;
    const qreal m_w;
    Ink m_ink;
    QList<SheetField> m_facts, m_secs;

    bool character() const { return m_s.type.isEmpty() || m_s.type == QStringLiteral("character"); }
    bool hasPhoto() const { return !m_s.photo.isEmpty() && !AvatarUtils::decodeDataUrl(m_s.photo).isNull(); }

    void photo(Writer& w, const QSizeF& size, qreal radius, const QColor& bg, Qt::Alignment al = Qt::AlignLeft)
    {
        QImage img;
        const QString url = photoUrl(m_s.photo, size, radius, bg, &img);
        if (url.isEmpty()) return;
        m_doc.addResource(QTextDocument::ImageResource, QUrl(url), img);
        QTextImageFormat imf;
        imf.setName(url);
        imf.setWidth(size.width());
        imf.setHeight(size.height());
        w.para(blockFmt(0, 0, al), QTextCharFormat());
        w.c.insertImage(imf);
    }

    // papel · nome · apelidos
    void identity(Writer& w, qreal namePx, Qt::Alignment al, bool withAlias, bool withRole = true,
                  const QString& nameFamily = QString())
    {
        if (withRole && !m_s.role.isEmpty())
            w.line(m_s.role, charFmt(kUi, 10.5, m_ink.accent, QFont::Bold, false, 1.4), blockFmt(0, 5, al));
        w.line(m_s.name, charFmt(nameFamily.isEmpty() ? m_ink.family : nameFamily, namePx, m_ink.ink, QFont::Bold),
               blockFmt(0, 5, al));
        if (withAlias && !m_s.aliases.isEmpty())
            w.line(m_s.aliases, charFmt(m_ink.family, qMax<qreal>(15, namePx / 2 - 2), m_ink.dim, QFont::Normal, true),
                   blockFmt(0, 0, al));
    }

    // Rótulo em versalete em cima, valor embaixo (Dossiê, Revista, Abas, Prontuário).
    void fact(Writer& w, const SheetField& f, qreal valuePx)
    {
        w.line(label(f).toUpper(), charFmt(kUi, 10.5, m_ink.dim, QFont::DemiBold, false, 1.3), blockFmt(0, 3));
        w.line(f.value.trimmed(), charFmt(m_ink.family, valuePx, m_ink.ink), blockFmt());
    }

    // A faixa de dados em grade; com fios em cima e embaixo, se pedido.
    void factsGrid(Writer& w, const QList<SheetField>& facts, int cols, qreal valuePx,
                   bool ruleTop, bool ruleBottom, qreal gapX = 26, qreal gapY = 18,
                   const QColor& bg = QColor())
    {
        if (facts.isEmpty()) return;
        const int rows = (int(facts.size()) + cols - 1) / cols;
        QList<QTextLength> lens;
        for (int c = 0; c < cols; ++c) lens << QTextLength(QTextLength::PercentageLength, 100.0 / cols);
        QTextTable* t = w.table(rows, cols, tableFmt(lens));
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                QTextTableCellFormat cf = cellFmt(r == 0 ? (ruleTop ? gapY : 0) : gapY / 2,
                                                  c == cols - 1 ? 0 : gapX,
                                                  r == rows - 1 ? (ruleBottom ? gapY : 0) : gapY / 2, 0);
                if (bg.isValid()) cf.setBackground(bg);
                int sides = 0;
                if (ruleTop && r == 0) sides |= Top;
                if (ruleBottom && r == rows - 1) sides |= Bottom;
                if (sides) border(cf, sides, m_ink.rule);
                QTextTableCell cell = t->cellAt(r, c);
                cell.setFormat(cf);
                const int i = r * cols + c;
                if (i >= facts.size()) continue;
                Writer cw(cell.firstCursorPosition());
                fact(cw, facts.at(i), valuePx);
            }
        }
        w.after(t);
    }

    // As seções: título e o texto do autor (negrito, itálico e parágrafos
    // ficam; fonte e tamanho são os da ficha, como na tela).
    void sections(Writer& w, bool kicker, qreal firstTop = 0)
    {
        bool first = true;
        for (const SheetField& f : m_secs) {
            const qreal top = first ? firstTop : 30;
            first = false;
            if (kicker)
                w.line(label(f).toUpper(), charFmt(kUi, 11.5, m_ink.accent, QFont::DemiBold, false, 2.2),
                       blockFmt(top, 8));
            else
                w.line(label(f), charFmt(m_ink.family, 23, m_ink.ink, QFont::Bold), blockFmt(top, 6));
            body(w, f.value);
        }
    }

    void body(Writer& w, const QString& html)
    {
        const QTextCharFormat cf = charFmt(m_ink.family, 17, m_ink.ink);
        w.para(blockFmt(), cf);
        const int from = w.c.position();
        w.c.insertFragment(QTextDocumentFragment::fromHtml(innerBody(html)));
        const int to = w.c.position();
        QTextCursor sel(&m_doc);
        sel.setPosition(from);
        sel.setPosition(to, QTextCursor::KeepAnchor);
        QTextCharFormat over;
        over.setFontFamilies({ m_ink.family });
        over.setFontPointSize(pt(17));
        over.setForeground(m_ink.ink);
        sel.mergeCharFormat(over);
        // Parágrafos do texto com o respiro de leitura da tela.
        for (QTextBlock b = m_doc.findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
            QTextCursor bc(b);
            QTextBlockFormat bf = b.blockFormat();
            bf.setTopMargin(0);
            bf.setBottomMargin(4);
            bf.setLineHeight(130, QTextBlockFormat::ProportionalHeight);
            bc.setBlockFormat(bf);
        }
    }

    // Uma linha de rótulos (o índice do Prontuário, as abas): no papel tudo
    // aparece, então elas viram o sumário da ficha, com o fio embaixo.
    void labelsBar(Writer& w, qreal px, qreal padBottom)
    {
        if (m_secs.isEmpty()) return;
        QStringList names;
        for (const SheetField& f : m_secs) names << label(f);
        QTextTable* t = w.table(1, 1, tableFmt({ QTextLength(QTextLength::PercentageLength, 100) }));
        QTextTableCellFormat cf = cellFmt(0, 0, padBottom, 0);
        border(cf, Bottom, m_ink.rule);
        QTextTableCell cell = t->cellAt(0, 0);
        cell.setFormat(cf);
        Writer cw(cell.firstCursorPosition());
        cw.line(names.join(QStringLiteral("   ·   ")), charFmt(kUi, px, m_ink.dim), blockFmt());
        w.after(t);
    }

    // ── Dossiê: foto e nome no topo, os dados entre dois fios, as seções embaixo.
    void dossie(Writer& w)
    {
        if (hasPhoto()) {
            QTextTable* t = w.table(1, 2, tableFmt({ QTextLength(QTextLength::FixedLength, 118 + 22),
                                                      QTextLength(QTextLength::VariableLength, 0) }));
            QTextTableCellFormat pc = cellFmt(0, 22, 0, 0);
            QTextTableCellFormat ic = cellFmt(0, 0, 0, 0);
            ic.setVerticalAlignment(QTextCharFormat::AlignBottom);
            t->cellAt(0, 0).setFormat(pc);
            t->cellAt(0, 1).setFormat(ic);
            Writer pw(t->cellAt(0, 0).firstCursorPosition());
            photo(pw, QSizeF(118, 148), 6, m_ink.paper);
            Writer iw(t->cellAt(0, 1).firstCursorPosition());
            identity(iw, 38, Qt::AlignLeft, true);
            w.after(t);
        } else {
            identity(w, 38, Qt::AlignLeft, true);
        }
        w.gap(30);
        if (!m_facts.isEmpty()) {
            factsGrid(w, m_facts, 3, 18, true, true);
            w.gap(30);
        }
        sections(w, false);
    }

    // ── Infobox: nome e texto à esquerda; a caixa com foto, papel e dados à direita.
    void infobox(Writer& w)
    {
        const qreal boxW = qRound(m_w * 0.40);
        QTextTable* t = w.table(1, 2, tableFmt({ QTextLength(QTextLength::VariableLength, 0),
                                                  QTextLength(QTextLength::FixedLength, boxW) }));
        QTextTableCellFormat lc = cellFmt(0, 30, 0, 0);
        t->cellAt(0, 0).setFormat(lc);
        QTextTableCellFormat bc = cellFmt(12, 12, 12, 12);
        bc.setBackground(m_ink.box);
        border(bc, Top | Right | Bottom | Left, m_ink.rule);
        t->cellAt(0, 1).setFormat(bc);

        Writer lw(t->cellAt(0, 0).firstCursorPosition());
        identity(lw, 36, Qt::AlignLeft, true, false);
        sections(lw, false, 26);

        Writer bw(t->cellAt(0, 1).firstCursorPosition());
        if (hasPhoto()) {
            const qreal pw = boxW - 24;
            photo(bw, QSizeF(pw, pw * 4 / 3), 6, m_ink.box, Qt::AlignHCenter);
            bw.gap(10);
        }
        identity(bw, 18, Qt::AlignHCenter, false);
        if (!m_facts.isEmpty()) {
            bw.gap(10);
            QTextTable* rows = bw.table(int(m_facts.size()), 2,
                tableFmt({ QTextLength(QTextLength::FixedLength, 86 + 8), QTextLength(QTextLength::VariableLength, 0) }));
            for (int r = 0; r < m_facts.size(); ++r) {
                for (int c = 0; c < 2; ++c) {
                    QTextTableCellFormat cf = cellFmt(6, c == 0 ? 8 : 0, 6, 0);
                    cf.setBackground(m_ink.box);
                    border(cf, Bottom | (r == 0 ? Top : 0), m_ink.rule);
                    rows->cellAt(r, c).setFormat(cf);
                }
                Writer kw(rows->cellAt(r, 0).firstCursorPosition());
                kw.line(label(m_facts.at(r)), charFmt(kUi, 11.5, m_ink.dim, QFont::DemiBold), blockFmt());
                Writer vw(rows->cellAt(r, 1).firstCursorPosition());
                vw.line(m_facts.at(r).value.trimmed(), charFmt(m_ink.family, 16, m_ink.ink), blockFmt());
            }
            bw.after(rows);
            bw.gap(1);
        }
        w.after(t);
    }

    // ── Prontuário: o trilho com foto, nome e dados à esquerda; o índice e as seções à direita.
    void prontuario(Writer& w)
    {
        const qreal railW = qRound(m_w * 0.35);
        QTextTable* t = w.table(1, 2, tableFmt({ QTextLength(QTextLength::FixedLength, railW),
                                                  QTextLength(QTextLength::VariableLength, 0) }));
        QTextTableCellFormat rc = cellFmt(4, 22, 24, 0);
        border(rc, Right, m_ink.rule);
        t->cellAt(0, 0).setFormat(rc);
        t->cellAt(0, 1).setFormat(cellFmt(0, 0, 0, 30));

        Writer rw(t->cellAt(0, 0).firstCursorPosition());
        if (hasPhoto()) {
            const qreal pw = railW - 22;
            photo(rw, QSizeF(pw, pw * 5 / 4), 6, m_ink.paper);
            rw.gap(12);
        }
        identity(rw, 25, Qt::AlignLeft, true);
        if (!m_facts.isEmpty()) {
            rw.gap(12);
            QTextTable* ft = rw.table(int(m_facts.size()), 1, tableFmt({ QTextLength(QTextLength::PercentageLength, 100) }));
            for (int r = 0; r < m_facts.size(); ++r) {
                QTextTableCellFormat cf = cellFmt(9, 0, 6, 0);
                border(cf, Top, m_ink.rule);
                ft->cellAt(r, 0).setFormat(cf);
                Writer fw(ft->cellAt(r, 0).firstCursorPosition());
                fact(fw, m_facts.at(r), 16);
            }
            rw.after(ft);
            rw.gap(1);
        }

        Writer mw(t->cellAt(0, 1).firstCursorPosition());
        if (!m_secs.isEmpty()) {
            labelsBar(mw, 12, 12);
            mw.gap(24);
        }
        sections(mw, false);
        w.after(t);
    }

    // A fala em destaque: a escolhida pelo autor, ou a primeira da seção de diálogos.
    QString quote(QString* caption) const
    {
        caption->clear();
        if (!m_s.sheet.quote.trimmed().isEmpty()) return m_s.sheet.quote.trimmed();
        static const QRegularExpression re(QStringLiteral("di[aá]logo|\\bfala"), QRegularExpression::CaseInsensitiveOption);
        for (const SheetField& f : m_s.sheet.fields) {
            if (f.kind != QStringLiteral("text") || !re.match(f.label).hasMatch()) continue;
            for (const QString& line : QTextDocumentFragment::fromHtml(f.value).toPlainText().split(QLatin1Char('\n'))) {
                const QString t = line.simplified();
                if (t.isEmpty()) continue;
                *caption = f.label.trimmed();
                return t.size() > 260 ? t.left(258).trimmed() + QStringLiteral("…") : t;
            }
        }
        return QString();
    }

    // ── Revista: o retrato em pé no topo, o nome grande e a fala em destaque do lado.
    void revista(Writer& w)
    {
        const bool photoOn = hasPhoto();
        const qreal photoW = qRound(m_w * 0.38);
        QList<QTextLength> cols;
        if (photoOn) cols << QTextLength(QTextLength::FixedLength, photoW);
        cols << QTextLength(QTextLength::VariableLength, 0);
        QTextTable* t = w.table(1, int(cols.size()), tableFmt(cols));
        int idCol = 0;
        if (photoOn) {
            QTextTableCellFormat pc = cellFmt(0, 0, 0, 0);
            border(pc, Bottom, m_ink.rule);
            t->cellAt(0, 0).setFormat(pc);
            Writer pw(t->cellAt(0, 0).firstCursorPosition());
            photo(pw, QSizeF(photoW, photoW * 4 / 3), 0, m_ink.paper);
            idCol = 1;
        }
        QTextTableCellFormat ic = cellFmt(30, 0, 28, photoOn ? 26 : 0);
        ic.setVerticalAlignment(QTextCharFormat::AlignBottom);
        border(ic, Bottom, m_ink.rule);
        t->cellAt(0, idCol).setFormat(ic);
        Writer iw(t->cellAt(0, idCol).firstCursorPosition());
        identity(iw, 42, Qt::AlignLeft, true, true, kDisplay);
        QString cap;
        const QString q = quote(&cap);
        if (!q.isEmpty()) {
            iw.gap(16);
            QTextTable* qt = iw.table(1, 1, tableFmt({ QTextLength(QTextLength::PercentageLength, 100) }));
            QTextTableCellFormat qc = cellFmt(0, 0, 0, 16);
            border(qc, Left, m_ink.accent, 3);
            qt->cellAt(0, 0).setFormat(qc);
            Writer qw(qt->cellAt(0, 0).firstCursorPosition());
            qw.line(q, charFmt(kDisplay, 19, m_ink.ink, QFont::Normal, true), blockFmt());
            iw.after(qt);
            if (!cap.isEmpty())
                iw.line(cap.toUpper(), charFmt(kUi, 10, m_ink.dim, QFont::DemiBold, false, 1.4), blockFmt(6, 0, Qt::AlignLeft, 19));
            else
                iw.gap(1);
        }
        w.after(t);

        if (!m_facts.isEmpty()) {
            w.gap(20);
            factsGrid(w, m_facts, 3, 18, false, true);
        }
        w.gap(22);
        sections(w, true);
    }

    // ── Abas: foto, nome e os primeiros dados num bloco de carteirinha; o
    // resto dos dados numa caixa; as abas no papel viram o sumário, e as
    // seções vêm todas, uma embaixo da outra.
    void abas(Writer& w)
    {
        const bool photoOn = hasPhoto();
        const int beside = qMin(4, int(m_facts.size()));
        const auto valuePx = 16;
        QList<QTextLength> cols;
        if (photoOn) cols << QTextLength(QTextLength::FixedLength, 175 + 20);
        cols << QTextLength(QTextLength::VariableLength, 0);
        QTextTable* t = w.table(1, int(cols.size()), tableFmt(cols));
        int idCol = 0;
        if (photoOn) {
            t->cellAt(0, 0).setFormat(cellFmt(0, 20, 0, 0));
            Writer pw(t->cellAt(0, 0).firstCursorPosition());
            photo(pw, QSizeF(175, 219), 6, m_ink.paper);
            idCol = 1;
        }
        t->cellAt(0, idCol).setFormat(cellFmt(0, 0, 0, 0));
        Writer iw(t->cellAt(0, idCol).firstCursorPosition());
        identity(iw, 34, Qt::AlignLeft, true);
        if (beside > 0) {
            iw.gap(14);
            factsGrid(iw, m_facts.mid(0, beside), 2, valuePx, false, false, 24, 12);
            iw.gap(1);
        }
        w.after(t);

        if (m_facts.size() > beside) {
            w.gap(22);
            QTextTable* bx = w.table(1, 1, tableFmt({ QTextLength(QTextLength::PercentageLength, 100) }));
            QTextTableCellFormat bc = cellFmt(14, 16, 14, 16);
            bc.setBackground(m_ink.box);
            bx->cellAt(0, 0).setFormat(bc);
            Writer bw(bx->cellAt(0, 0).firstCursorPosition());
            factsGrid(bw, m_facts.mid(beside), 3, valuePx, false, false, 24, 12, m_ink.box);
            bw.gap(1);
            w.after(bx);
        }
        if (!m_secs.isEmpty()) {
            w.gap(22);
            labelsBar(w, 13, 9);
            w.gap(26);
        }
        sections(w, false);
    }
};

} // namespace

void build(QTextDocument& doc, const Source& src, qreal widthPx)
{
    doc.clear();
    Builder(doc, src, widthPx).run();
}

// ─────────────────────────────────────────────────────────────── ODT

namespace {

QString esc(const QString& s)
{
    QString o = s.toHtmlEscaped();
    return o;
}

QString ptStr(qreal v) { return QString::number(v, 'f', 2) + QStringLiteral("pt"); }
QString hex(const QColor& c) { return c.name(QColor::HexRgb); }

class OdtWriter {
public:
    OdtWriter(const QTextDocument& doc, const std::function<QStringList(const QString&)>& fontFiles)
        : m_doc(doc), m_fontFiles(fontFiles) {}

    QByteArray write(const QString& title)
    {
        const qreal availPt = (210.0 - 2 * 25.4) / 25.4 * 72.0;
        const QString body = range(m_doc.rootFrame()->begin(), m_doc.rootFrame()->end(), availPt);

        // As fontes do app vão dentro do arquivo (Fonts/), como o LibreOffice
        // faz no "Incorporar fontes": sem isso, quem não tem a Lora vê outra.
        QString fonts;
        QList<QPair<QString, QByteArray>> fontFiles;
        for (const QString& f : std::as_const(m_fonts)) {
            QString src;
            const QStringList files = m_fontFiles ? m_fontFiles(f) : QStringList();
            for (const QString& path : files) {
                QFile ff(path);
                if (!ff.open(QIODevice::ReadOnly)) continue;
                const QString name = QStringLiteral("Fonts/%1-%2.%3").arg(QString(f).remove(QLatin1Char(' ')))
                    .arg(fontFiles.size() + 1).arg(QFileInfo(path).suffix().toLower());
                fontFiles.append({ name, ff.readAll() });
                // Sem o estilo e o peso de cada arquivo (loext, como o próprio
                // LibreOffice grava) ele troca as faces: o texto normal saía itálico.
                const QRawFont raw(path, 12);
                int weight = raw.weight();
                const QByteArray os2 = raw.fontTable("OS/2");   // o peso de verdade (ver bundledFaces)
                if (os2.size() >= 6) weight = (int(uchar(os2.at(4))) << 8) | int(uchar(os2.at(5)));
                const bool bold = raw.isValid() && weight >= 600;
                const bool italic = raw.isValid() && raw.style() != QFont::StyleNormal;
                src += QStringLiteral("<svg:font-face-uri xlink:href=\"%1\" xlink:type=\"simple\" loext:font-style=\"%3\" loext:font-weight=\"%4\">"
                                      "<svg:font-face-format svg:string=\"%2\"/></svg:font-face-uri>")
                           .arg(name, name.endsWith(QLatin1String(".otf")) ? QStringLiteral("opentype") : QStringLiteral("truetype"),
                                italic ? QStringLiteral("italic") : QStringLiteral("normal"),
                                bold ? QStringLiteral("bold") : QStringLiteral("normal"));
            }
            fonts += QStringLiteral("<style:font-face style:name=\"%1\" svg:font-family=\"&apos;%1&apos;\">").arg(esc(f))
                   + (src.isEmpty() ? QString() : QStringLiteral("<svg:font-face-src>") + src + QStringLiteral("</svg:font-face-src>"))
                   + QStringLiteral("</style:font-face>");
        }

        const QString ns = QStringLiteral(
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
            "xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" "
            "xmlns:xlink=\"http://www.w3.org/1999/xlink\" "
            "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" "
            "xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\" "
            "xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" "
            "xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\" office:version=\"1.3\"");
        const QString content = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content ")
            + ns + QStringLiteral("><office:font-face-decls>") + fonts + QStringLiteral("</office:font-face-decls>"
            "<office:automatic-styles>") + m_styles + QStringLiteral("</office:automatic-styles>"
            "<office:body><office:text>") + body + QStringLiteral("</office:text></office:body></office:document-content>\n");
        const QString styles = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-styles ")
            + ns + QStringLiteral("><office:font-face-decls>") + fonts + QStringLiteral("</office:font-face-decls>"
            "<office:styles><style:default-style style:family=\"paragraph\"><style:paragraph-properties fo:margin-top=\"0pt\" fo:margin-bottom=\"0pt\"/>"
            "<style:text-properties fo:font-size=\"12pt\" fo:color=\"#1b1a18\"/></style:default-style></office:styles>"
            "<office:automatic-styles><style:page-layout style:name=\"pm1\"><style:page-layout-properties "
            "fo:page-width=\"21cm\" fo:page-height=\"29.7cm\" fo:margin-top=\"2.54cm\" fo:margin-bottom=\"2.54cm\" "
            "fo:margin-left=\"2.54cm\" fo:margin-right=\"2.54cm\"/></style:page-layout></office:automatic-styles>"
            "<office:master-styles><style:master-page style:name=\"Standard\" style:page-layout-name=\"pm1\"/></office:master-styles>"
            "</office:document-styles>\n");
        const QString meta = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-meta ") + ns
            + QStringLiteral("><office:meta><dc:title>") + esc(title) + QStringLiteral("</dc:title>"
            "<meta:generator>Qenna Writer</meta:generator></office:meta></office:document-meta>\n");
        QString manifest = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.3\">"
            "<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>"
            "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>"
            "<manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>"
            "<manifest:file-entry manifest:full-path=\"meta.xml\" manifest:media-type=\"text/xml\"/>");
        for (const auto& im : std::as_const(m_images))
            manifest += QStringLiteral("<manifest:file-entry manifest:full-path=\"%1\" manifest:media-type=\"image/jpeg\"/>").arg(im.first);
        for (const auto& ff : std::as_const(fontFiles))
            manifest += QStringLiteral("<manifest:file-entry manifest:full-path=\"%1\" manifest:media-type=\"application/x-font-ttf\"/>").arg(ff.first);
        manifest += QStringLiteral("</manifest:manifest>\n");

        ZipWriter zip;
        zip.addFile(QStringLiteral("mimetype"), QByteArrayLiteral("application/vnd.oasis.opendocument.text"), false);
        zip.addFile(QStringLiteral("META-INF/manifest.xml"), manifest.toUtf8());
        zip.addFile(QStringLiteral("content.xml"), content.toUtf8());
        zip.addFile(QStringLiteral("styles.xml"), styles.toUtf8());
        zip.addFile(QStringLiteral("meta.xml"), meta.toUtf8());
        for (const auto& im : std::as_const(m_images)) zip.addFile(im.first, im.second, false);
        for (const auto& ff : std::as_const(fontFiles)) zip.addFile(ff.first, ff.second);
        return zip.finish();
    }

private:
    const QTextDocument& m_doc;
    std::function<QStringList(const QString&)> m_fontFiles;
    QString m_styles;
    QHash<QString, QString> m_styleNames;   // chave -> nome
    QSet<QString> m_fonts;
    QList<QPair<QString, QByteArray>> m_images;

    QString style(const QString& family, const QString& props, const QString& prefix)
    {
        const QString key = family + QLatin1Char('|') + props;
        auto it = m_styleNames.constFind(key);
        if (it != m_styleNames.constEnd()) return it.value();
        const QString name = prefix + QString::number(m_styleNames.size() + 1);
        m_styleNames.insert(key, name);
        m_styles += QStringLiteral("<style:style style:name=\"%1\" style:family=\"%2\">%3</style:style>").arg(name, family, props);
        return name;
    }

    QString textProps(const QTextCharFormat& f)
    {
        QString p;
        if (f.hasProperty(QTextFormat::FontFamilies)) {
            const QStringList fams = f.fontFamilies().toStringList();
            if (!fams.isEmpty()) {
                m_fonts.insert(fams.first());
                p += QStringLiteral(" style:font-name=\"%1\"").arg(esc(fams.first()));
            }
        }
        if (f.hasProperty(QTextFormat::FontPointSize) && f.fontPointSize() > 0)
            p += QStringLiteral(" fo:font-size=\"%1\"").arg(ptStr(f.fontPointSize()));
        if (f.hasProperty(QTextFormat::FontWeight) && f.fontWeight() >= QFont::DemiBold)
            p += QStringLiteral(" fo:font-weight=\"bold\"");
        if (f.fontItalic()) p += QStringLiteral(" fo:font-style=\"italic\"");
        if (f.fontUnderline()) p += QStringLiteral(" style:text-underline-style=\"solid\" style:text-underline-width=\"auto\" style:text-underline-color=\"font-color\"");
        if (f.fontStrikeOut()) p += QStringLiteral(" style:text-line-through-style=\"solid\"");
        if (f.foreground().style() != Qt::NoBrush) p += QStringLiteral(" fo:color=\"%1\"").arg(hex(f.foreground().color()));
        if (f.background().style() != Qt::NoBrush) p += QStringLiteral(" fo:background-color=\"%1\"").arg(hex(f.background().color()));
        if (f.hasProperty(QTextFormat::FontLetterSpacing) && f.fontLetterSpacingType() == QFont::AbsoluteSpacing
            && f.fontLetterSpacing() > 0)
            p += QStringLiteral(" fo:letter-spacing=\"%1\"").arg(ptStr(f.fontLetterSpacing() * 0.75));
        return p.isEmpty() ? QString() : QStringLiteral("<style:text-properties") + p + QStringLiteral("/>");
    }

    QString spanText(const QString& t)
    {
        QString o;
        int spaces = 0;
        auto flush = [&]() {
            if (spaces == 1) o += QLatin1Char(' ');
            else if (spaces > 1) o += QStringLiteral(" <text:s text:c=\"%1\"/>").arg(spaces - 1);
            spaces = 0;
        };
        for (const QChar ch : t) {
            if (ch == QLatin1Char(' ')) { ++spaces; continue; }
            flush();
            if (ch == QChar::LineSeparator) o += QStringLiteral("<text:line-break/>");
            else if (ch == QLatin1Char('\t')) o += QStringLiteral("<text:tab/>");
            else o += esc(QString(ch));
        }
        flush();
        return o;
    }

    QString para(const QTextBlock& b)
    {
        const QTextBlockFormat bf = b.blockFormat();
        QString pp;
        pp += QStringLiteral(" fo:margin-top=\"%1\" fo:margin-bottom=\"%2\"").arg(ptStr(bf.topMargin() * 0.75), ptStr(bf.bottomMargin() * 0.75));
        if (bf.leftMargin() > 0) pp += QStringLiteral(" fo:margin-left=\"%1\"").arg(ptStr(bf.leftMargin() * 0.75));
        const Qt::Alignment al = bf.alignment();
        if (al & Qt::AlignHCenter) pp += QStringLiteral(" fo:text-align=\"center\"");
        else if (al & Qt::AlignRight) pp += QStringLiteral(" fo:text-align=\"end\"");
        else if (al & Qt::AlignJustify) pp += QStringLiteral(" fo:text-align=\"justify\"");
        if (bf.lineHeightType() == QTextBlockFormat::ProportionalHeight && bf.lineHeight() > 0)
            pp += QStringLiteral(" fo:line-height=\"%1%\"").arg(qRound(bf.lineHeight()));
        QString props = QStringLiteral("<style:paragraph-properties") + pp + QStringLiteral("/>");
        if (b.length() <= 1) props += textProps(b.charFormat());   // altura do parágrafo vazio
        const QString pName = style(QStringLiteral("paragraph"), props, QStringLiteral("P"));

        QString runs;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            const QTextCharFormat cf = frag.charFormat();
            if (cf.isImageFormat()) {
                const QTextImageFormat imf = cf.toImageFormat();
                const QString url = imf.name();
                const int comma = url.indexOf(QLatin1Char(','));
                if (!url.startsWith(QLatin1String("data:")) || comma < 0) continue;
                QByteArray bytes = QByteArray::fromBase64(url.mid(comma + 1).toLatin1());
                if (!url.left(comma).contains(QLatin1String("jpeg"))) {
                    const QImage im = QImage::fromData(bytes);
                    if (im.isNull()) continue;
                    bytes.clear();
                    QBuffer buf(&bytes);
                    buf.open(QIODevice::WriteOnly);
                    im.save(&buf, "JPEG", 92);
                }
                const QString path = QStringLiteral("Pictures/img%1.jpg").arg(m_images.size() + 1);
                m_images.append({ path, bytes });
                runs += QStringLiteral("<draw:frame draw:name=\"img%1\" text:anchor-type=\"as-char\" svg:width=\"%2\" svg:height=\"%3\" draw:z-index=\"0\">"
                                       "<draw:image xlink:href=\"%4\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/></draw:frame>")
                            .arg(m_images.size()).arg(ptStr(imf.width() * 0.75), ptStr(imf.height() * 0.75), path);
                continue;
            }
            const QString tp = textProps(cf);
            const QString text = spanText(frag.text());
            if (tp.isEmpty()) runs += text;
            else runs += QStringLiteral("<text:span text:style-name=\"%1\">%2</text:span>")
                             .arg(style(QStringLiteral("text"), tp, QStringLiteral("T")), text);
        }
        return QStringLiteral("<text:p text:style-name=\"%1\">%2</text:p>").arg(pName, runs);
    }

    QString border(qreal w, const QBrush& b, QTextFrameFormat::BorderStyle st)
    {
        if (w <= 0 || b.style() == Qt::NoBrush || st == QTextFrameFormat::BorderStyle_None) return QStringLiteral("none");
        return QStringLiteral("%1 solid %2").arg(ptStr(w * 0.75), hex(b.color()));
    }

    QString table(QTextTable* t, qreal availPt)
    {
        const int rows = t->rows(), cols = t->columns();
        const QList<QTextLength> cons = t->format().columnWidthConstraints();
        QList<qreal> w(cols, -1);
        qreal fixedSum = 0;
        int varCount = 0;
        for (int c = 0; c < cols; ++c) {
            const QTextLength len = c < cons.size() ? cons.at(c) : QTextLength();
            if (len.type() == QTextLength::FixedLength) w[c] = len.rawValue() * 0.75;
            else if (len.type() == QTextLength::PercentageLength) w[c] = availPt * len.rawValue() / 100.0;
            else { ++varCount; continue; }
            fixedSum += w[c];
        }
        if (varCount) {
            const qreal rest = qMax(varCount * 15.0, availPt - fixedSum) / varCount;
            for (qreal& x : w) if (x < 0) x = rest;
        }
        qreal total = 0;
        for (qreal x : w) total += x;
        const QString tName = style(QStringLiteral("table"),
            QStringLiteral("<style:table-properties style:width=\"%1\" table:align=\"left\" fo:margin-left=\"0pt\"/>").arg(ptStr(total)),
            QStringLiteral("Tb"));
        QString x = QStringLiteral("<table:table table:style-name=\"%1\">").arg(tName);
        for (int c = 0; c < cols; ++c)
            x += QStringLiteral("<table:table-column table:style-name=\"%1\"/>").arg(style(QStringLiteral("table-column"),
                QStringLiteral("<style:table-column-properties style:column-width=\"%1\"/>").arg(ptStr(w[c])), QStringLiteral("Co")));
        for (int r = 0; r < rows; ++r) {
            x += QStringLiteral("<table:table-row>");
            for (int c = 0; c < cols; ++c) {
                const QTextTableCell cell = t->cellAt(r, c);
                if (!cell.isValid() || cell.row() != r || cell.column() != c) {
                    x += QStringLiteral("<table:covered-table-cell/>");
                    continue;
                }
                const int span = qMax(1, cell.columnSpan());
                qreal cw = 0;
                for (int k = c; k < qMin(cols, c + span); ++k) cw += w[k];
                const QTextTableCellFormat cf = cell.format().toTableCellFormat();
                QString cp = QStringLiteral(" fo:padding-top=\"%1\" fo:padding-bottom=\"%2\" fo:padding-left=\"%3\" fo:padding-right=\"%4\"")
                    .arg(ptStr(cf.topPadding() * 0.75), ptStr(cf.bottomPadding() * 0.75),
                         ptStr(cf.leftPadding() * 0.75), ptStr(cf.rightPadding() * 0.75));
                cp += QStringLiteral(" fo:border-top=\"%1\" fo:border-bottom=\"%2\" fo:border-left=\"%3\" fo:border-right=\"%4\"")
                    .arg(border(cf.topBorder(), cf.topBorderBrush(), cf.topBorderStyle()),
                         border(cf.bottomBorder(), cf.bottomBorderBrush(), cf.bottomBorderStyle()),
                         border(cf.leftBorder(), cf.leftBorderBrush(), cf.leftBorderStyle()),
                         border(cf.rightBorder(), cf.rightBorderBrush(), cf.rightBorderStyle()));
                if (cf.background().style() != Qt::NoBrush) cp += QStringLiteral(" fo:background-color=\"%1\"").arg(hex(cf.background().color()));
                const auto va = cf.verticalAlignment();
                cp += QStringLiteral(" style:vertical-align=\"%1\"").arg(va == QTextCharFormat::AlignBottom ? QStringLiteral("bottom")
                                                                       : va == QTextCharFormat::AlignMiddle ? QStringLiteral("middle") : QStringLiteral("top"));
                const QString cName = style(QStringLiteral("table-cell"), QStringLiteral("<style:table-cell-properties") + cp + QStringLiteral("/>"), QStringLiteral("Ce"));
                QString content = range(cell.begin(), cell.end(), qMax<qreal>(15, cw - (cf.leftPadding() + cf.rightPadding()) * 0.75));
                if (content.isEmpty()) content = QStringLiteral("<text:p/>");
                x += QStringLiteral("<table:table-cell table:style-name=\"%1\" office:value-type=\"string\"%2>").arg(cName,
                        span > 1 ? QStringLiteral(" table:number-columns-spanned=\"%1\"").arg(span) : QString())
                     + content + QStringLiteral("</table:table-cell>");
            }
            x += QStringLiteral("</table:table-row>");
        }
        return x + QStringLiteral("</table:table>");
    }

    QString range(QTextFrame::iterator it, QTextFrame::iterator end, qreal availPt)
    {
        QString out;
        for (; it != end; ++it) {
            if (QTextFrame* f = it.currentFrame()) {
                if (auto* t = qobject_cast<QTextTable*>(f)) out += table(t, availPt);
                else out += range(f->begin(), f->end(), availPt);
            } else if (it.currentBlock().isValid()) {
                out += para(it.currentBlock());
            }
        }
        return out;
    }
};

} // namespace

QByteArray toOdt(const QTextDocument& doc, const QString& title,
                 const std::function<QStringList(const QString&)>& fontFiles)
{
    return OdtWriter(doc, fontFiles).write(title);
}

} // namespace SheetPrint
