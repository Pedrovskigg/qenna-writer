#pragma once
// Letra capitular no editor (05/12/2026, saiu da geladeira: o jeito "A · Elevada").
//
// A primeira letra do primeiro parágrafo de cada capítulo cresce e sobe acima da
// linha, como em abertura de livro. É SÓ APARÊNCIA: quem desenha é o realce do
// editor (SpellHighlighter), então nada entra no documento, no arquivo salvo, no
// desfazer, na contagem de palavras nem nas posições guardadas (marcadores,
// âncoras da Timeline). A capitular de verdade, com o texto contornando a letra,
// exigiria uma peça dentro do documento e ficou de fora por isso.
//
// Vale pro app inteiro, como a abertura de capítulo e a quebra de cena.

#include <QObject>
#include <QString>

class QTextBlock;

namespace DropCap {

bool enabled();
void setEnabled(bool on);
// Altura da letra em linhas de texto (2 ou 3).
int lines();
void setLines(int n);
// A fonte da letra: qualquer uma do seletor de fontes (as do Qenna e as do
// computador). Padrão: Playfair Display, que nasceu pra ser vista grande.
QString family();
void setFamily(const QString& family);
QString defaultFamily();
// A fonte vazia que reserva o lugar da letra (resources/fonts.qrc): todas as
// letras sem desenho, subida de 1 em e descida zero. Vazia de verdade, e não
// só transparente, porque o modo foco e outras camadas repintam a cor do texto
// por cima. Fica fora das listas de fontes.
QString spacerFamily();

// Quanto a letra cresce em relação ao corpo do texto.
qreal scale();

// O pedaço que vira capitular no texto do bloco: aspas de abertura + a primeira
// letra ou algarismo. Devolve false se o parágrafo não serve (vazio, ou começa
// com travessão de diálogo, que fica feio elevado). start/length em caracteres.
bool span(const QString& text, int* start, int* length);

// Como a letra chega ao editor. O realce deixa no texto só um espaço invisível
// do tamanho da letra (pra entrelinha crescer só o que a letra pede: a letra
// de verdade dentro da linha faz a entrelinha proporcional explodir) e marca
// o primeiro caractere com estas propriedades. O SpellEditor lê a marca e
// desenha a letra por cima, na linha de base da primeira linha.
enum Property {
    MarkProperty = 0x100000 + 0xDC0, // QTextFormat::UserProperty + ...
    FontProperty,                    // QFont da letra grande
    TextProperty,                    // o que desenhar (aspas + letra)
};

class Notifier : public QObject {
    Q_OBJECT
signals:
    void changed();
};
Notifier* notifier();

} // namespace DropCap
