#pragma once

// Temas de roteiro (15/12/2026): o "pincel" que o roteiro do tema usa. Fala a
// mesma língua do Canvas 2D do navegador (fillStyle, beginPath, arc, drawImage,
// createLinearGradient...), que é a língua dos Labs: um tema pensado num Lab
// passa pro app com pouca tradução. Por baixo é o QPainter do Qenna.
//
// O que fica de fora (por ora): sombras (shadowBlur é aceito e ignorado) e
// padrões (createPattern). filter só entende "blur(Npx)" (e "none"); pixels
// crus (createImageData/getImageData/putImageData) só nas telas do roteiro.

#include <QBrush>
#include <QFont>
#include <QImage>
#include <QJSValue>
#include <QObject>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QTransform>
#include <QVector>

#include <cmath>
#include <functional>
#include <memory>

class QJSEngine;

namespace ScriptTheme {

// Uma imagem do pacote do tema (Qenna.image("arte/mesa.png")).
class ScriptImage : public QObject {
    Q_OBJECT
    Q_PROPERTY(int width READ width CONSTANT)
    Q_PROPERTY(int height READ height CONSTANT)
public:
    explicit ScriptImage(const QImage& img, QObject* parent = nullptr) : QObject(parent), m_img(img) {}
    int width() const { return m_img.width(); }
    int height() const { return m_img.height(); }
    const QImage& image() const { return m_img; }
private:
    QImage m_img;
};

class ScriptContext;

// Uma tela fora da tela (Qenna.canvas(w, h)): desenha uma vez, usa muitas
// (o corpo da máquina parado, uma cidade ao fundo...).
class ScriptSurface : public QObject {
    Q_OBJECT
    Q_PROPERTY(int width READ width CONSTANT)
    Q_PROPERTY(int height READ height CONSTANT)
public:
    ScriptSurface(QJSEngine* engine, int w, int h, QObject* parent = nullptr);
    ~ScriptSurface() override;
    int width() const { return m_img.width(); }
    int height() const { return m_img.height(); }
    Q_INVOKABLE QJSValue getContext(const QString& kind = QStringLiteral("2d"));
    // A imagem pronta pra ser desenhada (fecha o pincel aberto nela).
    const QImage& image();
    QImage* target() { return &m_img; }
private:
    QJSEngine* m_engine;
    QImage m_img;
    ScriptContext* m_ctx = nullptr;
};

class ScriptGradient : public QObject {
    Q_OBJECT
public:
    explicit ScriptGradient(const QGradient& g, QObject* parent = nullptr);
    Q_INVOKABLE void addColorStop(double offset, const QString& color);
    const QGradient& gradient() const { return m_g; }
private:
    QGradient m_g;
};

// O contexto 2D. Pinta num QPainter de fora (a mesa, a frente da folha) ou
// numa ScriptSurface.
class ScriptContext : public QObject {
    Q_OBJECT
    Q_PROPERTY(QJSValue fillStyle READ fillStyle WRITE setFillStyle)
    Q_PROPERTY(QJSValue strokeStyle READ strokeStyle WRITE setStrokeStyle)
    Q_PROPERTY(double lineWidth READ lineWidth WRITE setLineWidth)
    Q_PROPERTY(QString lineCap READ lineCap WRITE setLineCap)
    Q_PROPERTY(QString lineJoin READ lineJoin WRITE setLineJoin)
    Q_PROPERTY(double miterLimit READ miterLimit WRITE setMiterLimit)
    Q_PROPERTY(double lineDashOffset READ lineDashOffset WRITE setLineDashOffset)
    Q_PROPERTY(double globalAlpha READ globalAlpha WRITE setGlobalAlpha)
    Q_PROPERTY(QString globalCompositeOperation READ compositeOp WRITE setCompositeOp)
    Q_PROPERTY(QString font READ font WRITE setFont)
    Q_PROPERTY(QString textAlign READ textAlign WRITE setTextAlign)
    Q_PROPERTY(QString textBaseline READ textBaseline WRITE setTextBaseline)
    Q_PROPERTY(bool imageSmoothingEnabled READ smoothing WRITE setSmoothing)
    // aceitas e ignoradas (por ora)
    Q_PROPERTY(double shadowBlur MEMBER m_ignoredD)
    Q_PROPERTY(QString shadowColor MEMBER m_ignoredS)
    Q_PROPERTY(double shadowOffsetX MEMBER m_ignoredD)
    Q_PROPERTY(double shadowOffsetY MEMBER m_ignoredD)
    Q_PROPERTY(QString filter READ filter WRITE setFilter)
    Q_PROPERTY(QString letterSpacing READ letterSpacing WRITE setLetterSpacing)
    Q_PROPERTY(QJSValue canvas READ canvas)
public:
    explicit ScriptContext(QJSEngine* engine, QObject* parent = nullptr);
    ~ScriptContext() override;

