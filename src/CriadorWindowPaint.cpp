// Criador de Mundos 3.0 — Dados dos territórios (Grace, 27/12/2026). O Lab
// 48okz38caVhV5qf34Ux2Sb, aprovado pelo Pe ("Approved flor, pode portar"):
//   · Pintar, no minimapa e na Mesa do cartógrafo: os territórios na cor de quem controla, da
//     religião oficial, dos povos, dos idiomas ou de um sistema. Segue a régua do ano.
//   · A ficha de um sistema ou de uma religião acende sozinha, no mapa, onde ela vale.
//   · Sistemas na ficha do lugar, logo depois de Geografia, com "+ ligar sistema".
// Nada de dado novo: tudo sai dos campos das fichas e do "Vale em" dos sistemas.

#include "ConstrutorStore.h"
#include "CriadorMap.h"
#include "CriadorWindow.h"
#include "FlowLayout.h"
#include "SystemKit.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QCryptographicHash>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QGuiApplication>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using K = WorldStore::Kind;
using namespace WorldSchema;

namespace {

const Theme::MiraTheme& th() { return Theme::Manager::instance()->current(); }
QColor tc(const QString& css) { return Theme::toColor(css); }

QPixmap swatch(const QColor& c, qreal dpr)
{
    QPixmap pm(QSize(14, 14) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(0.5, 0.5, 13, 13), 4, 4);
    return pm;
}

// Uma linha de legenda ou de lista: o quadradinho da cor, o nome e uma nota apagada à direita.
class PaintRow : public QAbstractButton {
public:
    std::function<void(bool)> onHover;
    PaintRow(const QPixmap& mark, const QString& text, const QString& note, const QColor& ink, const QColor& muted, QWidget* parent)
        : QAbstractButton(parent), m_mark(mark), m_note(note), m_ink(ink), m_muted(muted)
    {
        setText(text);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(29);
        setAttribute(Qt::WA_Hover);
        setAccessibleName(note.isEmpty() ? text : text + QStringLiteral(", ") + note);
    }
    QSize sizeHint() const override
    {
        return QSize(16 + (m_mark.isNull() ? 0 : 23) + textFm().horizontalAdvance(text()) + (m_note.isEmpty() ? 0 : 18 + noteFm().horizontalAdvance(m_note)) + 2, 29);
    }
protected:
    QFont textFont() const { QFont f = font(); f.setPixelSize(13); return f; }
    QFont noteFont() const { QFont f = font(); f.setPixelSize(12); return f; }
    QFontMetrics textFm() const { return QFontMetrics(textFont()); }
    QFontMetrics noteFm() const { return QFontMetrics(noteFont()); }
    void enterEvent(QEnterEvent*) override { if (onHover) onHover(true); }
    void leaveEvent(QEvent*) override { if (onHover) onHover(false); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (isEnabled() && (underMouse() || hasFocus())) {
            QColor h = m_ink;
            h.setAlphaF(.1f);
            p.setPen(Qt::NoPen);
            p.setBrush(h);
            p.drawRoundedRect(rect(), 7, 7);
        }
        int x = 8;
        if (!m_mark.isNull()) {
            const QSizeF s = m_mark.deviceIndependentSize();
            p.drawPixmap(QPointF(x + (14 - s.width()) / 2, (height() - s.height()) / 2), m_mark);
            x += 23;
        }
        int right = width() - 8;
        if (!m_note.isEmpty()) {
            const int nw = noteFm().horizontalAdvance(m_note);
            p.setFont(noteFont());
            p.setPen(m_muted);
            p.drawText(QRect(right - nw, 0, nw + 1, height()), Qt::AlignVCenter | Qt::AlignRight, m_note);
            right -= nw + 12;
        }
        p.setFont(textFont());
        p.setPen(isEnabled() ? m_ink : m_muted);
        p.drawText(QRect(x, 0, right - x, height()), Qt::AlignVCenter | Qt::AlignLeft, textFm().elidedText(text(), Qt::ElideRight, right - x));
    }
private:
    QPixmap m_mark;
    QString m_note;
    QColor m_ink, m_muted;
};

const QColor kPanelInk(236, 233, 225), kPanelMuted(172, 166, 154);   // a legenda flutua no mapa: escura em qualquer tema

} // namespace

// ================================================================ de onde vêm as cores

