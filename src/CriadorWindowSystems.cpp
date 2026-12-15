// Criador de Mundos 3.0 — Sistemas (Grace, 04/12/2026). O Construtor volta pra
// casa como no Lab 5jLK4iyhYyxEz2kQcniCwY, aprovado pelo Pe ("Approved. Pode
// seguir."): Área com as 12 categorias, Espectro com Favorece e Exige, "Vale
// em", os trechos do manuscrito, a aba Perfil do mundo e a vista Novo sistema
// com o modelo de cada área. As Regras moram na coluna da direita
// (SystemRulesPane). Fonte única: tudo lê e grava no ConstrutorStore.

#include "ArticlePane.h"
#include "ConstrutorStore.h"
#include "CriadorWindow.h"
#include "FlowLayout.h"
#include "SystemKit.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QApplication>
#include <QSet>
#include <QTimer>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

using K = WorldStore::Kind;

namespace {

const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }
QColor withAlpha(QColor c, qreal a) { c.setAlphaF(a); return c; }
QFont uiFont(qreal px, int weight = QFont::Normal)
{
    QFont f = QApplication::font();
    f.setPixelSize(qRound(px));
    f.setWeight(QFont::Weight(weight));
    return f;
}
QFont serifFont(qreal px, bool bold = true)
{
    QFont f(QStringLiteral("Georgia"));
    f.setPixelSize(qRound(px));
    f.setBold(bold);
    return f;
}
const QColor kInk(28, 27, 25);   // traço escuro dos ícones sobre a cor da área

// quadradinho da cor da área com o ícone dela
void paintTile(QPainter& p, const QRectF& r, const QString& cat, qreal dpr, qreal radius = 8, qreal opacity = 1)
{
    p.save();
    p.setOpacity(opacity);
    p.setPen(Qt::NoPen);
    p.setBrush(SystemKit::color(cat));
    p.drawRoundedRect(r, radius, radius);
    const int ip = qRound(r.width() * .58);
    p.drawPixmap(QPointF(r.center().x() - ip / 2.0, r.center().y() - ip / 2.0), SystemKit::icon(cat, kInk, ip, dpr));
    p.restore();
}

// ---------------------------------------------------------------- cartão de área (ficha e Novo sistema)
class CatCard : public QAbstractButton {
public:
    CatCard(const QString& cat, bool on, QWidget* parent) : QAbstractButton(parent), m_cat(cat), m_on(on)
    {
        setCursor(Qt::PointingHandCursor);
        setFixedSize(196, 50);
        setAttribute(Qt::WA_Hover);
        const auto& c = SystemKit::category(cat);
        setToolTip(c.displayName);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
        p.setBrush(underMouse() ? tc(th().hoverOverlay) : tc(th().panelBackground));
        p.setPen(QPen(m_on ? tc(th().accentDefault) : tc(th().subtleBorder), m_on ? 2 : 1));
        p.drawRoundedRect(r, 10, 10);
        paintTile(p, QRectF(10, (height() - 30) / 2.0, 30, 30), m_cat, devicePixelRatioF());
        const auto& c = SystemKit::category(m_cat);
        const int tx = 50, tw = width() - tx - 8;
        p.setPen(tc(th().textPrimary));
        p.setFont(uiFont(14, QFont::DemiBold));
        p.drawText(QRect(tx, 7, tw, 19), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(p.font()).elidedText(c.displayName, Qt::ElideRight, tw));
        if (!c.waypoints.isEmpty()) {
            p.setFont(uiFont(12));
            p.setPen(tc(th().textMuted));
            const QString sub = c.waypoints.first().label + QStringLiteral(" → ") + c.waypoints.last().label;
            p.drawText(QRect(tx, 26, tw, 17), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(p.font()).elidedText(sub, Qt::ElideRight, tw));
        }
    }

private:
    QString m_cat;
    bool m_on = false;
};

