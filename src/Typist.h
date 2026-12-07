#pragma once

#include <QColor>
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVector>

#include <memory>

class QPainter;
class QPainterPath;
namespace AnimBg { class Layer; }

// Qenna's 100 Typist (05/12/2026): o Theme Especial nº 1, homenagem aos
// primeiros 100 downloads (a 2.8 foi a primeira a passar de 100). Uma máquina
// de escrever de verdade na frente da folha, datilografando o que se escreve:
// a folha anda pro lado a cada letra e sobe a cada linha, as hastes batem, os
// carretéis giram, a campainha toca no fim da linha e a alavanca volta o carro.
// Aprovado no Lab CJUJsihyzAvy8duRTK9tG5 (concepts/first-hundred), de onde o
// desenho foi portado: um motor 3D pequeno (perspectiva com a câmera de quem
// está sentado, luz da luminária à esquerda) em vez de arte pronta, pra cor da
// máquina e o tamanho da folha poderem mudar.
//
// Quem pinta o quê:
//  - a mesa, a parede, a janela e o café moram no fundo do app (uma cena do
//    AnimBackground, "typist"), atrás da folha;
//  - a máquina e o carro moram no TypistOverlay, na frente da folha.
// Os dois usam a mesma câmera (Rig), medida pelo overlay a partir da folha.
namespace Typist {

inline const QString kThemeId = QStringLiteral("typist-100");
inline const QString kScene = QStringLiteral("typist");

// ---------------------------------------------------------------- Personalizar
struct Look {
    QString machine = QStringLiteral("#2e2e32");   // cor do esmalte (Grafite)
    QString paper = QStringLiteral("#f3ecdc");     // cor da folha
    QString desk = QStringLiteral("leather");      // id de deskPresets() ou #rrggbb (mesa pintada)
    QString window = QStringLiteral("rain");       // none | night | rain | day
    QString wall = QStringLiteral("plaster");      // plaster | green | panel | brick (07/12: parede com material)
    QString frame = QStringLiteral("wood");        // caixilho da janela: wood | paint
    bool jitter = true;                            // letras tortinhas (datilografia realista)
    bool sound = true;
    int volume = 70;                               // 0..100
    QString mode = QStringLiteral("head");         // quem anda: paper | machine | head (só a fita; o padrão, escolha do Pe)
    int idle = 3;                                  // abaixar a máquina na pausa: 0 (nunca), 3, 6 s
    bool operator==(const Look& o) const;
    bool operator!=(const Look& o) const { return !(*this == o); }
};
Look look();
void setLook(const Look& l);
void resetLook();
QString lookKey();                 // muda sempre que o desenho muda (cache das miniaturas)

struct Preset { QString id; QString name; QString color; };
QList<Preset> machinePresets();    // nome traduzido, cor #rrggbb
QList<Preset> paperPresets();
QList<Preset> deskPresets();       // color = a amostra
QString presetName(const QList<Preset>& list, const QString& idOrColor);

// O tema do Typist está em uso?
bool active();
// Letras tortinhas ligadas agora (tema em uso + Personalizar).
bool jitterActive();
// Tinta da folha: escura no papel claro, clara no escuro.
QColor inkFor(const QColor& paper);

class Notifier : public QObject {
    Q_OBJECT
public:
    static Notifier* instance();
signals:
    void lookChanged();            // Personalizar mudou
    void rigChanged();             // a câmera (folha, janela) mudou: a mesa redesenha
private:
    Notifier() = default;
};

// ---------------------------------------------------------------- câmera
// Unidades do mundo em mm: x pra direita, y pra cima, z pra longe. O ponto de
// batida das letras fica em (0, 110, -4) e cai na tela em (cx, py).
struct Rig {
    bool valid = false;
    double winW = 0, winH = 0;     // tamanho da janela (coordenadas da mesa)
    double cx = 0, py = 0, K = 2.3; // centro, linha de batida e px/mm no ponto de batida
    double pageW = 700;            // largura da folha em px
    double pad = 40;               // margem do texto dentro da folha
    double cw = 9;                 // largura média de uma letra
    int cols = 60;                 // colunas da régua
    double sc = 1;                 // escala da máquina (1 = 1000 px de largura)
    QPointF pr(double x, double y, double z) const;
    double depth(double x, double y, double z) const;
    double ppx(double x, double y, double z) const;   // px por mm naquele ponto
    double slotY() const;          // onde a folha some dentro da máquina
    double bottom() const;         // o pé da máquina na tela
};
// Monta a câmera: área disponível (a janela inteira, nas coordenadas da mesa),
// o centro da folha parada e a linha de baixo da área de escrita.
Rig makeRig(double winW, double winH, double pageCx, double pageW, double areaBottom, double areaH,
            double pad, double cw);
void setLiveRig(const Rig& r);
const Rig& liveRig();

// ---------------------------------------------------------------- máquina
// O que se mexe a cada quadro.
struct Dyn {
    QVector<QString> down;         // teclas afundadas (códigos do teclado do Lab: "KeyA", "Space"...)
    int bar = -1;                  // haste batendo
    double barT = 0;               // 0..1 da batida
    double vib = 0;                // 0..1 do vibrador subindo
    double spin = 0;               // giro dos carretéis (graus)
    double lever = 0;              // 0..1 da alavanca puxada
    double tag = 0;                // ângulo da etiqueta (graus)
    double headX = 0;              // modo "Só a cabeça": onde a cabeça (fita, guia) está, em mm
    bool skipHead = false;         // não pinta a cabeça (a foto parada do modo "Só a cabeça")
};

class Machine {
public:
    Machine();
    ~Machine();
    // Refaz a geometria e os caches pra essa câmera e essa cor.
    // movingHead = modo "Só a cabeça": a fita, a guia e os postes saem do corpo
    // e andam por cima dele (paintHead).
    void setup(const Rig& rig, const QColor& enamel, double dpr, bool movingHead = false);
    bool ready() const;
    const Rig& rig() const;
    // O corpo (tudo que não se mexe) e o que se mexe por cima.
    void paintBody(QPainter& p) const;
    void paintMoving(QPainter& p, const Dyn& d) const;
    // Só a cabeça andante (fita, vibrador, guia), já em dy.headX.
    void paintHead(QPainter& p, const Dyn& d) const;
    // O carro: rolo, botões, trilho, régua e a alavanca com a etiqueta.
    // clipOut = a folha (o rolo passa por trás dela).
    void paintCarriage(QPainter& p, const Dyn& d, const QRectF& clipOut) const;
    // Silhueta da máquina (clique nela não vai pro texto) e as teclas.
    QPainterPath silhouette() const;
    QRectF bounds() const;                           // o corpo com a sombra
    QString keyAt(const QPointF& pt) const;          // código da tecla ou vazio
    QRectF leverRect() const;                        // a alavanca + etiqueta (já na posição parada)
    int barFor(const QString& code) const;
    static QString codeForChar(QChar ch);
    static QString codeForKey(int qtKey, const QString& text);
    // O que a tecla escreve quando clicada na tela (minúscula; vazio = não escreve).
    static QString textForCode(const QString& code);
private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

// ---------------------------------------------------------------- mesa
// A mesa (tampo, parede, janela, café): o fundo do tema. time = segundos
// (vapor e chuva na janela).
void paintDesk(QPainter& p, const Rig& rig, const Look& l, double time, bool preview);
// Camada do AnimBackground que pinta a mesa ("typist").
std::unique_ptr<AnimBg::Layer> makeDeskLayer();
// Prévias do painel de Temas: a máquina por cima da folha da miniatura.
// sheet = a folha desenhada, em coordenadas do pintor.
void paintPreviewMachine(QPainter& p, const QRectF& area, const QRectF& sheet);

} // namespace Typist
