#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>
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

    // Penina Typist: as letras saem um pouco mais altas ou mais baixas e
    // com a tinta variando, como na máquina (o toggle "Letras tortinhas" do
    // Personalizar). Só no editor principal.
    void setTypistAware(bool on);
    // A cor do texto do editor agora (com a transparência do modo foco).
    void setTypistInk(const QColor& ink);

    // Letra capitular (DropCap): o portão diz quais blocos abrem capítulo. Sem
    // portão, nenhum. É só aparência: nada entra no documento.
    void setDropCapGate(std::function<bool(const QTextBlock&)> gate) { m_dropCapGate = std::move(gate); }

    // Trecho escondido (Trechos, "Ler a cena sem este trecho", 24/12): as letras
    // ficam no documento, mas somem da tela. O primeiro caractere vira um vão do
    // tamanho de "[...]" marcado com HiddenMarkProperty, e quem desenha o [...]
    // por cima é a MainWindow. Só aparência, como a capitular: nada entra no
    // arquivo, no desfazer nem na contagem.
    // tail preenchido = não esconde: abre, depois do caractere em start, um vão do
    // tamanho do selo (o "2/3" das versões da Reescrita), marcado com TailMarkProperty.
    struct HiddenSpan { int start = 0; int length = 0; bool head = false; QString tail; };
    void setHiddenGate(std::function<QVector<HiddenSpan>(const QTextBlock&)> gate) { m_hiddenGate = std::move(gate); }
    static constexpr int HiddenMarkProperty = 0x100000 + 0xB2;   // QTextFormat::UserProperty + 0xB2
    static constexpr int TailMarkProperty = 0x100000 + 0xB3;     // o texto do selo
    // Largura do vão do selo pra um corpo de texto (quem desenha usa a mesma conta).
    static qreal tailRoom(const QFont& body, const QString& label);
    static QFont tailFont(const QFont& body);
    static QString hiddenLabel() { return QStringLiteral("[...]"); }

protected:
    void highlightBlock(const QString& text) override;

private:
    void applyTypist(const QString& text);
    void applyDropCap(const QString& text);
    void applyHidden(const QString& text);
    void refreshTypist();

private:
    SpellChecker* m_checker;
    QTextCharFormat m_errorFormat;
    QRegularExpression m_wordRe;
    bool m_enabled = true;
    bool m_suspended = false;
    std::function<bool(const QTextBlock&)> m_gate;
    std::function<bool(const QTextBlock&)> m_dropCapGate;
    std::function<QVector<HiddenSpan>(const QTextBlock&)> m_hiddenGate;
    bool m_typistAware = false;
    bool m_typistOn = false;
    QColor m_typistInk;
    QColor m_baseInk;
};
