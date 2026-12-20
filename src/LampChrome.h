#pragma once

// A casca do app vestida pelo tema de roteiro (17/12/2026, Luz de cabeceira).
//
// O tema diz em Qenna.theme({ chrome(s) {...} }) como a casca se veste (ver
// ScriptTheme::Chrome). Quem aplica as cores é o Theme::Manager (troca os
// tokens do tema enquanto a casca está ligada); este módulo pinta o que cor
// nenhuma resolve:
//
//  look "tinta" (a página inteira): a casca é tinta na própria folha escura.
//   - barras (markBare): sem caixa; a luzinha do mouse acende os botões embaixo dele;
//   - menus e fichas (markPanel, QMenu): fundo escuro como a folha, com a folha acesa por
//     cima, e a luzinha do mouse acende o resto;
//   - gavetas (markDrawer): sem caixa, como as barras; quem acende é a arandela do lado delas.
//  Os painéis de verdade (Criador, Timeline, Lousa...) ficam de fora: com um deles
//  aberto (watchFullPanel), a casca volta ao normal até ele fechar.
//
// Pinta no começo do evento de pintura do próprio widget (filtro no app), então o
// conteúdo dele sai por cima, como tinta no papel aceso.

#include <QColor>
#include <QObject>
#include <QRect>
#include <functional>

class QPainter;
class QWidget;

namespace LampChrome {

struct Look {
    bool ink = false;     // look "tinta" ligado
    bool glass = false;   // look "vidro" ligado
    QColor lamp, paper, inkColor;
    QColor lit1, lit2, lit3, dark;   // a folha acesa: miolo, meio, borda; e a folha no escuro
    double cursorLight = 1.0;        // tamanho da luz do mouse (1 = 150 px de raio)
    QString side;                    // de que lado a lâmpada se prende na folha ("esquerda", "direita", "emcima")
    QColor litAt(double exposure) const;   // a folha com tanta luz (mesma curva da luz da página)
    // a folha no escuro: no creme, o cinza quente de sempre; numa folha escura (20/12, caderno preto,
    // kraft, azul-noite), o próprio papel na penumbra (o cinza fixo era mais claro que ela)
    static QColor darkFor(const QColor& paper);
    bool darkPaper() const { return paper.lightness() < 128; }
};
const Look& look();
inline bool ink() { return look().ink; }
inline bool glass() { return look().glass; }

// O Theme::Manager chama com o que o roteiro pediu (look vazio = desliga).
void setLook(const QString& look, const QColor& lamp, const QColor& paper, const QColor& inkColor,
             const QString& side = QString(), double cursorLight = 1.0);   // cursorLight: tamanho da luz do mouse (1 = 150 px de raio)

// Painel de verdade aberto = a casca descansa.
bool suspended();
void watchFullPanel(QWidget* w);
// Painel de verdade que, na Página inteira (tinta), NÃO faz a casca descansar: a ficha do
// personagem abre na página acesa e as barras continuam escritas na folha.
void keepInkFor(QWidget* w);
QWidget* openFullPanel();   // o painel de verdade que está aberto (diagnóstico)

// Marca um widget da casca.
void markPanel(QWidget* w);   // menus, listas, fichas: a folha acesa por cima, sem lâmpada
void markDrawer(QWidget* w);  // gavetas, Pensário, Referência: sem caixa, acesas pela arandela do lado delas
void markOwnLamp(QWidget* w);  // janela solta (a Referência): ficha escura com a arandela dela, presa embaixo do cabeçalho
void markBare(QWidget* w);    // barra sem caixa (só a luzinha do mouse)
void markSkip(QWidget* w);    // janela que não ganha fundo (a ficha: quem ganha é o cartão dentro)

void markSelf(QWidget* w);    // painel que pinta o próprio fundo (paintPanelRect); a luzinha anda nele

// Pinta o fundo de painel (escuro + lâmpada + luzinha do mouse) no retângulo do widget.
void paintPanel(QPainter& p, QWidget* w);
void paintPanelRect(QPainter& p, QWidget* w, const QRectF& r);

// A luzinha do mouse fora do editor (como no Lab): uma luz só, redonda, em coordenadas da tela.
// Acende quando o mouse está na janela, fora da zona do editor e fora de um painel; cada
// pedaço do app que ela atravessa pinta a parte que cai nele: as barras (por baixo dos ícones)
// e as superfícies (a frente da folha e o fundo, por cima do que já pintaram).
void addLightSurface(QWidget* w, int layer);   // camada: 0 o fundo, 2 a frente da folha (as barras são 1)
// A zona do editor, em coordenadas da tela (a coluna do texto e a folha em volta dela, até perto
// das barras): ali a luz do mouse não acende. A MainWindow calcula na hora (a folha anda).
void setEditorZone(std::function<QRect()> fn);
void paintCursorLight(QPainter& p, QWidget* w);

// As arandelas (19/12/2026, ideia do Pe): uma lâmpada fixa no alto de cada lado da janela, presa
// embaixo da barra de cima. Acende quando o mouse vai praquele lado ou quando tem gaveta aberta ali,
// e ilumina o lado inteiro (forte embaixo dela, caindo até o pé) até a beira da página. As gavetas
// ficam sem caixa: a luz delas é a da arandela. Cada pedaço do app pinta a parte da luz que cai nele,
// como a luzinha do mouse (as barras, a frente da folha e o fundo).
void paintSconces(QPainter& p, QWidget* w);
void paintSconceFixtures(QPainter& p, QWidget* w);
void paintDrawerSheet(QPainter& p, QWidget* w);      // gaveta solta ou por cima do texto: a folha + a luz, pintadas por ela
void setTextColumn(std::function<QRect()> fn);
// A folha onde a luz da página não chega (vem do tema, pela Sombra). As gavetas pintam ela de fundo e
// por cima só a arandela: assim a luz da página não atravessa a gaveta e os dois lados ficam iguais (19/12).
void setSheet(const QColor& c);       // a coluna do texto (em coordenadas globais)   // as duas arandelas em si (só a frente da folha pinta)

class Notifier : public QObject {
    Q_OBJECT
public:
    static Notifier* instance();
signals:
    void suspendedChanged();
private:
    Notifier() = default;
};

} // namespace LampChrome
