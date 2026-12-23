#include "ThemesPanel.h"
#include "ColorPopover.h"
#include "A11y.h"

#include "Theme.h"
#include "ThemeEditorDialog.h"
#include "ThemeExportDialog.h"
#include "ThemePackage.h"
#include "ThemeScene.h"
#include "AnimBackground.h"
#include "IconUtils.h"
#include "ScriptTheme.h"
#include "Typist.h"

#include <QAbstractButton>
#include <QApplication>
#include <QActionGroup>
#include <QCheckBox>
#include <QCollator>
#include <QColorDialog>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <memory>
#include <QFileInfo>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QPointer>
#include <QShortcut>
#include <QSlider>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimeEdit>
#include <QTimer>
#include <QToolButton>
#include <QUuid>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>
#include <climits>
#include <algorithm>
#include <functional>

using ThemeScene::ImageCache;

namespace {

constexpr int kRailW = 168;
constexpr int kSideW = 560;
constexpr int kSidePadX = 18;
constexpr int kPreviewW = kSideW - kSidePadX * 2;   // 524
const QColor kFav(0xe0, 0x70, 0x7a);

QColor c(const QString& css) { return Theme::toColor(css); }

QFont px(int size, int weight = QFont::Normal)
{
    QFont f = QApplication::font();
    f.setPixelSize(size);
    f.setWeight(QFont::Weight(weight));
    return f;
}

// Assinatura do conteúdo do tema: um tema personalizado editado mantém o id,
// então o cache da prévia não pode ser só por id.
QString fingerprint(const Theme::MiraTheme& t)
{
    return QString::number(qHash(QJsonDocument(Theme::themeToJson(t)).toJson(QJsonDocument::Compact)), 16);
}

QString levelWord(double v)
{
    // Contraste descrito, nunca julgado: tema com apagado discreto não é tema ruim.
    if (v >= 7.0) return QCoreApplication::translate("ThemesPanel", "alto");
    if (v >= 4.5) return QCoreApplication::translate("ThemesPanel", "médio");
    if (v >= 3.0) return QCoreApplication::translate("ThemesPanel", "suave");
    return QCoreApplication::translate("ThemesPanel", "bem suave");
}

QString num1(double v) { return QLocale().toString(v, 'f', 1); }

// Recomendações do desenvolvedor (escolhidas a dedo, 2026-09-27): sobem pro
// topo da categoria delas, nessa ordem, e ganham o selo na prévia.
const QHash<QString, QStringList>& recommended()
{
    static const QHash<QString, QStringList> r = {
        { QStringLiteral("dark"),       { QStringLiteral("tokyo-night"), QStringLiteral("grace-dark"), QStringLiteral("everforest"),
                                          QStringLiteral("one-dark"), QStringLiteral("basalt") } },
        { QStringLiteral("light"),      { QStringLiteral("solarized-light"), QStringLiteral("manuscrito"), QStringLiteral("tokyo-day"),
                                          QStringLiteral("e-ink-gray"), QStringLiteral("brutalismo") } },
        { QStringLiteral("estampados"), { QStringLiteral("redemption"), QStringLiteral("paper-city-yellowed"), QStringLiteral("tokyo-noir"), QStringLiteral("gruvbox-noir"), QStringLiteral("one-dark-skyline"),
                                          QStringLiteral("solarized-highlands"), QStringLiteral("arquivo"),
                                          QStringLiteral("desk-mahogany"), QStringLiteral("cloud-sea"),
                                          // os melhores das levas 15 a 19, escolhidos pelo Pe em 17/11
                                          QStringLiteral("barbizon"), QStringLiteral("gilt-frame"), QStringLiteral("old-growth"),
                                          QStringLiteral("windward"), QStringLiteral("instant-film"), QStringLiteral("path-of-neo"),
                                          // leva 21, escolha do Pe em 27/11
                                          QStringLiteral("red-leaves"), QStringLiteral("shan-shui"), QStringLiteral("hundred-birds"),
                                          // leva 24, escolha do Pe em 22/12 ("ficou absurdo")
                                          QStringLiteral("poimandres-tower") } },
        { QStringLiteral("warm"),       { QStringLiteral("gruvbox-dark"), QStringLiteral("cafe"), QStringLiteral("lamparina"),
                                          QStringLiteral("fig-preserve"), QStringLiteral("acafrao") } },
        { QStringLiteral("colorful"),   { QStringLiteral("blacklight"), QStringLiteral("rose-pine"), QStringLiteral("outrun"),
                                          QStringLiteral("ocean"), QStringLiteral("solarized-dark") } },
        { QStringLiteral("animados"),   { QStringLiteral("anim-lastexit"), QStringLiteral("anim-train"), QStringLiteral("anim-johnmary"), QStringLiteral("anim-fireescape"),
                                          QStringLiteral("anim-campfire"), QStringLiteral("anim-lighthouse"), QStringLiteral("anim-candle") } },
    };
    return r;
}
// Das recomendações acima, as que vieram do Tony (o tester mais antigo) e não
// do desenvolvedor: mesmo lugar na fila, selo com o nome dele.
bool isTonyPick(const QString& id)
{
    return id == QLatin1String("desk-mahogany");
}
// Themes Especiais (05/12/2026): homenagens, com título na fonte própria do tema
// (a do alto da folha) e o adorno dourado na grade e no lado do painel.
// Especial: os da casa (a Penina) e todo tema de roteiro, que chega de fora sem categoria.
bool isSpecial(const Theme::MiraTheme& t)
{
    return t.category == QLatin1String("especiais") || t.animScene == ScriptTheme::kScene;
}
int specialNumber(const QString& id) { return id == Typist::kThemeId ? 1 : id == ScriptTheme::kBedsideId ? 2 : 0; }
const QColor kSpecialGold(201, 162, 74);
const QColor kSpecialGoldLight(241, 212, 138);
// O dourado foi pensado pra fundo escuro; no painel claro (a casca de fora do Night Session na
// folha creme, os temas claros) ele sumia: "amarelo + branco = difícil de ler" (o Pe, 20/12/2026).
// Com fundo claro, o texto e o filete viram um dourado antigo fundo.
bool specialOnLight()
{
    QColor bg(Theme::panelBackground());
    if (!bg.isValid()) bg = QColor(Theme::appBackground());
    return bg.isValid() && bg.lightness() >= 150;
}
QColor specialGoldText() { return specialOnLight() ? QColor(118, 86, 18) : kSpecialGoldLight; }
QColor specialGoldLine() { return specialOnLight() ? QColor(150, 112, 34) : kSpecialGold; }
QFont specialTitleFont(const Theme::MiraTheme& t, int pxSize)
{
    QFont f(t.docHeaderFont.isEmpty() ? QStringLiteral("Special Elite") : t.docHeaderFont);
    f.setPixelSize(pxSize);
    return f;
}

// Night Session e Light Session ao mesmo tempo (20/12/2026, ideia do Pe): a primeira letra fica
// acesa uns 3 s, falha como lâmpada com mau contato e volta trocada, N ↔ L. Ciclo de 8 s.
struct NameFlicker { QChar letter; qreal alpha; };
NameFlicker bedsideFlicker()
{
    constexpr int kHold = 3400, kBlink = 600, kCycle = 2 * (kHold + kBlink);
    // o mau contato: (ms dentro do pisca, brilho); a letra troca no escuro, aos 390 ms
    static const struct { int at; qreal a; } kSteps[] = {
        { 0, 1.0 }, { 60, 0.18 }, { 120, 0.95 }, { 190, 0.08 }, { 300, 0.75 }, { 360, 0.04 }, { 470, 0.04 }, { 600, 1.0 } };
    const int t = int(QDateTime::currentMSecsSinceEpoch() % kCycle);
    const bool secondHalf = t >= kHold + kBlink;
    const int u = secondHalf ? t - (kHold + kBlink) : t;
    const QChar from = secondHalf ? QLatin1Char('L') : QLatin1Char('N');
    const QChar to = secondHalf ? QLatin1Char('N') : QLatin1Char('L');
    if (u < kHold) return { from, 1.0 };
    const int b = u - kHold;
    qreal a = 1.0;
    for (size_t i = 0; i + 1 < std::size(kSteps); ++i)
        if (b >= kSteps[i].at && b < kSteps[i + 1].at) { a = kSteps[i].a; if (i == 6) a = 0.04 + 0.96 * (b - 470) / 130.0; break; }
    return { b < 390 ? from : to, a };
}
bool isBedsideTheme(const QString& id) { return id == ScriptTheme::kBedsideId; }

// O adorno embaixo do nome de um Theme Especial: filete dourado com losangos
// nas pontas e "Tema especial nº 1" no meio, como o decalque da máquina.
class SpecialOrnament : public QWidget {
public:
    explicit SpecialOrnament(QWidget* parent) : QWidget(parent) { setFixedHeight(20); }
    void setNumber(int n) { m_n = n; update(); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        QFont f(QStringLiteral("Cinzel"));
        f.setPixelSize(10);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 1.6);
        // Os da casa têm número; um especial que chegou de fora (tema de roteiro) não toma o nº 1 da Penina.
        const QString text = (m_n > 0 ? QCoreApplication::translate("ThemesPanel", "Tema especial nº %1").arg(m_n)
                                      : QCoreApplication::translate("ThemesPanel", "Tema especial")).toUpper();
        const QFontMetricsF fm(f);
        const double cy = height() / 2.0, tw = fm.horizontalAdvance(text), x0 = 4, x1 = width() - 4;
        const double tl = (width() - tw) / 2 - 10, tr = (width() + tw) / 2 + 10;
        QColor line = specialGoldLine();
        line.setAlphaF(0.75);
        p.setPen(QPen(line, 1));
        p.drawLine(QPointF(x0 + 8, cy), QPointF(tl, cy));
        p.drawLine(QPointF(tr, cy), QPointF(x1 - 8, cy));
        p.setPen(Qt::NoPen);
        p.setBrush(specialGoldLine());
        for (double x : { x0 + 4, x1 - 4 }) {
            QPolygonF d;
            d << QPointF(x, cy - 4) << QPointF(x + 4, cy) << QPointF(x, cy + 4) << QPointF(x - 4, cy);
            p.drawPolygon(d);
        }
        p.setFont(f);
        p.setPen(specialGoldText());
        p.drawText(QRectF(0, 0, width(), height()), Qt::AlignCenter, text);
    }
private:
    int m_n = 1;
};

bool isRecommended(const QString& id)
{
    for (const auto& ids : recommended()) if (ids.contains(id)) return true;
    return false;
}

} // namespace

namespace ThemesPanelDetail {

// ------------------------------------------------------------------ trilho

class RailItem : public QAbstractButton {
public:
    enum Glyph { None, Heart, User, Clock };
    RailItem(const QString& text, Glyph g, QWidget* parent)
        : QAbstractButton(parent), m_glyph(g)
    {
        setText(text);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
        setFixedHeight(30);
    }
    void setCount(int n) { m_count = n; update(); }
    QSize sizeHint() const override { return QSize(kRailW, 30); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(8, 0, -8, 0);
        if (isChecked()) {
            p.setPen(Qt::NoPen);
            p.setBrush(c(Theme::accentInfoSoft()));
            p.drawRoundedRect(r, 6, 6);
            p.setBrush(c(Theme::accentDefault()));
            p.drawRoundedRect(QRectF(0, 7, 3, height() - 14), 1.5, 1.5);
        } else if (underMouse()) {
            p.setPen(Qt::NoPen);
            p.setBrush(c(Theme::hoverOverlay()));
            p.drawRoundedRect(r, 6, 6);
        }
        const bool strong = isChecked() || underMouse();
        const QColor ink = strong ? c(Theme::textBright())
                         : (m_glyph == Clock ? c(Theme::textMuted()) : c(Theme::textPrimary()));
        qreal x = r.left() + 10;
        const qreal cy = height() / 2.0;
        if (m_glyph == Heart) {
            p.setPen(kFav);
            p.setFont(px(12));
            p.drawText(QRectF(x, 0, 14, height()), Qt::AlignCenter, QStringLiteral("♥"));
            x += 14 + 7;
        } else if (m_glyph == User || m_glyph == Clock) {
            p.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            if (m_glyph == User) {
                p.drawEllipse(QPointF(x + 7, cy - 2.5), 2.8, 2.8);
                QPainterPath arc;
                arc.moveTo(x + 2, cy + 6);
                arc.cubicTo(x + 2.5, cy + 1.5, x + 11.5, cy + 1.5, x + 12, cy + 6);
                p.drawPath(arc);
            } else {
                p.drawEllipse(QPointF(x + 7, cy), 6, 6);
                p.drawLine(QPointF(x + 7, cy - 3.2), QPointF(x + 7, cy));
                p.drawLine(QPointF(x + 7, cy), QPointF(x + 9.2, cy + 1.6));
            }
            x += 14 + 9;
        }
        p.setPen(ink);
        p.setFont(px(13));
        // Sem contagem, o rótulo pode ir até a borda.
        p.drawText(QRectF(x, 0, r.right() - x - (m_count >= 0 ? 30 : 8), height()), Qt::AlignVCenter | Qt::AlignLeft, text());
        if (m_count >= 0) {
            p.setPen(c(Theme::textMuted()));
            p.setFont(px(11));
            p.drawText(QRectF(r.right() - 40, 0, 30, height()), Qt::AlignVCenter | Qt::AlignRight, QString::number(m_count));
        }
    }

private:
    Glyph m_glyph;
    int m_count = -1;
};

// ------------------------------------------------------------------ grade

// Uma widget só pinta a grade inteira (só as linhas visíveis). Com 300+ temas,
// um widget por miniatura custava segundos pra abrir o painel.
class ThemeGridView : public QWidget, public A11yItemSource {
public:
    std::function<void(const QString&)> onHover, onClick, onDoubleClick, onFavorite;
    std::function<void()> onNew;

    explicit ThemeGridView(QWidget* parent) : QWidget(parent)
    {
        setMouseTracking(true);
        // Teclado (issue #4): setas andam pela grade e já mostram o tema ao lado, Enter aplica, F favorita.
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName(QCoreApplication::translate("ThemesPanel", "Temas"));
        connect(ImageCache::instance(), &ImageCache::ready, this, [this](const QString&, int cap) {
            if (cap == ImageCache::kThumbCap) update();
        });
    }

    void setThemes(const QList<Theme::MiraTheme>& themes, bool newTile, const QString& emptyText)
    {
        m_themes = themes;
        m_newTile = newTile;
        m_empty = emptyText;
        m_hover = -1;
        m_kb = -1;
        relayout();
        update();
        A11y::itemsChanged(this);
    }
    void setSelected(const QString& id)
    {
        m_selected = id;
        // o foco do teclado acompanha a escolha feita com o mouse
        for (int i = 0; i < count(); ++i) if (!id.isEmpty() && idAt(i) == id) m_kb = i;
        update();
    }

    // ---- leitor de tela
    int a11yCount() const override { return count(); }
    QString a11yName(int i) const override
    {
        if (m_newTile && i == 0) return QCoreApplication::translate("ThemesPanel", "Novo tema");
        const Theme::MiraTheme* t = themeAt(i);
        return t ? t->name : QString();
    }
    QString a11yDescription(int i) const override
    {
        const Theme::MiraTheme* t = themeAt(i);
        if (!t) return {};
        QStringList bits;
        const auto* mgr = Theme::Manager::instance();
        if (t->id == mgr->current().id) bits << QCoreApplication::translate("ThemesPanel", "Em uso");
        if (isSpecial(*t)) bits << QCoreApplication::translate("ThemesPanel", "Especial");
        if (mgr->isFavorite(t->id)) bits << QCoreApplication::translate("ThemesPanel", "Favorito");
        return bits.join(QStringLiteral(", "));
    }
    QRect a11yRect(int i) const override { return cell(i).toAlignedRect(); }
    bool a11ySelected(int i) const override { const auto* t = themeAt(i); return t && t->id == m_selected; }
    int a11yFocus() const override { return m_kb; }
    void a11yActivate(int i) override { activate(i, true); }
    bool contains(const QString& id) const
    {
        for (const auto& t : m_themes) if (t.id == id) return true;
        return false;
    }
    QRect itemRect(const QString& id) const
    {
        for (int i = 0; i < m_themes.size(); ++i)
            if (m_themes.at(i).id == id) return cell(i + (m_newTile ? 1 : 0)).toAlignedRect();
        return {};
    }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QWidget::resizeEvent(e);
        relayout();
    }

