#include "Exporter.h"
#include "TrechoFont.h"

#include "BookSeams.h"
#include "ProjectModel.h"
#include "ProjectStorage.h"
#include "SceneUtils.h"
#include "ScreenplayFormat.h"
#include "Fountain.h"
#include "ZipWriter.h"
#include "WordCounter.h"
#include "GlossaryStore.h"
#include "ConstrutorStore.h"
#include "TerritorioStore.h"
#include "MapPinsStore.h"
#include "ElementsStore.h"
#include "RoleTiers.h"
#include "SheetPrint.h"
#include "CharacterSheetPanel.h"

#include <QBuffer>
#include <QRawFont>
#include <QCoreApplication>
#include <QSettings>
#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProgressDialog>
#include <QFont>
#include <QImage>
#include <QLocale>
#include <QMarginsF>
#include <QAbstractTextDocumentLayout>
#include <QFontMetricsF>
#include <QPainter>
#include <QPalette>
#include <QHash>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <QUuid>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentWriter>
#include <QTextTable>
#include <QTextFrame>
#include <QTextLayout>
#include <algorithm>
#include <cmath>
#include <functional>

namespace {
// O HTML salvo carrega a cor de texto do tema da tela (clara, pra fundo escuro),
// que sobre papel claro (ODT/EPUB) ou fundo trocado (preview) fica
// ilegível/errada. Força o foreground de todo o documento pra uma cor fixa,
// preservando negrito/itálico/sublinhado e os marca-textos (que são cor de
// fundo). Exportação sempre chama com preto; o preview de e-reader passa a
// cor de tinta da paleta ativa (clara ou escura).
void forceTextColor(QTextDocument& doc, const QColor& color) {
    QTextCursor c(&doc);
    c.select(QTextCursor::Document);
    QTextCharFormat fmt;
    fmt.setForeground(color);
    c.mergeCharFormat(fmt);
}

// Remove os marca-textos (cor de fundo do texto). Itera fragmento a fragmento,
// coletando os ranges com fundo (e o formato já SEM background) antes de alterar,
// pra não invalidar a iteração. Usa setCharFormat com clearBackground em vez de
// mesclar um brush "vazio" — QBrush(Qt::NoBrush) tem cor preta por padrão e o
// gravador ODF a escreveria como fundo preto. O único background no texto do
// app é o marcador, então isso só apaga marca-textos.
void stripMarkers(QTextDocument& doc) {
    struct Range { int from; int to; QTextCharFormat fmt; };
    QList<Range> ranges;
    for (QTextBlock blk = doc.begin(); blk.isValid(); blk = blk.next()) {
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            QTextCharFormat fmt = frag.charFormat();
            if (fmt.background().style() == Qt::NoBrush) continue;
            fmt.clearBackground();
            ranges.append({ frag.position(), frag.position() + frag.length(), fmt });
        }
    }
    for (const Range& r : ranges) {
        QTextCursor c(&doc);
        c.setPosition(r.from);
        c.setPosition(r.to, QTextCursor::KeepAnchor);
        c.setCharFormat(r.fmt);
    }
}

// ── Helpers do EPUB ──
QString escXml(const QString& s) {
    QString o = s;
    o.replace(QChar('&'), QStringLiteral("&amp;"));
    o.replace(QChar('<'), QStringLiteral("&lt;"));
    o.replace(QChar('>'), QStringLiteral("&gt;"));
    o.replace(QChar('"'), QStringLiteral("&quot;"));
    return o;
}

QString mimeToExt(const QString& mime) {
    if (mime == QLatin1String("image/png")) return QStringLiteral("png");
    if (mime == QLatin1String("image/gif")) return QStringLiteral("gif");
    if (mime == QLatin1String("image/webp")) return QStringLiteral("webp");
    if (mime == QLatin1String("image/svg+xml")) return QStringLiteral("svg");
    return QStringLiteral("jpg");
}

// "data:<mime>;base64,<b64>" → (mime, bytes). false se não for data-url base64.
bool parseDataUrl(const QString& url, QString& mimeOut, QByteArray& bytesOut) {
    if (!url.startsWith(QLatin1String("data:"))) return false;
    const int comma = url.indexOf(QChar(','));
    if (comma < 0) return false;
    const QString header = url.mid(5, comma - 5); // ex: "image/jpeg;base64"
    if (!header.contains(QLatin1String("base64"))) return false;
    mimeOut = header.section(QChar(';'), 0, 0);
    bytesOut = QByteArray::fromBase64(url.mid(comma + 1).toLatin1());
    return !bytesOut.isEmpty();
}

// O toHtml() do Qt cola em cada parágrafo as medidas do editor (margem de
// 12 px, recuo zero, -qt-*) e em cada trecho a cor preta forçada. No EPUB isso
// passa por cima do CSS do livro: some o recuo, os parágrafos ganham vão de
// página da web e o preto fixo pode sumir no modo noturno do leitor. Sobra só
// o que é do texto: negrito, itálico, sublinhado, marcador, alinhamento.
// Os arquivos de uma fonte que vem com o app, pra embutir no EPUB e no DOCX:
// no máximo quatro (regular, negrito, itálico, negrito itálico). Prefere os
// estáticos da pasta static/: o Word e muitos leitores de EPUB se perdem nos
// "VariableFont". Fonte do sistema não tem arquivo aqui (vazio).
struct EmbedFace { QString path; bool bold = false; bool italic = false; };
QList<EmbedFace> bundledFaces(const QString& family)
{
    QStringList paths = TrechoFont::appFontFiles().value(family.toLower());
    QStringList statics;
    for (const QString& p : std::as_const(paths))
        if (!p.contains(QLatin1String("VariableFont"), Qt::CaseInsensitive)) statics << p;
    if (!statics.isEmpty()) paths = statics;
    struct Pick { QString path; int weight = 0; int dist = 1 << 20; };
    Pick picks[2][2];   // [itálico][negrito]
    for (const QString& path : std::as_const(paths)) {
        const QRawFont raw(path, 12);
        if (!raw.isValid()) continue;
        // O peso vem do OS/2 (usWeightClass): o QRawFont diz 400 pra Lora
        // Medium e SemiBold, e a Medium (primeira na ordem) entrava como o
        // "normal". O LibreOffice registra a Medium como outra família e
        // trocava o texto normal pelo itálico (15/12/2026).
        int w = raw.weight();
        const QByteArray os2 = raw.fontTable("OS/2");
        if (os2.size() >= 6) w = (int(uchar(os2.at(4))) << 8) | int(uchar(os2.at(5)));
        const int italic = raw.style() == QFont::StyleNormal ? 0 : 1;
        for (int bold = 0; bold < 2; ++bold) {
            const int d = qAbs(w - (bold ? 700 : 400));
            if (d < picks[italic][bold].dist) picks[italic][bold] = { path, w, d };
        }
    }
    QList<EmbedFace> out;
    QSet<QString> used;
    for (int italic = 0; italic < 2; ++italic)
        for (int bold = 0; bold < 2; ++bold) {
            const Pick& pk = picks[italic][bold];
            if (pk.path.isEmpty() || used.contains(pk.path)) continue;
            if (bold && pk.weight < 600) continue;   // o "negrito" que é o próprio regular
            used.insert(pk.path);
            out.append({ pk.path, bold == 1, italic == 1 });
        }
    return out;
}

// O font-family sai de tudo, MENOS do trecho que a pessoa marcou com fonte
// própria (TrechoFont.h): esse fica, sem a marca e com um genérico de reserva,
// e o nome vai pra trechoFonts pra fonte poder ir junto no EPUB.
QString cleanBodyXhtml(const QString& body, QSet<QString>* trechoFonts = nullptr) {
    static const QRegularExpression styleRe(QStringLiteral("\\sstyle=\"([^\"]*)\""));
    QString out;
    out.reserve(body.size());
    int last = 0;
    auto it = styleRe.globalMatch(body);
    while (it.hasNext()) {
        const auto m = it.next();
        out += body.mid(last, m.capturedStart() - last);
        QStringList keep;
        for (const QString& decl : m.captured(1).split(QChar(';'), Qt::SkipEmptyParts)) {
            const int colon = decl.indexOf(QChar(':'));
            if (colon < 0) continue;
            const QString prop = decl.left(colon).trimmed().toLower();
            if (prop == QLatin1String("font-family") && decl.contains(TrechoFont::marker())) {
                QString family;
                for (QString f : decl.mid(colon + 1).split(QChar(','), Qt::SkipEmptyParts)) {
                    f = f.trimmed();
                    f.remove(QChar('\'')).remove(QChar('"'));
                    if (!f.isEmpty() && f != TrechoFont::marker()) { family = f; break; }
                }
                if (!family.isEmpty()) {
                    keep << QStringLiteral("font-family: '%1', serif").arg(family.toHtmlEscaped());
                    if (trechoFonts) trechoFonts->insert(family);
                }
                continue;
            }
            if (prop.startsWith(QLatin1String("margin")) || prop.startsWith(QLatin1String("-qt-"))
                || prop == QLatin1String("text-indent") || prop == QLatin1String("color")
                || prop == QLatin1String("font-family") || prop == QLatin1String("font-size"))
                continue;
            keep << decl.trimmed();
        }
        if (!keep.isEmpty()) out += QStringLiteral(" style=\"%1;\"").arg(keep.join(QStringLiteral("; ")));
        last = m.capturedEnd();
    }
    out += body.mid(last);
    return out;
}

// Marca o primeiro parágrafo com texto do capítulo (class="first", sem recuo,
// como nos livros) e, se pedido, embrulha a primeira letra na capitular. Fala
// de travessão ou aspas não ganha capitular (fica estranho); o parágrafo
// continua sem recuo. Devolve a letra embrulhada (vazio = sem capitular).
QString markFirstParagraph(QString& body, bool dropCap) {
    int pos = 0;
    while ((pos = body.indexOf(QLatin1String("<p"), pos)) >= 0) {
        const QChar after = pos + 2 < body.size() ? body.at(pos + 2) : QChar();
        if (after != QChar('>') && !after.isSpace()) { pos += 2; continue; }   // <pre>, <param>...
        const int gt = body.indexOf(QChar('>'), pos);
        const int end = body.indexOf(QLatin1String("</p>"), gt);
        if (gt < 0 || end < 0) return QString();
        // o primeiro caractere de texto do parágrafo
        int i = gt + 1, textAt = -1;
        while (i < end) {
            const QChar c = body.at(i);
            if (c == QChar('<')) { const int close = body.indexOf(QChar('>'), i); if (close < 0) break; i = close + 1; continue; }
            if (c.isSpace()) { ++i; continue; }
            if (c == QChar('&') && body.mid(i, 6) == QLatin1String("&#160;")) { i += 6; continue; }
            textAt = i;
            break;
        }
        if (textAt < 0) { pos = end + 4; continue; }   // parágrafo vazio: o próximo
        body.insert(pos + 2, QStringLiteral(" class=\"first\""));
        textAt += 14;
        const QChar c = body.at(textAt);
        if (!dropCap || !c.isLetterOrNumber()) return QString();
        const int len = (c.isHighSurrogate() && textAt + 1 < body.size()) ? 2 : 1;
        const QString letter = body.mid(textAt, len);
        body.insert(textAt + len, QStringLiteral("</span>"));
        body.insert(textAt, QStringLiteral("<span class=\"dropcap\">"));
        return letter;
    }
    return QString();
}

QString romanNumeral(int n) {
    static const int v[] = { 1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1 };
    static const char* s[] = { "M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I" };
    QString r;
    for (int i = 0; i < 13 && n > 0; ++i)
        while (n >= v[i]) { r += QLatin1String(s[i]); n -= v[i]; }
    return r;
}
}

Exporter::Exporter(ProjectModel* model, const QString& projectRoot, const DocStyle& style)
    : m_model(model), m_root(projectRoot), m_style(style) {}

namespace {
// Corpo do texto na exportação para página (ODT/PDF/DOCX). O preview de
// e-reader não usa isto — lá vale o tamanho do editor.
constexpr double kExportBodyPt = 12.0;
// userState que marca bloco de título de capítulo, pra ele escapar do reescalo.
constexpr int kExportTitleBlock = 101;

} // namespace

void Exporter::applyParagraphStyle(QTextDocument& doc, double bodyPointSize) const {
    // O editor trabalha em tamanho de LEITURA EM TELA (16pt é comum). Numa
    // folha A4 isso rende poucas palavras por linha e faz a página parecer
    // toda margem — foi exatamente o que apareceu num manuscrito de 468
    // páginas. Pra papel, o corpo vai pra kExportBodyPt.
    const double target = bodyPointSize > 0 ? bodyPointSize : m_style.fontSize;
    if (!m_style.fontFamily.isEmpty()) {
        QFont f(m_style.fontFamily);
        f.setPointSizeF(target);
        doc.setDefaultFont(f);

        // Fonte: o texto segue a do projeto (a padrão do documento, logo acima),
        // menos o trecho com fonte própria (a carta, a mensagem; TrechoFont.h).
        // Sem isto, um capítulo salvo quando o projeto tinha outra fonte saía
        // com a antiga, e um texto colado do Word saía em Calibri.
        struct Fix { int pos; int len; QTextCharFormat fmt; };
        QVector<Fix> fixes;
        const QStringList projectFamilies{ m_style.fontFamily };
        for (QTextBlock blk = doc.begin(); blk.isValid(); blk = blk.next()) {
            if (blk.userState() == kExportTitleBlock) continue;
            for (QTextBlock::iterator it = blk.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid() || frag.length() == 0) continue;
                QTextCharFormat cf = frag.charFormat();
                if (cf.isImageFormat() || TrechoFont::isTrecho(cf)) continue;
                if (cf.fontFamilies().toStringList() == projectFamilies) continue;
                // explícita, não apagada: o ODT não olha a fonte padrão do
                // documento e escreveria a da interface (Segoe UI)
                cf.clearProperty(QTextFormat::FontFamily);
                cf.setFontFamilies(projectFamilies);
                fixes.append({ frag.position(), frag.length(), cf });
            }
        }
        for (const Fix& fx : std::as_const(fixes)) {
            QTextCursor fc(&doc);
            fc.setPosition(fx.pos);
            fc.setPosition(fx.pos + fx.len, QTextCursor::KeepAnchor);
            fc.setCharFormat(fx.fmt);
        }
    }

    if (bodyPointSize > 0 && m_style.fontSize > 0) {
        // Reescala PROPORCIONAL, não tamanho fixo: quem deixou um trecho maior
        // de propósito (epígrafe, grito) continua maior depois da conversão.
        // Título de capítulo fica de fora — ele é marcado na inserção e já
        // nasce dimensionado.
        const double factor = bodyPointSize / m_style.fontSize;
        struct Resize { int pos; int len; double pt; };
        QVector<Resize> plan;
        for (QTextBlock blk = doc.begin(); blk.isValid(); blk = blk.next()) {
            if (blk.userState() == kExportTitleBlock) continue;
            for (QTextBlock::iterator it = blk.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid() || frag.length() == 0) continue;
                double pt = frag.charFormat().fontPointSize();
                if (pt <= 0) pt = m_style.fontSize;   // herdou do documento
                plan.append({ frag.position(), frag.length(), pt * factor });
            }
        }
        // Aplica depois de mapear: mexer no documento durante a varredura
        // invalida os fragmentos que ainda não foram lidos.
        for (const Resize& r : plan) {
            QTextCursor fc(&doc);
            fc.setPosition(r.pos);
            fc.setPosition(r.pos + r.len, QTextCursor::KeepAnchor);
            QTextCharFormat cf;
            cf.setFontPointSize(r.pt);
            fc.mergeCharFormat(cf);
        }
    }

    QTextBlockFormat bf;
    bf.setLineHeight(m_style.lineHeightPercent, QTextBlockFormat::ProportionalHeight);
    bf.setTopMargin(m_style.spacingBefore);
    bf.setBottomMargin(m_style.spacingAfter);
    QTextCursor edit(&doc);
    edit.beginEditBlock();
    for (QTextBlock blk = doc.begin(); blk.isValid(); blk = blk.next()) {
        if (blk.userState() == kExportTitleBlock) continue;   // já nasce com o espaço dele
        // Verso centralizado (ou à direita) não leva recuo de parágrafo: sairia torto.
        const bool aside = blk.blockFormat().alignment() & (Qt::AlignHCenter | Qt::AlignRight);
        bf.setTextIndent(m_style.firstLineIndent && !aside ? 30 : 0);
        QTextCursor(blk).mergeBlockFormat(bf);
    }
    edit.endEditBlock();
}

QString Exporter::previewCss(const QColor& fg, const QColor& bg) const {
    const QString lh = QString::number(m_style.lineHeightPercent / 100.0, 'f', 2);
    const QString indent = m_style.firstLineIndent ? QStringLiteral("1.5em") : QStringLiteral("0");
    QString bodyExtra = QStringLiteral("color: %1;").arg(fg.name());
    if (bg.isValid()) bodyExtra += QStringLiteral(" background-color: %1;").arg(bg.name());
    return QStringLiteral("body { font-family: Georgia, 'Times New Roman', serif; line-height: ")
        + lh + QStringLiteral("; margin: 0 5%; ") + bodyExtra + QStringLiteral(" }\n")
        + QStringLiteral("p { margin: 0 0 0.4em; text-indent: ") + indent + QStringLiteral("; }\n")
        + QStringLiteral("h1.chapter-title { text-align: center; font-weight: bold; margin: 1em 0 1.5em; text-indent: 0; }\n")
        + QStringLiteral("strong, b { font-weight: bold; } em, i { font-style: italic; }\n")
        + QStringLiteral("u { text-decoration: underline; } s, del { text-decoration: line-through; }\n")
        + QStringLiteral("img { max-width: 100%; height: auto; display: block; margin: 1em auto; }\n");
}

namespace {
// Exporter não é QObject, então não existe tr() aqui. Sem um helper, o caminho
// de menor esforço vira QStringLiteral — foi assim que o aviso de exportação e
// os diálogos de salvar ficaram FORA da tradução desde sempre, sem ninguém
// notar. Toda string visível ao usuário neste arquivo passa por aqui.
QString subTr(const char* text) {
    return QCoreApplication::translate("Exporter", text);
}
} // namespace

QString Exporter::safeName(const QString& s) {
    QString out = s;
    out.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("-"));
    out = out.trimmed();
    return out.isEmpty() ? subTr(QT_TRANSLATE_NOOP("Exporter", "Documento")) : out;
}

QString Exporter::chapterHtmlPrimary(const Chapter& ch) const {
    if (ch.file.isEmpty()) return QString();
    bool ok = false;
    const QString full = ProjectStorage::readChapter(m_root, ch.file, &ok);
    if (!ok) return QString();

    QStringList segs = SceneUtils::splitHtmlIntoScenes(full);
    const int n = qMin(ch.scenes.size(), segs.size());
    for (int i = 0; i < n; ++i) {
        const Scene& sc = ch.scenes.at(i);
        QString primaryId;
        for (const Variation& v : sc.variations)
            if (v.isPrimary) { primaryId = v.id; break; }
        // A variação ativa já está refletida no segmento do arquivo. Só trocamos
        // quando a primária é OUTRA — aí lemos o arquivo dela.
        if (!primaryId.isEmpty() && primaryId != sc.activeVariationId) {
            const QString path =
                ProjectStorage::variationPath(m_root, ch.manuscriptId, sc.id, primaryId);
            bool vok = false;
            const QString varHtml = ProjectStorage::readText(path, &vok);
            if (vok && !varHtml.trimmed().isEmpty()) segs[i] = varHtml;
        }
    }
    return SceneUtils::joinScenesHtml(segs);
}

QString Exporter::itemHtml(const DrawerItem& it) const {
    if (it.isSheet)
        return ProjectModel::characterSheetToHtml(it.sheet, it.title, QString(), QString());
    if (it.hasInlineHtml) return it.html;
    if (!it.file.isEmpty()) {
        bool ok = false;
        const QString txt = ProjectStorage::readText(
            ProjectStorage::joinPath(m_root, it.file), &ok);
        if (ok) return txt;
    }
    return it.html; // pode estar vazio
}

namespace {
// Largura útil da folha A4 com 1 polegada de margem, na régua de 96 dpi: a
// mesma do PDF, do DOCX e da prévia.
constexpr qreal kSheetWidthPx = (210.0 - 2 * 25.4) * 96.0 / 25.4;
}

void Exporter::buildSheetDocument(QTextDocument& doc, const DrawerItem& it, qreal widthPx) const {
    SheetPrint::Source s;
    s.sheet = it.sheet;
    const Element* e = (m_elements && !it.elementId.isEmpty()) ? m_elements->findElement(it.elementId) : nullptr;
    s.type = !it.elementType.isEmpty() ? it.elementType
           : (e && !e->type.isEmpty() ? e->type : QStringLiteral("character"));
    s.name = e && !e->name.isEmpty() ? e->name : it.title;
    if (e) {
        s.aliases = e->aliases.join(QStringLiteral(", "));
        s.photo = e->image;
    }
    QString role = it.role;
    if (role.isEmpty() && e) role = e->role;
    if (s.type == QStringLiteral("setting")) role = QCoreApplication::translate("CharacterSheetPanel", "Cenário");
    else if (s.type == QStringLiteral("object")) role = QCoreApplication::translate("CharacterSheetPanel", "Objeto");
    else if (!role.isEmpty()) role = RoleTiers::roleDisplayName(role);
    s.role = role.toUpper();
    static const QStringList known = { QStringLiteral("dossie"), QStringLiteral("infobox"), QStringLiteral("prontuario"),
                                       QStringLiteral("revista"), QStringLiteral("abas") };
    s.layout = known.contains(it.sheet.layout) ? it.sheet.layout : CharacterSheetPanel::defaultLayout(s.type);
    s.family = m_style.fontFamily;
    SheetPrint::build(doc, s, widthPx);
}