// "Vale em" só com lugares que ainda existem; vazio = o sistema vale no mundo todo
QStringList CriadorWindow::systemPlaces(const QString& systemId) const
{
    QStringList out;
    const auto* st = m_catalog.sources().systems;
    if (const auto* sy = st ? st->system(systemId) : nullptr)
        for (const QString& pid : sy->territoryIds) if (m_catalog.entry(K::Place, pid)) out << pid;
    return out;
}

// os lugares onde este fica, do mais perto ao mais de cima (Vau Negro → Marcas de Cinza → Reino de Valdren)
QStringList CriadorWindow::placesAbove(const QString& placeId) const
{
    QStringList out;
    const auto* w = m_catalog.sources().world;
    if (!w) return out;
    QString cur = placeId;
    for (;;) {
        cur = w->field(WorldStore::ownerKey(K::Place, cur), QStringLiteral("parent")).toString();
        if (cur.isEmpty() || cur == placeId || out.contains(cur) || !m_catalog.entry(K::Place, cur)) return out;
        out << cur;
    }
}

// Uma cor por facção, religião, povo ou idioma, sem repetir: no mapa duas religiões da mesma cor não dizem nada.
// A cor escolhida na facção manda; as outras pegam a próxima livre, sempre na mesma ordem (não troca com o ano).
QHash<QString, QColor> CriadorWindow::paintColors(K kind) const
{
    static const QList<QColor> pal{ QColor("#e08a4a"), QColor("#6fb3cc"), QColor("#7fae62"), QColor("#b98fd6"), QColor("#d9b25a"), QColor("#d0665a"),
                                    QColor("#6e8fd1"), QColor("#4fb09a"), QColor("#d98fa5"), QColor("#a5895f"), QColor("#9ab33f"), QColor("#8f7ae0") };
    QHash<QString, QColor> out;
    QList<QColor> taken;
    const auto close = [&taken](const QColor& c) {
        for (const QColor& t : taken)
            if (std::abs(c.red() - t.red()) + std::abs(c.green() - t.green()) + std::abs(c.blue() - t.blue()) < 60) return true;
        return false;
    };
    const auto all = m_catalog.entries(kind);
    if (kind == K::Faction) {
        // primeiro quem tem cor escolhida pela pessoa: essa não se troca
        const auto* w = m_catalog.sources().world;
        for (const auto& e : all)
            if (const auto* f = w ? w->entity(e.id) : nullptr; f && QColor::isValidColorName(f->color)) { out.insert(e.id, QColor(f->color)); taken << QColor(f->color); }
    }
    int at = 0;
    for (const auto& e : all) {
        if (out.contains(e.id)) continue;
        QColor c;
        if (kind == K::Faction && !close(m_catalog.colorOf(kind, e.id, m_year))) c = m_catalog.colorOf(kind, e.id, m_year);
        else {
            c = pal.at(at % pal.size());
            for (int n = 0; n < pal.size(); ++n) {
                const QColor t = pal.at((at + n) % pal.size());
                if (!close(t)) { c = t; at += n; break; }
            }
            ++at;
        }
        out.insert(e.id, c);
        taken << c;
    }
    return out;
}

QList<CriadorWindow::PaintVal> CriadorWindow::paintValues(const QString& mode, const QString& placeId, const QHash<QString, QColor>& colors) const
{
    QList<PaintVal> out;
    if (placeId.isEmpty() || !m_catalog.entry(K::Place, placeId)) return out;
    const auto* w = m_catalog.sources().world;
    const QString owner = WorldStore::ownerKey(K::Place, placeId);
    const auto add = [&](K kind, const QString& id) {
        const QString key = WorldStore::ownerKey(kind, id);
        if (id.isEmpty() || !m_catalog.entry(kind, id)) return;
        for (const auto& v : out) if (v.key == key) return;
        out.append({ key, m_catalog.name(kind, id), colors.value(id, m_catalog.colorOf(kind, id, m_year)), 1.0 });
    };
    if (mode.startsWith(QLatin1String("system:"))) {
        const QString id = mode.mid(7);
        if (!m_catalog.entry(K::System, id) || m_catalog.systemGone(id, m_year)) return out;
        const QStringList where = systemPlaces(id);
        double k = 0;
        if (where.isEmpty() || where.contains(placeId)) k = 1;
        else for (const QString& up : placesAbove(placeId)) if (where.contains(up)) k = .6;   // vem de cima: mais leve
        if (k > 0) out.append({ WorldStore::ownerKey(K::System, id), m_catalog.name(K::System, id), m_catalog.colorOf(K::System, id, m_year), k });
        return out;
    }
    const bool one = mode.startsWith(QLatin1String("religion:"));
    const QString field = one ? QStringLiteral("religion") : mode;
    if (!w || (m_hideSecrets && w->isSecret(owner, field))) return out;   // "Como o leitor vê": segredo não pinta o mapa
    const QJsonValue v = w->field(owner, field);
    if (field == QLatin1String("control")) {
        for (const auto& p : readReign(v)) if (activeAt(p.from, p.to, m_year)) add(K::Faction, p.id);
    } else if (field == QLatin1String("religion")) {
        if (!one || v.toString() == mode.mid(9)) add(K::Religion, v.toString());
    } else if (field == QLatin1String("peoples")) {
        for (const auto& id : v.toArray()) add(K::Species, id.toString());
    } else if (field == QLatin1String("languages")) {
        for (const auto& id : v.toArray()) add(K::Language, id.toString());
    }
    return out;
}