    void paintEvent(QPaintEvent* e) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.fillRect(e->rect(), c(Theme::panelBackground()));
        const int n = count();
        if (n == 0) {
            p.setPen(c(Theme::textMuted()));
            p.setFont(px(12));
            p.drawText(QRectF(20, 30, width() - 40, 80), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_empty);
            return;
        }
        const auto* mgr = Theme::Manager::instance();
        const QString currentId = mgr->current().id;
        const auto& cfg = mgr->autoSwitchConfig();
        const QColor accent = c(Theme::accentDefault());
        for (int i = 0; i < n; ++i) {
            const QRectF cellR = cell(i);
            if (!cellR.toAlignedRect().intersects(e->rect())) continue;
            const bool hover = (i == m_hover);
            QRectF th = thumbRect(i);
            if (m_newTile && i == 0) {
                p.setPen(QPen(c(Theme::panelBorder()), 1.2, Qt::DashLine));
                p.setBrush(hover ? c(Theme::hoverOverlay()) : Qt::transparent);
                p.drawRoundedRect(th.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
                p.setPen(QPen(hover ? c(Theme::textBright()) : c(Theme::textMuted()), 1.6, Qt::SolidLine, Qt::RoundCap));
                const QPointF m = th.center();
                p.drawLine(m + QPointF(-8, 0), m + QPointF(8, 0));
                p.drawLine(m + QPointF(0, -8), m + QPointF(0, 8));
                p.setPen(hover ? c(Theme::textBright()) : c(Theme::textMuted()));
                p.setFont(px(11));
                p.drawText(nameRect(i), Qt::AlignLeft | Qt::AlignVCenter,
                           QCoreApplication::translate("ThemesPanel", "Novo tema"));
                continue;
            }
            const Theme::MiraTheme& t = m_themes.at(i - (m_newTile ? 1 : 0));
            const bool sel = (t.id == m_selected);
            if (hover) th.translate(0, -2);
            // Anel/sombra por estado
            p.setBrush(Qt::NoBrush);
            if (hover) {
                for (int k = 1; k <= 5; ++k) {
                    p.setPen(QPen(QColor(0, 0, 0, 16), 1));
                    p.drawRoundedRect(th.adjusted(-k * 0.4, k * 0.6, k * 0.4, k * 1.2), 6 + k, 6 + k);
                }
            }
            const QPixmap bg = t.backgroundImage.isEmpty() ? QPixmap()
                             : ImageCache::instance()->get(t.backgroundImage, ImageCache::kThumbCap);
            ThemeScene::paintThumb(p, th, t, bg, 6);
            if (isSpecial(t)) {
                // Moldura dourada dupla com losangos nos cantos e a plaquinha "ESPECIAL"
                p.save();
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(kSpecialGold, 1.6));
                p.drawRoundedRect(th.adjusted(0.8, 0.8, -0.8, -0.8), 6, 6);
                QColor in = kSpecialGoldLight;
                in.setAlphaF(0.55);
                p.setPen(QPen(in, 0.8));
                p.drawRoundedRect(th.adjusted(3.5, 3.5, -3.5, -3.5), 4, 4);
                p.setPen(Qt::NoPen);
                p.setBrush(kSpecialGold);
                for (const QPointF& c0 : { th.topLeft() + QPointF(3.5, 3.5), th.topRight() + QPointF(-3.5, 3.5),
                                           th.bottomLeft() + QPointF(3.5, -3.5), th.bottomRight() + QPointF(-3.5, -3.5) }) {
                    QPolygonF d;
                    d << c0 + QPointF(0, -3.2) << c0 + QPointF(3.2, 0) << c0 + QPointF(0, 3.2) << c0 + QPointF(-3.2, 0);
                    p.drawPolygon(d);
                }
                QFont pf(QStringLiteral("Cinzel"));
                pf.setPixelSize(8);
                pf.setWeight(QFont::Bold);
                pf.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
                const QString plate = QCoreApplication::translate("ThemesPanel", "Especial").toUpper();
                const double pw = QFontMetricsF(pf).horizontalAdvance(plate) + 12;
                const QRectF pr(th.left() + 9, th.top() + 8, pw, 14);
                QLinearGradient g(pr.topLeft(), pr.bottomLeft());
                g.setColorAt(0, QColor(236, 204, 126));
                g.setColorAt(0.5, QColor(201, 162, 74));
                g.setColorAt(1, QColor(150, 112, 44));
                p.setBrush(g);
                p.setPen(QPen(QColor(110, 80, 30), 0.8));
                p.drawRoundedRect(pr, 2, 2);
                p.setFont(pf);
                p.setPen(QColor(58, 36, 14));
                p.drawText(pr, Qt::AlignCenter, plate);
                p.restore();
            }
            if (hasFocus() && i == m_kb) {
                // foco do teclado: anel tracejado por fora, visível pra quem enxerga pouco
                p.setPen(QPen(accent, 2, Qt::DashLine));
                p.drawRoundedRect(th.adjusted(-4, -4, 4, 4), 9, 9);
            }
            if (sel) {
                p.setPen(QPen(accent, 2));
                p.drawRoundedRect(th.adjusted(-1, -1, 1, 1), 7, 7);
            } else {
                p.setPen(QPen(QColor(255, 255, 255, hover ? 41 : 15), 1));
                p.drawRoundedRect(th.adjusted(-0.5, -0.5, 0.5, 0.5), 6.5, 6.5);
            }
            // Coração: só no hover e nos favoritos
            const bool fav = mgr->isFavorite(t.id);
            if (hover || fav) {
                const QRectF hr = heartRect(th);
                if (!fav) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, 115));
                    p.drawEllipse(hr);
                    p.setPen(Qt::white);
                    p.setFont(px(10));
                    p.drawText(hr, Qt::AlignCenter, QStringLiteral("♥"));
                } else {
                    p.setFont(px(12));
                    p.setPen(QColor(0, 0, 0, 170));
                    p.drawText(hr.translated(0, 1), Qt::AlignCenter, QStringLiteral("♥"));
                    p.setPen(kFav);
                    p.drawText(hr, Qt::AlignCenter, QStringLiteral("♥"));
                }
            }
            // Nome (com EM USO e os papéis de dia/noite)
            QRectF nr = nameRect(i);
            if (t.id == currentId) {
                QFont uf = px(9, QFont::Bold);
                uf.setLetterSpacing(QFont::AbsoluteSpacing, 0.6);
                const QString u = QCoreApplication::translate("ThemesPanel", "EM USO");
                p.setFont(uf);
                p.setPen(accent);
                p.drawText(nr, Qt::AlignLeft | Qt::AlignVCenter, u);
                nr.setLeft(nr.left() + QFontMetricsF(uf).horizontalAdvance(u) + 5);
            }
            QString name = t.name;
            if (!cfg.dayThemeId.isEmpty() && cfg.dayThemeId == t.id) name += QStringLiteral(" ☀");
            if (!cfg.nightThemeId.isEmpty() && cfg.nightThemeId == t.id) name += QStringLiteral(" ☽");
            const bool special = isSpecial(t);
            const QFont nf = special ? specialTitleFont(t, 13) : px(11, sel ? QFont::DemiBold : QFont::Normal);
            p.setFont(nf);
            if (special) p.setPen((hover || sel) ? specialGoldText() : specialGoldLine());
            else p.setPen((hover || sel) ? c(Theme::textBright()) : c(Theme::textMuted()));
            if (isBedsideTheme(t.id) && name.size() > 1) {
                // a primeira letra pisca entre N e L (Night/Light Session)
                const NameFlicker fl = bedsideFlicker();
                const QFontMetricsF fm(nf);
                const QColor ink = p.pen().color();
                QColor lit = ink;
                lit.setAlphaF(ink.alphaF() * fl.alpha);
                const qreal lw = qMax(fm.horizontalAdvance(QLatin1Char('N')), fm.horizontalAdvance(QLatin1Char('L')));
                p.setPen(lit);
                p.drawText(QRectF(nr.left(), nr.top(), lw, nr.height()), Qt::AlignLeft | Qt::AlignVCenter, QString(fl.letter));
                p.setPen(ink);
                const QRectF rest(nr.left() + fm.horizontalAdvance(QLatin1Char('N')), nr.top(), nr.width() - lw, nr.height());
                p.drawText(rest, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(name.mid(1), Qt::ElideRight, rest.width()));
            } else {
                p.drawText(nr, Qt::AlignLeft | Qt::AlignVCenter,
                           QFontMetricsF(nf).elidedText(name, Qt::ElideRight, nr.width()));
            }
        }
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        const int h = hit(e->position());
        setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (h == m_hover) return;
        const int old = m_hover;
        m_hover = h;
        if (old >= 0) update(cell(old).adjusted(-4, -6, 4, 6).toAlignedRect());
        if (h >= 0) update(cell(h).adjusted(-4, -6, 4, 6).toAlignedRect());
        if (onHover) onHover(idAt(h));
    }

    void leaveEvent(QEvent* e) override
    {
        QWidget::leaveEvent(e);
        if (m_hover >= 0) {
            const int old = m_hover;
            m_hover = -1;
            update(cell(old).adjusted(-4, -6, 4, 6).toAlignedRect());
        }
        if (onHover) onHover(QString());
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const int h = hit(e->position());
        if (h < 0) return;
        if (m_newTile && h == 0) { if (onNew) onNew(); return; }
        const QString id = idAt(h);
        QRectF th = thumbRect(h);
        if (h == m_hover) th.translate(0, -2);
        if (heartRect(th).adjusted(-3, -3, 3, 3).contains(e->position())) {
            if (onFavorite) onFavorite(id);
            update();
            return;
        }
        if (onClick) onClick(id);
    }

    void keyPressEvent(QKeyEvent* e) override
    {
        const int n = count();
        if (n == 0) { QWidget::keyPressEvent(e); return; }
        const int c0 = cols();
        int k = m_kb < 0 ? 0 : m_kb;
        switch (e->key()) {
        case Qt::Key_Right: k = m_kb < 0 ? 0 : qMin(n - 1, k + 1); break;
        case Qt::Key_Left: k = qMax(0, k - 1); break;
        case Qt::Key_Down: k = m_kb < 0 ? 0 : qMin(n - 1, k + c0); break;
        case Qt::Key_Up: k = qMax(0, k - c0); break;
        case Qt::Key_Home: k = 0; break;
        case Qt::Key_End: k = n - 1; break;
        case Qt::Key_PageDown: k = qMin(n - 1, k + c0 * 3); break;
        case Qt::Key_PageUp: k = qMax(0, k - c0 * 3); break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (m_kb >= 0) activate(m_kb, true);
            return;
        case Qt::Key_Space:
            if (m_kb >= 0) activate(m_kb, false);
            return;
        case Qt::Key_F:
            if (m_kb >= 0 && !(m_newTile && m_kb == 0) && onFavorite) { onFavorite(idAt(m_kb)); update(); }
            return;
        default:
            QWidget::keyPressEvent(e);
            return;
        }
        moveKb(k);
    }
    void focusInEvent(QFocusEvent* e) override
    {
        QWidget::focusInEvent(e);
        if (m_kb < 0 && count() > 0) {
            int k = 0;
            for (int i = 0; i < count(); ++i) if (!m_selected.isEmpty() && idAt(i) == m_selected) k = i;
            m_kb = k;
        }
        if (m_kb >= 0) { update(cell(m_kb).adjusted(-8, -8, 8, 8).toAlignedRect()); A11y::itemFocused(this, m_kb); }
    }
    void focusOutEvent(QFocusEvent* e) override
    {
        QWidget::focusOutEvent(e);
        if (m_kb >= 0) update(cell(m_kb).adjusted(-8, -8, 8, 8).toAlignedRect());
    }

    void mouseDoubleClickEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const int h = hit(e->position());
        if (h < 0 || (m_newTile && h == 0)) return;
        QRectF th = thumbRect(h);
        if (heartRect(th.translated(0, -2)).adjusted(-3, -3, 3, 3).contains(e->position())) return;
        if (onDoubleClick) onDoubleClick(idAt(h));
    }

private:
    static constexpr qreal kPad = 14, kGapX = 12, kGapY = 16, kNameGap = 6, kNameH = 16;

    int count() const { return m_themes.size() + (m_newTile ? 1 : 0); }
    const Theme::MiraTheme* themeAt(int i) const
    {
        if (m_newTile) { if (i == 0) return nullptr; --i; }
        return (i >= 0 && i < m_themes.size()) ? &m_themes.at(i) : nullptr;
    }
    // apply = Enter / ativar (aplica o tema); senão só escolhe e mostra ao lado
    void activate(int i, bool apply)
    {
        if (m_newTile && i == 0) { if (onNew) onNew(); return; }
        const QString id = idAt(i);
        if (id.isEmpty()) return;
        if (apply) { if (onDoubleClick) onDoubleClick(id); }
        else if (onClick) onClick(id);
    }
    void moveKb(int k)
    {
        if (k == m_kb) return;
        const int old = m_kb;
        m_kb = k;
        if (old >= 0) update(cell(old).adjusted(-8, -8, 8, 8).toAlignedRect());
        update(cell(k).adjusted(-8, -8, 8, 8).toAlignedRect());
        // a grade mora numa QScrollArea: traz o cartão pra vista
        for (QWidget* p = parentWidget(); p; p = p->parentWidget())
            if (auto* sa = qobject_cast<QScrollArea*>(p)) {
                const QRectF r = cell(k);
                sa->ensureVisible(int(r.center().x()), int(r.center().y()), int(r.width() / 2) + 8, int(r.height() / 2) + 12);
                break;
            }
        if (!(m_newTile && k == 0) && onClick) onClick(idAt(k));   // mostra o tema ao lado
        A11y::itemFocused(this, k);
    }
    int cols() const { return qMax(3, int((width() - kPad * 2 + kGapX) / (150 + kGapX))); }
    qreal cardW() const { const int n = cols(); return (width() - kPad * 2 - (n - 1) * kGapX) / n; }
    qreal thumbH() const { return cardW() * 86.0 / 140.0; }
    qreal rowH() const { return thumbH() + kNameGap + kNameH; }

    QRectF cell(int i) const
    {
        const int n = cols();
        const qreal w = cardW();
        return QRectF(kPad + (i % n) * (w + kGapX), kPad + (i / n) * (rowH() + kGapY), w, rowH());
    }
    QRectF thumbRect(int i) const { const QRectF r = cell(i); return QRectF(r.left(), r.top(), r.width(), thumbH()); }
    QRectF nameRect(int i) const { const QRectF r = cell(i); return QRectF(r.left(), r.top() + thumbH() + kNameGap, r.width(), kNameH); }
    static QRectF heartRect(const QRectF& th) { return QRectF(th.right() - 5 - 18, th.top() + 5, 18, 18); }

    int hit(const QPointF& pos) const
    {
        const int n = count();
        for (int i = 0; i < n; ++i)
            if (cell(i).adjusted(0, -2, 0, 0).contains(pos)) return i;
        return -1;
    }
    QString idAt(int i) const
    {
        if (i < 0) return {};
        if (m_newTile) { if (i == 0) return {}; --i; }
        return i < m_themes.size() ? m_themes.at(i).id : QString();
    }

    void relayout()
    {
        const int n = count();
        const int rows = n == 0 ? 1 : (n + cols() - 1) / cols();
        const int h = int(kPad * 2 + rows * rowH() + (rows - 1) * kGapY) + 4;
        if (minimumHeight() != h) setMinimumHeight(h);
    }

    QList<Theme::MiraTheme> m_themes;
    bool m_newTile = false;
    QString m_empty;
    QString m_selected;
    int m_hover = -1;
    int m_kb = -1;   // foco do teclado
};

// ------------------------------------------------------------------ prévia

// A janela do Qenna dividida: à esquerda o tema em uso, à direita o escolhido,
// separados por uma linha fina que se arrasta de qualquer ponto da prévia.
class ComparePreview : public QWidget {
public:
    std::function<void(qreal)> onCut;
    std::function<void()> onZoom;

    ComparePreview(bool zoomButton, QWidget* parent) : QWidget(parent), m_zoomBtn(zoomButton)
    {
        setMouseTracking(true);
        setCursor(Qt::SizeHorCursor);
        connect(ImageCache::instance(), &ImageCache::ready, this, [this](const QString& path, int) {
            if (path == m_left.backgroundImage || path == m_right.backgroundImage) update();
        });
    }

    void setThemes(const Theme::MiraTheme& left, const Theme::MiraTheme& right)
    {
        m_left = left;
        m_right = right;
        m_leftFp = fingerprint(left);
        m_rightFp = fingerprint(right);
        update();
    }
    void setScene(int s) { m_scene = s; update(); }
    void setCut(qreal cut) { m_cut = qBound(0.0, cut, 1.0); update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = rect();
        QPainterPath clip;
        clip.addRoundedRect(r, 6, 6);
        p.setClipPath(clip);
        p.drawPixmap(0, 0, render(m_left, m_leftFp));
        const qreal x = qRound(r.width() * m_cut);
        p.save();
        p.setClipRect(QRectF(x, 0, r.width() - x, r.height()), Qt::IntersectClip);
        p.drawPixmap(0, 0, render(m_right, m_rightFp));
        p.restore();

        // Rótulos
        QFont lf = px(9, QFont::Bold);
        lf.setLetterSpacing(QFont::AbsoluteSpacing, 1);
        p.setFont(lf);
        const QFontMetricsF fm(lf);
        auto label = [&](const QString& text, bool right, bool dim) {
            const qreal w = fm.horizontalAdvance(text) + 12;
            const QRectF lr(right ? r.right() - 7 - w : 7, 7, w, 16);
            p.setOpacity(dim ? 0.35 : 1.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 128));
            p.drawRoundedRect(lr, 4, 4);
            p.setPen(Qt::white);
            p.drawText(lr, Qt::AlignCenter, text);
            p.setOpacity(1);
        };
        label(QCoreApplication::translate("ThemesPanel", "EM USO"), false, m_cut > 0.85);
        label(m_right.name.toUpper(), true, m_cut < 0.15);

        // Linha de 1px com a alcinha
        p.fillRect(QRectF(x - 1.5, 0, 4, r.height()), QColor(0, 0, 0, 40));
        p.fillRect(QRectF(x - 0.5, 0, 1, r.height()), QColor(255, 255, 255, 217));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 90));
        p.drawRoundedRect(QRectF(x - 3, r.center().y() - 12, 6, 26), 3, 3);
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(x - 3, r.center().y() - 13, 6, 26), 3, 3);

        if (m_zoomBtn) {
            const QRectF zb = zoomRect();
            p.setOpacity(m_overZoom ? 1.0 : 0.75);
            p.setBrush(QColor(0, 0, 0, 140));
            p.drawRoundedRect(zb, 5, 5);
            p.setPen(QPen(Qt::white, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF a = zb.center() + QPointF(-4.5, 4.5), b = zb.center() + QPointF(4.5, -4.5);
            p.drawLine(a, b);
            p.drawLine(b, b + QPointF(-4, 0));
            p.drawLine(b, b + QPointF(0, 4));
            p.drawLine(a, a + QPointF(4, 0));
            p.drawLine(a, a + QPointF(0, -4));
            p.setOpacity(1);
        }
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() != Qt::LeftButton) return;
        if (m_zoomBtn && zoomRect().contains(e->position())) {
            if (onZoom) onZoom();
            return;
        }
        m_drag = true;
        moveCut(e->position().x());
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        const bool over = m_zoomBtn && zoomRect().contains(e->position());
        if (over != m_overZoom) { m_overZoom = over; update(zoomRect().toAlignedRect()); }
        setCursor(over ? Qt::PointingHandCursor : Qt::SizeHorCursor);
        if (m_drag) moveCut(e->position().x());
    }
    void mouseReleaseEvent(QMouseEvent*) override { m_drag = false; }
    void leaveEvent(QEvent*) override { if (m_overZoom) { m_overZoom = false; update(); } }

private:
    QRectF zoomRect() const { return QRectF(width() - 7 - 24, height() - 7 - 24, 24, 24); }

    void moveCut(qreal x)
    {
        setCut(x / qMax(1, width()));
        if (onCut) onCut(m_cut);
    }

    QPixmap render(const Theme::MiraTheme& t, const QString& fp)
    {
        const qreal dpr = devicePixelRatioF();
        QPixmap bg;
        if (m_scene != ThemeScene::Editor && !t.backgroundImage.isEmpty()) {
            bg = ImageCache::instance()->get(t.backgroundImage, ImageCache::kSceneCap);
            // Enquanto a foto grande carrega, a pequena da grade segura a prévia.
            if (bg.isNull()) bg = ImageCache::instance()->get(t.backgroundImage, ImageCache::kThumbCap);
        }
        QString key = QStringLiteral("%1|%2|%3x%4@%5|%6").arg(fp).arg(m_scene).arg(width()).arg(height())
                          .arg(dpr).arg(bg.cacheKey());
        // O Typist muda de cara no Personalizar sem mudar de tema: o visual
        // dele entra na chave, senão a prévia ficava com a máquina antiga.
        if (t.id == Typist::kThemeId) key += QLatin1Char('|') + Typist::lookKey();
        // O tema de roteiro também (e quando o roteiro recarrega).
        if (!t.scriptDir.isEmpty()) key += QLatin1Char('|') + ScriptTheme::stateKey(t.scriptDir);
        const auto it = m_cache.constFind(key);
        if (it != m_cache.constEnd()) return it.value();
        QPixmap pm(QSize(qCeil(width() * dpr), qCeil(height() * dpr)));
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        {
            QPainter p(&pm);
            ThemeScene::paintScene(p, QRectF(0, 0, width(), height()), t, ThemeScene::Scene(m_scene), bg);
        }
        if (m_cache.size() >= 16) { m_cache.remove(m_order.takeFirst()); }
        m_cache.insert(key, pm);
        m_order.append(key);
        return pm;
    }

    Theme::MiraTheme m_left, m_right;
    QString m_leftFp, m_rightFp;
    int m_scene = ThemeScene::Writing;
    qreal m_cut = 0.5;
    bool m_zoomBtn;
    bool m_drag = false;
    bool m_overZoom = false;
    QHash<QString, QPixmap> m_cache;
    QStringList m_order;
};

// Bolinha com a cor do texto do tema, com anel pra não sumir no fundo do painel.
class Dot : public QWidget {
public:
    explicit Dot(QWidget* parent) : QWidget(parent) { setFixedSize(9, 9); }
    void setColor(const QColor& col) { m_color = col; update(); }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(c(Theme::panelBorder()), 1));
        p.setBrush(m_color);
        p.drawEllipse(QRectF(1, 1, 7, 7));
    }
private:
    QColor m_color;
};

// ------------------------------------------------------------------ parecidos

class SimilarStrip : public QWidget {
public:
    std::function<void(const QString&)> onPick;

    explicit SimilarStrip(QWidget* parent) : QWidget(parent)
    {
        setMouseTracking(true);
        setFixedHeight(62 + 5 + 16 + 2);
        connect(ImageCache::instance(), &ImageCache::ready, this, [this](const QString&, int cap) {
            if (cap == ImageCache::kThumbCap) update();
        });
    }
    void setThemes(const QList<Theme::MiraTheme>& t) { m_themes = t; m_hover = -1; update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        for (int i = 0; i < m_themes.size(); ++i) {
            const auto& t = m_themes.at(i);
            QRectF th = thumb(i);
            const bool hover = (i == m_hover);
            if (hover) th.translate(0, -2);
            const QPixmap bg = t.backgroundImage.isEmpty() ? QPixmap()
                             : ImageCache::instance()->get(t.backgroundImage, ImageCache::kThumbCap);
            ThemeScene::paintThumb(p, th, t, bg, 5);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(255, 255, 255, hover ? 41 : 15), 1));
            p.drawRoundedRect(th.adjusted(-0.5, -0.5, 0.5, 0.5), 5.5, 5.5);
            const QFont f = px(11);
            p.setFont(f);
            p.setPen(hover ? c(Theme::textBright()) : c(Theme::textMuted()));
            const QRectF nr(thumb(i).left(), 62 + 5 + 2, thumb(i).width(), 16);
            p.drawText(nr, Qt::AlignLeft | Qt::AlignVCenter, QFontMetricsF(f).elidedText(t.name, Qt::ElideRight, nr.width()));
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        const int h = hit(e->position());
        setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (h != m_hover) { m_hover = h; update(); }
    }
    void leaveEvent(QEvent*) override { if (m_hover >= 0) { m_hover = -1; update(); } }
    void mousePressEvent(QMouseEvent* e) override
    {
        const int h = hit(e->position());
        if (e->button() == Qt::LeftButton && h >= 0 && onPick) onPick(m_themes.at(h).id);
    }

