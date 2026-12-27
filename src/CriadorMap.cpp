#include "CriadorMap.h"

#include "RealPanel.h"
#include "TerritorioStore.h"
#include "Theme.h"
#include "carto/CartoCanvas.h"
#include "carto/CartoDoc.h"
#include "carto/CartoStore.h"
#include "carto/CartoEdit.h"
#include "carto/CartoAstrolabe.h"
#include "carto/CartoPaint.h"

#include <QApplication>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QThreadPool>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QSettings>
#include <QPainter>
#include <memory>
#include <functional>
#include <QCoreApplication>
#include <QVariantAnimation>
#include <QMouseEvent>
#include <QPainterPath>
#include <QResizeEvent>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <vector>
#include <cmath>

namespace {

const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }

// os dois botões do canto, desenhados (nada de emoji em botão)
QIcon mapIcon(bool expand, qreal dpr)
{
    QPixmap pm(QSize(16, 16) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(236, 233, 225), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (expand) {
        p.drawLine(QPointF(9.5, 6.5), QPointF(13, 3)); p.drawPolyline(QPolygonF({ { 9.5, 3 }, { 13, 3 }, { 13, 6.5 } }));
        p.drawLine(QPointF(6.5, 9.5), QPointF(3, 13)); p.drawPolyline(QPolygonF({ { 3, 9.5 }, { 3, 13 }, { 6.5, 13 } }));
    } else {
        const double a = 3, b = 13, l = 3.4;
        p.drawPolyline(QPolygonF({ { a, a + l }, { a, a }, { a + l, a } }));
        p.drawPolyline(QPolygonF({ { b - l, a }, { b, a }, { b, a + l } }));
        p.drawPolyline(QPolygonF({ { b, b - l }, { b, b }, { b - l, b } }));
        p.drawPolyline(QPolygonF({ { a + l, b }, { a, b }, { a, b - l } }));
    }
    return QIcon(pm);
}

// O mapa se desfaz na faixa: escurece à esquerda (onde fica o título) e some
// embaixo, na cor da página. Não pega o mouse.
class Shade : public QWidget {
public:
    explicit Shade(QWidget* parent) : QWidget(parent) { setAttribute(Qt::WA_TransparentForMouseEvents); }
    QColor page = QColor(42, 41, 39);
    QImage behind;   // modo Imagem: a arte que fica atrás do mapa
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const double w = width(), h = height();
        auto at = [](QColor c, double a) { c.setAlphaF(a); return c; };
        if (!behind.isNull()) {
            // a arte por cima do mapa, sumindo da esquerda pra direita (começa e termina devagar: sem quina)
            QImage fade(behind.size(), QImage::Format_ARGB32_Premultiplied);
            fade.setDevicePixelRatio(behind.devicePixelRatio());
            fade.fill(Qt::transparent);
            {
                QPainter f(&fade);
                f.drawImage(QPointF(0, 0), behind);
                f.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                QLinearGradient g(0, 0, w, 0);
                const double stops[][2] = { { 0, 1 }, { .05, .94 }, { .1, .78 }, { .16, .5 }, { .22, .2 }, { .28, 0 }, { 1, 0 } };
                for (const auto& s : stops) g.setColorAt(s[0], QColor(0, 0, 0, int(255 * s[1])));
                f.fillRect(QRectF(0, 0, w, h), g);
            }
            p.drawImage(QPointF(0, 0), fade);
            // a mesma descida da faixa da imagem (o título continua legível em cima do mapa)
            QLinearGradient v(0, 0, 0, h);
            v.setColorAt(0, at(page, 0));
            v.setColorAt(.42, at(page, .3));
            v.setColorAt(.8, at(page, .88));
            v.setColorAt(1, at(page, 1));
            p.fillRect(rect(), v);
            return;
        }
        QColor dark = page.darker(118);
        QLinearGradient l(0, 0, w, 0);
        l.setColorAt(0, at(dark, .82));
        l.setColorAt(.22, at(dark, .6));
        l.setColorAt(.44, at(dark, .18));
        l.setColorAt(.58, at(dark, 0));
        l.setColorAt(1, at(dark, 0));
        p.fillRect(rect(), l);
        QLinearGradient v(0, 0, 0, h);
        v.setColorAt(0, at(page, 0));
        v.setColorAt(.58, at(page, 0));
        v.setColorAt(.8, at(page, .62));
        v.setColorAt(1, at(page, 1));
        p.fillRect(rect(), v);
    }
};