QHash<QString, QColor> CriadorWindow::colorsForPaint(const QString& mode) const
{
    if (mode == QLatin1String("control")) return paintColors(K::Faction);
    if (mode.startsWith(QLatin1String("religion"))) return paintColors(K::Religion);
    if (mode == QLatin1String("peoples")) return paintColors(K::Species);
    if (mode == QLatin1String("languages")) return paintColors(K::Language);
    return {};
}

QString CriadorWindow::paintName(const QString& mode) const
{
    if (mode == QLatin1String("control")) return tr("Controle");
    if (mode == QLatin1String("religion")) return tr("Religião oficial");
    if (mode == QLatin1String("peoples")) return tr("Povos");
    if (mode == QLatin1String("languages")) return tr("Idiomas");
    if (mode.startsWith(QLatin1String("system:"))) return m_catalog.name(K::System, mode.mid(7));
    return {};
}

// ================================================================ pintar

// a escolha fica guardada por projeto (o sistema só existe nele)
static QString paintSetting(const QString& root)
{
    return QStringLiteral("criador/paint/") + QString::fromLatin1(QCryptographicHash::hash(root.toUtf8(), QCryptographicHash::Md5).toHex().left(12));
}

void CriadorWindow::setPaint(const QString& mode)
{
    m_paint = mode;
    m_paintHot.clear();
    const QString key = paintSetting(m_catalog.sources().root);
    if (mode.isEmpty()) QSettings().remove(key);
    else QSettings().setValue(key, mode);
    updateMinimap(m_catalog.entry(m_kind, m_selected));
}