private:
    QRectF thumb(int i) const
    {
        const qreal w = (width() - 3 * 10) / 4.0;
        return QRectF(i * (w + 10), 2, w, 62);
    }
    int hit(const QPointF& pos) const
    {
        for (int i = 0; i < m_themes.size(); ++i)
            if (thumb(i).adjusted(0, -2, 0, 5 + 16).contains(pos)) return i;
        return -1;
    }
    QList<Theme::MiraTheme> m_themes;
    int m_hover = -1;
};

// Recado dos temas com lore (Tifu e Tommy) na lateral: clicável, abre a foto.
class LoreCard : public QLabel {
public:
    explicit LoreCard(QWidget* parent) : QLabel(parent)
    {
        setObjectName(QStringLiteral("loreCard"));
        setWordWrap(true);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
    }
    std::function<void()> onClick;
    // Com links (o cartão do Penina Typist leva o YouTube e o Instagram dela), o clique vai pro link
    // e o cartão não abre foto.
    void setLinks(bool on)
    {
        m_links = on;
        setOpenExternalLinks(on);
        setTextInteractionFlags(on ? Qt::LinksAccessibleByMouse : Qt::NoTextInteraction);
    }

protected:
    void mousePressEvent(QMouseEvent* e) override
    {
        if (m_links) { QLabel::mousePressEvent(e); return; }
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (m_links) { QLabel::mouseReleaseEvent(e); return; }
        if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()) && onClick) onClick();
    }

private:
    bool m_links = false;
};

// A foto do gato por cima do painel: fundo escurecido, cartão com a foto e o
// nome, entra com fade subindo um pouco. Clique em qualquer lugar ou Esc fecha.
// Filho do próprio painel (não janela nova) — cobre o painel inteiro e
// acompanha o redimensionamento.
class CatPhotoOverlay : public QWidget {
public:
    CatPhotoOverlay(QWidget* host, const QString& photo, const QString& caption, const QColor& accent)
        : QWidget(host), m_photo(photo), m_caption(caption), m_accent(accent)
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setGeometry(host->rect());
        host->installEventFilter(this);

        m_fade = new QGraphicsOpacityEffect(this);
        m_fade->setOpacity(0.0);
        setGraphicsEffect(m_fade);
        show();
        raise();
        setFocus();

        auto* in = new QVariantAnimation(this);
        in->setDuration(280);
        in->setStartValue(0.0);
        in->setEndValue(1.0);
        in->setEasingCurve(QEasingCurve::OutCubic);
        connect(in, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_t = v.toReal();
            m_fade->setOpacity(m_t);
            update();
        });
        in->start(QAbstractAnimation::DeleteWhenStopped);
    }

    void dismiss()
    {
        if (m_closing) return;
        m_closing = true;
        auto* out = new QVariantAnimation(this);
        out->setDuration(200);
        out->setStartValue(m_t);
        out->setEndValue(0.0);
        out->setEasingCurve(QEasingCurve::InCubic);
        connect(out, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_t = v.toReal();
            m_fade->setOpacity(m_t);
            update();
        });
        connect(out, &QVariantAnimation::finished, this, [this]() { hide(); close(); });
        out->start(QAbstractAnimation::DeleteWhenStopped);
    }

protected:
    bool eventFilter(QObject* obj, QEvent* e) override
    {
        if (obj == parentWidget() && e->type() == QEvent::Resize) setGeometry(parentWidget()->rect());
        return QWidget::eventFilter(obj, e);
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        e->accept();
        dismiss();
    }
    void keyPressEvent(QKeyEvent* e) override
    {
        e->accept();
        if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter
            || e->key() == Qt::Key_Space)
            dismiss();
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(rect(), QColor(0, 0, 0, 165));
        if (m_photo.isNull()) return;

        const qreal pad = 10, capH = 46;
        const qreal ph = qMin(height() * 0.74, 640.0);
        const qreal pw = ph * m_photo.width() / m_photo.height();
        const qreal rise = (1.0 - m_t) * 14;
        const QRectF card((width() - pw - 2 * pad) / 2, (height() - ph - 2 * pad - capH) / 2 + rise,
                          pw + 2 * pad, ph + 2 * pad + capH);

        p.setPen(QPen(m_accent, 1.5));
        p.setBrush(Theme::toColor(Theme::panelBackground()));
        p.drawRoundedRect(card, 14, 14);

        const QSize target = (QSizeF(pw, ph) * devicePixelRatioF()).toSize();
        if (m_scaled.size() != target) {
            m_scaled = m_photo.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            m_scaled.setDevicePixelRatio(devicePixelRatioF());
        }
        const QRectF photoR(card.left() + pad, card.top() + pad, pw, ph);
        QPainterPath clip;
        clip.addRoundedRect(photoR, 9, 9);
        p.save();
        p.setClipPath(clip);
        p.drawPixmap(photoR.topLeft(), m_scaled);
        p.restore();

        QFont f(QStringLiteral("Lora"));
        f.setPixelSize(18);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(Theme::toColor(Theme::textBright()));
        p.drawText(QRectF(card.left(), photoR.bottom(), card.width(), capH + pad),
                   Qt::AlignCenter, m_caption);
    }

private:
    QPixmap m_photo;
    QPixmap m_scaled;
    QString m_caption;
    QColor m_accent;
    QGraphicsOpacityEffect* m_fade = nullptr;
    qreal m_t = 0.0;
    bool m_closing = false;
};

} // namespace ThemesPanelDetail

using namespace ThemesPanelDetail;

// ======================================================================

ThemesPanel::ThemesPanel(QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("themesPanel"));
    setWindowTitle(tr("Temas"));
    setModal(false);
    setMinimumSize(1040, 640);
    QSize want(1200, 720);
    if (const QScreen* s = (parent ? parent->screen() : QGuiApplication::primaryScreen())) {
        const QSize avail = s->availableGeometry().size() - QSize(40, 60);
        want = want.boundedTo(avail).expandedTo(minimumSize());
    }
    resize(want);

    m_hoverTimer = new QTimer(this);
    m_hoverTimer->setSingleShot(true);
    // Respiro ao sair de um cartão: passar de um pro outro não pisca a prévia.
    connect(m_hoverTimer, &QTimer::timeout, this, [this]() {
        m_hoverId.clear();
        refreshSide();
    });

    auto* main = new QVBoxLayout(this);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);
    auto* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    row->addWidget(buildRail());
    m_middle = new QStackedWidget(this);
    m_middle->addWidget(buildGridPage());
    m_middle->addWidget(buildDayNightPage());
    row->addWidget(m_middle, 1);
    row->addWidget(buildSide());
    main->addLayout(row, 1);
    main->addWidget(buildFooter());
    buildZoom();

    applyStyle();

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, &ThemesPanel::onThemeChanged);
    connect(Theme::Manager::instance(), &Theme::Manager::customThemesChanged, this, &ThemesPanel::onCustomThemesChanged);
    connect(Theme::Manager::instance(), &Theme::Manager::autoSwitchConfigChanged, this, &ThemesPanel::onAutoSwitchConfigChanged);
    connect(Theme::Manager::instance(), &Theme::Manager::favoritesChanged, this, &ThemesPanel::onFavoritesChanged);

    // Abre no tema em uso; tema personalizado em uso abre em Meus temas.
    const QString currentId = Theme::Manager::instance()->current().id;
    m_selectedId = currentId;
    refreshCounts();
    m_autoSwitchCheck->setChecked(Theme::Manager::instance()->autoSwitchConfig().enabled);
    m_autoSwitchBody->setVisible(m_autoSwitchCheck->isChecked());
    setView(Theme::Manager::instance()->isCustom(currentId) ? QStringLiteral("mine") : QStringLiteral("all"));
    setScene(ThemeScene::Writing);
    refreshFooter();
    refreshAutoSwitchUi();
}

// O pisca do Night Session: o título (se é ele que está à mostra) e o cartão na grade. Só roda com o
// painel aberto; para sozinho quando ele some.
void ThemesPanel::tickFlicker()
{
    if (!m_flickerTimer) {
        m_flickerTimer = new QTimer(this);
        m_flickerTimer->setInterval(40);
        connect(m_flickerTimer, &QTimer::timeout, this, &ThemesPanel::tickFlicker);
    }
    if (!isVisible()) { m_flickerTimer->stop(); return; }
    if (!m_flickerTimer->isActive()) m_flickerTimer->start();
    const NameFlicker fl = bedsideFlicker();
    if (m_nameLabel && isBedsideTheme(shownId())) {
        const Theme::MiraTheme* t = themeById(shownId());
        if (t && t->name.size() > 1) {
            QColor gold = specialGoldText();
            const QString rest = t->name.mid(1).toHtmlEscaped();
            m_nameLabel->setTextFormat(Qt::RichText);
            m_nameLabel->setText(QStringLiteral("<span style=\"color: rgba(%1,%2,%3,%4)\">%5</span>%6")
                .arg(gold.red()).arg(gold.green()).arg(gold.blue()).arg(QString::number(fl.alpha, 'f', 2))
                .arg(QString(fl.letter), rest));
        }
    }
    if (m_grid) {
        const QRect r = m_grid->itemRect(QString(ScriptTheme::kBedsideId));
        if (!r.isEmpty()) m_grid->update(r.adjusted(-4, -6, 4, 30));
    }
}

void ThemesPanel::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    tickFlicker();
    refreshAnim();
    if (m_scrolledToCurrent) return;
    m_scrolledToCurrent = true;
    // Rola a grade até o tema em uso — depois do layout, quando a largura
    // (e portanto as colunas) já é a de verdade.
    QTimer::singleShot(0, this, [this]() {
        const QRect r = m_grid->itemRect(m_selectedId);
        if (r.isValid()) m_gridScroll->ensureVisible(r.center().x(), r.center().y(), 0, m_gridScroll->viewport()->height() / 2);
    });
}

// ------------------------------------------------------------------ montagem

QWidget* ThemesPanel::buildRail()
{
    auto* rail = new QWidget(this);
    rail->setObjectName(QStringLiteral("themesRail"));
    rail->setAttribute(Qt::WA_StyledBackground, true);
    rail->setFixedWidth(kRailW);
    auto* lay = new QVBoxLayout(rail);
    lay->setContentsMargins(0, 14, 0, 12);
    lay->setSpacing(2);

    auto* title = new QLabel(tr("Temas"), rail);
    title->setObjectName(QStringLiteral("railTitle"));
    title->setContentsMargins(16, 0, 8, 10);
    lay->addWidget(title);

    auto* searchWrap = new QWidget(rail);
    auto* sl = new QHBoxLayout(searchWrap);
    sl->setContentsMargins(10, 0, 10, 10);
    m_searchEdit = new QLineEdit(searchWrap);
    m_searchEdit->setObjectName(QStringLiteral("themesSearch"));
    m_searchEdit->setPlaceholderText(tr("Buscar tema"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchIcon = m_searchEdit->addAction(QIcon(), QLineEdit::LeadingPosition);
    sl->addWidget(m_searchEdit);
    lay->addWidget(searchWrap);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &ThemesPanel::onSearchTextChanged);

    struct Item { QString key; QString label; RailItem::Glyph glyph; };
    const QList<Item> cats = {
        { QStringLiteral("all"),        tr("Todos"),      RailItem::None },
        { QStringLiteral("favorites"),  tr("Favoritos"),  RailItem::Heart },
        { QStringLiteral("light"),      tr("Claros"),     RailItem::None },
        { QStringLiteral("warm"),       tr("Amarelados"), RailItem::None },
        { QStringLiteral("dark"),       tr("Escuros"),    RailItem::None },
        { QStringLiteral("colorful"),   tr("Coloridos"),  RailItem::None },
        { QStringLiteral("estampados"), tr("Estampados"), RailItem::None },
        { QStringLiteral("animados"),   tr("Animados"),   RailItem::None },
        { QStringLiteral("especiais"),  tr("Especiais"),  RailItem::None },
    };
    auto add = [&](const Item& it) {
        auto* b = new RailItem(it.label, it.glyph, rail);
        b->setObjectName(QStringLiteral("rail_") + it.key);
        const QString key = it.key;
        connect(b, &QAbstractButton::clicked, this, [this, key]() { setView(key); });
        m_railItems.insert(key, b);
        lay->addWidget(b);
    };

    for (const Item& it : cats) add(it);


    auto* sepWrap = new QWidget(rail);
    auto* sepLay = new QHBoxLayout(sepWrap);
    sepLay->setContentsMargins(10, 8, 10, 8);
    auto* sep = new QFrame(sepWrap);
    sep->setObjectName(QStringLiteral("railSep"));
    sep->setFixedHeight(1);
    sepLay->addWidget(sep);
    lay->addWidget(sepWrap);

    add({ QStringLiteral("mine"), tr("Meus temas"), RailItem::User });
    add({ QStringLiteral("daynight"), tr("Dia e noite"), RailItem::Clock });
    lay->addStretch(1);
    return rail;
}

QWidget* ThemesPanel::buildGridPage()
{
    m_gridScroll = new QScrollArea(this);
    m_gridScroll->setObjectName(QStringLiteral("themesGridScroll"));
    m_gridScroll->setFrameShape(QFrame::NoFrame);
    m_gridScroll->setWidgetResizable(true);
    m_gridScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_grid = new ThemeGridView(m_gridScroll);
    m_grid->setObjectName(QStringLiteral("themeGrid"));
    m_gridScroll->setWidget(m_grid);

    m_grid->onHover = [this](const QString& id) { onGridHover(id); };
    m_grid->onClick = [this](const QString& id) { selectId(id); };
    m_grid->onDoubleClick = [this](const QString& id) { selectId(id); onApplyClicked(); };
    m_grid->onFavorite = [](const QString& id) {
        auto* mgr = Theme::Manager::instance();
        mgr->setFavorite(id, !mgr->isFavorite(id));
    };
    m_grid->onNew = [this]() { onNewClicked(); };

    // Barra de filtros em cima da grade: vale dentro da categoria aberta.
    auto* page = new QWidget(this);
    auto* pl = new QVBoxLayout(page);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->setSpacing(0);
    auto* bar = new QWidget(page);
    bar->setObjectName(QStringLiteral("themeFilterBar"));
    bar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bl = new QHBoxLayout(bar);
    bl->setContentsMargins(14, 12, 14, 4);
    bl->setSpacing(6);
    const struct { const char* key; QString label; QString tip; } chips[] = {
        { "",      tr("Tudo"), QString() },
        { "added", tr("✦  Novidades"), tr("Temas adicionados recentemente: os desta versão e os da anterior") },
        { "used",  tr("↺  Últimos usados"), tr("Os temas que você aplicou por último") },
    };
    for (const auto& c : chips) {
        auto* b = new QPushButton(c.label, bar);
        b->setObjectName(QStringLiteral("themeFilterChip"));
        b->setCheckable(true);
        b->setChecked(m_filter == QLatin1String(c.key));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        if (!c.tip.isEmpty()) b->setToolTip(c.tip);
        const QString key = QString::fromLatin1(c.key);
        connect(b, &QPushButton::clicked, this, [this, key]() { setFilter(key); });
        m_filterChips.insert(key, b);
        bl->addWidget(b);
    }
    bl->addStretch(1);
    // Ordem da grade, à direita dos filtros. Lembrada entre aberturas.
    m_sort = QSettings().value(QStringLiteral("themesPanel/sort")).toString();
    m_sortButton = new QPushButton(bar);
    m_sortButton->setObjectName(QStringLiteral("themeFilterChip"));
    m_sortButton->setCursor(Qt::PointingHandCursor);
    m_sortButton->setFocusPolicy(Qt::NoFocus);
    connect(m_sortButton, &QPushButton::clicked, this, &ThemesPanel::showSortMenu);
    bl->addWidget(m_sortButton);
    refreshSortButton();
    pl->addWidget(bar);
    pl->addWidget(m_gridScroll, 1);
    return page;
}

namespace {
QString sortLabel(const QString& key)
{
    if (key == QLatin1String("new")) return ThemesPanel::tr("Mais recentes");
    if (key == QLatin1String("old")) return ThemesPanel::tr("Mais antigos");
    if (key == QLatin1String("az"))  return ThemesPanel::tr("A–Z");
    return ThemesPanel::tr("Padrão");
}
} // namespace

void ThemesPanel::refreshSortButton()
{
    if (!m_sortButton) return;
    m_sortButton->setText(tr("Ordem: %1  ▾").arg(sortLabel(m_sort)));
}

void ThemesPanel::showSortMenu()
{
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);
    auto* group = new QActionGroup(menu);
    const struct { const char* key; QString tip; } items[] = {
        { "",    tr("A ordem do Qenna, com as recomendações de cada categoria primeiro") },
        { "new", tr("Os temas mais novos primeiro, pela versão em que saíram") },
        { "old", tr("Os temas mais antigos primeiro, pela versão em que saíram") },
        { "az",  tr("Pelo nome, em ordem alfabética") },
    };
    for (const auto& it : items) {
        const QString key = QString::fromLatin1(it.key);
        QAction* a = menu->addAction(sortLabel(key));
        a->setCheckable(true);
        a->setChecked(m_sort == key);
        a->setToolTip(it.tip);
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, key]() {
            if (m_sort == key) return;
            m_sort = key;
            QSettings().setValue(QStringLiteral("themesPanel/sort"), m_sort);
            refreshSortButton();
            m_hoverId.clear();
            rebuildGrid();
            m_gridScroll->verticalScrollBar()->setValue(0);
        });
    }
    menu->popup(m_sortButton->mapToGlobal(QPoint(0, m_sortButton->height() + 4)));
}

// "Mais recentes/antigos" segue a versão em que o tema saiu (releaseHistory);
// dentro da mesma versão, a ordem do Theme.cpp, que cresce no fim a cada leva.
// Tema que ainda não saiu em release é o mais novo; os seus, mais ainda.
void ThemesPanel::sortList(QList<Theme::MiraTheme>& list) const
{
    if (m_sort.isEmpty() || list.size() < 2) return;
    if (m_sort == QLatin1String("az")) {
        QCollator col{QLocale()};
        col.setCaseSensitivity(Qt::CaseInsensitive);
        col.setNumericMode(true);
        std::stable_sort(list.begin(), list.end(), [&col](const Theme::MiraTheme& a, const Theme::MiraTheme& b) {
            return col.compare(a.name, b.name) < 0;
        });
        return;
    }
    auto* mgr = Theme::Manager::instance();
    const auto& history = Theme::releaseHistory();   // da versão mais nova pra mais antiga
    QHash<QString, int> tier;
    for (int i = 0; i < history.size(); ++i)
        for (const QString& id : history.at(i).second) tier.insert(id, int(history.size()) - i);
    const int unreleased = int(history.size()) + 1;
    QHash<QString, int> pos;
    const QList<Theme::MiraTheme> bundled = mgr->bundledThemes();
    for (int i = 0; i < bundled.size(); ++i) pos.insert(bundled.at(i).id, i);
    const QList<Theme::MiraTheme> custom = mgr->customThemes();
    for (int i = 0; i < custom.size(); ++i) pos.insert(custom.at(i).id, i);
    auto key = [&](const Theme::MiraTheme& t) {
        const int k = mgr->isCustom(t.id) ? unreleased + 1 : tier.value(t.id, unreleased);
        return qMakePair(k, pos.value(t.id));
    };
    const bool newest = m_sort == QLatin1String("new");
    std::stable_sort(list.begin(), list.end(), [&](const Theme::MiraTheme& a, const Theme::MiraTheme& b) {
        return newest ? key(b) < key(a) : key(a) < key(b);
    });
}

void ThemesPanel::setFilter(const QString& key)
{
    m_filter = key;
    for (auto it = m_filterChips.constBegin(); it != m_filterChips.constEnd(); ++it)
        it.value()->setChecked(it.key() == key);
    m_hoverId.clear();
    rebuildGrid();
    m_gridScroll->verticalScrollBar()->setValue(0);
}