QByteArray Exporter::exportSheet(const DrawerItem& it, Format fmt) const {
    QTextDocument doc;
    buildSheetDocument(doc, it, kSheetWidthPx);
    if (fmt == Format::Odt) {   // o do Qt desmonta as tabelas
        return SheetPrint::toOdt(doc, it.title, [](const QString& family) {
            QStringList files;
            for (const EmbedFace& f : bundledFaces(family)) files << f.path;
            return files;
        });
    }
    return writeDoc(doc, fmt, it.title);
}

QString Exporter::formatExt(Format fmt) {
    switch (fmt) {
        case Format::Pdf:  return QStringLiteral("pdf");
        case Format::Epub: return QStringLiteral("epub");
        case Format::Docx: return QStringLiteral("docx");
        case Format::Fountain: return QStringLiteral("fountain");
        default:           return QStringLiteral("odt");
    }
}

QByteArray Exporter::writeDoc(QTextDocument& doc, Format fmt, const QString& docTitle) const {
    if (fmt == Format::Docx) return docxFromDocument(doc);

    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    if (fmt == Format::Pdf) {
        QPdfWriter writer(&buf);
        // 300 dpi (qualidade de impressão) em vez do default 1200 — corta o custo
        // de rasterização em ~16x, sem perda perceptível: texto é vetorial.
        writer.setResolution(300);
        writer.setPageSize(QPageSize(QPageSize::A4));
        // 1 polegada = 25,4 mm nos quatro lados, igual ao DOCX e ao preset de
        // submissão — exportar o mesmo capítulo em formatos diferentes tem
        // que dar a mesma página.
        writer.setPageMargins(QMarginsF(25.4, 25.4, 25.4, 25.4), QPageLayout::Millimeter);
        writer.setTitle(docTitle.trimmed().isEmpty()
            ? (m_model ? m_model->projectName() : QString()) : docTitle);

        // ARMADILHA DO QT: QTextDocument::print() aplica 2 cm de margem POR
        // CONTA PRÓPRIA quando o documento não tem pageSize definido — ele
        // clona o doc e sobrescreve o formato do frame raiz, e é por isso que
        // zerar documentMargin/frameFormat aqui não muda nada. Essa margem
        // SOMA com a do writer: 25,4 mm viravam 45 mm na página.
        //
        // Definir o pageSize faz o documento contar como "paginado", e aí o
        // print() respeita só a margem do writer. Medido: 45,2 mm -> 28,3 mm
        // (os 2,9 mm que sobram são o recuo de primeira linha do autor).
        // O pageSize tem que vir na régua de 96 dpi (a que o Qt assume para
        // documento), NÃO em pixels do device: passar device pixels dá uma
        // página 3x maior que a real e o texto sai microscópico.
        const QRect paint = writer.pageLayout().paintRectPixels(writer.resolution());
        const double escala = writer.resolution() / 96.0;
        doc.setPageSize(QSizeF(paint.width() / escala, paint.height() / escala));
        doc.print(&writer);
    } else {
        QTextDocumentWriter writer(&buf, "ODF");
        writer.write(&doc);
    }
    buf.close();
    return bytes;
}

QByteArray Exporter::docxFromDocument(QTextDocument& doc, const QString& runningHeader,
                                      const DocxPage* pageIn) const {
    const DocxPage page = pageIn ? *pageIn : DocxPage();
    const bool hasHeader = !runningHeader.isEmpty() || page.pageNumberOnly;
    // EMU (English Metric Units): unidade de tamanho do DrawingML. 1 px (96dpi) =
    // 9525 EMU. Twips (1/20 pt): unidade de medida do WordprocessingML; 1 px = 15.
    constexpr qint64 kEmuPerPx  = 9525;
    constexpr int    kTwipsPerPx = 15;
    // Largura útil da página (A4 com margem de 1 polegada dos dois lados:
    // 11906 - 2×1440 = 9026 twips) → EMU. Tem que andar junto com o pgMar lá
    // embaixo: imagem calibrada pra margem antiga vaza pra fora.
    const qint64 kMaxImgCx = qint64(page.widthTw - page.leftTw - page.rightTw) * 635;

    struct Img { QString path; QByteArray bytes; QString rId; };
    QList<Img> images;
    int drawingId = 0;

    auto colorHex = [](const QColor& c) {
        return QString::asprintf("%02X%02X%02X", c.red(), c.green(), c.blue());
    };

    // <w:rPr> a partir do formato do fragmento. Foreground é ignorado: forceTextColor
    // já uniformizou pra preto (default do Word). Marca-texto vira sombreamento (w:shd).
    // A ordem dos filhos de <w:rPr> é fixada pelo schema OOXML (CT_RPr):
    // rFonts → b → i → strike → sz/szCs → u → shd. Fora de ordem, Word tolera
    // mas LibreOffice/Google Docs recusam o arquivo.
    QSet<QString> usedFamilies;   // pra embutir as que vêm com o app (fontTable)
    auto runPropsXml = [&](const QTextCharFormat& f) -> QString {
        QString p;
        const QFont fnt = f.font();
        if (f.hasProperty(QTextFormat::FontFamilies)) {
            const QStringList fams = f.fontFamilies().toStringList();
            if (!fams.isEmpty()) {
                p += QStringLiteral("<w:rFonts w:ascii=\"%1\" w:hAnsi=\"%1\" w:cs=\"%1\"/>")
                         .arg(escXml(fams.first()));
                usedFamilies.insert(fams.first());
            }
        }
        if (fnt.bold())      p += QStringLiteral("<w:b/>");
        if (fnt.italic())    p += QStringLiteral("<w:i/>");
        if (fnt.strikeOut()) p += QStringLiteral("<w:strike/>");
        // Cor só quando não é preto (o texto do livro chega todo preto do
        // forceTextColor; a ficha usa cinza e a cor de destaque).
        if (f.foreground().style() != Qt::NoBrush) {
            const QColor c = f.foreground().color();
            if (c.isValid() && (c.red() | c.green() | c.blue()) != 0)
                p += QStringLiteral("<w:color w:val=\"%1\"/>").arg(colorHex(c));
        }
        if (f.hasProperty(QTextFormat::FontLetterSpacing) && f.fontLetterSpacingType() == QFont::AbsoluteSpacing
            && f.fontLetterSpacing() > 0)
            p += QStringLiteral("<w:spacing w:val=\"%1\"/>").arg(qRound(f.fontLetterSpacing() * kTwipsPerPx));
        if (f.hasProperty(QTextFormat::FontPointSize) && f.fontPointSize() > 0) {
            const int halfPt = qRound(f.fontPointSize() * 2);
            p += QStringLiteral("<w:sz w:val=\"%1\"/><w:szCs w:val=\"%1\"/>").arg(halfPt);
        }
        if (fnt.underline()) p += QStringLiteral("<w:u w:val=\"single\"/>");
        if (f.background().style() != Qt::NoBrush) {
            p += QStringLiteral("<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"%1\"/>")
                     .arg(colorHex(f.background().color()));
        }
        return p.isEmpty() ? QString() : QStringLiteral("<w:rPr>") + p + QStringLiteral("</w:rPr>");
    };

    auto drawingRunXml = [&](const QString& rId, int id, qint64 cx, qint64 cy) {
        return QStringLiteral(
            "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">"
            "<wp:extent cx=\"%1\" cy=\"%2\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>"
            "<wp:docPr id=\"%3\" name=\"Imagem %3\"/>"
            "<wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></wp:cNvGraphicFramePr>"
            "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
            "<pic:pic><pic:nvPicPr><pic:cNvPr id=\"%3\" name=\"Imagem %3\"/><pic:cNvPicPr/></pic:nvPicPr>"
            "<pic:blipFill><a:blip r:embed=\"%4\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>"
            "<pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"%1\" cy=\"%2\"/></a:xfrm>"
            "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic>"
            "</a:graphicData></a:graphic></wp:inline></w:drawing></w:r>")
            .arg(QString::number(cx), QString::number(cy), QString::number(id), rId);
    };

    // ── Corpo: um <w:p> por bloco, um <w:r> por fragmento ──
    const QString pgSzMar = QStringLiteral(
        "<w:pgSz w:w=\"%1\" w:h=\"%2\"/>"
        "<w:pgMar w:top=\"%3\" w:right=\"%4\" w:bottom=\"%5\" "
        "w:left=\"%6\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>")
        .arg(page.widthTw).arg(page.heightTw).arg(page.topTw).arg(page.rightTw)
        .arg(page.bottomTw).arg(page.leftTw);

    bool afterSectionBreak = false;
    auto paraXml = [&](const QTextBlock& blk) -> QString {
        const QTextBlockFormat bf = blk.blockFormat();

        // Ordem fixa do schema OOXML (CT_PPr): pageBreakBefore → spacing → ind → jc → sectPr.
        QString pPr;
        // A quebra de seção da página de rosto já começa página nova.
        if ((bf.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) && !afterSectionBreak)
            pPr += QStringLiteral("<w:pageBreakBefore/>");
        afterSectionBreak = false;

        QString spacing;
        if (bf.topMargin() > 0)
            spacing += QStringLiteral(" w:before=\"%1\"").arg(qRound(bf.topMargin() * kTwipsPerPx));
        if (bf.bottomMargin() > 0)
            spacing += QStringLiteral(" w:after=\"%1\"").arg(qRound(bf.bottomMargin() * kTwipsPerPx));
        if (bf.lineHeightType() == QTextBlockFormat::ProportionalHeight && bf.lineHeight() > 0)
            spacing += QStringLiteral(" w:line=\"%1\" w:lineRule=\"auto\"")
                           .arg(qRound(bf.lineHeight() * 240.0 / 100.0));
        else if (bf.lineHeightType() == QTextBlockFormat::FixedHeight && bf.lineHeight() > 0)
            spacing += QStringLiteral(" w:line=\"%1\" w:lineRule=\"exact\"")
                           .arg(qRound(bf.lineHeight() * kTwipsPerPx));
        if (!spacing.isEmpty())
            pPr += QStringLiteral("<w:spacing%1/>").arg(spacing);
        QString ind;
        if (bf.leftMargin() > 0)
            ind += QStringLiteral(" w:left=\"%1\"").arg(qRound(bf.leftMargin() * kTwipsPerPx));
        if (bf.rightMargin() > 0)
            ind += QStringLiteral(" w:right=\"%1\"").arg(qRound(bf.rightMargin() * kTwipsPerPx));
        if (bf.textIndent() > 0)
            ind += QStringLiteral(" w:firstLine=\"%1\"").arg(qRound(bf.textIndent() * kTwipsPerPx));
        else if (bf.textIndent() < 0)   // número da cena pendurado na margem
            ind += QStringLiteral(" w:hanging=\"%1\"").arg(qRound(-bf.textIndent() * kTwipsPerPx));
        if (!ind.isEmpty())
            pPr += QStringLiteral("<w:ind%1/>").arg(ind);

        const Qt::Alignment al = bf.alignment();
        if (al & Qt::AlignRight)        pPr += QStringLiteral("<w:jc w:val=\"right\"/>");
        else if (al & Qt::AlignHCenter) pPr += QStringLiteral("<w:jc w:val=\"center\"/>");
        else if (al & Qt::AlignJustify) pPr += QStringLiteral("<w:jc w:val=\"both\"/>");
        // Parágrafo vazio: a altura dele é a do tamanho da marca de parágrafo
        // (sem isso, um respiro de 4 px virava uma linha inteira no Word).
        if (blk.length() <= 1) {
            const QTextCharFormat mark = blk.charFormat();
            if (mark.hasProperty(QTextFormat::FontPointSize) && mark.fontPointSize() > 0)
                pPr += QStringLiteral("<w:rPr><w:sz w:val=\"%1\"/><w:szCs w:val=\"%1\"/></w:rPr>")
                           .arg(qMax(2, qRound(mark.fontPointSize() * 2)));
        }

        // Fim da página de rosto: a seção dela não tem cabeçalho, e a seguinte
        // recomeça a contagem — a primeira página do roteiro é a 1.
        if (page.titleEndState >= 0 && blk.userState() == page.titleEndState) {
            pPr += QStringLiteral("<w:sectPr>") + pgSzMar + QStringLiteral("</w:sectPr>");
            afterSectionBreak = true;
        }

        if (!pPr.isEmpty())
            pPr = QStringLiteral("<w:pPr>") + pPr + QStringLiteral("</w:pPr>");

        QString runs;
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            const QTextCharFormat cf = frag.charFormat();

            if (cf.isImageFormat()) {
                const QTextImageFormat imf = cf.toImageFormat();
                QString mime;
                QByteArray bytes;
                if (!parseDataUrl(imf.name(), mime, bytes)) continue;

                // Word só lê com folga PNG/JPEG/GIF; o resto (webp/svg) re-encoda em PNG.
                QString ext = mimeToExt(mime);
                if (ext != QLatin1String("png") && ext != QLatin1String("jpg")
                    && ext != QLatin1String("gif")) {
                    const QImage im = QImage::fromData(bytes);
                    if (!im.isNull()) {
                        QByteArray out;
                        QBuffer ob(&out);
                        ob.open(QIODevice::WriteOnly);
                        if (im.save(&ob, "PNG")) { bytes = out; ext = QStringLiteral("png"); }
                    } else {
                        continue;
                    }
                }

                int wpx = qRound(imf.width());
                int hpx = qRound(imf.height());
                if (wpx <= 0 || hpx <= 0) {
                    const QImage im = QImage::fromData(bytes);
                    wpx = im.width();
                    hpx = im.height();
                }
                if (wpx <= 0) wpx = 300;
                if (hpx <= 0) hpx = 200;
                qint64 cx = qint64(wpx) * kEmuPerPx;
                qint64 cy = qint64(hpx) * kEmuPerPx;
                if (cx > kMaxImgCx) { cy = cy * kMaxImgCx / cx; cx = kMaxImgCx; }

                const QString rId = QStringLiteral("rId%1").arg(images.size() + 2);
                images.append({ QStringLiteral("media/image%1.%2").arg(images.size() + 1).arg(ext),
                                bytes, rId });
                runs += drawingRunXml(rId, ++drawingId, cx, cy);
            } else {
                const QString rp = runPropsXml(cf);
                // Quebras de linha leves (Shift+Enter) chegam como U+2028; viram <w:br/>.
                const QStringList lines = frag.text().split(QChar(0x2028));
                for (int li = 0; li < lines.size(); ++li) {
                    runs += QStringLiteral("<w:r>") + rp;
                    if (li > 0) runs += QStringLiteral("<w:br/>");
                    // Tabulação vira <w:tab/>: dentro de <w:t> o Word não garante.
                    const QStringList cells = lines.at(li).split(QLatin1Char('\t'));
                    for (int ci = 0; ci < cells.size(); ++ci) {
                        if (ci > 0) runs += QStringLiteral("<w:tab/>");
                        runs += QStringLiteral("<w:t xml:space=\"preserve\">")
                                + escXml(cells.at(ci)) + QStringLiteral("</w:t>");
                    }
                    runs += QStringLiteral("</w:r>");
                }
            }
        }
        return QStringLiteral("<w:p>") + pPr + runs + QStringLiteral("</w:p>");
    };

    // Tabelas (a ficha exportada é feita delas): <w:tbl> com as larguras,
    // fundo, fios e respiros de cada célula. Dentro da célula vale o mesmo
    // percurso do corpo, inclusive tabela dentro de tabela.
    std::function<QString(QTextFrame::iterator, QTextFrame::iterator, int)> rangeXml;
    auto borderXml = [&](const char* tag, qreal w, const QBrush& b, QTextFrameFormat::BorderStyle st) -> QString {
        if (w <= 0 || b.style() == Qt::NoBrush || st == QTextFrameFormat::BorderStyle_None) return QString();
        // w:sz em oitavos de ponto; 1 px = 0,75 pt
        return QStringLiteral("<w:%1 w:val=\"single\" w:sz=\"%2\" w:space=\"0\" w:color=\"%3\"/>")
            .arg(QLatin1String(tag)).arg(qMax(2, qRound(w * 6))).arg(colorHex(b.color()));
    };
    auto tableXml = [&](QTextTable* t, int availTw) -> QString {
        const int rows = t->rows(), cols = t->columns();
        const QList<QTextLength> cons = t->format().columnWidthConstraints();
        QList<int> w(cols, -1);
        int fixedSum = 0, varCount = 0;
        for (int c = 0; c < cols; ++c) {
            const QTextLength len = c < cons.size() ? cons.at(c) : QTextLength();
            if (len.type() == QTextLength::FixedLength) w[c] = qRound(len.rawValue() * kTwipsPerPx);
            else if (len.type() == QTextLength::PercentageLength) w[c] = qRound(availTw * len.rawValue() / 100.0);
            else { ++varCount; continue; }
            fixedSum += w[c];
        }
        if (varCount) {
            const int rest = qMax(varCount * 300, availTw - fixedSum) / varCount;
            for (int& x : w) if (x < 0) x = rest;
        }
        int total = 0;
        for (int x : w) total += x;
        QString x = QStringLiteral("<w:tbl><w:tblPr><w:tblW w:w=\"%1\" w:type=\"dxa\"/>"
            "<w:tblLayout w:type=\"fixed\"/><w:tblCellMar><w:top w:w=\"0\" w:type=\"dxa\"/>"
            "<w:left w:w=\"0\" w:type=\"dxa\"/><w:bottom w:w=\"0\" w:type=\"dxa\"/>"
            "<w:right w:w=\"0\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr><w:tblGrid>").arg(total);
        for (int c = 0; c < cols; ++c) x += QStringLiteral("<w:gridCol w:w=\"%1\"/>").arg(w[c]);
        x += QStringLiteral("</w:tblGrid>");
        for (int r = 0; r < rows; ++r) {
            x += QStringLiteral("<w:tr>");
            for (int c = 0; c < cols; ++c) {
                const QTextTableCell cell = t->cellAt(r, c);
                if (!cell.isValid() || cell.column() != c) continue;   // coberta por um colspan
                const int span = qMax(1, cell.columnSpan());
                int cw = 0;
                for (int k = c; k < qMin(cols, c + span); ++k) cw += w[k];
                const QTextTableCellFormat cf = cell.format().toTableCellFormat();
                QString pr = QStringLiteral("<w:tcW w:w=\"%1\" w:type=\"dxa\"/>").arg(cw);
                if (span > 1) pr += QStringLiteral("<w:gridSpan w:val=\"%1\"/>").arg(span);
                const bool continued = cell.row() != r;
                if (continued) pr += QStringLiteral("<w:vMerge/>");
                else if (cell.rowSpan() > 1) pr += QStringLiteral("<w:vMerge w:val=\"restart\"/>");
                const QString bd = borderXml("top", cf.topBorder(), cf.topBorderBrush(), cf.topBorderStyle())
                    + borderXml("left", cf.leftBorder(), cf.leftBorderBrush(), cf.leftBorderStyle())
                    + borderXml("bottom", cf.bottomBorder(), cf.bottomBorderBrush(), cf.bottomBorderStyle())
                    + borderXml("right", cf.rightBorder(), cf.rightBorderBrush(), cf.rightBorderStyle());
                if (!bd.isEmpty()) pr += QStringLiteral("<w:tcBorders>") + bd + QStringLiteral("</w:tcBorders>");
                if (cf.background().style() != Qt::NoBrush)
                    pr += QStringLiteral("<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"%1\"/>")
                              .arg(colorHex(cf.background().color()));
                const int pt = qRound(cf.topPadding() * kTwipsPerPx), pl = qRound(cf.leftPadding() * kTwipsPerPx);
                const int pb = qRound(cf.bottomPadding() * kTwipsPerPx), prr = qRound(cf.rightPadding() * kTwipsPerPx);
                pr += QStringLiteral("<w:tcMar><w:top w:w=\"%1\" w:type=\"dxa\"/><w:left w:w=\"%2\" w:type=\"dxa\"/>"
                                     "<w:bottom w:w=\"%3\" w:type=\"dxa\"/><w:right w:w=\"%4\" w:type=\"dxa\"/></w:tcMar>")
                          .arg(pt).arg(pl).arg(pb).arg(prr);
                if (cf.verticalAlignment() == QTextCharFormat::AlignMiddle) pr += QStringLiteral("<w:vAlign w:val=\"center\"/>");
                else if (cf.verticalAlignment() == QTextCharFormat::AlignBottom) pr += QStringLiteral("<w:vAlign w:val=\"bottom\"/>");
                QString content = continued ? QString() : rangeXml(cell.begin(), cell.end(), qMax(300, cw - pl - prr));
                // Toda célula termina num parágrafo, inclusive a que acaba numa tabela.
                if (content.isEmpty() || content.endsWith(QLatin1String("</w:tbl>"))) content += QStringLiteral("<w:p/>");
                x += QStringLiteral("<w:tc><w:tcPr>") + pr + QStringLiteral("</w:tcPr>") + content + QStringLiteral("</w:tc>");
            }
            x += QStringLiteral("</w:tr>");
        }
        return x + QStringLiteral("</w:tbl>");
    };
    rangeXml = [&](QTextFrame::iterator it, QTextFrame::iterator end, int availTw) -> QString {
        QString out;
        for (; it != end; ++it) {
            if (QTextFrame* f = it.currentFrame()) {
                if (auto* t = qobject_cast<QTextTable*>(f)) out += tableXml(t, availTw);
                else out += rangeXml(f->begin(), f->end(), availTw);
            } else if (it.currentBlock().isValid()) {
                out += paraXml(it.currentBlock());
            }
        }
        return out;
    };
    QString body = rangeXml(doc.rootFrame()->begin(), doc.rootFrame()->end(),
                            page.widthTw - page.leftTw - page.rightTw);

    // ── styles.xml: fonte/tamanho padrão do projeto como docDefaults ──
    const QString defFamily = m_style.fontFamily.isEmpty()
        ? QStringLiteral("Calibri") : m_style.fontFamily;
    const QString styles =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<w:docDefaults><w:rPrDefault><w:rPr>"
        "<w:rFonts w:ascii=\"") + escXml(defFamily) + QStringLiteral("\" w:hAnsi=\"")
        + escXml(defFamily) + QStringLiteral("\" w:cs=\"") + escXml(defFamily) + QStringLiteral("\"/>"
        "<w:sz w:val=\"") + QString::number(qRound(m_style.fontSize * 2)) + QStringLiteral("\"/>"
        "<w:szCs w:val=\"") + QString::number(qRound(m_style.fontSize * 2)) + QStringLiteral("\"/>"
        "</w:rPr></w:rPrDefault></w:docDefaults></w:styles>\n");

    // ── document.xml ──
    const QString document =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
        "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
        "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
        "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
        "<w:body>") + body + QStringLiteral(
        "<w:sectPr>") + (!hasHeader ? QString() : QStringLiteral(
        // titlePg impede o Word de repetir o cabeçalho na primeira página,
        // que é a capa e já traz nome e título.
        "<w:headerReference w:type=\"default\" r:id=\"rIdHdr\"/>"))
        // Margem de 1 polegada (1440 twips) nos quatro lados, cabeçalho a meia
        // polegada (720) do topo. Nasceu como exigência do formato de
        // submissão e virou o padrão de toda exportação: é a margem que o
        // olho espera num documento de texto, e dá espaço pra quem imprime
        // anotar na lateral.
        + pgSzMar
        + (page.titleEndState >= 0 ? QStringLiteral("<w:pgNumType w:start=\"1\"/>") : QString())
        // titlePg (não repetir o cabeçalho na primeira página, que é a capa)
        // vem DEPOIS de pgMar: a ordem dos filhos de CT_SectPr é fixada pelo
        // schema, e fora de ordem o Word tolera mas LibreOffice recusa o
        // arquivo inteiro — mesma armadilha já anotada no <w:rPr> acima.
        + (!hasHeader ? QString() : QStringLiteral("<w:titlePg/>"))
        + QStringLiteral("</w:sectPr>"
        "</w:body></w:document>\n");

    // ── Fontes embutidas ──
    // As fontes que vêm com o Qenna não estão instaladas no Windows de quem
    // abre o DOCX (o app carrega só pra ele): sem embutir, o Word troca a
    // fonte do livro e a da carta por outra (achado do Pe, 08/12/2026). É o
    // mesmo "Inserir fontes no arquivo" do Word: o arquivo vai ofuscado
    // (.odttf, os 32 primeiros bytes XOR com a chave da fontTable, ECMA-376
    // 17.8.1). Fonte do sistema (Courier New, Calibri) fica só no nome.
    usedFamilies.insert(defFamily);
    QString fontTableBody, fontRels;
    QList<QPair<QString, QByteArray>> fontParts;   // word/fonts/... → bytes
    {
        QStringList fams(usedFamilies.begin(), usedFamilies.end());
        fams.sort(Qt::CaseInsensitive);
        int n = 0;
        for (const QString& fam : std::as_const(fams)) {
            QString embeds[4];   // regular, bold, italic, boldItalic (ordem do schema)
            for (const EmbedFace& face : bundledFaces(fam)) {
                QFile ff(face.path);
                if (!ff.open(QIODevice::ReadOnly)) continue;
                QByteArray data = ff.readAll();
                if (data.size() < 32) continue;
                const QUuid key = QUuid::createUuid();
                QByteArray kb = QByteArray::fromHex(key.toString(QUuid::Id128).toLatin1());
                std::reverse(kb.begin(), kb.end());
                for (int i = 0; i < 32; ++i) data[i] = char(data[i] ^ kb[i % 16]);
                ++n;
                const QString rId = QStringLiteral("rIdFont%1").arg(n);
                const QString part = QStringLiteral("fonts/font%1.odttf").arg(n);
                fontParts.append({ QStringLiteral("word/") + part, data });
                fontRels += QStringLiteral("<Relationship Id=\"%1\" "
                    "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/font\" "
                    "Target=\"%2\"/>").arg(rId, part);
                const int slot = (face.italic ? 2 : 0) + (face.bold ? 1 : 0);
                static const char* const tags[4] = { "embedRegular", "embedBold", "embedItalic", "embedBoldItalic" };
                embeds[slot] = QStringLiteral("<w:%1 r:id=\"%2\" w:fontKey=\"%3\"/>")
                    .arg(QLatin1String(tags[slot]), rId, key.toString(QUuid::WithBraces).toUpper());
            }
            const QString all = embeds[0] + embeds[1] + embeds[2] + embeds[3];
            if (!all.isEmpty())
                fontTableBody += QStringLiteral("<w:font w:name=\"%1\">").arg(escXml(fam)) + all
                               + QStringLiteral("</w:font>");
        }
    }
    const bool hasFonts = !fontParts.isEmpty();

    // ── document.xml.rels: estilos (rId1) + imagens ──
    QString rels =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" "
        "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" "
        "Target=\"styles.xml\"/>");
    for (const Img& im : images)
        rels += QStringLiteral("<Relationship Id=\"%1\" "
            "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
            "Target=\"%2\"/>").arg(im.rId, im.path);
    if (hasHeader)
        rels += QStringLiteral("<Relationship Id=\"rIdHdr\" "
            "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" "
            "Target=\"header1.xml\"/>");
    if (hasFonts)
        rels += QStringLiteral("<Relationship Id=\"rIdFonts\" "
            "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/fontTable\" "
            "Target=\"fontTable.xml\"/>"
            "<Relationship Id=\"rIdSettings\" "
            "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings\" "
            "Target=\"settings.xml\"/>");
    rels += QStringLiteral("</Relationships>\n");

    // ── Empacota ──
    ZipWriter zip;
    zip.addFile(QStringLiteral("[Content_Types].xml"), (QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Default Extension=\"png\" ContentType=\"image/png\"/>"
        "<Default Extension=\"jpg\" ContentType=\"image/jpeg\"/>"
        "<Default Extension=\"jpeg\" ContentType=\"image/jpeg\"/>"
        "<Default Extension=\"gif\" ContentType=\"image/gif\"/>"
        "<Override PartName=\"/word/document.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>")
        // Parte não declarada aqui faz o Word recusar o arquivo inteiro,
        // não só ignorar o cabeçalho.
        + (!hasHeader ? QString() : QStringLiteral(
            "<Override PartName=\"/word/header1.xml\" "
            "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>"))
        + (!hasFonts ? QString() : QStringLiteral(
            "<Default Extension=\"odttf\" ContentType=\"application/vnd.openxmlformats-officedocument.obfuscatedFont\"/>"
            "<Override PartName=\"/word/fontTable.xml\" "
            "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.fontTable+xml\"/>"
            "<Override PartName=\"/word/settings.xml\" "
            "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml\"/>"))
        + QStringLiteral("</Types>\n")).toUtf8());
    zip.addFile(QStringLiteral("_rels/.rels"), QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" "
        "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" "
        "Target=\"word/document.xml\"/></Relationships>\n"));
    if (hasHeader) {
        // "Sobrenome / Título / 3": o número é um campo PAGE, então o Word
        // renumera sozinho quando o texto cresce. instrText leva
        // xml:space=preserve porque os espaços em volta de PAGE fazem parte
        // do campo — sem eles o Word lê o nome do campo errado.
        const QString hdr = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<w:hdr xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<w:p><w:pPr><w:jc w:val=\"right\"/>"
            "<w:rPr><w:rFonts w:ascii=\"Courier New\" w:hAnsi=\"Courier New\"/>"
            "<w:sz w:val=\"24\"/><w:szCs w:val=\"24\"/></w:rPr></w:pPr>"
            "<w:r><w:rPr><w:rFonts w:ascii=\"Courier New\" w:hAnsi=\"Courier New\"/>"
            "<w:sz w:val=\"24\"/><w:szCs w:val=\"24\"/></w:rPr>"
            "<w:t xml:space=\"preserve\">%1</w:t></w:r>"
            "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r>"
            "<w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r>"
            "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"
            "<w:r><w:rPr><w:rFonts w:ascii=\"Courier New\" w:hAnsi=\"Courier New\"/>"
            "<w:sz w:val=\"24\"/><w:szCs w:val=\"24\"/></w:rPr>"
            "<w:t>%2</w:t></w:r>"
            "</w:p></w:hdr>\n")
            // Roteiro: só "2." no canto. Submissão: "Sobrenome / Título / 2".
            .arg(page.pageNumberOnly ? QString() : runningHeader.toHtmlEscaped() + QStringLiteral(" / "),
                 page.pageNumberOnly ? QStringLiteral(".") : QString());
        zip.addFile(QStringLiteral("word/header1.xml"), hdr.toUtf8());
    }
    zip.addFile(QStringLiteral("word/document.xml"), document.toUtf8());
    zip.addFile(QStringLiteral("word/styles.xml"), styles.toUtf8());
    zip.addFile(QStringLiteral("word/_rels/document.xml.rels"), rels.toUtf8());
    if (hasFonts) {
        zip.addFile(QStringLiteral("word/fontTable.xml"), (QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<w:fonts xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">")
            + fontTableBody + QStringLiteral("</w:fonts>\n")).toUtf8());
        zip.addFile(QStringLiteral("word/_rels/fontTable.xml.rels"), (QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">")
            + fontRels + QStringLiteral("</Relationships>\n")).toUtf8());
        // Sem o embedTrueTypeFonts o Word ignora as fontes que vieram no arquivo.
        zip.addFile(QStringLiteral("word/settings.xml"), QByteArrayLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
            "<w:embedTrueTypeFonts/></w:settings>\n"));
        for (const auto& fp : std::as_const(fontParts))
            zip.addFile(fp.first, fp.second, /*compress=*/true);
    }
    for (const Img& im : images)
        zip.addFile(QStringLiteral("word/") + im.path, im.bytes, /*compress=*/false);
    return zip.finish();
}

