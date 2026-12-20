#include "BackgroundWidget.h"
#include "LampChrome.h"

#include "AnimBackground.h"
#include "BackgroundOverlay.h"
#include "MetalTexture.h"
#include "PanelGlass.h"
#include "ScriptTheme.h"
#include "Theme.h"
#include "Typist.h"

#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <QPaintEvent>
#include <QTimer>
#include <QtMath>

BackgroundWidget::BackgroundWidget(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    // Aceita transparência: deixamos o background do pai aparecer onde a
    // imagem não cobre (modos centralizado / ajustar).
    setAutoFillBackground(false);

    m_timer = new QTimer(this);
    m_timer->setTimerType(Qt::PreciseTimer);
    m_timer->setInterval(33); // 30 quadros por segundo; Configurações pode baixar pra 20 ou 15
    connect(m_timer, &QTimer::timeout, this, &BackgroundWidget::tick);
    // Personalizar, intensidade ou o liga/desliga mudaram: remonta a mesa.
    connect(AnimBg::Notifier::instance(), &AnimBg::Notifier::changed, this, &BackgroundWidget::refreshAnimation);
    connect(AnimBg::Notifier::instance(), &AnimBg::Notifier::sceneEvent, this, [this](const QString& name) { if (m_anim) m_anim->event(name); });
    // Voltou pro Qenna: o relógio recomeça daqui, sem pular o tempo parado.
    // Penina Typist: a mesa muda com o Personalizar dele e com a câmera da máquina.
    connect(Typist::Notifier::instance(), &Typist::Notifier::lookChanged, this, [this]() { if (m_anim) update(); });
    connect(Typist::Notifier::instance(), &Typist::Notifier::rigChanged, this, [this]() { if (m_anim) update(); });
    // Tema de roteiro: o Personalizar mudou (ou o roteiro recarregou). A mesa repinta inteira, inclusive
    // atrás da folha, que o quadro a quadro pula: um tema com a folha transparente pinta o papel ali.
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::settingsChanged, this, [this](const QString& dir) {
        // mesa parada (still): ela avisa sozinha quando muda (repaintDesk); repintar a janela inteira a cada
        // passo de um slider deixava o Personalizar arrastado
        if (m_anim && !ScriptTheme::stillBack(dir)) update();
    });
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::deskDirty, this, [this](const QString&) { if (m_anim) update(); });
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::reloaded, this, [this](const QString&) { updateTimer(); if (m_anim) update(); });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState) { m_clock.restart(); });
}

BackgroundWidget::~BackgroundWidget() = default;

void BackgroundWidget::setBackground(const QString& imagePath, int mode)
{
    const bool pathChanged = (imagePath != m_path);
    const bool modeChanged = (mode != m_mode);
    m_path = imagePath;
    m_mode = mode;

    if (pathChanged) {
        m_source = QPixmap();
        if (!imagePath.isEmpty()) {
            QImageReader reader(imagePath);
            reader.setAutoTransform(true);
            const QImage img = reader.read();
            if (!img.isNull()) {
                m_source = QPixmap::fromImage(img);
            }
        }
        m_scaled = QPixmap();
        m_scaledFor = QSize();
    } else if (modeChanged) {
        m_scaled = QPixmap();
        m_scaledFor = QSize();
    }
    update();
}

void BackgroundWidget::setFillColor(const QColor& color)
{
    if (m_fill == color) return;
    m_fill = color;
    update();
}

