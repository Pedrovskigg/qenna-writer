#include "SpellHighlighter.h"

#include "DropCap.h"
#include "SpellChecker.h"
#include "Theme.h"
#include "ScriptTheme.h"
#include "Typist.h"

#include <QColor>
#include <QFontMetricsF>
#include <QRegularExpressionMatchIterator>
#include <QTextBlock>
#include <QTextLayout>
#include <QTextDocument>
#include <QVarLengthArray>

#include <cmath>

SpellHighlighter::SpellHighlighter(QTextDocument* doc, SpellChecker* checker, QObject* parent)
    : QSyntaxHighlighter(doc)
    , m_checker(checker)
    , m_wordRe(QStringLiteral(R"(\b[\p{L}][\p{L}\p{M}'’\-]*[\p{L}\p{M}]|\b[\p{L}]\b)"),
               QRegularExpression::UseUnicodePropertiesOption)
{
    Q_UNUSED(parent);

    m_errorFormat.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
    m_errorFormat.setUnderlineColor(QColor(QStringLiteral("#e85a4f")));

    if (m_checker) {
        connect(m_checker, &SpellChecker::changed, this, [this]() { rehighlight(); });
    }
}

void SpellHighlighter::setTypistAware(bool on)
{
    if (m_typistAware == on) return;
    m_typistAware = on;
    if (on) {
        connect(Typist::Notifier::instance(), &Typist::Notifier::lookChanged, this, &SpellHighlighter::refreshTypist);
        connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::jitterChanged, this, &SpellHighlighter::refreshTypist);
        connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &SpellHighlighter::refreshTypist);
    } else {
        disconnect(Typist::Notifier::instance(), nullptr, this, nullptr);
        disconnect(ScriptTheme::Notifier::instance(), nullptr, this, nullptr);
        disconnect(Theme::Manager::instance(), nullptr, this, nullptr);
    }
    refreshTypist();
}

void SpellHighlighter::setTypistInk(const QColor& ink)
{
    m_baseInk = ink;
    refreshTypist();
}

// Liga/desliga (ou a tinta mudou com a cor da folha): refaz as letras.
void SpellHighlighter::refreshTypist()
{
    // o Penina Typist ou um tema de roteiro que pediu (Qenna.editor.jitter)
    const bool on = m_typistAware && (Typist::jitterActive() || ScriptTheme::jitterActive());
    const QColor ink = !on ? QColor() : m_baseInk.isValid() ? m_baseInk : QColor(Theme::editorTextColor());
    if (on == m_typistOn && ink == m_typistInk) return;
    m_typistOn = on;
    m_typistInk = ink;
    rehighlight();
}

void SpellHighlighter::applyTypist(const QString& text)
{
    if (!m_typistOn || text.isEmpty()) return;
    // A tinta varia só onde o texto está na cor do tema (o app grava essa cor
    // no texto todo); cor escolhida pela pessoa e marca-texto ficam como estão.
    QVarLengthArray<bool, 256> own(text.size());
    std::fill(own.begin(), own.end(), false);
    const QTextBlock blk = currentBlock();
    const QRgb inkRgb = m_typistInk.rgb();
    for (auto fi = blk.begin(); !fi.atEnd(); ++fi) {
        const QTextFragment frag = fi.fragment();
        if (!frag.isValid()) continue;
        const QTextCharFormat cf = frag.charFormat();
        const bool themed = !cf.hasProperty(QTextFormat::ForegroundBrush)
                            || (cf.foreground().style() == Qt::SolidPattern && cf.foreground().color().rgb() == inkRgb);
        const bool marked = cf.background().style() != Qt::NoBrush && cf.background().color().alpha() > 0;
        if (themed && !marked) continue;
        const int a = qMax(0, frag.position() - blk.position()), b = qMin(int(text.size()), a + frag.length());
        for (int i = a; i < b; ++i) own[i] = true;
    }
    auto hash = [](double n) {
        const double h = std::sin(n * 12.9898 + 4.1) * 43758.5453;
        return h - std::floor(h);
    };
    // Como no Lab: a altura e a tinta de cada letra vêm da posição na linha e
    // da letra (a mesma letra no mesmo lugar sai sempre igual; editar um
    // parágrafo não mexe nos outros).
    ushort prev = 0;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch.isSpace()) { prev = ch.unicode(); continue; }
        const double a = hash(i * 3.1 + ch.unicode()), b = hash(i * 7.7 + 1 + prev * 0.37);
        QTextCharFormat f = format(i);
        f.setVerticalAlignment(QTextCharFormat::AlignBaseline);
        f.setBaselineOffset((b - 0.5) * 5.0);
        if (!own[i] && !f.hasProperty(QTextFormat::ForegroundBrush)) {
            QColor c = m_typistInk;
            c.setAlphaF(m_typistInk.alphaF() * (0.72 + a * 0.28));
            f.setForeground(c);
        }
        setFormat(i, 1, f);
        prev = ch.unicode();
    }
}