QWidget* ThemesPanel::buildDayNightPage()
{
    auto* page = new QWidget(this);
    page->setObjectName(QStringLiteral("autoSwitchWrap"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    auto* wrapLay = new QVBoxLayout(page);
    wrapLay->setContentsMargins(24, 22, 24, 22);
    wrapLay->setSpacing(10);

    auto* title = new QLabel(tr("Dia e noite"), page);
    title->setObjectName(QStringLiteral("dayNightTitle"));
    wrapLay->addWidget(title);
    auto* about = new QLabel(tr("Alterna sozinho entre um tema diurno e um noturno, nos horários que você definir."), page);
    about->setObjectName(QStringLiteral("autoSwitchRoleLabel"));
    about->setWordWrap(true);
    wrapLay->addWidget(about);
    wrapLay->addSpacing(6);

    m_autoSwitchCheck = new QCheckBox(tr("Troca automática por horário"), page);
    m_autoSwitchCheck->setObjectName(QStringLiteral("autoSwitchMasterCheck"));
    m_autoSwitchCheck->setToolTip(
        tr("Alterna sozinho entre um tema diurno e um noturno, nos horários que você definir."));
    wrapLay->addWidget(m_autoSwitchCheck);

    m_autoSwitchBody = new QWidget(page);
    auto* bodyLay = new QVBoxLayout(m_autoSwitchBody);
    bodyLay->setContentsMargins(20, 4, 0, 0);
    bodyLay->setSpacing(8);

    auto* dayRow = new QHBoxLayout;
    m_dayRoleCheck = new QCheckBox(tr("Diurno"), m_autoSwitchBody);
    m_dayThemeLabel = new QLabel(m_autoSwitchBody);
    m_dayThemeLabel->setObjectName(QStringLiteral("autoSwitchRoleLabel"));
    dayRow->addWidget(m_dayRoleCheck);
    dayRow->addWidget(m_dayThemeLabel, 1);
    bodyLay->addLayout(dayRow);
    auto* nightRow = new QHBoxLayout;
    m_nightRoleCheck = new QCheckBox(tr("Noturno"), m_autoSwitchBody);
    m_nightThemeLabel = new QLabel(m_autoSwitchBody);
    m_nightThemeLabel->setObjectName(QStringLiteral("autoSwitchRoleLabel"));
    nightRow->addWidget(m_nightRoleCheck);
    nightRow->addWidget(m_nightThemeLabel, 1);
    bodyLay->addLayout(nightRow);
    m_roleHint = new QLabel(m_autoSwitchBody);
    m_roleHint->setObjectName(QStringLiteral("autoSwitchRoleLabel"));
    m_roleHint->setWordWrap(true);
    bodyLay->addWidget(m_roleHint);

    bodyLay->addSpacing(8);
    auto* dayTimeRow = new QHBoxLayout;
    dayTimeRow->addWidget(new QLabel(tr("Trocar pro diurno às"), m_autoSwitchBody));
    m_dayStartEdit = new QTimeEdit(m_autoSwitchBody);
    m_dayStartEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    dayTimeRow->addWidget(m_dayStartEdit);
    dayTimeRow->addStretch(1);
    bodyLay->addLayout(dayTimeRow);
    auto* nightTimeRow = new QHBoxLayout;
    nightTimeRow->addWidget(new QLabel(tr("Trocar pro noturno às"), m_autoSwitchBody));
    m_nightStartEdit = new QTimeEdit(m_autoSwitchBody);
    m_nightStartEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    nightTimeRow->addWidget(m_nightStartEdit);
    nightTimeRow->addStretch(1);
    bodyLay->addLayout(nightTimeRow);

    wrapLay->addWidget(m_autoSwitchBody);
    wrapLay->addStretch(1);

    connect(m_autoSwitchCheck, &QCheckBox::toggled, this, &ThemesPanel::onAutoSwitchToggled);
    connect(m_dayRoleCheck, &QCheckBox::toggled, this, &ThemesPanel::onDayRoleToggled);
    connect(m_nightRoleCheck, &QCheckBox::toggled, this, &ThemesPanel::onNightRoleToggled);
    connect(m_dayStartEdit, &QTimeEdit::timeChanged, this, &ThemesPanel::onAutoSwitchTimeChanged);
    connect(m_nightStartEdit, &QTimeEdit::timeChanged, this, &ThemesPanel::onAutoSwitchTimeChanged);
    return page;
}

static QLabel* sectionHead(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("sectionHead"));
    QFont f = px(10, QFont::DemiBold);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
    f.setCapitalization(QFont::AllUppercase);
    l->setFont(f);
    return l;
}

QWidget* ThemesPanel::buildSide()
{
    auto* side = new QWidget(this);
    side->setObjectName(QStringLiteral("themesSide"));
    side->setAttribute(Qt::WA_StyledBackground, true);
    side->setFixedWidth(kSideW);
    auto* lay = new QVBoxLayout(side);
    lay->setContentsMargins(kSidePadX, 16, kSidePadX, 16);
    lay->setSpacing(12);

    auto* tabs = new QHBoxLayout;
    tabs->setSpacing(18);
    const QStringList names = { tr("Escrita"), tr("Gavetas"), tr("Editor") };
    for (int i = 0; i < names.size(); ++i) {
        auto* b = new QPushButton(names.at(i), side);
        b->setObjectName(QStringLiteral("sceneTab"));
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, i]() { setScene(i); });
        m_sceneTabs.append(b);
        tabs->addWidget(b);
    }
    tabs->addStretch(1);
    lay->addLayout(tabs);

    m_preview = new ComparePreview(true, side);
    m_preview->setObjectName(QStringLiteral("themePreview"));
    m_preview->setFixedSize(kPreviewW, qRound(kPreviewW * ThemeScene::kSceneH / ThemeScene::kSceneW));
    m_preview->onCut = [this](qreal v) { setCut(v); };
    m_preview->onZoom = [this]() { setZoomVisible(true); };
    lay->addWidget(m_preview);

    // Do nome em diante o lado rola se faltar altura: a seção Animação dos
    // temas Animados não cabe em toda tela, e espremida ela se encavala.
    auto* sideScroll = new QScrollArea(side);
    sideScroll->setObjectName(QStringLiteral("themesSideScroll"));
    sideScroll->setFrameShape(QFrame::NoFrame);
    sideScroll->setWidgetResizable(true);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* sideBody = new QWidget(sideScroll);
    sideBody->setObjectName(QStringLiteral("themesSideBody"));
    QVBoxLayout* outer = lay;
    lay = new QVBoxLayout(sideBody);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);
    sideScroll->setWidget(sideBody);
    outer->addWidget(sideScroll, 1);
    m_sideScroll = sideScroll;

    auto* nameRow = new QHBoxLayout;
    nameRow->setSpacing(8);
    m_nameLabel = new QLabel(side);
    m_nameLabel->setObjectName(QStringLiteral("themeName"));
    QFont nf(QStringLiteral("Lora"));
    nf.setPixelSize(19);
    nf.setWeight(QFont::DemiBold);
    m_nameLabel->setFont(nf);
    nameRow->addWidget(m_nameLabel, 1);
    m_favButton = new QToolButton(side);
    m_favButton->setObjectName(QStringLiteral("favBtn"));
    m_favButton->setText(QStringLiteral("♥"));
    m_favButton->setCursor(Qt::PointingHandCursor);
    m_favButton->setToolTip(tr("Favoritar"));
    connect(m_favButton, &QToolButton::clicked, this, [this]() {
        auto* mgr = Theme::Manager::instance();
        const QString id = shownId();
        mgr->setFavorite(id, !mgr->isFavorite(id));
    });
    nameRow->addWidget(m_favButton);
    lay->addLayout(nameRow);
    m_specialOrnament = new SpecialOrnament(side);
    m_specialOrnament->hide();
    lay->addWidget(m_specialOrnament);
    // Crédito de quem fez o tema (contribuições de fábrica e temas importados).
    m_authorLabel = new QLabel(side);
    m_authorLabel->setObjectName(QStringLiteral("themeAuthor"));
    m_authorLabel->setTextFormat(Qt::RichText);
    m_authorLabel->setWordWrap(true);
    m_authorLabel->setOpenExternalLinks(true);   // o nome do fotógrafo abre a foto no site
    m_authorLabel->hide();
    lay->addWidget(m_authorLabel);
    m_recBadge = new QLabel(side);
    m_recBadge->setObjectName(QStringLiteral("recBadge"));
    m_recBadge->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_recBadge->hide();
    lay->addWidget(m_recBadge);
    m_loreCard = new LoreCard(side);
    m_loreCard->onClick = [this]() { showCatPhoto(shownId()); };
    m_loreCard->hide();
    lay->addWidget(m_loreCard);

    // Contraste
    auto* cf = new QVBoxLayout;
    cf->setSpacing(6);
    cf->addWidget(sectionHead(tr("Contraste"), side));
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setVerticalSpacing(6);
    auto mk = [side](const char* obj) {
        auto* l = new QLabel(side);
        l->setObjectName(QString::fromLatin1(obj));
        l->setTextFormat(Qt::RichText);
        return l;
    };
    auto* k1 = new QLabel(tr("Texto"), side);
    k1->setObjectName(QStringLiteral("cfKey"));
    auto* k2 = new QLabel(tr("Texto apagado"), side);
    k2->setObjectName(QStringLiteral("cfKey"));
    m_contrastText = mk("cfVal");
    m_contrastMuted = mk("cfVal");
    m_contrastTextUsing = mk("cfUsing");
    m_contrastMutedUsing = mk("cfUsing");
    m_contrastTextUsing->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_contrastMutedUsing->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_dotText = new Dot(side);
    m_dotMuted = new Dot(side);
    grid->addWidget(k1, 0, 0);
    grid->addWidget(m_dotText, 0, 1, Qt::AlignVCenter);
    grid->addWidget(m_contrastText, 0, 2);
    grid->addWidget(m_contrastTextUsing, 0, 3);
    grid->addWidget(k2, 1, 0);
    grid->addWidget(m_dotMuted, 1, 1, Qt::AlignVCenter);
    grid->addWidget(m_contrastMuted, 1, 2);
    grid->addWidget(m_contrastMutedUsing, 1, 3);
    grid->setColumnMinimumWidth(1, 9);
    grid->setColumnStretch(2, 1);
    cf->addLayout(grid);
    lay->addLayout(cf);

    // Parecidos com este (nos temas Animados dá lugar à seção Animação:
    // comparar paleta não diz muito de um tema que é paisagem)
    m_similarWrap = new QWidget(side);
    auto* sim = new QVBoxLayout(m_similarWrap);
    sim->setSpacing(8);
    sim->setContentsMargins(0, 6, 0, 0);
    sim->addWidget(sectionHead(tr("Parecidos com este"), m_similarWrap));
    m_similar = new SimilarStrip(m_similarWrap);
    m_similar->onPick = [this](const QString& id) { selectId(id); };
    sim->addWidget(m_similar);
    lay->addWidget(m_similarWrap);
    lay->addWidget(buildAnimSection(side));
    lay->addWidget(buildTypistSection(side));
    lay->addWidget(buildScriptSection(side));

    lay->addStretch(1);

    auto* acts = new QHBoxLayout;
    acts->setSpacing(4);
    m_applyButton = new QPushButton(tr("Aplicar"), side);
    m_applyButton->setObjectName(QStringLiteral("applyBtn"));
    m_applyButton->setCursor(Qt::PointingHandCursor);
    connect(m_applyButton, &QPushButton::clicked, this, &ThemesPanel::onApplyClicked);
    // Personalizar: nos temas do app abre o Criador numa cópia (o original
    // fica intacto, a cópia vai pra Meus temas); nos do usuário vira "Editar".
    m_customizeButton = new QPushButton(tr("Personalizar"), side);
    m_customizeButton->setObjectName(QStringLiteral("customizeBtn"));
    m_customizeButton->setCursor(Qt::PointingHandCursor);
    connect(m_customizeButton, &QPushButton::clicked, this, [this]() {
        const QString id = shownId();
        if (id.isEmpty()) return;
        m_selectedId = id;
        m_hoverId.clear();
        if (Theme::Manager::instance()->isCustom(id)) onEditClicked();
        else onDuplicateClicked();
    });
    m_moreButton = new QToolButton(side);
    m_moreButton->setObjectName(QStringLiteral("moreBtn"));
    m_moreButton->setText(QStringLiteral("⋯"));
    m_moreButton->setCursor(Qt::PointingHandCursor);
    m_moreButton->setToolTip(tr("Mais ações"));
    connect(m_moreButton, &QToolButton::clicked, this, &ThemesPanel::showMoreMenu);
    acts->addWidget(m_applyButton);
    acts->addSpacing(4);
    acts->addWidget(m_customizeButton);
    acts->addWidget(m_moreButton);
    acts->addStretch(1);
    outer->addLayout(acts);
    return side;
}

QWidget* ThemesPanel::buildFooter()
{
    auto* foot = new QWidget(this);
    foot->setObjectName(QStringLiteral("themesFooter"));
    foot->setAttribute(Qt::WA_StyledBackground, true);
    auto* lay = new QHBoxLayout(foot);
    lay->setContentsMargins(14, 10, 14, 10);
    lay->setSpacing(10);
    m_usingLabel = new QLabel(foot);
    m_usingLabel->setObjectName(QStringLiteral("usingLabel"));
    m_usingLabel->setTextFormat(Qt::RichText);
    lay->addWidget(m_usingLabel, 1);
    m_importButton = new QPushButton(tr("Importar…"), foot);
    m_importButton->setObjectName(QStringLiteral("footBtn"));
    m_importButton->setToolTip(tr("Abrir um tema que você recebeu de outra pessoa."));
    m_closeButton = new QPushButton(tr("Fechar"), foot);
    m_closeButton->setObjectName(QStringLiteral("footBtn"));
    lay->addWidget(m_importButton);
    lay->addWidget(m_closeButton);
    connect(m_importButton, &QPushButton::clicked, this, &ThemesPanel::onImportClicked);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);
    return foot;
}

void ThemesPanel::buildZoom()
{
    m_zoom = new QWidget(this);
    m_zoom->setObjectName(QStringLiteral("themesZoom"));
    m_zoom->setAttribute(Qt::WA_StyledBackground, true);
    auto* lay = new QVBoxLayout(m_zoom);
    lay->setContentsMargins(25, 14, 25, 14);
    lay->setSpacing(12);
    auto* top = new QHBoxLayout;
    top->setSpacing(18);
    const QStringList names = { tr("Escrita"), tr("Gavetas"), tr("Editor") };
    for (int i = 0; i < names.size(); ++i) {
        auto* b = new QPushButton(names.at(i), m_zoom);
        b->setObjectName(QStringLiteral("sceneTab"));
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, i]() { setScene(i); });
        m_zoomTabs.append(b);
        top->addWidget(b);
    }
    top->addStretch(1);
    m_zoomNames = new QLabel(m_zoom);
    m_zoomNames->setObjectName(QStringLiteral("zoomNames"));
    m_zoomNames->setTextFormat(Qt::RichText);
    top->addWidget(m_zoomNames);
    auto* close = new QPushButton(tr("Fechar ✕"), m_zoom);
    close->setObjectName(QStringLiteral("linkBtn"));
    close->setCursor(Qt::PointingHandCursor);
    connect(close, &QPushButton::clicked, this, [this]() { setZoomVisible(false); });
    top->addWidget(close);
    lay->addLayout(top);
    m_zoomPreview = new ComparePreview(false, m_zoom);
    m_zoomPreview->setObjectName(QStringLiteral("themeZoomPreview"));
    m_zoomPreview->onCut = [this](qreal v) { setCut(v); };
    lay->addWidget(m_zoomPreview, 0, Qt::AlignHCenter);
    lay->addStretch(1);
    m_zoom->hide();
}

// ------------------------------------------------------------------ estado

const Theme::MiraTheme* ThemesPanel::themeById(const QString& id) const
{
    if (id.isEmpty()) return nullptr;
    for (const auto& t : Theme::Manager::instance()->available())
        if (t.id == id) return &t;
    return nullptr;
}

QString ThemesPanel::shownId() const
{
    if (themeById(m_hoverId)) return m_hoverId;
    if (themeById(m_selectedId)) return m_selectedId;
    return Theme::Manager::instance()->current().id;
}

void ThemesPanel::setView(const QString& key)
{
    m_view = key;
    for (auto it = m_railItems.constBegin(); it != m_railItems.constEnd(); ++it)
        it.value()->setChecked(it.key() == key);
    m_middle->setCurrentIndex(key == QLatin1String("daynight") ? 1 : 0);
    m_hoverId.clear();
    rebuildGrid();
    refreshSide();
    refreshAutoSwitchUi();
    m_gridScroll->verticalScrollBar()->setValue(0);
}

void ThemesPanel::rebuildGrid()
{
    auto* mgr = Theme::Manager::instance();
    QList<Theme::MiraTheme> list;
    QString empty = tr("Nenhum tema nessa categoria.");
    if (m_view == QLatin1String("mine")) {
        list = mgr->customThemes();
    } else if (m_view == QLatin1String("favorites")) {
        for (const auto& t : mgr->available()) if (mgr->isFavorite(t.id)) list.append(t);
        empty = tr("Nenhum favorito ainda.\nClique no coração de um tema pra marcá-lo.");
    } else if (m_view == QLatin1String("all") || m_view == QLatin1String("daynight")) {
        list = mgr->bundledThemes();
        // Em "Todos", as recomendações de todas as categorias vêm primeiro, na ordem
        // das categorias no trilho e, dentro de cada uma, na ordem da lista.
        if (m_view == QLatin1String("all")) {
            static const char* order[] = { "light", "warm", "dark", "colorful", "estampados", "animados", "especiais" };
            QHash<QString, int> rank;
            for (const char* cat : order)
                for (const QString& id : recommended().value(QString::fromLatin1(cat)))
                    if (!rank.contains(id)) rank.insert(id, int(rank.size()));
            std::stable_sort(list.begin(), list.end(), [&rank](const Theme::MiraTheme& a, const Theme::MiraTheme& b) {
                return rank.value(a.id, INT_MAX) < rank.value(b.id, INT_MAX);
            });
        }
    } else {
        for (const auto& t : mgr->bundledThemes()) if (t.category == m_view) list.append(t);
        if (m_view == QLatin1String("especiais"))
            for (const auto& t : mgr->customThemes()) if (isSpecial(t)) list.append(t);
        // As recomendações da categoria vêm primeiro, na ordem da lista.
        const QStringList rec = recommended().value(m_view);
        std::stable_sort(list.begin(), list.end(), [&rec](const Theme::MiraTheme& a, const Theme::MiraTheme& b) {
            const int ia = rec.indexOf(a.id), ib = rec.indexOf(b.id);
            return (ia < 0 ? INT_MAX : ia) < (ib < 0 ? INT_MAX : ib);
        });
    }
    // Filtros de cima da grade: valem dentro da categoria aberta e ordenam pela
    // própria lista (o mais novo / o último usado primeiro).
    {
        const QStringList added = mgr->recentlyAdded(), used = mgr->recentlyUsed();
        int nAdded = 0, nUsed = 0;
        for (const auto& t : list) {
            if (added.contains(t.id)) ++nAdded;
            if (used.contains(t.id)) ++nUsed;
        }
        if (auto* b = m_filterChips.value(QStringLiteral("added"))) b->setText(tr("✦  Novidades  %1").arg(nAdded));
        if (auto* b = m_filterChips.value(QStringLiteral("used"))) b->setText(tr("↺  Últimos usados  %1").arg(nUsed));
        if (!m_filter.isEmpty()) {
            const QStringList& order = m_filter == QLatin1String("added") ? added : used;
            QList<Theme::MiraTheme> kept;
            for (const QString& id : order)
                for (const auto& t : list) if (t.id == id) { kept.append(t); break; }
            list = kept;
            empty = m_filter == QLatin1String("added")
                ? tr("Nenhum tema novo aqui.")
                : tr("Nenhum tema usado aqui ainda.\nOs que você aplicar aparecem nesta lista, o último primeiro.");
        }
    }
    if (!m_searchText.isEmpty()) {
        QList<Theme::MiraTheme> filtered;
        for (const auto& t : list) if (t.name.toLower().contains(m_searchText)) filtered.append(t);
        list = filtered;
        empty = tr("Nenhum tema encontrado.");
    }
    sortList(list);
    const bool newTile = (m_view == QLatin1String("mine")) && m_searchText.isEmpty();
    m_grid->setThemes(list, newTile, empty);
    m_grid->setSelected(m_selectedId);
}