QByteArray Exporter::exportItem(const QString& html, bool includeMarkers, Format fmt,
                                const QString& docTitle) const {
    QTextDocument doc;
    doc.setHtml(html.isEmpty() ? QStringLiteral("<p></p>") : html);
    applyParagraphStyle(doc, kExportBodyPt);
    forceTextColor(doc, Qt::black);
    if (!includeMarkers) stripMarkers(doc);
    return writeDoc(doc, fmt, docTitle);
}

QByteArray Exporter::exportChapters(const QList<const Chapter*>& chapters, bool includeMarkers, Format fmt,
                                    const QString& docTitle) const {
    QTextDocument doc;
    buildChaptersDocument(doc, chapters, includeMarkers);
    return writeDoc(doc, fmt, docTitle);
}

void Exporter::buildChaptersDocument(QTextDocument& doc, const QList<const Chapter*>& chapters,
                                     bool includeMarkers) const {
    QTextCursor cur(&doc);
    bool first = true;
    for (const Chapter* ch : chapters) {
        // Abertura: "Prólogo", "Capítulo 3" e o título, em página nova (menos a
        // do primeiro). Até a 3.0 saía só o título cru, no canto; sem título,
        // tudo virava "Capítulo", até o prólogo (relato QW-FN2RH).
        insertChapterOpening(cur, *ch, first);
        first = false;

        // Corpo: novo bloco, formatação limpa, conteúdo do capítulo.
        cur.insertBlock(QTextBlockFormat(), QTextCharFormat());
        const int bodyStart = cur.position();
        const QString html = chapterHtmlPrimary(*ch);
        cur.insertHtml(html);

        // O insertHtml funde o primeiro parágrafo no bloco que já estava aberto
        // e joga fora o alinhamento dele: a letra de música que abre o capítulo
        // perdia o centro só no primeiro verso.
        QTextDocument probe;
        probe.setHtml(html);
        const QTextBlock src = probe.firstBlock();
        const QTextBlock dst = doc.findBlock(bodyStart);
        if (dst.isValid() && src.text() == dst.text() && src.blockFormat().alignment() != dst.blockFormat().alignment()) {
            QTextBlockFormat al;
            al.setAlignment(src.blockFormat().alignment());
            QTextCursor(dst).mergeBlockFormat(al);
        }
    }

    applyParagraphStyle(doc, kExportBodyPt);
    forceTextColor(doc, Qt::black);
    if (!includeMarkers) stripMarkers(doc);
}

// ─────────────────────────── Bíblia do universo ───────────────────────────
// Um documento só com tudo que não é manuscrito: gavetas (fichas, lugares,
// objetos), vínculos, glossário, territórios, sistemas do mundo e locais do
// mapa. Serve pra mandar pra editora, co-autor ou ilustrador — gente que
// precisa consultar o universo sem abrir o app.

QString Exporter::biblePlainOf(const QString& html)
{
    if (html.trimmed().isEmpty()) return QString();
    QTextDocument d;
    d.setHtml(html);
    return d.toPlainText();
}

QByteArray Exporter::buildBible(const BibleSources& src, Format fmt) const
{
    QTextDocument doc;
    QTextCursor cur(&doc);
    bool primeiroBloco = true;

    // Títulos ficam marcados com kExportTitleBlock: assim escapam do reescalo
    // do corpo para 12pt e mantêm a hierarquia visual.
    auto titulo = [&](const QString& texto, int nivel, bool paginaNova) {
        QTextBlockFormat bf;
        if (paginaNova) bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        bf.setTopMargin(nivel == 1 ? 0 : (nivel == 2 ? 18 : 10));
        bf.setBottomMargin(nivel == 1 ? 14 : 4);
        QTextCharFormat cf;
        cf.setFontWeight(QFont::Bold);
        cf.setFontPointSize(nivel == 1 ? 22 : (nivel == 2 ? 16 : 13));
        if (primeiroBloco) {
            cur.setBlockFormat(bf);
            cur.setCharFormat(cf);
            primeiroBloco = false;
        } else {
            cur.insertBlock(bf, cf);
        }
        cur.block().setUserState(kExportTitleBlock);
        cur.insertText(texto, cf);
    };

    // Conteúdo que o app guarda ora como HTML (editores ricos), ora como texto
    // puro (campos simples). HTML vazio do editor ("<html>...<p></p>") conta
    // como vazio — senão a bíblia enche de parágrafos em branco.
    auto corpo = [&](const QString& conteudo) {
        if (conteudo.trimmed().isEmpty()) return;
        const bool rico = Qt::mightBeRichText(conteudo);
        if (rico && biblePlainOf(conteudo).trimmed().isEmpty()) return;
        cur.insertBlock(QTextBlockFormat(), QTextCharFormat());
        if (rico) cur.insertHtml(conteudo);
        else cur.insertText(conteudo.trimmed());
    };

    // Linha de apoio em itálico (pasta de origem, data, rótulos).
    auto nota = [&](const QString& texto) {
        if (texto.trimmed().isEmpty()) return;
        QTextCharFormat cf;
        cf.setFontItalic(true);
        cur.insertBlock(QTextBlockFormat(), cf);
        cur.insertText(texto, cf);
    };

    // ── Capa ──
    // Quem nunca renomeou o projeto fica com o nome padrão gravado ("Projeto"),
    // e uma capa escrita "Projeto" não identifica nada. Nesse caso o nome da
    // pasta é o que o autor reconhece — é o que aparece na Biblioteca.
    QString projeto = m_model ? m_model->projectName().trimmed() : QString();
    if (projeto.isEmpty() || projeto == QLatin1String("Projeto"))
        projeto = QFileInfo(m_root).fileName();
    titulo(projeto.trimmed().isEmpty()
               ? subTr(QT_TRANSLATE_NOOP("Exporter", "Projeto")) : projeto.trimmed(), 1, false);
    nota(subTr(QT_TRANSLATE_NOOP("Exporter", "Bíblia do universo")));
    if (m_model && !m_model->projectAuthor().trimmed().isEmpty())
        nota(subTr(QT_TRANSLATE_NOOP("Exporter", "por %1")).arg(m_model->projectAuthor().trimmed()));
    nota(subTr(QT_TRANSLATE_NOOP("Exporter", "Gerada em %1"))
             .arg(QLocale().toString(QDate::currentDate(), QLocale::LongFormat)));

    // ── Gavetas ──
    if (m_model) {
        for (const Drawer& d : m_model->drawers()) {
            if (d.items.isEmpty()) continue;
            titulo(d.title.trimmed().isEmpty()
                       ? subTr(QT_TRANSLATE_NOOP("Exporter", "Gaveta")) : d.title.trimmed(),
                   1, true);

            // Mesma ordem que o autor vê na gaveta: itens da raiz, depois cada
            // pasta na ordem em que foi criada, descendo nas subpastas.
            std::function<void(const QString&, const QString&)> percorrer =
                [&](const QString& pastaId, const QString& caminho) {
                    for (const DrawerItem& it : d.items) {
                        if (it.folderId != pastaId) continue;
                        titulo(it.title.trimmed().isEmpty()
                                   ? subTr(QT_TRANSLATE_NOOP("Exporter", "Documento"))
                                   : it.title.trimmed(),
                               2, false);
                        if (!caminho.isEmpty()) nota(caminho);
                        corpo(itemHtml(it));
                    }
                    for (const Folder& f : d.folders) {
                        if (f.parentId != pastaId) continue;
                        percorrer(f.id, caminho.isEmpty()
                                            ? f.title
                                            : caminho + QStringLiteral(" / ") + f.title);
                    }
                };
            percorrer(QString(), QString());

            // Vínculos no fim da própria gaveta: só fazem sentido perto dos
            // itens que ligam.
            const QList<CharacterBond> bonds = m_model->characterBondsForDrawer(d.key);
            if (!bonds.isEmpty()) {
                titulo(subTr(QT_TRANSLATE_NOOP("Exporter", "Vínculos")), 2, false);
                auto nomeDe = [&d](const QString& id) {
                    for (const DrawerItem& it : d.items)
                        if (it.id == id) return it.title.trimmed();
                    return QString();
                };
                for (const CharacterBond& b : bonds) {
                    const QString a = nomeDe(b.fromItemId);
                    const QString c = nomeDe(b.toItemId);
                    if (a.isEmpty() || c.isEmpty()) continue;   // item apagado
                    QString linha = QStringLiteral("%1 — %2").arg(a, c);
                    if (!b.type.trimmed().isEmpty())
                        linha += QStringLiteral(" (%1)").arg(b.type.trimmed());
                    if (!b.description.trimmed().isEmpty())
                        linha += QStringLiteral(": ") + b.description.trimmed();
                    cur.insertBlock(QTextBlockFormat(), QTextCharFormat());
                    cur.insertText(linha);
                }
            }
        }
    }

    // ── Glossário ──
    if (src.glossary && !src.glossary->entries().isEmpty()) {
        titulo(subTr(QT_TRANSLATE_NOOP("Exporter", "Glossário")), 1, true);
        QVector<GlossaryStore::Entry> termos = src.glossary->entries();
        std::sort(termos.begin(), termos.end(),
                  [](const GlossaryStore::Entry& a, const GlossaryStore::Entry& b) {
                      return QString::localeAwareCompare(a.term, b.term) < 0;
                  });
        for (const GlossaryStore::Entry& e : termos) {
            if (e.term.trimmed().isEmpty()) continue;
            titulo(e.term.trimmed(), 3, false);
            corpo(e.definition);
        }
    }

    // ── Territórios ──
    if (src.territorios && !src.territorios->territorios().isEmpty()) {
        titulo(subTr(QT_TRANSLATE_NOOP("Exporter", "Territórios")), 1, true);

        std::function<void(const TerritorioStore::Node&)> noTerritorio =
            [&](const TerritorioStore::Node& n) {
                titulo(n.name.trimmed(), 3, false);
                corpo(n.content);
                for (const TerritorioStore::Node& filho : n.children) noTerritorio(filho);
            };
        auto nomeTerritorio = [&src](const QString& id) {
            for (const TerritorioStore::Territorio& t : src.territorios->territorios())
                if (t.id == id) return t.name.trimmed();
            return QString();
        };

        for (const TerritorioStore::Territorio& t : src.territorios->territorios()) {
            titulo(t.name.trimmed(), 2, false);
            corpo(t.content);
            for (const TerritorioStore::Node& n : t.nodes) noTerritorio(n);
        }

        // Ligações entre territórios (guerra, aliança, história em comum).
        bool cabecalho = false;
        for (const TerritorioStore::TerritorioLink& l : src.territorios->links()) {
            const QString a = nomeTerritorio(l.fromTerritorioId);
            const QString b = nomeTerritorio(l.toTerritorioId);
            if (a.isEmpty() || b.isEmpty()) continue;
            if (!cabecalho) {
                titulo(subTr(QT_TRANSLATE_NOOP("Exporter", "Relações entre territórios")), 2, false);
                cabecalho = true;
            }
            titulo(QStringLiteral("%1 — %2").arg(a, b), 3, false);
            corpo(l.docContent);
        }
    }

    // ── Sistemas do mundo (Construtor) ──
    if (src.construtor && !src.construtor->systems().isEmpty()) {
        titulo(subTr(QT_TRANSLATE_NOOP("Exporter", "Sistemas do mundo")), 1, true);

        std::function<void(const ConstrutorStore::Node&)> noSistema =
            [&](const ConstrutorStore::Node& n) {
                titulo(n.name.trimmed(), 3, false);
                corpo(n.content);
                for (const ConstrutorStore::Node& filho : n.children) noSistema(filho);
            };

        // Agrupados por categoria, na ordem em que o app apresenta as
        // categorias; o que não tiver categoria conhecida vai para o fim.
        QSet<QString> exportados;
        auto sistemasDa = [&](const QString& categoriaId, const QString& rotulo) {
            bool cabecalho = false;
            for (const ConstrutorStore::System& s : src.construtor->systems()) {
                if (exportados.contains(s.id)) continue;
                if (!categoriaId.isEmpty() && s.categoryId != categoriaId) continue;
                if (!cabecalho && !rotulo.isEmpty()) { nota(rotulo); cabecalho = true; }
                exportados.insert(s.id);
                titulo(s.name.trimmed(), 2, false);
                corpo(s.content);
                for (const ConstrutorStore::Node& n : s.nodes) noSistema(n);
            }
        };
        for (const ConstrutorStore::Category& c : ConstrutorStore::categories())
            sistemasDa(c.id, c.displayName);
        sistemasDa(QString(), QString());
    }

    // ── Locais no mapa ──
    if (src.mapPins && !src.mapPins->pins().isEmpty()) {
        titulo(subTr(QT_TRANSLATE_NOOP("Exporter", "Locais no mapa")), 1, true);
        for (const MapPinsStore::Pin& p : src.mapPins->pins()) {
            const QString nome = p.label.trimmed().isEmpty() ? p.linkLabel.trimmed()
                                                             : p.label.trimmed();
            if (nome.isEmpty()) continue;
            titulo(nome, 3, false);
            if (!p.linkLabel.trimmed().isEmpty() && p.linkLabel.trimmed() != nome)
                nota(subTr(QT_TRANSLATE_NOOP("Exporter", "Ligado a: %1")).arg(p.linkLabel.trimmed()));
            corpo(p.note);
        }
    }

    // Mesmo tratamento de página do resto da exportação: corpo em tamanho de
    // papel, cor preta, sem marca-texto de revisão.
    applyParagraphStyle(doc, kExportBodyPt);
    for (QTextBlock blk = doc.begin(); blk.isValid(); blk = blk.next()) {
        QTextCursor tc(blk);
        if (blk.userState() == kExportTitleBlock) {
            // O recuo de primeira linha é para prosa; em título só desalinha.
            QTextBlockFormat bf = blk.blockFormat();
            bf.setTextIndent(0);
            tc.setBlockFormat(bf);
            continue;
        }
        // Corpo UNIFORME, diferente da exportação do manuscrito. Lá o reescalo
        // é proporcional para preservar ênfase na prosa; aqui cada ficha e
        // documento foi escrito num tamanho diferente, e o proporcional deixava
        // uma ficha a 11pt e a seguinte a 13pt (medido no teste). Obra de
        // referência precisa ler homogênea — negrito e itálico continuam.
        tc.select(QTextCursor::BlockUnderCursor);
        QTextCharFormat cf;
        cf.setFontPointSize(kExportBodyPt);
        tc.mergeCharFormat(cf);
    }
    forceTextColor(doc, Qt::black);
    stripMarkers(doc);

    const QString titulo_doc = QStringLiteral("%1 — %2").arg(
        projeto.trimmed(), subTr(QT_TRANSLATE_NOOP("Exporter", "Bíblia do universo")));
    return writeDoc(doc, fmt, titulo_doc);
}