// A rosa dos ventos da Vinheta (Lab 3CQe7VSjjZ1X3VGgM8nJqU, rodada 3, aprovada pelo Pe em 01/12): oito pontas em
// duas cores como nas cartas antigas, anel com marcação de 10 em 10 graus, norte vermelho e o N em Cinzel.
// Desenhada no quadro de 64 (centro 32), com a folga de cima pro N: o retângulo r cabe a caixa -4..68 × -6..68.
// ang: o giro do mapa (o norte da rosa aponta pro norte do mapa); squash: o mapa inclinado em 3D, a rosa deita junto
void drawCompass(QPainter& p, const QRectF& r, double ang = 0, double squash = 1)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(r.left(), r.top());
    p.scale(r.width() / 80.0, r.height() / 80.0);
    p.translate(8, 8);
    p.translate(32, 32);
    p.scale(1, squash);
    p.rotate(ang * 180 / M_PI);
    p.translate(-32, -32);
    const QPointF c(32, 32);
    auto pt = [&](double deg, double rad) { const double a = (deg - 90) * M_PI / 180; return QPointF(32 + rad * std::cos(a), 32 + rad * std::sin(a)); };
    QRadialGradient halo(c, 31);
    halo.setColorAt(0, QColor(20, 18, 14, 140));
    halo.setColorAt(1, QColor(20, 18, 14, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(c, 31, 31);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(236, 224, 196, 178), 0.9));
    p.drawEllipse(c, 27.5, 27.5);
    p.setPen(QPen(QColor(236, 224, 196, 90), 0.6));
    p.drawEllipse(c, 24.2, 24.2);
    for (int d = 0; d < 360; d += 10) {
        const bool big = d % 90 == 0, mid = d % 45 == 0;
        p.setPen(QPen(QColor(236, 224, 196, big ? 217 : 140), big ? 1.0 : mid ? 0.8 : 0.5));
        p.drawLine(pt(d, big ? 23.2 : mid ? 23.8 : 24.2), pt(d, big ? 28.6 : 27.5));
    }
    p.setPen(Qt::NoPen);
    auto kite = [&](double d, double len, double w, const QColor& a, const QColor& b) {
        const QPointF tip = pt(d, len), l = pt(d - 45, w), rr = pt(d + 45, w);
        p.setBrush(a); p.drawPolygon(QPolygonF({ tip, l, c }));
        p.setBrush(b); p.drawPolygon(QPolygonF({ tip, rr, c }));
    };
    // sombra das pontas (a rosa descola do mapa)
    p.save();
    p.translate(0.6, 1.0);
    for (int d = 0; d < 360; d += 90) kite(d, 22.5, 5.2, QColor(0, 0, 0, 90), QColor(0, 0, 0, 90));
    p.restore();
    for (int d = 45; d < 360; d += 90) kite(d, 15.5, 4.2, QColor(0x8d, 0x7a, 0x58), QColor(0x4a, 0x3f, 0x2d));
    for (int d = 0; d < 360; d += 90)
        kite(d, 22.5, 5.2, d == 0 ? QColor(0xe2, 0x60, 0x4f) : QColor(0xef, 0xe4, 0xc8), d == 0 ? QColor(0x8f, 0x2c, 0x22) : QColor(0x9d, 0x8a, 0x66));
    p.setBrush(QColor(0xd9, 0xb5, 0x6a));
    p.setPen(QPen(QColor(0x3b, 0x30, 0x22), 0.8));
    p.drawEllipse(c, 2.6, 2.6);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x3b, 0x30, 0x22));
    p.drawEllipse(c, 0.9, 0.9);
    p.restore();
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // os pontos cardeais em volta do anel, sempre em pé (a rosa gira, a letra não): N em destaque, S/L/O menores.
    // Pe, 01/12: "a bússola TEM FUNÇÃO REAL", saber de relance se um lugar fica ao norte, ao sul, a noroeste
    const QPointF ctr = r.center();
    const double k = r.width() / 80.0, rad = 28.6 * k + std::max(5.0, 6.0 * k);
    const QString lab[4] = { QCoreApplication::translate("CriadorMap", "N", "bússola: norte"), QCoreApplication::translate("CriadorMap", "L", "bússola: leste"),
                             QCoreApplication::translate("CriadorMap", "S", "bússola: sul"), QCoreApplication::translate("CriadorMap", "O", "bússola: oeste") };
    for (int i = 0; i < 4; i++) {
        const double a = ang + i * M_PI / 2;
        const QPointF at(ctr.x() + rad * std::sin(a), ctr.y() - rad * std::cos(a) * squash);
        QFont f(QStringLiteral("Cinzel"));
        f.setPixelSize(i == 0 ? std::max(9, int(std::lround(10 * k))) : std::max(7, int(std::lround(8 * k))));
        f.setWeight(i == 0 ? QFont::Bold : QFont::DemiBold);
        p.setFont(f);
        const QRectF box(at.x() - 8, at.y() - 7, 16, 14);
        p.setPen(QColor(0, 0, 0, 170));
        p.drawText(box.translated(0.6, 0.8), Qt::AlignCenter, lab[i]);
        p.setPen(i == 0 ? QColor(0xf4, 0xe6, 0xc6) : QColor(236, 224, 196, 200));
        p.drawText(box, Qt::AlignCenter, lab[i]);
    }
    p.restore();
}

