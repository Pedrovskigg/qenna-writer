#pragma once
// Capa rápida: a capa feita dentro do Qenna. Desde 06/12/2026 é o motor do
// antigo Mira/Qenna Cover portado pra cá (camadas de texto, símbolo, forma e
// imagem; relevo, entalhe, laser e metais; texto curvo e em pé; contorno,
// sombra e brilho; filtros da foto; modelos e estilos de título). O editor é
// o Estúdio (CoverStudio); a folha de Novo projeto só mostra o resultado.
//
// O mesmo render() desenha a prévia, a imagem que vira a capa do projeto
// (coverFull, e coverBg sem os textos) e o PNG de "Salvar como imagem": o que
// se vê é o que se grava. Tudo mora no espaço da capa do Cover (720×1080):
// posições são frações dele (0..1) e tamanhos, px nele. Vale em qualquer
// resolução.
//
// Capas antigas (v1, só textos na capa de 240×360) são convertidas na leitura.

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

class QPainter;
class QPainterPath;

namespace QuickCover {

constexpr qreal kW = 720.0;
constexpr qreal kH = 1080.0;

struct Layer {
    QString id;
    QString kind = QStringLiteral("text");    // "text" | "shape" | "image" | "ring"
    // texto: "title" | "author" (vêm dos campos do projeto) | "extra" | "symbol"
    QString role = QStringLiteral("extra");
    QString name;                             // o nome dado nas Camadas (vazio = automático)
    QString text;                             // extra e símbolo
    // Título e autor: o texto do campo com as quebras de linha que a pessoa
    // quis só na capa. Se o campo mudar por outro caminho, o layout deixa de
    // bater e a capa volta a mostrar o valor novo.
    QString layout;

    // Âncora: texto = topo-centro da caixa (gira em volta dela); forma e
    // imagem = centro.
    qreal x = 0.5, y = 0.5;
    qreal maxWidth = 0.82;                    // largura máxima do texto (fração da capa)

    // texto
    QString family;
    qreal fontSize = 56;
    bool bold = false, italic = false, underline = false, upper = false;
    bool vertical = false;                    // "em pé": uma letra embaixo da outra
    qreal lineHeight = 1.1;
    qreal letterSpacing = 0;                  // px
    int curve = 0;                            // -100 (tigela) .. 100 (arco)
    QString align = QStringLiteral("center"); // "left" | "center" | "right"

    // cor (texto e forma; na forma é o preenchimento)
    QColor color{QStringLiteral("#ffffff")};
    bool gradient = false;
    QColor color2{QStringLiteral("#d97757")};
    int gradientAngle = 0;                    // 0 = de cima pra baixo

    // acabamento: "none" | "emboss" | "engrave" | "laser" | "gold" | "silver" | "copper" | "custom"
    QString bevel = QStringLiteral("none");
    int bevelStrength = 5;                    // 1..10

    // efeitos
    QColor strokeColor{Qt::black};
    qreal strokeWidth = 0;
    QColor shadowColor{Qt::black};
    qreal shadowBlur = 0, shadowX = 0, shadowY = 0;
    QColor glowColor{Qt::white};
    qreal glowSize = 0;

    qreal opacity = 1.0;
    qreal angle = 0;                          // graus
    bool hidden = false, locked = false;

    // forma: "rect" | "circle" | "triangle" | "diamond" | "line"
    QString shape = QStringLiteral("rect");
    qreal width = 0.4, height = 0.006;        // frações da capa (largura em W, altura em H)
    bool hollow = false;                      // vazada: só o contorno
    qreal cornerRadius = 0;

    // imagem (PNG do computador, como data URL)
    QString src;
    qreal aspect = 1.0;                       // altura / largura
    bool flipX = false, flipY = false;

    // anel (CoverRings): width é o diâmetro; cor, acabamento e efeitos como os outros
    QString ring;
    qreal ringWeight = 1.0;                   // espessura (1 = a do desenho)
    int ringCount = 12;                       // folhas, raios, runas... conforme o anel
    qreal ringFade = 0;                       // some embaixo: 0..0.9 da altura
    bool ringGap = false;                     // abre espaço pro título

    bool isText() const { return kind == QLatin1String("text"); }
    bool isSymbol() const { return isText() && role == QLatin1String("symbol"); }
    bool isShape() const { return kind == QLatin1String("shape"); }
    bool isImage() const { return kind == QLatin1String("image"); }
    bool isRing() const { return kind == QLatin1String("ring"); }
    bool isProjectField() const { return role == QLatin1String("title") || role == QLatin1String("author"); }
};

struct Spec {
    // foto: nome do arquivo em theme-images; "custom" = customImage; vazio = cor
    QString image;
    QString customImage;                      // data URL (imagem do computador)
    QColor  bg{QStringLiteral("#7a1f24")};
    qreal   focusX = 0.5, focusY = 0.5, zoom = 1.0;
    // filtro da foto
    QString filter = QStringLiteral("none");
    int brightness = 100, contrast = 100, saturation = 100, temperature = 0;
    // degradê e grão: os do fundo dos temas (BackgroundOverlay)
    int     fadeType = 0;                     // Theme::BackgroundOverlayType
    QColor  fadeColor{Qt::black};
    int     fadeOpacity = 75;
    int     fadeSize = 55;
    int     grain = 0;
    int     grainSize = 2;
    // moldura
    bool    border = false;
    QColor  borderColor{QStringLiteral("#f6efe3")};
    qreal   borderWidth = 6, borderInset = 22;