bool Exporter::runBible(const BibleSources& src, Format fmt, QWidget* dialogParent,
                        QString* error)
{
    if (!m_model) return false;
    if (fmt == Format::Epub) {
        // O writer de EPUB do app é construído em torno de capítulos do
        // manuscrito; a bíblia sai nos formatos de página.
        if (error) *error = subTr(QT_TRANSLATE_NOOP("Exporter",
            "A bíblia do universo pode ser exportada em PDF, DOCX ou ODT."));
        return false;
    }

    QByteArray bytes;
    {
        QProgressDialog progress(
            subTr(QT_TRANSLATE_NOOP("Exporter", "Montando a bíblia do universo...")),
            QString(), 0, 0, dialogParent);
        progress.setWindowTitle(subTr(QT_TRANSLATE_NOOP("Exporter", "Exportando")));
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setCancelButton(nullptr);
        progress.setMinimumDuration(0);
        progress.show();
        QApplication::processEvents();
        bytes = buildBible(src, fmt);
    }
    if (bytes.isEmpty()) {
        if (error) *error = subTr(QT_TRANSLATE_NOOP("Exporter", "Não foi possível gravar o arquivo."));
        return false;
    }

    const QString ext = formatExt(fmt);
    // Mesmo critério da capa: nome padrão nunca renomeado vira o da pasta.
    QString nomeProjeto = m_model->projectName().trimmed();
    if (nomeProjeto.isEmpty() || nomeProjeto == QLatin1String("Projeto"))
        nomeProjeto = QFileInfo(m_root).fileName();
    const QString sugerido = safeName(QStringLiteral("%1 - %2").arg(
        nomeProjeto, subTr(QT_TRANSLATE_NOOP("Exporter", "Bíblia do universo"))))
        + QStringLiteral(".") + ext;
    const QString destino = QFileDialog::getSaveFileName(
        dialogParent, subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar bíblia do universo")),
        sugerido, QStringLiteral("*.%1").arg(ext));
    if (destino.isEmpty()) return false;   // cancelado

    QFile f(destino);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = subTr(QT_TRANSLATE_NOOP("Exporter", "Não foi possível gravar o arquivo."));
        return false;
    }
    f.write(bytes);
    f.close();
    return true;
}

// ─────────────────────────── Formato de submissão ───────────────────────────

// Padrão Shunn ("Modern Manuscript Format"), o que editora e revista esperam
// receber: monoespaçada 12, entrelinha dupla, margens de 1 polegada, recuo de
// meia polegada, alinhado à esquerda (nunca justificado), cabeçalho corrido e
// "#" como quebra de cena. É deliberadamente feio — a função dele é ser fácil
// de marcar e de estimar, não bonito.

namespace {

// RÉGUA DO DOCUMENTO: o writer DOCX daqui assume pixels a 96 dpi
// (kTwipsPerPx = 15 → 1 px = 0,75 pt), então o documento é montado nessa mesma
// régua e o PDF escala por resolução/96. Sem isso, a mesma medida sairia com
// tamanhos diferentes em cada formato.
constexpr int kSubMarginPx    = 96;   // 1 polegada
constexpr int kSubIndentPx    = 48;   // recuo de primeira linha: 0,5 polegada
constexpr int kSubHeaderTopPx = 48;   // cabeçalho corrido a 0,5 pol do topo
constexpr int kSubTitleDropPx = 288;  // título a ~3 pol do topo da capa
constexpr double kSubFontPt   = 12.0;
// A4 em px a 96 dpi (210 × 297 mm). O app usa A4 no resto das exportações.
constexpr int kSubPageWPx = 794;
constexpr int kSubPageHPx = 1123;

// Estado de bloco, pra reconhecer o que é o quê depois de o HTML já estar no
// documento: o corpo vem de insertHtml e não dá pra marcar na inserção.
enum SubBlockKind { SubBody = 0, SubTitlePage = 1, SubChapterTitle = 2, SubSceneBreak = 3 };

// Sobrenome pro cabeçalho corrido. Shunn pede o sobrenome do autor; usa o nome
// de publicação quando existe, porque é ele que o editor vê na capa.
QString surnameFor(const Exporter::SubmissionInfo& info)
{
    const QString src = info.byline.trimmed().isEmpty() ? info.legalName.trimmed()
                                                        : info.byline.trimmed();
    const QStringList parts = src.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return parts.isEmpty() ? QString() : parts.last();
}

} // namespace

Exporter::SubmissionInfo Exporter::SubmissionInfo::load()
{
    QSettings s;
    SubmissionInfo info;
    info.legalName  = s.value(QStringLiteral("submission/legalName")).toString();
    info.address    = s.value(QStringLiteral("submission/address")).toString();
    info.contact    = s.value(QStringLiteral("submission/contact")).toString();
    info.byline     = s.value(QStringLiteral("submission/byline")).toString();
    info.titleShort = s.value(QStringLiteral("submission/titleShort")).toString();
    return info;
}

void Exporter::SubmissionInfo::save() const
{
    QSettings s;
    s.setValue(QStringLiteral("submission/legalName"), legalName);
    s.setValue(QStringLiteral("submission/address"), address);
    s.setValue(QStringLiteral("submission/contact"), contact);
    s.setValue(QStringLiteral("submission/byline"), byline);
    s.setValue(QStringLiteral("submission/titleShort"), titleShort);
}

void Exporter::insertSubmissionTitlePage(QTextCursor& cur, const QString& manuscriptTitle,
                                        const SubmissionInfo& info, int wordCount) const
{
    QTextCharFormat plain;
    plain.setFontFamilies({ QStringLiteral("Courier New") });
    plain.setFontPointSize(kSubFontPt);

    // Entrelinha simples no bloco de contato — só o CORPO do manuscrito é que
    // vai em entrelinha dupla.
    QTextBlockFormat single;
    single.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    single.setTextIndent(0);
    single.setTopMargin(0);
    single.setBottomMargin(0);

    auto line = [&](const QString& text, Qt::Alignment align, bool firstBlock) {
        QTextBlockFormat bf = single;
        bf.setAlignment(align);
        if (firstBlock) cur.setBlockFormat(bf);
        else            cur.insertBlock(bf, plain);
        cur.block().setUserState(SubTitlePage);
        if (!text.isEmpty()) cur.insertText(text, plain);
    };

    // A contagem vai numa linha própria à direita, em vez de lado a lado com o
    // nome como no layout clássico: alinhar dois blocos na mesma linha exigiria
    // tabela ou tab stop, e nenhum dos dois sobrevive igual nos três formatos
    // que exportamos. A informação que o editor procura continua no lugar que
    // ele olha — topo da primeira página.
    bool first = true;
    if (wordCount > 0) {
        line(subTr(QT_TRANSLATE_NOOP("Exporter", "Aproximadamente %1 palavras")).arg(QLocale().toString(wordCount)),
             Qt::AlignRight, first);
        first = false;
    }

    QStringList contactLines;
    if (!info.legalName.trimmed().isEmpty()) contactLines << info.legalName.trimmed();
    const QStringList addr = info.address.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& a : addr) contactLines << a.trimmed();
    const QStringList contact = info.contact.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& c : contact) contactLines << c.trimmed();

    for (const QString& l : contactLines) { line(l, Qt::AlignLeft, first); first = false; }
    if (first) line(QString(), Qt::AlignLeft, true); // capa sem dado nenhum

    // Título e byline no meio da página, empurrados por margem (não por linhas
    // vazias — linha vazia depende da entrelinha e some no DOCX).
    QTextBlockFormat titleBf = single;
    titleBf.setAlignment(Qt::AlignHCenter);
    titleBf.setTopMargin(kSubTitleDropPx);
    cur.insertBlock(titleBf, plain);
    cur.block().setUserState(SubTitlePage);
    cur.insertText(manuscriptTitle.toUpper(), plain);

    QTextBlockFormat bylineBf = single;
    bylineBf.setAlignment(Qt::AlignHCenter);
    bylineBf.setTopMargin(24);
    const QString byline = info.byline.trimmed().isEmpty() ? info.legalName.trimmed()
                                                           : info.byline.trimmed();
    if (!byline.isEmpty()) {
        cur.insertBlock(bylineBf, plain);
        cur.block().setUserState(SubTitlePage);
        cur.insertText(subTr(QT_TRANSLATE_NOOP("Exporter", "por %1")).arg(byline), plain);
    }
}

void Exporter::buildSubmissionBody(QTextDocument& doc, const QList<const Chapter*>& chapters,
                                   bool includeMarkers) const
{
    QTextCursor cur(&doc);
    cur.movePosition(QTextCursor::End);

    QTextCharFormat plain;
    plain.setFontFamilies({ QStringLiteral("Courier New") });
    plain.setFontPointSize(kSubFontPt);

    for (const Chapter* ch : chapters) {
        // Todo capítulo abre em página nova — inclusive o primeiro, que vem
        // depois da capa.
        QTextBlockFormat titleBf;
        titleBf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        titleBf.setAlignment(Qt::AlignHCenter);
        titleBf.setTextIndent(0);
        titleBf.setTopMargin(0);
        titleBf.setBottomMargin(0);
        cur.insertBlock(titleBf, plain);
        cur.block().setUserState(SubChapterTitle);

        // "CAPÍTULO 3" em cima e o título embaixo, se houver. Sem negrito:
        // manuscrito de submissão não usa peso de fonte pra hierarquia, o
        // editor marca isso na diagramação.
        const QString label = m_model->chapterDisplayLabel(*ch);
        const QString title = BookSeams::ownTitle(ch->title, label);
        cur.insertText(label.toUpper(), plain);
        if (!title.isEmpty()) {
            titleBf.setPageBreakPolicy(QTextFormat::PageBreak_Auto);
            cur.insertBlock(titleBf, plain);
            cur.block().setUserState(SubChapterTitle);
            cur.insertText(title.toUpper(), plain);
        }

        QTextBlockFormat bodyBf;
        bodyBf.setTextIndent(kSubIndentPx);
        cur.insertBlock(bodyBf, plain);
        cur.insertHtml(chapterHtmlPrimary(*ch));
    }

    // Uniformiza o corpo inteiro DEPOIS da inserção: o HTML do capítulo traz
    // formatação do editor (fonte serif, justificado, espaçamento) que não tem
    // lugar num manuscrito de submissão.
    for (QTextBlock blk = doc.begin(); blk.isValid(); blk = blk.next()) {
        if (blk.userState() == SubTitlePage) continue;   // capa tem layout próprio

        // Normaliza SÓ família e tamanho. Itálico, negrito e sublinhado do
        // autor são informação (ênfase, título de obra citada) e passam
        // intactos — o formato dita a régua da página, não o que o texto diz.
        QTextCursor bc(blk);
        bc.select(QTextCursor::BlockUnderCursor);
        QTextCharFormat cf;
        cf.setFontFamilies({ QStringLiteral("Courier New") });
        cf.setFontPointSize(kSubFontPt);
        bc.mergeCharFormat(cf);

        QTextBlockFormat bf = blk.blockFormat();
        bf.setLineHeight(200, QTextBlockFormat::ProportionalHeight);  // entrelinha dupla
        bf.setTopMargin(0);
        bf.setBottomMargin(0);
        if (blk.userState() == SubChapterTitle) {
            bf.setAlignment(Qt::AlignHCenter);
            bf.setTextIndent(0);
        } else {
            bf.setAlignment(Qt::AlignLeft);      // nunca justificado
            bf.setTextIndent(kSubIndentPx);
        }
        // Régua de cena: o manuscrito guarda quebra de cena como <hr>, que no
        // formato de submissão é um "#" centralizado — linha em branco sozinha
        // se perde na virada de página e o editor não a vê.
        if (bf.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            bf.clearProperty(QTextFormat::BlockTrailingHorizontalRulerWidth);
            bf.setAlignment(Qt::AlignHCenter);
            bf.setTextIndent(0);
            QTextCursor hc(blk);
            hc.select(QTextCursor::BlockUnderCursor);
            hc.removeSelectedText();
            QTextCursor ins(blk);
            ins.insertText(QStringLiteral("#"), plain);
        }
        QTextCursor bfc(blk);
        bfc.setBlockFormat(bf);
    }

    forceTextColor(doc, Qt::black);
    if (!includeMarkers) stripMarkers(doc);
}

QByteArray Exporter::submissionPdf(QTextDocument& doc, const QString& runningHeader,
                                  const QString& docTitle) const
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    {
        QPdfWriter writer(&buf);
        writer.setResolution(300);
        writer.setPageSize(QPageSize(QPageSize::A4));
        // Margem zero no writer: a margem de 1 polegada é desenhada por nós,
        // porque o cabeçalho corrido mora DENTRO dela.
        writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
        writer.setTitle(docTitle.trimmed().isEmpty()
            ? (m_model ? m_model->projectName() : QString()) : docTitle);

        const int contentW = kSubPageWPx - 2 * kSubMarginPx;
        const int contentH = kSubPageHPx - 2 * kSubMarginPx;
        doc.setPageSize(QSizeF(contentW, contentH));

        QPainter painter(&writer);
        // QTextDocument::print() não desenha cabeçalho com número de página,
        // então a paginação é feita aqui: escala px(96dpi) → device e desenha
        // uma página por vez.
        const double scale = writer.resolution() / 96.0;
        painter.scale(scale, scale);

        QFont headerFont(QStringLiteral("Courier New"));
        // Em pixel: o painter já está na régua de 96 dpi (ponto sairia ~3x maior).
        headerFont.setPixelSize(qRound(kSubFontPt * 96.0 / 72.0));

        const int pages = doc.pageCount();
        for (int i = 0; i < pages; ++i) {
            if (i > 0) writer.newPage();

            // Cabeçalho corrido a partir da segunda página — a primeira é a
            // capa, que já traz nome e título.
            if (i > 0 && !runningHeader.isEmpty()) {
                painter.save();
                painter.setFont(headerFont);
                painter.setPen(Qt::black);
                const QRect hr(kSubMarginPx, kSubHeaderTopPx, contentW, 24);
                painter.drawText(hr, Qt::AlignRight | Qt::AlignVCenter,
                                 QStringLiteral("%1 / %2").arg(runningHeader).arg(i + 1));
                painter.restore();
            }

            painter.save();
            painter.translate(kSubMarginPx, kSubMarginPx);
            // Recorta na altura da página pra linha partida não vazar na
            // margem de baixo, e translada pra fatia certa do documento.
            painter.setClipRect(QRectF(0, 0, contentW, contentH));
            painter.translate(0, -double(i) * contentH);
            doc.drawContents(&painter,
                             QRectF(0, double(i) * contentH, contentW, contentH));
            painter.restore();
        }
    }
    buf.close();
    return bytes;
}

QByteArray Exporter::exportSubmission(const QList<const Chapter*>& chapters,
                                      const QString& manuscriptTitle,
                                      const SubmissionInfo& info,
                                      bool includeMarkers, Format fmt) const
{
    // Contagem ARREDONDADA, como o formato pede: o editor quer ordem de
    // grandeza pra estimar páginas, não o número exato — e número exato
    // envelhece a cada save.
    int words = 0;
    for (const Chapter* ch : chapters)
        words += WordCounter::countWordsInHtml(chapterHtmlPrimary(*ch));
    const int rounded = words >= 10000 ? (words + 500) / 1000 * 1000
                      : words >= 1000  ? (words + 50) / 100 * 100
                                       : words;

    QTextDocument doc;
    QFont base(QStringLiteral("Courier New"));
    base.setPointSizeF(kSubFontPt);
    doc.setDefaultFont(base);
    doc.setDocumentMargin(0);   // a margem da página é nossa, não do documento

    QTextCursor cur(&doc);
    insertSubmissionTitlePage(cur, manuscriptTitle, info, rounded);
    buildSubmissionBody(doc, chapters, includeMarkers);

    const QString shortTitle = info.titleShort.trimmed().isEmpty()
        ? manuscriptTitle.trimmed() : info.titleShort.trimmed();
    const QString surname = surnameFor(info);
    QString header = surname.isEmpty() ? shortTitle
                   : shortTitle.isEmpty() ? surname
                   : QStringLiteral("%1 / %2").arg(surname, shortTitle);

    if (fmt == Format::Pdf)  return submissionPdf(doc, header, manuscriptTitle);
    if (fmt == Format::Docx) return docxFromDocument(doc, header);
    // ODT: o writer é o do Qt e não aceita cabeçalho corrido injetado. Todo o
    // resto do formato vale; o painel avisa que a numeração de página fica de
    // fora nesse caso.
    return writeDoc(doc, fmt, manuscriptTitle);
}

// ─────────────────────────────── Roteiro ───────────────────────────────
// O formato da indústria: Carta (8,5 × 11 pol.), Courier 12, 1,5 polegada à
// esquerda (a lombada da encadernação) e 1 nos outros lados, coluna de 60
// caracteres, 6 linhas por polegada — é isso que faz 1 página valer ~1 minuto
// de tela. Número de página no canto ("2."), nunca na primeira.