// ---------------------------------------------------------------- trilho do espectro
class SpecTrack : public QWidget {
public:
    SpecTrack(const QString& cat, int index, std::function<void(int)> onPick, QWidget* parent)
        : QWidget(parent), m_cat(cat), m_index(index), m_pick(std::move(onPick))
    {
        setMinimumHeight(46);
        setMouseTracking(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    QSize sizeHint() const override { return QSize(300, 46); }
    void paintEvent(QPaintEvent*) override
    {
        const auto& c = SystemKit::category(m_cat);
        const int n = c.waypoints.size();
        if (n < 2) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor col = SystemKit::color(m_cat);
        const qreal y = 13;
        const qreal l = left(), r = right();
        p.setPen(Qt::NoPen);
        p.setBrush(tc(th().subtleBorder));
        p.drawRoundedRect(QRectF(l, y - 2, r - l, 4), 2, 2);
        p.setBrush(col);
        p.drawRoundedRect(QRectF(l, y - 2, x(m_index) - l, 4), 2, 2);
        for (int j = 0; j < n; ++j) {
            const qreal cx = x(j);
            if (j == m_index) {
                p.setBrush(col);
                p.setPen(QPen(tc(th().appBackground), 3));
                p.drawEllipse(QPointF(cx, y), 11, 11);
            } else {
                p.setBrush(tc(th().panelBackground));
                p.setPen(QPen(j < m_index ? col : (j == m_hover ? tc(th().textMuted) : tc(th().subtleBorder)), 2));
                p.drawEllipse(QPointF(cx, y), 7, 7);
            }
        }
        // só as pontas têm nome (o do meio colidia); o escolhido vai em negrito na descrição
        p.setFont(uiFont(12, QFont::Medium));
        const auto lab = [&](int j, Qt::Alignment al) {
            p.setPen(j == m_index ? tc(th().textPrimary) : tc(th().textMuted));
            const qreal cx = x(j);
            const QRectF box = al & Qt::AlignLeft ? QRectF(cx - 12, 28, width() / 2.0, 16) : QRectF(cx + 12 - width() / 2.0, 28, width() / 2.0, 16);
            p.drawText(box, al | Qt::AlignVCenter, c.waypoints[j].label);
        };
        lab(0, Qt::AlignLeft);
        lab(n - 1, Qt::AlignRight);
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        const int h = hit(e->position());
        if (h != m_hover) {
            m_hover = h;
            setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            const auto& c = SystemKit::category(m_cat);
            if (h >= 0) QToolTip::showText(e->globalPosition().toPoint(), QStringLiteral("<b>%1</b><br>%2").arg(c.waypoints[h].label.toHtmlEscaped(), c.waypoints[h].tooltip.toHtmlEscaped()), this);
            else QToolTip::hideText();
            update();
        }
    }
    void leaveEvent(QEvent*) override { m_hover = -1; update(); }
    void mousePressEvent(QMouseEvent* e) override
    {
        const int h = hit(e->position());
        if (h >= 0 && h != m_index && m_pick) m_pick(h);
    }

private:
    qreal left() const { return 12; }
    qreal right() const { return width() - 12; }
    qreal x(int j) const
    {
        const int n = SystemKit::category(m_cat).waypoints.size();
        return n < 2 ? left() : left() + (right() - left()) * j / (n - 1);
    }
    int hit(const QPointF& pt) const
    {
        const int n = SystemKit::category(m_cat).waypoints.size();
        if (pt.y() > 30) return -1;
        for (int j = 0; j < n; ++j) if (qAbs(pt.x() - x(j)) <= 12) return j;
        return -1;
    }
    QString m_cat;
    int m_index = 0;
    int m_hover = -1;
    std::function<void(int)> m_pick;
};

// ---------------------------------------------------------------- linha do Perfil do mundo
class PerfRow : public QWidget {
public:
    struct Dot { QString id; QString name; int stop = 0; bool gone = false; };
    PerfRow(const QString& cat, const QList<Dot>& dots, int year, QWidget* parent) : QWidget(parent), m_cat(cat), m_dots(dots), m_year(year)
    {
        setMouseTracking(true);
        QHash<int, int> stack;
        int maxStack = 1;
        for (const auto& d : m_dots) maxStack = qMax(maxStack, ++stack[d.stop]);
        m_extra = (maxStack - 1) * 22;
        setFixedHeight(84 + m_extra);
    }
    std::function<void(const QString&)> onOpen;
    std::function<void()> onCreate;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto& c = SystemKit::category(m_cat);
        const bool none = m_dots.isEmpty();
        const qreal mid = 12 + m_extra + 29;
        // título da linha
        paintTile(p, QRectF(0, mid - 14, 28, 28), m_cat, devicePixelRatioF(), 8, none ? .45 : 1);
        p.setFont(uiFont(14.5, QFont::DemiBold));
        p.setPen(none ? tc(th().textMuted) : tc(th().textPrimary));
        p.drawText(QRectF(38, mid - 12, 170 - 38, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(p.font()).elidedText(c.displayName, Qt::ElideRight, 170 - 38));
        const int n = c.waypoints.size();
        if (n < 2) return;
        // trilho
        p.setPen(Qt::NoPen);
        p.setBrush(tc(th().subtleBorder));
        p.drawRoundedRect(QRectF(x0(), mid - 1, x1() - x0(), 2), 1, 1);
        p.setFont(uiFont(11.5));
        for (int j = 0; j < n; ++j) {
            const qreal cx = sx(j);
            p.setPen(Qt::NoPen);
            p.setBrush(tc(th().subtleBorder));
            p.drawRect(QRectF(cx - 1, mid - 5, 2, 12));
            p.setPen(tc(th().textMuted));
            p.drawText(QRectF(cx - 90, mid + 11, 180, 16), Qt::AlignHCenter | Qt::AlignTop, c.waypoints[j].label);
        }
        m_hits.clear();
        if (none) {
            const QString a = QObject::tr("Nenhum sistema · "), b = QObject::tr("+ criar");
            QFont f = uiFont(13);
            const QFontMetrics fm(f);
            const int w = fm.horizontalAdvance(a + b) + 16;
            const QRectF box((x0() + x1()) / 2 - w / 2.0, mid - 11, w, 22);
            p.setPen(Qt::NoPen);
            p.setBrush(tc(th().appBackground));
            p.drawRect(box);
            p.setFont(f);
            p.setPen(tc(th().textMuted));
            p.drawText(box.adjusted(8, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, a);
            QFont fb = uiFont(13, QFont::DemiBold);
            p.setFont(fb);
            p.setPen(tc(th().accentDefault));
            const QRectF cr = box.adjusted(8 + fm.horizontalAdvance(a), 0, 0, 0);
            p.drawText(cr, Qt::AlignLeft | Qt::AlignVCenter, b);
            m_createRect = cr.toRect();
            return;
        }
        QHash<int, int> stack;
        const QColor col = SystemKit::color(m_cat);
        for (const auto& d : m_dots) {
            const int k = ++stack[d.stop];
            const QPointF ctr(sx(d.stop), mid + 1 - (k - 1) * 22);
            if (d.gone) {
                p.setBrush(Qt::NoBrush);
                QPen pen(tc(th().textMuted), 2, Qt::DashLine);
                p.setPen(pen);
                p.drawEllipse(ctr, 9, 9);
            } else {
                p.setBrush(col);
                p.setPen(QPen(tc(th().appBackground), 3));
                p.drawEllipse(ctr, 10, 10);
            }
            QFont f = serifFont(13.5);
            const QFontMetrics fm(f);
            const int tw = fm.horizontalAdvance(d.name) + 8;
            const QRectF nr(ctr.x() - tw / 2.0, ctr.y() - 12 - 20, tw, 19);
            p.setPen(Qt::NoPen);
            p.setBrush(tc(th().appBackground));
            p.drawRoundedRect(nr, 4, 4);
            p.setFont(f);
            p.setPen(d.id == m_hover ? tc(th().accentDefault) : (d.gone ? tc(th().textMuted) : tc(th().textPrimary)));
            p.drawText(nr, Qt::AlignCenter, d.name);
            m_hits.append({QRectF(ctr.x() - 11, ctr.y() - 11, 22, 22).united(nr).toRect(), d.id});
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        QString h;
        for (const auto& hit : m_hits) if (hit.first.contains(e->position().toPoint())) h = hit.second;
        const bool create = m_dots.isEmpty() && m_createRect.contains(e->position().toPoint());
        setCursor(!h.isEmpty() || create ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (h != m_hover) {
            m_hover = h;
            update();
            for (const auto& d : m_dots) if (d.id == h) {
                const auto& c = SystemKit::category(m_cat);
                const QString stop = d.stop < c.waypoints.size() ? c.waypoints[d.stop].label : QString();
                QToolTip::showText(e->globalPosition().toPoint(), d.gone ? QObject::tr("%1: %2 (fora de %3)").arg(d.name, stop).arg(m_year)
                                                                          : QObject::tr("%1: %2").arg(d.name, stop), this);
            }
            if (h.isEmpty()) QToolTip::hideText();
        }
    }
    void leaveEvent(QEvent*) override { m_hover.clear(); update(); }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (!m_hover.isEmpty() && onOpen) { onOpen(m_hover); return; }
        if (m_dots.isEmpty() && m_createRect.contains(e->position().toPoint()) && onCreate) onCreate();
    }

private:
    qreal x0() const { return 170 + 14 + 46; }
    qreal x1() const { return width() - 46; }
    qreal sx(int j) const
    {
        const int n = SystemKit::category(m_cat).waypoints.size();
        return n < 2 ? x0() : x0() + (x1() - x0()) * j / (n - 1);
    }
    QString m_cat;
    QList<Dot> m_dots;
    int m_year = 0;
    int m_extra = 0;
    QString m_hover;
    QRect m_createRect;
    QList<QPair<QRect, QString>> m_hits;
};

QLabel* mutedLabel(const QString& text, QWidget* parent, qreal px = 13)
{
    auto* l = new QLabel(text, parent);
    l->setWordWrap(true);
    l->setStyleSheet(QStringLiteral("color:%1;font-size:%2px;").arg(th().textMuted).arg(px));
    return l;
}

} // namespace

// ================================================================ campos da ficha

QWidget* CriadorWindow::buildSystemField(const WorldCatalog::Entry& e, const QString& key)
{
    ConstrutorStore* st = m_catalog.sources().systems;
    const auto* sy = st ? st->system(e.id) : nullptr;
    if (!sy) return nullptr;
    const QString id = e.id;
    const qreal dpr = devicePixelRatioF();
    const auto& cat = SystemKit::category(sy->categoryId);

    if (key == QStringLiteral("area")) {
        auto* box = new QWidget;
        auto* vl = new QVBoxLayout(box);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(6);
        auto* sel = new QToolButton(box);
        sel->setObjectName(QStringLiteral("crCatSel"));
        sel->setCursor(Qt::PointingHandCursor);
        sel->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        QPixmap tile(QSize(22, 22) * dpr);
        tile.setDevicePixelRatio(dpr);
        tile.fill(Qt::transparent);
        {
            QPainter p(&tile);
            p.setRenderHint(QPainter::Antialiasing);
            paintTile(p, QRectF(0, 0, 22, 22), cat.id, dpr, 6);
        }
        sel->setIcon(QIcon(tile));
        sel->setIconSize(QSize(22, 22));
        sel->setText(cat.displayName + QStringLiteral("  ▾"));
        sel->setStyleSheet(QStringLiteral("QToolButton{background:%1;border:1px solid %2;border-radius:9px;color:%3;font-size:14px;font-weight:600;padding:4px 10px 4px 5px;}"
                                          "QToolButton:hover{border-color:%4;}")
                               .arg(th().panelBackground, m_catOpen ? th().accentDefault : th().subtleBorder, th().textPrimary, th().textMuted));
        connect(sel, &QToolButton::clicked, this, [this]() { m_catOpen = !m_catOpen; QTimer::singleShot(0, this, [this]() { rebuildPage(); }); });
        vl->addWidget(sel, 0, Qt::AlignLeft);
        if (m_catOpen) {
            auto* grid = new QWidget(box);
            auto* fl = new FlowLayout(grid, 6);
            for (const auto& c : ConstrutorStore::categories()) {
                auto* card = new CatCard(c.id, c.id == cat.id, grid);
                const QString cid = c.id;
                connect(card, &QAbstractButton::clicked, this, [this, st, id, cid]() {
                    const auto* s2 = st->system(id);
                    m_catOpen = false;
                    if (s2) st->setSystemCategory(id, cid, SystemKit::clampStop(cid, s2->sliderIndex));
                    QTimer::singleShot(0, this, [this]() { rebuildPage(); });
                });
                fl->addWidget(card);
            }
            vl->addWidget(grid);
            vl->addWidget(mutedLabel(tr("Trocar a área não mexe nas regras que você já escreveu."), box));
        }
        return box;
    }

    if (key == QStringLiteral("spectrum")) {
        if (cat.waypoints.isEmpty()) return nullptr;
        const int i = SystemKit::clampStop(cat.id, sy->sliderIndex);
        const auto& w = cat.waypoints[i];
        auto* box = new QWidget;
        auto* vl = new QVBoxLayout(box);
        vl->setContentsMargins(0, 4, 0, 2);
        vl->setSpacing(6);
        vl->addWidget(new SpecTrack(cat.id, i, [st, id](int j) { st->setSliderIndex(id, j); }, box));
        auto* desc = new QLabel(QStringLiteral("<b style='color:%1'>%2.</b> %3").arg(th().textPrimary, w.label.toHtmlEscaped(), w.tooltip.toHtmlEscaped()), box);
        desc->setWordWrap(true);
        desc->setTextFormat(Qt::RichText);
        desc->setStyleSheet(QStringLiteral("color:%1;font-size:14px;").arg(th().textMuted));
        vl->addWidget(desc);
        auto* fx = new QWidget(box);
        auto* fh = new QHBoxLayout(fx);
        fh->setContentsMargins(0, 4, 0, 0);
        fh->setSpacing(22);
        const int k = m_fxAll ? 10 : 3;
        const auto column = [&](const QString& title, const QString& color, const QStringList& items) {
            // marcador à mão: a lista do Qt recua 40 px e a coluna estreita ficava espremida
            QString html = QStringLiteral("<div style='color:%1;font-weight:600;font-size:12.5px;margin-bottom:4px'>%2</div><table cellspacing='0' cellpadding='0'>")
                               .arg(color, title.toHtmlEscaped());
            for (int n = 0; n < items.size() && n < k; ++n)
                html += QStringLiteral("<tr><td style='padding:1px 6px 1px 0;'>•</td><td style='padding:1px 0;'>%1</td></tr>").arg(items[n].toHtmlEscaped());
            html += QStringLiteral("</table>");
            auto* l = new QLabel(html, fx);
            l->setWordWrap(true);
            l->setTextFormat(Qt::RichText);
            l->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            l->setStyleSheet(QStringLiteral("color:%1;font-size:13.5px;").arg(th().textMuted));
            fh->addWidget(l, 1, Qt::AlignTop);
        };
        column(tr("Favorece"), QStringLiteral("#8fbf9f"), w.favors);
        column(tr("Exige"), QStringLiteral("#e3a07a"), w.demands);
        vl->addWidget(fx);
        auto* more = new QToolButton(box);
        more->setObjectName(QStringLiteral("crAdd"));
        more->setCursor(Qt::PointingHandCursor);
        more->setText(m_fxAll ? tr("Mostrar menos") : tr("Ver os %1 de cada").arg(qMax(w.favors.size(), w.demands.size())));
        connect(more, &QToolButton::clicked, this, [this]() { m_fxAll = !m_fxAll; QTimer::singleShot(0, this, [this]() { rebuildPage(); }); });
        vl->addWidget(more, 0, Qt::AlignLeft);
        return box;
    }

    if (key == QStringLiteral("places")) {
        auto* box = new QWidget;
        auto* fl = new FlowLayout(box, 12);
        QStringList ok;
        for (const QString& pid : sy->territoryIds) if (m_catalog.entry(K::Place, pid)) ok << pid;
        for (const QString& pid : ok) {
            fl->addWidget(chip(WorldStore::ownerKey(K::Place, pid), {}, [this, st, id, pid]() {
                const auto* s2 = st->system(id);
                if (!s2) return;
                const QStringList before = s2->territoryIds;
                pushUndo(tr("Ligação com “%1” tirada.").arg(m_catalog.name(K::Place, pid)), [st, id, before]() {
                    if (st->system(id)) st->updateSystemTerritories(id, before);
                });
                QStringList l = s2->territoryIds;
                l.removeAll(pid);
                st->updateSystemTerritories(id, l);
            }));
        }
        fl->addWidget(addButton(ok.isEmpty() ? tr("+ ligar") : QStringLiteral("+"), K::Place, [st, id](const QString& pid) {
            const auto* s2 = st->system(id);
            if (!s2 || s2->territoryIds.contains(pid)) return;
            QStringList l = s2->territoryIds;
            l << pid;
            st->updateSystemTerritories(id, l);
        }));
        box->setToolTip(tr("Vazio = vale no mundo todo"));
        return box;
    }
    return nullptr;
}

QWidget* CriadorWindow::buildSystemQuotes(const WorldCatalog::Entry& e)
{
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crSection"));
    auto* sv = new QVBoxLayout(sec);
    sv->setContentsMargins(0, 10, 0, 6);
    sv->setSpacing(6);
    auto* title = new QLabel(tr("No manuscrito"), sec);
    title->setObjectName(QStringLiteral("crSecTitle"));
    sv->addWidget(title);
    ConstrutorStore* st = m_catalog.sources().systems;
    const auto* sy = st ? st->system(e.id) : nullptr;
    if (!sy) return sec;
    if (sy->mentions.isEmpty()) {
        auto* none = new QLabel(tr("Nenhum trecho ligado ainda."), sec);
        none->setObjectName(QStringLiteral("crMuted"));
        sv->addWidget(none);
    }
    for (int i = 0; i < sy->mentions.size(); ++i) {
        const auto& m = sy->mentions[i];
        auto* q = new QWidget(sec);
        auto* ql = new QVBoxLayout(q);
        ql->setContentsMargins(0, 6, 0, 6);
        ql->setSpacing(2);
        if (i) q->setStyleSheet(QStringLiteral("QWidget#crQuote{border-top:1px solid %1;}").arg(th().subtleBorder));
        q->setObjectName(QStringLiteral("crQuote"));
        q->setAttribute(Qt::WA_StyledBackground);
        auto* text = new QLabel(QStringLiteral("“%1”").arg(m.text), q);
        text->setWordWrap(true);
        QFont f(QStringLiteral("Georgia"));
        f.setPixelSize(15);
        f.setItalic(true);
        text->setFont(f);
        text->setStyleSheet(QStringLiteral("color:%1;").arg(th().textPrimary));
        ql->addWidget(text);
        const QString rule = m.nodeId.isEmpty() ? QString() : SystemKit::ruleLabel(*sy, m.nodeId);
        QString line = m.sourceLabel.toHtmlEscaped();
        if (!rule.isEmpty()) line += (line.isEmpty() ? QString() : QStringLiteral(" · ")) + QStringLiteral("<a href=\"rule:%1\" style=\"color:%2;font-weight:600;text-decoration:none;\">%3</a>").arg(m.nodeId, th().accentDefault, rule.toHtmlEscaped());
        else line += (line.isEmpty() ? QString() : QStringLiteral(" · ")) + tr("o sistema todo");
        auto* src = new QLabel(line, q);
        src->setTextFormat(Qt::RichText);
        src->setWordWrap(true);
        src->setStyleSheet(QStringLiteral("color:%1;font-size:12.5px;").arg(th().textMuted));
        connect(src, &QLabel::linkActivated, this, [this](const QString& href) {
            if (href.startsWith(QStringLiteral("rule:")) && m_article) m_article->showRules(href.mid(5));
        });
        ql->addWidget(src);
        sv->addWidget(q);
    }
    sv->addWidget(mutedLabel(tr("No editor, selecione um trecho e escolha “Salvar como menção ao sistema”. Dá pra ligar ao sistema todo ou a uma regra."), sec));
    auto* perf = new QToolButton(sec);
    perf->setObjectName(QStringLiteral("crAdd"));
    perf->setCursor(Qt::PointingHandCursor);
    perf->setText(tr("Ver no Perfil do mundo →"));
    connect(perf, &QToolButton::clicked, this, [this]() { setView(QStringLiteral("perf")); });
    sv->addSpacing(4);
    sv->addWidget(perf, 0, Qt::AlignLeft);
    return sec;
}

// ================================================================ aba Perfil do mundo

void CriadorWindow::rebuildPerfil()
{
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("crPage"));
    auto* vl = new QVBoxLayout(page);
    vl->setContentsMargins(26, 18, 26, 24);
    vl->setSpacing(0);
    ConstrutorStore* st = m_catalog.sources().systems;
    const auto all = m_catalog.entries(K::System);
    QSet<QString> used;
    if (st) for (const auto& e : all) if (const auto* sy = st->system(e.id)) used.insert(SystemKit::category(sy->categoryId).id);
    const auto* w = m_catalog.sources().world;
    const QString world = w && !w->world().name.isEmpty() ? w->world().name : tr("seu mundo");
    const QString era = m_catalog.eraAbbr(m_year);
    auto* title = new QLabel(tr("Perfil de %1").arg(world.toHtmlEscaped())
                                 + QStringLiteral(" <span style='font-family:sans-serif;font-size:14px;font-weight:400;color:%1'>%2</span>")
                                       .arg(th().textMuted, (QString::number(m_year) + (era.isEmpty() ? QString() : QStringLiteral(" ") + era)).toHtmlEscaped()),
                             page);
    title->setObjectName(QStringLiteral("crViewTitle"));
    title->setTextFormat(Qt::RichText);
    title->setFont(serifFont(24));
    vl->addWidget(title);
    auto* sub = new QLabel((all.size() == 1 ? tr("1 sistema") : tr("%1 sistemas").arg(all.size())) + QStringLiteral(" ")
                               + tr("em %1 das %2 áreas. Cada ponto é um sistema seu, na posição do espectro.").arg(used.size()).arg(ConstrutorStore::categories().size()),
                           page);
    sub->setObjectName(QStringLiteral("crSub"));
    sub->setWordWrap(true);
    vl->addWidget(sub);
    vl->addSpacing(10);
    bool first = true;
    for (const auto& c : ConstrutorStore::categories()) {
        QList<PerfRow::Dot> dots;
        if (st)
            for (const auto& e : all) {
                const auto* sy = st->system(e.id);
                if (!sy || SystemKit::category(sy->categoryId).id != c.id) continue;
                dots.append({e.id, e.name, SystemKit::clampStop(c.id, sy->sliderIndex), m_catalog.systemGone(e.id, m_year)});
            }
        if (!first) {
            auto* line = new QFrame(page);
            line->setFixedHeight(1);
            line->setStyleSheet(QStringLiteral("background:%1;").arg(th().subtleBorder));
            vl->addWidget(line);
        }
        first = false;
        auto* row = new PerfRow(c.id, dots, m_year, page);
        row->onOpen = [this](const QString& id) { QTimer::singleShot(0, this, [this, id]() { navigate(WorldStore::ownerKey(K::System, id)); }); };
        const QString cid = c.id;
        row->onCreate = [this, cid]() { QTimer::singleShot(0, this, [this, cid]() { openNovo(cid); }); };
        vl->addWidget(row);
    }
    vl->addSpacing(10);
    vl->addWidget(mutedLabel(tr("Ponto tracejado: o sistema ainda não existe ou já deixou de valer no ano escolhido. As religiões continuam em Religiões; um sistema de Religião descreve as regras da fé (clero, dogma, punição)."), page));
    vl->addStretch(1);
    QWidget* old = m_perfScroll->takeWidget();
    m_perfScroll->setWidget(page);
    if (old) old->deleteLater();
}

// ================================================================ Novo sistema

void CriadorWindow::openNovo(const QString& categoryId)
{
    m_kind = K::System;
    m_newCat = SystemKit::category(categoryId).id;
    m_newName.clear();
    m_search->clear();
    m_view = QStringLiteral("novo");
    rebuildRail();
    rebuildList();
    rebuildTabs();
    rebuildView();
    if (auto* edit = m_novoScroll->widget() ? m_novoScroll->widget()->findChild<QLineEdit*>(QStringLiteral("crNsName")) : nullptr) edit->setFocus();
}

void CriadorWindow::rebuildNovo()
{
    ConstrutorStore* st = m_catalog.sources().systems;
    const auto& cat = SystemKit::category(m_newCat);
    const auto tpl = SystemKit::templateFor(cat.id);
    const int nr = SystemKit::templateRuleCount(cat.id);
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("crPage"));
    auto* vl = new QVBoxLayout(page);
    vl->setContentsMargins(26, 18, 26, 24);
    vl->setSpacing(4);
    auto* title = new QLabel(tr("Novo sistema"), page);
    title->setObjectName(QStringLiteral("crViewTitle"));
    title->setFont(serifFont(24));
    vl->addWidget(title);
    auto* sub = new QLabel(tr("Escolha a área. O espectro e o modelo vêm dela."), page);
    sub->setObjectName(QStringLiteral("crSub"));
    vl->addWidget(sub);
    vl->addSpacing(6);

    auto* cols = new QWidget(page);
    auto* ch = new QHBoxLayout(cols);
    ch->setContentsMargins(0, 0, 0, 0);
    ch->setSpacing(26);
    auto* left = new QWidget(cols);
    auto* ll = new QVBoxLayout(left);
    ll->setContentsMargins(0, 0, 0, 0);
    ll->setSpacing(4);
    const auto caption = [&](const QString& t) {
        auto* l = mutedLabel(t, left);
        l->setContentsMargins(0, 10, 0, 2);
        ll->addWidget(l);
    };
    caption(tr("Nome"));
    auto* name = new QLineEdit(m_newName, left);
    name->setObjectName(QStringLiteral("crNsName"));
    name->setFont(serifFont(20));
    name->setMaximumWidth(420);
    name->setPlaceholderText(tr("Ex.: A Chama Viva, Lei da Coroa"));
    name->setStyleSheet(QStringLiteral("QLineEdit{background:%1;border:1px solid %2;border-radius:8px;color:%3;padding:6px 10px;} QLineEdit:focus{border-color:%4;}")
                            .arg(th().appBackground, th().subtleBorder, th().textPrimary, th().accentDefault));
    connect(name, &QLineEdit::textEdited, this, [this](const QString& t) { m_newName = t; });
    ll->addWidget(name);
    caption(tr("Área"));
    auto* grid = new QWidget(left);
    auto* fl = new FlowLayout(grid, 6);
    for (const auto& c : ConstrutorStore::categories()) {
        auto* card = new CatCard(c.id, c.id == cat.id, grid);
        const QString cid = c.id;
        connect(card, &QAbstractButton::clicked, this, [this, cid]() {
            m_newCat = cid;
            QTimer::singleShot(0, this, [this]() { rebuildNovo(); });
        });
        fl->addWidget(card);
    }
    ll->addWidget(grid);
    auto* tplChk = new QCheckBox(tr("Começar com o modelo de %1 (%2 regras com perguntas)").arg(cat.displayName).arg(nr), left);
    tplChk->setChecked(m_newTpl);
    tplChk->setCursor(Qt::PointingHandCursor);
    tplChk->setStyleSheet(QStringLiteral("QCheckBox{color:%1;font-size:14px;margin-top:10px;}").arg(th().textPrimary));
    connect(tplChk, &QCheckBox::toggled, this, [this](bool on) { m_newTpl = on; QTimer::singleShot(0, this, [this]() { rebuildNovo(); }); });
    ll->addWidget(tplChk);
    auto* btns = new QWidget(left);
    auto* bh = new QHBoxLayout(btns);
    bh->setContentsMargins(0, 10, 0, 0);
    bh->setSpacing(8);
    auto* create = new QToolButton(btns);
    create->setText(tr("Criar sistema"));
    create->setCursor(Qt::PointingHandCursor);
    create->setStyleSheet(QStringLiteral("QToolButton{background:%1;color:#1c1b19;border:0;border-radius:8px;padding:7px 14px;font-weight:700;font-size:13.5px;}").arg(th().accentDefault));
    auto* cancel = new QToolButton(btns);
    cancel->setText(tr("Cancelar"));
    cancel->setCursor(Qt::PointingHandCursor);
    cancel->setStyleSheet(QStringLiteral("QToolButton{background:transparent;color:%1;border:1px solid %2;border-radius:8px;padding:7px 14px;font-weight:600;font-size:13.5px;}")
                              .arg(th().textPrimary, th().subtleBorder));
    const auto doCreate = [this, st]() {
        if (!st) return;
        const QString cid = SystemKit::category(m_newCat).id;
        const QString nm = m_newName.trimmed().isEmpty() ? tr("Sistema novo") : m_newName.trimmed();
        const QString id = st->addSystem(nm, cid, SystemKit::middleStop(cid));
        if (id.isEmpty()) return;
        if (m_newTpl) st->addNodes(id, SystemKit::templateDrafts(cid));
        m_newName.clear();
        m_kind = K::System;
        m_selected = id;
        m_view = QStringLiteral("ficha");
        refreshAll();
        if (m_article) m_article->showRules();
        if (m_list) m_list->setFocus();   // o campo do nome sumiu: sem isso o foco caía no nome da 1ª seção, todo selecionado
    };
    connect(create, &QToolButton::clicked, this, [doCreate]() { doCreate(); });
    connect(name, &QLineEdit::returnPressed, this, [doCreate]() { doCreate(); });
    connect(cancel, &QToolButton::clicked, this, [this]() { setView(QStringLiteral("ficha")); });
    bh->addWidget(create);
    bh->addWidget(cancel);
    bh->addStretch(1);
    ll->addWidget(btns);
    ll->addStretch(1);
    ch->addWidget(left, 13);

    // o modelo, à direita
    auto* box = new QFrame(cols);
    box->setObjectName(QStringLiteral("crTplBox"));
    box->setStyleSheet(QStringLiteral("QFrame#crTplBox{background:%1;border:1px solid %2;border-radius:12px;}").arg(th().panelBackground, th().subtleBorder));
    box->setMinimumWidth(260);
    auto* bl = new QVBoxLayout(box);
    bl->setContentsMargins(16, 14, 16, 14);
    bl->setSpacing(6);
    // modelo desligado: a caixa fica apagada (sem QGraphicsEffect, que congela a pintura)
    const qreal fade = m_newTpl ? 1.0 : .45;
    const QString ink = withAlpha(tc(th().textPrimary), fade).name(QColor::HexArgb);
    const QString mut = withAlpha(tc(th().textMuted), fade).name(QColor::HexArgb);
    auto* bt = new QLabel(tr("O modelo de %1").arg(cat.displayName), box);
    bt->setFont(serifFont(17));
    bt->setStyleSheet(QStringLiteral("color:%1;background:transparent;border:0;").arg(ink));
    bl->addWidget(bt);
    QString html;
    for (int i = 0; i < tpl.size(); ++i) {
        html += QStringLiteral("<p style='margin:8px 0 2px 0;'><b style='color:%1'>%2. %3</b></p>").arg(ink, SystemKit::roman(i), tpl[i].name.toHtmlEscaped());
        for (const auto& r : tpl[i].rules)
            html += QStringLiteral("<p style='margin:1px 0 1px 14px;'>%1: <span style='color:%2'>%3</span></p>")
                        .arg(r.name.toHtmlEscaped(), withAlpha(tc(th().textMuted), .8 * fade).name(QColor::HexArgb), r.hint.toHtmlEscaped());
    }
    auto* list = new QLabel(html, box);
    list->setWordWrap(true);
    list->setTextFormat(Qt::RichText);
    list->setStyleSheet(QStringLiteral("color:%1;font-size:13.5px;background:transparent;border:0;").arg(mut));
    bl->addWidget(list);
    auto* hint = mutedLabel(tr("As perguntas aparecem dentro de cada regra vazia e somem quando você escreve. Tudo dá pra renomear, mover ou apagar."), box);
    hint->setStyleSheet(hint->styleSheet() + QStringLiteral("background:transparent;border:0;"));
    bl->addSpacing(6);
    bl->addWidget(hint);
    ch->addWidget(box, 10, Qt::AlignTop);
    vl->addWidget(cols);
    vl->addStretch(1);
    QWidget* old = m_novoScroll->takeWidget();
    m_novoScroll->setWidget(page);
    if (old) old->deleteLater();
}