// Chamado a cada ficha, ano ou mudança: decide a cor de cada território e manda pro mapa, pra legenda e pros botões.
// Devolve o que está pintado de verdade (o da ficha aberta, quando ninguém escolheu nada).
QString CriadorWindow::syncPaint(const std::optional<WorldCatalog::Entry>& e)
{
    if (!m_map) return {};
    const QString root = m_catalog.sources().root;
    if (m_paintRoot != root) {
        m_paintRoot = root;
        m_paint = QSettings().value(paintSetting(root)).toString();
    }
    static const QSet<QString> known{ QStringLiteral("control"), QStringLiteral("religion"), QStringLiteral("peoples"), QStringLiteral("languages") };
    if (!m_paint.isEmpty() && !known.contains(m_paint) && !(m_paint.startsWith(QLatin1String("system:")) && m_catalog.entry(K::System, m_paint.mid(7)))) m_paint.clear();
    QString mode = m_paint;
    if (mode.isEmpty() && e && e->kind == K::System) mode = QStringLiteral("system:") + e->id;
    if (mode.isEmpty() && e && e->kind == K::Religion) mode = QStringLiteral("religion:") + e->id;

    CriadorMap::Paint paint;
    paint.on = !mode.isEmpty();
    paint.wide = paint.on;
    paint.dimRest = true;   // quem não tem o dado, ou onde o sistema não vale, apaga: o resto acende
    struct Row { PaintVal v; QStringList where; };
    QList<Row> rows;
    QStringList none;
    if (paint.on) {
        const auto colors = colorsForPaint(mode);
        for (const QString& pid : m_map->placesOnMap()) {
            const auto vals = paintValues(mode, pid, colors);
            if (vals.isEmpty()) { if (!pid.isEmpty()) none << m_catalog.name(K::Place, pid); continue; }
            QList<QColor> cs;
            double k = 0;
            for (const auto& v : vals) {
                cs << v.color;
                k = qMax(k, v.k);
                auto it = std::find_if(rows.begin(), rows.end(), [&v](const Row& r) { return r.v.key == v.key; });
                if (it == rows.end()) { rows.append({ v, {} }); it = rows.end() - 1; }
                it->where << m_catalog.name(K::Place, pid);
            }
            const bool out = !m_paintHot.isEmpty() && std::none_of(vals.begin(), vals.end(), [this](const PaintVal& v) { return v.key == m_paintHot; });
            paint.places.insert(pid, { cs, out ? k * .3 : k });
        }
        std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.where.size() > b.where.size(); });
        if (!m_paint.isEmpty()) for (const auto& r : rows) paint.legend.append({ r.v.color, r.v.name });
    }
    m_map->setPaint(paint);
    m_map->tipFor = [this, mode](const QString& pid) -> QString {
        const auto pe = m_catalog.entry(K::Place, pid);
        if (!pe) return {};
        QString s = QStringLiteral("<b>%1</b>").arg(pe->name.toHtmlEscaped());
        if (mode.isEmpty()) return s;
        const auto vals = paintValues(mode, pid, colorsForPaint(mode));
        for (const auto& v : vals) s += QStringLiteral("<br><span style='color:%1'>●</span> %2").arg(v.color.name(), v.name.toHtmlEscaped());
        if (vals.isEmpty()) s += QStringLiteral("<br>") + (mode.contains(QLatin1Char(':')) ? tr("Não vale aqui") : tr("Sem esse dado")).toHtmlEscaped();
        return s;
    };

    // os botões
    const qreal dpr = devicePixelRatioF();
    const QString name = paintName(m_paint);
    for (auto* b : { m_paintMini, m_paintBtn }) {
        if (!b) continue;
        const bool on = !m_paint.isEmpty();
        b->setIcon(CriadorMap::glyph(QStringLiteral("paint"), on ? tc(th().accentDefault) : b == m_paintMini ? tc(th().textMuted) : QColor(236, 233, 225, 200), dpr));
        b->setToolTip(on ? tr("Pintando por: %1").arg(name) : tr("Pintar o mapa por quem controla, religião, povos, idiomas ou sistema"));
        if (b == m_paintBtn) b->setText(on ? tr("Pintar: %1").arg(name.size() > 26 ? name.left(25) + QChar(0x2026) : name) : tr("Pintar"));
        if (b->property("on").toBool() != on) {
            b->setProperty("on", on);
            b->style()->unpolish(b);
            b->style()->polish(b);
        }
    }

    // a legenda da Mesa do cartógrafo
    if (m_paintLegend) {
        m_paintLegend->setProperty("want", !m_paint.isEmpty());
        QString sig = m_paint + QLatin1Char('|') + name + QLatin1Char('|') + none.join(QLatin1Char(','));
        for (const auto& r : rows) sig += QLatin1Char('|') + r.v.key + r.v.name + r.v.color.name() + r.where.join(QLatin1Char(','));
        if (sig != m_paintSig && !m_paint.isEmpty()) {
            m_paintSig = sig;
            auto* body = new QWidget;
            auto* v = new QVBoxLayout(body);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(0);
            const auto row = [&](const QColor& c, const QString& text, const QStringList& where, const QString& key) {
                auto* r = new PaintRow(swatch(c, dpr), text, QString::number(where.size()), key.isEmpty() ? kPanelMuted : kPanelInk, kPanelMuted, body);
                r->setToolTip(where.join(QStringLiteral(", ")));
                if (!key.isEmpty()) {
                    r->setCursor(Qt::PointingHandCursor);
                    connect(r, &QAbstractButton::clicked, this, [this, key]() { QTimer::singleShot(0, this, [this, key]() { m_paintHot.clear(); navigate(key); }); });
                    r->onHover = [this, key](bool in) {
                        const QString hot = in ? key : QString();
                        if (hot == m_paintHot) return;
                        m_paintHot = hot;
                        syncPaint(m_catalog.entry(m_kind, m_selected));
                    };
                } else r->setEnabled(false);
                v->addWidget(r);
            };
            for (const auto& r : rows) row(r.v.color, r.v.name, r.where, r.v.key);
            if (rows.isEmpty()) {
                auto* l = new QLabel(tr("Em nenhum lugar do mapa neste ano."), body);
                l->setObjectName(QStringLiteral("crPaintNone"));
                l->setWordWrap(true);
                v->addWidget(l);
            }
            if (!none.isEmpty() && known.contains(mode)) row(QColor(90, 87, 81), tr("Sem esse dado"), none, QString());
            m_paintTitle->setText(name);
            if (QWidget* old = m_paintScroll->takeWidget()) old->deleteLater();
            m_paintScroll->setWidget(body);
            body->show();
        }
        layoutCartoBtns();   // o nome no botão muda de tamanho
        layoutPaintLegend();
    }
    return mode;
}