void ThemesPanel::refreshCounts()
{
    auto* mgr = Theme::Manager::instance();
    const auto bundled = mgr->bundledThemes();
    QHash<QString, int> n;
    for (const auto& t : bundled) n[t.category] += 1;
    for (const auto& t : mgr->customThemes()) if (isSpecial(t)) n[QStringLiteral("especiais")] += 1;
    int fav = 0;
    for (const auto& t : mgr->available()) if (mgr->isFavorite(t.id)) ++fav;
    for (auto it = m_railItems.constBegin(); it != m_railItems.constEnd(); ++it) {
        const QString& k = it.key();
        int v = -1;
        if (k == QLatin1String("all")) v = bundled.size();
        else if (k == QLatin1String("favorites")) v = fav;
        else if (k == QLatin1String("mine")) v = mgr->customThemes().size();
        else if (k != QLatin1String("daynight")) v = n.value(k);
        it.value()->setCount(v);
    }
}

void ThemesPanel::refreshSide()
{
    auto* mgr = Theme::Manager::instance();
    const Theme::MiraTheme& cur = mgr->current();
    const Theme::MiraTheme* shown = themeById(shownId());
    if (!shown) shown = &cur;
    const bool isCur = shown->id == cur.id;

    m_preview->setThemes(cur, *shown);
    m_zoomPreview->setThemes(cur, *shown);
    m_zoomNames->setText(QStringLiteral("%1 <span style='color:%3'>|</span> %2")
                             .arg(cur.name.toHtmlEscaped(), shown->name.toHtmlEscaped(), Theme::subtleBorder()));

    m_nameLabel->setTextFormat(Qt::PlainText);
    m_nameLabel->setText(shown->name);
    tickFlicker();   // Night Session: a letra que pisca já entra certa
    // Theme Especial: o nome na fonte do tema, dourado, com o adorno embaixo.
    {
        const bool special = isSpecial(*shown);
        QFont nf(QStringLiteral("Lora"));
        nf.setPixelSize(19);
        nf.setWeight(QFont::DemiBold);
        m_nameLabel->setFont(special ? specialTitleFont(*shown, 24) : nf);
        m_nameLabel->setStyleSheet(special ? QStringLiteral("color: %1;").arg(specialGoldText().name()) : QString());
        static_cast<SpecialOrnament*>(m_specialOrnament)->setNumber(specialNumber(shown->id));
        m_specialOrnament->setVisible(special);
    }
    // Créditos embaixo do nome: quem fez o tema, quem fotografou o fundo e a
    // descrição. Cada um só aparece quando existe.
    QStringList credits;
    if (!shown->author.isEmpty())
        credits << tr("por %1").arg(shown->author.toHtmlEscaped());
    if (!shown->imageCredit.isEmpty() && !shown->backgroundImage.isEmpty()) {
        QString who = shown->imageCredit.toHtmlEscaped();
        if (!shown->imageSourceUrl.isEmpty())
            who = QStringLiteral("<a href=\"%1\" style=\"color:%2;text-decoration:none\">%3</a>")
                      .arg(shown->imageSourceUrl.toHtmlEscaped(), Theme::accentDefault(), who);
        credits << (shown->imageSource.isEmpty()
                        ? tr("Foto de %1").arg(who)
                        : tr("Foto de %1 no %2").arg(who, shown->imageSource.toHtmlEscaped()));
    }
    if (!shown->author.isEmpty() && !shown->description.isEmpty())
        credits << QStringLiteral("<i>%1</i>").arg(shown->description.toHtmlEscaped());
    m_authorLabel->setText(credits.join(QStringLiteral("<br>")));
    m_authorLabel->setVisible(!credits.isEmpty());
    m_recBadge->setText(QStringLiteral("★  ") + (isTonyPick(shown->id) ? tr("Escolha do Tony")
                                                                        : tr("Recomendação do desenvolvedor")));
    m_recBadge->setVisible(isRecommended(shown->id));
    // Temas com lore própria — recado de bastidores, clicável (abre a foto).
    if (shown->id == QLatin1String("tifu")) {
        m_loreCard->setText(tr("🐈‍⬛ Esse theme foi feito inspirado no gato preto e "
                               "calmo como a noite — Tifu, O Sábio."));
    } else if (shown->id == QLatin1String("tommy")) {
        m_loreCard->setText(tr("🐈 Esse theme foi feito inspirado na hiperatividade e "
                               "inquietação do melhor gato laranja — Tommy, O Temível."));
    }
    // Redemption: a frase é referência ao Red Dead e só faz sentido em inglês —
    // de propósito fora do tr(), igual em todos os idiomas. Não abre foto.
    const bool redemption = shown->id == QLatin1String("redemption");
    if (redemption)
        m_loreCard->setText(QStringLiteral("<i>for those who stay unshaken amidst a crash of worlds</i>"));
    // John & Mary: o cigarro é só estética; o aviso vai junto, com o número de ajuda. Não abre foto.
    const bool johnMary = shown->id == QLatin1String("anim-johnmary");
    if (johnMary)
        m_loreCard->setText(tr("Esse theme tem apenas fins estéticos e não busca incentivar o fumo. "
                               "Cigarro causa câncer e outros problemas de saúde. No Brasil, você não "
                               "está sozinho. Para obter ajuda, ligue: 136"));
    // Penina Typist (era Penina Typist; renomeado em 09/12/2026): o recorde de downloads e o
    // agradecimento à Penina Baltrusch, que fez o reel que trouxe a maior parte deles. Texto do Pe; ela
    // autorizou o nome e os links. Não abre foto: o clique vai pros links.
    const bool typist = shown->id == Typist::kThemeId;
    m_loreCard->setLinks(typist);
    if (typist) {
        const QString a = QStringLiteral("<a href=\"%1\" style=\"color:%2; text-decoration:none;\">%3</a>");
        const QString yt = a.arg(QStringLiteral("https://www.youtube.com/@peninabaltrusch"), Theme::accentDefault(),
                                 QStringLiteral("youtube.com/@peninabaltrusch"));
        const QString ig = a.arg(QStringLiteral("https://www.instagram.com/peninabaltrusch/"), Theme::accentDefault(),
                                 QStringLiteral("@peninabaltrusch"));
        m_loreCard->setText(tr("Theme celebrativo! Feito para comemorar o maior número de downloads da história do Qenna.<br>"
                               "Mas também um Theme de agradecimento à Penina! Ela foi praticamente a responsável por isso acontecer.<br><br>"
                               "A Penina é dona do canal Ficção Em Foco, que tem um conteúdo ABSURDO DE BOM. Dicas de escrita, "
                               "narrativa e até de publicação. ASSISTAM! Ela é incrível.<br>YouTube: %1<br>Instagram: %2<br><br>"
                               "Obrigado, Penina! Obrigado a todos!<br>VIDA LONGA AO QENNA!").arg(yt, ig));
    }
    m_loreCard->setCursor(redemption || johnMary || typist ? Qt::ArrowCursor : Qt::PointingHandCursor);
    m_loreCard->setVisible(shown->id == QLatin1String("tifu") || shown->id == QLatin1String("tommy") || redemption || johnMary || typist);
    const bool fav = mgr->isFavorite(shown->id);
    m_favButton->setStyleSheet(QStringLiteral("QToolButton#favBtn { color: %1; }")
                                   .arg(fav ? kFav.name() : Theme::textMuted()));

    // Contraste: texto e texto apagado contra a folha.
    auto pair = [](const Theme::MiraTheme& t) {
        const QColor ed = Theme::toColor(t.editorBackground);
        return qMakePair(ThemeScene::contrast(Theme::toColor(t.editorTextColor), ed),
                         ThemeScene::contrast(Theme::toColor(t.textMuted), ed));
    };
    const auto s = pair(*shown), u = pair(cur);
    auto val = [](double v) { return QStringLiteral("%1 · %2").arg(levelWord(v).toHtmlEscaped(), num1(v)); };
    m_dotText->setColor(Theme::toColor(shown->editorTextColor));
    m_dotMuted->setColor(Theme::toColor(shown->textMuted));
    m_contrastText->setText(val(s.first));
    m_contrastMuted->setText(val(s.second));
    m_contrastTextUsing->setText(isCur ? QString() : tr("em uso %1").arg(num1(u.first)));
    m_contrastMutedUsing->setText(isCur ? QString() : tr("em uso %1").arg(num1(u.second)));

    // Parecidos com este
    QList<QPair<double, const Theme::MiraTheme*>> ranked;
    for (const auto& t : mgr->available())
        if (t.id != shown->id) ranked.append({ ThemeScene::distance(*shown, t), &t });
    std::partial_sort(ranked.begin(), ranked.begin() + qMin<qsizetype>(4, ranked.size()), ranked.end(),
                      [](const auto& a, const auto& b) { return a.first < b.first; });
    QList<Theme::MiraTheme> sims;
    for (int i = 0; i < qMin<qsizetype>(4, ranked.size()); ++i) sims.append(*ranked.at(i).second);
    m_similar->setThemes(sims);

    m_applyButton->setEnabled(!isCur);
    m_applyButton->setText(isCur ? tr("Em uso") : tr("Aplicar"));
    m_customizeButton->setText(mgr->isCustom(shown->id) ? tr("Editar") : tr("Personalizar"));
    refreshAnim();
}

void ThemesPanel::refreshFooter()
{
    m_usingLabel->setText(QStringLiteral("%1&nbsp;&nbsp;<b style='color:%2'>%3</b>")
                              .arg(tr("Em uso:").toHtmlEscaped(), Theme::textBright(),
                                   Theme::Manager::instance()->current().name.toHtmlEscaped()));
}

void ThemesPanel::setScene(int scene)
{
    m_scene = scene;
    for (int i = 0; i < m_sceneTabs.size(); ++i) m_sceneTabs.at(i)->setChecked(i == scene);
    for (int i = 0; i < m_zoomTabs.size(); ++i) m_zoomTabs.at(i)->setChecked(i == scene);
    m_preview->setScene(scene);
    m_zoomPreview->setScene(scene);
}

void ThemesPanel::setCut(qreal cut)
{
    // A linha fica no mesmo lugar ao trocar de tema ou de cena, e vale nas duas prévias.
    m_cut = cut;
    m_preview->setCut(cut);
    m_zoomPreview->setCut(cut);
}

void ThemesPanel::setZoomVisible(bool on)
{
    if (on) {
        m_zoom->setGeometry(rect());
        const int w = m_zoom->width() - 50;
        const int maxH = m_zoom->height() - 14 * 2 - 40 - 12;
        int h = qRound(w * ThemeScene::kSceneH / ThemeScene::kSceneW);
        int ww = w;
        if (h > maxH) { h = maxH; ww = qRound(h * ThemeScene::kSceneW / ThemeScene::kSceneH); }
        m_zoomPreview->setFixedSize(ww, h);
        m_zoom->show();
        m_zoom->raise();
        m_zoom->setFocus();
    } else {
        m_zoom->hide();
    }
}

void ThemesPanel::selectId(const QString& id)
{
    m_selectedId = id;
    m_hoverId.clear();
    m_hoverTimer->stop();
    m_grid->setSelected(id);
    refreshSide();
    refreshAutoSwitchUi();
}

void ThemesPanel::onGridHover(const QString& id)
{
    if (!id.isEmpty()) {
        m_hoverTimer->stop();
        if (m_hoverId != id) {
            m_hoverId = id;
            refreshSide();
        }
    } else if (!m_hoverId.isEmpty()) {
        m_hoverTimer->start(140);
    }
}

void ThemesPanel::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && m_zoom && m_zoom->isVisible()) {
        setZoomVisible(false);
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}

void ThemesPanel::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    if (m_zoom && m_zoom->isVisible()) setZoomVisible(true);
}

// ------------------------------------------------------------------ ações

void ThemesPanel::showMoreMenu()
{
    const QString id = shownId();
    auto* mgr = Theme::Manager::instance();
    const bool custom = mgr->isCustom(id);
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);
    auto select = [this, id]() { m_selectedId = id; m_hoverId.clear(); };
    connect(menu->addAction(tr("Editar uma cópia")), &QAction::triggered, this, [this, select]() { select(); onDuplicateClicked(); });
    QAction* exp = menu->addAction(tr("Exportar"));
    // Exportar só tema personalizado: quem recebe já tem todos os padrões.
    // Pra compartilhar um padrão, edite uma cópia e exporte a cópia.
    exp->setEnabled(custom);
    if (!custom) exp->setToolTip(tr("Só temas seus. Pra compartilhar este, edite uma cópia e exporte a cópia."));
    connect(exp, &QAction::triggered, this, [this, select]() { select(); onExportClicked(); });
    if (custom) {
        menu->addSeparator();
        connect(menu->addAction(tr("Excluir")), &QAction::triggered, this, [this, select]() { select(); onDeleteClicked(); });
    }
    menu->ensurePolished();
    const QSize sz = menu->sizeHint();
    menu->popup(m_moreButton->mapToGlobal(QPoint(0, -sz.height() - 6)));
}

void ThemesPanel::onApplyClicked()
{
    const QString id = shownId();
    if (id.isEmpty() || id == Theme::Manager::instance()->current().id) return;
    m_selectedId = id;
    m_hoverId.clear();
    Theme::Manager::instance()->setCurrent(id);
}

void ThemesPanel::showCatPhoto(const QString& id)
{
    const bool tifu = id == QLatin1String("tifu");
    if (!tifu && id != QLatin1String("tommy")) return;
    const Theme::MiraTheme* t = themeById(id);
    // Duas fotos de cada: o primeiro clique mostra sempre a principal (Tifu
    // contemplativo, Tommy de olhar "Temível"), depois alterna com a segunda.
    // Contagem só da sessão.
    static int clicks[2] = { 0, 0 };
    const bool first = clicks[tifu ? 0 : 1]++ % 2 == 0;
    const QString base = tifu ? QStringLiteral(":/app/cat-tifu") : QStringLiteral(":/app/cat-tommy");
    new CatPhotoOverlay(this,
                        base + (first ? QStringLiteral(".jpg") : QStringLiteral("-2.jpg")),
                        tifu ? tr("Tifu, O Sábio") : tr("Tommy, O Temível"),
                        Theme::toColor(t ? t->accentDefault : Theme::accentDefault()));
}

void ThemesPanel::onNewClicked()
{
    // Tema em branco a partir do primeiro padrão.
    auto* mgr = Theme::Manager::instance();
    Theme::MiraTheme base = mgr->bundledThemes().value(0);
    base.bundled = false;
    base.id = mgr->uniqueCustomId();
    base.name = tr("Novo tema");

    ThemeEditorDialog dlg(base, this);
    if (dlg.exec() == QDialog::Accepted) {
        const QString id = mgr->upsertCustom(dlg.theme());
        m_selectedId = id;
        setView(QStringLiteral("mine"));
    }
}

void ThemesPanel::onDuplicateClicked()
{
    const Theme::MiraTheme* found = themeById(m_selectedId);
    if (!found) return;
    auto* mgr = Theme::Manager::instance();
    Theme::MiraTheme copy = *found;
    copy.bundled = false;
    copy.id = mgr->uniqueCustomId();
    copy.name = tr("%1 (cópia)").arg(found->name);

    ThemeEditorDialog dlg(copy, this);
    if (dlg.exec() == QDialog::Accepted) {
        const QString id = mgr->upsertCustom(dlg.theme());
        m_selectedId = id;
        setView(QStringLiteral("mine"));
    }
}

void ThemesPanel::onEditClicked()
{
    auto* mgr = Theme::Manager::instance();
    if (!mgr->isCustom(m_selectedId)) return;
    const Theme::MiraTheme* found = themeById(m_selectedId);
    if (!found) return;
    ThemeEditorDialog dlg(*found, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_selectedId = mgr->upsertCustom(dlg.theme());
        rebuildGrid();
        refreshSide();
    }
}

void ThemesPanel::onDeleteClicked()
{
    auto* mgr = Theme::Manager::instance();
    if (!mgr->isCustom(m_selectedId)) return;
    const auto answer = QMessageBox::question(
        this, tr("Excluir tema"),
        tr("Excluir este tema personalizado? Esta ação não pode ser desfeita."),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;
    mgr->removeCustom(m_selectedId);
    m_selectedId = mgr->current().id;
    rebuildGrid();
    refreshSide();
}

void ThemesPanel::onExportClicked()
{
    auto* mgr = Theme::Manager::instance();
    if (!mgr->isCustom(m_selectedId)) return;
    const Theme::MiraTheme* found = themeById(m_selectedId);
    if (!found) return;

    ThemeExportDialog meta(*found, this);
    if (meta.exec() != QDialog::Accepted) return;

    Theme::MiraTheme out = meta.theme();

    // Identidade estável do tema, criada na primeira exportação e mantida pra
    // sempre — é por ela que uma atualização do mesmo tema é reconhecida como
    // atualização, e não como um tema novo.
    if (out.uuid.isEmpty())
        out.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);

    // Cada exportação conta como uma publicação: quem receber duas versões do
    // mesmo tema precisa saber qual é a mais recente.
    out.themeVersion = qMax(1, found->themeVersion + 1);
    out.minAppVersion = QStringLiteral(APP_VERSION);

    const QString startDir = QDir::cleanPath(
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
        + QLatin1Char('/') + ThemePackage::suggestedFileName(out));

    const QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar tema"), startDir, ThemePackage::fileFilter());
    if (path.isEmpty()) return;

    QString error;
    if (!ThemePackage::exportToFile(out, path, &error)) {
        QMessageBox::warning(this, tr("Exportar tema"), error);
        return;
    }

    // Só grava os metadados no tema local depois que o arquivo saiu: se a
    // escrita falhar, o tema fica como estava e a versão não avança à toa.
    mgr->upsertCustom(out);
    rebuildGrid();

    QMessageBox::information(
        this, tr("Tema exportado"),
        tr("“%1” foi salvo em:\n%2\n\nEsse arquivo pode ser enviado pra qualquer pessoa que use o Qenna.")
            .arg(out.name, QDir::toNativeSeparators(path)));
}

void ThemesPanel::onImportClicked()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Importar tema"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        ThemePackage::fileFilter());
    if (path.isEmpty()) return;

    QString error;
    ThemePackage::ImportResult result;
    if (!ThemePackage::importFromFile(path, &result, &error)) {
        QMessageBox::warning(this, tr("Importar tema"), error);
        return;
    }

    auto* mgr = Theme::Manager::instance();

    // Já temos esse mesmo tema? A comparação é por uuid, não por nome: o nome
    // pode ter sido mudado dos dois lados e continua sendo o mesmo tema.
    const QList<Theme::MiraTheme> customs = mgr->customThemes();
    const Theme::MiraTheme* existing = nullptr;
    for (const auto& t : customs) {
        if (!t.uuid.isEmpty() && t.uuid == result.theme.uuid) { existing = &t; break; }
    }

    // Resumo do que está entrando — é aqui que o crédito de quem fez aparece,
    // antes de o tema virar mais um card no grid sem dono.
    QString summary = tr("<b>%1</b>").arg(result.theme.name.toHtmlEscaped());
    if (!result.theme.author.isEmpty())
        summary += tr("<br>por %1").arg(result.theme.author.toHtmlEscaped());
    if (!result.theme.description.isEmpty())
        summary += QStringLiteral("<br><i>%1</i>").arg(result.theme.description.toHtmlEscaped());
    if (!result.theme.license.isEmpty()) {
        summary += QStringLiteral("<br><br>%1").arg(
            tr("Licença: %1").arg(ThemePackage::licenseDisplayName(result.theme.license).toHtmlEscaped()));
    }
    if (!result.theme.authorContact.isEmpty())
        summary += QStringLiteral("<br>%1").arg(result.theme.authorContact.toHtmlEscaped());

    QMessageBox box(this);
    box.setWindowTitle(tr("Importar tema"));
    box.setTextFormat(Qt::RichText);
    box.setIcon(QMessageBox::NoIcon);

    QPushButton* replaceBtn = nullptr;
    QPushButton* keepBothBtn = nullptr;
    if (existing) {
        box.setText(summary + QStringLiteral("<br><br>") +
                    tr("Você já tem este tema (versão %1). O arquivo traz a versão %2.")
                        .arg(existing->themeVersion).arg(result.theme.themeVersion));
        replaceBtn = box.addButton(tr("Substituir"), QMessageBox::AcceptRole);
        keepBothBtn = box.addButton(tr("Manter os dois"), QMessageBox::ActionRole);
        box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
        box.setDefaultButton(replaceBtn);
    } else {
        box.setText(summary);
        replaceBtn = box.addButton(tr("Importar"), QMessageBox::AcceptRole);
        box.addButton(tr("Cancelar"), QMessageBox::RejectRole);
        box.setDefaultButton(replaceBtn);
    }
    box.exec();

    const QAbstractButton* clicked = box.clickedButton();
    if (clicked != replaceBtn && clicked != keepBothBtn) return;

    Theme::MiraTheme incoming = result.theme;
    if (existing && clicked == replaceBtn) {
        // Substituição: fica no lugar do que já existia, mantendo o id local
        // (assim continua sendo o mesmo card, e segue aplicado se estiver em uso).
        incoming.id = existing->id;
    } else {
        incoming.id = mgr->uniqueCustomId();
        if (existing) {
            // "Manter os dois" precisa de uuid novo, senão as duas cópias
            // continuam sendo "o mesmo tema" e uma próxima importação não
            // saberia qual atualizar.
            incoming.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
            incoming.name = tr("%1 (cópia)").arg(incoming.name);
        }
    }

    m_selectedId = mgr->upsertCustom(incoming);
    setView(QStringLiteral("mine"));

    if (!result.warning.isEmpty())
        QMessageBox::information(this, tr("Importar tema"), result.warning);
}

