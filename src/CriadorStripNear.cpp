// Criador de Mundos — a faixa aberta até a janela inteira ("Ver de perto") e a aba Galáxia.
// Porte do Lab "Casa da galáxia" (app.js: paintNear, dock, stripOpt, galHTML; draw.js: drawSys), aprovado em 03/12.

#include "CriadorGalaxy.h"
#include "CriadorStrip.h"
#include "CriadorStripArt.h"
#include "galaxy/GalaxyGlobe.h"

#include <QAbstractTextDocumentLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <QSettings>
#include <QTextDocument>
#include <QTimer>
#include <QToolTip>
#include <QWheelEvent>

using namespace galaxy;
using namespace strip;
using GK = GalaxyWorld::Kind;

namespace {
const QColor GLASS(38, 38, 36, 230), DARK(30, 30, 29, 224), DOCK(16, 16, 18, 204), LINE(236, 233, 225, 46), MUTED(0xd8, 0xd3, 0xc7);
constexpr double HEAD_X = 20, HEAD_Y = 62;
double nameSizeFor(const QString& n) { return n.size() < 16 ? 40 : n.size() < 26 ? 32 : 26; }
} // namespace

// ---------------------------------------------------------------- peças

QFont StripView::px(double size, int weight) const
{
    QFont f = font();
    f.setPointSizeF(size * 72.0 / logicalDpiY());
    f.setWeight(QFont::Weight(weight));
    return f;
}
QFont StripView::serifPx(double size) const
{
    QFont f(serifFamily());
    f.setPointSizeF(size * 72.0 / logicalDpiY());
    f.setBold(true);
    return f;
}
double StripView::buttonWidth(const QString& text, bool icon) const
{
    return QFontMetricsF(px(14.5, 600)).horizontalAdvance(text) + (icon ? 54 : 28);
}
void StripView::button(QPainter& p, const QRectF& r, const QString& id, const QString& text, int icon)
{
    const bool on = m_hoverUi == id;
    p.setPen(QPen(on ? ACC : LINE, 1));
    p.setBrush(GLASS);
    p.drawRoundedRect(r, 10, 10);
    const QColor ink = on ? HOT : INK;
    glyph(p, Glyph(icon), QPointF(r.left() + 14, r.center().y() - 9), 18, ink);
    p.setFont(px(14.5, 600));
    p.setPen(ink);
    p.drawText(r.adjusted(40, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, text);
    m_ui.push_back({ r, id });
}
// onde estou, clicável
void StripView::drawCrumbs(QPainter& p, double x0, double y0, double room)
{
    const QFont f = px(13.5, 400), fb = px(13.5, 600);
    const QFontMetricsF fm(fb);
    std::vector<std::pair<QString, QString>> parts;
    const QString flat = m_world->flatSys(mainWorld());   // o sistema de um mundo só não é um galho
    for (const QString& k : m_world->pathOf(m_key)) if (k != flat || k == m_key) parts.push_back({ k, k == QLatin1String("GAL") ? tr("Galáxia") : fm.elidedText(m_world->label(k), Qt::ElideRight, 190) });
    const auto widthOf = [&] { double s = 4; for (const auto& q : parts) s += fm.horizontalAdvance(q.second) + 14 + 12; return s - 12; };
    while (parts.size() > 2 && widthOf() > room) parts.erase(parts.begin() + 1);
    const double bh = fm.height() + 10;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 11, 16, 158));
    p.drawRoundedRect(QRectF(x0, y0, widthOf(), bh), 9, 9);
    double x = x0 + 2;
    for (size_t i = 0; i < parts.size(); i++) {
        const bool last = i + 1 == parts.size();
        const QRectF r(x, y0 + 2, fm.horizontalAdvance(parts[i].second) + 14, bh - 4);
        const QString id = QStringLiteral("go:") + parts[i].first;
        if (m_hoverUi == id && !last) { p.setPen(Qt::NoPen); p.setBrush(QColor(236, 233, 225, 31)); p.drawRoundedRect(r, 6, 6); }
        p.setFont(last ? fb : f);
        p.setPen(last ? QColor(Qt::white) : MUTED);
        p.drawText(r, Qt::AlignCenter, parts[i].second);
        m_ui.push_back({ r, id });
        x = r.right();
        if (!last) { p.setFont(f); p.setPen(QColor(0x8b, 0x85, 0x7a)); p.drawText(QRectF(x, y0 + 2, 12, bh - 4), Qt::AlignCenter, QStringLiteral("›")); x += 12; }
    }
}

// ---------------------------------------------------------------- estado