void CriadorWindow::buildPaintLegend()
{
    m_paintLegend = new QFrame(m_cartoMapHost);
    m_paintLegend->setObjectName(QStringLiteral("crPaintLegend"));
    m_paintLegend->setFixedWidth(232);
    auto* v = new QVBoxLayout(m_paintLegend);
    v->setContentsMargins(8, 6, 8, 8);
    v->setSpacing(2);
    auto* head = new QHBoxLayout;
    head->setContentsMargins(8, 0, 0, 0);
    m_paintTitle = new QLabel(m_paintLegend);
    m_paintTitle->setObjectName(QStringLiteral("crPaintTitle"));
    m_paintTitle->setMinimumWidth(20);
    head->addWidget(m_paintTitle, 1);
    auto* x = new QToolButton(m_paintLegend);
    x->setObjectName(QStringLiteral("crPaintX"));
    x->setText(QStringLiteral("×"));
    x->setToolTip(tr("Parar de pintar (Esc)"));
    x->setCursor(Qt::PointingHandCursor);
    connect(x, &QToolButton::clicked, this, [this]() { setPaint(QString()); });
    head->addWidget(x);
    v->addLayout(head);
    m_paintScroll = new QScrollArea(m_paintLegend);
    m_paintScroll->setObjectName(QStringLiteral("crPaintScroll"));
    m_paintScroll->setFrameShape(QFrame::NoFrame);
    m_paintScroll->setWidgetResizable(true);
    m_paintScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_paintScroll->viewport()->setAutoFillBackground(false);
    v->addWidget(m_paintScroll, 1);
    m_paintLegend->hide();
}

// Os botões de baixo. Faltou largura (janela estreita, ficha larga): os de sempre ficam só com o ícone, o Pintar por último
void CriadorWindow::layoutCartoBtns()
{
    if (!m_inCarto || !m_cartoBtns || !m_cartoMapHost) return;
    const int x = m_navHidden ? 10 : m_navShut->x(), room = m_cartoMapHost->width() - x - 12;
    const auto buttons = m_cartoBtns->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly);
    const auto fits = [&](bool others, bool paint) {
        for (auto* b : buttons) b->setToolButtonStyle((b == m_paintBtn ? paint : others) ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
        m_cartoBtns->layout()->invalidate();
        m_cartoBtns->adjustSize();
        return m_cartoBtns->sizeHint().width() <= room;
    };
    if (!fits(true, true) && !fits(false, true)) fits(false, false);
    m_cartoBtns->move(x, m_cartoMapHost->height() - m_cartoBtns->height() - 12);
    m_cartoBtns->raise();
}