void BackgroundWidget::rebuildScaled()
{
    if (m_source.isNull()) {
        m_scaled = QPixmap();
        m_scaledFor = QSize();
        return;
    }
    const QSize target = size();
    if (target.isEmpty()) {
        m_scaled = QPixmap();
        m_scaledFor = QSize();
        return;
    }
    const qreal dpr = devicePixelRatioF();
    if (m_scaledFor == target && m_scaledDpr == dpr && !m_scaled.isNull()) return;

    // Escala pro tamanho em pixels DE VERDADE da tela (14/11/2026). Antes ia
    // pro tamanho lógico: com o Windows em 125/150% ou num Mac Retina a foto
    // encolhia pra 1536×864 (ou metade, no Retina) e o pintor esticava de
    // volta — fundo borrado. Em 100% nada muda.
    const QSize px = (QSizeF(target) * dpr).toSize();
    switch (m_mode) {
    case Theme::BgCenter:
    case Theme::BgTile:
        m_scaled = m_source; // sem escalonar
        break;
    case Theme::BgStretch:
        m_scaled = m_source.scaled(px, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_scaled.setDevicePixelRatio(dpr);
        break;
    case Theme::BgFit:
        m_scaled = m_source.scaled(px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_scaled.setDevicePixelRatio(dpr);
        break;
    case Theme::BgZoom:
    default:
        m_scaled = m_source.scaled(px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        m_scaled.setDevicePixelRatio(dpr);
        break;
    }
    m_scaledFor = target;
    m_scaledDpr = dpr;
}

void BackgroundWidget::paintEvent(QPaintEvent* event)
{
    QPainter p(this);
    // 1) Cor sólida cobrindo (caso a imagem deixe áreas vazias).
    if (m_fill.isValid()) {
        p.fillRect(rect(), m_fill);
    }
    // 1b) Mesa de metal (Metal Lab, 22/11): a textura do material na cor da mesa.
    if (const QString mat = Theme::deskMaterial(); !mat.isEmpty() && m_fill.isValid()) {
        const QImage tex = Metal::texture(mat, m_fill, size(), devicePixelRatioF(), true);
        if (!tex.isNull()) p.drawImage(QPointF(0, 0), tex);
    }
    // 2) Imagem em cima.
    paintImage(p);
    // 3) O clima dos temas Animados, nas coordenadas da cena (758 de altura).
    if (m_anim) {
        const double s = sceneScale();
        if (AnimBg::quality() < 100) {
            paintAnimLow(p, event->region(), s);
        } else {
            if (!m_low.isNull()) m_low = QImage();
            p.save();
            p.scale(s, s);
            m_anim->paint(p, s * devicePixelRatioF());
            p.restore();
        }
    }
    // 4) Degradê e grão do tema por cima da mesa (cor ou foto).
    BackgroundOverlay::paint(p, QRectF(rect()), Theme::Manager::instance()->current());
    if (m_anim || m_paintShadow) paintSheetShadow(p);
    // 5) A luzinha do mouse da Luz de cabeceira, onde nenhuma barra nem a folha cobrem (os cantos de cima).
    LampChrome::paintSconces(p, this);
    LampChrome::paintCursorLight(p, this);
}

void BackgroundWidget::paintImage(QPainter& p)
{
    if (m_source.isNull()) return;
    rebuildScaled();
    if (m_scaled.isNull()) return;

    const QSize w = size();
    // Tamanho em pontos da tela (o pixmap pode ter 1,25× ou 2× pixels).
    const QSizeF ds = m_scaled.deviceIndependentSize();
    const QPointF centered((w.width() - ds.width()) / 2.0, (w.height() - ds.height()) / 2.0);
    switch (m_mode) {
    case Theme::BgCenter: {
        p.drawPixmap(centered, m_scaled);
        break;
    }
    case Theme::BgTile: {
        p.drawTiledPixmap(rect(), m_scaled);
        break;
    }
    case Theme::BgStretch:
        p.drawPixmap(rect(), m_scaled);
        break;
    case Theme::BgFit: {
        p.drawPixmap(centered, m_scaled);
        break;
    }
    case Theme::BgZoom:
    default: {
        // imagem maior que área — recorta centralizado
        p.drawPixmap(centered, m_scaled);
        break;
    }
    }
}

// ---------------------------------------------------------------- temas Animados

namespace {

QString configKey(const Theme::MiraTheme& t, const AnimBg::Config& c)
{
    return t.id + QLatin1Char('|') + c.tod + QLatin1Char('|') + c.rain + QLatin1Char('|') + c.extras.join(QLatin1Char(','))
         + QLatin1Char('|') + QString::number(AnimBg::intensity());
}

} // namespace

double BackgroundWidget::sceneScale() const
{
    return qMax(1, height()) / AnimBg::kSceneH;
}

static AnimBg::Zones zonesFor(const QRect& sheet, const QSize& size, double s)
{
    const double W = size.width() / s;
    if (sheet.isEmpty()) return { QRectF(0, 0, W * 0.28, AnimBg::kSceneH), QRectF(W * 0.72, 0, W * 0.28, AnimBg::kSceneH) };
    return { QRectF(0, 0, sheet.left() / s, AnimBg::kSceneH),
             QRectF((sheet.right() + 1) / s, 0, qMax(0.0, (size.width() - sheet.right() - 1) / s), AnimBg::kSceneH) };
}

void BackgroundWidget::refreshAnimation()
{
    const Theme::MiraTheme& t = Theme::Manager::instance()->current();
    if (t.animScene.isEmpty()) {
        const bool had = bool(m_anim);
        m_anim.reset();
        m_animKey.clear();
        updateTimer();
        if (had) update();
        return;
    }
    const AnimBg::Config cfg = AnimBg::config(t);
    const QString key = configKey(t, cfg);
    if (!m_anim || key != m_animKey) {
        const double s = sceneScale();
        if (!m_anim) m_anim = std::make_unique<AnimBg::Stack>();
        m_anim->setLive(true);
        m_anim->setup(t, cfg, width() / s, zonesFor(m_sheet, size(), s));
        m_animKey = key;
        m_clock.restart();
    }
    updateTimer();
    update();
}

void BackgroundWidget::setSheetRect(const QRect& r)
{
    if (r == m_sheet) return;
    m_sheet = r;
    if (m_anim) {
        const double s = sceneScale();
        m_anim->resize(width() / s, zonesFor(m_sheet, size(), s));
        update();
    } else if (m_paintShadow) {
        update(); // a sombra anda com a folha
    }
}

void BackgroundWidget::setSheetPages(const QList<QRect>& pages, const QRect& clip)
{
    if (pages == m_pages && clip == m_pagesClip) return;
    // A sombra passa um pouco da folha: repinta o que ela cobria e o que vai cobrir.
    const int r = qMax(2, Theme::pageShadowRadius()) * 2 + qAbs(Theme::pageShadowOffset());
    QRegion dirty;
    for (const QRect& pg : std::as_const(m_pages)) dirty += pg.adjusted(-r, -r, r, r).intersected(m_pagesClip);
    m_pages = pages;
    m_pagesClip = clip;
    for (const QRect& pg : std::as_const(m_pages)) dirty += pg.adjusted(-r, -r, r, r).intersected(m_pagesClip);
    if ((m_anim || m_paintShadow) && !dirty.isEmpty()) update(dirty);
}

void BackgroundWidget::setSheetShadowBottom(int y)
{
    if (y == m_shadowBottom) return;
    const int old = m_shadowBottom < 0 ? height() : m_shadowBottom;
    const int now = y < 0 ? height() : y;
    m_shadowBottom = y;
    if (m_sheet.isEmpty() || !(m_anim || m_paintShadow)) return;
    // só a faixa entre a altura velha e a nova, na largura da sombra
    const int r = qMax(2, Theme::pageShadowRadius()) * 2 + qAbs(Theme::pageShadowOffset());
    update(QRect(m_sheet.left() - r, qMin(old, now) - 2, m_sheet.width() + 2 * r, qAbs(now - old) + 4));
}

void BackgroundWidget::setPaintsSheetShadow(bool on)
{
    if (on == m_paintShadow) return;
    m_paintShadow = on;
    update();
}

void BackgroundWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_anim) {
        const double s = sceneScale();
        m_anim->resize(width() / s, zonesFor(m_sheet, size(), s));
    }
}

void BackgroundWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    updateTimer();
}