// ------------------------------------------------------------------ sinais

void ThemesPanel::onThemeChanged()
{
    applyStyle();
    m_grid->update();
    for (auto* it : std::as_const(m_railItems)) it->update();
    refreshSide();
    refreshFooter();
}

void ThemesPanel::onCustomThemesChanged()
{
    refreshCounts();
    rebuildGrid();
    refreshSide();
}

void ThemesPanel::onFavoritesChanged()
{
    refreshCounts();
    if (m_view == QLatin1String("favorites")) rebuildGrid();
    else m_grid->update();
    refreshSide();
}

void ThemesPanel::onSearchTextChanged(const QString& text)
{
    m_searchText = text.trimmed().toLower();
    // Buscar a partir do Dia e noite leva pra grade de todos.
    if (m_view == QLatin1String("daynight") && !m_searchText.isEmpty()) {
        setView(QStringLiteral("all"));
        return;
    }
    rebuildGrid();
}

void ThemesPanel::onAutoSwitchToggled(bool checked)
{
    if (m_syncingAutoSwitchUi) return;
    m_autoSwitchBody->setVisible(checked);

    auto* mgr = Theme::Manager::instance();
    Theme::AutoSwitchConfig cfg = mgr->autoSwitchConfig();
    if (!checked) {
        cfg.enabled = false;
        mgr->setAutoSwitchConfig(cfg);
        return;
    }
    // Só liga de verdade quando os dois papéis já estão atribuídos — senão o
    // checkbox fica marcado (corpo expandido) esperando a atribuição.
    if (!cfg.dayThemeId.isEmpty() && !cfg.nightThemeId.isEmpty()) {
        cfg.enabled = true;
        mgr->setAutoSwitchConfig(cfg);
    }
}

void ThemesPanel::onDayRoleToggled(bool checked)
{
    if (m_syncingAutoSwitchUi || m_selectedId.isEmpty()) return;
    auto* mgr = Theme::Manager::instance();
    Theme::AutoSwitchConfig cfg = mgr->autoSwitchConfig();
    if (checked) {
        cfg.dayThemeId = m_selectedId;
        if (cfg.nightThemeId == m_selectedId) cfg.nightThemeId.clear();
    } else if (cfg.dayThemeId == m_selectedId) {
        cfg.dayThemeId.clear();
    }
    cfg.enabled = m_autoSwitchCheck->isChecked()
        && !cfg.dayThemeId.isEmpty() && !cfg.nightThemeId.isEmpty();
    mgr->setAutoSwitchConfig(cfg);
}

void ThemesPanel::onNightRoleToggled(bool checked)
{
    if (m_syncingAutoSwitchUi || m_selectedId.isEmpty()) return;
    auto* mgr = Theme::Manager::instance();
    Theme::AutoSwitchConfig cfg = mgr->autoSwitchConfig();
    if (checked) {
        cfg.nightThemeId = m_selectedId;
        if (cfg.dayThemeId == m_selectedId) cfg.dayThemeId.clear();
    } else if (cfg.nightThemeId == m_selectedId) {
        cfg.nightThemeId.clear();
    }
    cfg.enabled = m_autoSwitchCheck->isChecked()
        && !cfg.dayThemeId.isEmpty() && !cfg.nightThemeId.isEmpty();
    mgr->setAutoSwitchConfig(cfg);
}

void ThemesPanel::onAutoSwitchTimeChanged()
{
    if (m_syncingAutoSwitchUi) return;
    auto* mgr = Theme::Manager::instance();
    Theme::AutoSwitchConfig cfg = mgr->autoSwitchConfig();
    cfg.dayStart = m_dayStartEdit->time();
    cfg.nightStart = m_nightStartEdit->time();
    mgr->setAutoSwitchConfig(cfg);
}

void ThemesPanel::onAutoSwitchConfigChanged()
{
    const auto& cfg = Theme::Manager::instance()->autoSwitchConfig();
    // Desligamento externo de verdade (override manual de tema ou exclusão do
    // tema de um papel) — os dois ids continuam preenchidos mas enabled caiu
    // sozinho. Atribuição incompleta de papéis (algum id vazio, no meio do
    // fluxo de configuração) não deve recolher o painel.
    if (!cfg.enabled && m_autoSwitchCheck->isChecked()
        && !cfg.dayThemeId.isEmpty() && !cfg.nightThemeId.isEmpty()) {
        m_syncingAutoSwitchUi = true;
        m_autoSwitchCheck->setChecked(false);
        m_syncingAutoSwitchUi = false;
    }
    m_autoSwitchBody->setVisible(m_autoSwitchCheck->isChecked());
    refreshAutoSwitchUi();
    m_grid->update();
}

void ThemesPanel::refreshAutoSwitchUi()
{
    if (!m_autoSwitchCheck) return;
    const auto* mgr = Theme::Manager::instance();
    const auto& cfg = mgr->autoSwitchConfig();

    m_syncingAutoSwitchUi = true;

    const Theme::MiraTheme* dayTheme = themeById(cfg.dayThemeId);
    const Theme::MiraTheme* nightTheme = themeById(cfg.nightThemeId);
    m_dayRoleCheck->setChecked(!m_selectedId.isEmpty() && m_selectedId == cfg.dayThemeId);
    m_nightRoleCheck->setChecked(!m_selectedId.isEmpty() && m_selectedId == cfg.nightThemeId);
    m_dayThemeLabel->setText(dayTheme
        ? tr("— %1").arg(dayTheme->name)
        : tr("— nenhum tema definido"));
    m_nightThemeLabel->setText(nightTheme
        ? tr("— %1").arg(nightTheme->name)
        : tr("— nenhum tema definido"));
    const Theme::MiraTheme* sel = themeById(m_selectedId);
    m_roleHint->setText(tr("Diurno e Noturno valem pro tema selecionado, o da prévia à direita (agora: %1). "
                           "Pra escolher outro, clique nele em Todos ou numa categoria e volte aqui.")
                            .arg(sel ? sel->name : QStringLiteral("—")));
    m_dayStartEdit->setTime(cfg.dayStart);
    m_nightStartEdit->setTime(cfg.nightStart);

    m_syncingAutoSwitchUi = false;
}

void ThemesPanel::applyStyle()
{
    const QColor acc = Theme::toColor(Theme::accentDefault());
    auto accentAlpha = [&acc](qreal a) {
        return QStringLiteral("rgba(%1,%2,%3,%4)").arg(acc.red()).arg(acc.green()).arg(acc.blue()).arg(a);
    };
    setStyleSheet(Theme::qss(QStringLiteral(R"(
        #themesPanel { background: %1; }
        #themesRail, #themesSide, #themesFooter, #themesZoom { background: %1; }
        #autoSwitchWrap { background: %5; }
        #themesPanel QLabel { color: %2; }
        QLabel#railTitle { color: %3; font-size: 17px; font-weight: 600; }
        QLineEdit#themesSearch {
            background: %10; color: %3; border: 1px solid %6;
            border-radius: @radius-control; padding: 6px 8px; font-size: 12px;
        }
        QLineEdit#themesSearch:focus { border-color: %11; }
        QFrame#railSep { background: %8; border: none; }
        QScrollArea#themesGridScroll { background: %5; border: none; }
        QScrollArea#themesSideScroll, #themesSideBody { background: %1; border: none; }
        #themeFilterBar { background: %5; }
        QPushButton#themeFilterChip {
            background: transparent; color: %4; border: 1px solid %8;
            border-radius: 12px; padding: 4px 12px; font-size: 12px;
        }
        QPushButton#themeFilterChip:hover { color: %3; border-color: %6; }
        QPushButton#themeFilterChip:checked { color: %9; background: %12; border-color: %13; font-weight: 600; }
        QPushButton#sceneTab {
            background: transparent; border: none; border-bottom: 2px solid transparent;
            color: %4; font-size: 12px; padding: 2px 0px 6px 0px;
        }
        QPushButton#sceneTab:hover { color: %3; }
        QPushButton#sceneTab:checked { color: %3; border-bottom: 2px solid %9; }
        QLabel#themeName { color: %3; }
        QToolButton#favBtn { border: none; background: transparent; font-size: 17px; padding: 0px 2px; }
        QLabel#sectionHead { color: %4; }
        QLabel#themeAuthor { color: %4; font-size: 12px; }
        QLabel#recBadge {
            color: %9; background: %12; border: 1px solid %13;
            border-radius: @radius-control; padding: 3px 9px; font-size: 11px; font-weight: 600;
        }
        QLabel#loreCard {
            color: %2; background: transparent; border: 1px solid %8;
            border-radius: @radius-control; padding: 8px 10px; font-size: 12px;
        }
        QLabel#loreCard:hover { color: %3; background: %12; border-color: %13; }
        QLabel#cfKey { color: %4; font-size: 12px; }
        QLabel#cfVal { color: %3; font-size: 12px; }
        QLabel#cfUsing { color: %4; font-size: 11px; }
        QPushButton#applyBtn {
            background: %9; color: %5; border: 1px solid %9; border-radius: @radius-control;
            padding: 6px 14px; font-size: 13px; font-weight: 600;
        }
        QPushButton#applyBtn:disabled { background: transparent; color: %4; border-color: %6; }
        QPushButton#customizeBtn {
            background: transparent; color: %3; border: 1px solid %6; border-radius: @radius-control;
            padding: 6px 14px; font-size: 13px; font-weight: 600;
        }
        QPushButton#customizeBtn:hover { background: %7; border-color: %9; }
        QToolButton#moreBtn {
            border: none; background: transparent; color: %4; font-size: 17px;
            padding: 2px 10px; border-radius: @radius-control;
        }
        QToolButton#moreBtn:hover { color: %3; background: %7; }
        QPushButton#footBtn {
            background: transparent; color: %2; border: 1px solid %6;
            border-radius: @radius-control; padding: 6px 12px; font-size: 12px;
        }
        QPushButton#footBtn:hover { border-color: %11; color: %3; }
        QLabel#usingLabel { color: %4; font-size: 12px; }
        QLabel#zoomNames { color: %4; font-size: 12px; }
        QPushButton#linkBtn {
            background: transparent; border: none; color: %4; font-size: 12px;
            padding: 6px 8px; border-radius: @radius-control;
        }
        QPushButton#linkBtn:hover { color: %3; background: %7; }
        #animWrap QCheckBox { color: %2; font-size: 12px; spacing: 6px; }
        #animWrap QPushButton#themeFilterChip:disabled { color: %8; border-color: %8; }
        QLabel#animKey { color: %4; font-size: 11px; }
        QLabel#animNote { color: %4; font-size: 11px; font-style: italic; }
        #autoSwitchWrap QLabel { font-size: 12px; }
        #autoSwitchWrap QCheckBox { color: %2; font-size: 12px; spacing: 6px; }
        #autoSwitchWrap QLabel#dayNightTitle { color: %3; font-size: 17px; font-weight: 600; }
        #autoSwitchWrap QCheckBox#autoSwitchMasterCheck { font-weight: 600; }
        #autoSwitchWrap QLabel#autoSwitchRoleLabel { color: %4; font-size: 12px; }
        #autoSwitchWrap QTimeEdit {
            background: %1; color: %2; border: 1px solid %6;
            border-radius: @radius-control; padding: 2px 6px; font-size: 12px;
        }
    )")).arg(
        Theme::chromeBackground(),     // 1
        Theme::textPrimary(),       // 2
        Theme::textBright(),        // 3
        Theme::textMuted(),         // 4
        Theme::panelBackground(),   // 5
        Theme::panelBorder(),       // 6
        Theme::hoverOverlay(),      // 7
        Theme::subtleBorder(),      // 8
        Theme::accentDefault(),     // 9
        Theme::inputBackground(),   // 10
        Theme::accentInfo(),        // 11
        accentAlpha(0.12),          // 12 — fundo do selo de recomendação
        accentAlpha(0.35)           // 13 — borda do selo
    ));
    if (m_searchIcon) {
        const QColor mu = Theme::toColor(Theme::textMuted());
        m_searchIcon->setIcon(IconUtils::loadToolbarIcon(QStringLiteral(":/icons/search.svg"), mu, mu, mu, QSize(14, 14)));
    }
    // Viewport não herda o fundo da QScrollArea (ver memória do projeto).
    if (m_gridScroll) {
        m_gridScroll->viewport()->setStyleSheet(
            QStringLiteral("QWidget#qt_scrollarea_viewport { background: %1; }").arg(Theme::panelBackground()));
    }
    if (m_sideScroll) {
        m_sideScroll->viewport()->setStyleSheet(
            QStringLiteral("QWidget#qt_scrollarea_viewport { background: %1; }").arg(Theme::chromeBackground()));
    }
}

// ---------------------------------------------------------------- temas Animados

QWidget* ThemesPanel::buildAnimSection(QWidget* side)
{
    m_animWrap = new QWidget(side);
    m_animWrap->setObjectName(QStringLiteral("animWrap"));
    auto* v = new QVBoxLayout(m_animWrap);
    v->setContentsMargins(0, 4, 0, 0);
    v->setSpacing(6);
    v->addWidget(sectionHead(tr("Animação"), m_animWrap));

    auto chips = [this](const QList<QPair<QString, QString>>& items, QList<QPushButton*>& out,
                        const std::function<void(AnimBg::Config&, const QString&)>& apply) {
        auto* row = new QHBoxLayout;
        row->setSpacing(6);
        for (const auto& it : items) {
            auto* b = new QPushButton(it.second, m_animWrap);
            b->setObjectName(QStringLiteral("themeFilterChip"));
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            b->setProperty("animValue", it.first);
            const QString val = it.first;
            connect(b, &QPushButton::clicked, this, [this, apply, val]() { editAnim([&](AnimBg::Config& c) { apply(c, val); }); });
            out.append(b);
            row->addWidget(b);
        }
        row->addStretch(1);
        return row;
    };
    auto key = [this](const QString& text) {
        auto* l = new QLabel(text, m_animWrap);
        l->setObjectName(QStringLiteral("animKey"));
        return l;
    };

    v->addWidget(key(tr("Hora")));
    v->addLayout(chips({ { QStringLiteral("theme"), tr("Do tema") }, { QStringLiteral("day"), tr("Dia") },
                         { QStringLiteral("dusk"), tr("Entardecer") }, { QStringLiteral("night"), tr("Noite") } },
                       m_todButtons, [](AnimBg::Config& c, const QString& v) { c.tod = v; }));
    // Hora real: a luz da mesa acompanha o relógio (caixinha, pra hora não virar cinco pílulas)
    m_realCheck = new QCheckBox(tr("Hora real (a luz acompanha o relógio)"), m_animWrap);
    m_realCheck->setCursor(Qt::PointingHandCursor);
    connect(m_realCheck, &QCheckBox::toggled, this, [this](bool on) {
        editAnim([&](AnimBg::Config& c) { c.tod = on ? QStringLiteral("real") : QStringLiteral("theme"); });
    });
    v->addWidget(m_realCheck);
    m_animNote = new QLabel(tr("Este tema tem a própria luz."), m_animWrap);
    m_animNote->setObjectName(QStringLiteral("animNote"));
    v->addWidget(m_animNote);

    v->addWidget(key(tr("Chuva")));
    v->addLayout(chips({ { QStringLiteral("none"), tr("Nenhuma") }, { QStringLiteral("drizzle"), tr("Garoa") },
                         { QStringLiteral("rain"), tr("Chuva") }, { QStringLiteral("storm"), tr("Tempestade") } },
                       m_rainButtons, [](AnimBg::Config& c, const QString& v) { c.rain = v; }));

    // Camadas por cima: caixinhas, não pílulas (seis numa linha seria demais).
    v->addWidget(key(tr("Camadas")));
    auto* grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(4);
    const QList<QPair<QString, QString>> extras = {
        { QStringLiteral("stars"), tr("Estrelas") }, { QStringLiteral("fog"), tr("Neblina") }, { QStringLiteral("leaves"), tr("Folhas") },
        { QStringLiteral("petals"), tr("Pétalas") }, { QStringLiteral("fireflies"), tr("Vaga-lumes") }, { QStringLiteral("snow"), tr("Neve") } };
    for (int i = 0; i < extras.size(); ++i) {
        auto* cb = new QCheckBox(extras.at(i).second, m_animWrap);
        cb->setCursor(Qt::PointingHandCursor);
        cb->setProperty("animValue", extras.at(i).first);
        const QString id = extras.at(i).first;
        connect(cb, &QCheckBox::toggled, this, [this, id](bool on) {
            editAnim([&](AnimBg::Config& c) {
                c.extras.removeAll(id);
                if (on) c.extras.append(id);
            });
        });
        m_extraChecks.append(cb);
        grid->addWidget(cb, i / 3, i % 3);
    }
    grid->setColumnStretch(3, 1);
    v->addLayout(grid);

    m_animReset = new QPushButton(tr("Voltar ao padrão do tema"), m_animWrap);
    m_animReset->setObjectName(QStringLiteral("linkBtn"));
    m_animReset->setCursor(Qt::PointingHandCursor);
    connect(m_animReset, &QPushButton::clicked, this, [this]() {
        const QString id = shownId();
        if (!id.isEmpty()) AnimBg::resetConfig(id);
    });
    auto* resetRow = new QHBoxLayout;
    resetRow->setContentsMargins(-8, 0, 0, 0);
    resetRow->addWidget(m_animReset);
    resetRow->addStretch(1);
    v->addLayout(resetRow);

    // A prévia anda sozinha enquanto um tema Animado está à mostra.
    m_animTimer = new QTimer(this);
    m_animTimer->setInterval(33);
    connect(m_animTimer, &QTimer::timeout, this, [this]() {
        if (m_preview && m_preview->isVisible()) m_preview->update();
        if (m_zoomPreview && m_zoomPreview->isVisible()) m_zoomPreview->update();
    });
    connect(AnimBg::Notifier::instance(), &AnimBg::Notifier::changed, this, [this]() {
        refreshAnim();
        if (m_grid) m_grid->update();
    });
    m_animWrap->hide();
    return m_animWrap;
}

// ---------------------------------------------------------------- Themes Especiais: Penina Typist

namespace {

// Bolinha de cor do Personalizar do Typist. "custom" = a última, que abre o
// seletor de cor (e mostra a cor escolhida quando ela não é de nenhuma amostra).
class TypSwatch : public QAbstractButton {
public:
    TypSwatch(const QString& value, const QColor& color, bool custom, QWidget* parent)
        : QAbstractButton(parent), m_value(value), m_color(color), m_custom(custom)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(24, 24);
    }
    QString value() const { return m_value; }
    void setColor(const QColor& c) { m_color = c; update(); }
    bool isCustom() const { return m_custom; }
    QSize sizeHint() const override { return QSize(24, 24); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(3.5, 3.5, -3.5, -3.5);
        const QColor ring = QColor(Theme::selectionRing());
        const QColor muted = QColor(Theme::textMuted());
        if (m_custom && !m_color.isValid()) {
            // ainda sem cor: um círculo tracejado com um +
            QPen pn(muted, 1.2, Qt::DashLine);
            p.setPen(pn);
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(r);
            p.setPen(QPen(muted, 1.4, Qt::SolidLine, Qt::RoundCap));
            const QPointF c = r.center();
            p.drawLine(c + QPointF(-3.5, 0), c + QPointF(3.5, 0));
            p.drawLine(c + QPointF(0, -3.5), c + QPointF(0, 3.5));
        } else {
            p.setPen(QPen(QColor(0, 0, 0, 70), 1));
            p.setBrush(m_color);
            p.drawEllipse(r);
            if (m_custom) {
                // a escolhida à mão leva um + pequeno no canto
                p.setPen(QPen(m_color.lightnessF() > 0.55 ? QColor(0, 0, 0, 150) : QColor(255, 255, 255, 200), 1.2, Qt::SolidLine, Qt::RoundCap));
                const QPointF c = r.center();
                p.drawLine(c + QPointF(-2.5, 0), c + QPointF(2.5, 0));
                p.drawLine(c + QPointF(0, -2.5), c + QPointF(0, 2.5));
            }
        }
        if (isChecked() || underMouse()) {
            QColor rc = ring;
            if (!isChecked()) rc.setAlphaF(0.45);
            p.setPen(QPen(rc, 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QRectF(rect()).adjusted(1, 1, -1, -1));
        }
    }
    void enterEvent(QEnterEvent* e) override { QAbstractButton::enterEvent(e); update(); }
    void leaveEvent(QEvent* e) override { QAbstractButton::leaveEvent(e); update(); }

private:
    QString m_value;
    QColor m_color;
    bool m_custom = false;
};

} // namespace

