#include "SpellHighlighter.h"

#include "SpellChecker.h"
#include "Theme.h"
#include "Typist.h"

#include <QColor>
#include <QRegularExpressionMatchIterator>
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
        connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &SpellHighlighter::refreshTypist);
    } else {
        disconnect(Typist::Notifier::instance(), nullptr, this, nullptr);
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
    const bool on = m_typistAware && Typist::jitterActive();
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

    if (m_suspended) return;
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
}
