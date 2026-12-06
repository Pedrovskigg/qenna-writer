#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <functional>

class SpellChecker;

class SpellHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    SpellHighlighter(QTextDocument* doc, SpellChecker* checker, QObject* parent = nullptr);

    // Suspende a marcação (útil durante load de conteúdo grande).
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    // suspend/resume: pausa highlightBlock sem disparar rehighlight.
    // Usar em torno de operações que modificam o documento em massa;
    // chamar rehighlight() manualmente após resume() se necessário.
    void suspend() { m_suspended = true; }
    void resume()  { m_suspended = false; }

    // Só marca os blocos que o portão deixar (livro inteiro: o capítulo do
    // cursor). Sem portão, marca tudo.
    void setBlockGate(std::function<bool(const QTextBlock&)> gate) { m_gate = std::move(gate); }

    // Qenna's 100 Typist: as letras saem um pouco mais altas ou mais baixas e
    // com a tinta variando, como na máquina (o toggle "Letras tortinhas" do
    // Personalizar). Só no editor principal.
    void setTypistAware(bool on);
    // A cor do texto do editor agora (com a transparência do modo foco).
    void setTypistInk(const QColor& ink);

    // Letra capitular (DropCap): o portão diz quais blocos abrem capítulo. Sem
    // portão, nenhum. É só aparência: nada entra no documento.
    void setDropCapGate(std::function<bool(const QTextBlock&)> gate) { m_dropCapGate = std::move(gate); }

protected:
    void highlightBlock(const QString& text) override;

private:
    void applyTypist(const QString& text);
    void applyDropCap(const QString& text);
    void refreshTypist();

private:
    SpellChecker* m_checker;
    QTextCharFormat m_errorFormat;
    QRegularExpression m_wordRe;
    bool m_enabled = true;
    bool m_suspended = false;
    std::function<bool(const QTextBlock&)> m_gate;
    std::function<bool(const QTextBlock&)> m_dropCapGate;
    bool m_typistAware = false;
    bool m_typistOn = false;
    QColor m_typistInk;
    QColor m_baseInk;
};