// A Vinheta do minimapa (escolhida pelo Pe em 01/12): sem moldura, o mapa se desfaz na cor do painel nas
// beiradas e o nome do lugar fica embaixo, em letra de mapa, com a rosa dos ventos no canto de cima.
// Na Mesa do cartógrafo (mapa grande) fica só a rosa, no canto de baixo à direita. Não pega o mouse.
class Vignette : public QWidget {
public:
    explicit Vignette(QWidget* parent) : QWidget(parent) { setAttribute(Qt::WA_TransparentForMouseEvents); }
    QColor page = QColor(13, 14, 16), text = QColor(233, 220, 192), muted = QColor(139, 135, 124);
    QString name, sub;
    QList<QPair<QColor, QString>> legend;   // Pintar: as cores que estão no mapa
    bool mini = true;
    double ang = 0, squash = 1;
    // onde a rosa mora: no minimapa, no canto de cima; na Mesa, maior, no canto de baixo à direita
    QRectF compassRect() const
    {
        const double s = mini ? 60 : 84;
        return mini ? QRectF(width() - s - 20, 2, s, s) : QRectF(width() - s - 12, height() - s - 12, s, s);   // 20: a alça do canto mora ali
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double w = width(), h = height();
        if (!mini) { drawCompass(p, compassRect(), ang, squash); return; }
        auto at = [](QColor c, double a) { c.setAlphaF(a); return c; };
        // as beiradas: 16% dos lados, em cima até 18% (cheio nos 6% primeiros), embaixo a partir de 76% (cheio depois de 94%)
        QLinearGradient l(0, 0, w * 0.16, 0);
        l.setColorAt(0, at(page, 1)); l.setColorAt(0.5, at(page, 0.45)); l.setColorAt(1, at(page, 0));
        p.fillRect(QRectF(0, 0, w * 0.16, h), l);
        QLinearGradient r(w, 0, w * 0.84, 0);
        r.setColorAt(0, at(page, 1)); r.setColorAt(0.5, at(page, 0.45)); r.setColorAt(1, at(page, 0));
        p.fillRect(QRectF(w * 0.84, 0, w * 0.16, h), r);
        QLinearGradient t(0, 0, 0, h * 0.18);
        t.setColorAt(0, at(page, 1)); t.setColorAt(0.33, at(page, 1)); t.setColorAt(0.7, at(page, 0.35)); t.setColorAt(1, at(page, 0));
        p.fillRect(QRectF(0, 0, w, h * 0.18), t);
        QLinearGradient b(0, h * 0.76, 0, h);
        b.setColorAt(0, at(page, 0)); b.setColorAt(0.4, at(page, 0.6)); b.setColorAt(0.75, at(page, 1)); b.setColorAt(1, at(page, 1));
        p.fillRect(QRectF(0, h * 0.76, w, h * 0.24), b);
        // a rosa no canto de cima
        drawCompass(p, compassRect(), ang, squash);
        // a legenda do Pintar, no canto oposto ao da rosa
        if (!legend.isEmpty()) {
            QFont lf = font();
            lf.setPixelSize(11);
            p.setFont(lf);
            const QFontMetricsF fm(lf);
            const int most = std::max(2, int((h * 0.5 - 8) / 17)), n = int(legend.size());
            const int rows = n <= most ? n : most - 1;
            const double lw = compassRect().left() - 30;
            for (int i = 0; i < rows + (rows < n ? 1 : 0); ++i) {
                const double y = 8 + i * 17;
                const bool more = i == rows;
                const QString t = more ? QCoreApplication::translate("CriadorMap", "e mais %1").arg(n - rows) : fm.elidedText(legend[i].second, Qt::ElideRight, lw);
                QPainterPath tp;
                tp.addText(QPointF(more ? 10 : 23, y + fm.ascent() + (15 - fm.height()) / 2), lf, t);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(at(page, 0.8), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(tp);
                p.setPen(Qt::NoPen);
                p.setBrush(text);
                p.drawPath(tp);
                if (more) continue;
                p.setBrush(at(page, 0.8));
                p.drawEllipse(QPointF(14, y + 7.5), 5.2, 5.2);
                p.setBrush(legend[i].first);
                p.drawEllipse(QPointF(14, y + 7.5), 3.8, 3.8);
            }
        }
        // o nome, em letra de mapa, com o subtítulo em itálico e uma régua fina por cima
        const bool hasSub = !sub.isEmpty();
        const double nameBase = h - (hasSub ? 26 : 16);
        QLinearGradient rule(14, 0, w - 14, 0);
        rule.setColorAt(0, at(text, 0)); rule.setColorAt(0.5, at(text, 0.28)); rule.setColorAt(1, at(text, 0));
        p.fillRect(QRectF(14, nameBase - 22, w - 28, 1), rule);
        QFont nf(QStringLiteral("Cinzel"));
        nf.setPixelSize(13);
        nf.setWeight(QFont::Medium);
        nf.setLetterSpacing(QFont::AbsoluteSpacing, 2.6);
        p.setFont(nf);
        p.setPen(text);
        const QString up = QFontMetricsF(nf).elidedText(name.toUpper(), Qt::ElideRight, w - 28);
        p.drawText(QRectF(14, nameBase - 16, w - 28, 18), Qt::AlignHCenter | Qt::AlignBottom, up);
        if (hasSub) {
            QFont sf(QStringLiteral("EB Garamond"));
            sf.setPixelSize(13);
            sf.setItalic(true);
            p.setFont(sf);
            p.setPen(muted);
            p.drawText(QRectF(14, nameBase + 1, w - 28, 17), Qt::AlignHCenter | Qt::AlignVCenter, QFontMetricsF(sf).elidedText(sub, Qt::ElideRight, w - 28));
        }
    }
};

// a mão na rosa (Pe, 01/12: "pq eu iria querer uma bússola que não se mexe???"): arrastar em volta gira o mapa,
// um clique volta o norte pra cima. Fica por cima da rosa da Vinheta, do mesmo tamanho
class CompassHit : public QWidget {
public:
    std::function<void()> onPress, onClick;
    std::function<void(double)> onTurn;   // quanto girou desde o clique (radianos)
    std::function<void()> onRelease;
    explicit CompassHit(QWidget* parent) : QWidget(parent)
    {
        setCursor(Qt::OpenHandCursor);
        setToolTip(QCoreApplication::translate("CriadorMap", "Arraste em volta pra girar o mapa · clique pra voltar o norte pra cima"));
    }
protected:
    double angleAt(QPointF p) const { const QPointF c = QRectF(rect()).center(); return std::atan2(p.y() - c.y(), p.x() - c.x()); }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        m_a0 = angleAt(e->position()); m_moved = false; m_down = true;
        setCursor(Qt::ClosedHandCursor);
        if (onPress) onPress();
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (!m_down) return;
        double d = angleAt(e->position()) - m_a0;
        while (d > M_PI) d -= 2 * M_PI;
        while (d < -M_PI) d += 2 * M_PI;
        if (std::abs(d) > 0.04) m_moved = true;
        if (m_moved && onTurn) onTurn(d);
    }
    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (!m_down) return;
        m_down = false;
        setCursor(Qt::OpenHandCursor);
        if (m_moved) { if (onRelease) onRelease(); }
        else if (onClick) onClick();
    }
private:
    double m_a0 = 0;
    bool m_moved = false, m_down = false;
};

} // namespace