namespace {

constexpr int kScrPageWPx   = 816;   // 8,5 pol. a 96 dpi
constexpr int kScrPageHPx   = 1056;  // 11 pol.
constexpr int kScrLeftPx    = 144;   // 1,5 pol.
constexpr int kScrRightPx   = 96;
constexpr int kScrTopPx     = 96;
constexpr int kScrBottomPx  = 96;
constexpr int kScrNumberTop = 48;    // número a meia polegada do topo
constexpr int kScrNumberHang = 48;   // número da cena: meia polegada pra fora do texto
constexpr int kScrContentW  = kScrPageWPx - kScrLeftPx - kScrRightPx;   // 576 = 60 caracteres
constexpr int kScrContentH  = kScrPageHPx - kScrTopPx - kScrBottomPx;   // 864 = 54 linhas

// userState dos blocos: página de rosto, o bloco que a fecha, e o corpo
// (kScrBody + elemento).
enum ScrBlockKind { ScrTitle = 1, ScrTitleEnd = 2, ScrBody = 10 };

ScreenplayElement scrElementOf(const QTextBlock& b)
{
    return static_cast<ScreenplayElement>(b.userState() - ScrBody);
}

int scrPageOfLine(QAbstractTextDocumentLayout* lay, const QTextBlock& b, bool last)
{
    const QRectF r = lay->blockBoundingRect(b);
    const QTextLayout* tl = b.layout();
    if (!tl || tl->lineCount() == 0) return int(r.top() / kScrContentH);
    const QTextLine line = tl->lineAt(last ? tl->lineCount() - 1 : 0);
    return int((r.top() + line.y() + line.height() / 2) / kScrContentH);
}

}

namespace {
QTextCharFormat scrPlainChar()
{
    QTextCharFormat plain;
    plain.setFontFamilies({ QStringLiteral("Courier New") });
    plain.setFontPointSize(12.0);
    plain.setForeground(Qt::black);
    return plain;
}

void scrPrepareDocument(QTextDocument& doc)
{
    QFont base(QStringLiteral("Courier New"));
    base.setPointSizeF(12.0);
    doc.setDefaultFont(base);
    doc.setDocumentMargin(0);   // a margem da página é nossa, não do documento
}
}

void Exporter::appendScreenplayBody(QTextDocument& doc, QTextCursor& cur, bool& firstBlock,
                                    const QStringList& chapterHtmls, bool includeMarkers,
                                    bool breakBefore, bool inlineSceneNumbers, int firstSceneNumber)
{
    int sceneNumber = firstSceneNumber;
    Q_UNUSED(doc);
    const QTextCharFormat plain = scrPlainChar();
    // Bloco a bloco, com o elemento lido da geometria do editor e reescrito em
    // medida de papel. Linha vazia sai (o espaço é do elemento) e a quebra de
    // cena do Qenna (<hr>) não existe em roteiro.
    bool firstBody = true;
    for (const QString& html : chapterHtmls) {
        for (const QString& seg : SceneUtils::splitHtmlIntoScenes(html)) {
            QTextDocument src;
            src.setHtml(seg);
            for (QTextBlock b = src.begin(); b.isValid(); b = b.next()) {
                if (b.text().trimmed().isEmpty() || ScreenplayFormat::isSceneBreak(b)) continue;
                const ScreenplayElement el = ScreenplayFormat::detect(b.blockFormat(), b.text());
                if (firstBlock) cur.setBlockFormat(QTextBlockFormat());
                else            cur.insertBlock(QTextBlockFormat(), plain);
                firstBlock = false;
                cur.block().setUserState(ScrBody + int(el));
                ScreenplayFormat::applyPageFormat(cur, el);
                if (firstBody) {
                    QTextBlockFormat bf = cur.blockFormat();
                    bf.setTopMargin(0);
                    if (breakBefore) bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
                    cur.setBlockFormat(bf);
                    firstBody = false;
                }
                const bool upper = ScreenplayFormat::isUppercaseElement(el);
                if (el == ScreenplayElement::Scene && ScreenplayFormat::isSceneHeading(b.text())) {
                    // Número da cena pendurado na margem esquerda: "12<tab>INT. ...".
                    if (inlineSceneNumbers) {
                        QTextBlockFormat bf = cur.blockFormat();
                        bf.setTextIndent(-kScrNumberHang);
                        cur.setBlockFormat(bf);
                        cur.insertText(QString::number(sceneNumber) + QLatin1Char('\t'), plain);
                    }
                    ++sceneNumber;
                }
                for (auto it = b.begin(); !it.atEnd(); ++it) {
                    const QTextFragment frag = it.fragment();
                    if (!frag.isValid() || frag.charFormat().isImageFormat()) continue;
                    QTextCharFormat cf = plain;
                    const QTextCharFormat from = frag.charFormat();
                    if (from.fontWeight() >= QFont::DemiBold) cf.setFontWeight(QFont::Bold);
                    cf.setFontItalic(from.fontItalic());
                    cf.setFontUnderline(from.fontUnderline());
                    cf.setFontStrikeOut(from.fontStrikeOut());
                    if (includeMarkers && from.background().style() != Qt::NoBrush)
                        cf.setBackground(from.background());
                    const QString text = frag.text().replace(QChar(0x2028), QLatin1Char(' '));
                    cur.insertText(upper ? text.toUpper() : text, cf);
                }
            }
        }
    }
}

int Exporter::paginateScreenplay(QTextDocument& doc, bool applyBreaks)
{
    // Nome de personagem não fica sozinho no pé da página, nem cabeçalho de
    // cena sem a primeira linha embaixo. Fala curta que não cabe vai inteira
    // pra próxima; fala longa pode quebrar (sem o "(MAIS)").
    //
    // A paginação é SIMULADA aqui, com as linhas de cada bloco medidas uma vez
    // só (a quantidade de linhas não depende da página). Decidir quebra por
    // quebra em cima do layout do Qt não serve: depois de mudar o formato de
    // um bloco já paginado, o Qt refaz só um pedaço e o resto fica com a
    // posição velha (um roteiro de 26 páginas "media" 14), e forçar o layout
    // inteiro a cada quebra custava ~1 s em 100 páginas — o contador roda isso
    // enquanto a pessoa escreve.
    doc.setPageSize(QSizeF(kScrContentW, kScrContentH));
    QAbstractTextDocumentLayout* lay = doc.documentLayout();

    struct Blk {
        QTextBlock block;
        int lines = 1;
        qreal lineH = ScreenplayFormat::kPageLinePx;
        qreal top = 0;
        bool breakBefore = false;
        int state = -1;
    };
    QVector<Blk> blks;
    blks.reserve(doc.blockCount());
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
        lay->blockBoundingRect(b);   // garante o layout do bloco
        const QTextBlockFormat bf = b.blockFormat();
        Blk k;
        k.block = b;
        k.lines = qMax(1, b.layout() ? b.layout()->lineCount() : 1);
        if (bf.lineHeightType() == QTextBlockFormat::FixedHeight) k.lineH = bf.lineHeight();
        k.top = bf.topMargin();
        k.breakBefore = bf.pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore;
        k.state = b.userState();
        blks.append(k);
    }

    constexpr qreal H = kScrContentH;
    auto pageOf = [](qreal y) { return int(std::floor(y / H + 1e-9)); };
    // Coloca o bloco i a partir de y; devolve a página da 1ª e da última linha.
    auto place = [&](const Blk& k, qreal& y, int* firstPage, int* lastPage) {
        if (k.breakBefore && y > 0 && std::fmod(y, H) > 1e-6) y = std::ceil(y / H) * H;
        y += k.top;
        for (int l = 0; l < k.lines; ++l) {
            if (pageOf(y) != pageOf(y + k.lineH - 0.01)) y = std::ceil(y / H) * H;
            if (l == 0 && firstPage) *firstPage = pageOf(y);
            y += k.lineH;
        }
        if (lastPage) *lastPage = pageOf(y - 0.01);
    };

    qreal y = 0;
    for (int i = 0; i < blks.size(); ++i) {
        Blk& k = blks[i];
        if (k.state >= ScrBody && !k.breakBefore && i + 1 < blks.size()) {
            const auto el = static_cast<ScreenplayElement>(k.state - ScrBody);
            if (el == ScreenplayElement::Scene || el == ScreenplayElement::Character) {
                int last = i + 1;
                if (el == ScreenplayElement::Character) {
                    for (int n = i + 2; n < blks.size() && blks[n].state >= ScrBody; ++n) {
                        const auto ne = static_cast<ScreenplayElement>(blks[n].state - ScrBody);
                        if (ne != ScreenplayElement::Dialogue && ne != ScreenplayElement::Parenthetical) break;
                        last = n;
                    }
                }
                qreal t = y;
                int p0 = 0, pNext = 0, pLast = 0;
                place(k, t, &p0, nullptr);
                const qreal groupTop = t;
                place(blks[i + 1], t, &pNext, &pLast);
                for (int n = i + 2; n <= last; ++n) place(blks[n], t, nullptr, &pLast);
                const bool orphan = pNext != p0;
                const bool split = pLast != p0;
                if (orphan || (split && el == ScreenplayElement::Character && t - groupTop < H * 0.4))
                    k.breakBefore = true;
            }
        }
        place(k, y, nullptr, nullptr);
    }

    if (applyBreaks) {
        for (const Blk& k : blks) {
            if (!k.breakBefore || (k.block.blockFormat().pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore))
                continue;
            QTextCursor c(k.block);
            QTextBlockFormat bf = k.block.blockFormat();
            bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
            c.setBlockFormat(bf);
        }
        // Layout inteiro de novo, de uma vez (ver a armadilha acima).
        doc.markContentsDirty(0, doc.characterCount());
    }
    return qMax(1, int(std::ceil(y / H - 1e-9)));
}

int Exporter::screenplayPageCount(const QStringList& chapterHtmls)
{
    QTextDocument doc;
    scrPrepareDocument(doc);
    QTextCursor cur(&doc);
    bool firstBlock = true;
    appendScreenplayBody(doc, cur, firstBlock, chapterHtmls, false, false);
    if (firstBlock) return 0;   // nada escrito
    return paginateScreenplay(doc, false);
}

QVector<qreal> Exporter::screenplaySceneLengths(const QStringList& chapterHtmls)
{
    QVector<qreal> out;
    QTextDocument doc;
    scrPrepareDocument(doc);
    QTextCursor cur(&doc);
    bool firstBlock = true;
    appendScreenplayBody(doc, cur, firstBlock, chapterHtmls, false, false);
    if (firstBlock) return out;
    paginateScreenplay(doc, true);
    QAbstractTextDocumentLayout* lay = doc.documentLayout();
    QVector<qreal> starts;
    for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
        if (b.userState() != ScrBody + int(ScreenplayElement::Scene)) continue;
        if (!ScreenplayFormat::isSceneHeading(b.text())) continue;
        const QRectF r = lay->blockBoundingRect(b);
        const QTextLayout* tl = b.layout();
        starts << r.top() + (tl && tl->lineCount() ? tl->lineAt(0).y() : 0);
    }
    const qreal end = lay->blockBoundingRect(doc.lastBlock()).bottom();
    for (int i = 0; i < starts.size(); ++i) {
        const qreal next = i + 1 < starts.size() ? starts.at(i + 1) : end;
        out << qMax<qreal>(0, next - starts.at(i)) / kScrContentH;
    }
    return out;
}

void Exporter::buildScreenplayDocument(QTextDocument& doc, const QList<const Chapter*>& chapters,
                                       const QString& title, const SubmissionInfo& info,
                                       bool titlePage, bool includeMarkers,
                                       bool inlineSceneNumbers, int firstSceneNumber) const
{
    scrPrepareDocument(doc);
    const QFont base = doc.defaultFont();
    QTextCursor cur(&doc);
    const QTextCharFormat plain = scrPlainChar();

    QTextBlockFormat line;
    line.setLineHeight(ScreenplayFormat::kPageLinePx, QTextBlockFormat::FixedHeight);
    line.setAlignment(Qt::AlignHCenter);

    bool firstBlock = true;
    auto addLine = [&](const QString& text, const QTextBlockFormat& bf, int state) {
        if (firstBlock) cur.setBlockFormat(bf);
        else            cur.insertBlock(bf, plain);
        firstBlock = false;
        cur.block().setUserState(state);
        if (!text.isEmpty()) cur.insertText(text, plain);
    };

    if (titlePage) {
        // Título a ~1/3 da página, "Escrito por" e o nome; o contato no pé, à
        // esquerda. Tudo empurrado por margem, em linhas de 16 px, pra a conta
        // fechar igual no PDF e no DOCX.
        const QString byline = info.byline.trimmed().isEmpty()
            ? (m_model ? m_model->projectAuthor().trimmed() : QString()) : info.byline.trimmed();
        const int titleLines = qMax(1, int(std::ceil(QFontMetricsF(base).horizontalAdvance(title.toUpper())
                                                     / kScrContentW)));
        // O Qt ignora a margem de cima do primeiro bloco do documento: quem
        // empurra o título é uma linha vazia de altura fixa.
        QTextBlockFormat drop = line;
        drop.setLineHeight(288, QTextBlockFormat::FixedHeight);
        addLine(QString(), drop, ScrTitle);
        int used = 288;
        addLine(title.toUpper(), line, ScrTitle);
        used += titleLines * 16;
        if (!byline.isEmpty()) {
            QTextBlockFormat by = line;
            by.setTopMargin(32);
            addLine(subTr(QT_TRANSLATE_NOOP("Exporter", "Escrito por")), by, ScrTitle);
            QTextBlockFormat nm = line;
            nm.setTopMargin(16);
            addLine(byline, nm, ScrTitle);
            used += 32 + 16 + 16 + 16;
        }
        QStringList contact;
        if (!info.legalName.trimmed().isEmpty()) contact << info.legalName.trimmed();
        for (const QString& a : info.address.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) contact << a.trimmed();
        for (const QString& c : info.contact.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) contact << c.trimmed();
        for (int i = 0; i < contact.size(); ++i) {
            QTextBlockFormat c = line;
            c.setAlignment(Qt::AlignLeft);
            if (i == 0) c.setTopMargin(qMax(16, kScrContentH - used - int(contact.size()) * 16 - 16));
            addLine(contact.at(i), c, ScrTitle);
        }
        cur.block().setUserState(ScrTitleEnd);
    }

    QStringList htmls;
    for (const Chapter* ch : chapters) htmls << chapterHtmlPrimary(*ch);
    appendScreenplayBody(doc, cur, firstBlock, htmls, includeMarkers, titlePage,
                         inlineSceneNumbers, firstSceneNumber);
    paginateScreenplay(doc, true);
}

QByteArray Exporter::screenplayPdf(QTextDocument& doc, bool hasTitlePage, const QString& docTitle,
                                   bool sceneNumbers, int firstSceneNumber) const
{
    // Onde cada cabeçalho de cena cai (página, altura), pro número nas margens.
    struct SceneMark { int page; qreal y; int number; };
    QList<SceneMark> marks;
    if (sceneNumbers) {
        doc.setPageSize(QSizeF(kScrContentW, kScrContentH));
        QAbstractTextDocumentLayout* lay = doc.documentLayout();
        int n = firstSceneNumber;
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
            if (b.userState() != ScrBody + int(ScreenplayElement::Scene)) continue;
            if (!ScreenplayFormat::isSceneHeading(b.text())) continue;
            const QRectF r = lay->blockBoundingRect(b);
            const QTextLayout* tl = b.layout();
            const qreal top = r.top() + (tl && tl->lineCount() ? tl->lineAt(0).y() : 0);
            // Pelo meio da linha: a primeira linha de uma página começa
            // exatamente na emenda, e fração de pixel jogava ela na anterior.
            const int page = int((top + ScreenplayFormat::kPageLinePx / 2) / kScrContentH);
            marks.append({ page, top - page * kScrContentH, n++ });
        }
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    {
        QPdfWriter writer(&buf);
        writer.setResolution(300);
        writer.setPageSize(QPageSize(QPageSize::Letter));
        writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
        writer.setTitle(docTitle.trimmed().isEmpty()
            ? (m_model ? m_model->projectName() : QString()) : docTitle);
        doc.setPageSize(QSizeF(kScrContentW, kScrContentH));

        QPainter painter(&writer);
        painter.scale(writer.resolution() / 96.0, writer.resolution() / 96.0);
        // Em pixel, não em ponto: o painter já está na régua de 96 dpi, e ponto
        // seria convertido de novo pelos 300 dpi do PDF (sairia ~3x maior).
        QFont numberFont(QStringLiteral("Courier New"));
        numberFont.setPixelSize(16);

        const int pages = doc.pageCount();
        for (int i = 0; i < pages; ++i) {
            if (i > 0) writer.newPage();
            const int number = hasTitlePage ? i : i + 1;   // a página de rosto não conta
            if (number >= 2) {
                painter.save();
                painter.setFont(numberFont);
                painter.setPen(Qt::black);
                painter.drawText(QRect(kScrLeftPx, kScrNumberTop, kScrContentW, 24),
                                 Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1.").arg(number));
                painter.restore();
            }
            for (const SceneMark& m : std::as_const(marks)) {
                if (m.page != i) continue;
                painter.save();
                painter.setFont(numberFont);
                painter.setPen(Qt::black);
                const QString t = QString::number(m.number);
                const qreal y = kScrTopPx + m.y;
                painter.drawText(QRectF(kScrLeftPx - kScrNumberHang - 60, y, 60, 16),
                                 Qt::AlignRight | Qt::AlignVCenter, t);
                painter.drawText(QRectF(kScrLeftPx + kScrContentW + 18, y, 60, 16),
                                 Qt::AlignLeft | Qt::AlignVCenter, t);
                painter.restore();
            }
            painter.save();
            painter.translate(kScrLeftPx, kScrTopPx);
            painter.setClipRect(QRectF(0, 0, kScrContentW, kScrContentH));
            painter.translate(0, -double(i) * kScrContentH);
            doc.drawContents(&painter, QRectF(0, double(i) * kScrContentH, kScrContentW, kScrContentH));
            painter.restore();
        }
    }
    buf.close();
    return bytes;
}

QByteArray Exporter::exportScreenplay(const QList<const Chapter*>& chapters, const QString& title,
                                      const SubmissionInfo& info, bool titlePage,
                                      bool includeMarkers, Format fmt, bool sceneNumbers,
                                      int firstSceneNumber) const
{
    if (fmt == Format::Fountain) {
        QList<Fountain::ChapterSource> src;
        for (const Chapter* ch : chapters) src.append({ ch->title, chapterHtmlPrimary(*ch) });
        const QString byline = info.byline.trimmed().isEmpty()
            ? (m_model ? m_model->projectAuthor().trimmed() : QString()) : info.byline.trimmed();
        QStringList contact;
        if (!info.legalName.trimmed().isEmpty()) contact << info.legalName.trimmed();
        contact << info.address.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        contact << info.contact.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        return Fountain::write(src, titlePage ? title : QString(), titlePage ? byline : QString(),
                               titlePage ? contact.join(QLatin1Char('\n')) : QString(), sceneNumbers).toUtf8();
    }
    QTextDocument doc;
    // No PDF os números são desenhados por fora (as duas margens); no DOCX e
    // no ODT vão no texto, pendurados na margem esquerda.
    buildScreenplayDocument(doc, chapters, title, info, titlePage, includeMarkers,
                            sceneNumbers && fmt != Format::Pdf, firstSceneNumber);
    if (fmt == Format::Pdf) return screenplayPdf(doc, titlePage, title, sceneNumbers, firstSceneNumber);
    if (fmt == Format::Docx) {
        DocxPage page;
        page.widthTw = 12240;  page.heightTw = 15840;            // Carta
        page.leftTw = kScrLeftPx * 15;  page.rightTw = kScrRightPx * 15;
        page.topTw = kScrTopPx * 15;    page.bottomTw = kScrBottomPx * 15;
        page.pageNumberOnly = true;
        page.titleEndState = titlePage ? int(ScrTitleEnd) : -1;
        return docxFromDocument(doc, QString(), &page);
    }
    // ODT: o writer do Qt não leva tamanho de página nem número; as colunas
    // e o espaçamento dos elementos vão.
    return writeDoc(doc, fmt, title);
}

QList<Exporter::OutFile> Exporter::buildFiles(const Selection& sel) const {
    QList<OutFile> files;
    if (!m_model) return files;

    // EPUB: um único arquivo com tudo dentro (ignora documento único/separado).
    // Nome do arquivo usa o manuscrito quando a seleção é de 1 só; senão o
    // projeto (omnibus com 2+ manuscritos, ou sem manuscrito nenhum).
    if (sel.format == Format::Epub) {
        const QByteArray epub = buildEpub(sel);
        if (!epub.isEmpty()) {
            const Manuscript* soloMs = singleManuscriptInSelection(sel);
            const QString baseName = safeName(soloMs
                ? m_model->manuscriptEffectiveTitle(soloMs->id) : m_model->projectName());
            files.append({ baseName + QStringLiteral(".epub"), epub });
        }
        return files;
    }

    // ── Manuscritos ──
    for (const Manuscript& ms : m_model->manuscripts()) {
        QList<const Chapter*> selected;
        for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id)) {
            if (sel.chapterIds.contains(ch->id)) selected.append(ch);
        }
        if (selected.isEmpty()) continue;

        const QString effectiveTitle = m_model->manuscriptEffectiveTitle(ms.id);
        const QString msTitle = safeName(effectiveTitle.isEmpty() ? subTr(QT_TRANSLATE_NOOP("Exporter", "Manuscrito")) : effectiveTitle);
        const QString ext = formatExt(sel.format);

        if (m_model->isScreenplay()) {
            // Roteiro tem formato próprio (o de submissão em prosa não se aplica).
            if (sel.manuscriptMode == ManuscriptMode::SingleDocument) {
                files.append({ QStringLiteral("Manuscritos/%1.%2").arg(msTitle, ext),
                               exportScreenplay(selected, effectiveTitle, sel.submission, true,
                                                sel.includeMarkers, sel.format, sel.sceneNumbers) });
            } else {
                int nextScene = 1;   // a numeração das cenas continua de um arquivo pro outro
                for (int i = 0; i < selected.size(); ++i) {
                    const Chapter* ch = selected.at(i);
                    const QString chTitle = safeName(ch->title.isEmpty()
                        ? m_model->chapterDisplayLabel(*ch) : ch->title);
                    files.append({ QStringLiteral("Manuscritos/%1/%2 - %3.%4")
                                       .arg(msTitle, QString::number(i + 1).rightJustified(2, QLatin1Char('0')), chTitle, ext),
                                   exportScreenplay({ ch }, effectiveTitle, sel.submission, false,
                                                    sel.includeMarkers, sel.format, sel.sceneNumbers,
                                                    nextScene) });
                    for (const QString& seg : SceneUtils::splitHtmlIntoScenes(chapterHtmlPrimary(*ch)))
                        if (!ScreenplayFormat::firstSceneHeading(seg).isEmpty()) ++nextScene;
                }
            }
            continue;
        }

        if (sel.manuscriptMode == ManuscriptMode::SingleDocument) {
            const QByteArray bytes = submissionApplies(sel)
                ? exportSubmission(selected, effectiveTitle, sel.submission,
                                   sel.includeMarkers, sel.format)
                : exportChapters(selected, sel.includeMarkers, sel.format, effectiveTitle);
            files.append({ QStringLiteral("Manuscritos/%1.%2").arg(msTitle, ext), bytes });
        } else {
            for (int i = 0; i < selected.size(); ++i) {
                const Chapter* ch = selected.at(i);
                const QString chTitle = safeName(ch->title.isEmpty()
                    ? m_model->chapterDisplayLabel(*ch) : ch->title);
                const QString path = QStringLiteral("Manuscritos/%1/%2 - %3.%4")
                    .arg(msTitle, QString::number(i + 1).rightJustified(2, QLatin1Char('0')), chTitle, ext);
                files.append({ path, exportChapters({ ch }, sel.includeMarkers, sel.format, effectiveTitle) });
            }
        }
    }

    // ── Gavetas (sempre arquivos separados, preservando pastas) ──
    // Fountain é só o roteiro: gaveta não tem como virar Fountain.
    if (sel.format == Format::Fountain) return files;
    for (const Drawer& d : m_model->drawers()) {
        const QString drawerTitle = safeName(d.title);

        std::function<void(const QString&, const QString&)> walk =
            [&](const QString& folderId, const QString& prefix) {
                for (const DrawerItem& it : d.items) {
                    if ((it.folderId.isEmpty() ? QString() : it.folderId) != folderId) continue;
                    if (!sel.itemIds.contains(it.id)) continue;
                    const QString itTitle = safeName(it.title);
                    // Ficha sai com a forma da tela (EPUB não passa por aqui).
                    files.append({ QStringLiteral("%1%2.%3").arg(prefix, itTitle, formatExt(sel.format)),
                                   it.isSheet ? exportSheet(it, sel.format)
                                              : exportItem(itemHtml(it), sel.includeMarkers, sel.format) });
                }
                for (const Folder& f : d.folders) {
                    if ((f.parentId.isEmpty() ? QString() : f.parentId) != folderId) continue;
                    walk(f.id, prefix + safeName(f.title) + QStringLiteral("/"));
                }
            };
        walk(QString(), drawerTitle + QStringLiteral("/"));
    }

    return files;
}

