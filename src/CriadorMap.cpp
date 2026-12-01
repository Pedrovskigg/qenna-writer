#include "CriadorMap.h"

#include "TerritorioStore.h"
#include "Theme.h"
#include "carto/CartoCanvas.h"
#include "carto/CartoDoc.h"
#include "carto/CartoStore.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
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
    m_canvas->presetView(0, 90);
    connect(m_canvas, &carto::Canvas::exploreClicked, this, [this](int realm, const QString&) {
        const QString pid = placeOfRealm(realm);
        if (!pid.isEmpty()) emit placeClicked(pid);
    });
    connect(m_canvas, &carto::Canvas::exploreHover, this, [this](int realm, const QString&, QPoint) {
        carto::ExploreView v;
        v.sel = m_sel;
        v.hov = placeOfRealm(realm).isEmpty() ? -1 : realm;
        m_canvas->setExplore(v);
        m_canvas->setToolTip(v.hov >= 0 && m_doc && m_doc->info ? m_doc->info->defs[v.hov].name : QString());
    });

    m_shade = new Shade(this);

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
    m_canvas->waitIdle();
    m_canvas->setDoc(nullptr, false);
    m_doc.reset();
    m_tried = false;
    m_ok = false;
    m_mapId.clear();
    m_file.clear();
    m_sel = -1;
    m_flown = false;
    m_focus.clear();
}

bool CriadorMap::available() { return ensureLoaded(); }

bool CriadorMap::ensureLoaded()
{
    if (!m_tried) { m_tried = true; load(); }
    return m_ok;
}

void CriadorMap::load()
{
    m_ok = false;
    if (m_root.isEmpty()) return;
    carto::Store st;
    st.setProjectRoot(m_root);
    st.loadManifest();
    // o mapa ativo, se for de fantasia; senão o primeiro de fantasia da lista
    QString id;
    for (const carto::MapMeta& m : st.maps())
        if (m.kind.isEmpty() && (id.isEmpty() || m.id == st.activeId())) id = m.id;
    if (id.isEmpty()) return;
    const QString file = st.absolutePath(id);
    if (!QFileInfo::exists(file)) return;
    carto::World w;
    carto::MapViewState v;
    if (!st.loadMap(id, w, v)) return;
    m_canvas->waitIdle();
    m_canvas->setDoc(nullptr, false);
    auto doc = std::make_unique<carto::Doc>();
    doc->world = std::move(w);
    if (!v.extra.isEmpty()) doc->layersFromJson(v.extra);
    doc->ensureInfo();
    if (doc->info->defs.empty()) return;   // mapa sem território: não tem o que mostrar na ficha
    m_doc = std::move(doc);
    m_mapId = id;
    m_file = file;
    m_stamp = QFileInfo(file).lastModified();
    m_canvas->setTerrainStyle(v.style);
    m_canvas->setHour(v.hour, true);
    m_canvas->setMode(v.mode == QLatin1String("full") && !m_doc->hasContent() ? QStringLiteral("terrain") : v.mode);
    m_canvas->presetView(0, 90);
    m_canvas->setDoc(m_doc.get(), true);
    m_ok = true;
}

void CriadorMap::reloadIfChanged()
{
    if (!m_tried) return;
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
    if (m_ok) { m_pendingFly = true; m_flown = false; }
}

void CriadorMap::setBackdrop(const QImage& behind)
{
    static_cast<Shade*>(m_shade)->behind = behind;
    m_side = !behind.isNull();
    layoutOverlays();
    m_shade->update();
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

bool CriadorMap::hasPlace(const QString& placeId) { return ensureLoaded() && realmOf(placeId) >= 0; }

void CriadorMap::focusPlace(const QString& placeId, const QString& label, bool animate)
{
    if (!ensureLoaded()) return;
    // a mesma ficha refeita (mudou um campo): o mapa fica onde o usuário deixou
    if (m_flown && placeId == m_focus && !m_pendingFly) { m_label = label; syncCrumb(); return; }
    m_flown = true;
    m_focus = placeId;
    m_label = label;
    m_sel = realmOf(placeId);
    carto::ExploreView v;
    v.sel = m_sel;
    m_canvas->setExplore(v);
    syncCrumb();
    if (width() < 40 || !isVisible()) { m_pendingFly = true; return; }
    flyNow(animate);
}

void CriadorMap::flyNow(bool animate)
{
    m_pendingFly = false;
    if (!m_doc || !m_doc->info) return;
    const carto::Info& in = *m_doc->info;
    const double W = width(), H = height();
    const double x0 = W * m_inset;
    const QPointF at(x0 + (W - x0) / 2, H * 0.44);
    if (m_sel < 0) {
        if (animate) m_canvas->flyFit(); else m_canvas->fit();
        return;
    }
    // a caixa do território na terra (pela grade de donos)
    double bx0 = 1e9, by0 = 1e9, bx1 = -1e9, by1 = -1e9;
    const auto& land = in.realmGrid.land;
    for (int y = 0; y < in.gh; y++) for (int x = 0; x < in.gw; x++) {
        const size_t i = size_t(y) * in.gw + x;
        if (i >= in.owner.size() || i >= land.size() || !land[i] || in.owner[i] != m_sel) continue;
        const double wx = x * in.step + 2, wy = y * in.step + 2;
        bx0 = std::min(bx0, wx); by0 = std::min(by0, wy); bx1 = std::max(bx1, wx); by1 = std::max(by1, wy);
    }
    if (bx1 < bx0) { if (animate) m_canvas->flyFit(); else m_canvas->fit(); return; }
    if (!animate || m_canvas->fitZoom() <= 0) m_canvas->fit();   // o fitZoom precisa estar em dia com o tamanho
    const double bw = std::max(40.0, bx1 - bx0), bh = std::max(40.0, by1 - by0);
    const double z = std::min((W - x0) * 0.86 / bw, H * 0.8 / bh);
    const double fz = m_canvas->fitZoom() > 0 ? m_canvas->fitZoom() : 1;
    const double zf = std::max(1.0, std::min(6.0, z / fz));
    m_canvas->flyTo((bx0 + bx1) / 2, (by0 + by1) / 2, zf, at);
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
    // os nomes do Mapa são pensados pra janela inteira (~820 px de altura): aqui encolhem na proporção
    const double ls = std::clamp(height() / 820.0, 0.42, 0.85);
    if (std::abs(ls - m_canvas->opts().labelScale) > 0.02) { m_canvas->opts().labelScale = ls; m_canvas->update(); }
    if (m_ok && m_flown && width() > 40 && e->oldSize() != e->size()) {
        // o tamanho mudou: o voo refeito sem animação (a faixa acabou de nascer ou a janela mudou)
        QTimer::singleShot(0, this, [this]() { flyNow(false); });
    }
}

void CriadorMap::showEvent(QShowEvent*)
{
    layoutOverlays();
    if (m_pendingFly) QTimer::singleShot(0, this, [this]() { if (m_pendingFly) flyNow(false); });
}