CriadorMap::CriadorMap(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("crMap"));
    m_canvas = new carto::Canvas(this);
    m_canvas->setTool(carto::Tool::Explore);
    m_canvas->setFocusPolicy(Qt::ClickFocus);
    // leve: o detalhe do terreno e dos sprites em "média" (a faixa é pequena, então continua bonito)
    m_canvas->opts().terrainQ = 1;
    m_canvas->opts().spriteQ = 1;
    m_canvas->opts().labelScale = 0.5;   // acertado pelo tamanho no resizeEvent
    // zoom mínimo (pedido do Pe, 01/12): afastar até o mapa inteiro, não além (pequeno demais fica ilegível)
    m_canvas->opts().minZoomFit = 1.0;
    m_canvas->presetView(0, 90);
    connect(m_canvas, &carto::Canvas::exploreClicked, this, [this](int realm, const QString&) {
        const QString pid = placeOfRealm(realm);
        if (pid.isEmpty()) return;
        if (pid == m_focus) flyNow(true, true);   // o mesmo território de novo: volta o zoom pra ele (a ficha já é essa)
        else emit placeClicked(pid);
    });
    connect(m_canvas, &carto::Canvas::exploreHover, this, [this](int realm, const QString&, QPoint) {
        carto::ExploreView v;
        v.sel = m_sel;
        v.hov = placeOfRealm(realm).isEmpty() ? -1 : realm;
        m_canvas->setExplore(v);
        QString tip = v.hov >= 0 && m_doc && m_doc->info ? m_doc->info->defs[v.hov].name : QString();
        if (v.hov >= 0 && tipFor) { const QString t = tipFor(placeOfRealm(v.hov)); if (!t.isEmpty()) tip = t; }
        if (tip != m_canvas->toolTip()) m_canvas->setToolTip(tip);
    });

    m_shade = new Shade(this);
    m_vig = new Vignette(this);
    m_vig->hide();
    auto* hit = new CompassHit(this);
    m_compassHit = hit;
    hit->hide();
    auto ang0 = std::make_shared<double>(0);
    hit->onPress = [this, ang0]() { if (m_northAnim) m_northAnim->stop(); *ang0 = m_canvas->angle(); };
    hit->onTurn = [this, ang0](double d) { m_canvas->setView(*ang0 + d, m_canvas->pitch(), true); };
    hit->onRelease = [this]() { m_canvas->setView(m_canvas->angle(), m_canvas->pitch(), false); };
    hit->onClick = [this]() {
        // o norte volta pra cima, pelo caminho mais curto
        const double a = m_canvas->angle(), target = std::round(a / (2 * M_PI)) * 2 * M_PI;
        if (std::abs(a - target) < 1e-3) return;
        if (!m_northAnim) {
            m_northAnim = new QVariantAnimation(this);
            m_northAnim->setDuration(380);
            m_northAnim->setEasingCurve(QEasingCurve::OutCubic);
            connect(m_northAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_canvas->setView(v.toDouble(), m_canvas->pitch(), true); });
            connect(m_northAnim, &QVariantAnimation::finished, this, [this]() { m_canvas->setView(m_northAnim->endValue().toDouble(), m_canvas->pitch(), false); });
        }
        m_northAnim->stop();
        m_northAnim->setStartValue(a);
        m_northAnim->setEndValue(target);
        m_northAnim->start();
    };
    // a rosa acompanha o giro e a inclinação do mapa
    connect(m_canvas, &carto::Canvas::viewChanged, this, [this]() {
        auto* vig = static_cast<Vignette*>(m_vig);
        const double sq = std::max(0.42, std::sin(m_canvas->pitch() * M_PI / 180));
        if (std::abs(vig->ang - m_canvas->angle()) > 1e-4 || std::abs(vig->squash - sq) > 1e-3) {
            vig->ang = m_canvas->angle(); vig->squash = sq;
            if (vig->isVisible()) vig->update(vig->compassRect().adjusted(-6, -6, 6, 6).toAlignedRect());
        }
    });

    m_wait = new QLabel(tr("Abrindo o mapa..."), this);
    m_wait->setObjectName(QStringLiteral("crMapWait"));
    m_wait->setAlignment(Qt::AlignCenter);
    m_wait->hide();

    m_crumb = new QWidget(this);
    m_crumb->setObjectName(QStringLiteral("crMapCrumb"));
    m_crumbLayout = new QHBoxLayout(m_crumb);
    m_crumbLayout->setContentsMargins(0, 0, 0, 0);
    m_crumbLayout->setSpacing(6);

    m_btns = new QWidget(this);
    auto* bl = new QHBoxLayout(m_btns);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(6);
    const qreal dpr = devicePixelRatioF();
    auto* fit = new QToolButton(m_btns);
    fit->setObjectName(QStringLiteral("crMapBtn"));
    fit->setIcon(mapIcon(false, dpr));
    fit->setToolTip(tr("Ver o mapa inteiro"));
    fit->setCursor(Qt::PointingHandCursor);
    connect(fit, &QToolButton::clicked, this, [this]() { focusPlace(QString(), QString(), true); });
    auto* big = new QToolButton(m_btns);
    big->setObjectName(QStringLiteral("crMapBtn"));
    big->setIcon(mapIcon(true, dpr));
    big->setToolTip(tr("Abrir o mapa grande"));
    big->setCursor(Qt::PointingHandCursor);
    connect(big, &QToolButton::clicked, this, &CriadorMap::expandRequested);
    bl->addWidget(fit);
    bl->addWidget(big);

    setStyleSheet(QStringLiteral(
        "#crMapBtn{background:rgba(20,20,19,.72);border:0;border-radius:7px;min-width:28px;max-width:28px;min-height:28px;max-height:28px;}"
        "#crMapBtn:hover{background:rgba(52,50,47,.9);}"
        "#crMapCrumb QToolButton,#crMapCrumb QLabel#crMapPill{background:rgba(20,20,19,.72);border:0;border-radius:6px;color:rgba(236,233,225,.66);"
        "font-size:12px;font-weight:600;padding:3px 7px;}"
        "#crMapCrumb QToolButton:hover{color:#ece9e1;}"
        "#crMapCrumb QLabel#crMapPill[on=\"true\"]{color:#ece9e1;}"
        "#crMapCrumb QLabel#crMapSep{color:rgba(236,233,225,.5);font-size:12px;background:transparent;}"));
}

CriadorMap::~CriadorMap()
{
    if (m_canvas) { m_canvas->waitIdle(); m_canvas->setDoc(nullptr, false); }
}

void CriadorMap::setProject(const QString& root, TerritorioStore* places)
{
    m_places = places;
    if (root == m_root) return;
    m_root = root;
    if (m_realMode) leaveRealMode();
    m_canvas->waitIdle();
    m_canvas->setDoc(nullptr, false);
    m_doc.reset();
    m_tried = false;
    m_ok = m_loading = false;
    m_loadToken++;
    m_mapId.clear();
    m_file.clear();
    m_sel = -1;
    m_flown = false;
    m_focus.clear();
}

bool CriadorMap::available() { return ensureLoaded() || m_loading; }

bool CriadorMap::ensureLoaded()
{
    if (!m_tried) { m_tried = true; load(); }
    return m_ok;
}