QString Exporter::itemBodyXhtml(const QString& rawHtml, bool includeMarkers,
                                QList<QPair<QString, QByteArray>>& imagesOut,
                                QStringList& imageMimesOut, int& imgCounter) const {
    QTextDocument doc;
    doc.setHtml(rawHtml.isEmpty() ? QStringLiteral("<p></p>") : rawHtml);
    forceTextColor(doc, Qt::black);
    if (!includeMarkers) stripMarkers(doc);
    QString html = doc.toHtml();

    // Extrai só o conteúdo de dentro do <body>.
    QString body;
    const int bs = html.indexOf(QLatin1String("<body"), 0, Qt::CaseInsensitive);
    const int be = html.lastIndexOf(QLatin1String("</body>"), -1, Qt::CaseInsensitive);
    if (bs >= 0 && be > bs) {
        const int gt = html.indexOf(QChar('>'), bs);
        body = html.mid(gt + 1, be - gt - 1);
    } else {
        body = html;
    }

    // Extrai imagens embutidas (data: URL) para arquivos e reescreve o src.
    static const QRegularExpression imgRe(
        QStringLiteral("<img[^>]*\\bsrc=\"(data:[^\"]+)\"[^>]*>"),
        QRegularExpression::CaseInsensitiveOption);
    QString rebuilt;
    int last = 0;
    auto it = imgRe.globalMatch(body);
    while (it.hasNext()) {
        const auto m = it.next();
        rebuilt += body.mid(last, m.capturedStart() - last);
        const QString dataUrl = m.captured(1);
        QString mime;
        QByteArray bytes;
        if (parseDataUrl(dataUrl, mime, bytes)) {
            const QString fn = QStringLiteral("images/img%1.%2")
                .arg(++imgCounter).arg(mimeToExt(mime));
            imagesOut.append({ fn, bytes });
            imageMimesOut.append(mime);
            QString tag = m.captured(0);
            tag.replace(dataUrl, fn);
            if (!tag.endsWith(QLatin1String("/>")))
                tag.chop(1), tag += QStringLiteral("/>");
            rebuilt += tag;
        } else {
            rebuilt += m.captured(0);
        }
        last = m.capturedEnd();
    }
    rebuilt += body.mid(last);
    body = rebuilt;

    // Normalizações para XHTML bem-formado.
    body.replace(QLatin1String("&nbsp;"), QLatin1String("&#160;"));
    body.replace(QRegularExpression(QStringLiteral("<br>"), QRegularExpression::CaseInsensitiveOption),
                 QStringLiteral("<br/>"));
    body.replace(QRegularExpression(QStringLiteral("<hr>"), QRegularExpression::CaseInsensitiveOption),
                 QStringLiteral("<hr/>"));
    return cleanBodyXhtml(body, &m_epubTrechoFonts);
}

const Manuscript* Exporter::singleManuscriptInSelection(const Selection& sel) const {
    if (!m_model) return nullptr;
    const Manuscript* found = nullptr;
    for (const Manuscript& ms : m_model->manuscripts()) {
        bool hasSelected = false;
        for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id)) {
            if (sel.chapterIds.contains(ch->id)) { hasSelected = true; break; }
        }
        if (!hasSelected) continue;
        if (found) return nullptr; // 2º manuscrito com capítulos selecionados → ambíguo
        found = &ms;
    }
    return found;
}

QList<Exporter::EpubPart> Exporter::epubParts(const Selection& sel) const {
    QList<EpubPart> parts;
    if (!m_model) return parts;
    for (const Manuscript& ms : m_model->manuscripts())
        for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id)) {
            if (!sel.chapterIds.contains(ch->id)) continue;
            EpubPart p;
            p.chapter = ch;
            p.title = ch->title.trimmed().isEmpty() ? m_model->chapterDisplayLabel(*ch) : ch->title;
            if (p.title.trimmed().isEmpty()) p.title = subTr(QT_TRANSLATE_NOOP("Exporter", "Capítulo"));
            parts.append(p);
        }
    for (const Drawer& d : m_model->drawers()) {
        std::function<void(const QString&)> walk = [&](const QString& folderId) {
            for (const DrawerItem& di : d.items) {
                if ((di.folderId.isEmpty() ? QString() : di.folderId) != folderId) continue;
                if (!sel.itemIds.contains(di.id)) continue;
                EpubPart p;
                p.item = &di;
                p.title = di.title.trimmed().isEmpty() ? subTr(QT_TRANSLATE_NOOP("Exporter", "Documento")) : di.title;
                parts.append(p);
            }
            for (const Folder& f : d.folders)
                if ((f.parentId.isEmpty() ? QString() : f.parentId) == folderId) walk(f.id);
        };
        walk(QString());
    }
    return parts;
}

QString Exporter::bookLanguage(QString* tocLabel, QString* coverLabel) const {
    // É o idioma em que o texto foi ESCRITO, não o da interface: o e-reader usa
    // isso pra hifenização, voz de leitura e dicionário. O corretor do projeto
    // é a melhor pista que existe (segue o idioma do app quando o autor não
    // escolheu outro). "Índice" e "Capa" seguem o livro pelo mesmo motivo — um
    // livro em italiano com sumário em português é defeito do arquivo.
    QString bookLang = m_model ? m_model->spellLanguage() : QString();
    if (bookLang.isEmpty()) bookLang = QStringLiteral("pt_BR");
    bookLang.replace(QLatin1Char('_'), QLatin1Char('-'));
    const QString langPrefix = bookLang.left(2).toLower();
    QString toc = QStringLiteral("Índice"), cover = QStringLiteral("Capa");
    if (langPrefix == QLatin1String("en"))      { toc = QStringLiteral("Contents");           cover = QStringLiteral("Cover"); }
    else if (langPrefix == QLatin1String("es")) { toc = QStringLiteral("Índice");             cover = QStringLiteral("Portada"); }
    else if (langPrefix == QLatin1String("it")) { toc = QStringLiteral("Indice");             cover = QStringLiteral("Copertina"); }
    else if (langPrefix == QLatin1String("fr")) { toc = QStringLiteral("Table des matières"); cover = QStringLiteral("Couverture"); }
    else if (langPrefix == QLatin1String("de")) { toc = QStringLiteral("Inhalt");             cover = QStringLiteral("Cover"); }
    if (tocLabel) *tocLabel = toc;
    if (coverLabel) *coverLabel = cover;
    return bookLang;
}

// A abertura do capítulo no livro, no estilo que o projeto escolheu pro editor
// (Fios, Nó, Numeral, Romano, Margem, Fleurão). Só texto e CSS simples, pra
// sair igual no Kindle, no celular e na prévia do Qenna: os fios viram
// travessões, o nó vira o ponto, o fleurão vira o ❦.
QList<Exporter::OpeningPiece> Exporter::chapterOpeningPieces(const Chapter& ch) const {
    const QString label = m_model->chapterDisplayLabel(ch);
    const QString kind = m_model->chapterTypeName(ch);
    QString number;
    int numberInt = 0;
    if (label.size() > kind.size() && label.startsWith(kind)) {
        number = label.mid(kind.size()).trimmed();
        bool ok = false;
        numberInt = number.toInt(&ok);
        if (!ok) {
            static const QHash<QChar, int> val = { { 'I', 1 }, { 'V', 5 }, { 'X', 10 }, { 'L', 50 },
                                                    { 'C', 100 }, { 'D', 500 }, { 'M', 1000 } };
            int prev = 0;
            for (int i = number.size() - 1; i >= 0; --i) {
                const int v = val.value(number.at(i).toUpper(), 0);
                numberInt += v < prev ? -v : v;
                prev = qMax(prev, v);
            }
        }
    }
    const QString title = BookSeams::ownTitle(ch.title, label);
    const QString gap(2, QChar(0x00A0));
    const QString dash = QStringLiteral("—");

    QList<OpeningPiece> pieces;
    auto caps = [&](const QString& t, double size = 0.72) { pieces.append({ t.toUpper(), size, false, false, 0.22, true }); };
    auto head = [&](const QString& t, double size = 1.5, bool italic = false) { pieces.append({ t, size, italic, true, 0, false }); };
    switch (BookSeams::style()) {
    case BookSeams::Knot:
        pieces.append({ QStringLiteral("●"), 1.0, false, false, 0, true });
        if (!title.isEmpty()) { caps(label); head(title); }
        else head(label);
        break;
    case BookSeams::Numeral:
        if (!number.isEmpty()) {
            pieces.append({ number, 2.8, true, false, 0, false });
            pieces.append({ (title.isEmpty() ? kind : title).toUpper(), 0.9, false, true, 0.18, false });
        } else if (!title.isEmpty()) { caps(label); head(title); }
        else head(label);
        break;
    case BookSeams::Roman:
        if (numberInt > 0) {
            pieces.append({ QStringLiteral("·") + gap + romanNumeral(numberInt) + gap + QStringLiteral("·"), 1.3, false, false, 0.06, false });
            head(title.isEmpty() ? kind.toLower() : title, title.isEmpty() ? 1.15 : 1.4, true);
        } else if (!title.isEmpty()) { caps(label); head(title, 1.4, true); }
        else head(label, 1.4, true);
        break;
    case BookSeams::Margin:
        if (!title.isEmpty()) { caps(dash + QLatin1Char(' ') + label); head(title); }
        else head(dash + QChar(0x00A0) + label);
        break;
    case BookSeams::Fleuron:
        pieces.append({ QStringLiteral("❦"), 1.5, false, false, 0, true });
        if (!title.isEmpty()) { caps(label); head(title, 1.45, true); }
        else head(label, 1.45);
        break;
    case BookSeams::Threads:
    default:
        if (!title.isEmpty()) { caps(dash + QLatin1Char(' ') + label + QLatin1Char(' ') + dash); head(title); }
        else head(dash + gap + label + gap + dash);
        break;
    }
    return pieces;
}

QString Exporter::chapterOpeningHtml(const Chapter& ch, qreal basePx,
                                     const QString& muted, const QString& ink) const {
    // basePx <= 0: EPUB (em, relativo à letra do próprio elemento); > 0: prévia (px).
    auto len = [basePx](double x, double elementSize) {
        return basePx > 0 ? QString::number(x * basePx, 'f', 1) + QStringLiteral("px")
                          : QString::number(x / elementSize, 'f', 3) + QStringLiteral("em");
    };
    const QList<OpeningPiece> pieces = chapterOpeningPieces(ch);
    const QString align = BookSeams::style() == BookSeams::Margin ? QStringLiteral("left") : QStringLiteral("center");
    QString out;
    for (int i = 0; i < pieces.size(); ++i) {
        const OpeningPiece& pc = pieces.at(i);
        const double top = i == 0 ? 2.6 : (pc.heading ? 0.35 : 0.25);
        const double bottom = i == pieces.size() - 1 ? 2.0 : 0.0;
        const QString tag = pc.heading ? QStringLiteral("h1") : QStringLiteral("p");
        QString css = QStringLiteral("margin:%1 0 %2 0; text-indent:0px; text-align:%3; font-size:%4; line-height:125%; font-weight:normal; color:%5;")
            .arg(len(top, pc.size), len(bottom, pc.size), align, len(pc.size, 1.0), pc.mutedColor ? muted : ink);
        if (pc.italic) css += QStringLiteral(" font-style:italic;");
        if (pc.spacing > 0) css += QStringLiteral(" letter-spacing:%1;").arg(len(pc.size * pc.spacing, pc.size));
        QString html = pc.text.toHtmlEscaped();
        html.replace(QChar(0x00A0), QStringLiteral("&#160;"));
        // Os travessões dos fios saem na cor apagada, mesmo na linha do título.
        if (pc.heading && html.contains(QStringLiteral("—&#160;")))
            html.replace(QStringLiteral("—"), QStringLiteral("<span style=\"color:%1;\">—</span>").arg(muted));
        out += QStringLiteral("<%1 style=\"%2\">%3</%1>\n").arg(tag, css, html);
    }
    return out;
}

// A mesma abertura, na página: os blocos ficam marcados com kExportTitleBlock
// pra o applyParagraphStyle não passar por cima (tamanho, recuo, margens).
void Exporter::insertChapterOpening(QTextCursor& cur, const Chapter& ch, bool firstInDocument) const {
    const QList<OpeningPiece> pieces = chapterOpeningPieces(ch);
    const double px = kExportBodyPt * 96.0 / 72.0;   // margens do documento são em px
    for (int i = 0; i < pieces.size(); ++i) {
        const OpeningPiece& pc = pieces.at(i);
        QTextBlockFormat bf;
        bf.setAlignment(BookSeams::style() == BookSeams::Margin ? Qt::AlignLeft : Qt::AlignHCenter);
        bf.setTopMargin(px * (i == 0 ? 2.6 : (pc.heading ? 0.35 : 0.25)));
        bf.setBottomMargin(i == pieces.size() - 1 ? px * 2.0 : 0.0);
        bf.setLineHeight(125, QTextBlockFormat::ProportionalHeight);
        if (i == 0 && !firstInDocument) bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        QTextCharFormat cf;
        if (!m_style.fontFamily.isEmpty()) cf.setFontFamilies({ m_style.fontFamily });
        cf.setFontPointSize(kExportBodyPt * pc.size);
        cf.setFontItalic(pc.italic);
        if (pc.spacing > 0) {
            cf.setFontLetterSpacingType(QFont::PercentageSpacing);
            cf.setFontLetterSpacing(100 + pc.spacing * 100);
        }
        if (i == 0 && firstInDocument) { cur.setBlockFormat(bf); cur.setBlockCharFormat(cf); }
        else cur.insertBlock(bf, cf);
        cur.block().setUserState(kExportTitleBlock);
        cur.insertText(pc.text, cf);
    }
}

QString Exporter::epubCss() const {
    // Sem cor no corpo: quem decide é o leitor (claro, sépia, noturno).
    const QString lh = QString::number(qMax(1.2, m_style.lineHeightPercent / 100.0), 'f', 2);
    const QString para = m_style.firstLineIndent
        ? QStringLiteral("p { margin: 0; text-indent: 1.5em; text-align: justify; }\n")
        : QStringLiteral("p { margin: 0 0 0.8em; text-indent: 0; text-align: justify; }\n");
    return QStringLiteral("body { font-family: Georgia, 'Times New Roman', serif; line-height: ") + lh
        + QStringLiteral("; margin: 0 5%; }\n") + para
        + QStringLiteral("p.first { text-indent: 0; }\n"
                         ".dropcap { float: left; font-size: 3.4em; line-height: 0.8; margin: 0.06em 0.08em 0 0; }\n"
                         "h1 { text-indent: 0; }\n"
                         "h1.chapter-title { text-align: center; font-weight: normal; font-size: 1.5em; margin: 1.7em 0 1.3em; }\n"
                         "strong, b { font-weight: bold; } em, i { font-style: italic; }\n"
                         "u { text-decoration: underline; } s, del { text-decoration: line-through; }\n"
                         "img { max-width: 100%; height: auto; display: block; margin: 1em auto; }\n"
                         "nav h1 { text-align: center; font-weight: normal; font-size: 1.5em; margin: 1.7em 0 1em; }\n"
                         "nav ol { list-style: none; padding: 0; margin: 0; }\n"
                         "nav li { margin: 0.5em 0; text-indent: 0; }\n"
                         "nav a { text-decoration: none; color: inherit; }\n");
}