// embaixo do botão de recolher a lista; no mapa da Terra, embaixo das ferramentas dele
void CriadorWindow::layoutPaintLegend()
{
    if (!m_paintLegend) return;
    const bool on = m_inCarto && m_paintLegend->property("want").toBool();
    if (on && m_paintScroll->widget()) {
        const int x = m_navShut->x(), y = realMode() ? 92 : m_navShut->geometry().bottom() + 9;
        QWidget* body = m_paintScroll->widget();
        body->layout()->activate();
        const int need = body->layout()->hasHeightForWidth() ? body->layout()->heightForWidth(m_paintLegend->width() - 16) : body->sizeHint().height();
        m_paintLegend->layout()->activate();
        const int head = m_paintLegend->layout()->itemAt(0)->sizeHint().height() + 6 + 8 + 2;   // o título e as folgas
        const int room = qMax(60, m_cartoBtns->y() - 12 - y - head);
        m_paintScroll->setVerticalScrollBarPolicy(need <= room ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
        m_paintLegend->setFixedHeight(qMin(need, room) + head);
        m_paintLegend->move(x, y);
        m_paintLegend->raise();
    }
    m_paintLegend->setVisible(on);
}

void CriadorWindow::showPaintMenu(QWidget* anchor)
{
    if (!m_map) return;
    const qreal dpr = devicePixelRatioF();
    QMenu menu(anchor);
    const auto option = [&](QMenu* to, const QString& mode, const QString& text, const QIcon& icon = QIcon()) {
        auto* a = to->addAction(icon, text);
        a->setCheckable(true);
        a->setChecked(m_paint == mode);
        connect(a, &QAction::triggered, this, [this, mode]() { setPaint(mode); });
    };
    option(&menu, QString(), tr("Nada, só o mapa"));
    menu.addSeparator();
    option(&menu, QStringLiteral("control"), tr("Controle") + QLatin1Char('\t') + tr("muda com o ano"));
    for (const char* m : { "religion", "peoples", "languages" }) option(&menu, QString::fromLatin1(m), paintName(QString::fromLatin1(m)));
    const auto systems = m_catalog.entries(K::System);
    menu.addSeparator();
    if (systems.isEmpty()) menu.addAction(tr("Nenhum sistema ainda"))->setEnabled(false);
    QMenu* to = &menu;
    if (systems.size() > 8) to = menu.addMenu(tr("Por sistema"));
    for (const auto& s : systems) option(to, QStringLiteral("system:") + s.id, QString(s.name).replace(QLatin1Char('&'), QStringLiteral("&&")), QIcon(swatch(m_catalog.colorOf(K::System, s.id, m_year), dpr)));
    // o botão da Mesa fica embaixo: o menu abre pra cima
    const QSize sz = menu.sizeHint();
    QPoint at = anchor->mapToGlobal(QPoint(0, anchor->height() + 2));
    if (const QScreen* sc = anchor->screen(); sc && at.y() + sz.height() > sc->availableGeometry().bottom()) at = anchor->mapToGlobal(QPoint(0, -sz.height() - 2));
    menu.exec(at);
}

// ================================================================ Sistemas na ficha do lugar

QWidget* CriadorWindow::buildPlaceSystems(const WorldCatalog::Entry& e)
{
    ConstrutorStore* st = m_catalog.sources().systems;
    if (!st) return nullptr;
    auto* sec = new QWidget;
    sec->setObjectName(QStringLiteral("crSection"));
    auto* sv = new QVBoxLayout(sec);
    sv->setContentsMargins(0, 10, 0, 6);
    sv->setSpacing(4);
    auto* title = new QLabel(tr("Sistemas"), sec);
    title->setObjectName(QStringLiteral("crSecTitle"));
    sv->addWidget(title);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(4);
    grid->setColumnMinimumWidth(0, 118);
    grid->setColumnStretch(1, 1);
    int row = 0;
    const QString pid = e.id;

    struct One { QString id; QString from; };          // from = o lugar de cima de onde ele vem
    QHash<QString, QList<One>> here;                   // por área
    QList<One> above, world;
    const QStringList up = placesAbove(pid);
    for (const auto& s : m_catalog.entries(K::System)) {
        const auto* sy = st->system(s.id);
        if (!sy) continue;
        const QStringList where = systemPlaces(s.id);
        if (where.isEmpty()) { world.append({ s.id, {} }); continue; }
        if (where.contains(pid)) { here[SystemKit::category(sy->categoryId).id].append({ s.id, {} }); continue; }
        for (const QString& p : up) if (where.contains(p)) { above.append({ s.id, p }); break; }
    }
    const auto line = [&](const QString& label, const QList<One>& list, bool removable) {
        auto* l = new QLabel(label, sec);
        l->setObjectName(QStringLiteral("crFieldLabel"));
        l->setWordWrap(true);
        grid->addWidget(l, row, 0, Qt::AlignTop);
        auto* box = new QWidget(sec);
        auto* fl = new FlowLayout(box, 12);
        for (const One& o : list) {
            QString extra;
            const auto since = m_catalog.systemSince(o.id), until = m_catalog.systemUntil(o.id);
            const bool gone = m_catalog.systemGone(o.id, m_year);
            if (gone) extra = since && m_year < *since ? tr("surge em %1").arg(*since) : tr("até %1").arg(until.value_or(0));
            else if (!o.from.isEmpty()) extra = tr("de %1").arg(m_catalog.name(K::Place, o.from));
            const QString id = o.id;
            QWidget* c = chip(WorldStore::ownerKey(K::System, id), extra, !removable ? std::function<void()>() : [this, st, id, pid]() {
                const auto* sy = st->system(id);
                if (!sy) return;
                const QStringList before = sy->territoryIds;
                QStringList l = before;
                l.removeAll(pid);
                const QString sn = m_catalog.name(K::System, id), pn = m_catalog.name(K::Place, pid);
                bool any = false;
                for (const QString& p : l) if (m_catalog.entry(K::Place, p)) any = true;
                pushUndo(any ? tr("“%1” não vale mais em %2.").arg(sn, pn) : tr("“%1” não tem mais lugar marcado: agora vale no mundo todo.").arg(sn),
                         [st, id, before]() { if (st->system(id)) st->updateSystemTerritories(id, before); });
                st->updateSystemTerritories(id, l);
            });
            if (gone) {
                auto* fx = new QGraphicsOpacityEffect(c);
                fx->setOpacity(.5);
                c->setGraphicsEffect(fx);
            }
            fl->addWidget(c);
        }
        grid->addWidget(box, row, 1);
        ++row;
    };
    for (const auto& cat : ConstrutorStore::categories()) if (here.contains(cat.id)) line(cat.displayName, here.value(cat.id), true);
    if (!above.isEmpty()) line(tr("Vem de cima"), above, false);
    if (!world.isEmpty()) line(tr("No mundo todo"), world, false);
    auto* add = new QToolButton(sec);
    add->setObjectName(QStringLiteral("crAdd"));
    add->setText(tr("+ ligar sistema"));
    add->setCursor(Qt::PointingHandCursor);
    connect(add, &QToolButton::clicked, this, [this, add, pid]() { openSystemPicker(add, pid); });
    grid->addWidget(add, row, 1, Qt::AlignLeft);
    sv->addLayout(grid);
    return sec;
}

void CriadorWindow::linkSystem(const QString& systemId, const QString& placeId)
{
    ConstrutorStore* st = m_catalog.sources().systems;
    const auto* sy = st ? st->system(systemId) : nullptr;
    if (!sy || sy->territoryIds.contains(placeId)) return;
    const QStringList before = sy->territoryIds;
    const bool wasWorld = systemPlaces(systemId).isEmpty();
    const QString sn = sy->name, pn = m_catalog.name(K::Place, placeId);
    pushUndo(wasWorld ? tr("“%1” valia no mundo todo; agora vale só em %2.").arg(sn, pn) : tr("“%1” agora vale em %2.").arg(sn, pn),
             [st, systemId, before]() { if (st->system(systemId)) st->updateSystemTerritories(systemId, before); });
    st->updateSystemTerritories(systemId, before + QStringList{ placeId });
}

// A caixinha do "+ ligar sistema": busca nos que existem e, com um nome escrito, cria um novo na área escolhida
void CriadorWindow::openSystemPicker(QWidget* anchor, const QString& placeId)
{
    ConstrutorStore* st = m_catalog.sources().systems;
    if (!st) return;
    auto* pop = new QFrame(this, Qt::Popup);
    pop->setAttribute(Qt::WA_DeleteOnClose);
    pop->setObjectName(QStringLiteral("crSysPick"));
    pop->setFixedWidth(290);
    auto* v = new QVBoxLayout(pop);
    v->setContentsMargins(8, 8, 8, 8);
    v->setSpacing(6);
    auto* find = new QLineEdit(pop);
    find->setObjectName(QStringLiteral("crSearch"));
    find->setPlaceholderText(tr("Buscar ou escrever um nome"));
    v->addWidget(find);
    auto* scroll = new QScrollArea(pop);
    scroll->setObjectName(QStringLiteral("crPaintScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    v->addWidget(scroll);
    const QPointer<QWidget> from(anchor);
    const QPoint below = anchor->mapToGlobal(QPoint(0, anchor->height() + 2)), over = anchor->mapToGlobal(QPoint(0, -2));
    const auto fill = [this, st, pop, find, scroll, placeId, below, over]() {
        const qreal dpr = devicePixelRatioF();
        const QString q = find->text().trimmed();
        const QColor ink = tc(th().textPrimary), muted = tc(th().textMuted);
        auto* body = new QWidget;
        auto* l = new QVBoxLayout(body);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(0);
        const auto note = [&](const QString& t) {
            auto* n = new QLabel(t, body);
            n->setObjectName(QStringLiteral("crMuted"));
            n->setWordWrap(true);
            n->setContentsMargins(8, 5, 8, 4);
            l->addWidget(n);
        };
        bool same = false, first = true;
        for (const auto& s : m_catalog.entries(K::System)) {
            const auto* sy = st->system(s.id);
            if (!sy) continue;
            if (s.name.trimmed().compare(q, Qt::CaseInsensitive) == 0) same = true;
            if (sy->territoryIds.contains(placeId) || !s.name.contains(q, Qt::CaseInsensitive)) continue;
            const auto& cat = SystemKit::category(sy->categoryId);
            auto* r = new PaintRow(swatch(SystemKit::color(cat.id), dpr), s.name, systemPlaces(s.id).isEmpty() ? tr("vale no mundo todo") : cat.displayName, ink, muted, body);
            r->setCursor(Qt::PointingHandCursor);
            r->setFocusPolicy(Qt::StrongFocus);
            const QString id = s.id;
            connect(r, &QAbstractButton::clicked, this, [this, pop, id, placeId]() { pop->close(); QTimer::singleShot(0, this, [this, id, placeId]() { linkSystem(id, placeId); }); });
            if (first) r->setProperty("first", true);
            first = false;
            l->addWidget(r);
        }
        if (!q.isEmpty() && !same) {
            note(tr("Criar “%1” como:").arg(q));
            for (const auto& c : ConstrutorStore::categories()) {
                auto* r = new PaintRow(SystemKit::icon(c.id, SystemKit::color(c.id), 16, dpr), c.displayName, QString(), ink, muted, body);
                r->setCursor(Qt::PointingHandCursor);
                r->setFocusPolicy(Qt::StrongFocus);
                const QString cid = c.id;
                connect(r, &QAbstractButton::clicked, this, [this, st, pop, cid, q, placeId]() {
                    pop->close();
                    QTimer::singleShot(0, this, [this, st, cid, q, placeId]() {
                        const QString id = st->addSystem(q, cid, SystemKit::middleStop(cid));
                        if (id.isEmpty()) return;
                        if (m_newTpl) st->addNodes(id, SystemKit::templateDrafts(cid));   // o modelo da área, como no "+ Novo"
                        st->updateSystemTerritories(id, { placeId });
                        pushUndo(tr("“%1” criado, valendo em %2.").arg(q, m_catalog.name(K::Place, placeId)), [st, id]() { st->removeSystem(id); });
                    });
                });
                l->addWidget(r);
            }
        } else if (first) {
            note(q.isEmpty() ? (m_catalog.entries(K::System).isEmpty() ? tr("Nenhum sistema ainda. Escreva um nome pra criar.") : tr("Todos já valem aqui. Escreva um nome pra criar outro."))
                             : tr("Esse já vale aqui."));
        }
        if (QWidget* old = scroll->takeWidget()) old->deleteLater();
        scroll->setWidget(body);
        const int need = l->hasHeightForWidth() ? l->heightForWidth(pop->width() - 16) : body->sizeHint().height();
        scroll->setFixedHeight(qMin(qMax(29, need), 330));
        find->ensurePolished();
        const int h = scroll->height() + find->sizeHint().height() + 22;
        pop->setFixedHeight(h);
        // cabe embaixo? senão abre pra cima
        const QScreen* sc = QGuiApplication::screenAt(below);
        const QRect scr = sc ? sc->availableGeometry() : QRect(0, 0, 100000, 100000);
        const int x = qBound(scr.left() + 6, below.x(), scr.right() - pop->width() - 6);
        pop->move(x, below.y() + h > scr.bottom() ? qMax(scr.top() + 6, over.y() - h) : below.y());
    };
    connect(find, &QLineEdit::textChanged, pop, [fill]() { fill(); });
    connect(find, &QLineEdit::returnPressed, pop, [scroll]() {
        if (QWidget* body = scroll->widget())
            for (auto* b : body->findChildren<QAbstractButton*>()) if (b->property("first").toBool()) { b->click(); return; }
    });
    fill();
    pop->show();
    find->setFocus();
}