void SpellHighlighter::setEnabled(bool enabled)
{
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    rehighlight();
}

void SpellHighlighter::highlightBlock(const QString& text)
{
    // Contraste em markers: fragmentos com background → foreground calculado por luminância.
    // Roda sempre (mesmo suspenso) porque é visual e barato.
    const QTextBlock blk = currentBlock();
    for (auto fi = blk.begin(); !fi.atEnd(); ++fi) {
        const QTextFragment frag = fi.fragment();
        if (!frag.isValid()) continue;
        const QBrush bg = frag.charFormat().background();
        if (bg.style() == Qt::NoBrush || bg.color().alpha() == 0) continue;
        const QColor c = bg.color();
        const double lum = 0.299 * c.redF() + 0.587 * c.greenF() + 0.114 * c.blueF();
        QTextCharFormat fmt;
        fmt.setForeground(lum > 0.5 ? QColor(Qt::black) : QColor(Qt::white));
        setFormat(frag.position() - blk.position(), frag.length(), fmt);
    }

    if (m_suspended) { applyHidden(text); return; }
    if (m_enabled && m_checker && m_checker->isEnabled() && !text.isEmpty() && (!m_gate || m_gate(blk))) {
        auto it = m_wordRe.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            const QString word = match.captured(0);
            if (word.isEmpty()) continue;
            if (!m_checker->isCorrect(word)) {
                setFormat(match.capturedStart(), match.capturedLength(), m_errorFormat);
            }
        }
    }
    // Por último: as letras da máquina se juntam ao que já foi marcado.
    applyTypist(text);
    applyDropCap(text);
    applyHidden(text);
}

QFont SpellHighlighter::tailFont(const QFont& body)
{
    QFont f(QStringLiteral("Inter"));
    if (body.pixelSize() > 0) f.setPixelSize(qMax(8, qRound(body.pixelSize() * 0.72)));
    else f.setPointSizeF(qMax<qreal>(6.5, body.pointSizeF() * 0.72));
    f.setWeight(QFont::DemiBold);
    return f;
}

qreal SpellHighlighter::tailRoom(const QFont& body, const QString& label)
{
    const QFontMetricsF fm(tailFont(body));
    return fm.horizontalAdvance(label) + fm.height() * 1.1 + 6;   // borda + respiro dos dois lados
}