QByteArray Exporter::buildEpub(const Selection& sel) const {
    struct Item { QString id; QString title; QString filename; QString body; QString opening; };
    QList<Item> items;
    QList<QPair<QString, QByteArray>> images; // path relativo (OEBPS/...) → bytes
    QStringList imageMimes;
    int imgCounter = 0;
    int counter = 0;
    m_epubTrechoFonts.clear();

    // Capítulos (com a abertura no estilo do editor e a capitular) e depois
    // os documentos de gaveta, na ordem do livro.
    for (const EpubPart& part : epubParts(sel)) {
        ++counter;
        Item it;
        it.title = part.title;
        if (part.chapter) {
            it.id = QStringLiteral("ch_%1").arg(counter);
            it.body = itemBodyXhtml(chapterHtmlPrimary(*part.chapter), sel.includeMarkers,
                                    images, imageMimes, imgCounter);
            markFirstParagraph(it.body, sel.dropCap);
            it.opening = chapterOpeningHtml(*part.chapter, 0, QStringLiteral("#888888"), QStringLiteral("inherit"));
        } else {
            it.id = QStringLiteral("doc_%1").arg(counter);
            it.body = itemBodyXhtml(itemHtml(*part.item), sel.includeMarkers,
                                    images, imageMimes, imgCounter);
            markFirstParagraph(it.body, false);
        }
        it.filename = it.id + QStringLiteral(".xhtml");
        items.append(it);
    }

    if (items.isEmpty()) return {};

    // ── Metadados ──
    // Título/sinopse/capa do manuscrito quando a seleção é de 1 só; senão
    // (2+ manuscritos combinados no mesmo epub, ou nenhum) usa o projeto —
    // é a identidade da "saga", correta pra um omnibus.
    const Manuscript* soloMs = singleManuscriptInSelection(sel);
    const QString rawTitle = soloMs ? m_model->manuscriptEffectiveTitle(soloMs->id) : m_model->projectName();
    const QString title = rawTitle.trimmed().isEmpty() ? subTr(QT_TRANSLATE_NOOP("Exporter", "Projeto")) : rawTitle;
    const QString author = m_model->projectAuthor();
    const QString synopsis = soloMs ? m_model->manuscriptEffectiveSynopsis(soloMs->id) : m_model->projectSynopsis();
    const QString genres = m_model->projectGenres();
    const QString bookId = QStringLiteral("urn:uuid:")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString now = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddThh:mm:ss"))
        + QStringLiteral("Z");

    // ── Idioma do livro ──
    QString tocLabel, coverLabel;
    const QString bookLang = bookLanguage(&tocLabel, &coverLabel);
    const QString langAttr = QStringLiteral(" xml:lang=\"%1\" lang=\"%1\"").arg(bookLang);

    // ── Capa ──
    const QString coverSrc = soloMs ? m_model->manuscriptEffectiveCoverDataUrl(soloMs->id) : m_model->projectCoverDataUrl();
    bool hasCover = false;
    QString coverFilename, coverMime;
    QByteArray coverBytes;
    if (parseDataUrl(coverSrc, coverMime, coverBytes)) {
        // Capa de e-book tem teto útil ~1600px no lado maior (recomendação
        // Amazon/Kobo). Reduz só pra baixo + re-encoda em JPEG q90 (ou mantém PNG
        // se tiver transparência) — derruba o tamanho sem perda visível em tela.
        QImage img = QImage::fromData(coverBytes);
        if (!img.isNull()) {
            if (img.height() > 1600)
                img = img.scaledToHeight(1600, Qt::SmoothTransformation);
            // Capa não precisa de transparência: achata sobre fundo branco (se
            // houver alpha) e grava JPEG q90 — bem mais leve que PNG, sem perda
            // visível. O achatamento evita lixo em pixels semitransparentes.
            if (img.hasAlphaChannel()) {
                QImage flat(img.size(), QImage::Format_RGB32);
                flat.fill(Qt::white);
                QPainter p(&flat);
                p.drawImage(0, 0, img);
                p.end();
                img = flat;
            }
            QByteArray out;
            QBuffer ob(&out);
            ob.open(QIODevice::WriteOnly);
            if (img.save(&ob, "JPEG", 90)) {
                ob.close();
                if (!out.isEmpty() && out.size() < coverBytes.size()) {
                    coverBytes = out;
                    coverMime = QStringLiteral("image/jpeg");
                }
            }
        }
        coverFilename = QStringLiteral("images/cover.") + mimeToExt(coverMime);
        hasCover = true;
    }

    // ── CSS ──
    QString css = epubCss();

    // ── Fontes dos trechos com fonte própria ──
    // Só as que vêm com o app (OFL, pode embutir). Fonte do sistema fica só no
    // nome: o leitor usa se tiver, senão cai na serifada dele. Por família, no
    // máximo quatro arquivos: o regular, o negrito e os itálicos dos dois.
    QList<QPair<QString, QByteArray>> fontFiles;   // OEBPS/fonts/... → bytes
    QStringList fontMimes;
    {
        QStringList fams(m_epubTrechoFonts.begin(), m_epubTrechoFonts.end());
        fams.sort(Qt::CaseInsensitive);
        int fontCounter = 0;
        for (const QString& fam : std::as_const(fams)) {
            for (const EmbedFace& face : bundledFaces(fam)) {
                QFile f(face.path);
                if (!f.open(QIODevice::ReadOnly)) continue;
                const bool otf = face.path.endsWith(QLatin1String(".otf"), Qt::CaseInsensitive);
                const QString file = QStringLiteral("fonts/font%1.%2").arg(++fontCounter).arg(otf ? QLatin1String("otf") : QLatin1String("ttf"));
                fontFiles.append({ file, f.readAll() });
                fontMimes.append(otf ? QStringLiteral("font/otf") : QStringLiteral("font/ttf"));
                css += QStringLiteral("@font-face { font-family: '%1'; src: url(%2); font-weight: %3; font-style: %4; }\n")
                    .arg(fam, file, face.bold ? QStringLiteral("bold") : QStringLiteral("normal"),
                         face.italic ? QStringLiteral("italic") : QStringLiteral("normal"));
            }
        }
    }

    // ── Monta os XMLs ──
    QString manifest, spine, navList, ncxNav;
    for (int i = 0; i < items.size(); ++i) {
        const Item& it = items.at(i);
        manifest += QStringLiteral("    <item id=\"%1\" href=\"%2\" media-type=\"application/xhtml+xml\"/>\n")
            .arg(it.id, it.filename);
        spine += QStringLiteral("    <itemref idref=\"%1\"/>\n").arg(it.id);
        navList += QStringLiteral("      <li><a href=\"%1\">%2</a></li>\n").arg(it.filename, escXml(it.title));
        ncxNav += QStringLiteral("    <navPoint id=\"%1\" playOrder=\"%2\"><navLabel><text>%3</text></navLabel><content src=\"%4\"/></navPoint>\n")
            .arg(it.id, QString::number(i + 1), escXml(it.title), it.filename);
    }
    for (int i = 0; i < images.size(); ++i) {
        manifest += QStringLiteral("    <item id=\"bimg_%1\" href=\"%2\" media-type=\"%3\"/>\n")
            .arg(QString::number(i + 1), images.at(i).first, imageMimes.at(i));
    }
    for (int i = 0; i < fontFiles.size(); ++i) {
        manifest += QStringLiteral("    <item id=\"font_%1\" href=\"%2\" media-type=\"%3\"/>\n")
            .arg(QString::number(i + 1), fontFiles.at(i).first, fontMimes.at(i));
    }
    if (hasCover) {
        manifest += QStringLiteral("    <item id=\"cover-image\" href=\"%1\" media-type=\"%2\" properties=\"cover-image\"/>\n")
            .arg(coverFilename, coverMime);
        manifest += QStringLiteral("    <item id=\"cover-page\" href=\"cover.xhtml\" media-type=\"application/xhtml+xml\"/>\n");
    }

    QString metaExtra;
    if (hasCover) metaExtra += QStringLiteral("    <meta name=\"cover\" content=\"cover-image\"/>\n");
    if (!author.trimmed().isEmpty())
        metaExtra += QStringLiteral("    <dc:creator>%1</dc:creator>\n").arg(escXml(author));
    if (!synopsis.trimmed().isEmpty())
        metaExtra += QStringLiteral("    <dc:description>%1</dc:description>\n").arg(escXml(synopsis));
    for (const QString& g : genres.split(QChar(','), Qt::SkipEmptyParts))
        metaExtra += QStringLiteral("    <dc:subject>%1</dc:subject>\n").arg(escXml(g.trimmed()));

    const QString opf =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<package version=\"3.0\" xmlns=\"http://www.idpf.org/2007/opf\" unique-identifier=\"book-id\" xml:lang=\"") + bookLang + QStringLiteral("\">\n"
        "  <metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\">\n"
        "    <dc:identifier id=\"book-id\">") + bookId + QStringLiteral("</dc:identifier>\n"
        "    <dc:title>") + escXml(title) + QStringLiteral("</dc:title>\n"
        "    <dc:language>") + bookLang + QStringLiteral("</dc:language>\n"
        "    <meta property=\"dcterms:modified\">") + now + QStringLiteral("</meta>\n")
        + metaExtra + QStringLiteral("  </metadata>\n"
        "  <manifest>\n"
        "    <item id=\"nav\" href=\"nav.xhtml\" media-type=\"application/xhtml+xml\" properties=\"nav\"/>\n"
        "    <item id=\"ncx\" href=\"toc.ncx\" media-type=\"application/x-dtbncx+xml\"/>\n"
        "    <item id=\"style\" href=\"style.css\" media-type=\"text/css\"/>\n")
        + manifest + QStringLiteral("  </manifest>\n"
        "  <spine toc=\"ncx\">\n")
        + (hasCover ? QStringLiteral("    <itemref idref=\"cover-page\" linear=\"no\"/>\n") : QString())
        // o sumário também como página do livro, logo depois da capa (a
        // Amazon recomenda o sumário em HTML além do do menu)
        + QStringLiteral("    <itemref idref=\"nav\"/>\n")
        + spine + QStringLiteral("  </spine>\n"
        "</package>\n");

    const QString nav =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE html>\n"
        "<html xmlns=\"http://www.w3.org/1999/xhtml\" xmlns:epub=\"http://www.idpf.org/2007/ops\"") + langAttr + QStringLiteral(">\n"
        "<head><meta charset=\"UTF-8\"/><title>") + tocLabel + QStringLiteral("</title>"
        "<link rel=\"stylesheet\" type=\"text/css\" href=\"style.css\"/></head>\n"
        "<body>\n  <nav epub:type=\"toc\" id=\"toc\">\n    <h1>") + tocLabel + QStringLiteral("</h1>\n    <ol>\n")
        + navList + QStringLiteral("    </ol>\n  </nav>\n</body>\n</html>\n");

    const QString ncx =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<ncx xmlns=\"http://www.daisy.org/z3986/2005/ncx/\" version=\"2005-1\">\n"
        "  <head>\n    <meta name=\"dtb:uid\" content=\"") + bookId + QStringLiteral("\"/>\n"
        "    <meta name=\"dtb:depth\" content=\"1\"/>\n"
        "    <meta name=\"dtb:totalPageCount\" content=\"0\"/>\n"
        "    <meta name=\"dtb:maxPageNumber\" content=\"0\"/>\n  </head>\n"
        "  <docTitle><text>") + escXml(title) + QStringLiteral("</text></docTitle>\n  <navMap>\n")
        + ncxNav + QStringLiteral("  </navMap>\n</ncx>\n");

    auto pageXhtml = [&langAttr](const QString& t, const QString& body, const QString& opening) {
        return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<!DOCTYPE html>\n"
            "<html xmlns=\"http://www.w3.org/1999/xhtml\"") + langAttr + QStringLiteral(">\n"
            "<head><meta charset=\"UTF-8\"/><title>") + escXml(t)
            + QStringLiteral("</title><link rel=\"stylesheet\" type=\"text/css\" href=\"style.css\"/></head>\n"
            "<body>\n")
            + (opening.isEmpty() ? QStringLiteral("<h1 class=\"chapter-title\">") + escXml(t) + QStringLiteral("</h1>\n") : opening)
            + body + QStringLiteral("\n</body>\n</html>\n");
    };

    // ── Empacota (mimetype PRIMEIRO e sem compressão — ZipWriter é stored) ──
    ZipWriter zip;
    zip.addFile(QStringLiteral("mimetype"), QByteArrayLiteral("application/epub+zip"),
                /*compress=*/false);
    zip.addFile(QStringLiteral("META-INF/container.xml"), QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">\n"
        "  <rootfiles>\n"
        "    <rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/>\n"
        "  </rootfiles>\n"
        "</container>\n"));
    zip.addFile(QStringLiteral("OEBPS/style.css"), css.toUtf8());
    for (const Item& it : items)
        zip.addFile(QStringLiteral("OEBPS/") + it.filename, pageXhtml(it.title, it.body, it.opening).toUtf8());
    for (const auto& img : images)
        zip.addFile(QStringLiteral("OEBPS/") + img.first, img.second, /*compress=*/false);
    for (const auto& ff : fontFiles)
        zip.addFile(QStringLiteral("OEBPS/") + ff.first, ff.second, /*compress=*/false);
    if (hasCover) {
        zip.addFile(QStringLiteral("OEBPS/") + coverFilename, coverBytes, /*compress=*/false);
        const QString coverPage =
            QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<!DOCTYPE html>\n"
            "<html xmlns=\"http://www.w3.org/1999/xhtml\"") + langAttr + QStringLiteral(">\n"
            "<head><meta charset=\"UTF-8\"/><title>") + coverLabel + QStringLiteral("</title>\n"
            "<style>html,body{margin:0;padding:0;text-align:center;}img{max-width:100%;max-height:100vh;height:auto;}</style>\n"
            "</head>\n<body><img src=\"") + coverFilename + QStringLiteral("\" alt=\"") + coverLabel + QStringLiteral("\"/></body>\n</html>\n");
        zip.addFile(QStringLiteral("OEBPS/cover.xhtml"), coverPage.toUtf8());
    }
    zip.addFile(QStringLiteral("OEBPS/content.opf"), opf.toUtf8());
    zip.addFile(QStringLiteral("OEBPS/nav.xhtml"), nav.toUtf8());
    zip.addFile(QStringLiteral("OEBPS/toc.ncx"), ncx.toUtf8());
    return zip.finish();
}

bool Exporter::run(const Selection& sel, QWidget* dialogParent,
                   QString* error, bool* nothingExported) {
    if (nothingExported) *nothingExported = false;

    // A geração (sobretudo PDF) bloqueia a thread de UI. Mostra um aviso modal
    // pra janela não parecer travada e tranquilizar o usuário durante a espera.
    QList<OutFile> files;
    {
        QProgressDialog progress(
            subTr(QT_TRANSLATE_NOOP("Exporter",
                  "Exportando… Esse processo pode levar alguns instantes.\n"
                  "Não encerre o programa caso ele pare de responder.")),
            QString(), 0, 0, dialogParent);
        progress.setWindowTitle(subTr(QT_TRANSLATE_NOOP("Exporter", "Exportando")));
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setCancelButton(nullptr);
        progress.setMinimumDuration(0);
        progress.setAutoClose(false);
        progress.show();
        QApplication::processEvents();
        files = buildFiles(sel);
    }

    if (files.isEmpty()) {
        if (nothingExported) *nothingExported = true;
        return false;
    }

    const QString projName = safeName(m_model ? m_model->projectName() : QString());

    // Nome sugerido: quando o único arquivo já corresponde a um manuscrito
    // específico (documento único de manuscrito, ou EPUB de 1 manuscrito só),
    // sugere o nome dele em vez do projeto. Conservador de propósito — não
    // mexe no nome sugerido pra itens avulsos de gaveta.
    QString suggestedBaseName = projName;
    if (files.size() == 1) {
        if (sel.format == Format::Epub) {
            if (const Manuscript* soloMs = singleManuscriptInSelection(sel))
                suggestedBaseName = safeName(m_model->manuscriptEffectiveTitle(soloMs->id));
        } else if (files.first().path.startsWith(QStringLiteral("Manuscritos/"))) {
            suggestedBaseName = QFileInfo(files.first().path).completeBaseName();
        }
    }

    if (files.size() == 1) {
        // Único arquivo → salva direto no formato escolhido.
        const QString ext = formatExt(sel.format);
        QString filter, dlgTitle;
        switch (sel.format) {
            case Format::Pdf:
                filter = subTr(QT_TRANSLATE_NOOP("Exporter", "Documento PDF (*.pdf)"));
                dlgTitle = subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar como PDF")); break;
            case Format::Epub:
                filter = subTr(QT_TRANSLATE_NOOP("Exporter", "Livro EPUB (*.epub)"));
                dlgTitle = subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar como EPUB")); break;
            case Format::Docx:
                filter = subTr(QT_TRANSLATE_NOOP("Exporter", "Documento Word (*.docx)"));
                dlgTitle = subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar como DOCX")); break;
            case Format::Fountain:
                filter = subTr(QT_TRANSLATE_NOOP("Exporter", "Roteiro Fountain (*.fountain)"));
                dlgTitle = subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar como Fountain")); break;
            default:
                filter = subTr(QT_TRANSLATE_NOOP("Exporter", "Documento ODF (*.odt)"));
                dlgTitle = subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar como ODT")); break;
        }
        const QString suggested = suggestedBaseName + QStringLiteral(".") + ext;
        const QString dest = QFileDialog::getSaveFileName(
            dialogParent, dlgTitle, suggested, filter);
        if (dest.isEmpty()) return false; // cancelado
        QFile f(dest);
        if (!f.open(QIODevice::WriteOnly)) {
            if (error) *error = subTr(QT_TRANSLATE_NOOP("Exporter", "Não foi possível gravar o arquivo."));
            return false;
        }
        f.write(files.first().bytes);
        f.close();
        return true;
    }

    // Vários arquivos → empacota num .zip.
    ZipWriter zip;
    for (const OutFile& of : files) zip.addFile(of.path, of.bytes);
    const QByteArray zipBytes = zip.finish();

    const QString suggested = projName + QStringLiteral(".zip");
    const QString dest = QFileDialog::getSaveFileName(
        dialogParent, subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar projeto (.zip)")),
        suggested, subTr(QT_TRANSLATE_NOOP("Exporter", "Arquivo ZIP (*.zip)")));
    if (dest.isEmpty()) return false;
    QFile f(dest);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = subTr(QT_TRANSLATE_NOOP("Exporter", "Não foi possível gravar o arquivo."));
        return false;
    }
    f.write(zipBytes);
    f.close();
    return true;
}

bool Exporter::runMany(const Selection& sel, QWidget* dialogParent,
                       QString* error, bool* nothingExported) {
    if (nothingExported) *nothingExported = false;
    QList<Format> fmts = sel.formats;
    if (fmts.size() <= 1) {
        Selection one = sel;
        if (!fmts.isEmpty()) one.format = fmts.first();
        one.formats.clear();
        return run(one, dialogParent, error, nothingExported);
    }

    auto label = [](Format f) {
        return f == Format::Fountain ? QStringLiteral("Fountain") : formatExt(f).toUpper();
    };

    // Destino PRIMEIRO, uma vez só: quem marcou três formatos escolhe a pasta
    // e o nome e pode ir tomar um café enquanto a fila anda.
    QString base = safeName(m_model ? m_model->projectName() : QString());
    if (const Manuscript* solo = singleManuscriptInSelection(sel); solo && sel.itemIds.isEmpty())
        base = safeName(m_model->manuscriptEffectiveTitle(solo->id));
    QStringList labels, patterns;
    for (Format f : std::as_const(fmts)) {
        labels << label(f);
        patterns << QStringLiteral("*.") + formatExt(f);
    }
    const QString filter = subTr(QT_TRANSLATE_NOOP("Exporter", "Arquivos %1 (%2)"))
        .arg(labels.join(QStringLiteral(" + ")), patterns.join(QLatin1Char(' ')));
    const QString chosen = QFileDialog::getSaveFileName(
        dialogParent,
        subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar em %1")).arg(labels.join(QStringLiteral(", "))),
        base + QStringLiteral(".") + formatExt(fmts.first()), filter);
    if (chosen.isEmpty()) return false;   // cancelado
    // O nome escolhido, sem a extensão (vale pra todos os formatos)
    QString stem = chosen;
    {
        const QFileInfo fi(chosen);
        for (Format f : std::as_const(fmts))
            if (fi.suffix().compare(formatExt(f), Qt::CaseInsensitive) == 0) {
                stem = fi.absolutePath() + QLatin1Char('/') + fi.completeBaseName();
                break;
            }
    }

    // Gera e grava um formato por vez.
    QProgressDialog progress(QString(), QString(), 0, fmts.size(), dialogParent);
    progress.setWindowTitle(subTr(QT_TRANSLATE_NOOP("Exporter", "Exportando")));
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setCancelButton(nullptr);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    QStringList written, failed;
    bool askedOverwrite = false;
    for (int i = 0; i < fmts.size(); ++i) {
        const Format f = fmts.at(i);
        progress.setLabelText(subTr(QT_TRANSLATE_NOOP("Exporter",
            "Exportando %1 (%2 de %3)… Esse processo pode levar alguns instantes.\n"
            "Não encerre o programa caso ele pare de responder."))
            .arg(label(f)).arg(i + 1).arg(fmts.size()));
        progress.setValue(i);
        progress.show();
        QApplication::processEvents();

        Selection one = sel;
        one.format = f;
        one.formats.clear();
        const QList<OutFile> files = buildFiles(one);
        if (files.isEmpty()) continue;   // ex.: Fountain com só gaveta marcada

        QString dest;
        QByteArray bytes;
        if (files.size() == 1) {
            dest = stem + QStringLiteral(".") + formatExt(f);
            bytes = files.first().bytes;
        } else {
            ZipWriter zip;
            for (const OutFile& of : files) zip.addFile(of.path, of.bytes);
            bytes = zip.finish();
            dest = stem + QStringLiteral(" (") + label(f) + QStringLiteral(").zip");
        }
        // O diálogo já perguntou pelo arquivo que a pessoa escolheu; os outros
        // nomes ela não viu. Se algum já existe, pergunta uma vez por todos.
        if (dest != chosen && QFileInfo::exists(dest) && !askedOverwrite) {
            askedOverwrite = true;
            progress.hide();
            const auto ans = QMessageBox::question(dialogParent,
                subTr(QT_TRANSLATE_NOOP("Exporter", "Exportar")),
                subTr(QT_TRANSLATE_NOOP("Exporter",
                    "Já existe um arquivo com esse nome na pasta (%1). Substituir os que já existirem?"))
                    .arg(QFileInfo(dest).fileName()));
            if (ans != QMessageBox::Yes) break;
            progress.show();
        }
        QFile out(dest);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(bytes);
            out.close();
            written << QFileInfo(dest).fileName();
        } else {
            failed << QFileInfo(dest).fileName();
        }
    }
    progress.setValue(fmts.size());

    if (!failed.isEmpty() && error)
        *error = subTr(QT_TRANSLATE_NOOP("Exporter", "Não foi possível gravar: %1")).arg(failed.join(QStringLiteral(", ")));
    if (written.isEmpty() && failed.isEmpty() && !askedOverwrite && nothingExported) *nothingExported = true;
    return !written.isEmpty() && failed.isEmpty();
}

// ─────────────────────────── Prévia do painel ───────────────────────────
// O painel de exportação mostra as páginas como vão sair. Monta o começo do
// arquivo com as mesmas funções da exportação e desenha página por página,
// do mesmo jeito que o PDF é desenhado.