bool StripView::nearAble() const { return m_world->loaded() && (!m_world->sysOf(m_key).isEmpty() || !m_world->worldOf(m_key).isEmpty()); }
void StripView::setNear(bool on, bool now)
{
    if (m_mode == Mode::Map || (on && !nearAble())) return;
    if (on == m_near) {
        if (now && m_k != (on ? 1 : 0)) { m_k = on ? 1 : 0; applyGeometry(); if (on) emit nearReady(); }
        return;
    }
    endName(true);
    m_near = on;
    m_zoom = 1;
    m_sw = 0;
    m_place.clear();
    if (!on) { m_focus.clear(); m_plate = false; m_tool.clear(); emit toolChanged(); }
    m_tickAt = double(m_clock.elapsed());
    QToolTip::hideText();
    emit nearChanged(on);
    if (now) {
        m_k = on ? 1 : 0;
        m_z = 1;
        applyGeometry();
        if (on) emit nearReady();
    }
    if (on) setFocus();
    wake();
}
void StripView::focusWorld(const QString& key)
{
    const QString was = mainWorld();
    m_focus = m_world->isWorld(key) && m_world->worldOf(key) != key ? key : QString();
    if (mainWorld() != was) { m_sw = m_near ? 1 : 0; m_zoom = 1; }
    if (!m_focus.isEmpty() && !m_tool.isEmpty()) m_tool = QStringLiteral("tipo");
    checkTool();
    emit toolChanged();
    wake();
}
bool StripView::goBack()
{
    if (m_mode == Mode::Map) {
        if (m_inSys.isEmpty()) return false;
        m_inSys.clear();
        wake();
        return true;
    }
    if (!m_near) return false;
    if (!m_place.isEmpty()) { setPlace(QString()); return true; }
    if (m_focus.isEmpty()) { setNear(false); return true; }
    const QString up = m_world->parentOf(m_focus);
    m_focus.clear();
    m_sw = 1;
    m_zoom = 1;
    checkTool();
    emit toolChanged();
    emit picked(up);
    wake();
    return true;
}
void StripView::setPage(int width, bool open)
{
    m_pageOpen = open;
    m_page = open ? width : 0;
    wake();
}
void StripView::setHead(const Head& h)
{
    if (h.html != m_head.html) m_doc.reset();
    m_head = h;
    update();
}

// ---------------------------------------------------------------- o nome, o tipo e a frase

// A frase, com os links vivos. Devolve a altura dela, no máximo `lines` linhas.
double StripView::sentenceHeight(double w, int lines)
{
    if (m_head.html.isEmpty()) return 0;
    if (!m_doc) {
        m_doc = std::make_unique<QTextDocument>();
        m_doc->setDocumentMargin(0);
        m_doc->setDefaultStyleSheet(QStringLiteral("a{color:#ece9e1;text-decoration:underline;}"));
        m_doc->setDefaultFont(px(14.5, 400));
        m_doc->setHtml(m_head.html);
    }
    if (m_doc->textWidth() != w) m_doc->setTextWidth(w);
    return std::min(m_doc->size().height(), QFontMetricsF(m_doc->defaultFont()).lineSpacing() * lines + 2);
}
void StripView::drawHead(QPainter& p, const QRectF& box, double nameSize, int lines)
{
    const QFont f = serifPx(nameSize);
    const QFontMetricsF fm(f);
    const bool card = m_mode == Mode::Map;
    const QString name = fm.elidedText(m_head.name, Qt::ElideRight, box.width());
    const QRectF nr(box.left() - 6, box.top(), std::min(box.width(), fm.horizontalAdvance(name)) + 12, fm.height() * .96);
    if (!m_name) {
        if (m_head.editable && !card) {
            if (m_hoverUi == QLatin1String("name")) { p.setPen(Qt::NoPen); p.setBrush(QColor(236, 233, 225, 20)); p.drawRoundedRect(nr, 6, 6); }
            m_ui.push_back({ nr, QStringLiteral("name") });
        }
        p.setFont(f);
        if (!card) { p.setPen(QColor(0, 0, 0, 150)); p.drawText(nr.adjusted(6, 3, 12, 3), Qt::AlignVCenter | Qt::AlignLeft, name); }
        p.setPen(card ? INK : QColor(Qt::white));
        p.drawText(nr.adjusted(6, 0, 12, 0), Qt::AlignVCenter | Qt::AlignLeft, name);
    }
    double y = nr.bottom() + 2;
    if (!card && !m_head.kind.isEmpty()) {
        const QFont kf = px(14, 400);
        const QFontMetricsF km(kf);
        p.setFont(kf);
        p.setPen(MUTED);
        p.drawText(QRectF(box.left(), y, box.width(), km.height()), Qt::AlignVCenter | Qt::AlignLeft, km.elidedText(m_head.kind, Qt::ElideRight, box.width()));
        y += km.height() + 4;
    }
    const double sh = sentenceHeight(box.width(), lines);
    if (sh <= 0) return;
    m_docAt = QPointF(box.left(), y);
    m_docH = sh;
    p.save();
    p.translate(m_docAt);
    QAbstractTextDocumentLayout::PaintContext ctx;
    ctx.palette.setColor(QPalette::Text, INK);
    ctx.clip = QRectF(0, 0, box.width(), sh);
    p.setClipRect(ctx.clip);
    m_doc->documentLayout()->draw(&p, ctx);
    p.restore();
}
void StripView::editName()
{
    if (!m_near || !m_head.editable || m_mode == Mode::Map) return;
    endName(true);
    const QFont f = serifPx(nameSizeFor(m_head.name));
    m_nameWas = m_head.name;
    m_name = new QLineEdit(m_head.name, this);
    m_name->setObjectName(QStringLiteral("crNearName"));
    m_name->setFont(f);
    m_name->setMaxLength(80);
    m_name->setStyleSheet(QStringLiteral("QLineEdit#crNearName{background:rgba(10,11,16,191);border:1px solid #d97757;border-radius:6px;color:#ffffff;padding:0 3px;"
                                         "selection-background-color:rgba(217,119,87,115);selection-color:#ffffff;}"));
    m_name->setGeometry(int(HEAD_X) - 6, int(HEAD_Y), int(std::min(520.0, width() * .44)) + 8, int(QFontMetricsF(f).height() * .96) + 4);
    m_name->installEventFilter(this);
    m_name->show();
    m_name->setFocus();
    m_name->selectAll();
    update();
}
void StripView::endName(bool keep)
{
    if (!m_name) return;
    QLineEdit* ed = m_name;
    m_name = nullptr;
    const QString t = ed->text().trimmed();
    ed->removeEventFilter(this);
    const bool had = ed->hasFocus();
    ed->hide();
    ed->deleteLater();
    if (had) setFocus();
    if (keep && !t.isEmpty() && t != m_nameWas) { m_head.name = t; emit renamed(t); }
    update();
}
bool StripView::eventFilter(QObject* o, QEvent* e)
{
    if (m_popEdit && o == m_popEdit) {
        const auto done = [this](bool keep) {
            QLineEdit* ed = m_popEdit;
            m_popEdit = nullptr;
            const QString t = ed->text().trimmed();
            const bool had = ed->hasFocus();
            ed->removeEventFilter(this);
            ed->hide();
            ed->deleteLater();
            if (had) setFocus();
            if (keep && t != m_pop) emit populationTyped(t);
            update();
        };
        if (e->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) { e->accept(); return true; }
        if (e->type() == QEvent::KeyPress) {
            const int k = static_cast<QKeyEvent*>(e)->key();
            if (k == Qt::Key_Escape) { done(false); return true; }
            if (k == Qt::Key_Return || k == Qt::Key_Enter) { done(true); return true; }
        }
        if (e->type() == QEvent::FocusOut && static_cast<QFocusEvent*>(e)->reason() != Qt::PopupFocusReason) { done(true); return false; }
    }
    if (m_name && o == m_name) {
        if (e->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) { e->accept(); return true; }
        if (e->type() == QEvent::KeyPress) {
            const int k = static_cast<QKeyEvent*>(e)->key();
            if (k == Qt::Key_Escape) { endName(false); return true; }
            if (k == Qt::Key_Return || k == Qt::Key_Enter) { endName(true); return true; }
        }
        if (e->type() == QEvent::FocusOut && static_cast<QFocusEvent*>(e)->reason() != Qt::PopupFocusReason) endName(true);
    }
    return QWidget::eventFilter(o, e);
}

