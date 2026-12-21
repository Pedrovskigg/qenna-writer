#pragma once
#include <QObject>

// Acessibilidade (issue #4, 09/12/2026): o leitor de tela (NVDA, Orca, VoiceOver) anuncia o NOME de cada
// controle. Botão só de ícone, campo com placeholder e combo sem rótulo saíam como "botão" / "texto", sem
// dizer o quê. O A11yNamer dá nome a quem não tem, com o que o app já mostra pra quem enxerga: a dica
// (tooltip, sem o atalho entre parênteses), o placeholder do campo, o texto do botão. Quem já tem nome
// próprio (setAccessibleName no código) nunca é tocado. Acompanha troca de dica e de idioma.
class A11yNamer : public QObject {
public:
    explicit A11yNamer(QObject* parent = nullptr);
    static void install();
    // Nome que o leitor de tela anunciaria se o widget não tivesse um. Vazio se não há o que usar.
    static QString derivedName(class QWidget* w);
    // Escreve num arquivo todo controle que o leitor ainda anunciaria sem nome (teste escondido
    // QENNA_A11Y_DUMP=<arquivo>; acrescenta, sem repetir).
    static void dumpUnnamed(const QString& file);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;
};

// ---------------------------------------------------------------- itens desenhados
// Grade de temas, cartões da escolha inicial, pinos do Mapa, cartões da Lousa: tudo isso é pintado num
// widget só, e o leitor de tela via um retângulo mudo. Quem pinta itens herda A11yItemSource e diz quantos
// são, o nome e onde está cada um; o leitor passa a ver uma lista de itens de verdade (com foco, seleção e
// a ação "ativar"). Chamar A11y::itemFocused quando o foco do teclado andar e A11y::itemsChanged quando a
// lista mudar.
#include <QAccessible>
#include <QRect>
#include <QString>
class QWidget;

class A11yItemSource {
public:
    virtual ~A11yItemSource() = default;
    virtual int a11yCount() const = 0;
    virtual QString a11yName(int i) const = 0;
    virtual QString a11yDescription(int) const { return {}; }
    virtual QRect a11yRect(int i) const = 0;   // nas coordenadas do widget
    virtual bool a11ySelected(int) const { return false; }
    virtual int a11yFocus() const { return -1; }
    virtual void a11yActivate(int) {}
    virtual QAccessible::Role a11yRole() const { return QAccessible::List; }
    virtual QAccessible::Role a11yItemRole(int) const { return QAccessible::ListItem; }
};

namespace A11y {
void installItemFactory();
void itemFocused(QWidget* w, int index);
void itemsChanged(QWidget* w);
// Tem um leitor de tela ligado agora? (21/12/2026, tutoriais.) No Windows pergunta ao sistema
// (SPI_GETSCREENREADER, que NVDA, Narrador e JAWS acendem); fora dele, QAccessible::isActive. O que só
// faz sentido pra quem ouve a tela (levar o foco pro balão, prender o Tab nele) passa por aqui, pra
// quem enxerga não sentir diferença. QENNA_A11Y_FORCE_SR=1 finge que tem (teste).
bool screenReaderOn();
// O leitor fala esta frase agora, sem mexer no foco (troca de passo do tutorial, "Isso. ...").
void announce(QWidget* w, const QString& text);
// QENNA_A11Y_SPEECH=<arquivo>: o que o leitor ouviria (anúncios e foco) vai pra esse arquivo (teste).
void speechLog(const QString& line);
}