namespace {
// A4 a 96 dpi com 1 polegada em volta: a mesma página do writeDoc.
constexpr double kPrevA4W = 793.7, kPrevA4H = 1122.5, kPrevMargin = 96.0;
// Tela de e-reader em pé, em px lógicos.
constexpr double kPrevReaderW = 360.0, kPrevReaderH = 560.0, kPrevReaderPad = 26.0;
// O bastante pra folhear umas páginas sem montar o livro inteiro.
constexpr int kPrevWords = 9000;
}

Exporter::PagePreview Exporter::buildPagePreview(const Selection& sel, int totalWords) const {
    PagePreview p;
    if (!m_model) return p;

    // Capítulos do primeiro manuscrito com algo escolhido, na ordem do livro.
    QList<const Chapter*> chs;
    QString msId;
    for (const Manuscript& ms : m_model->manuscripts()) {
        for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id))
            if (sel.chapterIds.contains(ch->id)) chs.append(ch);
        if (!chs.isEmpty()) { msId = ms.id; break; }
    }
    const DrawerItem* firstItem = nullptr;
    if (chs.isEmpty() && sel.format != Format::Fountain) {
        for (const Drawer& d : m_model->drawers()) {
            for (const DrawerItem& it : d.items)
                if (sel.itemIds.contains(it.id)) { firstItem = &it; break; }
            if (firstItem) break;
        }
    }
    if (chs.isEmpty() && !firstItem) return p;

    const bool screenplay = m_model->isScreenplay();
    const bool single = (sel.manuscriptMode == ManuscriptMode::SingleDocument);
    // Capítulo separado: a prévia é o primeiro arquivo, só aquele capítulo.
    const bool oneChapterFile = !single && sel.format != Format::Epub;
    QList<const Chapter*> head;
    QStringList headHtml;
    int headWords = 0;
    for (const Chapter* ch : chs) {
        if (!head.isEmpty() && (headWords >= kPrevWords || oneChapterFile)) break;
        const QString html = chapterHtmlPrimary(*ch);
        head.append(ch);
        headHtml.append(html);
        headWords += WordCounter::countWordsInHtml(html);
    }
    const QString msTitle = msId.isEmpty() ? QString() : m_model->manuscriptEffectiveTitle(msId);
    auto doc = std::make_shared<QTextDocument>();
    p.doc = doc;

    // Páginas estimadas do arquivo inteiro, pela proporção de palavras (a
    // página de rosto não escala).
    auto finish = [&]() {
        p.pages = doc->pageCount();
        const int fixedPages = p.titlePage ? 1 : 0;
        if (!oneChapterFile && totalWords > headWords && headWords > 0 && p.pages > fixedPages)
            p.estimatedTotal = fixedPages + qMax(p.pages - fixedPages,
                qRound((p.pages - fixedPages) * double(totalWords) / headWords));
        else
            p.estimatedTotal = p.pages;
    };

    // ── EPUB: a tela de um e-reader, com o tamanho do editor ──
    if (sel.format == Format::Epub) {
        p.kind = PagePreview::Reader;
        const QColor ink(0x2b, 0x29, 0x26), paper(0xf4, 0xef, 0xe3);
        doc->setDefaultStyleSheet(previewCss(ink, paper));
        QTextCursor cur(doc.get());
        if (!head.isEmpty()) {
            for (int i = 0; i < head.size(); ++i) {
                const QString t = head.at(i)->title.trimmed().isEmpty()
                    ? m_model->chapterDisplayLabel(*head.at(i)) : head.at(i)->title;
                cur.insertHtml(QStringLiteral("<h1 class=\"chapter-title\">%1</h1>").arg(t.toHtmlEscaped()));
                cur.insertBlock();
                cur.insertHtml(headHtml.at(i));
                cur.insertBlock();
            }
        } else {
            cur.insertHtml(itemHtml(*firstItem));
        }
        // A cor de tinta do editor vem junto no HTML (texto claro de tema
        // escuro): no papel do e-reader, tinta escura.
        forceTextColor(*doc, ink);
        if (!sel.includeMarkers) stripMarkers(*doc);
        doc->setDocumentMargin(0);
        p.pagePx = QSizeF(kPrevReaderW, kPrevReaderH);
        p.contentPx = QRectF(kPrevReaderPad, kPrevReaderPad,
                             kPrevReaderW - 2 * kPrevReaderPad, kPrevReaderH - 2 * kPrevReaderPad);
        doc->setPageSize(p.contentPx.size());
        finish();
        return p;
    }

    // ── Roteiro em Fountain: o texto puro ──
    if (sel.format == Format::Fountain) {
        p.kind = PagePreview::PlainText;
        QList<Fountain::ChapterSource> src;
        for (int i = 0; i < head.size(); ++i) src.append({ head.at(i)->title, headHtml.at(i) });
        const QString byline = sel.submission.byline.trimmed().isEmpty()
            ? m_model->projectAuthor().trimmed() : sel.submission.byline.trimmed();
        const QString text = Fountain::write(src, single ? msTitle : QString(), single ? byline : QString(),
                                             QString(), sel.sceneNumbers);
        QFont mono(QStringLiteral("Courier New"));
        mono.setPointSizeF(12.0);
        doc->setDefaultFont(mono);
        doc->setDocumentMargin(0);
        doc->setPlainText(text);
        p.pagePx = QSizeF(kScrPageWPx, kScrPageHPx);
        p.contentPx = QRectF(kScrRightPx, kScrTopPx, kScrPageWPx - 2 * kScrRightPx, kScrContentH);
        doc->setPageSize(p.contentPx.size());
        finish();
        return p;
    }

    // ── Roteiro: o formato da indústria ──
    if (screenplay) {
        p.kind = PagePreview::Screenplay;
        p.titlePage = single;
        buildScreenplayDocument(*doc, head, msTitle, sel.submission, single, sel.includeMarkers);
        doc->setPageSize(QSizeF(kScrContentW, kScrContentH));
        p.pagePx = QSizeF(kScrPageWPx, kScrPageHPx);
        p.contentPx = QRectF(kScrLeftPx, kScrTopPx, kScrContentW, kScrContentH);
        if (sel.sceneNumbers) {
            QAbstractTextDocumentLayout* lay = doc->documentLayout();
            int n = 1;
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                if (b.userState() != ScrBody + int(ScreenplayElement::Scene)) continue;
                if (!ScreenplayFormat::isSceneHeading(b.text())) continue;
                const QRectF r = lay->blockBoundingRect(b);
                const QTextLayout* tl = b.layout();
                const qreal top = r.top() + (tl && tl->lineCount() ? tl->lineAt(0).y() : 0);
                const int page = int((top + ScreenplayFormat::kPageLinePx / 2) / kScrContentH);
                p.sceneMarks.append({ page, top - page * kScrContentH, n++ });
            }
        }
        finish();
        return p;
    }

    // ── Formato de editora (Shunn) ──
    if (!head.isEmpty() && submissionApplies(sel)) {
        p.kind = PagePreview::Submission;
        p.titlePage = true;
        const int words = totalWords > 0 ? totalWords : headWords;
        const int rounded = words >= 10000 ? (words + 500) / 1000 * 1000
                          : words >= 1000  ? (words + 50) / 100 * 100
                                           : words;
        QFont base(QStringLiteral("Courier New"));
        base.setPointSizeF(kSubFontPt);
        doc->setDefaultFont(base);
        doc->setDocumentMargin(0);
        QTextCursor cur(doc.get());
        insertSubmissionTitlePage(cur, msTitle, sel.submission, rounded);
        buildSubmissionBody(*doc, head, sel.includeMarkers);
        const QString shortTitle = sel.submission.titleShort.trimmed().isEmpty()
            ? msTitle.trimmed() : sel.submission.titleShort.trimmed();
        const QString surname = surnameFor(sel.submission);
        p.runningHeader = surname.isEmpty() ? shortTitle
                        : shortTitle.isEmpty() ? surname
                        : QStringLiteral("%1 / %2").arg(surname, shortTitle);
        p.pagePx = QSizeF(kSubPageWPx, kSubPageHPx);
        p.contentPx = QRectF(kSubMarginPx, kSubMarginPx, kSubPageWPx - 2 * kSubMarginPx, kSubPageHPx - 2 * kSubMarginPx);
        doc->setPageSize(p.contentPx.size());
        finish();
        return p;
    }

    // ── PDF, DOCX e ODT: a página A4 do estilo de leitura ──
    p.kind = PagePreview::Paged;
    if (!head.isEmpty()) {
        buildChaptersDocument(*doc, single ? head : head.mid(0, 1), sel.includeMarkers);
    } else if (firstItem->isSheet) {
        buildSheetDocument(*doc, *firstItem, kPrevA4W - 2 * kPrevMargin);
    } else {
        doc->setHtml(itemHtml(*firstItem));
        applyParagraphStyle(*doc, kExportBodyPt);
        forceTextColor(*doc, Qt::black);
        if (!sel.includeMarkers) stripMarkers(*doc);
    }
    p.pagePx = QSizeF(kPrevA4W, kPrevA4H);
    p.contentPx = QRectF(kPrevMargin, kPrevMargin, kPrevA4W - 2 * kPrevMargin, kPrevA4H - 2 * kPrevMargin);
    doc->setPageSize(p.contentPx.size());
    finish();
    return p;
}

QImage Exporter::renderPreviewPage(const PagePreview& p, int index, int widthPx, qreal dpr) {
    if (p.isEmpty() || widthPx <= 0 || p.pagePx.width() <= 0) return QImage();
    index = qBound(0, index, p.pages - 1);
    const qreal s = widthPx / p.pagePx.width();
    const QSize px(qCeil(p.pagePx.width() * s * dpr), qCeil(p.pagePx.height() * s * dpr));
    QImage img(px, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(p.kind == PagePreview::Reader ? QColor(0xf4, 0xef, 0xe3)
             : p.kind == PagePreview::PlainText ? QColor(0xfb, 0xfa, 0xf6) : QColor(Qt::white));
    QPainter g(&img);
    g.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    g.scale(s, s);

    QFont mono(QStringLiteral("Courier New"));
    mono.setPixelSize(16);
    g.setPen(Qt::black);
    if (p.kind == PagePreview::Submission && index > 0 && !p.runningHeader.isEmpty()) {
        g.setFont(mono);
        g.drawText(QRectF(p.contentPx.left(), kSubHeaderTopPx, p.contentPx.width(), 24),
                   Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1 / %2").arg(p.runningHeader).arg(index + 1));
    }
    if (p.kind == PagePreview::Screenplay) {
        g.setFont(mono);
        const int number = p.titlePage ? index : index + 1;   // a página de rosto não conta
        if (number >= 2)
            g.drawText(QRectF(kScrLeftPx, kScrNumberTop, kScrContentW, 24),
                       Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1.").arg(number));
        for (const auto& m : p.sceneMarks) {
            if (m.page != index) continue;
            const QString t = QString::number(m.number);
            const qreal y = kScrTopPx + m.y;
            g.drawText(QRectF(kScrLeftPx - kScrNumberHang - 60, y, 60, 16), Qt::AlignRight | Qt::AlignVCenter, t);
            g.drawText(QRectF(kScrLeftPx + kScrContentW + 18, y, 60, 16), Qt::AlignLeft | Qt::AlignVCenter, t);
        }
    }
    const qreal ch = p.contentPx.height();
    g.save();
    g.translate(p.contentPx.topLeft());
    g.setClipRect(QRectF(QPointF(0, 0), p.contentPx.size()));
    g.translate(0, -double(index) * ch);
    p.doc->drawContents(&g, QRectF(0, double(index) * ch, p.contentPx.width(), ch));
    g.restore();
    return img;
}

// ============================================================ E-book como leitor
// (E-reader Lab, 18/11/2026.) O livro inteiro num documento só: o sumário, e
// cada parte começando numa tela nova, com a mesma abertura, o mesmo corpo
// XHTML e a mesma capitular do EPUB. A fonte, o tamanho e as cores são do
// leitor, como no Kindle; a capa fica de fora (a tela dela é desenhada inteira).

int Exporter::EbookPreview::sectionAt(int screen) const {
    const int d = screen - coverPages();
    if (d < 0 || sections.isEmpty()) return -1;
    int s = 0;
    for (int i = 0; i < sections.size(); ++i)
        if (sections.at(i).page <= d) s = i;
    return s;
}

int Exporter::EbookPreview::linkAt(int docPage, const QPointF& pos) const {
    if (!doc) return -1;
    const QString a = doc->documentLayout()->anchorAt(QPointF(pos.x(), pos.y() + docPage * contentPx.height()));
    if (!a.startsWith(QLatin1String("qenna-sec:"))) return -1;
    return a.mid(10).toInt();
}

namespace {
// A capitular da prévia: o Qt não flutua letra, mas flutua imagem. A letra é
// desenhada do tamanho de três linhas (do topo da maiúscula da 1ª linha à
// base da 3ª) e entra como <img align="left">, com o texto contornando.
QImage dropCapImage(const QString& letter, const QString& family, qreal px, qreal lineStep,
                    const QColor& ink, qreal* wOut, qreal* hOut) {
    QFont f(family);
    f.setPixelSize(qMax(6, qRound(px)));
    const QFontMetricsF fm(f);
    const qreal cap = qMax(1.0, fm.capHeight());
    const qreal topGap = qMax(0.0, (lineStep - fm.height()) / 2.0) + fm.ascent() - cap;
    const qreal target = 2 * lineStep + cap;
    QFont big(family);
    big.setPixelSize(qMax(8, qRound(px * target / cap)));
    const QFontMetricsF bm(big);
    // a largura é a da tinta da letra (não o avanço), mais um respiro
    const QRectF inkBox = bm.tightBoundingRect(letter);
    const qreal w = qMax(inkBox.right(), px * 0.5) + px * 0.3;
    const qreal h = topGap + target + px * 0.12;
    constexpr qreal k = 3.0;
    QImage img(QSize(qCeil(w * k), qCeil(h * k)), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.scale(k, k);
    p.setFont(big);
    p.setPen(ink);
    p.drawText(QPointF(0, topGap + target), letter);
    p.end();
    *wOut = w;
    *hOut = h;
    return img;
}
} // namespace

Exporter::EbookPreview Exporter::buildEbookPreview(const Selection& sel, const EbookLook& look,
                                                   const QSizeF& contentPx) const {
    EbookPreview b;
    if (!m_model || contentPx.width() < 40 || contentPx.height() < 40) return b;
    const QList<EpubPart> parts = epubParts(sel);
    if (parts.isEmpty()) return b;

    const Manuscript* soloMs = singleManuscriptInSelection(sel);
    b.title = soloMs ? m_model->manuscriptEffectiveTitle(soloMs->id) : m_model->projectName();
    bookLanguage(&b.tocLabel, nullptr);
    {
        QString mime;
        QByteArray bytes;
        const QString src = soloMs ? m_model->manuscriptEffectiveCoverDataUrl(soloMs->id) : m_model->projectCoverDataUrl();
        if (parseDataUrl(src, mime, bytes)) b.cover = QImage::fromData(bytes);
    }
    b.ink = look.ink;
    b.contentPx = contentPx;

    const qreal px = look.fontPx;
    const qreal lineStep = px * look.lineHeight;
    auto pxs = [](qreal v) { return QString::number(v, 'f', 1) + QStringLiteral("px"); };
    const QString ink = look.ink.name(), muted = look.muted.name();

    // Uma marca invisível no começo de cada parte: a quebra de tela e o ponto
    // de onde se mede em que tela ela começa.
    auto mark = [](int s) {
        return QStringLiteral("<p style=\"page-break-before:always; margin:0; font-size:1px; line-height:1px;\">"
                              "<a name=\"qenna-s%1\">&#8203;</a></p>\n").arg(s);
    };

    QString html;
    // ── O sumário (no EPUB é a página nav.xhtml, logo depois da capa) ──
    b.sections.append({ EbookSection::Toc, b.tocLabel, 0, 0, 0 });
    html += QStringLiteral("<p style=\"margin:0; font-size:1px; line-height:1px;\"><a name=\"qenna-s0\">&#8203;</a></p>\n");
    html += QStringLiteral("<h1 style=\"margin:%1 0 %2 0; text-align:center; font-size:%3; font-weight:normal; line-height:125%; color:%4;\">%5</h1>\n")
        .arg(pxs(px * 1.5 * 1.7), pxs(px * 1.5), pxs(px * 1.5), ink, b.tocLabel.toHtmlEscaped());
    for (int k = 0; k < parts.size(); ++k)
        html += QStringLiteral("<p style=\"margin:%1 0px %1 0px; text-indent:0px; text-align:left;\"><a href=\"qenna-sec:%2\" style=\"color:%3; text-decoration:none;\">%4</a></p>\n")
            .arg(pxs(px * 0.5)).arg(k + 1).arg(ink, parts.at(k).title.toHtmlEscaped());

    // ── As partes ──
    QList<QPair<QString, QImage>> resources;
    QList<QPair<QString, QByteArray>> images;
    QStringList imageMimes;
    int imgCounter = 0, chapterNo = 0;
    for (int k = 0; k < parts.size(); ++k) {
        const EpubPart& part = parts.at(k);
        EbookSection s;
        s.name = part.title;
        const QString raw = part.chapter ? chapterHtmlPrimary(*part.chapter) : itemHtml(*part.item);
        s.words = WordCounter::countWordsInHtml(raw);
        QString body = itemBodyXhtml(raw, sel.includeMarkers, images, imageMimes, imgCounter);
        html += mark(k + 1);
        if (part.chapter) {
            s.kind = EbookSection::Chapter;
            s.number = ++chapterNo;
            html += chapterOpeningHtml(*part.chapter, px, muted, ink);
            const QString letter = markFirstParagraph(body, sel.dropCap);
            if (!letter.isEmpty()) {
                qreal w = 0, h = 0;
                const QString url = QStringLiteral("qenna-dropcap:%1").arg(k);
                resources.append({ url, dropCapImage(letter, look.fontFamily, px, lineStep, look.ink, &w, &h) });
                // o espaço logo depois da letra some no leitor (começo de linha
                // ao lado da capitular); aqui ele sairia, então vai junto
                const QString img = QStringLiteral("<img src=\"%1\" width=\"%2\" height=\"%3\" align=\"left\"/>")
                    .arg(url, QString::number(w, 'f', 1), QString::number(h, 'f', 1));
                const QString span = QStringLiteral("<span class=\"dropcap\">%1</span>").arg(letter);
                if (body.contains(span + QLatin1Char(' '))) body.replace(span + QLatin1Char(' '), img);
                else body.replace(span, img);
            }
        } else {
            s.kind = EbookSection::Item;
            html += QStringLiteral("<h1 style=\"margin:%1 0 %2 0; text-align:center; font-size:%3; font-weight:normal; line-height:125%; color:%4;\">%5</h1>\n")
                .arg(pxs(px * 1.5 * 1.7), pxs(px * 1.5 * 1.3), pxs(px * 1.5), ink, part.title.toHtmlEscaped());
            markFirstParagraph(body, false);
        }
        html += body;
        b.sections.append(s);
    }

    auto doc = std::make_shared<QTextDocument>();
    b.doc = doc;
    doc->setDocumentMargin(0);
    QFont f(look.fontFamily);
    f.setPixelSize(qMax(6, qRound(px)));
    doc->setDefaultFont(f);
    doc->setDefaultStyleSheet(QStringLiteral(
        "p { margin: 0px 0px %1 0px; text-indent: %2; text-align: justify; line-height: %3; }\n"
        "p.first { text-indent: 0px; }\n"
        "img { margin: 0px; }\n")
        .arg(m_style.firstLineIndent ? QStringLiteral("0px") : pxs(px * 0.8),
             m_style.firstLineIndent ? pxs(px * 1.5) : QStringLiteral("0px"),
             pxs(lineStep)));
    doc->setHtml(html);
    for (const auto& r : resources) doc->addResource(QTextDocument::ImageResource, QUrl(r.first), r.second);
    for (const auto& img : images) doc->addResource(QTextDocument::ImageResource, QUrl(img.first), QImage::fromData(img.second));
    doc->setPageSize(contentPx);
    b.docPages = doc->pageCount();

    // Em que tela cada parte começa: o bloco da marca dela.
    QAbstractTextDocumentLayout* lay = doc->documentLayout();
    for (QTextBlock blk = doc->begin(); blk.isValid(); blk = blk.next()) {
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QStringList names = it.fragment().charFormat().anchorNames();
            for (const QString& n : names) {
                if (!n.startsWith(QLatin1String("qenna-s"))) continue;
                const int si = n.mid(7).toInt();
                if (si >= 0 && si < b.sections.size())
                    b.sections[si].page = int(lay->blockBoundingRect(blk).top() / contentPx.height() + 0.001);
            }
        }
    }
    return b;
}

void Exporter::renderEbookPage(QPainter& g, const EbookPreview& b, int docPage) {
    if (b.isEmpty()) return;
    const qreal H = b.contentPx.height();
    g.save();
    g.setClipRect(QRectF(QPointF(0, 0), b.contentPx), Qt::IntersectClip);
    g.translate(0, -docPage * H);
    QAbstractTextDocumentLayout::PaintContext ctx;
    ctx.clip = QRectF(0, docPage * H, b.contentPx.width(), H);
    ctx.palette.setColor(QPalette::Text, b.ink);
    b.doc->documentLayout()->draw(&g, ctx);
    g.restore();
}