// Trecho escondido: as letras vão pra fonte vazia e encolhem até não ocupar
// nada; o primeiro caractere guarda o lugar do "[...]" (o mesmo truque da
// capitular). Vem por último pra passar por cima do corretor, da máquina e da letra grande.
void SpellHighlighter::applyHidden(const QString& text)
{
    if (!m_hiddenGate) return;
    const QTextBlock blk = currentBlock();
    const QVector<HiddenSpan> spans = m_hiddenGate(blk);
    if (spans.isEmpty()) return;
    const int n = text.size();
    for (const HiddenSpan& sp : spans) {
        const int a = qBound(0, sp.start, n), b = qBound(0, sp.start + sp.length, n);
        if (b <= a) continue;
        if (!sp.tail.isEmpty()) {
            // Selo depois do caractere: só o espaçamento dele cresce.
            QFont body = document()->defaultFont();
            for (auto fi = blk.begin(); !fi.atEnd(); ++fi) {
                const QTextFragment frag = fi.fragment();
                if (!frag.isValid()) continue;
                const int fa = frag.position() - blk.position();
                if (a >= fa && a < fa + frag.length()) { body = frag.charFormat().font().resolve(body); break; }
            }
            QTextCharFormat f = format(a);
            f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
            f.setFontLetterSpacing(body.letterSpacingType() == QFont::AbsoluteSpacing ? body.letterSpacing() + tailRoom(body, sp.tail)
                                                                                       : tailRoom(body, sp.tail));
            f.setProperty(TailMarkProperty, sp.tail);
            setFormat(a, 1, f);
            continue;
        }
        // O corpo onde o trecho começa (formato do pedaço, senão o do documento).
        QFont body = document()->defaultFont();
        for (auto fi = blk.begin(); !fi.atEnd(); ++fi) {
            const QTextFragment frag = fi.fragment();
            if (!frag.isValid()) continue;
            const int fa = frag.position() - blk.position();
            if (a >= fa && a < fa + frag.length()) { body = frag.charFormat().font().resolve(body); break; }
        }
        const bool px = body.pixelSize() > 0;
        QFont holder = body;
        holder.setFamilies(QStringList{ DropCap::spacerFamily() });
        QFont tiny = holder;
        if (px) tiny.setPixelSize(1); else tiny.setPointSizeF(1.0);
        const QFontMetricsF holderFm(holder), tinyFm(tiny);
        const qreal room = QFontMetricsF(body).horizontalAdvance(hiddenLabel()) + QFontMetricsF(body).height() * 0.3;
        for (int i = a; i < b; ++i) {
            const QString ch = text.mid(i, 1);
            const bool head = sp.head && i == a;
            QTextCharFormat f;
            f.setVerticalAlignment(QTextCharFormat::AlignBaseline);
            f.setBaselineOffset(0);
            f.setFontFamilies(holder.families());
            f.setForeground(Qt::transparent);
            f.setUnderlineStyle(QTextCharFormat::NoUnderline);
            f.setFontUnderline(false);
            f.setProperty(DropCap::MarkProperty, false);
            f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
            if (head) {
                // Do tamanho do corpo, pra linha não encolher: o vão é o do [...].
                if (px) f.setProperty(QTextFormat::FontPixelSize, holder.pixelSize());
                else f.setFontPointSize(holder.pointSizeF());
                f.setFontLetterSpacing(room - holderFm.horizontalAdvance(ch));
                f.setProperty(HiddenMarkProperty, true);
            } else {
                if (px) f.setProperty(QTextFormat::FontPixelSize, 1);
                else f.setFontPointSize(1.0);
                f.setFontLetterSpacing(-tinyFm.horizontalAdvance(ch));
            }
            setFormat(i, 1, f);
        }
    }
}

