#include "ThemeScene.h"

#include "AnimBackground.h"
#include "ScriptTheme.h"
#include "Typist.h"
#include "BackgroundOverlay.h"
#include "MetalTexture.h"
#include "PanelGlass.h"
#include "PageBackgroundUi.h"

#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRegularExpression>
#include <QRunnable>
#include <QSvgRenderer>
#include <QSettings>
#include <QTextLayout>
#include <QThreadPool>
#include <cmath>
#include <functional>
#include <memory>

namespace ThemeScene {

namespace {

QString tr(const char* s) { return QCoreApplication::translate("ThemeScene", s); }

QColor col(const QString& css, const QColor& fallback)
{
    const QColor c = Theme::toColor(css);
    return c.isValid() ? c : fallback;
}

QColor withAlpha(QColor c, qreal a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }
QColor opaque(const QColor& c) { return QColor(c.red(), c.green(), c.blue()); }

// color-mix(in srgb, a k%, b)
QColor mix(const QColor& a, qreal k, const QColor& b)
{
    return QColor::fromRgbF(a.redF() * k + b.redF() * (1 - k),
                            a.greenF() * k + b.greenF() * (1 - k),
                            a.blueF() * k + b.blueF() * (1 - k));
}

// Cores já resolvidas de um tema, no vocabulário da cena.
struct Pal {
    QColor app, pn, bd, ed, tx, mu, ac, ui, br, dg, in, sb, hv, ic, dh;
    QColor dc;            // cor dentro da gaveta aberta: a da gaveta (Personagens) ou o destaque do tema
    bool icSet = false;
    QString dhFont;
    qreal r = 0;          // raio dos painéis na escala da cena (75% da tela real)
    qreal pnOpacity = 1;  // 0..1
    QMap<QString, Theme::MiraTheme::PanelColors> per;
    qreal bw = 1;         // espessura da borda na escala da cena
    bool grad = false;    // borda em degradê (vai de bd até bd2)
    QColor bd2;
    int gAngle = 180;
    QImage glass;         // fundo + folha desfocados (a 1/4), quando o tema tem vidro
    QString mat;          // material de metal dos painéis (Metal::kinds()), vazio = cor lisa
    int matK = 100;       // intensidade da textura dos painéis (1..100)