    // Pinta num QPainter de fora durante uma chamada do roteiro. A transformação
    // que ele já tem vira a "base" (setTransform é relativo a ela).
    void bind(QPainter* p);
    void unbind();
    // Pinta numa imagem própria (a ScriptSurface que é dona deste contexto).
    void bindImage(QImage* img);
    void finishImage();   // fecha o pincel da imagem

    // ---- estado ----
    QJSValue fillStyle() const { return m_st.fillValue; }
    void setFillStyle(const QJSValue& v);
    QJSValue strokeStyle() const { return m_st.strokeValue; }
    void setStrokeStyle(const QJSValue& v);
    double lineWidth() const { return m_st.lineWidth; }
    void setLineWidth(double w) { if (w > 0 && std::isfinite(w)) m_st.lineWidth = w; }
    QString lineCap() const;
    void setLineCap(const QString& c);
    QString lineJoin() const;
    void setLineJoin(const QString& j);
    double miterLimit() const { return m_st.miter; }
    void setMiterLimit(double m) { if (m > 0) m_st.miter = m; }
    double lineDashOffset() const { return m_st.dashOffset; }
    void setLineDashOffset(double o) { m_st.dashOffset = o; }
    double globalAlpha() const { return m_st.alpha; }
    void setGlobalAlpha(double a) { if (a >= 0 && a <= 1) m_st.alpha = a; }
    QString compositeOp() const { return m_st.compName; }
    void setCompositeOp(const QString& op);
    QString font() const { return m_st.fontName; }
    void setFont(const QString& css);
    QString textAlign() const { return m_st.align; }
    void setTextAlign(const QString& a) { m_st.align = a; }
    QString textBaseline() const { return m_st.baseline; }
    void setTextBaseline(const QString& b) { m_st.baseline = b; }
    bool smoothing() const { return m_st.smooth; }
    void setSmoothing(bool on) { m_st.smooth = on; }
    QString filter() const { return m_st.filterName; }
    void setFilter(const QString& f);
    QString letterSpacing() const { return m_st.spacingName; }
    void setLetterSpacing(const QString& s);
    QJSValue canvas() const;

    // ---- chamadas ----
    Q_INVOKABLE void save();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void translate(double x, double y);
    Q_INVOKABLE void rotate(double a);
    Q_INVOKABLE void scale(double x, double y);
    Q_INVOKABLE void transform(double a, double b, double c, double d, double e, double f);
    Q_INVOKABLE void setTransform(double a, double b, double c, double d, double e, double f);
    Q_INVOKABLE void resetTransform();

    Q_INVOKABLE void beginPath();
    Q_INVOKABLE void closePath();
    Q_INVOKABLE void moveTo(double x, double y);
    Q_INVOKABLE void lineTo(double x, double y);
    Q_INVOKABLE void quadraticCurveTo(double cx, double cy, double x, double y);
    Q_INVOKABLE void bezierCurveTo(double c1x, double c1y, double c2x, double c2y, double x, double y);
    Q_INVOKABLE void arc(double x, double y, double r, double a0, double a1, bool ccw = false);
    Q_INVOKABLE void ellipse(double x, double y, double rx, double ry, double rot, double a0, double a1, bool ccw = false);
    Q_INVOKABLE void rect(double x, double y, double w, double h);
    Q_INVOKABLE void roundRect(double x, double y, double w, double h, double r = 0);
    Q_INVOKABLE void fill(const QString& rule = QString());
    Q_INVOKABLE void stroke();
    Q_INVOKABLE void clip(const QString& rule = QString());
    Q_INVOKABLE bool isPointInPath(double x, double y);