// O mapa inteiro se refaz da semente e leva de meio segundo a alguns segundos: isso corre em segundo plano, e
// até lá o minimapa fica no lugar dele com um aviso. Numa releitura, o mapa de antes continua à vista.
void CriadorMap::load()
{
    const int token = ++m_loadToken;
    const bool had = m_ok;
    m_ok = m_loading = false;
    if (m_root.isEmpty()) return;
    carto::Store st;
    st.setProjectRoot(m_root);
    st.loadManifest();
    // o mapa ativo é a Terra de verdade: o minimapa é ele (14/12)
    const int ai = st.indexOf(st.activeId());
    if (ai >= 0 && st.maps()[ai].kind == QLatin1String("real")) {
        if (openReal(st.activeId(), st.absolutePath(st.activeId()), st.maps()[ai].name)) {
            layoutOverlays();
            syncVignette();
            // no próximo ciclo: quem perguntou (available) ainda está montando a ficha
            QTimer::singleShot(0, this, [this]() { if (m_realMode) emit loaded(); });
        }
        else if (m_realMode) leaveRealMode();
        return;
    }
    if (m_realMode) leaveRealMode();
    // o mapa ativo, se for de fantasia; senão o primeiro de fantasia da lista
    QString id;
    for (const carto::MapMeta& m : st.maps())
        if (m.kind.isEmpty() && (id.isEmpty() || m.id == st.activeId())) id = m.id;
    if (id.isEmpty()) return;
    const QString file = st.absolutePath(id);
    if (!QFileInfo::exists(file)) return;
    m_file = file;
    m_stamp = QFileInfo(file).lastModified();
    if (had && m_doc) m_ok = true;
    else {
        // só o cabeçalho, sem refazer o mundo: mapa sem território não tem o que mostrar na ficha
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly)) return;
        QDataStream ds(&f);
        ds.setVersion(QDataStream::Qt_6_5);
        quint32 magic = 0, version = 0;
        QByteArray json;
        ds >> magic >> version >> json;
        const QJsonObject layers = QJsonDocument::fromJson(json).object().value(QStringLiteral("layers")).toObject();
        if (layers.contains(QStringLiteral("realms")) && layers.value(QStringLiteral("realms")).toObject().value(QStringLiteral("defs")).toArray().isEmpty()) return;
        m_loading = true;
        m_wait->show();
        m_wait->raise();
        layoutOverlays();
    }
    const QPointer<CriadorMap> self(this);
    const QString root = m_root;
    QThreadPool::globalInstance()->start([self, root, id, token]() {
        carto::Store s;
        s.setProjectRoot(root);
        s.loadManifest();
        auto doc = std::make_shared<carto::Doc>();
        carto::MapViewState v;
        if (s.loadMap(id, doc->world, v)) {
            if (!v.extra.isEmpty()) doc->layersFromJson(v.extra);
            doc->ensureInfo();
            if (doc->info->defs.empty()) doc.reset();
        } else doc.reset();
        QMetaObject::invokeMethod(qApp, [self, doc, id, style = v.style, mode = v.mode, hour = v.hour, token]() {
            if (!self || token != self->m_loadToken) return;
            self->adopt(doc, id, style, mode, hour);
        }, Qt::QueuedConnection);
    });
}
void CriadorMap::adopt(std::shared_ptr<carto::Doc> doc, const QString& id, const QString& style, const QString& mode, double hour)
{
    // no meio de um arraste, a troca espera soltar: senão a vista pula debaixo do mouse
    if (m_canvas->dragging()) {
        const int token = m_loadToken;
        QTimer::singleShot(120, this, [this, doc, id, style, mode, hour, token]() { if (token == m_loadToken) adopt(doc, id, style, mode, hour); });
        return;
    }
    const bool again = m_ok;
    m_loading = m_ok = false;
    m_wait->hide();
    if (!doc) { layoutOverlays(); emit loaded(); return; }
    m_canvas->waitIdle();
    m_canvas->setDoc(nullptr, false);
    m_doc = std::move(doc);
    m_mapId = id;
    m_canvas->setTerrainStyle(style);
    m_canvas->setHour(hour, true);
    // a vista Terreno (só relevo) é a de pintar: o Mapa grava ela sozinho quando escolhe uma ferramenta de
    // pintar (até pelo botão Terreno da Mesa do cartógrafo). No Criador ela apagava nomes, estradas e
    // construções e não voltava mais (bug do Pe, 01/12): aqui o mapa é sempre o completo
    m_fileMode = mode;
    m_canvas->setMode(pickMode(mode));
    m_canvas->presetView(0, 90);
    m_canvas->setDoc(m_doc.get(), true);
    m_ok = true;
    applyTint();
    syncVignette();
    m_flown = false;
    if (again) {
        const QString at = m_focus;
        m_focus.clear();
        focusPlace(at, m_label, false);
    }
    emit loaded();
}

void CriadorMap::reloadIfChanged()
{
    if (!m_tried) return;
    {
        // trocou o tipo do mapa ativo (ou o mapa real ativo): lê tudo de novo
        carto::Store st;
        st.setProjectRoot(m_root);
        st.loadManifest();
        const int ai = st.indexOf(st.activeId());
        const bool wantReal = ai >= 0 && st.maps()[ai].kind == QLatin1String("real");
        if (wantReal != m_realMode || (wantReal && st.activeId() != m_mapId)) { load(); return; }
        if (m_realMode) {
            m_realName = st.maps()[ai].name;
            m_real->setMapName(m_realName);
            m_real->reloadIfChanged();
            syncVignette();
            return;
        }
    }
    if (m_file.isEmpty()) {   // não tinha mapa: talvez agora tenha
        carto::Store st;
        st.setProjectRoot(m_root);
        st.loadManifest();
        bool any = false;
        for (const carto::MapMeta& m : st.maps()) if (m.kind.isEmpty()) any = true;
        if (!any) return;
    } else if (QFileInfo(m_file).lastModified() == m_stamp) {
        return;
    }
    load();
}

void CriadorMap::setBackdrop(const QImage& behind)
{
    static_cast<Shade*>(m_shade)->behind = behind;
    m_side = !behind.isNull();
    layoutOverlays();
    m_shade->update();
}

void CriadorMap::setDocked(bool on)
{
    m_docked = on;
    layoutOverlays();
}

// a vista que o Criador mostra: a escolhida no olho; sem escolha, a do arquivo (menos a Terreno, que é a de pintar)
QString CriadorMap::pickMode(const QString& fileMode) const
{
    const QString pick = QSettings().value(QStringLiteral("criador/mapMode")).toString();
    if (pick == QLatin1String("full") || pick == QLatin1String("atlas") || carto::isArtMode(pick)) return pick;
    return fileMode == QLatin1String("terrain") || fileMode.isEmpty() ? QStringLiteral("full") : fileMode;
}

void CriadorMap::setViewMode(const QString& mode)
{
    if (mode.isEmpty()) QSettings().remove(QStringLiteral("criador/mapMode"));
    else QSettings().setValue(QStringLiteral("criador/mapMode"), mode);
    if (m_ok) m_canvas->setMode(pickMode(m_fileMode));
}

void CriadorMap::showViewMenu(QWidget* anchor)
{
    if (!ensureLoaded()) return;
    if (m_realMode) {
        // a Terra: globo ou plano
        QMenu menu(anchor);
        const bool g = m_real->globe();
        QAction* a = menu.addAction(tr("Globo"));
        a->setCheckable(true);
        a->setChecked(g);
        QObject::connect(a, &QAction::triggered, this, [this]() { m_real->showGlobe(true); });
        QAction* b = menu.addAction(tr("Mapa plano"));
        b->setCheckable(true);
        b->setChecked(!g);
        QObject::connect(b, &QAction::triggered, this, [this]() { m_real->showGlobe(false); });
        menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height() + 2)));
        return;
    }
    const QString pick = QSettings().value(QStringLiteral("criador/mapMode")).toString();
    const QString cur = m_canvas->mode();
    QMenu menu(anchor);
    auto add = [&](const QString& text, const QString& mode, bool checked) {
        QAction* a = menu.addAction(text);
        a->setCheckable(true);
        a->setChecked(checked);
        QObject::connect(a, &QAction::triggered, this, [this, mode]() { setViewMode(mode); });
    };
    add(tr("Igual ao Mapa"), QString(), pick.isEmpty());
    menu.addSeparator();
    add(tr("Completo"), QStringLiteral("full"), !pick.isEmpty() && cur == QLatin1String("full"));
    add(tr("Atlas"), QStringLiteral("atlas"), !pick.isEmpty() && cur == QLatin1String("atlas"));
    menu.addSeparator();
    for (const QString& m : carto::artModes()) add(carto::artModeName(m), m, !pick.isEmpty() && cur == m);
    menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height() + 2)));
}