void BackgroundWidget::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    updateTimer();
}

// Qualidade abaixo de 100%: a cena é desenhada numa imagem menor e esticada
// na tela. Só a parte da mesa que vai ser repintada é redesenhada nela.
void BackgroundWidget::paintAnimLow(QPainter& p, const QRegion& region, double s)
{
    const double q = AnimBg::quality() / 100.0, dpr = devicePixelRatioF();
    const QSize sz(qMax(1, qCeil(width() * dpr * q)), qMax(1, qCeil(height() * dpr * q)));
    if (m_low.size() != sz) {
        m_low = QImage(sz, QImage::Format_ARGB32_Premultiplied);
        m_low.fill(Qt::transparent);
    }
    const double kx = sz.width() / double(qMax(1, width())), ky = sz.height() / double(qMax(1, height()));
    // a região a repintar, na escala da imagem, com folga pro esticar suave não puxar pixel velho da borda
    QRegion clip;
    for (const QRect& r : region)
        clip += QRect(QPoint(qFloor(r.left() * kx) - 2, qFloor(r.top() * ky) - 2),
                      QPoint(qCeil((r.right() + 1) * kx) + 1, qCeil((r.bottom() + 1) * ky) + 1));
    {
        QPainter x(&m_low);
        x.setClipRegion(clip);
        x.setCompositionMode(QPainter::CompositionMode_Source);
        x.fillRect(m_low.rect(), Qt::transparent);
        x.setCompositionMode(QPainter::CompositionMode_SourceOver);
        x.scale(s * kx, s * ky);
        m_anim->paint(x, s * qMin(kx, ky));
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(QRectF(rect()), m_low);
    p.restore();
}

void BackgroundWidget::updateTimer()
{
    m_timer->setInterval(qRound(1000.0 / AnimBg::fps()));
    bool run = m_anim && AnimBg::enabled() && isVisible();
    // Tema de roteiro com a mesa parada (still): nada a animar, a mesa só repinta quando algo muda.
    if (run) {
        const Theme::MiraTheme& t = Theme::Manager::instance()->current();
        if (t.animScene == ScriptTheme::kScene && ScriptTheme::stillBack(t.scriptDir)) run = false;
    }
    if (run && !m_timer->isActive()) { m_clock.restart(); m_timer->start(); }
    else if (!run && m_timer->isActive()) m_timer->stop();
}

void BackgroundWidget::tick()
{
    if (!m_anim) return;
    QWidget* win = window();
    // Fora de foco ou minimizado: a mesa fica parada no último quadro.
    if (!win || !win->isActiveWindow() || win->isMinimized() || qApp->applicationState() != Qt::ApplicationActive) {
        m_clock.restart();
        return;
    }
    const double dt = m_clock.isValid() ? m_clock.restart() / 1000.0 : 1.0 / 30;
    m_anim->step(dt);
    const QRegion r = animRegion();
    if (!r.isEmpty()) update(r);
}

// A mesa à vista: tudo menos a folha e os painéis opacos por cima. Repintar
// só isso deixa o editor e os painéis quietos — eles não são redesenhados a
// cada quadro.
QRegion BackgroundWidget::animRegion() const
{
    QRegion r(rect());
    if (!m_sheet.isEmpty()) r -= m_sheet;
    QWidget* win = parentWidget();
    if (!win) return r;
    const qint64 maxArea = qint64(width()) * height() * 4 / 10;
    auto sub = [&](QWidget* w, const QPoint& off) {
        if (!w || w == this || w->isWindow() || !w->isVisible()) return;
        const QRect g = w->geometry().translated(off);
        if (qint64(g.width()) * g.height() > maxArea) return; // contêiner transparente grande: não tapa nada
        if (w->testAttribute(Qt::WA_TranslucentBackground)) return;
        r -= g;
    };
    for (QObject* o : win->children()) {
        auto* w = qobject_cast<QWidget*>(o);
        if (!w || w == this || w->isWindow() || !w->isVisible()) continue;
        if (w->objectName() == QLatin1String("editorContainer")) {
            for (QObject* oc : w->children()) {
                auto* cw = qobject_cast<QWidget*>(oc);
                if (cw && cw->objectName() != QLatin1String("editorScroll")) sub(cw, w->geometry().topLeft());
            }
            continue;
        }
        sub(w, QPoint());
    }
    return r;
}

// Sombra da folha pintada pela mesa: uma imagem desfocada feita uma vez por
// tamanho de folha e só carimbada a cada quadro.
void BackgroundWidget::paintSheetShadow(QPainter& p)
{
    const bool paged = m_sheet.isEmpty() && !m_pages.isEmpty();
    if ((m_sheet.isEmpty() && !paged) || !Theme::pageShadowEnabled()) return;
    const QColor col = Theme::toColor(Theme::pageShadowColor());
    if (col.alpha() == 0) return;
    const int r = qMax(2, Theme::pageShadowRadius());
    const int off = Theme::pageShadowOffset();
    // No modo de página as folhas têm todas o mesmo tamanho: uma imagem só serve pra todas.
    const QSize sz = paged ? m_pages.first().size() : m_sheet.size();
    const QString key = QStringLiteral("%1x%2|%3|%4").arg(sz.width()).arg(sz.height()).arg(col.name(QColor::HexArgb)).arg(r);
    if (key != m_shadowKey) {
        QImage img(sz.width() + 4 * r, sz.height() + 4 * r, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        {
            QPainter x(&img);
            x.fillRect(QRect(2 * r, 2 * r, sz.width(), sz.height()), col);
        }
        PanelGlass::boxBlur(img, qMax(1, r / 3));
        m_shadow = img;
        m_shadowKey = key;
    }
    if (!paged) {
        if (m_shadowBottom >= 0) {
            p.save();
            p.setClipRect(QRect(0, 0, width(), m_shadowBottom), Qt::IntersectClip);
        }
        p.drawImage(m_sheet.topLeft() + QPoint(-2 * r, -2 * r + off), m_shadow);
        if (m_shadowBottom >= 0) p.restore();
        return;
    }
    p.save();
    p.setClipRect(m_pagesClip);
    for (const QRect& pg : std::as_const(m_pages))
        p.drawImage(pg.topLeft() + QPoint(-2 * r, -2 * r + off), m_shadow);
    p.restore();
}