    Q_INVOKABLE void fillRect(double x, double y, double w, double h);
    Q_INVOKABLE void strokeRect(double x, double y, double w, double h);
    Q_INVOKABLE void clearRect(double x, double y, double w, double h);
    Q_INVOKABLE void fillText(const QString& text, double x, double y);
    Q_INVOKABLE void strokeText(const QString& text, double x, double y);
    Q_INVOKABLE QJSValue measureText(const QString& text);
    Q_INVOKABLE void setLineDash(const QJSValue& segments);

    // drawImage(img, dx, dy) | (img, dx, dy, dw, dh) | (img, sx, sy, sw, sh, dx, dy, dw, dh)
    Q_INVOKABLE void drawImage(const QJSValue& img, double a, double b);
    Q_INVOKABLE void drawImage(const QJSValue& img, double a, double b, double c, double d);
    Q_INVOKABLE void drawImage(const QJSValue& img, double sx, double sy, double sw, double sh,
                               double dx, double dy, double dw, double dh);

    Q_INVOKABLE QJSValue createLinearGradient(double x0, double y0, double x1, double y1);
    Q_INVOKABLE QJSValue createRadialGradient(double x0, double y0, double r0, double x1, double y1, double r1);
    Q_INVOKABLE QJSValue createConicGradient(double angle, double x, double y);

    // Pixels crus, RGBA sem pré-multiplicar, como no navegador ({width, height, data}).
    Q_INVOKABLE QJSValue createImageData(int w, int h);
    Q_INVOKABLE QJSValue getImageData(int x, int y, int w, int h);
    Q_INVOKABLE void putImageData(const QJSValue& data, int x, int y);

    // Cor CSS ("#abc", "#aabbccdd", "rgba(...)", "hsl(...)", nomes). Inválida = preto transparente.
    static QColor parseColor(const QString& css);

private:
    struct State {
        QJSValue fillValue = QJSValue(QStringLiteral("#000000"));
        QJSValue strokeValue = QJSValue(QStringLiteral("#000000"));
        QBrush fill = QBrush(Qt::black);
        QBrush stroke = QBrush(Qt::black);
        double lineWidth = 1;
        Qt::PenCapStyle cap = Qt::FlatCap;
        Qt::PenJoinStyle join = Qt::MiterJoin;
        double miter = 10;
        QVector<qreal> dash;
        double dashOffset = 0;
        double alpha = 1;
        QPainter::CompositionMode comp = QPainter::CompositionMode_SourceOver;
        QString compName = QStringLiteral("source-over");
        QString fontName = QStringLiteral("10px sans-serif");
        QFont qfont;
        QString align = QStringLiteral("start");
        QString baseline = QStringLiteral("alphabetic");
        bool smooth = true;
        double blur = 0;                     // filter: blur(Npx), em unidades do roteiro
        QString filterName = QStringLiteral("none");
        double spacing = 0;                  // letterSpacing em px
        QString spacingName = QStringLiteral("0px");
    };
    QPainter* painter();
    QBrush brushFor(const QJSValue& v, bool* ok) const;
    void prep(QPainter* p) const;            // alpha, composição, suavização
    QPen pen() const;
    QImage sourceImage(const QJSValue& v) const;
    QPointF textOrigin(const QString& text, double x, double y, const QFontMetricsF& fm) const;
    void connectSub(const QPainterPath& sub);
    QFont textFont() const;
    // Com filter blur: a operação pinta numa camada à parte (bounds = onde ela cai,
    // em pixels lógicos do aparelho), que é desfocada e composta por cima.
    void throughBlur(const QRectF& bounds, const std::function<void()>& op);
    QJSValue imageDataFrom(int w, int h, const QByteArray& rgba);

    QJSEngine* m_engine;
    QPainter* m_ext = nullptr;               // pincel de fora (mesa, frente)
    QImage* m_img = nullptr;                 // ou uma imagem própria
    std::unique_ptr<QPainter> m_own;
    QTransform m_base;
    State m_st;
    QVector<State> m_stack;
    QPainterPath m_path;
    bool m_hasPoint = false;
    bool m_inLayer = false;
    double m_ignoredD = 0;
    QString m_ignoredS;
};

} // namespace ScriptTheme