// ---------------------------------------------------------------- por cima do planeta

void StripView::drawNear(QPainter& p, double opacity)
{
    if (opacity <= 0) return;
    const double W = width(), H = height(), free = W - m_page;
    p.save();
    p.setOpacity(opacity);
    // o canto de cima e o pé escurecem, pra ler o que está escrito
    {
        p.save();
        p.scale(1, 320.0 / 620);
        QRadialGradient g(0, 0, 620);
        g.setColorAt(0, QColor(4, 5, 9, 219)); g.setColorAt(.55, QColor(4, 5, 9, 128)); g.setColorAt(1, QColor(4, 5, 9, 0));
        p.fillRect(QRectF(0, 0, 620, 620), g);
        p.restore();
        QLinearGradient l(0, H, 0, H - 120);
        l.setColorAt(0, QColor(4, 5, 9, 153)); l.setColorAt(1, QColor(4, 5, 9, 0));
        p.fillRect(QRectF(0, H - 120, W, 120), l);
    }
    const QString back = tr("Afastar"), pg = tr("Página");
    const double bw = buttonWidth(back, true), pw = buttonWidth(pg, true);
    button(p, QRectF(18, 14, bw, 38), QStringLiteral("back"), back, int(Glyph::Close));
    const QFontMetricsF cm(px(13.5, 600));
    drawCrumbs(p, 18 + bw + 10, 14 + (38 - cm.height() - 10) / 2, free - 18 - bw - 10 - 18 - (m_pageOpen ? 0 : pw + 18));
    if (!m_pageOpen) button(p, QRectF(W - 18 - pw, 14, pw, 38), QStringLiteral("page"), pg, int(Glyph::Page));
    drawHead(p, QRectF(HEAD_X, HEAD_Y, std::min(520.0, W * .44), 110), nameSizeFor(m_head.name), 2);
    drawToolbar(p);
    if (m_plate) drawPlate(p);

    // zoom
    const QRectF nz(free - 18 - 150, H - 18 - 40, 150, 40);
    p.setPen(QPen(LINE, 1));
    p.setBrush(DARK);
    p.drawRoundedRect(nz, 11, 11);
    const char* const zid[] = { "zout", "zfit", "zin", "qual" };
    for (int i = 0; i < 4; i++) {
        const QRectF r(nz.left() + 3 + i * 36, nz.top() + 3, 36, 34);
        const QString id = QString::fromLatin1(zid[i]);
        if (m_hoverUi == id) { p.setPen(Qt::NoPen); p.setBrush(QColor(236, 233, 225, 26)); p.drawRoundedRect(r, 8, 8); }
        p.setPen(QPen(INK, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        const QPointF c = r.center();
        if (i == 3) p.drawImage(c - QPointF(9.5, 9.5), svgStroke("M4 7h7M17 7h3M4 17h3M13 17h7M14 4.2a2.8 2.8 0 1 0 .01 0M10 14.2a2.8 2.8 0 1 0 .01 0", 19, m_hoverUi == id ? HOT : INK, devicePixelRatioF()));
        else if (i == 1) { p.setPen(QPen(INK, 1.5)); p.drawEllipse(c, 6.5, 6.5); p.setPen(Qt::NoPen); p.setBrush(INK); p.drawEllipse(c, 2.4, 2.4); }
        else { p.drawLine(c - QPointF(6, 0), c + QPointF(6, 0)); if (i == 2) p.drawLine(c - QPointF(0, 6), c + QPointF(0, 6)); }
        m_ui.push_back({ r, id });
    }
    // "Abrir mundos sempre de perto"
    double leftRoom = 18;
    if (free >= 900) {
        const QString t = tr("Abrir mundos sempre de perto");
        const QFont af = px(13.5, 400);
        const QFontMetricsF am(af);
        const QRectF r(18, H - 18 - 34, am.horizontalAdvance(t) + 46, 34);
        p.setPen(Qt::NoPen);
        p.setBrush(DOCK);
        p.drawRoundedRect(r, 9, 9);
        const QRectF b(r.left() + 11, r.center().y() - 7, 14, 14);
        const bool on = m_hoverUi == QLatin1String("alw");
        p.setPen(QPen(m_always ? ACC : on ? INK : cream(.45), 1.4));
        p.setBrush(m_always ? QBrush(ACC) : QBrush(Qt::NoBrush));
        p.drawRoundedRect(b, 3.5, 3.5);
        if (m_always) {
            p.setPen(QPen(QColor(0x1c, 0x1b, 0x19), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF({ b.topLeft() + QPointF(3.2, 7.2), b.topLeft() + QPointF(6, 10), b.topLeft() + QPointF(10.8, 4.4) }));
        }
        p.setFont(af);
        p.setPen(on ? INK : QColor(0xc9, 0xc4, 0xb8));
        p.drawText(r.adjusted(34, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, t);
        m_ui.push_back({ r, QStringLiteral("alw") });
        leftRoom = r.right();
    }
    const double mid = free / 2;
    drawDock(p, mid, std::max(160.0, std::min({ free * .54, (mid - leftRoom - 12) * 2, (nz.left() - mid - 12) * 2 })));
    p.restore();
}

// Os vizinhos: a estrela e os mundos do sistema; num mundo solto, os outros soltos da região.
void StripView::drawDock(QPainter& p, double mid, double maxW)
{
    const double dpr = devicePixelRatioF(), H = height();
    const QString sys = m_world->sysOf(m_key), w = mainWorld();
    QStringList keys;
    if (!sys.isEmpty()) {
        keys << sys;
        for (const QString& k : m_world->children(sys)) if (m_world->kindOf(k) == GK::Planet) keys << k;
    } else {
        const QString r = m_world->regionOf(m_key);
        for (const QString& k : r.isEmpty() ? m_world->loose() : m_world->children(r)) if (m_world->isWorld(k)) keys << k;
        if (keys.size() > 24) keys = keys.mid(std::max(0, int(keys.indexOf(w)) - 12), 24);
    }
    m_dockBox = QRectF();
    m_dockMax = 0;
    if (keys.isEmpty()) return;
    const QFont f = px(13, 400);
    const QFontMetricsF fm(f);
    struct It { QString key, text; double x, w; };
    std::vector<It> its;
    double x = 4;
    const QString upFocus = m_focus.isEmpty() ? QString() : m_world->parentOf(m_focus);
    const auto open = [&](const QString& k) { return k == w || k == m_key || k == upFocus; };
    for (const QString& k : keys) {
        const QString t = fm.elidedText(m_world->label(k), Qt::ElideRight, 130);
        const double iw = std::max(32.0, fm.horizontalAdvance(t)) + 18;
        its.push_back({ k, t, x, iw });
        x += iw + 2;
        if (k == sys) x += 9;
    }
    const double total = x + 2, bw = std::min(maxW, total), bh = 33 + fm.height() + 16;
    const QRectF box(mid - bw / 2, H - 14 - bh, bw, bh);
    m_dockBox = box;
    m_dockMax = std::max(0.0, total - bw);
    if (m_dockKey != m_key) {   // quem está aberto fica à vista
        m_dockKey = m_key;
        for (const It& i : its) if (open(i.key)) { if (i.x - m_dockX < 4 || i.x + i.w - m_dockX > bw - 4) m_dockX = i.x + i.w / 2 - bw / 2; break; }
    }
    m_dockX = std::clamp(m_dockX, 0.0, m_dockMax);
    p.setPen(QPen(LINE, 1));
    p.setBrush(DOCK);
    p.drawRoundedRect(box, 14, 14);
    p.save();
    p.setClipRect(box.adjusted(2, 0, -2, 0));
    for (const It& i : its) {
        const QRectF r(box.left() + i.x - m_dockX, box.top() + 4, i.w, bh - 8);
        const QString id = QStringLiteral("dock:") + i.key;
        if (open(i.key)) { p.setPen(QPen(ACC, 1)); p.setBrush(al(ACC, .17)); p.drawRoundedRect(r.adjusted(.5, .5, -.5, -.5), 10, 10); }
        else if (m_hoverUi == id) { p.setPen(Qt::NoPen); p.setBrush(QColor(236, 233, 225, 26)); p.drawRoundedRect(r, 10, 10); }
        QImage ic;
        if (m_world->kindOf(i.key) == GK::System) ic = m_globes->starBall(m_world->starColor(i.key), 32, dpr);
        else if (const Body* b = m_world->bodyOf(i.key)) ic = m_globes->ball(*b, 32, dpr);
        if (!ic.isNull()) p.drawImage(QRectF(r.center().x() - 16, r.top() + 4, 32, 32), ic);
        p.setFont(f);
        p.setPen(m_world->isGhost(i.key) ? QColor(0x8b, 0x85, 0x7a) : INK);
        p.drawText(QRectF(r.left(), r.top() + 37, r.width(), fm.height()), Qt::AlignCenter, i.text);
        if (i.key == sys) p.fillRect(QRectF(std::round(r.right() + 5), r.center().y() - 18, 1, 36), LINE);
        const QRectF vis = r.intersected(box);
        if (vis.width() > 4) m_ui.push_back({ vis, id });
    }
    p.restore();
    // tem mais pros lados
    const auto fade = [&](bool left) {
        QLinearGradient g(left ? box.left() : box.right(), 0, left ? box.left() + 26 : box.right() - 26, 0);
        g.setColorAt(0, QColor(16, 16, 18, 240)); g.setColorAt(1, QColor(16, 16, 18, 0));
        QPainterPath clip;
        clip.addRoundedRect(box.adjusted(1, 1, -1, -1), 13, 13);
        p.save();
        p.setClipPath(clip);
        p.fillRect(QRectF(left ? box.left() : box.right() - 26, box.top(), 26, bh), g);
        p.restore();
    };
    if (m_dockX > 1) fade(true);
    if (m_dockX < m_dockMax - 1) fade(false);
}

// ---------------------------------------------------------------- aba Galáxia

// o sistema em órbitas (draw.js: drawSys)
void StripView::drawSys(QPainter& p, const QString& sys, double t)
{
    const double W = width(), H = height(), dpr = devicePixelRatioF(), cx = W * .5, cy = H * .52, k = .5, Rm = std::min(W * .36, H * .42 / k), fs = 14;
    starsBg(p, hashOf(sys));
    const double sr = std::max(9.0, Rm * .085);
    const QColor c = m_world->starColor(sys);
    {
        QRadialGradient g(cx, cy, Rm);
        g.setColorAt(0, al(c, .28)); g.setColorAt(1, al(c, 0));
        p.fillRect(rect(), g);
    }
    struct It { QString key; const Body* b; double rr, x, y; bool f; };
    std::vector<It> its;
    for (const QString& key : m_world->children(sys))
        if (m_world->kindOf(key) == GK::Planet)
            if (const Body* b = m_world->bodyOf(key)) its.push_back({ key, b, 0, 0, 0, false });
    const int n = int(its.size());
    for (int i = 0; i < n; i++) {
        It& o = its[size_t(i)];
        o.rr = Rm * (.3 + .7 * (n < 2 ? .5 : double(i) / (n - 1)));
        const double a = sysAng(sys, i, t, o.key);
        o.x = cx + std::cos(a) * o.rr; o.y = cy + std::sin(a) * o.rr * k; o.f = std::sin(a) > 0;
    }
    const QString sel = m_world->worldOf(m_key);
    p.setBrush(Qt::NoBrush);
    for (const It& i : its) {
        const bool on = i.key == sel;
        p.setPen(QPen(on ? al(ACC, .8) : cream(.2), on ? 1.6 : 1));
        p.drawEllipse(QPointF(cx, cy), i.rr, i.rr * k);
    }
    struct Lab { QString s; double x, y; Txt o; };
    std::vector<Lab> lab;
    const auto put = [&](const It& i) {
        const double R = std::max(5.0, std::min(Rm * .085, 26.0) * std::sqrt(sizeOf(i.b->type))), d = std::max(1.0, std::hypot(cx - i.x, cy - i.y));
        const bool on = i.key == sel;
        GlobeLook look;
        look.spin = .6 + t * .0001; look.pitch = .55; look.light = unit((cx - i.x) / d * .8, -(cy - i.y) / d * .8, .6);
        drawWorld(p, i.key, i.x, i.y, R, t, fs, false, look.light, &look);
        if (on) { p.setPen(QPen(ACC, 2)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(i.x, i.y), R + 4, R + 4); }
        lab.push_back({ m_world->label(i.key), i.x, i.y + R + fs * 1.35, { fs, on ? 700 : 600, false, 0, on ? HOT : cream(m_world->isGhost(i.key) ? .62 : 1) } });
        hit(i.x, i.y, R + 8, i.key, true);
    };
    for (const It& i : its) if (!i.f) put(i);
    Globes::starGlow(p, cx, cy, sr * 2.6, c);
    hit(cx, cy, sr * 1.4, sys);
    for (const It& i : its) if (i.f) put(i);
    for (const Lab& l : lab) text(p, l.s, l.x, l.y, l.o);
}
// o cartão de quem está aberto
void StripView::drawCard(QPainter& p)
{
    const QString sys = m_world->sysOf(m_key);
    struct B { QString id, text; double w; };
    std::vector<B> bs;
    const QFont bf = px(14, 400);
    const auto add = [&](const char* id, const QString& t) { bs.push_back({ QString::fromLatin1(id), t, QFontMetricsF(bf).horizontalAdvance(t) + 26 }); };
    add("ficha", tr("Abrir ficha"));
    if (!m_inSys.isEmpty()) add("outsys", tr("Sair do sistema"));
    else if (!sys.isEmpty()) add("insys", tr("Entrar no sistema"));
    add("galaxy", tr("Edição"));
    const double cw = 420, bh = 32, tx = m_head.icon.isNull() ? 16 : 82, tw = cw - tx - 14;
    double bx = 0, rows = 1;
    for (const B& b : bs) { if (bx > 0 && bx + b.w > tw) { rows++; bx = 0; } bx += b.w + 6; }
    const double h = std::max(14 + QFontMetricsF(serifPx(20)).height() * .96 + 2 + sentenceHeight(tw, 4) + 10 + rows * (bh + 6) - 6 + 14, m_head.icon.isNull() ? 0.0 : 84.0);
    const QRectF box(width() - 16 - cw, height() - 16 - h, cw, h);
    p.setPen(QPen(LINE, 1));
    p.setBrush(QColor(38, 38, 36, 226));
    p.drawRoundedRect(box, 12, 12);
    if (!m_head.icon.isNull()) p.drawPixmap(QPointF(box.left() + 14, box.top() + 14), m_head.icon);
    drawHead(p, QRectF(box.left() + tx, box.top() + 14, tw, h), 20, 4);
    double y = box.bottom() - 14 - rows * (bh + 6) + 6;
    bx = 0;
    for (const B& b : bs) {
        if (bx > 0 && bx + b.w > tw) { bx = 0; y += bh + 6; }
        const QRectF r(box.left() + tx + bx, y, b.w, bh);
        p.setPen(QPen(m_hoverUi == b.id ? ACC : LINE, 1));
        p.setBrush(QColor(0x36, 0x35, 0x31));
        p.drawRoundedRect(r, 8, 8);
        p.setFont(bf);
        p.setPen(INK);
        p.drawText(r, Qt::AlignCenter, b.text);
        m_ui.push_back({ r, b.id });
        bx += b.w + 6;
    }
    m_ui.push_back({ box, QStringLiteral("card") });   // por último: segura o clique que sobrou
}
void StripView::setWaiting(bool on)
{
    if (on == m_waiting) return;
    m_waiting = on;
    setAttribute(Qt::WA_TransparentForMouseEvents, on);
    if (isVisible()) wake();
}
void StripView::drawMap(QPainter& p, double t)
{
    const double W = width(), H = height();
    m_alive = true;
    if (!m_inSys.isEmpty() && !m_world->exists(m_inSys)) m_inSys.clear();
    if (!m_inSys.isEmpty()) drawSys(p, m_inSys, t);
    else drawGal(p, QRectF(0, 0, W, H), false);
    if (m_waiting) {
        text(p, tr("Abrindo o mapa..."), W / 2, H - 34, { 14.5, 400, false, 0, QColor(0xac, 0xa6, 0x9a) });
        return;
    }
    drawCrumbs(p, 14, 12, W - 60);
    drawCard(p);
    if (W > 900) text(p, m_inSys.isEmpty() ? tr("Arraste pra girar e inclinar, rodinha aproxima, Shift + arraste anda.") : tr("Esc sai do sistema."), 16, H - 18, { 13.5, 400, false, -1, QColor(0xac, 0xa6, 0x9a) });
}

// ---------------------------------------------------------------- mouse

QString StripView::uiAt(const QPointF& at) const
{
    for (const Ui& u : m_ui) if (u.what != QLatin1String("card") && u.r.contains(at)) return u.what;
    if (m_doc && (m_mode == Mode::Map || m_k > .6) && QRectF(m_docAt, QSizeF(m_doc->textWidth(), m_docH)).contains(at)) {
        const QString a = m_doc->documentLayout()->anchorAt(at - m_docAt);
        if (!a.isEmpty()) return QStringLiteral("link:") + a;
    }
    for (const Ui& u : m_ui) if (u.what == QLatin1String("card") && u.r.contains(at)) return u.what;
    return QString();
}
void StripView::mousePressEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    endName(true);
    setFocus();
    m_drag = Drag { true, uiAt(e->position()), e->position(), 0, {}, 0 };
    if (m_drag.ui.isEmpty() && m_place.isEmpty()) {
        const QString h = find(e->position());
        if (grabbable(h)) m_drag.key = h;
    }
    QToolTip::hideText();
}
void StripView::mouseMoveEvent(QMouseEvent* e)
{
    const QPointF at = e->position();
    m_mouse = at;
    if (!m_mouseIn && galShown()) update();   // a dica
    m_mouseIn = true;
    if (!m_place.isEmpty()) wake();
    if (!m_world->loaded()) return;
    if (m_drag.on) {
        const QPointF d = at - m_drag.last;
        m_drag.last = at;
        m_drag.moved += std::fabs(d.x()) + std::fabs(d.y());
        if (m_drag.ui == QLatin1String("grip")) { emit gripMoved(int(at.y()) + 4); return; }
        if (m_drag.ui.startsWith(QLatin1String("dock:")) && m_drag.moved >= 5 && m_dockMax > 0) { m_dockX = std::clamp(m_dockX - d.x(), 0.0, m_dockMax); wake(); return; }
        if (!m_drag.ui.isEmpty() || m_drag.moved < 5) return;
        setCursor(Qt::ClosedHandCursor);
        if (!m_drag.key.isEmpty()) { dragTo(at); return; }
        const QString w = mainWorld();
        if (m_mode == Mode::Strip && !w.isEmpty()) {
            m_spin[w] = m_spin.value(w, .6) - d.x() * .008;
            m_pitch[w] = std::clamp(m_pitch.value(w, .3) + d.y() * .006, -1.1, 1.1);
        } else if (m_mode == Mode::Map ? m_inSys.isEmpty() : m_world->sysOf(m_key).isEmpty()) {
            if (e->modifiers() & Qt::ShiftModifier) {
                const double k = m_cam.span / std::max(1, height()), cr = std::cos(m_rot), sr = std::sin(m_rot), u = -d.x() * k, v = d.y() * k;
                m_tx = std::clamp(m_tx + u * cr + v * sr, -1.2, 1.2);
                m_ty = std::clamp(m_ty - u * sr + v * cr, -1.2, 1.2);
                m_cam.x = m_tx; m_cam.y = m_ty;
                m_tgtOwn = true;
            } else {
                m_rot -= d.x() * .006;
                m_tilt = std::clamp(m_tilt - d.y() * .005, .05, 1.22);
            }
        }
        wake();
        return;
    }
    const QString ui = uiAt(at);
    if (ui != m_hoverUi) { m_hoverUi = ui; update(); }
    const QString h = ui.isEmpty() ? find(at) : QString();
    const bool turn = m_mode == Mode::Map ? m_inSys.isEmpty() : !mainWorld().isEmpty() || m_world->sysOf(m_key).isEmpty();
    setCursor(ui.isEmpty() && !m_place.isEmpty() ? Qt::CrossCursor : ui == QLatin1String("grip") ? Qt::SizeVerCursor : ui == QLatin1String("name") || ui == QLatin1String("pop") ? Qt::IBeamCursor : ui == QLatin1String("card") ? Qt::ArrowCursor
              : !ui.isEmpty() || !h.isEmpty() ? Qt::PointingHandCursor : turn ? Qt::OpenHandCursor : Qt::ArrowCursor);
    const QPoint g = e->globalPosition().toPoint();
    QString tip;
    if (ui == QLatin1String("grip")) tip = tr("Arraste pra aumentar a faixa. Dois cliques voltam ao tamanho de antes.");
    else if (ui == QLatin1String("coin")) tip = tr("A galáxia inteira");
    else if (ui == QLatin1String("back")) tip = tr("Voltar (Esc)");
    else if (ui == QLatin1String("name")) tip = tr("Clique pra renomear");
    else if (ui == QLatin1String("zout")) tip = tr("Afastar o zoom");
    else if (ui == QLatin1String("zfit")) tip = tr("Zoom padrão");
    else if (ui == QLatin1String("zin")) tip = tr("Aproximar");
    else if (ui == QLatin1String("qual")) tip = tr("Qualidade do desenho");
    else if (ui == QLatin1String("page")) tip = tr("O artigo e a ficha, aqui do lado");
    else if (ui == QLatin1String("galaxy") && m_mode == Mode::Map) tip = tr("O Mapa Galáctico na janela dele, com todas as ferramentas");
    else if (ui.startsWith(QLatin1String("dock:"))) tip = m_world->label(ui.mid(5));
    else if (ui == QLatin1String("plate")) tip = tr("Os números do mundo em volta dele");
    else if (ui == QLatin1String("pop")) tip = tr("Clique pra escrever");
    else if (ui.startsWith(QLatin1String("tool:"))) { for (const ToolDef& d : toolList()) if (ui.mid(5) == QLatin1String(d.id)) tip = d.name; }
    else if (!h.isEmpty()) {
        const QString sub = m_world->subtitle(h);
        tip = m_world->label(h) + QStringLiteral(" · ") + m_world->kindName(h) + (sub.isEmpty() ? QString() : QStringLiteral(" · ") + sub);
    }
    if (tip.isEmpty()) QToolTip::hideText();
    else QToolTip::showText(g, tip, this);
}
void StripView::mouseReleaseEvent(QMouseEvent* e)
{
    if (!m_drag.on) return;
    const Drag d = m_drag;
    m_drag = Drag();
    update();
    if (d.ui == QLatin1String("grip")) { emit gripDone(); return; }
    if (!d.key.isEmpty() && d.moved >= 5) { dropHeld(d.key, d.a); return; }
    if (d.moved >= 5) return;
    if (d.ui.isEmpty() && !m_place.isEmpty()) {
        double r, a;
        if (m_place == QLatin1String("lugar") ? !pinAt(e->position(), r, a) : !orbAt(e->position(), r, a)) return;
        const QString what = m_place;
        m_place.clear();
        if (what != QLatin1String("lugar")) a -= m_t * .00008;
        emit placed(what, r, a);
        wake();
        return;
    }
    if (d.ui.isEmpty()) {
        const QString h = find(e->position());
        if (!h.isEmpty()) emit picked(h);
        return;
    }
    if (uiAt(e->position()) != d.ui) return;
    const QString u = d.ui;
    const auto is = [&](const char* s) { return u == QLatin1String(s); };
    if (is("coin")) emit picked(QStringLiteral("GAL"));
    else if (is("paint")) emit paintAsked(m_world->kindOf(m_key) == GalaxyWorld::Kind::Region ? m_key : QString());
    else if (is("galaxy")) emit galaxyAsked();
    else if (is("near")) setNear(true);
    else if (is("back")) goBack();
    else if (is("page")) emit pageAsked();
    else if (is("name")) editName();
    else if (is("alw")) { m_always = !m_always; emit alwaysChanged(m_always); }
    else if (is("zfit")) m_zoom = 1;
    else if (is("qual")) qualityMenu();
    else if (is("zin") || is("zout")) m_zoom = std::clamp(m_zoom * (is("zin") ? 1.3 : 1 / 1.3), .45, mainWorld().isEmpty() ? 2.2 : 2.6);
    else if (is("ficha")) emit fichaAsked();
    else if (is("insys")) m_inSys = m_world->sysOf(m_key);
    else if (is("outsys")) m_inSys.clear();
    else if (is("plate")) {
        m_plate = !m_plate;
        if (m_plate) { setTool(QString()); m_zoom = .62; }
        else m_zoom = 1;
    }
    else if (is("pop")) editPopulation();
    else if (u.startsWith(QLatin1String("tool:"))) setTool(m_tool == u.mid(5) ? QString() : u.mid(5));
    else if (u.startsWith(QLatin1String("go:"))) emit picked(u.mid(3));
    else if (u.startsWith(QLatin1String("dock:"))) emit picked(u.mid(5));
    else if (u.startsWith(QLatin1String("link:"))) emit linkClicked(u.mid(5));
    wake();
}
// os quatro degraus do Mapa, aqui pros mundos e pras construções; abre pra cima, em cima do botão
void StripView::qualityMenu()
{
    QRectF r;
    for (const Ui& u : m_ui) if (u.what == QLatin1String("qual")) r = u.r;
    QMenu menu(this);
    const QString names[] = { tr("Baixa (computador mais fraco)"), tr("Média"), tr("Alta"), tr("Ultra (computador forte)") };
    for (int i = 0; i < 4; i++) {
        QAction* a = menu.addAction(names[i]);
        a->setCheckable(true);
        a->setChecked(m_globes->level() == i);
        connect(a, &QAction::triggered, this, [this, i]() {
            QSettings().setValue(QStringLiteral("criador/nearQ"), i);
            m_globes->setLevel(i);
            wake();
        });
    }
    const QSize s = menu.sizeHint();
    menu.exec(mapToGlobal(QPoint(int(r.right()) - s.width(), int(r.top()) - s.height() - 8)));
}
void StripView::mouseDoubleClickEvent(QMouseEvent* e)
{
    const QString ui = uiAt(e->position());
    if (ui == QLatin1String("grip")) { emit gripReset(); return; }
    if (m_mode == Mode::Map && ui.isEmpty() && m_inSys.isEmpty() && e->button() == Qt::LeftButton) {
        const QString h = find(e->position());
        if (m_world->kindOf(h) == GK::System) { emit picked(h); m_inSys = h; wake(); return; }
    }
    mousePressEvent(e);
}
void StripView::wheelEvent(QWheelEvent* e)
{
    const double d = e->angleDelta().y() ? e->angleDelta().y() : e->angleDelta().x();
    e->accept();
    if (!m_world->loaded() || d == 0) return;
    const double up = d * 100 / 120;   // positivo = pra frente
    if (m_mode == Mode::Map) {
        if (galShown()) zoomGal(e->position(), up);
        return;
    }
    if (m_near && m_dockMax > 0 && m_dockBox.contains(e->position())) { m_dockX = std::clamp(m_dockX - up * .6, 0.0, m_dockMax); wake(); return; }
    if (galShown()) { zoomGal(e->position(), up); return; }
    if (!nearAble()) return;
    if (!m_near) { if (up > 0 && m_k <= 0) setNear(true); return; }
    const double z = m_zoom * std::pow(1.0014, up);
    if (z < .42) { if (m_k >= 1) goBack(); return; }
    m_zoom = std::min(mainWorld().isEmpty() ? 2.2 : 2.6, z);
    wake();
}
void StripView::leaveEvent(QEvent*)
{
    m_hoverUi.clear();
    m_mouseIn = false;
    QToolTip::hideText();
    update();
}