    QColor fill(const QString& key) const
    {
        QColor c = pn;
        auto it = per.constFind(key);
        if ((it == per.constEnd() || it->background.isEmpty()) && key == Theme::PanelKey::RightBar)
            it = per.constFind(Theme::PanelKey::LeftBar);
        if (it != per.constEnd() && !it->background.isEmpty()) c = col(it->background, pn);
        c.setAlphaF(c.alphaF() * pnOpacity);
        return c;
    }
    QColor border(const QString& key) const
    {
        auto it = per.constFind(key);
        if ((it == per.constEnd() || it->border.isEmpty()) && key == Theme::PanelKey::RightBar)
            it = per.constFind(Theme::PanelKey::LeftBar);
        return (it != per.constEnd() && !it->border.isEmpty()) ? col(it->border, bd) : bd;
    }
    // A caneta da borda do painel, como o app pinta: na espessura do tema e, com a borda em
    // degradê, o degradê atravessando o painel `r` (painel com borda própria continua liso).
    QPen pen(const QString& key, const QRectF& r, qreal width = -1) const
    {
        const qreal w = width > 0 ? width : bw;
        auto it = per.constFind(key);
        if ((it == per.constEnd() || it->border.isEmpty()) && key == Theme::PanelKey::RightBar)
            it = per.constFind(Theme::PanelKey::LeftBar);
        const bool own = it != per.constEnd() && !it->border.isEmpty();
        if (!grad || own) return QPen(border(key), w);
        const qreal a = gAngle * M_PI / 180.0, dx = std::sin(a), dy = -std::cos(a);
        const qreal len = std::abs(r.width() * dx) + std::abs(r.height() * dy);
        const QPointF m = r.center(), d(dx * len / 2, dy * len / 2);
        QLinearGradient g(m - d, m + d);
        g.setColorAt(0, bd);
        g.setColorAt(1, bd2);
        return QPen(QBrush(g), w);
    }
};

Pal palette(const Theme::MiraTheme& t)
{
    Pal p;
    p.app = col(t.appBackground, QColor(0x1a, 0x1a, 0x19));
    p.pn = col(t.panelBackground, p.app);
    p.bd = col(t.panelBorder, p.pn.lighter(130));
    p.ed = col(t.editorBackground, p.pn);
    p.tx = col(t.editorTextColor, QColor(0xcc, 0xcc, 0xcc));
    p.mu = col(t.textMuted, QColor(0x88, 0x88, 0x88));
    p.ac = col(t.accentDefault, QColor(0xd9, 0x77, 0x57));
    p.ui = col(t.textPrimary, p.tx);
    p.br = col(t.textBright, p.ui);
    p.dg = col(t.accentDanger, QColor(0xe0, 0x55, 0x55));
    p.in = col(t.accentInfo, QColor(0x4a, 0x9e, 0xff));
    p.sb = withAlpha(p.ui, 0.12);
    p.hv = withAlpha(p.ui, 0.08);
    p.icSet = !t.iconColor.isEmpty();
    p.ic = p.icSet ? col(t.iconColor, p.mu) : p.mu;
    p.dh = t.docHeaderColor.isEmpty() ? p.tx : col(t.docHeaderColor, p.tx);
    p.dc = t.drawerAccentFromTheme ? p.ac : QColor(0xdc, 0x26, 0x26);
    p.dhFont = t.docHeaderFont.isEmpty() ? QStringLiteral("Lora") : t.docHeaderFont;
    p.r = t.panelRadius * 0.75;
    p.pnOpacity = qBound(0, t.panelOpacity, 100) / 100.0;
    p.per = t.panelColors;
    p.bw = qMax<qreal>(1.0, qBound(1, t.panelBorderWidth, 4) * 0.75);
    p.bd2 = col(t.panelBorderGradient, QColor());
    p.grad = p.bd2.isValid() && !t.panelBorderGradient.isEmpty();
    p.gAngle = t.panelBorderGradientAngle;
    p.mat = Metal::isValid(t.panelMaterial) ? t.panelMaterial : QString();
    p.matK = qBound(1, t.panelMaterialStrength, 100);
    return p;
}

// Textura de metal no retângulo `b` da cena, na resolução real do pintor (a cena é desenhada em escala).
void drawMetal(QPainter& p, const QRectF& b, const QString& kind, const QColor& base, bool desk, int strength = 100)
{
    const QSize sz(qMax(2, qRound(b.width())), qMax(2, qRound(b.height())));
    const qreal dpr = qBound<qreal>(0.25, std::abs(p.deviceTransform().m11()), 4.0);
    const QImage tex = Metal::texture(kind, base, sz, dpr, desk, strength);
    if (!tex.isNull()) p.drawImage(QRectF(b.topLeft(), QSizeF(sz)), tex);
}

QFont uiFont(qreal px, int weight = QFont::Normal)
{
    QFont f(QStringLiteral("Segoe UI"));
    f.setPixelSize(qMax(1, qRound(px)));
    f.setWeight(QFont::Weight(weight));
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

QFont serifFont(qreal px, int weight = QFont::Normal, bool italic = false, const QString& family = QStringLiteral("Times New Roman"))
{
    QFont f(family);
    f.setStyleHint(QFont::Serif);
    f.setPixelSize(qMax(1, qRound(px)));
    f.setWeight(QFont::Weight(weight));
    f.setItalic(italic);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

// SVGs reais do app, tingidos (mesma técnica do IconUtils) e desenhados como
// vetor — não pixelizam na escala da prévia nem no zoom.
QSvgRenderer* icon(const QString& path, const QColor& c)
{
    static QHash<QString, QSvgRenderer*> cache;
    const QString key = path + QLatin1Char('|') + c.name(QColor::HexArgb);
    if (auto* r = cache.value(key)) return r;
    QFile f(path);
    QString svg;
    if (f.open(QIODevice::ReadOnly)) svg = QString::fromUtf8(f.readAll());
    static const QRegularExpression fillRe(QStringLiteral("fill=\"#[0-9a-fA-F]+\""));
    static const QRegularExpression strokeRe(QStringLiteral("stroke=\"#[0-9a-fA-F]+\""));
    svg.replace(fillRe, QStringLiteral("fill=\"%1\"").arg(c.name()));
    svg.replace(strokeRe, QStringLiteral("stroke=\"%1\"").arg(c.name()));
    auto* r = new QSvgRenderer(svg.toUtf8());
    cache.insert(key, r);
    return r;
}

void drawIcon(QPainter& p, const QString& path, const QRectF& r, const QColor& c)
{
    QSvgRenderer* rd = icon(path, c);
    if (!rd->isValid()) return;
    p.save();
    p.setOpacity(p.opacity() * c.alphaF());
    rd->render(&p, r);
    p.restore();
}

QPainterPath roundedPath(const QRectF& r, qreal tl, qreal tr_, qreal br, qreal bl)
{
    QPainterPath path;
    path.moveTo(r.left() + tl, r.top());
    path.lineTo(r.right() - tr_, r.top());
    if (tr_ > 0) path.quadTo(r.right(), r.top(), r.right(), r.top() + tr_);
    path.lineTo(r.right(), r.bottom() - br);
    if (br > 0) path.quadTo(r.right(), r.bottom(), r.right() - br, r.bottom());
    path.lineTo(r.left() + bl, r.bottom());
    if (bl > 0) path.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - bl);
    path.lineTo(r.left(), r.top() + tl);
    if (tl > 0) path.quadTo(r.left(), r.top(), r.left() + tl, r.top());
    path.closeSubpath();
    return path;
}

// Um painel: vidro (se o tema tiver), a cor translúcida dele e a borda.
void panelShape(QPainter& p, const QPainterPath& path, const Pal& c, const QString& key)
{
    if (!c.glass.isNull()) {
        p.save();
        p.setClipPath(path, Qt::IntersectClip);
        const QRectF b = path.boundingRect();
        p.drawImage(b, c.glass, QRectF(b.x() / 4.0, b.y() / 4.0, b.width() / 4.0, b.height() / 4.0));
        p.restore();
    }
    if (!c.mat.isEmpty()) {
        // Metal: a textura no lugar da cor (a placa de baixo do app faz o mesmo)
        p.save();
        p.setClipPath(path, Qt::IntersectClip);
        drawMetal(p, path.boundingRect(), c.mat, c.pn, false, c.matK);
        p.restore();
        p.setPen(c.pen(key, path.boundingRect()));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        return;
    }
    p.setPen(c.pen(key, path.boundingRect()));
    p.setBrush(c.fill(key));
    p.drawPath(path);
}

// Só o corpo do painel (vidro + cor), sem a borda.
void panelFill(QPainter& p, const QRectF& r, const Pal& c, const QString& key)
{
    QPainterPath path;
    path.addRect(r);
    if (!c.glass.isNull()) {
        p.save();
        p.setClipPath(path, Qt::IntersectClip);
        p.drawImage(r, c.glass, QRectF(r.x() / 4.0, r.y() / 4.0, r.width() / 4.0, r.height() / 4.0));
        p.restore();
    }
    if (!c.mat.isEmpty()) {
        p.save();
        p.setClipPath(path, Qt::IntersectClip);
        drawMetal(p, r, c.mat, c.pn, false, c.matK);
        p.restore();
        return;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(c.fill(key));
    p.drawPath(path);
}

void panelRect(QPainter& p, const QRectF& r, const Pal& c, qreal tl, qreal tr_, qreal br, qreal bl, const QString& key)
{
    panelShape(p, roundedPath(r, tl, tr_, br, bl), c, key);
}

void drawBackgroundImage(QPainter& p, const QRectF& r, const Theme::MiraTheme& t, const QPixmap& bg);

// live: a prévia grande, que anda pelo relógio; sem live, um quadro parado.
void drawBackground(QPainter& p, const QRectF& r, const Theme::MiraTheme& t, const QColor& app, const QPixmap& bg, bool live = false)
{
    p.fillRect(r, app);
    // Mesa de metal, como o BackgroundWidget pinta.
    if (Metal::isValid(t.deskMaterial)) drawMetal(p, r, t.deskMaterial, app, true);
    drawBackgroundImage(p, r, t, bg);
    // Temas Animados: o clima da mesa, como o app pinta.
    AnimBg::paintPreview(p, r, t, live);
    // O mesmo degradê e grão que o BackgroundWidget pinta no app.
    BackgroundOverlay::paint(p, r, t);
}

void drawBackgroundImage(QPainter& p, const QRectF& r, const Theme::MiraTheme& t, const QPixmap& bg)
{
    if (bg.isNull()) return;
    p.save();
    p.setClipRect(r);
    const QSizeF s = bg.deviceIndependentSize();
    switch (t.backgroundMode) {
    case Theme::BgTile:
        p.drawTiledPixmap(r, bg);
        break;
    case Theme::BgStretch:
        p.drawPixmap(r, bg, QRectF(QPointF(0, 0), bg.size()));
        break;
    case Theme::BgCenter:
        p.drawPixmap(QRectF(r.center() - QPointF(s.width() / 2, s.height() / 2), s), bg, QRectF(QPointF(0, 0), bg.size()));
        break;
    case Theme::BgFit: {
        const QSizeF fit = s.scaled(r.size(), Qt::KeepAspectRatio);
        p.drawPixmap(QRectF(r.center() - QPointF(fit.width() / 2, fit.height() / 2), fit), bg, QRectF(QPointF(0, 0), bg.size()));
        break;
    }
    default: {
        const QSizeF cover = s.scaled(r.size(), Qt::KeepAspectRatioByExpanding);
        p.drawPixmap(QRectF(r.center() - QPointF(cover.width() / 2, cover.height() / 2), cover), bg, QRectF(QPointF(0, 0), bg.size()));
        break;
    }
    }
    p.restore();
}

// Parágrafo com recuo na primeira linha. Devolve o y logo abaixo dele.
qreal drawPara(QPainter& p, const QString& text, const QFont& font, qreal x, qreal y, qreal w,
               qreal lineH, qreal indent, qreal maxY)
{
    QTextLayout layout(text, font);
    layout.beginLayout();
    qreal ly = 0;
    bool first = true;
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) break;
        const qreal off = first ? indent : 0;
        line.setLineWidth(w - off);
        line.setPosition(QPointF(off, ly + (lineH - line.height()) / 2));
        ly += lineH;
        first = false;
    }
    layout.endLayout();
    if (y < maxY) {
        p.save();
        p.setClipRect(QRectF(x - 2, y, w + 4, qMax(0.0, maxY - y)), Qt::IntersectClip);
        layout.draw(&p, QPointF(x, y));
        p.restore();
    }
    return y + ly;
}

// Texto da folha: o lorem da prévia de temas antiga (tributo, pedido do
// usuário) e, depois dele, o lorem clássico. Latim não se traduz.
const QStringList& sheetText()
{
    static const QStringList t = {
        QStringLiteral("Lorem ipsum dolor sit amet, consectetur adipiscing elit. Sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco."),
        QStringLiteral("Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum."),
        QStringLiteral("Sed ut perspiciatis unde omnis iste natus error sit voluptatem accusantium doloremque laudantium, totam rem aperiam, eaque ipsa quae ab illo inventore veritatis et quasi architecto beatae vitae dicta sunt explicabo."),
        QStringLiteral("Nemo enim ipsam voluptatem quia voluptas sit aspernatur aut odit aut fugit, sed quia consequuntur magni dolores eos qui ratione voluptatem sequi nesciunt."),
        QStringLiteral("Neque porro quisquam est, qui dolorem ipsum quia dolor sit amet, consectetur, adipisci velit, sed quia non numquam eius modi tempora incidunt ut labore et dolore magnam aliquam quaerat voluptatem."),
        QStringLiteral("Ut enim ad minima veniam, quis nostrum exercitationem ullam corporis suscipit laboriosam, nisi ut aliquid ex ea commodi consequatur?"),
        QStringLiteral("Quis autem vel eum iure reprehenderit qui in ea voluptate velit esse quam nihil molestiae consequatur, vel illum qui dolorem eum fugiat quo voluptas nulla pariatur?"),
        QStringLiteral("At vero eos et accusamus et iusto odio dignissimos ducimus qui blanditiis praesentium voluptatum deleniti atque corrupti quos dolores et quas molestias excepturi sint occaecati cupiditate non provident."),
        QStringLiteral("Similique sunt in culpa qui officia deserunt mollitia animi, id est laborum et dolorum fuga."),
        QStringLiteral("Et harum quidem rerum facilis est et expedita distinctio. Nam libero tempore, cum soluta nobis est eligendi optio cumque nihil impedit quo minus id quod maxime placeat facere possimus, omnis voluptas assumenda est."),
        QStringLiteral("Temporibus autem quibusdam et aut officiis debitis aut rerum necessitatibus saepe eveniet ut et voluptates repudiandae sint et molestiae non recusandae."),
    };
    return t;
}

const QStringList& refText()
{
    static const QStringList t = {
        QStringLiteral("Curabitur pretium tincidunt lacus. Nulla gravida orci a odio."),
        QStringLiteral("Nullam varius, turpis et commodo pharetra, est eros bibendum elit, nec luctus magna felis sollicitudin mauris. Integer in mauris eu nibh euismod gravida. Duis ac tellus et risus vulputate vehicula."),
        QStringLiteral("Donec lobortis risus a elit. Etiam tempor. Ut ullamcorper, ligula eu tempor congue, eros est euismod turpis, id tincidunt sapien risus a quam. Maecenas fermentum consequat mi. Donec fermentum."),
        QStringLiteral("Pellentesque malesuada nulla a mi. Duis sapien sem, aliquet nec, commodo eget, consequat quis, neque. Aliquam faucibus, elit ut dictum aliquet, felis nisl adipiscing sapien, sed malesuada diam lacus eget erat."),
    };
    return t;
}

// Cores das gavetas são do PROJETO (o escritor escolhe), não do tema — ficam
// fixas como no print do app.
struct DrawerIcon { QString svg; QChar letter; QColor color; };
const QList<DrawerIcon>& drawerIcons()
{
    static const QList<DrawerIcon> d = {
        { QString(), QLatin1Char('T'), QColor(0xc0, 0x26, 0xd3) },
        { QStringLiteral(":/icons/elements/user.svg"), QChar(), QColor(0xdc, 0x26, 0x26) },
        { QStringLiteral(":/icons/elements/map.svg"), QChar(), QColor(0x15, 0x80, 0x3d) },
        { QStringLiteral(":/icons/elements/file.svg"), QChar(), QColor(0xea, 0xb3, 0x08) },
        { QStringLiteral(":/icons/elements/manuscript.svg"), QChar(), QColor(0x25, 0x63, 0xeb) },
    };
    return d;
}

void drawDrawerIcon(QPainter& p, const DrawerIcon& d, const QRectF& r)
{
    if (!d.letter.isNull()) {
        p.setPen(d.color);
        p.setFont(serifFont(r.height() * 1.0, QFont::Bold));
        p.drawText(r.adjusted(-4, -4, 4, 4), Qt::AlignCenter, QString(d.letter));
    } else {
        drawIcon(p, d.svg, r, d.color);
    }
}

// ------------------------------------------------------------ geometria
// Uma só fonte de verdade pra onde cada coisa fica na cena: a pintura e o
// clique do Criador de Temas (regions) leem daqui.

const QRectF kLeftBar(7, 43, 38, kSceneH - 43 + 61);   // passa do chão: a janela desce com a barra de cima
const QRectF kSheet(410, 42, 666, kSceneH - 42 + 60);
const QRectF kTitle(410, 54, 666, 20);
const QRectF kColumn(488, 148, 510, kSceneH - 148 + 60);
const QRectF kRefMenu(1100, 86, kSceneW - 1100 + 1, 600);
const QRectF kCounter(54, 643, 192, 107);
const QRectF kCounterTab(57, 630, 14, 13);
const QRectF kRing(64, 668, 48, 48);
const QRectF kDrawer(56, -1, 252, kSceneH + 2);
const QRectF kNewChar(64, 43, 236, 28);

enum ItemKind { Icon, Text, Glyph };
struct TbItem { ItemKind k; QString a; QString b; qreal w; };
const QList<TbItem>& toolbarItems()
{
    const QString I = QStringLiteral(":/icons/");
    static const QList<TbItem> items = {
        {Icon, I + "fullscreen.svg", {}, 20}, {Icon, I + "home.svg", {}, 20}, {Icon, I + "save-project.svg", {}, 20},
        {Icon, I + "loadproject.svg", {}, 20}, {Icon, I + "newproject.svg", {}, 20}, {Icon, I + "download.svg", {}, 20},
        {Icon, I + "theme-panel.svg", {}, 20}, {Icon, I + "settings.svg", {}, 20}, {Glyph, QStringLiteral("?"), {}, 20},
        {Icon, I + "font-size.svg", QStringLiteral("14.5"), 40}, {Text, QStringLiteral("Times New Roman"), {}, 96},
        {Icon, I + "text-spacing.svg", QStringLiteral("1.1"), 34}, {Glyph, QStringLiteral("¶"), QStringLiteral("dot"), 20},
        {Icon, I + "align-left.svg", {}, 20}, {Icon, I + "focusmode-off.svg", {}, 20}, {Icon, I + "layout.svg", {}, 20},
        {Glyph, QStringLiteral("B"), {}, 20}, {Glyph, QStringLiteral("I"), {}, 20}, {Glyph, QStringLiteral("U"), {}, 20}, {Glyph, QStringLiteral("S"), {}, 20},
        {Icon, I + "add-image.svg", {}, 20}, {Icon, I + "search.svg", {}, 20}, {Icon, I + "repetitions.svg", {}, 20},
        {Icon, I + "read-aloud.svg", {}, 20}, {Icon, I + "compare.svg", {}, 20}, {Icon, I + "constructor.svg", {}, 20},
        {Icon, I + "pensario.svg", {}, 20}, {Icon, I + "stats-chart.svg", {}, 20}, {Icon, I + "refmenu.svg", {}, 20},
        {Icon, I + "reminder.svg", {}, 20}, {Icon, I + "elements/star.svg", {}, 20},
    };
    return items;
}

enum LbKind { LbIcon, LbRule, LbAdd, LbDrawer };
struct LbItem { LbKind k; QString svg; int drawer; QRectF r; };
QList<LbItem> leftBarItems()
{
    QList<LbItem> out;
    const qreal cx = kLeftBar.center().x();
    qreal y = 43 + 12;
    const QString L = QStringLiteral(":/icons/leftbar/");
    auto item = [&](const QString& svg) { out.append({LbIcon, svg, -1, QRectF(cx - 12, y, 24, 24)}); y += 24 + 12; };
    auto rule = [&]() { out.append({LbRule, {}, -1, QRectF(cx - 11, y - 3, 22, 1)}); y += 1 + 12 - 6; };
    item(L + "projectinfo.svg");
    rule();
    item(L + "whiteboard.svg");
    item(L + "timeline.svg");
    rule();
    item(L + "manuscriptpanel.svg");
    item(L + "outline.svg");
    item(L + "groups.svg");
    rule();
    out.append({LbAdd, {}, -1, QRectF(cx - 11, y + 1, 22, 22)});
    y += 24 + 12;
    for (int i = 0; i < drawerIcons().size(); ++i) { out.append({LbDrawer, {}, i, QRectF(cx - 12, y, 24, 24)}); y += 24 + 12; }
    return out;
}

// Ícones do cabeçalho e do trilho da Referência (centro de cada um).
QList<QRectF> refMenuIconRects()
{
    QList<QRectF> out;
    qreal hx = kSceneW - 10 - 12;
    for (int i = 0; i < 7; ++i) { out.append(QRectF(hx, 86 + 8, 12, 12)); hx -= 12 + 13; }
    const qreal rcx = 1100 + 17;
    qreal ry = 86 + 29 + 12;
    out.append(QRectF(rcx - 6, ry, 12, 12));  // painel
    ry += 12 + 11 + (19 + 11) * 3;
    out.append(QRectF(rcx - 6, ry, 12, 12));  // estrela
    ry += 12 + 11;
    out.append(QRectF(rcx - 6, ry, 12, 12));  // relógio
    return out;
}

// ------------------------------------------------------------ pintura

// ------------------------------------------------------------ barras do usuário
// (2.5, pedido do Pe) A prévia veste a barra de cima que a pessoa usa (estilo e
// posição, lidos das Configurações) e a barra da direita quando ela está ligada.
// O resto da janela desce ou sobe com a altura da barra de cima.

struct Chrome {
    int bar = 6;            // TopToolbar::BarStyle: 0 clássica, 1 completas, 2 simples, 3 só abas, 4 cartão, 5 pasta, 6 giratória
    bool floating = true;
    bool side = false;      // barra na lateral (a clássica, em pé)
    bool rightBar = true;
};

Chrome chrome()
{
    const QSettings s;
    Chrome ch;
    ch.bar = s.value(QStringLiteral("ui/topToolbarStyle"), 6).toInt();
    if (ch.bar < 0 || ch.bar > 6) ch.bar = 0;
    const QString fk = QStringLiteral("ui/topToolbarRibbonFloating");
    ch.floating = s.contains(fk) ? s.value(fk).toBool() : (ch.bar == 0 || ch.bar == 6);
    ch.side = s.value(QStringLiteral("ui/topToolbarSide"), int(Qt::TopEdge)).toInt() != int(Qt::TopEdge);
    ch.rightBar = s.value(QStringLiteral("ui/rightBarEnabled"), true).toBool();
    if (ch.side) { ch.bar = 0; ch.floating = true; }
    return ch;
}

constexpr qreal kSheetCX = 743.0;   // centro da folha na cena

qreal barHeight(const Chrome& ch)
{
    if (ch.side) return 0;
    switch (ch.bar) {
    case 1: return 93;
    case 2: return 54;
    case 3: return 24;
    case 4: return 67;
    case 5: return 46;
    case 6: return 33;
    default: return 41;
    }
}

enum SlotKind { SIcon, SGlyph, SBox, SSep, SQ, SReel, STab, SFile, SLabel, SBig, SText };
struct Slot {
    SlotKind k;
    QString a;      // ícone (svg) ou texto
    QString b;      // rótulo ao lado / embaixo
    QRectF r;
    bool on = false;     // aba aberta, caret, ponto
};
struct BarShape { QRectF r; qreal tl, tr_, br, bl; bool card = false; };
struct Geo {
    Chrome ch;
    qreal topH = 41;
    qreal dy = 0;           // quanto a janela abaixo da barra desce (negativo sobe)
    qreal dyDrawer = 0;     // a gaveta aberta (de ponta a ponta começa embaixo da barra)
    qreal refDx = 0;        // a Referência abre ao lado da barra da direita
    bool edge = false;      // barra de cima de ponta a ponta, emendada na lateral
    QRectF rightBar;        // vazio = desligada
    QList<BarShape> shapes;
    QList<Slot> items;
};

QString ttr(const char* s) { return QCoreApplication::translate("TopToolbar", s); }

// Linha de comandos da seção Editor (a mesma da faixa real), a partir de x.
// Devolve o x logo depois do último item.
qreal editorRow(QList<Slot>& out, qreal x, qreal cy, bool labels)
{
    const QString I = QStringLiteral(":/icons/");
    auto add = [&](SlotKind k, const QString& a, const QString& b, qreal w, qreal h, bool on = false) {
        out.append({ k, a, b, QRectF(x, cy - h / 2, w, h), on });
        x += w;
    };
    add(SBox, QStringLiteral("Alegreya"), QString(), 82, 18, true);  x += 3;
    add(SBox, QStringLiteral("16"), QString(), 30, 18, true);        x += 8;
    add(SSep, {}, {}, 1, 16);                                        x += 7;
    for (const char* n : { "bold.svg", "italic.svg", "underline.svg", "strikethrough.svg" }) { add(SIcon, I + n, {}, 18, 18); x += 2; }
    x += 5; add(SSep, {}, {}, 1, 16); x += 7;
    add(SIcon, I + "align-left.svg", {}, 26, 18, true);              x += 4;
    add(SIcon, I + "text-spacing.svg", QStringLiteral("1.1"), 36, 18, true); x += 2;
    add(SGlyph, QStringLiteral("¶"), QStringLiteral("dot"), 16, 18); x += 7;
    add(SSep, {}, {}, 1, 16);                                        x += 8;
    if (labels) {
        add(SIcon, I + "page-setup.svg", ttr("Página"), 56, 18, true); x += 6;
        add(SIcon, I + "add-image.svg", ttr("Imagem"), 52, 18);        x += 6;
        add(SIcon, I + "search.svg", ttr("Buscar"), 52, 18);
    } else {
        add(SIcon, I + "page-setup.svg", {}, 18, 18); x += 4;
        add(SIcon, I + "add-image.svg", {}, 18, 18);  x += 4;
        add(SIcon, I + "search.svg", {}, 18, 18);
    }
    return x;
}

// Abas das seções. Devolve o x depois da última.
qreal tabsRow(QList<Slot>& out, qreal x, qreal cy, const Chrome& ch, qreal h = 20)
{
    QStringList names = { ttr("Editor"), ttr("Revisão") };
    if (!ch.rightBar) names << ttr("Mundo");
    names << ttr("Ambiente");
    const QFontMetricsF fm(uiFont(9.5));
    for (int i = 0; i < names.size(); ++i) {
        const qreal w = fm.horizontalAdvance(names.at(i)) + 22;
        out.append({ STab, names.at(i), QString(), QRectF(x, cy - h / 2, w, h), i == 0 });
        x += w + 2;
    }
    return x;
}

void shiftSlots(QList<Slot>& s, int from, qreal dx)
{
    for (int i = from; i < s.size(); ++i) s[i].r.translate(dx, 0);
}

Geo geometry(const Chrome& ch)
{
    Geo g;
    g.ch = ch;
    g.topH = barHeight(ch);
    g.dy = ch.side ? -34 : g.topH - 41;
    g.edge = !ch.side && !ch.floating;
    g.dyDrawer = g.edge ? g.topH + 1 : 0;
    if (ch.rightBar) {
        g.rightBar = QRectF(kSceneW - 33, 43 + g.dy, 34, 6 * 26 + 14);
        g.refDx = -38;
    }
    const QString I = QStringLiteral(":/icons/");
    auto& sl = g.items;
    const qreal H = g.topH;

    if (ch.side) {
        // Barra clássica em pé, encostada na direita (o app a põe na lateral).
        const QRectF bar(kSceneW - 41, -1, 42, kSceneH + 2);
        g.shapes.append({ bar, 0, 0, 0, 0 });
        qreal y = 12;
        for (const char* n : { "home.svg", "newproject.svg", "loadproject.svg", "save-project.svg", "download.svg",
                               "font-size.svg", "text-spacing.svg", "align-left.svg", "bold.svg", "italic.svg",
                               "underline.svg", "add-image.svg", "search.svg", "focusmode-off.svg", "theme-panel.svg", "settings.svg" }) {
            sl.append({ SIcon, I + n, {}, QRectF(bar.center().x() - 9, y, 18, 18) });
            y += 30;
        }
        if (ch.rightBar) { g.rightBar.translate(-42, 0); g.refDx -= 42; }
        else g.refDx = -42;
        return g;
    }

    if (ch.bar == 0) {
        // Clássica: a de sempre. Com a barra da direita ligada, os botões do
        // projeto saem dela (vão pra plaquinha da direita).
        static const QSet<QString> project = { "constructor.svg", "pensario.svg", "stats-chart.svg", "refmenu.svg",
                                               "reminder.svg", "elements/star.svg" };
        QList<TbItem> items;
        for (const TbItem& it : toolbarItems())
            if (!(ch.rightBar && it.k == Icon && project.contains(it.a.mid(I.size())))) items.append(it);
        qreal total = 0;
        for (const auto& it : items) total += it.w;
        const qreal gap = 12;
        const qreal content = total + gap * (items.size() - 1);
        const qreal barW = content + 32;
        const QRectF bar = g.edge ? QRectF(-1, -1, kSceneW + 2, H + 1)
                                  : QRectF(kSheetCX - barW / 2, -1, barW, H);
        g.shapes.append({ bar, 0, 0, g.edge ? 0.0 : -1.0, g.edge ? 0.0 : -1.0 });
        qreal x = kSheetCX - content / 2;
        for (const auto& it : items) {
            SlotKind k = it.k == Icon ? SIcon : it.k == Text ? SText : SGlyph;
            sl.append({ k, it.a, it.b, QRectF(x, H / 2 - 10, it.w, 20) });
            x += it.w + gap;
        }
        return g;
    }

    if (ch.bar == 6) {
        // Giratória: o Q, o rolo das seções, os comandos e o salvar.
        QList<Slot> row;
        qreal x = 0;
        const qreal cy = H / 2;
        row.append({ SQ, QString(), QString(), QRectF(x, cy - 9, 20, 18), true }); x += 26;
        row.append({ SReel, ttr("Editor"), ttr("Ambiente") + QLatin1Char('|') + ttr("Revisão"), QRectF(x, 0, 52, H) }); x += 58;
        x = editorRow(row, x, cy, true);
        x += 12;
        row.append({ SIcon, I + "save-project.svg", {}, QRectF(x, cy - 9, 18, 18) }); x += 22;
        row.append({ SIcon, I + "ribbon-mode.svg", {}, QRectF(x, cy - 9, 18, 18) }); x += 18;
        const qreal content = x;
        const qreal barW = content + 20;
        const QRectF bar = g.edge ? QRectF(-1, -1, kSceneW + 2, H + 1)
                                  : QRectF(kSheetCX - barW / 2, -1, barW, H + 1);
        g.shapes.append({ bar, 0, 0, g.edge ? 0.0 : -1.0, g.edge ? 0.0 : -1.0 });
        shiftSlots(row, 0, kSheetCX - content / 2);
        sl += row;
        return g;
    }

    // Faixas com abas (completas, simples, cartão, pasta, só as abas).
    const bool qMark = ch.bar == 4 || ch.bar == 5;
    const qreal left = 50;   // o conteúdo começa alinhado com a borda da barra lateral
    QRectF bar = g.edge ? QRectF(-1, -1, kSceneW + 2, H + 1) : QRectF(kSheetCX - 470, -1, 940, H + 1);
    g.shapes.append({ bar, 0, 0, g.edge ? 0.0 : -1.0, g.edge ? 0.0 : -1.0 });
    const qreal x0 = g.edge ? left : bar.left() + 14;
    const qreal tabsCy = ch.bar == 5 ? 13 : 12;
    qreal x = x0;
    if (qMark) { sl.append({ SQ, QString(), QString(), QRectF(x, tabsCy - 9, 20, 18), true }); x += 30; }
    else { sl.append({ SFile, ttr("Arquivo"), QString(), QRectF(x, 2, 42, 20) }); x += 50; }
    // ponta direita: salvar e opções da faixa
    const qreal rx = (g.edge ? kSceneW - 14 : bar.right() - 12) - 18;
    sl.append({ SIcon, I + "ribbon-mode.svg", {}, QRectF(rx, tabsCy - 9, 18, 18) });
    sl.append({ SIcon, I + "save-project.svg", {}, QRectF(rx - 24, tabsCy - 9, 18, 18) });

    if (ch.bar == 5) {
        // Pasta: as abas e os comandos centralizados com a folha.
        const int tabFrom = sl.size();
        const qreal tw = tabsRow(sl, 0, tabsCy, ch, 20) - 2;
        shiftSlots(sl, tabFrom, kSheetCX - tw / 2);
        const int rowFrom = sl.size();
        const qreal rw = editorRow(sl, 0, 34, true);
        shiftSlots(sl, rowFrom, kSheetCX - rw / 2);
        return g;
    }
    tabsRow(sl, x, tabsCy, ch);
    if (ch.bar == 3) return g;                       // só as abas
    if (ch.bar == 2) { editorRow(sl, x0, 40, true); return g; }
    if (ch.bar == 4) {
        const qreal rw = editorRow(sl, x0 + 10, 45, true);
        Q_UNUSED(rw);
        const QRectF card(x0, 29, (g.edge ? kSceneW - 14 : bar.right() - 12) - x0, 32);
        g.shapes.append({ card, 4, 4, 4, 4, true });
        return g;
    }
    // Completas: grupos com botões grandes e o nome embaixo.
    const qreal top = 28;
    x = x0 + 4;
    auto group = [&](const QString& name, qreal from, qreal to) {
        sl.append({ SLabel, name, QString(), QRectF(from, top + 54, to - from, 10) });
        sl.append({ SSep, {}, {}, QRectF(to + 6, top + 4, 1, 58) });
    };
    {   // Fonte
        const qreal gx = x;
        sl.append({ SBox, QStringLiteral("Alegreya"), QString(), QRectF(x, top + 6, 82, 18), true });
        sl.append({ SBox, QStringLiteral("16"), QString(), QRectF(x + 86, top + 6, 30, 18), true });
        qreal ix = x;
        for (const char* n : { "bold.svg", "italic.svg", "underline.svg", "strikethrough.svg" }) {
            sl.append({ SIcon, I + n, {}, QRectF(ix, top + 30, 18, 18) }); ix += 22;
        }
        x += 120;
        group(ttr("Fonte"), gx, x);
        x += 14;
    }
    {   // Parágrafo
        const qreal gx = x;
        qreal ix = x;
        for (const char* n : { "align-left.svg", "align-center.svg", "align-right.svg", "align-justify.svg" }) {
            sl.append({ SIcon, I + n, {}, QRectF(ix, top + 6, 18, 18), qstrcmp(n, "align-left.svg") == 0 }); ix += 22;
        }
        sl.append({ SIcon, I + "text-spacing.svg", QStringLiteral("1.1"), QRectF(x, top + 30, 36, 18), true });
        sl.append({ SGlyph, QStringLiteral("¶"), QStringLiteral("dot"), QRectF(x + 42, top + 30, 16, 18) });
        x += 96;
        group(ttr("Parágrafo"), gx, x);
        x += 14;
    }
    const struct { const char* svg; const char* label; const char* group; } bigs[] = {
        { "page-setup.svg", "Página", "Página" }, { "add-image.svg", "Imagem", "Inserir" }, { "search.svg", "Buscar", "Edição" } };
    for (const auto& b : bigs) {
        sl.append({ SBig, I + b.svg, ttr(b.label), QRectF(x, top + 2, 40, 48) });
        group(ttr(b.group), x, x + 40);
        x += 54;
    }
    return g;
}

QImage tintedQ(const QColor& c)
{
    static QHash<QRgb, QImage> cache;
    if (cache.contains(c.rgba())) return cache.value(c.rgba());
    QImage img = QImage(QStringLiteral(":/app/splash-letters/q.png")).scaledToHeight(64, Qt::SmoothTransformation)
                     .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&img);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(img.rect(), c);
    p.end();
    cache.insert(c.rgba(), img);
    return img;
}

void paintTopBar(QPainter& p, const Pal& c, const Geo& g)
{
    const QString key = Theme::PanelKey::TopToolbar;
    for (const BarShape& s : g.shapes) {
        if (s.card) {
            p.setPen(c.pen(key, s.r));
            p.setBrush(withAlpha(opaque(c.app), 0.55));
            p.drawRoundedRect(s.r, s.tl, s.tl);
            continue;
        }
        if (g.edge) {
            // Teto da janela: a borda só embaixo, e não onde a lateral desce emendada.
            panelFill(p, s.r, c, key);
            p.setPen(c.pen(key, s.r));
            p.drawLine(QPointF(kLeftBar.right(), s.r.bottom()), QPointF(s.r.right(), s.r.bottom()));
            continue;
        }
        const qreal br = s.br < 0 ? c.r : s.br, bl = s.bl < 0 ? c.r : s.bl;
        panelRect(p, s.r, c, s.tl, s.tr_, br, bl, key);
    }
    const QColor textCol = c.icSet ? c.ic : c.ui;
    const QColor fontCol = c.icSet ? c.ic : c.br;
    const QString caret = QStringLiteral(":/icons/caret-down.svg");
    for (const Slot& s : g.items) {
        const QRectF r = s.r;
        const qreal cy = r.center().y();
        switch (s.k) {
        case SIcon: {
            const bool label = !s.b.isEmpty();
            const QRectF ir(label || s.on ? r.left() + 2 : r.center().x() - 6.5, cy - 6.5, 13, 13);
            drawIcon(p, s.a, ir, c.ic);
            if (label) {
                p.setPen(textCol);
                p.setFont(uiFont(9));
                p.drawText(QRectF(ir.right() + 4, cy - 8, r.right() - ir.right() - 4, 16), Qt::AlignVCenter | Qt::AlignLeft, s.b);
            }
            if (s.on) drawIcon(p, caret, QRectF(r.right() - 7, cy - 3, 6, 6), c.ic);
            break;
        }
        case SText:
            p.setPen(fontCol);
            p.setFont(serifFont(10.5, QFont::DemiBold));
            p.drawText(r, Qt::AlignCenter, s.a);
            break;
        case SGlyph: {
            QFont f = serifFont(11.5, QFont::Bold);
            if (s.a == QLatin1String("I")) f.setItalic(true);
            if (s.a == QLatin1String("U")) f.setUnderline(true);
            if (s.a == QLatin1String("S")) f.setStrikeOut(true);
            if (s.a == QLatin1String("?")) f = uiFont(11, QFont::DemiBold);
            p.setFont(f);
            p.setPen(c.ic);
            p.drawText(QRectF(r.left(), cy - 9, r.width(), 18), Qt::AlignCenter, s.a);
            if (s.b == QLatin1String("dot")) {
                p.setPen(Qt::NoPen);
                p.setBrush(c.dg);
                p.drawRoundedRect(QRectF(r.right() - 6, cy - 9, 5, 5), 1, 1);
            }
            break;
        }
        case SBox:
            p.setPen(Qt::NoPen);
            p.setBrush(withAlpha(opaque(c.app), 0.6));
            p.drawRoundedRect(r, 3, 3);
            p.setPen(s.a.at(0).isDigit() ? textCol : fontCol);
            p.setFont(s.a.at(0).isDigit() ? uiFont(9) : serifFont(10, QFont::DemiBold));
            p.drawText(r.adjusted(4, 0, -12, 0), Qt::AlignCenter, s.a);
            drawIcon(p, caret, QRectF(r.right() - 10, cy - 3, 6, 6), c.ic);
            break;
        case SSep:
            p.fillRect(QRectF(r.left(), cy - r.height() / 2, 1, r.height()), c.sb);
            break;
        case SQ: {
            const QImage q = tintedQ(c.ac);
            const qreal h = r.height() - 4, w = h * q.width() / q.height();
            p.drawImage(QRectF(r.left(), cy - h / 2, w, h), q);
            drawIcon(p, caret, QRectF(r.left() + w + 3, cy - 2, 6, 6), c.ic);
            break;
        }
        case SReel: {
            const QStringList ghost = s.b.split(QLatin1Char('|'));
            p.setFont(serifFont(10.5, QFont::Normal, true));
            p.setPen(c.br);
            p.drawText(QRectF(r.left(), cy - 8, r.width(), 16), Qt::AlignCenter, s.a);
            QFont gf = serifFont(7.5, QFont::Normal, true);
            p.setFont(gf);
            p.setPen(withAlpha(c.mu, 0.45));
            p.drawText(QRectF(r.left(), cy - 17, r.width(), 9), Qt::AlignCenter, ghost.value(0));
            p.drawText(QRectF(r.left(), cy + 8, r.width(), 9), Qt::AlignCenter, ghost.value(1));
            p.fillRect(QRectF(r.left() + 6, cy + 7, r.width() - 12, 1), withAlpha(c.ac, 0.8));
            break;
        }
        case STab:
            p.setFont(uiFont(9.5, s.on ? QFont::DemiBold : QFont::Normal));
            p.setPen(s.on ? c.br : c.mu);
            p.drawText(r, Qt::AlignCenter, s.a);
            if (s.on) p.fillRect(QRectF(r.left() + 3, r.bottom() - 1, r.width() - 6, 2), c.ac);
            break;
        case SFile:
            p.setPen(Qt::NoPen);
            p.setBrush(c.ac);
            p.drawRoundedRect(r, 2, 2);
            p.setPen(contrast(c.ac, QColor(255, 255, 255)) >= 3.0 ? QColor(255, 255, 255) : QColor(20, 20, 20));
            p.setFont(uiFont(9, QFont::DemiBold));
            p.drawText(r, Qt::AlignCenter, s.a);
            break;
        case SLabel:
            p.setPen(c.mu);
            p.setFont(uiFont(7));
            p.drawText(r, Qt::AlignCenter, s.a);
            break;
        case SBig:
            drawIcon(p, s.a, QRectF(r.center().x() - 10, r.top() + 4, 20, 20), c.ic);
            p.setPen(textCol);
            p.setFont(uiFont(8.5));
            p.drawText(QRectF(r.left() - 6, r.top() + 28, r.width() + 12, 14), Qt::AlignCenter, s.b);
            break;
        }
    }
}

QList<QRectF> rightBarIconRects(const Geo& g)
{
    QList<QRectF> out;
    if (g.rightBar.isEmpty()) return out;
    qreal y = g.rightBar.top() + 9;
    for (int i = 0; i < 6; ++i) {
        out.append(QRectF(g.rightBar.center().x() - 9, y, 18, 18));
        y += 26;
    }
    return out;
}

void paintRightBar(QPainter& p, const Pal& c, const Geo& g)
{
    if (g.rightBar.isEmpty()) return;
    panelRect(p, g.rightBar, c, c.r, 0, 0, c.r, Theme::PanelKey::RightBar);
    const QString I = QStringLiteral(":/icons/");
    const QStringList icons = { I + "construtor.svg", I + "refmenu.svg", I + "pensario.svg",
                                I + "reminder.svg", I + "stats-chart.svg", I + "elements/star.svg" };
    const auto rects = rightBarIconRects(g);
    for (int i = 0; i < icons.size(); ++i) {
        const QRectF ir = rects.at(i);
        drawIcon(p, icons.at(i), QRectF(ir.center().x() - 7, ir.center().y() - 7, 14, 14), c.ic);
        if (i == 1) {   // a Referência aberta na cena: o botão aceso
            p.setPen(QPen(withAlpha(c.ac, 0.9), 1));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(ir.adjusted(-2, -2, 2, 2), 3, 3);
        }
    }
}

void paintLeftBar(QPainter& p, const Pal& c, bool drawerOpen, bool joined = false)
{
    // Com a barra de cima de ponta a ponta, a lateral desce emendada nela (um L).
    if (joined) {
        const QRectF lr(-1, kLeftBar.top() - 2, kLeftBar.right() + 1, kLeftBar.height() + 2);
        panelFill(p, lr, c, Theme::PanelKey::LeftBar);
        p.setPen(c.pen(Theme::PanelKey::LeftBar, lr));
        p.drawLine(QPointF(lr.right(), lr.top()), QPointF(lr.right(), lr.bottom()));
    } else {
        panelRect(p, kLeftBar, c, c.r, c.r, 0, 0, Theme::PanelKey::LeftBar);
    }
    const QColor bd = c.border(Theme::PanelKey::LeftBar);
    for (const LbItem& it : leftBarItems()) {
        const QPointF m = it.r.center();
        switch (it.k) {
        case LbIcon:
            drawIcon(p, it.svg, QRectF(m.x() - 7.5, m.y() - 7.5, 15, 15), c.ic);
            break;
        case LbRule:
            p.fillRect(it.r, bd);
            break;
        case LbAdd:
            p.setPen(QPen(bd, 1, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(it.r, 3, 3);
            p.setPen(QPen(c.ic, 1.2));
            p.drawLine(QPointF(m.x() - 4, m.y()), QPointF(m.x() + 4, m.y()));
            p.drawLine(QPointF(m.x(), m.y() - 4), QPointF(m.x(), m.y() + 4));
            break;
        case LbDrawer:
            if (drawerOpen && it.drawer == 1) {
                p.setPen(QPen(c.ac, 1));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(it.r, 3, 3);
            }
            drawDrawerIcon(p, drawerIcons().at(it.drawer), QRectF(m.x() - 7.5, m.y() - 7.5, 15, 15));
            break;
        }
    }
}

void paintSheet(QPainter& p, const Pal& c, const Theme::MiraTheme& t)
{
    // Sombra projetada da folha (quando o tema pede): camadas de alpha baixo.
    if (t.pageShadowEnabled) {
        const QColor sc = col(t.pageShadowColor, QColor(0, 0, 0, 140));
        const int layers = qBound(3, int(t.pageShadowRadius * 0.75 / 2), 18);
        const qreal off = t.pageShadowOffset * 0.75;
        for (int i = layers; i >= 1; --i) {
            QColor s = sc;
            s.setAlphaF(sc.alphaF() * 0.9 / layers);
            p.setPen(Qt::NoPen);
            p.setBrush(s);
            p.drawRoundedRect(kSheet.adjusted(-i * 1.4, -i * 1.4 + off, i * 1.4, i * 1.4 + off), i, i);
        }
    }
    QColor fill = c.ed;
    fill.setAlpha(qMin(fill.alpha(), qBound(0, t.editorOpacity * 255 / 100, 255)));
    p.fillRect(kSheet, fill);
    // a imagem da folha, por cima da cor e por baixo do texto
    const PageBackground pageBg = PageBg::themeBackground(t);
    if (pageBg.isSet()) {
        p.save();
        p.translate(kSheet.topLeft());
        const QSize sz = kSheet.size().toSize();
        p.setClipRect(QRect(QPoint(0, 0), sz));
        PageBg::paint(p, sz, 0, { PageBg::Region{ 0, 1 << 28, pageBg } }, QRect(QPoint(0, 0), sz));
        p.restore();
    }
    // Título do DocHeader: fonte e cor próprias do tema (padrão: Lora na cor do texto).
    p.setPen(c.dh);
    p.setFont(serifFont(11.5, QFont::Bold, false, c.dhFont));
    p.drawText(kTitle, Qt::AlignCenter, tr("Capítulo 3"));
    const QFont f = serifFont(13);
    qreal y = kColumn.top();
    for (const QString& para : sheetText()) {
        p.setPen(c.tx);
        y = drawPara(p, para, f, kColumn.left(), y, kColumn.width(), 18, y == kColumn.top() ? 0 : 23, kSceneH) + 4.5;
        if (y > kSceneH) break;
    }
    // Barra de rolagem da página, no vão entre a folha e a Referência.
    p.setPen(QPen(c.bd, 1));
    p.setBrush(c.fill(QString()));
    p.drawRoundedRect(QRectF(1083, 100, 5, 560), 2.5, 2.5);
}

void avatar(QPainter& p, const QRectF& r, const Pal& c, qreal k, const QString& letter)
{
    p.setPen(Qt::NoPen);
    p.setBrush(mix(c.ac, k, c.mu));
    p.drawEllipse(r);
    p.setPen(opaque(c.ed));
    p.setFont(serifFont(r.height() * 0.47, QFont::DemiBold));
    p.drawText(r, Qt::AlignCenter, letter);
}

void paintRefMenu(QPainter& p, const Pal& c)
{
    const QRectF box = kRefMenu;
    panelRect(p, box, c, c.r, 0, 0, c.r, Theme::PanelKey::RefMenu);
    p.save();
    p.setClipRect(box.adjusted(1, 1, -1, -1));
    const QString I = QStringLiteral(":/icons/");
    // Cabeçalho
    p.setPen(c.ic);
    p.setFont(uiFont(9));
    p.drawText(QRectF(1110, 86, 12, 28), Qt::AlignVCenter, QStringLiteral("⁞⁞"));
    p.setPen(c.br);
    p.setFont(uiFont(9.5, QFont::DemiBold));
    p.drawText(QRectF(1124, 86, 120, 28), Qt::AlignVCenter, tr("Referência"));
    const QStringList head = { I + "close.svg", I + "elements/pin.svg", I + "edit.svg", QStringLiteral("Aa"),
                               I + "search.svg", I + "panel-left.svg", I + "layout.svg" };
    const auto iconRects = refMenuIconRects();
    for (int i = 0; i < head.size(); ++i) {
        const QRectF ir = iconRects.at(i);
        if (head.at(i) == QLatin1String("Aa")) {
            p.setPen(c.ic);
            p.setFont(uiFont(9));
            p.drawText(QRectF(ir.left() - 2, 86, 16, 28), Qt::AlignCenter, head.at(i));
        } else {
            drawIcon(p, head.at(i), ir, c.ic);
        }
    }
    p.fillRect(QRectF(box.left(), 86 + 28, box.width(), 1), c.sb);
    // Trilho
    const qreal railX = 1100, railW = 34, bodyTop = 86 + 29;
    p.fillRect(QRectF(railX + railW, bodyTop, 1, 600 - 29), c.sb);
    qreal ry = bodyTop + 12;
    const qreal rcx = railX + railW / 2;
    drawIcon(p, I + "panel-left.svg", QRectF(rcx - 6, ry, 12, 12), c.ic); ry += 12 + 11;
    avatar(p, QRectF(rcx - 9.5, ry, 19, 19), c, 0.80, QStringLiteral("I")); ry += 19 + 11;
    avatar(p, QRectF(rcx - 9.5, ry, 19, 19), c, 0.45, QStringLiteral("B")); ry += 19 + 11;
    avatar(p, QRectF(rcx - 9.5, ry, 19, 19), c, 0.15, QStringLiteral("O")); ry += 19 + 11;
    drawIcon(p, I + "elements/star.svg", QRectF(rcx - 6, ry, 12, 12), c.ic); ry += 12 + 11;
    drawIcon(p, I + "stats-clock.svg", QRectF(rcx - 6, ry, 12, 12), c.ic); ry += 12 + 11;
    p.fillRect(QRectF(rcx - 5, ry, 10, 13), c.mu); ry += 13 + 11;
    for (const auto& d : drawerIcons()) { drawDrawerIcon(p, d, QRectF(rcx - 6, ry, 12, 12)); ry += 12 + 11; }
    drawIcon(p, I + "elements/planet.svg", QRectF(rcx - 6, ry, 12, 12), c.ic);
    // Migalha, aba e conteúdo
    const qreal mx = railX + railW + 1, mw = box.right() - mx;
    const QString chap = tr("Capítulo 2 · A meada");
    p.setFont(uiFont(8.5));
    p.setPen(c.mu);
    const QString all = tr("Tudo");
    const qreal allW = QFontMetricsF(p.font()).horizontalAdvance(all);
    p.drawText(QRectF(mx + 12, bodyTop, 60, 24), Qt::AlignVCenter, all);
    p.drawText(QRectF(mx + 12 + allW + 7, bodyTop, 10, 24), Qt::AlignVCenter, QStringLiteral("›"));
    p.setPen(c.ui);
    p.drawText(QRectF(mx + 12 + allW + 20, bodyTop, mw, 24), Qt::AlignVCenter, chap);
    p.fillRect(QRectF(mx, bodyTop + 24, mw, 1), c.sb);
    const qreal tabY = bodyTop + 25;
    const qreal tabW = QFontMetricsF(uiFont(8.5)).horizontalAdvance(chap) + 34;
    p.setPen(Qt::NoPen);
    p.setBrush(c.hv);
    p.drawRoundedRect(QRectF(mx + 8, tabY + 4, tabW, 22), 3, 3);
    p.setPen(c.br);
    p.drawText(QRectF(mx + 16, tabY + 4, tabW, 22), Qt::AlignVCenter, chap);
    p.setPen(c.mu);
    p.drawText(QRectF(mx + tabW - 8, tabY + 4, 12, 22), Qt::AlignVCenter, QStringLiteral("×"));
    drawIcon(p, I + "doc-plus.svg", QRectF(box.right() - 34, tabY + 8, 10, 10), c.ic);
    drawIcon(p, I + "layout.svg", QRectF(box.right() - 18, tabY + 8, 10, 10), c.ic);
    p.fillRect(QRectF(mx, tabY + 26, mw, 1), c.sb);
    qreal cy = tabY + 27 + 9;
    p.setPen(c.br);
    p.setFont(uiFont(10.5, QFont::Bold));
    p.drawText(QRectF(mx + 10, cy, mw - 20, 14), Qt::AlignVCenter, chap);
    cy += 14 + 5;
    const QFont rf = serifFont(11);
    for (const QString& para : refText()) {
        p.setPen(c.ui);
        cy = drawPara(p, para, rf, mx + 10, cy, mw - 22, 16.5, 22, box.bottom() - 4) + 4;
    }
    p.restore();
}

void paintCounter(QPainter& p, const Pal& c)
{
    const QString key = Theme::PanelKey::Counter;
    panelShape(p, roundedPath(kCounterTab, 0, 0, 0, 0), c, key);
    p.setPen(c.ic);
    p.setFont(uiFont(6));
    p.drawText(kCounterTab, Qt::AlignCenter, QStringLiteral("▼"));
    QPainterPath body;
    body.addRoundedRect(kCounter, c.r, c.r);
    panelShape(p, body, c, key);
    const QRectF box = kCounter;
    p.setPen(c.br);
    p.setFont(uiFont(8));
    p.drawText(QRectF(64, 650, 100, 12), Qt::AlignVCenter, tr("Contador"));
    p.setPen(c.mu);
    p.setFont(uiFont(7));
    p.drawText(QRectF(box.right() - 110, 650, 100, 12), Qt::AlignVCenter | Qt::AlignRight, tr("Estatísticas ›"));
    // Anel tracejado da meta
    const QRectF arc = kRing.adjusted(4, 4, -4, -4);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 24; ++i) {
        p.setPen(QPen(c.ac, 5, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(arc, int((90 - i * 15) * 16), int(-11.5 * 16));
    }
    p.setPen(c.br);
    p.setFont(uiFont(9.5, QFont::Bold));
    p.drawText(QRectF(kRing.left(), kRing.top() + 13, kRing.width(), 13), Qt::AlignCenter, QStringLiteral("281%"));
    p.setPen(c.mu);
    p.setFont(uiFont(5.5));
    p.drawText(QRectF(kRing.left(), kRing.top() + 26, kRing.width(), 8), Qt::AlignCenter, tr("da meta"));
    const qreal kx = 124, kw = box.right() - 10 - kx;
    p.setFont(uiFont(7.5));
    p.drawText(QRectF(kx, 676, kw, 14), Qt::AlignVCenter, tr("Palavras"));
    p.drawText(QRectF(kx, 697, kw, 14), Qt::AlignVCenter, tr("Hoje"));
    p.setPen(c.br);
    p.setFont(uiFont(10, QFont::DemiBold));
    p.drawText(QRectF(kx, 676, kw, 14), Qt::AlignVCenter | Qt::AlignRight, QStringLiteral("1.936"));
    p.drawText(QRectF(kx, 697, kw, 14), Qt::AlignVCenter | Qt::AlignRight, QStringLiteral("50min"));
    p.setPen(c.mu);
    p.setFont(uiFont(7));
    p.drawText(QRectF(134, 728, 100, 12), Qt::AlignVCenter, tr("Meta batida!"));
}

struct Person { QString name; QString role; bool bond; const char* seg; qreal k; };
QList<Person> people()
{
    return {
        { QStringLiteral("Ilse Varga"), tr("protagonista"), true, "1111100111111", 0.22 },
        { QStringLiteral("Bram Tecelão"), tr("protagonista"), true, "1111100111110", 0.12 },
        { QStringLiteral("Oda"), tr("coadjuvante"), false, "0011100111011", 0.30 },
        { QStringLiteral("Nils"), tr("coadjuvante"), false, "0000000000001", 0.08 },
        { tr("O Coletor"), tr("antagonista"), false, "1110010111111", 0.40 },
        { QStringLiteral("Mestra Hild"), tr("coadjuvante"), false, "0110000011000", 0.18 },
    };
}
QRectF cardRect(int i) { return QRectF(71, 109 + i * (79 + 8), 219, 79); }
QRectF tagRect(int i, const QString& role)
{
    QFont tf = uiFont(6.5, QFont::Bold);
    tf.setLetterSpacing(QFont::AbsoluteSpacing, 0.5);
    tf.setCapitalization(QFont::AllUppercase);
    const QRectF card = cardRect(i);
    return QRectF(card.left() + 58 + 8, card.top() + 7, QFontMetricsF(tf).horizontalAdvance(role) + 8, 10);
}

void paintDrawer(QPainter& p, const Pal& c)
{
    const QString key = Theme::PanelKey::Drawers;
    const QRectF box = kDrawer;
    // Sombra suave da gaveta sobre a janela
    for (int i = 1; i <= 10; ++i) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 5));
        p.drawRect(box.adjusted(-i * 0.4, 0, i * 1.6, 0).translated(0, 3));
    }
    panelRect(p, box, c, 0, 0, 0, 0, key);
    const QString I = QStringLiteral(":/icons/");
    p.setPen(c.br);
    p.setFont(serifFont(11.5, QFont::DemiBold));
    p.drawText(QRectF(67, 0, 140, 38), Qt::AlignVCenter, tr("Personagens"));
    qreal hx = box.right() - 10 - 11;
    drawIcon(p, I + "close.svg", QRectF(hx, 13.5, 11, 11), c.ic); hx -= 11 + 11;
    p.setPen(QPen(c.border(key), 1));
    p.setBrush(c.hv);
    p.drawRoundedRect(QRectF(hx - 6, 12, 18, 14), 2, 2);
    p.setPen(c.ic);
    p.setFont(uiFont(9));
    p.drawText(QRectF(hx - 6, 10, 18, 14), Qt::AlignCenter, QStringLiteral("…"));
    hx -= 11 + 13;
    p.setPen(QPen(c.ic, 1.2));
    p.drawLine(QPointF(hx + 1, 19), QPointF(hx + 10, 19));
    hx -= 11 + 11;
    drawIcon(p, I + "search.svg", QRectF(hx, 13.5, 11, 11), c.ic);
    // Criar novo personagem
    const QRectF nb = kNewChar;
    p.setPen(QPen(withAlpha(c.dc, 0.55), 1));
    p.setBrush(mix(c.dc, 0.13, opaque(c.pn)));
    p.drawRoundedRect(nb, 2, 2);
    p.setPen(QPen(c.dc, 1.3));
    p.setBrush(Qt::NoBrush);
    const QRectF pc(nb.left() + 10, nb.center().y() - 6.5, 13, 13);
    p.drawEllipse(pc);
    p.drawLine(QPointF(pc.center().x() - 3.5, pc.center().y()), QPointF(pc.center().x() + 3.5, pc.center().y()));
    p.drawLine(QPointF(pc.center().x(), pc.center().y() - 3.5), QPointF(pc.center().x(), pc.center().y() + 3.5));
    p.setPen(c.dc);
    p.setFont(serifFont(11, QFont::DemiBold));
    p.drawText(QRectF(nb.left() + 32, nb.top(), nb.width() - 36, nb.height()), Qt::AlignVCenter, tr("Criar novo personagem"));
    // + Pasta
    const QRectF fold(64, 79, 48, 16);
    p.setPen(QPen(c.border(key), 1, Qt::DashLine));
    p.drawRoundedRect(fold, 2, 2);
    p.setPen(c.mu);
    p.setFont(uiFont(7));
    p.drawText(fold, Qt::AlignCenter, tr("+ Pasta"));
    // Cartões
    const auto ppl = people();
    const QColor cardBg = mix(c.ui, 0.05, opaque(c.fill(key)));
    for (int i = 0; i < ppl.size(); ++i) {
        const Person& pr = ppl.at(i);
        const QRectF card = cardRect(i);
        QPainterPath clip;
        clip.addRoundedRect(card, 4, 4);
        p.save();
        p.setClipPath(clip);
        p.fillRect(card, cardBg);
        const QRectF pic(card.left(), card.top(), 58, card.height());
        p.fillRect(pic, mix(c.dc, pr.k, c.mu));
        // Silhueta
        p.setOpacity(0.55);
        p.setPen(Qt::NoPen);
        p.setBrush(opaque(c.ed));
        p.drawRoundedRect(QRectF(pic.center().x() - 17, pic.bottom() - 40, 34, 46), 17, 17);
        p.drawEllipse(QRectF(pic.center().x() - 10, pic.bottom() - 56, 20, 20));
        p.setOpacity(1);
        p.restore();
        p.setPen(QPen(c.border(key), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(card, 4, 4);
        const qreal ix = card.left() + 58 + 8, iw = card.right() - 8 - ix;
        QFont tf = uiFont(6.5, QFont::Bold);
        tf.setLetterSpacing(QFont::AbsoluteSpacing, 0.5);
        tf.setCapitalization(QFont::AllUppercase);
        const QRectF tg = tagRect(i, pr.role);
        p.setPen(Qt::NoPen);
        p.setBrush(c.dc);
        p.drawRoundedRect(tg, 1.5, 1.5);
        p.setPen(opaque(c.ed));
        p.setFont(tf);
        p.drawText(tg, Qt::AlignCenter, pr.role);
        p.setPen(c.br);
        p.setFont(serifFont(11, QFont::DemiBold));
        p.drawText(QRectF(ix, card.top() + 19, iw, 15), Qt::AlignVCenter, pr.name);
        qreal bx = ix;
        if (pr.bond) {
            p.setPen(Qt::NoPen);
            p.setBrush(c.in);
            p.drawEllipse(QRectF(ix, card.top() + 38.5, 5, 5));
            bx += 9;
        }
        p.setPen(c.mu);
        p.setFont(uiFont(7));
        p.drawText(QRectF(bx, card.top() + 35, iw, 12), Qt::AlignVCenter,
                   pr.bond ? tr("1 vínculo") : tr("sem vínculos"));
        const qreal sw = (iw - 12 * 2) / 13.0;
        for (int k = 0; k < 13; ++k) {
            p.setPen(Qt::NoPen);
            p.setBrush(pr.seg[k] == '1' ? c.dc : c.border(key));
            p.drawRoundedRect(QRectF(ix + k * (sw + 2), card.bottom() - 9, sw, 3), 1, 1);
        }
    }
}

// Geometria da cena Editor (a folha em tamanho de leitura).
struct EditorGeo { qreal f, padX, titleTop, subTop, textTop; };
EditorGeo editorGeo(const QRectF& r)
{
    EditorGeo g;
    g.f = qBound(13.5, r.width() / 36.0, 19.0);
    g.padX = qRound(r.width() * 0.09);
    g.titleTop = r.top() + qRound(g.f * 1.6);
    g.subTop = g.titleTop + g.f * 1.4 + g.f * 0.2 * 0.78;
    g.textTop = g.subTop + g.f + g.f * 1.4 * 0.78;
    return g;
}

void paintEditor(QPainter& p, const QRectF& r, const Pal& c)
{
    p.fillRect(r, opaque(c.ed));
    const EditorGeo g = editorGeo(r);
    const qreal f = g.f;
    p.setPen(c.dh);
    p.setFont(serifFont(f * 1.05, QFont::Bold, false, c.dhFont));
    p.drawText(QRectF(r.left(), g.titleTop, r.width(), f * 1.4), Qt::AlignCenter, tr("Capítulo 3"));
    p.setPen(c.mu);
    p.setFont(serifFont(f * 0.78, QFont::Normal, true));
    p.drawText(QRectF(r.left(), g.subTop, r.width(), f), Qt::AlignCenter, tr("Cena 1"));
    qreal y = g.textTop;
    const QFont pf = serifFont(f);
    const qreal lh = f * 1.55;
    const QStringList& paras = sheetText();
    for (int i = 0; i < paras.size() && y < r.bottom(); ++i) {
        p.setPen(c.tx);
        const qreal top = y;
        y = drawPara(p, paras.at(i), pf, r.left() + g.padX, y, r.width() - g.padX * 2, lh, i == 0 ? 0 : f * 1.7, r.bottom());
        if (i == 2) {
            // Cursor no fim do terceiro parágrafo, como quem está escrevendo.
            QTextLayout l(paras.at(i), pf);
            l.beginLayout();
            qreal lw = 0; bool first = true; int n = 0;
            while (true) {
                QTextLine line = l.createLine();
                if (!line.isValid()) break;
                line.setLineWidth(r.width() - g.padX * 2 - (first ? f * 1.7 : 0));
                lw = line.naturalTextWidth() + (first ? f * 1.7 : 0);
                first = false; ++n;
            }
            l.endLayout();
            const qreal cx = r.left() + g.padX + lw + 2;
            const qreal cyy = top + (n - 1) * lh + (lh - f * 1.1) / 2;
            p.fillRect(QRectF(cx, cyy, 1.5, f * 1.1), c.tx);
        }
        y += f * 0.35;
    }
}

// Fundo + folha desfocados, a 1/4 da cena — o que o vidro dos painéis mostra.
QImage glassBackdrop(const Theme::MiraTheme& t, const Pal& c, const QPixmap& bg, qreal sheetDy)
{
    QImage img(QSize(int(kSceneW / 4), int(kSceneH / 4) + 1), QImage::Format_ARGB32_Premultiplied);
    img.fill(opaque(c.app));
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.scale(0.25, 0.25);
        drawBackground(p, QRectF(0, 0, kSceneW, kSceneH), t, c.app, bg);
        QColor fill = c.ed;
        fill.setAlpha(qMin(fill.alpha(), qBound(0, t.editorOpacity * 255 / 100, 255)));
        p.fillRect(kSheet.translated(0, sheetDy), fill);
    }
    PanelGlass::boxBlur(img, qMax(1, qRound(t.panelBlur * 0.75 / 4.0)));
    return img;
}

} // namespace

// Tema de roteiro: o front(ctx) dele por cima da folha da miniatura (a máquina,
// o que ele tiver na frente). area e sheet nas coordenadas do pintor.
static void scriptFront(QPainter& p, const QRectF& area, const QRectF& sheet, const Theme::MiraTheme& t, const Pal& c)
{
    if (t.animScene != ScriptTheme::kScene || t.scriptDir.isEmpty() || area.height() < 8) return;
    const double s = area.height() / kSceneH;
    ScriptTheme::Preview pv;
    pv.W = area.width() / s;
    pv.sheet = QRectF((sheet.left() - area.left()) / s, (sheet.top() - area.top()) / s, sheet.width() / s, sheet.height() / s);
    pv.app = c.app;
    pv.page = c.ed;
    pv.ink = c.tx;
    pv.accent = c.ac;
    pv.dark = c.app.lightnessF() < 0.5;
    p.save();
    p.setClipRect(area, Qt::IntersectClip);
    p.translate(area.topLeft());
    p.scale(s, s);
    ScriptTheme::paintPreviewFront(t.scriptDir, p, pv);
    p.restore();
}

void paintThumb(QPainter& p, const QRectF& r, const Theme::MiraTheme& t, const QPixmap& bg, qreal radius)
{
    const Pal c = palette(t);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    QPainterPath clip;
    clip.addRoundedRect(r, radius, radius);
    p.setClipPath(clip);
    drawBackground(p, r, t, c.app, bg);
    const qreal w = r.width(), h = r.height();
    const qreal lineH = qMax(2.0, h * 4.0 / 86.0);
    // Topbar: um tico mais larga que a folha, centrada nela.
    const QRectF tb(r.left() + w * 0.15, r.top() + h * 0.07, w * 0.78, h * 0.08);
    auto metalUnder = [&](const QRectF& b, qreal rad) {
        if (c.mat.isEmpty()) return;
        QPainterPath m;
        m.addRoundedRect(b, rad, rad);
        p.save();
        p.setClipPath(m, Qt::IntersectClip);
        drawMetal(p, b, c.mat, c.pn, false, c.matK);
        p.restore();
    };
    metalUnder(tb, tb.height() / 2);
    p.setPen(c.pen(Theme::PanelKey::TopToolbar, tb, c.bw > 1.2 ? 1.5 : 1));
    p.setBrush(c.mat.isEmpty() ? QBrush(opaque(c.fill(Theme::PanelKey::TopToolbar))) : QBrush(Qt::NoBrush));
    p.drawRoundedRect(tb, tb.height() / 2, tb.height() / 2);
    // Lateral
    const QRectF lb(r.left() + w * 0.04, r.top() + h * 0.20, w * 0.07, h * 0.72);
    const qreal lr = qMin(5.0 * h / 86.0, lb.width() / 2);
    metalUnder(lb, lr);
    p.setPen(c.pen(Theme::PanelKey::LeftBar, lb, c.bw > 1.2 ? 1.5 : 1));
    p.setBrush(c.mat.isEmpty() ? QBrush(opaque(c.fill(Theme::PanelKey::LeftBar))) : QBrush(Qt::NoBrush));
    p.drawRoundedRect(lb, lr, lr);
    // Folha, quase encostando na topbar
    const QRectF pg(r.left() + w * 0.22, r.top() + h * 0.17, w * 0.64, h * 0.83 + 1);
    const qreal pr = 3.0 * h / 86.0;
    p.setPen(Qt::NoPen);
    p.setBrush(opaque(c.ed));
    p.drawPath(roundedPath(pg, pr, pr, 0, 0));
    // Linhas de texto
    const qreal padX = pg.width() * 0.08, padT = pg.width() * 0.09;
    const qreal gap = pg.height() * 0.07;
    const qreal cw = pg.width() - padX * 2;
    const qreal widths[] = { 0.40, 0.92, 0.84, 0.70 };
    qreal ly = pg.top() + padT;
    p.setOpacity(0.75);
    for (int i = 0; i < 4; ++i) {
        p.setBrush(i == 0 ? c.mu : c.tx);
        p.drawRoundedRect(QRectF(pg.left() + padX, ly, cw * widths[i], lineH), lineH / 2, lineH / 2);
        ly += lineH + gap;
    }
    p.setOpacity(1);
    // Penina Typist: a máquina na frente da folha (e o destaque fica de fora: ela cobre o pé)
    if (t.animScene == Typist::kScene) {
        Typist::paintPreviewMachine(p, r, pg);
        p.restore();
        return;
    }
    // Destaque
    p.setBrush(c.ac);
    p.drawRoundedRect(QRectF(r.left() + w * 0.30, r.bottom() - h * 0.10 - lineH, w * 0.18, lineH), lineH / 2, lineH / 2);
    scriptFront(p, r, pg, t, c);
    p.restore();
}

void paintScene(QPainter& p, const QRectF& r, const Theme::MiraTheme& t, Scene scene, const QPixmap& bg)
{
    Pal c = palette(t);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setClipRect(r);
    if (scene == Editor) {
        paintEditor(p, r, c);
        p.restore();
        return;
    }
    const Geo g = geometry(chrome());
    if (t.panelBlur > 0 && t.panelOpacity < 100) c.glass = glassBackdrop(t, c, bg, g.dy);
    p.translate(r.topLeft());
    p.scale(r.width() / kSceneW, r.height() / kSceneH);
    const QRectF all(0, 0, kSceneW, kSceneH);
    drawBackground(p, all, t, c.app, bg, true);
    p.save(); p.translate(0, g.dy); paintSheet(p, c, t); p.restore();
    if (t.animScene == Typist::kScene) Typist::paintPreviewMachine(p, all, kSheet.translated(0, g.dy));
    scriptFront(p, all, kSheet.translated(0, g.dy), t, c);
    if (!g.edge) paintTopBar(p, c, g);
    p.save(); p.translate(g.refDx, g.dy); paintRefMenu(p, c); p.restore();
    if (scene == Writing) paintCounter(p, c);
    p.save(); p.translate(0, g.dy); paintLeftBar(p, c, scene == Drawers, g.edge); p.restore();
    paintRightBar(p, c, g);
    if (scene == Drawers) { p.save(); p.translate(0, g.dyDrawer); paintDrawer(p, c); p.restore(); }
    if (g.edge) paintTopBar(p, c, g);
    // Halo da folha (temas com pageGlowEnabled): no app ele fica ACIMA das barras e só do lado de
    // fora da folha (PageGlow em MainWindow.cpp); aqui a mesma conta, na escala da cena.
    if (t.pageGlowEnabled) {
        const QColor gc = col(t.pageShadowColor, QColor());
        const qreal blur = t.pageShadowRadius * 0.75, off = t.pageShadowOffset * 0.75, corner = t.panelRadius * 0.75;
        if (gc.isValid() && gc.alpha() > 0 && blur > 0) {
            const QRectF sheet = kSheet.translated(0, g.dy);
            p.save();
            QPainterPath outside;
            outside.addRect(all);
            outside.addRect(sheet);
            outside.setFillRule(Qt::OddEvenFill);
            p.setClipPath(outside, Qt::IntersectClip);
            p.setPen(Qt::NoPen);
            const QRectF core = sheet.translated(0, off);
            const int steps = qBound(8, int(blur), 48);
            for (int i = steps; i >= 1; --i) {
                const qreal k = qreal(i) / steps, grow = k * blur, falloff = (1.0 - k) * (1.0 - k);
                QColor s = gc;
                s.setAlphaF(qBound(0.0, gc.alphaF() * falloff * 0.5, 1.0));
                p.setBrush(s);
                const qreal rr = corner + grow * 0.5;
                p.drawRoundedRect(core.adjusted(-grow, -grow, grow, grow), rr, rr);
            }
            p.restore();
        }
    }
    p.restore();
}

QList<Region> regions(Scene scene, const QRectF& r)
{
    QList<Region> out;
    if (scene == Editor) {
        const EditorGeo g = editorGeo(r);
        out.append({ Group::Title, QString(), QRectF(r.left() + g.padX, g.titleTop, r.width() - g.padX * 2, g.f * 1.4) });
        out.append({ Group::Text, QString(), QRectF(r.left() + g.padX, g.subTop, r.width() - g.padX * 2, r.bottom() - g.subTop) });
        out.append({ Group::Sheet, QString(), r });
        return out;
    }
    const qreal kx = r.width() / kSceneW, ky = r.height() / kSceneH;
    const Geo g = geometry(chrome());
    auto map = [&](const QRectF& s0, qreal dx = 0, qreal dy = 0) {
        const QRectF s = s0.translated(dx, dy);
        return QRectF(r.left() + s.left() * kx, r.top() + s.top() * ky, s.width() * kx, s.height() * ky);
    };
    // Prioridade de cima pra baixo: o primeiro que contém o ponto ganha.
    if (scene == Drawers) {
        const auto ppl = people();
        out.append({ Group::Accent, QString(), map(kNewChar, 0, g.dyDrawer) });
        for (int i = 0; i < ppl.size(); ++i) out.append({ Group::Accent, QString(), map(tagRect(i, ppl.at(i).role), 0, g.dyDrawer) });
        for (const LbItem& it : leftBarItems())
            if (it.k == LbDrawer && it.drawer == 1) out.append({ Group::Accent, QString(), map(it.r, 0, g.dy) });
    } else {
        out.append({ Group::Accent, QString(), map(kRing) });
    }
    for (const Slot& sl : g.items) {
        if (sl.k == SQ || sl.k == SFile) out.append({ Group::Accent, QString(), map(sl.r) });
        else if (sl.k == SIcon || sl.k == SGlyph || sl.k == SBig || sl.k == SText) out.append({ Group::Icons, QString(), map(sl.r) });
    }
    for (const LbItem& it : leftBarItems())
        if (it.k == LbIcon || it.k == LbAdd) out.append({ Group::Icons, QString(), map(it.r, 0, g.dy) });
    for (const QRectF& ir : refMenuIconRects()) out.append({ Group::Icons, QString(), map(ir.adjusted(-3, -3, 3, 3), g.refDx, g.dy) });
    for (const QRectF& ir : rightBarIconRects(g)) out.append({ Group::Icons, QString(), map(ir) });
    if (scene == Drawers) {
        out.append({ Group::Panels, Theme::PanelKey::Drawers, map(kDrawer, 0, g.dyDrawer) });
    }
    if (!g.rightBar.isEmpty()) out.append({ Group::Panels, Theme::PanelKey::RightBar, map(g.rightBar) });
    for (const BarShape& b : g.shapes)
        if (!b.card) out.append({ Group::Panels, Theme::PanelKey::TopToolbar, map(b.r) });
    out.append({ Group::Title, QString(), map(QRectF(kTitle.center().x() - 60, kTitle.top(), 120, kTitle.height()), 0, g.dy) });
    out.append({ Group::Text, QString(), map(kColumn, 0, g.dy) });
    out.append({ Group::Sheet, QString(), map(kSheet, 0, g.dy) });
    out.append({ Group::Panels, Theme::PanelKey::LeftBar, map(g.edge ? QRectF(-1, kLeftBar.top() - 2, kLeftBar.right() + 1, kLeftBar.height() + 2) : kLeftBar, 0, g.dy) });
    out.append({ Group::Panels, Theme::PanelKey::RefMenu, map(kRefMenu, g.refDx, g.dy) });
    for (const BarShape& b : g.shapes)
        if (b.card) out.append({ Group::Panels, Theme::PanelKey::TopToolbar, map(b.r) });
    if (scene == Writing) {
        out.append({ Group::Panels, Theme::PanelKey::Counter, map(kCounter) });
        out.append({ Group::Panels, Theme::PanelKey::Counter, map(kCounterTab) });
    }
    out.append({ Group::Background, QString(), r });
    return out;
}

double contrast(const QColor& a, const QColor& b)
{
    auto lum = [](const QColor& c) {
        auto ch = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
    };
    const double x = lum(a), y = lum(b);
    return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
}

double distance(const Theme::MiraTheme& a, const Theme::MiraTheme& b)
{
    auto d = [](const QString& x, const QString& y) {
        const QColor p = Theme::toColor(x), q = Theme::toColor(y);
        return std::hypot(double(p.red() - q.red()), double(p.green() - q.green()), double(p.blue() - q.blue()));
    };
    double v = d(a.appBackground, b.appBackground) + d(a.editorBackground, b.editorBackground)
             + d(a.editorTextColor, b.editorTextColor) + 0.6 * d(a.accentDefault, b.accentDefault);
    if (a.backgroundImage.isEmpty() != b.backgroundImage.isEmpty()) v += 60;
    return v;
}

// ---------------------------------------------------------------- imagens

namespace {
class LoadTask : public QRunnable {
public:
    LoadTask(QString path, int cap, std::function<void(QImage)> done)
        : m_path(std::move(path)), m_cap(cap), m_done(std::move(done)) {}
    void run() override {
        QImageReader reader(m_path);
        reader.setAutoTransform(true);
        const QSize orig = reader.size();
        if (orig.isValid() && qMax(orig.width(), orig.height()) > m_cap)
            reader.setScaledSize(orig.scaled(m_cap, m_cap, Qt::KeepAspectRatio));
        m_done(reader.read());
    }
private:
    QString m_path;
    int m_cap;
    std::function<void(QImage)> m_done;
};
} // namespace

ImageCache* ImageCache::instance()
{
    static ImageCache* s = new ImageCache;
    return s;
}

ImageCache::ImageCache()
    : m_pool(new QThreadPool(this))
{
    // ~88 fotos pequenas cabem folgadas; as grandes (prévia/zoom) rodam num
    // LRU curto — só importam as do tema em uso e as últimas visitadas.
    m_small.setMaxCost(48 * 1024);   // KB
    m_large.setMaxCost(64 * 1024);
    m_pool->setMaxThreadCount(2);
}

QPixmap ImageCache::get(const QString& path, int cap)
{
    if (path.isEmpty()) return {};
    const QString key = QString::number(cap) + QLatin1Char('|') + path;
    auto& cache = cap <= kThumbCap ? m_small : m_large;
    if (QPixmap* pm = cache.object(key)) return *pm;
    if (m_pending.contains(key)) return {};
    m_pending.insert(key);
    QPointer<ImageCache> self(this);
    m_pool->start(new LoadTask(path, cap, [self, key, path, cap](QImage img) {
        // QImage atravessa a thread; o QPixmap só nasce na thread da GUI.
        QMetaObject::invokeMethod(self.data(), [self, key, path, cap, img]() {
            if (self) self->store(key, path, cap, img);
        }, Qt::QueuedConnection);
    }));
    return {};
}

void ImageCache::store(const QString& key, const QString& path, int cap, const QImage& img)
{
    m_pending.remove(key);
    // Foto que não abre vira pixmap vazio de custo 1: não tenta de novo a cada pintura.
    auto* pm = new QPixmap(img.isNull() ? QPixmap(1, 1) : QPixmap::fromImage(img));
    if (img.isNull()) pm->fill(Qt::transparent);
    const int cost = qMax(1, int(qint64(pm->width()) * pm->height() * 4 / 1024));
    (cap <= kThumbCap ? m_small : m_large).insert(key, pm, cost);
    emit ready(path, cap);
}

} // namespace ThemeScene