QWidget* ThemesPanel::buildTypistSection(QWidget* side)
{
    m_typistWrap = new QWidget(side);
    m_typistWrap->setObjectName(QStringLiteral("animWrap"));
    auto* v = new QVBoxLayout(m_typistWrap);
    v->setContentsMargins(0, 4, 0, 0);
    v->setSpacing(6);
    v->addWidget(sectionHead(tr("Mesa e máquina"), m_typistWrap));

    auto key = [this](const QString& text) {
        auto* l = new QLabel(text, m_typistWrap);
        l->setObjectName(QStringLiteral("animKey"));
        return l;
    };
    auto edit = [](const std::function<void(Typist::Look&)>& change) {
        Typist::Look l = Typist::look();
        change(l);
        Typist::setLook(l);
    };
    // Uma fileira de bolinhas: as amostras e, no fim, a cor escolhida à mão.
    auto swatches = [this, edit](const QList<Typist::Preset>& presets, QList<QAbstractButton*>& out,
                                 const std::function<void(Typist::Look&, const QString&)>& apply,
                                 const std::function<QString()>& current, const QString& pickTitle) {
        auto* row = new QHBoxLayout;
        row->setSpacing(2);
        for (const Typist::Preset& pr : presets) {
            auto* b = new TypSwatch(pr.id, QColor(pr.color), false, m_typistWrap);
            b->setToolTip(pr.name);
            const QString val = pr.id;
            connect(b, &QAbstractButton::clicked, this, [edit, apply, val]() { edit([&](Typist::Look& l) { apply(l, val); }); });
            out.append(b);
            row->addWidget(b);
        }
        auto* custom = new TypSwatch(QString(), QColor(), true, m_typistWrap);
        custom->setToolTip(tr("Escolher outra cor"));
        connect(custom, &QAbstractButton::clicked, this, [this, edit, apply, current, pickTitle]() {
            const QString cur = current();
            const QColor start = cur.startsWith(QLatin1Char('#')) ? QColor(cur) : QColor(QStringLiteral("#806040"));
            const QColor c = ColorPopover::getColor(start, this, pickTitle);
            if (c.isValid()) edit([&](Typist::Look& l) { apply(l, c.name()); });
            refreshTypist();
        });
        out.append(custom);
        row->addWidget(custom);
        row->addStretch(1);
        return row;
    };
    auto chips = [this, edit](const QList<QPair<QString, QString>>& items, QList<QPushButton*>& out,
                              const std::function<void(Typist::Look&, const QString&)>& apply) {
        auto* row = new QHBoxLayout;
        row->setSpacing(6);
        for (const auto& it : items) {
            auto* b = new QPushButton(it.second, m_typistWrap);
            b->setObjectName(QStringLiteral("themeFilterChip"));
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            b->setProperty("typValue", it.first);
            const QString val = it.first;
            connect(b, &QPushButton::clicked, this, [edit, apply, val]() { edit([&](Typist::Look& l) { apply(l, val); }); });
            out.append(b);
            row->addWidget(b);
        }
        row->addStretch(1);
        return row;
    };

    m_typMachineKey = key(QString());
    v->addWidget(m_typMachineKey);
    v->addLayout(swatches(Typist::machinePresets(), m_typMachine, [](Typist::Look& l, const QString& c) {
        for (const Typist::Preset& p : Typist::machinePresets()) if (p.id == c) { l.machine = p.color; return; }
        l.machine = c;
    }, [] { return Typist::look().machine; }, tr("Cor da máquina")));

    m_typPaperKey = key(QString());
    v->addWidget(m_typPaperKey);
    v->addLayout(swatches(Typist::paperPresets(), m_typPaper, [](Typist::Look& l, const QString& c) {
        for (const Typist::Preset& p : Typist::paperPresets()) if (p.id == c) { l.paper = p.color; return; }
        l.paper = c;
    }, [] { return Typist::look().paper; }, tr("Cor da folha")));

    m_typDeskKey = key(QString());
    v->addWidget(m_typDeskKey);
    v->addLayout(swatches(Typist::deskPresets(), m_typDesk, [](Typist::Look& l, const QString& c) { l.desk = c; },
                          [] { return Typist::look().desk; }, tr("Cor da mesa")));

    v->addWidget(key(tr("Janela")));
    v->addLayout(chips({ { QStringLiteral("none"), tr("Nenhuma") }, { QStringLiteral("night"), tr("Noite") },
                         { QStringLiteral("rain"), tr("Chuva") }, { QStringLiteral("day"), tr("Dia") } },
                       m_typWindow, [](Typist::Look& l, const QString& v) { l.window = v; }));

    v->addWidget(key(tr("Parede")));
    v->addLayout(chips({ { QStringLiteral("plaster"), tr("Reboco") }, { QStringLiteral("green"), tr("Verde") },
                         { QStringLiteral("panel"), tr("Lambri") }, { QStringLiteral("brick"), tr("Tijolo") } },
                       m_typWall, [](Typist::Look& l, const QString& v) { l.wall = v; }));

    v->addWidget(key(tr("Caixilho da janela")));
    v->addLayout(chips({ { QStringLiteral("wood"), tr("Madeira") }, { QStringLiteral("paint"), tr("Pintado") } },
                       m_typFrame, [](Typist::Look& l, const QString& v) { l.frame = v; }));

    m_typJitter = new QCheckBox(tr("Letras tortinhas (como numa máquina de verdade)"), m_typistWrap);
    m_typJitter->setCursor(Qt::PointingHandCursor);
    m_typJitter->setToolTip(tr("Cada letra sai um pouco mais alta ou mais baixa, com a tinta variando. Desligado, o texto sai retinho, como no editor."));
    connect(m_typJitter, &QCheckBox::toggled, this, [edit](bool on) { edit([&](Typist::Look& l) { l.jitter = on; }); });
    v->addWidget(m_typJitter);

    auto* soundRow = new QHBoxLayout;
    soundRow->setSpacing(10);
    m_typSound = new QCheckBox(tr("Som da máquina"), m_typistWrap);
    m_typSound->setCursor(Qt::PointingHandCursor);
    connect(m_typSound, &QCheckBox::toggled, this, [edit](bool on) { edit([&](Typist::Look& l) { l.sound = on; }); });
    m_typVolume = new QSlider(Qt::Horizontal, m_typistWrap);
    m_typVolume->setRange(0, 100);
    m_typVolume->setCursor(Qt::PointingHandCursor);
    m_typVolume->setToolTip(tr("Volume"));
    m_typVolume->setFixedWidth(110);
    connect(m_typVolume, &QSlider::valueChanged, this, [edit](int val) { edit([&](Typist::Look& l) { l.volume = val; }); });
    soundRow->addWidget(m_typSound);
    soundRow->addWidget(m_typVolume);
    soundRow->addStretch(1);
    v->addLayout(soundRow);

    v->addWidget(key(tr("Quem anda a cada letra")));
    v->addLayout(chips({ { QStringLiteral("paper"), tr("A folha") }, { QStringLiteral("machine"), tr("A máquina") }, { QStringLiteral("head"), tr("Só a fita") } },
                       m_typMode, [](Typist::Look& l, const QString& v) { l.mode = v; }));

    v->addWidget(key(tr("Abaixar a máquina quando parar de escrever")));
    v->addLayout(chips({ { QStringLiteral("0"), tr("Nunca") }, { QStringLiteral("3"), tr("Depois de 3 s") }, { QStringLiteral("6"), tr("Depois de 6 s") } },
                       m_typIdle, [](Typist::Look& l, const QString& v) { l.idle = v.toInt(); }));

    m_typReset = new QPushButton(tr("Voltar ao padrão do tema"), m_typistWrap);
    m_typReset->setObjectName(QStringLiteral("linkBtn"));
    m_typReset->setCursor(Qt::PointingHandCursor);
    connect(m_typReset, &QPushButton::clicked, this, []() { Typist::resetLook(); });
    auto* resetRow = new QHBoxLayout;
    resetRow->setContentsMargins(-8, 0, 0, 0);
    resetRow->addWidget(m_typReset);
    resetRow->addStretch(1);
    v->addLayout(resetRow);

    connect(Typist::Notifier::instance(), &Typist::Notifier::lookChanged, this, [this]() {
        refreshTypist();
        if (m_grid) m_grid->update();
        // A prévia guarda uma cópia do tema: a cor da folha nova só chega
        // entregando o tema de novo (o Personalizar não troca de tema).
        if (m_preview && m_zoomPreview) {
            const Theme::MiraTheme& cur = Theme::Manager::instance()->current();
            const Theme::MiraTheme* shown = themeById(shownId());
            if (!shown) shown = &cur;
            m_preview->setThemes(cur, *shown);
            m_zoomPreview->setThemes(cur, *shown);
        }
        if (m_preview) m_preview->update();
        if (m_zoomPreview) m_zoomPreview->update();
    });
    m_typistWrap->hide();
    return m_typistWrap;
}

void ThemesPanel::refreshTypist()
{
    if (!m_typistWrap) return;
    const Typist::Look l = Typist::look();
    // amostras: marca a da vez; sem amostra igual, a bolinha do fim mostra a cor escolhida
    auto mark = [](QList<QAbstractButton*>& list, const QList<Typist::Preset>& presets, const QString& value, bool byId) {
        bool found = false;
        for (QAbstractButton* b : list) {
            auto* sw = static_cast<TypSwatch*>(b);
            if (sw->isCustom()) continue;
            QString cmp;
            for (const Typist::Preset& p : presets) if (p.id == sw->value()) cmp = byId ? p.id : p.color;
            const bool on = cmp.compare(value, Qt::CaseInsensitive) == 0;
            sw->setChecked(on);
            found = found || on;
        }
        auto* custom = static_cast<TypSwatch*>(list.last());
        custom->setChecked(!found);
        custom->setColor(found ? QColor() : QColor(value));
    };
    mark(m_typMachine, Typist::machinePresets(), l.machine, false);
    mark(m_typPaper, Typist::paperPresets(), l.paper, false);
    mark(m_typDesk, Typist::deskPresets(), l.desk, true);
    m_typMachineKey->setText(tr("Máquina: %1").arg(Typist::presetName(Typist::machinePresets(), l.machine)));
    m_typPaperKey->setText(tr("Folha: %1").arg(Typist::presetName(Typist::paperPresets(), l.paper)));
    m_typDeskKey->setText(tr("Mesa: %1").arg(Typist::presetName(Typist::deskPresets(), l.desk)));
    for (QPushButton* b : m_typWindow) b->setChecked(b->property("typValue").toString() == l.window);
    for (QPushButton* b : m_typWall) b->setChecked(b->property("typValue").toString() == l.wall);
    for (QPushButton* b : m_typFrame) b->setChecked(b->property("typValue").toString() == l.frame);
    for (QPushButton* b : m_typMode) b->setChecked(b->property("typValue").toString() == l.mode);
    for (QPushButton* b : m_typIdle) b->setChecked(b->property("typValue").toString().toInt() == l.idle);
    {
        const QSignalBlocker b1(m_typJitter), b2(m_typSound), b3(m_typVolume);
        m_typJitter->setChecked(l.jitter);
        m_typSound->setChecked(l.sound);
        m_typVolume->setValue(l.volume);
    }
    m_typVolume->setEnabled(l.sound);
    m_typReset->setVisible(l != Typist::Look());
}

// ---------------------------------------------------------------- Temas de roteiro

QWidget* ThemesPanel::buildScriptSection(QWidget* side)
{
    m_scriptWrap = new QWidget(side);
    m_scriptWrap->setObjectName(QStringLiteral("animWrap"));
    auto* v = new QVBoxLayout(m_scriptWrap);
    v->setContentsMargins(0, 4, 0, 0);
    v->setSpacing(6);
    m_scriptBody = new QWidget(m_scriptWrap);
    v->addWidget(m_scriptBody);
    // O Personalizar mudou (aqui ou em outro lugar) ou o roteiro recarregou.
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::settingsChanged, this, [this](const QString&) {
        refreshScript();
        if (m_grid) m_grid->update();
        // a prévia guarda uma cópia do tema: a folha nova só chega entregando de novo
        if (m_preview && m_zoomPreview) {
            const Theme::MiraTheme& cur = Theme::Manager::instance()->current();
            const Theme::MiraTheme* shown = themeById(shownId());
            if (!shown) shown = &cur;
            m_preview->setThemes(cur, *shown);
            m_zoomPreview->setThemes(cur, *shown);
        }
        if (m_preview) m_preview->update();
        if (m_zoomPreview) m_zoomPreview->update();
    });
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::presetsChanged, this, [this](const QString&) { refreshScript(); });
    connect(ScriptTheme::Notifier::instance(), &ScriptTheme::Notifier::reloaded, this, [this](const QString&) {
        m_scriptBuiltFor.clear();
        if (m_scriptWrap && m_scriptWrap->isVisible()) QTimer::singleShot(0, this, [this]() { rebuildScript(); });
        if (m_grid) m_grid->update();
        if (m_preview) m_preview->update();
    });
    m_scriptWrap->hide();
    return m_scriptWrap;
}

// O número do slider de um tema de roteiro: valor / div, com casas e sufixo ("7,9 cm", "209%").
static QString scriptSliderText(const ScriptTheme::Setting& s, int val)
{
    return QLocale().toString(val / s.div, 'f', s.decimals) + s.suffix;
}