QIcon CriadorMap::glyph(const QString& name, const QColor& color, qreal dpr)
{
    QPixmap pm(QSize(16, 16) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (name == QLatin1String("expand")) {
        p.drawLine(QPointF(9.5, 6.5), QPointF(13, 3)); p.drawPolyline(QPolygonF({ { 9.5, 3 }, { 13, 3 }, { 13, 6.5 } }));
        p.drawLine(QPointF(6.5, 9.5), QPointF(3, 13)); p.drawPolyline(QPolygonF({ { 3, 9.5 }, { 3, 13 }, { 6.5, 13 } }));
    } else if (name == QLatin1String("full")) {
        const double a = 3, b = 13, l = 3.4;
        p.drawPolyline(QPolygonF({ { a, a + l }, { a, a }, { a + l, a } }));
        p.drawPolyline(QPolygonF({ { b - l, a }, { b, a }, { b, a + l } }));
        p.drawPolyline(QPolygonF({ { b, b - l }, { b, b }, { b - l, b } }));
        p.drawPolyline(QPolygonF({ { a + l, b }, { a, b }, { a, b - l } }));
    } else if (name == QLatin1String("up") || name == QLatin1String("down")) {
        const bool up = name == QLatin1String("up");
        p.drawLine(QPointF(8, 3), QPointF(8, 13));
        if (up) p.drawPolyline(QPolygonF({ { 4, 7 }, { 8, 3 }, { 12, 7 } }));
        else p.drawPolyline(QPolygonF({ { 4, 9 }, { 8, 13 }, { 12, 9 } }));
    } else if (name == QLatin1String("edit")) {
        // o lápis: a Edição (o Mapa na janela dele, onde se edita)
        p.drawPolygon(QPolygonF({ { 3, 13 }, { 3.6, 10.2 }, { 10.8, 3 }, { 13, 5.2 }, { 5.8, 12.4 } }));
        p.drawLine(QPointF(9.2, 4.6), QPointF(11.4, 6.8));
    } else if (name == QLatin1String("eye")) {
        // o olho: as vistas do mapa
        QPainterPath lid;
        lid.moveTo(1.8, 8); lid.quadTo(8, 1.6, 14.2, 8); lid.quadTo(8, 14.4, 1.8, 8);
        p.drawPath(lid);
        p.drawEllipse(QPointF(8, 8), 2.3, 2.3);
    } else if (name == QLatin1String("paint")) {
        // a gota: pintar o mapa por um dado da ficha
        QPainterPath drop;
        drop.moveTo(8, 1.8);
        drop.cubicTo(9.4, 4, 12.6, 7, 12.6, 9.9);
        drop.cubicTo(12.6, 12.5, 10.5, 14.3, 8, 14.3);
        drop.cubicTo(5.5, 14.3, 3.4, 12.5, 3.4, 9.9);
        drop.cubicTo(3.4, 7, 6.6, 4, 8, 1.8);
        p.drawPath(drop);
    } else if (name == QLatin1String("back")) {
        // a seta de volta pro canto (o mapa encolhe pro minimapa)
        p.drawLine(QPointF(12.5, 3.5), QPointF(4, 12));
        p.drawPolyline(QPolygonF({ { 4, 6.5 }, { 4, 12 }, { 9.5, 12 } }));
    }
    return QIcon(pm);
}

void CriadorMap::setCaption(const QString& name, const QString& sub)
{
    m_capName = name;
    m_capSub = sub;
    syncVignette();
}

void CriadorMap::setFrameColors(const QColor& page, const QColor& text, const QColor& muted)
{
    auto* vig = static_cast<Vignette*>(m_vig);
    vig->page = page; vig->text = text; vig->muted = muted;
    vig->update();
}

// o nome embaixo do minimapa: o lugar da ficha; sem lugar, o nome do mapa
void CriadorMap::syncVignette()
{
    auto* vig = static_cast<Vignette*>(m_vig);
    vig->name = !m_capName.isEmpty() ? m_capName : m_realMode ? m_realName : m_doc ? m_doc->displayTitle() : QString();
    vig->sub = m_capName.isEmpty() ? QString() : m_capSub;
    layoutOverlays();
}

void CriadorMap::setPaint(const Paint& paint)
{
    if (paint.wide != m_paint.wide) m_refly = true;   // pintou: abre no mapa todo; parou: volta pro lugar da ficha
    m_paint = paint;
    static_cast<Vignette*>(m_vig)->legend = paint.legend;
    m_vig->update();
    if (m_ok) applyTint();
}

void CriadorMap::applyTint()
{
    if (m_realMode) {
        ::real::Panel::Paint rp;
        rp.on = m_paint.on;
        rp.dimRest = m_paint.dimRest;
        rp.places = m_paint.places;
        m_real->setPaint(rp);
        return;
    }
    carto::Tint t;
    if (m_paint.on && m_doc && m_doc->info) {
        t.dimRest = m_paint.dimRest;
        const int n = int(m_doc->info->defs.size());
        for (int r = 0; r < n; ++r) {
            const auto v = m_paint.places.value(placeOfRealm(r), { {}, 1.0 });
            carto::Tint::Realm one;
            one.colors.assign(v.first.begin(), v.first.end());
            one.k = v.second;
            t.realms.push_back(one);
        }
    }
    m_canvas->setTint(std::move(t));
}

QStringList CriadorMap::placesOnMap() const
{
    QStringList out;
    if (m_realMode) {
        for (const ::real::Item& it : m_real->doc().items) if (m_real->live(it)) out << it.place;
    } else if (m_doc && m_doc->info) {
        for (int r = 0; r < int(m_doc->info->defs.size()); ++r) out << placeOfRealm(r);
    }
    return out;
}

void CriadorMap::setPageColor(const QColor& c)
{
    static_cast<Shade*>(m_shade)->page = c;
    m_shade->update();
}

int CriadorMap::realmOf(const QString& placeId) const
{
    if (!m_doc || !m_doc->info || placeId.isEmpty()) return -1;
    const auto& defs = m_doc->info->defs;
    for (int r = 0; r < int(defs.size()); r++) if (defs[r].placeId == placeId) return r;
    // território sem ligação gravada: o de mesmo nome (como o Explorar faz)
    if (m_places) if (const auto* t = m_places->territorio(placeId))
        for (int r = 0; r < int(defs.size()); r++)
            if (defs[r].placeId.isEmpty() && defs[r].name.trimmed().compare(t->name.trimmed(), Qt::CaseInsensitive) == 0) return r;
    return -1;
}

QString CriadorMap::placeOfRealm(int r) const
{
    if (!m_doc || !m_doc->info || r < 0 || r >= int(m_doc->info->defs.size())) return QString();
    const carto::RealmDef& d = m_doc->info->defs[r];
    if (!m_places) return QString();
    if (!d.placeId.isEmpty() && m_places->territorio(d.placeId)) return d.placeId;
    for (const auto& t : m_places->territorios())
        if (t.name.trimmed().compare(d.name.trimmed(), Qt::CaseInsensitive) == 0) return t.id;
    return QString();
}

bool CriadorMap::hasPlace(const QString& placeId)
{
    if (!ensureLoaded()) return false;
    if (m_realMode) {
        const ::real::Item* it = m_real->doc().itemOfPlace(placeId);
        return it && m_real->live(*it);
    }
    return realmOf(placeId) >= 0;
}

void CriadorMap::focusPlace(const QString& placeId, const QString& label, bool animate)
{
    if (!ensureLoaded()) { m_label = label; return; }
    if (m_realMode) {
        if (m_flown && placeId == m_focus && !m_pendingFly && !m_refly) { m_label = label; return; }
        const bool stay = m_flown && m_paint.wide && !m_refly && !m_pendingFly;   // pintado: troca o lugar, o mapa não sai de onde está
        m_flown = true;
        m_refly = false;
        m_focus = placeId;
        m_label = label;
        m_real->highlight(placeId, false);
        if (stay) return;
        if (width() < 40 || height() < 40 || !isVisible()) { m_pendingFly = true; return; }
        flyNow(animate);
        return;
    }
    // a mesma ficha refeita (mudou um campo): o mapa fica onde o usuário deixou
    if (m_flown && placeId == m_focus && !m_pendingFly && !m_refly) { m_label = label; syncCrumb(); return; }
    const bool stay = m_flown && m_paint.wide && !m_refly && !m_pendingFly;   // pintado: troca o lugar, o mapa não sai de onde está
    m_flown = true;
    m_refly = false;
    m_focus = placeId;
    m_label = label;
    m_sel = realmOf(placeId);
    carto::ExploreView v;
    v.sel = m_sel;
    m_canvas->setExplore(v);
    syncCrumb();
    if (stay) return;
    if (width() < 40 || height() < 40 || !isVisible()) { m_pendingFly = true; return; }
    flyNow(animate);
}

void CriadorMap::flyNow(bool animate, bool close)
{
    // o minimapa nasce sem altura até a divisória da coluna se acomodar: enquadrar num espaço
    // vazio dá zoom infinito (e o desenho do terreno cai). Espera o tamanho de verdade.
    if (width() < 40 || height() < 40) { m_pendingFly = true; return; }
    m_pendingFly = false;
    const bool whole = m_paint.wide && !close;
    if (m_realMode) { m_real->highlight(m_focus, true, whole); return; }
    if (!m_doc || !m_doc->info) return;
    const carto::Info& in = *m_doc->info;
    const double W = width(), H = height();
    const double x0 = m_docked ? std::min(double(m_cover), W * 0.6) : W * m_inset;
    const QPointF at(x0 + (W - x0) / 2, H * (m_docked ? 0.5 : 0.44));
    // A caixa de um território (ou de toda a terra, owner = -1) pela grade de donos, medida como aparece na tela:
    // no plano do mapa girado (o mapa gira na bússola) e achatada pela inclinação. As pontas soltas (uma ilhota,
    // umas células perdidas na costa) não contam: 2% de cada lado ficam de fora. Antes, um pedacinho longe
    // esticava a caixa até quase a ilha inteira e o zoom no território não acontecia (Pe, 01/12)
    struct Box { double cx = 0, cy = 0, w = 0, h = 0; };
    const double ang = m_canvas->angle(), sq = m_canvas->sq();
    const carto::World& world = m_doc->world;
    auto boxOf = [&](int owner, double trim, Box& out) {
        std::vector<double> us, vs;
        const auto& land = in.realmGrid.land;
        for (int y = 0; y < in.gh; y++) for (int x = 0; x < in.gw; x++) {
            const size_t i = size_t(y) * in.gw + x;
            if (i >= land.size() || !land[i]) continue;
            if (owner >= 0 && (i >= in.owner.size() || in.owner[i] != owner)) continue;
            const auto pl = carto::worldToPlane(world, ang, x * in.step + 2, y * in.step + 2);
            us.push_back(pl[0]); vs.push_back(pl[1]);
        }
        if (us.empty()) return false;
        std::sort(us.begin(), us.end());
        std::sort(vs.begin(), vs.end());
        const size_t n = us.size(), k0 = size_t(n * trim), k1 = n - 1 - k0;
        const double u0 = us[k0], u1 = us[k1], v0 = vs[k0], v1 = vs[k1];
        const auto c = carto::planeToWorld(world, ang, (u0 + u1) / 2, (v0 + v1) / 2);
        out.cx = c[0]; out.cy = c[1];
        out.w = std::max(40.0, u1 - u0 + in.step);
        out.h = std::max(40.0 * sq, (v1 - v0 + in.step) * sq);
        return true;
    };
    if (!animate) m_canvas->fit();
    // o zoom de enquadrar medido AGORA, no tamanho de agora: o guardado podia ser de outro tamanho (a Mesa, a
    // faixa antes de se acomodar) e o zoom no território saía torto, às vezes pouco, às vezes nenhum (Pe, 01/12)
    const double fz = std::max(1e-6, m_canvas->fitZoomNow());
    // Zoom mínimo e "ver tudo" pela TERRA, não pelo quadro do mapa (pedido do Pe, 01/12: o quadro tem um
    // mar enorme em volta e a ilha ficava minúscula no minimapa).
    Box land;
    const bool hasLand = boxOf(-1, 0.005, land);
    double landZf = 1;
    if (hasLand) {
        // 0,78: a terra com uma margenzinha de mar em volta (Pe, 01/12: "a terra toda só é foda")
        landZf = std::max(1.0, std::min(6.0, std::min((W - x0) * 0.78 / land.w, H * 0.78 / land.h) / fz));
        m_canvas->opts().minZoomFit = landZf;
    }
    Box box;
    if (whole || m_sel < 0 || !boxOf(m_sel, 0.02, box)) {
        if (!hasLand) { if (animate) m_canvas->flyFit(); else m_canvas->fit(); return; }
        m_canvas->flyTo(land.cx, land.cy, landZf, at);
        if (!animate) QTimer::singleShot(460, m_canvas, [this]() { m_canvas->update(); });
        return;
    }
    // o território enche o quadro, com uma beirada em volta (Pe, 01/12: clicar num território tem que dar zoom nele)
    const double z = std::min((W - x0) * 0.8 / box.w, H * 0.78 / box.h);
    const double zf = std::max(landZf, std::min(8.0, z / fz));
    m_canvas->flyTo(box.cx, box.cy, zf, at);
    if (!animate) QTimer::singleShot(460, m_canvas, [this]() { m_canvas->update(); });
}

void CriadorMap::syncCrumb()
{
    while (QLayoutItem* it = m_crumbLayout->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
    if (!m_doc) return;
    auto* root = new QToolButton(m_crumb);
    root->setText(m_doc->displayTitle());
    root->setCursor(Qt::PointingHandCursor);
    root->setToolTip(tr("Ver o mapa inteiro"));
    connect(root, &QToolButton::clicked, this, [this]() { focusPlace(QString(), QString(), true); });
    m_crumbLayout->addWidget(root);
    if (m_sel >= 0) {
        auto* sep = new QLabel(QStringLiteral("›"), m_crumb);
        sep->setObjectName(QStringLiteral("crMapSep"));
        m_crumbLayout->addWidget(sep);
        auto* pill = new QLabel(m_label.isEmpty() ? m_doc->info->defs[m_sel].name : m_label, m_crumb);
        pill->setObjectName(QStringLiteral("crMapPill"));
        pill->setProperty("on", true);
        m_crumbLayout->addWidget(pill);
    }
    m_crumb->adjustSize();
    layoutOverlays();
}

void CriadorMap::layoutOverlays()
{
    m_canvas->setGeometry(rect());
    m_canvas->setVisible(!m_realMode);
    if (m_real) {
        m_real->setGeometry(rect());
        m_real->setVisible(m_realMode);
    }
    m_wait->setGeometry(rect());
    // a Vinheta: encaixado (minimapa ou Mesa do cartógrafo); no minimapa a beirada some e o nome aparece, na Mesa só a rosa
    auto* vig = static_cast<Vignette*>(m_vig);
    vig->mini = m_docked && width() < 560;
    vig->setVisible(m_docked && m_ok);
    vig->setGeometry(rect());
    vig->raise();
    vig->update();
    m_compassHit->setVisible(vig->isVisible() && !m_realMode);   // a Terra não gira na rosa
    m_compassHit->setGeometry(vig->compassRect().toAlignedRect());
    m_compassHit->raise();
    m_shade->setVisible(!m_docked);
    m_crumb->setVisible(!m_docked);
    m_btns->setVisible(!m_docked);
    if (m_docked) return;
    m_shade->setGeometry(rect());
    m_shade->raise();
    m_crumb->adjustSize();
    m_crumb->move(m_side ? int(width() * 0.2) : 22, 12);
    m_crumb->raise();
    m_btns->adjustSize();
    m_btns->move(width() - m_btns->width() - 14, 12);
    m_btns->raise();
}

void CriadorMap::resizeEvent(QResizeEvent* e)
{
    layoutOverlays();
    // os nomes e as construções do Mapa são pensados pra janela inteira (~820 px de altura). No minimapa
    // (pedido do Pe, 01/12: castelinhos e nomes grandes demais) os dois encolhem; na Mesa do cartógrafo,
    // que é grande, ficam quase como no Mapa.
    // minimapa = a faixa estreita da coluna da esquerda (pela largura: a altura agora é do gosto do Pe, até ~600)
    const bool mini = m_docked && width() < 560;
    const double ls = mini ? std::clamp(height() / 820.0 * 0.8, 0.28, 0.42) : std::clamp(height() / 820.0, 0.42, 0.85);
    const double ss = mini ? 0.45 : 1.0;
    // no minimapa o chão pinta mais fino do que o zoom pediria (a otimização de longe é pra janela grande:
    // aqui ela borrava tudo) e o contorno do território fica fino (Pe, 01/12)
    const double lb = mini ? 2.2 : 1.0, os = mini ? 0.38 : 1.0;
    carto::ToolOpts& o = m_canvas->opts();
    const bool finer = lb != o.lodBias;
    if (std::abs(ls - o.labelScale) > 0.02 || ss != o.spriteSize || os != o.outlineScale || finer) {
        o.labelScale = ls;
        o.spriteSize = ss;
        o.outlineScale = os;
        o.lodBias = lb;
        if (finer) m_canvas->qualityChanged();
        else m_canvas->update();
    }
    if (m_ok && (m_flown || m_pendingFly) && width() > 40 && height() > 40 && e->oldSize() != e->size()) {
        // o tamanho mudou: o voo refeito sem animação (a faixa acabou de nascer ou a janela mudou)
        QTimer::singleShot(0, this, [this]() { flyNow(false); });
    }
}

void CriadorMap::showEvent(QShowEvent*)
{
    layoutOverlays();
    if (m_pendingFly) QTimer::singleShot(0, this, [this]() { if (m_pendingFly) flyNow(false); });
}

// ---------------------------------------------------------------- Mundo real (14/12)

bool CriadorMap::openReal(const QString& id, const QString& file, const QString& name)
{
    if (!QFileInfo::exists(file)) return false;
    if (!m_real) {
        m_real = new ::real::Panel(this);
        m_real->setMode(m_desk ? ::real::Panel::Mode::Desk : ::real::Panel::Mode::Mini);
        m_real->setCover(m_desk ? m_cover : 0);
        // clicar num lugar do mundo (ou criar um) abre a ficha dele
        connect(m_real, &::real::Panel::placeSelected, this, [this](const QString& pid) {
            m_focus = pid;
            m_flown = true;
            emit placeClicked(pid);
        });
        connect(m_real, &::real::Panel::changed, this, &CriadorMap::realChanged);
        m_real->placeInUse = [this](const QString& pid) { return placeInUse && placeInUse(pid); };
    }
    m_real->setPlaces(m_places);
    if (!(m_realMode && m_real->path() == file)) {
        if (!m_real->openFile(file, name)) return false;
        m_flown = false;
    } else m_real->reloadIfChanged();
    m_realMode = true;
    m_realName = name;
    m_real->setMapName(name);
    m_mapId = id;
    m_file = file;
    m_stamp = QFileInfo(file).lastModified();
    m_ok = true;
    m_loading = false;
    m_wait->hide();
    m_canvas->waitIdle();
    m_canvas->setDoc(nullptr, false);
    m_doc.reset();
    m_sel = -1;
    applyTint();
    return true;
}

void CriadorMap::leaveRealMode()
{
    if (!m_realMode) return;
    m_real->closeMap();
    m_real->hide();
    m_realMode = false;
    m_ok = false;
    m_mapId.clear();
    m_file.clear();
    m_flown = false;
    m_canvas->show();
}

void CriadorMap::setDesk(bool on)
{
    m_desk = on;
    if (m_real) {
        m_real->setMode(on ? ::real::Panel::Mode::Desk : ::real::Panel::Mode::Mini);
        m_real->setCover(on ? m_cover : 0);
    }
}

void CriadorMap::setCover(int leftPx)
{
    m_cover = leftPx;
    if (m_real) m_real->setCover(m_desk ? leftPx : 0);
}