    QVector<Layer> layers;                    // de baixo pra cima

    int indexOf(const QString& id) const;
    Layer* find(const QString& id);
    const Layer* find(const QString& id) const;
};

// ── camadas novas ──
QString newId(const Spec& s);
Layer textLayer(const Spec& s);
Layer symbolLayer(const Spec& s, const QString& glyph);
Layer shapeLayer(const Spec& s, const QString& shape);
Layer ringLayer(const Spec& s, const QString& key);
// Troca o anel de uma camada. Se o visual ainda é o que veio com o anel
// anterior, o novo chega com o dele; se a pessoa já mexeu, fica o dela.
void setRing(Layer& l, const QString& key);
Layer imageLayer(const Spec& s, const QString& dataUrl, qreal aspect, const QString& name);

// Capa inicial: título grande embaixo, um fio e o autor em versalete no pé.
Spec defaults(const QString& family);

QJsonObject toJson(const Spec& s);
Spec fromJson(const QJsonObject& o, const QString& fallbackFamily);

// Desenha a capa em size. withText = false tira os textos (título, autor e
// textos soltos; símbolos, formas e imagens ficam): é a textura do menu
// principal. skipId pula uma camada (o aviso de contraste mede o fundo atrás
// dela).
QImage render(const Spec& s, const QSize& size, bool withText,
              const QString& title, const QString& author,
              const QString& skipId = QString());

// Desenha uma camada num painter já no espaço da capa (720×1080). Usado nas
// prévias dos acabamentos e dos estilos.
// ringGap: onde o anel abre espaço (a caixa do título); nulo = anel inteiro.
void paintLayer(QPainter& p, const Layer& l, const QString& title, const QString& author,
                const QPainterPath* ringGap = nullptr);

// O texto que a camada mostra (título e autor resolvidos pelos campos).
QString layerText(const Layer& l, const QString& title, const QString& author);
// Caixa da camada no espaço da capa, sem a rotação.
QRectF layerBox(const Layer& l, const QString& title, const QString& author);
// Pivô da rotação (texto: a âncora no topo; forma e imagem: o centro).
QPointF pivot(const Layer& l);

// Até 8 cores tiradas da foto (as mais presentes, distintas, e os extremos).
QList<QColor> photoPalette(const Spec& s);
// Contraste (WCAG) entre a cor de um texto e o fundo atrás dele. 0 = não se aplica.
qreal contrastRatio(const Spec& s, const Layer& l, const QString& title, const QString& author);

// ── modelos (8, os do Cover) e estilos de título (12) ──
int templateCount();
QString templateName(int i);
Spec applyTemplate(const Spec& s, int i);
int styleCount();
QString styleName(int i);
void applyStyle(Layer& l, int i);

// ── listas da interface ──
struct Choice { QString key; QString label; };
QList<Choice> finishes();
QList<Choice> filters();
QList<Choice> shapes();
QString symbolGlyphs();
QStringList symbolFamilies();

// Filtro da foto aplicado a uma imagem (as miniaturas dos filtros usam).
QImage filtered(const QImage& src, const QString& type, int brightness = 100, int contrast = 100,
                int saturation = 100, int temperature = 0);
// A foto da capa no tamanho pedido, já com zoom, foco e filtro (nula = sem foto).
QImage photo(const Spec& s, const QSize& size);

// O texto numa linha só: quebras viram espaço (o valor que vai pro projeto).
QString flatLine(const QString& s);
// O que a capa mostra num título/autor: o layout com quebras, se ele ainda
// bate com o campo; senão o próprio campo.
QString shownText(const Layer& l, const QString& field);

// data URL JPEG (o formato das capas do projeto).
QString toDataUrl(const QImage& img);

// As fontes embarcadas no Qenna (livres de direitos): as únicas que a capa
// rápida oferece. main.cpp registra no início.
void setBundledFamilies(const QStringList& families);
QStringList bundledFamilies();

// Fotos dos temas (a pasta theme-images do app), em ordem.
QStringList imageNames();
// Miniatura cortada no formato da capa (cache em memória; a primeira leitura
// decodifica já reduzida, então é rápida).
QPixmap thumbnail(const QString& name, const QSize& size);

} // namespace QuickCover