void ThemesPanel::rebuildScript()
{
    const Theme::MiraTheme* t = themeById(shownId());
    if (!t || t->scriptDir.isEmpty() || !m_scriptBody) return;
    const QString dir = t->scriptDir;
    const QString err = ScriptTheme::lastError(dir);
    const QString stamp = dir + QLatin1Char('|') + err;
    if (stamp == m_scriptBuiltFor) { refreshScript(); return; }
    m_scriptBuiltFor = stamp;

    // refaz o miolo (o antigo sai depois do clique que o chamou terminar)
    QWidget* old = m_scriptBody;
    m_scriptBody = new QWidget(m_scriptWrap);
    m_scriptWrap->layout()->replaceWidget(old, m_scriptBody);
    old->hide();
    old->deleteLater();
    m_scriptRows.clear();
    m_scriptError = nullptr;
    m_scriptRetry = nullptr;
    m_scriptReset = nullptr;
    m_presetPick = nullptr; m_presetSaveRow = nullptr; m_presetEditRow = nullptr; m_presetEdit = nullptr;
    m_presetNoteRow = nullptr; m_presetNote = nullptr; m_presetUndo = nullptr;

    QWidget* body = m_scriptBody;
    auto* v = new QVBoxLayout(body);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);
    const QString title = ScriptTheme::settingsTitle(dir);
    v->addWidget(sectionHead(title.isEmpty() ? tr("Personalizar") : title, body));

    if (!err.isEmpty()) {
        m_scriptError = new QLabel(tr("O roteiro deste tema parou: %1").arg(err.toHtmlEscaped()), body);
        m_scriptError->setWordWrap(true);
        m_scriptError->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_scriptError->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::accentDanger()));
        v->addWidget(m_scriptError);
        m_scriptRetry = new QPushButton(tr("Tentar de novo"), body);
        m_scriptRetry->setObjectName(QStringLiteral("linkBtn"));
        m_scriptRetry->setCursor(Qt::PointingHandCursor);
        connect(m_scriptRetry, &QPushButton::clicked, this, [dir]() { ScriptTheme::reload(dir); });
        auto* row = new QHBoxLayout;
        row->setContentsMargins(-8, 0, 0, 0);
        row->addWidget(m_scriptRetry);
        row->addStretch(1);
        v->addLayout(row);
        return;
    }

    const QList<ScriptTheme::Setting> spec = ScriptTheme::settings(dir);
    if (spec.isEmpty()) {
        auto* l = new QLabel(tr("Este tema não tem nada pra personalizar."), body);
        l->setObjectName(QStringLiteral("animKey"));
        l->setWordWrap(true);
        v->addWidget(l);
        return;
    }
    buildPresetRow(body, v, dir);
    auto key = [body](const QString& text) {
        auto* l = new QLabel(text, body);
        l->setObjectName(QStringLiteral("animKey"));
        l->setWordWrap(true);
        return l;
    };
    // os toggles que ligam um slider levam o slider na mesma linha (como o som do Penina)
    QHash<QString, QHBoxLayout*> toggleRows;
    // Abas (20/12/2026, a Luz de cabeceira, Lab "Personalizar" opção B): o item com `tab` mora na
    // aba dela, uma de cada vez, no visual das abas Escrita/Gavetas/Editor. O que não tem aba fica
    // em cima. A aba escolhida fica guardada por tema.
    QVBoxLayout* const mainV = v;
    QStringList tabNames;
    for (const ScriptTheme::Setting& s : spec)
        if (!s.tab.isEmpty() && !tabNames.contains(s.tab)) tabNames.append(s.tab);
    QHash<QString, QVBoxLayout*> tabLayouts;
    QVBoxLayout* common = mainV;
    if (tabNames.size() > 1) {
        common = new QVBoxLayout;
        common->setContentsMargins(0, 0, 0, 0);
        common->setSpacing(6);
        mainV->addLayout(common);
        auto* bar = new QHBoxLayout;
        bar->setContentsMargins(0, 4, 0, 2);
        bar->setSpacing(18);
        auto tabs = std::make_shared<QList<QPushButton*>>();
        auto pages = std::make_shared<QList<QWidget*>>();
        const QString tabKey = QStringLiteral("themes/scriptTab/") + QFileInfo(dir).fileName();
        auto pick = [tabs, pages, tabKey](int i, bool save) {
            for (int k = 0; k < pages->size(); ++k) {
                pages->at(k)->setVisible(k == i);
                tabs->at(k)->setChecked(k == i);
            }
            if (save) QSettings().setValue(tabKey, i);
        };
        for (int i = 0; i < tabNames.size(); ++i) {
            auto* b = new QPushButton(tabNames.at(i), body);
            b->setObjectName(QStringLiteral("sceneTab"));
            b->setCheckable(true);
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QPushButton::clicked, this, [pick, i]() { pick(i, true); });
            tabs->append(b);
            bar->addWidget(b);
            auto* page = new QWidget(body);
            auto* pl = new QVBoxLayout(page);
            pl->setContentsMargins(0, 0, 0, 0);
            pl->setSpacing(6);
            pages->append(page);
            tabLayouts.insert(tabNames.at(i), pl);
        }
        bar->addStretch(1);
        auto* line = new QFrame(body);
        line->setFrameShape(QFrame::HLine);
        line->setFixedHeight(1);
        line->setStyleSheet(QStringLiteral("background: %1; border: none;").arg(Theme::subtleBorder()));
        mainV->addLayout(bar);
        mainV->addWidget(line);
        mainV->addSpacing(2);
        for (QWidget* page : std::as_const(*pages)) mainV->addWidget(page);
        pick(qBound(0, QSettings().value(tabKey, 0).toInt(), int(tabNames.size()) - 1), false);
    }
    for (const ScriptTheme::Setting& s : spec) {
        v = tabLayouts.value(s.tab, common);
        ScriptRow row;
        row.id = s.id;
        row.type = s.type;
        row.label = s.label;
        const QString id = s.id;
        if (s.type == QLatin1String("swatches")) {
            row.key = key(s.label);
            v->addWidget(row.key);
            auto* h = new QHBoxLayout;
            h->setSpacing(2);
            for (const ScriptTheme::Option& o : s.options) {
                auto* b = new TypSwatch(o.id, QColor(o.color), false, body);
                b->setToolTip(o.label);
                const QString val = o.id;
                connect(b, &QAbstractButton::clicked, this, [dir, id, val]() { ScriptTheme::setSettingValue(dir, id, val); });
                row.buttons.append(b);
                h->addWidget(b);
            }
            if (s.custom) {
                auto* custom = new TypSwatch(QString(), QColor(), true, body);
                custom->setToolTip(tr("Escolher outra cor"));
                const QString pickTitle = s.label;
                connect(custom, &QAbstractButton::clicked, this, [this, dir, id, pickTitle]() {
                    const QString cur = ScriptTheme::settingValue(dir, id).toString();
                    const QColor start = cur.startsWith(QLatin1Char('#')) ? QColor(cur) : QColor(QStringLiteral("#806040"));
                    const QColor c = ColorPopover::getColor(start, this, pickTitle);
                    if (c.isValid()) ScriptTheme::setSettingValue(dir, id, c.name());
                    refreshScript();
                });
                row.buttons.append(custom);
                h->addWidget(custom);
            }
            h->addStretch(1);
            v->addLayout(h);
        } else if (s.type == QLatin1String("chips") && s.options.size() > 4) {
            // Mais de 4 opções vira lista (regra do Pe; 20/12/2026, na Luz: "nem o Trump na ilha do
            // Epstein tomava tanta pílula assim"): uma pílula com a escolha e ▾, como o "Ordem".
            row.key = key(s.label);
            v->addWidget(row.key);
            auto* b = new QPushButton(body);
            b->setObjectName(QStringLiteral("themeFilterChip"));
            b->setCursor(Qt::PointingHandCursor);
            b->setFocusPolicy(Qt::NoFocus);
            b->setAccessibleName(s.label);
            b->setProperty("scriptList", true);
            const ScriptTheme::Setting spec = s;
            connect(b, &QPushButton::clicked, this, [this, dir, spec, b]() {
                auto* menu = new QMenu(this);
                menu->setAttribute(Qt::WA_DeleteOnClose);
                auto* group = new QActionGroup(menu);
                const QString cur = ScriptTheme::settingValue(dir, spec.id).toString();
                for (const ScriptTheme::Option& o : spec.options) {
                    QAction* a = menu->addAction(o.label);
                    a->setCheckable(true);
                    a->setChecked(o.id == cur);
                    group->addAction(a);
                    const QString val = o.id, id = spec.id;
                    connect(a, &QAction::triggered, this, [this, dir, id, val]() {
                        ScriptTheme::setSettingValue(dir, id, val);
                        refreshScript();
                    });
                }
                menu->popup(b->mapToGlobal(QPoint(0, b->height() + 4)));
            });
            row.buttons.append(b);
            auto* h = new QHBoxLayout;
            h->addWidget(b);
            h->addStretch(1);
            v->addLayout(h);
        } else if (s.type == QLatin1String("chips")) {
            row.key = key(s.label);
            v->addWidget(row.key);
            // no máximo 4 pílulas por linha; acima disso, mais linhas
            QHBoxLayout* h = nullptr;
            for (int i = 0; i < s.options.size(); ++i) {
                if (i % 4 == 0) {
                    if (h) { h->addStretch(1); v->addLayout(h); }
                    h = new QHBoxLayout;
                    h->setSpacing(6);
                }
                const ScriptTheme::Option& o = s.options.at(i);
                auto* b = new QPushButton(o.label, body);
                b->setObjectName(QStringLiteral("themeFilterChip"));
                b->setCheckable(true);
                b->setCursor(Qt::PointingHandCursor);
                b->setFocusPolicy(Qt::NoFocus);
                b->setProperty("scriptValue", o.id);
                const QString val = o.id;
                connect(b, &QPushButton::clicked, this, [this, dir, id, val]() {
                    ScriptTheme::setSettingValue(dir, id, val);
                    refreshScript();
                });
                row.buttons.append(b);
                h->addWidget(b);
            }
            if (h) { h->addStretch(1); v->addLayout(h); }
        } else if (s.type == QLatin1String("toggle")) {
            row.check = new QCheckBox(s.label, body);
            row.check->setCursor(Qt::PointingHandCursor);
            connect(row.check, &QCheckBox::toggled, this, [dir, id](bool on) { ScriptTheme::setSettingValue(dir, id, on); });
            auto* h = new QHBoxLayout;
            h->setSpacing(10);
            h->addWidget(row.check);
            h->addStretch(1);
            v->addLayout(h);
            toggleRows.insert(s.id, h);
        } else {   // slider
            row.slider = new QSlider(Qt::Horizontal, body);
            row.slider->setRange(s.min, s.max);
            row.slider->setCursor(Qt::PointingHandCursor);
            row.slider->setToolTip(s.label);
            row.slider->setAccessibleName(s.label);
            connect(row.slider, &QSlider::valueChanged, this, [dir, id](int val) { ScriptTheme::setSettingValue(dir, id, val); });
            if (QHBoxLayout* h = toggleRows.value(s.enabledBy)) {
                row.slider->setFixedWidth(110);
                h->insertWidget(1, row.slider);
            } else {
                // Rótulo em cima; embaixo, um slider curto com o número do lado (o Pe: "tá enorme").
                row.key = key(s.label);
                v->addWidget(row.key);
                row.slider->setFixedWidth(200);
                row.value = new QLabel(body);
                row.value->setObjectName(QStringLiteral("animKey"));
                row.value->setMinimumWidth(56);
                const ScriptTheme::Setting spec = s;
                QLabel* num = row.value;
                connect(row.slider, &QSlider::valueChanged, num, [num, spec](int val) { num->setText(scriptSliderText(spec, val)); });
                auto* sliderRow = new QHBoxLayout;
                sliderRow->setSpacing(10);
                sliderRow->addWidget(row.slider);
                sliderRow->addWidget(row.value);
                sliderRow->addStretch(1);
                v->addLayout(sliderRow);
            }
        }
        m_scriptRows.append(row);
    }
    v = mainV;
    m_scriptReset = new QPushButton(tr("Voltar ao padrão do tema"), body);
    m_scriptReset->setObjectName(QStringLiteral("linkBtn"));
    m_scriptReset->setCursor(Qt::PointingHandCursor);
    connect(m_scriptReset, &QPushButton::clicked, this, [dir]() { ScriptTheme::resetSettings(dir); });
    auto* resetRow = new QHBoxLayout;
    resetRow->setContentsMargins(-8, 0, 0, 0);
    resetRow->addWidget(m_scriptReset);
    resetRow->addStretch(1);
    v->addLayout(resetRow);
    refreshScript();
}

void ThemesPanel::refreshScript()
{
    const Theme::MiraTheme* t = themeById(shownId());
    if (!t || t->scriptDir.isEmpty() || m_scriptRows.isEmpty()) return;
    const QString dir = t->scriptDir;
    const QList<ScriptTheme::Setting> spec = ScriptTheme::settings(dir);
    QHash<QString, bool> toggles;
    for (const ScriptTheme::Setting& s : spec)
        if (s.type == QLatin1String("toggle")) toggles.insert(s.id, ScriptTheme::settingValue(dir, s.id).toBool());
    // o item que só vale com outro numa certa opção some quando não vale (e o slider que mora na
    // linha de um toggle some junto com ele)
    auto byId = [&spec](const QString& id) -> const ScriptTheme::Setting* {
        for (const ScriptTheme::Setting& x : spec) if (x.id == id) return &x;
        return nullptr;
    };
    auto fits = [&dir](const ScriptTheme::Setting& x) {
        return x.showWhen.isEmpty() || x.showWhenIn.contains(ScriptTheme::settingValue(dir, x.showWhen).toString());
    };
    for (ScriptRow& row : m_scriptRows) {
        const ScriptTheme::Setting* s = byId(row.id);
        if (!s) continue;
        bool shown = fits(*s);
        if (const ScriptTheme::Setting* on = s->enabledBy.isEmpty() ? nullptr : byId(s->enabledBy)) shown = shown && fits(*on);
        if (row.key) row.key->setVisible(shown);
        for (QAbstractButton* b : row.buttons) b->setVisible(shown);
        if (row.check) row.check->setVisible(shown);
        if (row.slider) row.slider->setVisible(shown);
        if (row.value) row.value->setVisible(shown);
        const QVariant val = ScriptTheme::settingValue(dir, row.id);
        if (row.type == QLatin1String("swatches")) {
            const QString cur = val.toString();
            bool found = false;
            TypSwatch* custom = nullptr;
            for (QAbstractButton* b : row.buttons) {
                auto* sw = static_cast<TypSwatch*>(b);
                if (sw->isCustom()) { custom = sw; continue; }
                QString color;
                for (const ScriptTheme::Option& o : s->options) if (o.id == sw->value()) color = o.color;
                const bool on = sw->value() == cur || (!color.isEmpty() && color.compare(cur, Qt::CaseInsensitive) == 0);
                sw->setChecked(on);
                found = found || on;
            }
            if (custom) {
                custom->setChecked(!found);
                custom->setColor(found ? QColor() : QColor(cur));
            }
            if (row.key) row.key->setText(tr("%1: %2").arg(row.label, ScriptTheme::optionLabel(*s, cur)));
        } else if (row.type == QLatin1String("chips")) {
            for (QAbstractButton* b : row.buttons) {
                if (b->property("scriptList").toBool()) b->setText(ScriptTheme::optionLabel(*s, val.toString()) + QStringLiteral("  ▾"));
                else b->setChecked(b->property("scriptValue").toString() == val.toString());
            }
        } else if (row.check) {
            const QSignalBlocker block(row.check);
            row.check->setChecked(val.toBool());
        } else if (row.slider) {
            const QSignalBlocker block(row.slider);
            row.slider->setValue(val.toInt());
            row.slider->setEnabled(s->enabledBy.isEmpty() || toggles.value(s->enabledBy, true));
            if (row.value) row.value->setText(scriptSliderText(*s, val.toInt()));
        }
    }
    if (m_scriptReset) m_scriptReset->setVisible(!ScriptTheme::settingsAtDefault(dir));
    if (m_presetPick) {
        const QList<ScriptTheme::Preset> list = ScriptTheme::presets(dir);
        const int cur = ScriptTheme::currentPreset(dir);
        m_presetPick->setVisible(!list.isEmpty());   // sem nenhuma salva, só o "Salvar configuração atual"
        m_presetPick->setText(list.isEmpty() ? QString()
                              : cur >= 0 ? list.at(cur).name
                              : tr("Minhas configurações (%1)").arg(list.size()));
        // a setinha de abrir, desenhada (o "▾" não existe em toda fonte de tema)
        const qreal dpr = m_presetPick->devicePixelRatioF();
        QPixmap pm(QSize(10, 10) * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        {
            QPainter pp(&pm);
            pp.setRenderHint(QPainter::Antialiasing);
            pp.setPen(QPen(QColor(Theme::textMuted()), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            pp.drawPolyline(QPolygonF({ QPointF(2, 3.5), QPointF(5, 6.5), QPointF(8, 3.5) }));
        }
        m_presetPick->setIcon(QIcon(pm));
        m_presetPick->setIconSize(QSize(10, 10));
        m_presetPick->setToolTip(tr("Abrir as configurações salvas"));
    }
}

// A linha das configurações salvas, logo abaixo do título do Personalizar: o botão que abre a
// lista e o "Salvar configuração atual", que vira um campo de nome na própria linha.
void ThemesPanel::buildPresetRow(QWidget* body, QVBoxLayout* v, const QString& dir)
{
    auto* pickRow = new QHBoxLayout;
    pickRow->setSpacing(8);
    m_presetPick = new QPushButton(body);
    m_presetPick->setObjectName(QStringLiteral("themeFilterChip"));
    m_presetPick->setCursor(Qt::PointingHandCursor);
    m_presetPick->setFocusPolicy(Qt::NoFocus);
    m_presetPick->setLayoutDirection(Qt::RightToLeft);   // a setinha depois do nome
    connect(m_presetPick, &QPushButton::clicked, this, [this, dir]() { openPresetMenu(dir); });
    pickRow->addWidget(m_presetPick);
    pickRow->addStretch(1);
    v->addLayout(pickRow);

    m_presetSaveRow = new QWidget(body);
    auto* sr = new QHBoxLayout(m_presetSaveRow);
    sr->setContentsMargins(-8, 0, 0, 0);
    auto* save = new QPushButton(tr("Salvar configuração atual"), m_presetSaveRow);
    save->setObjectName(QStringLiteral("linkBtn"));
    save->setCursor(Qt::PointingHandCursor);
    sr->addWidget(save);
    sr->addStretch(1);
    v->addWidget(m_presetSaveRow);

    m_presetEditRow = new QWidget(body);
    auto* er = new QHBoxLayout(m_presetEditRow);
    er->setContentsMargins(0, 0, 0, 0);
    er->setSpacing(6);
    m_presetEdit = new QLineEdit(m_presetEditRow);
    m_presetEdit->setPlaceholderText(tr("Nome da configuração"));
    m_presetEdit->setMaxLength(60);
    m_presetEdit->setFixedWidth(200);
    auto* ok = new QPushButton(tr("Salvar"), m_presetEditRow);
    ok->setObjectName(QStringLiteral("linkBtn"));
    ok->setCursor(Qt::PointingHandCursor);
    auto* cancel = new QPushButton(tr("Cancelar"), m_presetEditRow);
    cancel->setObjectName(QStringLiteral("linkBtn"));
    cancel->setCursor(Qt::PointingHandCursor);
    er->addWidget(m_presetEdit);
    er->addWidget(ok);
    er->addWidget(cancel);
    er->addStretch(1);
    m_presetEditRow->hide();
    v->addWidget(m_presetEditRow);

    m_presetNoteRow = new QWidget(body);
    auto* nr = new QHBoxLayout(m_presetNoteRow);
    nr->setContentsMargins(0, 0, 0, 0);
    nr->setSpacing(4);
    m_presetNote = new QLabel(m_presetNoteRow);
    m_presetNote->setObjectName(QStringLiteral("animKey"));
    m_presetUndo = new QPushButton(tr("Desfazer"), m_presetNoteRow);
    m_presetUndo->setObjectName(QStringLiteral("linkBtn"));
    m_presetUndo->setCursor(Qt::PointingHandCursor);
    nr->addWidget(m_presetNote);
    nr->addWidget(m_presetUndo);
    nr->addStretch(1);
    m_presetNoteRow->hide();
    v->addWidget(m_presetNoteRow);

    QPointer<QWidget> saveRow = m_presetSaveRow, editRow = m_presetEditRow;
    QPointer<QLineEdit> edit = m_presetEdit;
    auto close = [saveRow, editRow]() { if (editRow) editRow->hide(); if (saveRow) saveRow->show(); };
    connect(save, &QPushButton::clicked, this, [dir, saveRow, editRow, edit]() {
        if (!edit) return;
        edit->setText(QCoreApplication::translate("ScriptTheme", "Configuração %1").arg(ScriptTheme::presets(dir).size() + 1));
        saveRow->hide();
        editRow->show();
        edit->setFocus();
        edit->selectAll();
    });
    auto commit = [this, dir, edit, close]() {
        if (!edit) return;
        const QString name = ScriptTheme::savePreset(dir, edit->text());
        close();
        refreshScript();
        showPresetNote(tr("Salva como “%1”.").arg(name), false);
    };
    connect(ok, &QPushButton::clicked, this, commit);
    connect(m_presetEdit, &QLineEdit::returnPressed, this, commit);
    connect(cancel, &QPushButton::clicked, this, close);
    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), m_presetEdit, nullptr, nullptr, Qt::WidgetShortcut);
    connect(esc, &QShortcut::activated, this, close);
    connect(m_presetUndo, &QPushButton::clicked, this, [this]() {
        if (m_presetUndoIndex < 0) return;
        ScriptTheme::insertPreset(m_presetUndoDir, m_presetUndoIndex, { m_presetUndoName, m_presetUndoValues });
        m_presetUndoIndex = -1;
        refreshScript();
        showPresetNote(tr("“%1” voltou.").arg(m_presetUndoName), false);
    });
}

void ThemesPanel::showPresetNote(const QString& text, bool undo)
{
    if (!m_presetNoteRow) return;
    m_presetNote->setText(text);
    m_presetUndo->setVisible(undo);
    m_presetNoteRow->show();
    const int token = ++m_presetNoteToken;
    QPointer<ThemesPanel> self(this);
    QTimer::singleShot(undo ? 10000 : 3500, this, [self, token]() {
        if (self && self->m_presetNoteToken == token && self->m_presetNoteRow) self->m_presetNoteRow->hide();
    });
}

// A lista: escolher uma salva aplica ela inteira; "Excluir" tira da lista com Desfazer.
void ThemesPanel::openPresetMenu(const QString& dir)
{
    const QList<ScriptTheme::Preset> list = ScriptTheme::presets(dir);
    if (list.isEmpty() || !m_presetPick) return;
    const int cur = ScriptTheme::currentPreset(dir);
    QMenu menu(this);
    for (int i = 0; i < list.size(); ++i) {
        QAction* a = menu.addAction(list.at(i).name);
        a->setCheckable(true);
        a->setChecked(i == cur);
        const ScriptTheme::Preset pr = list.at(i);
        connect(a, &QAction::triggered, this, [this, dir, pr]() {
            ScriptTheme::applyPreset(dir, pr);
            refreshScript();
        });
    }
    menu.addSeparator();
    QMenu* del = menu.addMenu(tr("Excluir"));
    for (int i = 0; i < list.size(); ++i) {
        const ScriptTheme::Preset pr = list.at(i);
        QAction* a = del->addAction(pr.name);
        connect(a, &QAction::triggered, this, [this, dir, i, pr]() {
            ScriptTheme::removePreset(dir, i);
            m_presetUndoDir = dir;
            m_presetUndoIndex = i;
            m_presetUndoName = pr.name;
            m_presetUndoValues = pr.values;
            refreshScript();
            showPresetNote(tr("“%1” excluída.").arg(pr.name), true);
        });
    }
    menu.exec(m_presetPick->mapToGlobal(QPoint(0, m_presetPick->height() + 2)));
}

void ThemesPanel::editAnim(const std::function<void(AnimBg::Config&)>& change)
{
    const Theme::MiraTheme* t = themeById(shownId());
    if (!t || t->animScene.isEmpty()) return;
    AnimBg::Config c = AnimBg::config(*t);
    change(c);
    if (c == AnimBg::factoryConfig(*t)) AnimBg::resetConfig(t->id);
    else AnimBg::setConfig(t->id, c);
}

void ThemesPanel::refreshAnim()
{
    if (!m_animWrap) return;
    const Theme::MiraTheme* t = themeById(shownId());
    const bool typist = t && t->animScene == Typist::kScene;
    const bool script = t && t->animScene == ScriptTheme::kScene;
    const bool anim = t && !t->animScene.isEmpty() && !typist && !script;
    m_animWrap->setVisible(anim);
    if (m_typistWrap) m_typistWrap->setVisible(typist);
    if (m_scriptWrap) m_scriptWrap->setVisible(script);
    if (m_similarWrap) m_similarWrap->setVisible(!anim && !typist && !script);
    if (typist) refreshTypist();
    if (script) rebuildScript();
    // A prévia compara o tema em uso com o mostrado: anda se algum dos dois for Animado.
    const bool showing = anim || typist || script || !Theme::Manager::instance()->current().animScene.isEmpty();
    if (showing && isVisible()) { if (!m_animTimer->isActive()) m_animTimer->start(); }
    else m_animTimer->stop();
    if (!anim) return;
    const AnimBg::Config c = AnimBg::config(*t);
    const bool todOK = AnimBg::todAllowed(t->animScene);
    for (QPushButton* b : m_todButtons) {
        const QString v = b->property("animValue").toString();
        b->setEnabled(todOK || v == QLatin1String("theme"));
        b->setChecked(todOK ? v == c.tod : v == QLatin1String("theme"));
    }
    m_animNote->setVisible(!todOK);
    {
        const QSignalBlocker block(m_realCheck);
        m_realCheck->setEnabled(todOK);
        m_realCheck->setChecked(todOK && c.tod == QLatin1String("real"));
    }
    for (QPushButton* b : m_rainButtons) b->setChecked(b->property("animValue").toString() == c.rain);
    for (QCheckBox* cb : m_extraChecks) {
        const QSignalBlocker block(cb);
        cb->setChecked(c.extras.contains(cb->property("animValue").toString()));
    }
    m_animReset->setVisible(c != AnimBg::factoryConfig(*t));
}