// A primeira letra do capítulo cresce e sobe acima da linha (DropCap, "Elevada").
// Na máquina de escrever não tem letra grande: lá fica desligada.
void SpellHighlighter::applyDropCap(const QString& text)
{
    if (m_typistOn || !m_dropCapGate || !DropCap::enabled()) return;
    const QTextBlock blk = currentBlock();
    if (!m_dropCapGate(blk)) return;
    int start = 0, length = 0;
    if (!DropCap::span(text, &start, &length)) return;

    // O tamanho do corpo onde a letra está (formato do trecho, senão o do documento).
    QFont body = document()->defaultFont();
    for (auto fi = blk.begin(); !fi.atEnd(); ++fi) {
        const QTextFragment frag = fi.fragment();
        if (!frag.isValid()) continue;
        const int a = frag.position() - blk.position();
        if (start >= a && start < a + frag.length()) {
            body = frag.charFormat().font().resolve(body);
            break;
        }
    }
    const qreal k = DropCap::scale();
    const bool px = body.pixelSize() > 0;
    const auto sized = [&](QFont f, qreal factor) {
        if (px) f.setPixelSize(qMax(1, qRound(body.pixelSize() * factor)));
        else f.setPointSizeF(body.pointSizeF() * factor);
        return f;
    };
    QFont big = sized(body, k);
    big.setFamilies(QStringList{ DropCap::family() });
    const QString capText = text.mid(start, length);
    const QFontMetricsF bodyFm(body), bigFm(big);

    // Quanto a letra sobe acima do texto normal. A entrelinha proporcional
    // multiplica a linha inteira, então a reserva é dividida por ela: a linha
    // cresce no total o mesmo tanto que a letra pede (como no navegador), e a
    // letra pode passar um pouco do topo da linha.
    const qreal glyphTop = -bigFm.tightBoundingRect(capText).top();
    const qreal rise = qMax<qreal>(0, glyphTop - bodyFm.ascent());
    const QTextBlockFormat bf = blk.blockFormat();
    const qreal spacing = bf.lineHeightType() == QTextBlockFormat::ProportionalHeight && bf.lineHeight() > 100
        ? bf.lineHeight() / 100.0 : 1.0;
    // ...mas só até onde há espaço vazio acima: no começo do documento o que
    // passasse da margem seria cortado; depois de outro parágrafo (a abertura
    // de capítulo no livro), a letra não pode encostar no texto de cima.
    // (O Qt ignora a margem de cima do primeiro parágrafo e, entre dois
    // parágrafos, usa só a maior das duas margens.)
    qreal room = 0;
    const QTextBlock above = blk.previous();
    if (!above.isValid()) {
        room = document()->documentMargin();
    } else {
        const QTextBlockFormat af = above.blockFormat();
        room = qMax(bf.topMargin(), af.bottomMargin());
        const QTextLayout* al = above.layout();
        if (al && al->lineCount() > 0 && af.lineHeightType() == QTextBlockFormat::ProportionalHeight
            && af.lineHeight() > 100)
            room += al->lineAt(al->lineCount() - 1).height() * (af.lineHeight() / 100.0 - 1);
    }
    room = qMax<qreal>(0, room - 3);
    const qreal reserve = qMax(rise / spacing, rise - room);

    // A reserva é o próprio caractere numa fonte vazia (DropCap::spacerFamily),
    // que não desce abaixo da linha de base: assim só o alto da linha cresce.
    QFont holder = body;
    holder.setFamilies(QStringList{ DropCap::spacerFamily() });
    const qreal holderAscent = QFontMetricsF(holder).ascent();
    const qreal holderFactor = holderAscent > 0 ? qMax<qreal>(1, (bodyFm.ascent() + reserve) / holderAscent) : 1;
    holder = sized(holder, holderFactor);
    const QFontMetricsF holderFm(holder);
    const qreal gap = bigFm.height() * 0.03;

    for (int i = start; i < start + length; ++i) {
        const QString ch = text.mid(i, 1);
        QTextCharFormat f = format(i);
        f.setVerticalAlignment(QTextCharFormat::AlignBaseline);
        f.setBaselineOffset(0);
        f.setFontFamilies(holder.families());
        if (px) f.setProperty(QTextFormat::FontPixelSize, holder.pixelSize());
        else f.setFontPointSize(holder.pointSizeF());
        // O espaço que o caractere ocupa vira o da letra grande.
        const qreal advance = bigFm.horizontalAdvance(ch) + (i == start + length - 1 ? gap : 0);
        f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        f.setFontLetterSpacing(advance - holderFm.horizontalAdvance(ch));
        f.setForeground(Qt::transparent);
        if (i == start) {
            f.setProperty(DropCap::MarkProperty, true);
            f.setProperty(DropCap::FontProperty, big);
            f.setProperty(DropCap::TextProperty, capText);
        }
        setFormat(i, 1, f);
    }
}
