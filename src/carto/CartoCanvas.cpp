#include "CartoCanvas.h"
#include "CartoGl.h"
#include "CartoProf.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QThreadPool>
#include <QtMath>
#include <QWheelEvent>

#include <algorithm>
#include <iterator>
#include <chrono>
#include <cstdlib>
#include <thread>

namespace carto {

namespace {
// azulejo do mar (grão de ±3%); com tinta, o grão vira papel ou o azul claro do Atlas
QImage makeTile(const RGB* tint)
{
    std::vector<uint8_t> t = oceanTile(256, 99);
    if (tint) for (size_t i = 0; i < t.size(); i += 4) {
        const double n = t[i] - kOcean[0];
        t[i] = u8c((*tint)[0] + n * 0.6); t[i + 1] = u8c((*tint)[1] + n * 0.6); t[i + 2] = u8c((*tint)[2] + n * 0.6);
    }
    return QImage(t.data(), 256, 256, 256 * 4, QImage::Format_RGBA8888).copy();
}
using Clock = std::chrono::steady_clock;
inline double msSince(Clock::time_point t0) { return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); }
}

Canvas::Canvas(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_pool = new QThreadPool(this);
    m_livePool = new QThreadPool(this);
    m_livePool->setMaxThreadCount(1);
    m_pool->setMaxThreadCount(1);
    m_settle.setSingleShot(true);
    m_settle.setInterval(220);
    // a repintura que vem de "a mão parou" (zoom, giro) chega com transição; a de edição, seca
    connect(&m_settle, &QTimer::timeout, this, [this]() { m_fadeNextBase = true; requestFull(); });
    m_cacheTimer.setSingleShot(true);
    m_cacheTimer.setInterval(140);
    connect(&m_cacheTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_tileTimer.setSingleShot(true);
    m_tileTimer.setInterval(0);
    connect(&m_tileTimer, &QTimer::timeout, this, &Canvas::prefetchTile);
    m_fadeTimer.setInterval(16);
    connect(&m_fadeTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_detailTimer.setSingleShot(true);
    m_detailTimer.setInterval(160);
    connect(&m_detailTimer, &QTimer::timeout, this, &Canvas::requestDetail);
    connect(this, &Canvas::viewChanged, this, [this]() { m_detailTimer.start(); });
    m_lastMove.start();
    m_strokeTick.setSingleShot(true);
    m_strokeTick.setInterval(0);
    connect(&m_strokeTick, &QTimer::timeout, this, [this]() {
        if (!m_stroke || !m_stroke->pending) return;
        paintBox(*m_stroke->pending, true);
        m_stroke->pending.reset();
        update();
    });
    const RGB paper = { 236, 228, 207 }, atlas = { 170, 198, 206 };
    m_oceanTile = makeTile(nullptr);
    m_paperTile = makeTile(&paper);
    m_atlasTile = makeTile(&atlas);
    // o fundo (o mar longe da costa) de cada vista de arte nova
    const RGB parch = { 232, 212, 172 }, chart = { 212, 222, 202 }, topo = { 134, 178, 212 }, aqua = { 246, 242, 232 }, blue = { 30, 64, 112 };
    m_artTiles.insert(QStringLiteral("parch"), makeTile(&parch));
    m_artTiles.insert(QStringLiteral("chart"), makeTile(&chart));
    m_artTiles.insert(QStringLiteral("topo"), makeTile(&topo));
    m_artTiles.insert(QStringLiteral("aqua"), makeTile(&aqua));
    m_artTiles.insert(QStringLiteral("blue"), makeTile(&blue));
}

Canvas::~Canvas()
{
    if (m_liveCancel) m_liveCancel->store(true);
    m_livePool->waitForDone();
    m_pool->waitForDone();
}

double Canvas::sq() const { View v; v.pitch = m_pitch; return cameraOf(v).sq; }

View Canvas::currentView(double step) const
{
    View v;
    v.ang = m_ang; v.pitch = m_pitch; v.step = step;
    v.style = styleOfMode(m_mode);
    if (v.style == Style::Rich && m_style == QLatin1String("mira")) v.style = Style::Mira;
    v.info = infoOn() && m_doc;
    return v;
}

// territórios pintados no mapa: a camada de informações em dia com o terreno.
// Refazer a camada troca o objeto que a pintura de fundo lê: espera ela antes.
const RealmPaint* Canvas::prepareRealms()
{
    if (!infoOn() || !m_doc) return nullptr;
    if (!m_doc->info || m_doc->infoVer != m_doc->ver) waitIdle();
    return &m_doc->ensureInfo();
}

void Canvas::setDoc(Doc* d, bool refit)
{
    CARTO_PROF("pôr o mapa na mesa");
    waitIdle();
    m_doc = d;
    m_world = d ? &d->world : nullptr;
    World* w = m_world;
    m_base.reset();
    m_present = QImage();
    m_clouds = QImage();
    sceneChanged();
    m_selArt.clear(); m_selName.clear();
    m_roadFrom.reset(); m_bridgeStart.reset();
    if (!w) { update(); return; }
    if (m_pitch < minPitch()) m_pitch = 90;   // mapa de imagem nasce (ou abre de um jeito antigo) visto de cima
    startClouds();
    if (refit) fit();
    paintPreview(3);
    requestFull();
}

void Canvas::layersReplaced()
{
    syncMoats();                    // desfazer de construção: o fosso volta junto
    sceneChanged();
    if (m_world) requestFull();
    update();
}

void Canvas::worldReplaced()
{
    CARTO_PROF("mundo trocado");
    if (!m_world) return;
    sceneChanged();
    startClouds();
    requestFull();
}

void Canvas::waitIdle()
{
    CARTO_PROF("esperar pintura de fundo");
    const bool wasPending = m_settle.isActive();
    m_settle.stop();
    // a pintura que estiver no meio fica velha com a edição: para agora (e volta depois, já com a edição)
    bool cancelled = false;
    if (m_cancel && m_jobs.load() > 0) { m_cancel->store(true); cancelled = true; }
    if (m_glCancel) m_glCancel->store(true);   // o preparo do OpenGL lê o mundo: fica pra depois da edição
    // a prévia do giro também lê o mundo: sem esperar por ela, trocar o mapa no meio do giro derrubava o app (03/12)
    if (m_liveBusy) {
        m_livePending = false;   // a entrega aqui embaixo não pode pedir outra
        ++m_liveGen;
        if (m_liveCancel) m_liveCancel->store(true);
        cancelled = true;
    }
    m_livePool->waitForDone();
    m_pool->waitForDone();
    if (cancelled || wasPending) m_settle.start();
    // a pintura que acabou de terminar ainda está na fila: entrega agora (senão ela chega depois e apaga a edição)
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
}

// ── pintura ──
void Canvas::paintPreview(int step)
{
    CARTO_PROF("prévia (síncrona)");
    if (!m_world) return;
    waitIdle();
    const auto t0 = Clock::now();
    const RealmPaint* realms = prepareRealms();
    auto r = std::make_shared<Render>(carto::render(*m_world, currentView(step), realms));
    m_timing = tr("prévia em %1 ms").arg(qRound(msSince(t0)));
    adoptBase(r);
}

void Canvas::requestFull()
{
    if (!m_world) return;
    m_settle.stop();
    dropDetail();
    // o giro acabou (ou a vista mudou de outro jeito): a pintura de prévia que estiver no meio fica velha
    m_liveSpin = false; m_livePending = false;
    ++m_liveGen;
    if (m_liveCancel) m_liveCancel->store(true);
    const RealmPaint* realms = prepareRealms();
    if (m_cancel) m_cancel->store(true);               // a anterior ficou velha
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    m_cancel = cancel;
    const int gen = ++m_gen;
    World* w = m_world;
    const View v = currentView(baseStep());
    QPointer<Canvas> self(this);
    m_jobs++;
    emit statusChanged();
    m_pool->start([self, gen, w, v, realms, cancel]() {
        const auto t0 = Clock::now();
        auto r = std::make_shared<Render>(carto::render(*w, v, realms, true, 0, cancel.get()));
        const double ms = msSince(t0);
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, gen, r, ms, cancel]() {
            if (!self) return;
            self->m_jobs--;
            if (gen == self->m_gen && !cancel->load()) {
                self->m_timing = tr("pintou em %1 ms").arg(qRound(ms));
                self->adoptBase(r);
            }
            emit self->statusChanged();
        }, Qt::QueuedConnection);
    });
}

void Canvas::adoptBase(std::shared_ptr<Render> r)
{
    CARTO_PROF("adotar pintura");
    if (m_base && r && (m_fadeNextBase || m_base->g.step != r->g.step || m_base->g.ang != r->g.ang || m_base->g.sq != r->g.sq)) m_fadeArm = true;
    m_fadeNextBase = false;
    m_base = std::move(r);
    m_liveTile.reset();   // a pintura nítida chegou: o último quadro do giro sai
    if (!m_base) return;
    const Geom& g = m_base->g;
    if (m_present.width() != g.W || m_present.height() != g.H)
        m_present = QImage(g.W, g.H, QImage::Format_ARGB32_Premultiplied);
    refreshLight();
    if (m_showClimate) refreshClimate();
    m_detailTimer.start();
    update();
    // OpenGL ligado: a malha e a textura ficam prontas antes do próximo giro (pincelando, não)
    if (GlSpin::enabled() && m_tool != Tool::Brush) QTimer::singleShot(0, this, [this]() { ensureGlTerrain(); });
}

quint64 Canvas::glKey() const
{
    const View v = currentView(1);
    return qHashMulti(0, quintptr(m_world), m_doc ? m_doc->ver : 0, m_sceneRev, int(v.style), v.info, qRound(m_litHour * 4));
}

void Canvas::ensureGlTerrain()
{
    if (!GlSpin::enabled() || !m_world || m_world->backdrop || m_glBusy) return;
    const quint64 key = glKey();
    if (m_glTerrain && m_glTerrain->key == key) return;
    GlSpin* gl = GlSpin::get();
    if (!gl) return;
    m_glBusy = true;
    const RealmPaint* realms = prepareRealms();
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    m_glCancel = cancel;
    const View v = currentView(1);
    World* w = m_world;
    const std::vector<float> lut = m_lut;
    const int maxTex = gl->maxTexture();
    QPointer<Canvas> self(this);
    m_pool->start([self, w, v, realms, lut, key, maxTex, cancel]() {
        auto t = prepareGlTerrain(*w, v.style, v.info, realms, lut, key, maxTex, cancel.get());
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, t, cancel]() {
            if (!self) return;
            self->m_glBusy = false;
            if (!t || cancel->load()) return;
            self->m_glTerrain = t;
            // já manda pra placa (sem o tranco do primeiro quadro do giro)
            if (GlSpin* gl = GlSpin::get()) gl->upload(*t);
        }, Qt::QueuedConnection);
    });
}

bool Canvas::requestLiveGl()
{
    CARTO_PROF("giro na placa");
    ensureGlTerrain();
    if (!m_glTerrain || m_glTerrain->key != glKey()) return false;   // ainda preparando: o giro de sempre
    GlSpin* gl = GlSpin::get();
    if (!gl) return false;
    if (gl->uploadedKey() != m_glTerrain->key && !gl->upload(*m_glTerrain)) return false;
    // o pedaço da tela, com ~1 px da vista por px da tela (a placa não precisa de orçamento)
    const double k = m_zoom * devicePixelRatioF();
    const double s = std::max(1.0 / std::max(k, 1e-3), 1.0 / 3.0);
    View v = currentView(1);
    v.step = s;
    const Geom g = viewGeom(*m_world, v);
    double u0 = 1e18, v0 = 1e18, u1 = -1e18, v1 = -1e18;
    for (const QPointF c : { QPointF(0, 0), QPointF(width(), 0), QPointF(0, height()), QPointF(width(), height()) }) {
        const QPointF pl = screenToPlane(c);
        const double u = pl.x() / s + g.cu, vv = pl.y() / s + g.cv;
        u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, vv); v1 = std::max(v1, vv);
    }
    const int mx = 16;
    const QRect r = QRect(QPoint(int(std::floor(u0)) - mx, int(std::floor(v0)) - mx),
                          QPoint(int(std::ceil(u1)) + mx, int(std::ceil(v1 + g.extF)) + mx)).intersected(QRect(0, 0, g.W, g.H));
    if (r.isEmpty()) return false;
    Geom G = g;
    G.W = r.width(); G.H = r.height();
    G.cu -= r.left(); G.cv -= r.top();
    const double liftK = cameraOf(v).liftK;
    auto L = std::make_shared<LiveTile>();
    QImage img;
    {
        CARTO_PROF("placa: desenhar e ler de volta");
        if (!gl->render(G, liftK, m_glTerrain->s0, m_glTerrain->cu0, m_glTerrain->cv0, m_glTerrain->ccx, m_glTerrain->ccy, img)) return false;
    }
    {
        CARTO_PROF("placa: converter a imagem");
        L->img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    {
        CARTO_PROF("placa: chão dos sprites");
        fastAux(*m_glTerrain, G, liftK, L->aux);
    }
    L->g = G;
    L->r = QRect(0, 0, G.W, G.H);
    L->ang = m_ang; L->pitch = m_pitch; L->zoom = m_zoom; L->panX = m_panX; L->panY = m_panY;
    // um pedaço do processador ainda no forno chegaria depois e passaria por cima: fica velho
    ++m_liveGen;
    if (m_liveCancel) m_liveCancel->store(true);
    m_liveSpin = true;
    m_liveTile = L;
    m_liveStep = G.step;
    update();
    return true;
}

void Canvas::requestLive()
{
    if (!m_world || m_world->backdrop) return;
    if (GlSpin::enabled() && requestLiveGl()) return;   // a placa desenhou o pedaço (senão, o de sempre)
    m_liveSpin = true;
    if (m_liveBusy) { m_livePending = true; return; }   // a que está pintando acaba e já sai a próxima, no ângulo da hora
    m_liveBusy = true; m_livePending = false;
    // só o pedaço da tela, no passo que cabe no orçamento de pixels (de perto fica nítido; de longe, o mapa todo)
    const double dpr = devicePixelRatioF(), sqv = sq();
    const double areaW = (width() / m_zoom) * (height() / (m_zoom * sqv));     // px do mundo na tela (aprox.)
    double s = std::sqrt(areaW * 1.4 / std::max(1e5, m_liveBudget));
    s = std::max({ s, 1.0 / std::min(3.0, std::ceil(m_zoom * dpr - 0.2)), 0.34 });
    View v = currentView(1);
    v.step = s;
    const Geom g = viewGeom(*m_world, v);
    double u0 = 1e18, v0 = 1e18, u1 = -1e18, v1 = -1e18;
    for (const QPointF c : { QPointF(0, 0), QPointF(width(), 0), QPointF(0, height()), QPointF(width(), height()) }) {
        const QPointF pl = screenToPlane(c);
        const double u = pl.x() / s + g.cu, vv = pl.y() / s + g.cv;
        u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, vv); v1 = std::max(v1, vv);
    }
    const int mx = 16;
    const QRect r = QRect(QPoint(int(std::floor(u0)) - mx, int(std::floor(v0)) - mx),
                          QPoint(int(std::ceil(u1)) + mx, int(std::ceil(v1 + g.extF)) + mx)).intersected(QRect(0, 0, g.W, g.H));
    if (r.isEmpty()) { m_liveBusy = false; return; }
    const RealmPaint* realms = prepareRealms();
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    m_liveCancel = cancel;
    const int gen = m_liveGen;
    World* w = m_world;
    QPointer<Canvas> self(this);
    const int threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 1);
    const std::vector<float> lut = m_lut;
    auto L = std::make_shared<LiveTile>();
    L->g = g; L->r = r; L->ang = m_ang; L->pitch = m_pitch; L->zoom = m_zoom; L->panX = m_panX; L->panY = m_panY;
    m_livePool->start([self, gen, w, L, realms, cancel, threads, lut]() {
        const auto t0 = Clock::now();
        const QRect r = L->r;
        L->data.assign(static_cast<size_t>(r.width()) * r.height() * 4, 0);
        L->aux.resize(static_cast<size_t>(r.width()) * r.height());
        paintTile(*w, L->g, L->data.data(), &L->aux, r.left(), r.top(), r.left() + r.width(), r.top() + r.height(), realms, threads, cancel.get());
        if (!cancel->load()) {
            // o pedaço vira um mapa pequeno: origem e tamanho dele, e a linha de origem do relevo na conta dele
            for (int16_t& d : L->aux.depth) if (d >= 0) d = static_cast<int16_t>(d - r.top());
            L->g.W = r.width(); L->g.H = r.height();
            L->g.cu -= r.left(); L->g.cv -= r.top();
            L->r = QRect(0, 0, r.width(), r.height());
            Canvas::litImage(*L, lut);
        }
        const double ms = msSince(t0);
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, gen, L, ms, cancel]() {
            if (!self) return;
            self->m_liveBusy = false;
            if (gen == self->m_liveGen && !cancel->load() && self->m_liveSpin) {
                self->m_liveTile = L;
                self->m_liveMsSum += ms; self->m_liveN++;
                self->m_liveStep = L->g.step;
                // o orçamento se ajusta pra o giro caber em ~30 ms nesse computador
                self->m_liveBudget = std::clamp(self->m_liveBudget * std::clamp(30.0 / std::max(1.0, ms), 0.7, 1.3), 1.5e5, 4e6);
                self->update();
            }
            if (self->m_livePending && self->m_liveSpin) self->requestLive();
        }, Qt::QueuedConnection);
    });
}

void Canvas::dropDetail()
{
    if (m_detailCancel) m_detailCancel->store(true);
    ++m_detailGen;
    if (m_detail) { m_detail.reset(); update(); }
}

void Canvas::requestDetail()
{
    if (!m_world || !m_base || m_world->backdrop || m_showClimate || !baseMatches()) { dropDetail(); return; }
    const double k = m_zoom * devicePixelRatioF();   // px da tela por px do mundo
    // qualidade do terreno: Baixa fica no passo cheio (sem o refinado de perto), Média refina até 2×,
    // Alta até 4× (o de sempre), Ultra até 4× e já a partir de mais longe, com mais folga de tela
    const int q = m_opts.terrainQ;
    const double maxDiv = q <= 0 ? 1.0 : q == 1 ? 2.0 : 4.0, minDiv = q <= 0 ? 1.0 : 2.0;
    const double roomK = q >= 3 ? 5.0 : 3.2;
    if (k < (q >= 3 ? 1.0 : 1.5)) { dropDetail(); return; }
    // do passo mais fino ao mais grosso: o primeiro cujo pedaço cabe (de muito perto, a folga do relevo que sobe
    // da beira cresce e o mais fino estourava o limite, e o detalhe sumia de vez: litoral em escadinha no zoom máximo)
    const double screenPx = double(width()) * height() * devicePixelRatioF() * devicePixelRatioF();
    double ds = 0;
    Geom g;
    QRect r;
    for (double div = std::max(minDiv, std::min(maxDiv, std::ceil(k - 0.2))); div >= minDiv; div -= 1) {
        const double tryDs = 1.0 / div;
        View v = currentView(1);
        v.step = tryDs;
        const Geom tg = viewGeom(*m_world, v);
        double u0 = 1e18, v0 = 1e18, u1 = -1e18, v1 = -1e18;
        for (const QPointF c : { QPointF(0, 0), QPointF(width(), 0), QPointF(0, height()), QPointF(width(), height()) }) {
            const QPointF pl = screenToPlane(c);
            const double u = pl.x() / tryDs + tg.cu, vv = pl.y() / tryDs + tg.cv;
            u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, vv); v1 = std::max(v1, vv);
        }
        const int mx = 24;
        const QRect tr = QRect(QPoint(int(std::floor(u0)) - mx, int(std::floor(v0)) - mx),
                               QPoint(int(std::ceil(u1)) + mx, int(std::ceil(v1 + tg.extF)) + mx)).intersected(QRect(0, 0, tg.W, tg.H));
        if (tr.isEmpty()) continue;
        if (double(tr.width()) * tr.height() <= screenPx * roomK || div <= minDiv) { ds = tryDs; g = tg; r = tr; break; }
    }
    if (ds <= 0 || r.isEmpty() || double(r.width()) * r.height() > screenPx * 5) { dropDetail(); return; }
    if (m_detail && m_detail->g.step == g.step && m_detail->g.ang == g.ang && m_detail->g.sq == g.sq && m_detail->r.contains(r)) return;
    const RealmPaint* realms = prepareRealms();
    if (m_detailCancel) m_detailCancel->store(true);
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    m_detailCancel = cancel;
    const int gen = ++m_detailGen;
    World* w = m_world;
    QPointer<Canvas> self(this);
    m_jobs++;
    emit statusChanged();
    const std::vector<float> lut = m_lut;
    const int threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 1);   // um núcleo fica pra interface
    m_pool->start([self, gen, w, g, r, realms, cancel, lut, threads]() {
        auto d = std::make_shared<Detail>();
        d->g = g; d->r = r;
        d->data.assign(static_cast<size_t>(r.width()) * r.height() * 4, 0);
        d->aux.resize(static_cast<size_t>(r.width()) * r.height());
        paintTile(*w, g, d->data.data(), &d->aux, r.left(), r.top(), r.left() + r.width(), r.top() + r.height(), realms, threads, cancel.get());
        if (cancel->load()) {
            if (!self) return;
            QMetaObject::invokeMethod(self, [self]() { if (self) { self->m_jobs--; emit self->statusChanged(); } }, Qt::QueuedConnection);
            return;
        }
        Canvas::litImage(*d, lut);   // a luz da hora e a imagem pronta pra desenhar, aqui mesmo (fora da interface)
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, gen, d, cancel, lut]() {
            if (!self) return;
            self->m_jobs--;
            if (gen == self->m_detailGen && !cancel->load() && self->baseMatches()) {
                self->m_detail = d;
                if (lut != self->m_lut) self->presentDetail();   // a hora mudou no meio: relumina
                self->update();
            }
            emit self->statusChanged();
        }, Qt::QueuedConnection);
    });
}

void Canvas::litImage(Detail& d, const std::vector<float>& lut)
{
    const int W = d.r.width(), H = d.r.height();
    const uint8_t* src = d.data.data();
    std::vector<uint8_t> lit;
    if (!lut.empty() && !d.aux.nrm.empty()) {
        lit.assign(d.data.size(), 0);
        relight(d.data.data(), d.aux.nrm.data(), d.aux.depth.data(), lit.data(), W, 0, 0, W, H, lut);
        src = lit.data();
    }
    d.img = QImage(src, W, H, W * 4, QImage::Format_RGBA8888).convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

void Canvas::presentDetail()
{
    if (m_detail) litImage(*m_detail, m_lut);
}

void Canvas::refreshLight()
{
    if (!m_base) return;
    m_lut = (m_world && m_world->backdrop) ? std::vector<float>() : sunLUT(m_hour, currentView(1).style);   // a imagem não tem relevo pra luz do sol
    m_litHour = m_hour;
    presentRect(0, 0, m_base->g.W, m_base->g.H);
    presentDetail();
}

void Canvas::presentRect(int x0, int y0, int x1, int y1)
{
    CARTO_PROF("luz da hora (relight)");
    if (!m_base || x1 <= x0 || y1 <= y0) return;
    const Geom& g = m_base->g;
    const uint8_t* src = m_base->data.data();
    if (!m_lut.empty() && !m_base->aux.nrm.empty()) {
        if (m_lit.size() != m_base->data.size()) m_lit.assign(m_base->data.size(), 0);
        relight(m_base->data.data(), m_base->aux.nrm.data(), m_base->aux.depth.data(), m_lit.data(), g.W, x0, y0, x1, y1, m_lut);
        src = m_lit.data();
    }
    const QImage wrap(src, g.W, g.H, g.W * 4, QImage::Format_RGBA8888);
    ++m_presentRev;
    QPainter p(&m_present);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    const QRect rc(x0, y0, x1 - x0, y1 - y0);
    p.drawImage(rc, wrap, rc);
}

void Canvas::refreshClimate()
{
    CARTO_PROF("camada de clima");
    if (!m_base || !m_world) return;
    const Geom& g = m_base->g;
    std::vector<uint8_t> raw(static_cast<size_t>(g.W) * g.H * 4, 0);
    paintClimate(*m_world, g, raw.data(), 0, 0, g.W, g.H);
    m_climate = QImage(raw.data(), g.W, g.H, g.W * 4, QImage::Format_RGBA8888).copy();
}

void Canvas::paintBox(const std::array<int, 4>& box, bool live)
{
    CARTO_PROF("repintar pedaço");
    if (!m_base || !m_world) return;
    const Geom& g = m_base->g;
    const auto v = dirtyToView(g, { double(box[0]), double(box[1]), double(box[2]), double(box[3]) }, live);
    if (v[2] <= v[0] || v[3] <= v[1]) return;
    paintBands(*m_world, g, m_base->data.data(), v[0], v[1], v[2], v[3], &m_base->aux, g.info && m_doc ? m_doc->info.get() : nullptr);
    presentRect(v[0], v[1], v[2], v[3]);
    dropDetail();          // o detalhe de perto ficou velho com a edição: volta quando a mão parar
    m_detailTimer.start();
    if (m_showClimate && !m_climate.isNull())   // a camada de clima é barata: refaz só o pedaço, direto na imagem
        paintClimate(*m_world, g, m_climate.bits(), v[0], v[1], v[2], v[3]);
}

void Canvas::repaintBox(const std::array<int, 4>& box)
{
    waitIdle();
    paintBox(box, false);
    update();
}

// ── vista ──
// o zoom e o deslocamento de "caber tudo" (sem aplicar)
void Canvas::fitTarget(double& z, double& px, double& py) const
{
    const double s = sq();
    double x0 = 1e18, x1 = -1e18, y0 = 1e18, y1 = -1e18;
    const double cs[4][2] = { { 0, 0 }, { double(m_world->W), 0 }, { 0, double(m_world->H) }, { double(m_world->W), double(m_world->H) } };
    for (const auto& c : cs) {
        const auto p = worldToPlane(*m_world, m_ang, c[0], c[1]);
        x0 = std::min(x0, p[0]); x1 = std::max(x1, p[0]); y0 = std::min(y0, p[1]); y1 = std::max(y1, p[1]);
    }
    const double bw = x1 - x0, bh = (y1 - y0) * s;
    // a janela do Mapa guarda 150 px pros botões (70 em cima). Numa tela baixa (o minimapa do Criador) isso dava
    // altura zero ou negativa: zoom 0 e o app caía ao redimensionar (crash do Pe, 01/12). Abaixo de 375 px a
    // folga encolhe na mesma proporção; acima, fica como sempre foi
    const double H = height(), ah = std::max({ H * 0.6, H - 150.0, 1.0 }), top = (H - ah) * (70.0 / 150.0);
    z = std::max(1e-6, std::min(width() / (bw * 1.06), ah / (bh * 1.1)));
    px = width() / 2.0 - z * (x0 + x1) / 2;
    py = top + ah / 2.0 - z * s * (y0 + y1) / 2;
}

void Canvas::fit()
{
    if (!m_world || width() < 10) return;
    if (m_flyTimer) m_flyTimer->stop();
    fitTarget(m_fitZoom, m_panX, m_panY);
    m_zoom = m_fitZoom;
    update();
    emit viewChanged();
}

void Canvas::zoomBy(double f, QPointF at)
{
    if (at.x() < 0) at = QPointF(width() / 2.0, height() / 2.0);
    const double nz = std::max(m_fitZoom * m_opts.minZoomFit, std::min(std::max(m_fitZoom * 14, 7.0), m_zoom * f));
    m_panX = at.x() - (at.x() - m_panX) * (nz / m_zoom);
    m_panY = at.y() - (at.y() - m_panY) * (nz / m_zoom);
    m_zoom = nz;
    m_lastMove.restart();
    if (m_base && m_base->g.step != baseStep()) m_settle.start();   // chegou perto (ou longe): outro nível de detalhe
    update();
    emit viewChanged();
}

QPointF Canvas::screenToPlane(QPointF s) const { return QPointF((s.x() - m_panX) / m_zoom, (s.y() - m_panY) / m_zoom / sq()); }
std::array<double, 2> Canvas::screenToWorld(QPointF s) const
{
    const QPointF p = screenToPlane(s);
    return planeToWorld(*m_world, m_ang, p.x(), p.y());
}

void Canvas::setView(double ang, double pitch, bool quick)
{
    if (!m_world) return;
    const QPointF c(width() / 2.0, height() / 2.0);
    const auto q = screenToWorld(c);
    m_ang = ang;
    m_pitch = std::round(std::max(minPitch(), std::min(90.0, pitch)));
    const auto n = worldToPlane(*m_world, m_ang, q[0], q[1]);
    m_panX = c.x() - m_zoom * n[0];
    m_panY = c.y() - m_zoom * n[1] * sq();
    m_lastMove.restart();
    if (quick) {
        // a imagem que existe gira e achata na hora; a nítida vem quando a mão para.
        // Giro em 3D: enquanto isso, o relevo de verdade em resolução menor (ver requestLive)
        m_settle.start();
        if (!m_opts.spinLight) requestLive();
        update();
    } else requestFull();
    emit viewChanged();
}

void Canvas::setMode(const QString& mode)
{
    if (m_mode == mode) return;
    m_mode = mode;
    if (m_base) requestFull();
    update();
    emit viewChanged();
}
void Canvas::setTerrainStyle(const QString& style)
{
    // só sobrou o visual de hoje: o "mira" (saiu em 26/11/2026) de mapa antigo vira "rich"
    Q_UNUSED(style);
    const QString s = QStringLiteral("rich");
    if (m_style == s) return;
    m_style = s;
    if (m_base) requestFull();
    emit viewChanged();
}
void Canvas::setHour(double h, bool force)
{
    m_hour = std::fmod(std::fmod(h, 24.0) + 24, 24.0);
    // o sol anda devagar: reacende o relevo a cada ~5 min do dia (ou na hora, se pedir)
    if (force || std::fabs(m_hour - m_litHour) > 0.08) refreshLight();
    update();
    emit hourChanged(m_hour);
}
void Canvas::setShowClimate(bool on)
{
    m_showClimate = on;
    if (on) refreshClimate();
    update();
}
void Canvas::setTool(Tool t)
{
    if (t != m_tool) {
        if (t != Tool::Build) { m_selArt.clear(); m_bridgeStart.reset(); m_roadFrom.reset(); }
        if (t != Tool::Names) m_selName.clear();
        m_toolMsg.clear();
        m_trail.clear();
    }
    m_tool = t;
    setCursor(t == Tool::Pan ? Qt::OpenHandCursor : t == Tool::Explore ? Qt::ArrowCursor : Qt::CrossCursor);
    update();
}

// ── desenho na tela ──
// Trocar de nível de detalhe (o terreno repintado no zoom novo, os sprites refeitos
// quando a mão para) era um salto seco na tela. Agora o quadro pinta numa imagem e,
// na troca, o quadro de antes fica por cima e se desfaz em kFadeMs: como a tela está
// parada nessa hora, os dois batem pixel a pixel. Mexeu no meio, a transição some.
void Canvas::paintEvent(QPaintEvent*)
{
    constexpr int kFadeMs = 260;
    const qreal dpr = devicePixelRatioF();
    const QSize px(qCeil(width() * dpr), qCeil(height() * dpr));
    std::swap(m_frame, m_prevFrame);
    if (m_frame.size() != px) {
        m_frame = QImage(px, QImage::Format_ARGB32_Premultiplied);
        m_frame.setDevicePixelRatio(dpr);
    }
    {
        QPainter fp(&m_frame);
        paintMap(fp, size(), false);
    }
    const std::array<double, 5> view{ m_panX, m_panY, m_zoom, m_ang, sq() };
    auto fadeAlpha = [this]() {
        const double t = std::min(1.0, m_fadeClock.elapsed() / double(kFadeMs));
        return 1 - t * t * (3 - 2 * t);
    };
    if (m_fading && view != m_fadeView) { m_fading = false; m_fadeFrom = QImage(); }
    if (m_fadeArm && m_prevFrame.size() == px) {
        // o que estava na tela: o quadro anterior, com a transição que ainda corria por cima
        QImage from = m_prevFrame;
        if (m_fading && !m_fadeFrom.isNull()) {
            QPainter bp(&from);
            bp.setOpacity(fadeAlpha());
            bp.drawImage(QPointF(0, 0), m_fadeFrom);
        }
        m_fadeFrom = from;
        m_fadeView = view;
        m_fadeClock.start();
        m_fading = true;
    }
    m_fadeArm = false;
    QPainter p(this);
    p.drawImage(QPointF(0, 0), m_frame);
    if (m_fading) {
        const double a = fadeAlpha();
        if (a <= 0) { m_fading = false; m_fadeFrom = QImage(); m_tileTimer.start(); }
        else { p.setOpacity(a); p.drawImage(QPointF(0, 0), m_fadeFrom); p.setOpacity(1); }
    }
    if (m_fading) { if (!m_fadeTimer.isActive()) m_fadeTimer.start(); }
    else m_fadeTimer.stop();
    if (afterPaint) afterPaint();
}

// a vista atual numa imagem, sem os botões (pro livro): scale = 2 ou 3 sai nítido
// nos traços, letras e sprites; o relevo é esticado (o pintor vai até 1 px do mundo)
QImage Canvas::exportImage(double scale, const std::function<void(QPainter&)>& extra, const std::vector<QRectF>& avoid)
{
    m_avoid = avoid;
    waitIdle();
    // terreno em Baixa ou Média na tela: o PNG (pro livro) pinta na Alta, e a tela volta como estava
    const bool coarse = m_opts.terrainQ < 2 && m_world && !m_world->backdrop && m_base && baseMatches();
    std::shared_ptr<Render> keepBase;
    QImage keepPresent;
    if (coarse) {
        keepBase = m_base;
        keepPresent = m_present;
        m_base = std::make_shared<Render>(carto::render(*m_world, currentView(lodStep()), prepareRealms()));
        m_present = QImage(m_base->g.W, m_base->g.H, QImage::Format_ARGB32_Premultiplied);
        refreshLight();
    }
    QImage img(qRound(width() * scale), qRound(height() * scale), QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(scale);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    paintMap(p, size(), true);
    m_avoid.clear();
    if (extra) extra(p);
    p.end();
    if (coarse) {
        m_base = keepBase;
        m_present = keepPresent;
    }
    return img;
}

void Canvas::paintMap(QPainter& p, QSize sz, bool exporting)
{
    CARTO_PROF("desenhar a mesa");
    const bool atlas = m_mode == QLatin1String("atlas"), ink = isArtMode(m_mode);   // ink: Tinta e as outras vistas de arte (sem nuvem, sem hora)
    QBrush sea(atlas ? m_atlasTile : m_mode == QLatin1String("ink") ? m_paperTile : m_artTiles.value(m_mode, m_oceanTile));
    QTransform seaT; seaT.translate(m_panX, m_panY); seaT.scale(m_zoom, m_zoom);
    sea.setTransform(seaT);
    if (m_world && m_world->backdrop) {
        // mapa de imagem: em volta dela, a cor da borda da própria imagem (o mar desenhado nela continua mesa afora)
        const auto& e = m_world->backdrop->edge;
        p.fillRect(QRect(QPoint(0, 0), sz), QColor(e[0], e[1], e[2]));
    } else p.fillRect(QRect(QPoint(0, 0), sz), sea);
    if (!m_base) return;
    if (ink && m_doc) {
        // linhas de rumo, ondinhas e monstro da Carta; grade da Planta: por baixo do terreno, aparece só no mar
        SceneState su = sceneState();
        su.vw = sz.width(); su.vh = sz.height();
        m_scene.drawUnder(p, su);
    }
    const Geom& g = m_base->g;
    const bool live = liveOn() && !exporting;
    const bool matches = baseMatches() || live;
    if (live) {
        // girando em 3D: só o pedaço da tela, pintado na vista dele (a pintura inteira é de outro ângulo)
        const LiveTile& L = *m_liveTile;
        const double s = L.g.step;
        const double zz = m_liveSpin ? L.zoom : m_zoom, px = m_liveSpin ? L.panX : m_panX, py = m_liveSpin ? L.panY : m_panY;
        const QTransform t = QTransform::fromScale(s, s) * QTransform::fromTranslate(-L.g.cu * s, -L.g.cv * s)
                           * QTransform::fromScale(zz, zz * L.g.sq) * QTransform::fromTranslate(px, py);
        p.save();
        p.setTransform(t, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(QPointF(0, 0), L.img);
        p.restore();
    } else {
    p.save();
    p.setTransform(baseTransform(), true);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    // minimapa: a pintura vem bem maior que a tela; encolhida por média de área (guardada) fica nítida sem granulado
    bool mipped = false;
    if (!exporting && m_opts.lodBias > 1 && m_base->g.ang == m_ang && !m_present.isNull()) {
        const double dpr = devicePixelRatioF(), s = m_base->g.step;
        const double sx = m_zoom * s * dpr, sy = m_zoom * sq() * s * dpr;
        if (sx < 0.85 && sy > 0) {
            const int mw = std::max(1, int(std::ceil(m_present.width() * sx))), mh = std::max(1, int(std::ceil(m_present.height() * sy)));
            const bool fresh = m_mipRev == m_presentRev && m_mip.width() == mw && m_mip.height() == mh;
            if (!fresh && m_lastMove.elapsed() >= 130) {
                m_mip = m_present.scaled(mw, mh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                m_mipRev = m_presentRev;
            }
            if (m_mipRev == m_presentRev && m_mip.width() == mw && m_mip.height() == mh) {
                p.save();
                p.scale(double(m_present.width()) / mw, double(m_present.height()) / mh);
                p.drawImage(QPointF(0, 0), m_mip);
                p.restore();
                mipped = true;
            } else if (!m_mipPoke) {   // parou de mexer: volta nítido
                m_mipPoke = true;
                QTimer::singleShot(150, this, [this]() { m_mipPoke = false; update(); });
            }
        }
    }
    if (!mipped) p.drawImage(QPointF(0, 0), m_present);
    if (m_showClimate && !m_climate.isNull()) p.drawImage(QPointF(0, 0), m_climate);
    p.restore();
    }
    // o detalhe de perto por cima (mesma conta da pintura inteira, com o passo dele e a origem do azulejo)
    if (!live && m_detail && !m_detail->img.isNull() && matches && m_detail->g.ang == m_ang && m_detail->g.sq == sq()) {
        const Geom& dg = m_detail->g;
        const double s = dg.step;
        const QTransform t = QTransform::fromTranslate(m_detail->r.left(), m_detail->r.top()) * QTransform::fromScale(s, s)
                           * QTransform::fromTranslate(-dg.cu * s, -dg.cv * s) * QTransform().rotateRadians(m_ang - dg.ang)
                           * QTransform::fromScale(m_zoom, m_zoom * sq()) * QTransform::fromTranslate(m_panX, m_panY);
        p.save();
        p.setTransform(t, true);
        // o detalhe já vem perto de 1 px por px da tela: em movimento, sem suavizar (bem mais barato e quase igual)
        p.setRenderHint(QPainter::SmoothPixmapTransform, exporting || m_lastMove.elapsed() >= 130);
        p.drawImage(QPointF(0, 0), m_detail->img);
        p.restore();
    }

    // cena: plantações e estradas no chão, depois o que fica de pé
    SceneState st = sceneState();
    st.vw = sz.width(); st.vh = sz.height();
    st.quick = !exporting && m_lastMove.elapsed() < 130;
    if (exporting) {
        st.namesTool = false; st.selName.clear(); st.avoid = m_avoid;
        if (st.info()) { m_scene.drawFields(p, st); m_scene.drawRoads(p, st); }
        if (!m_showClimate) m_scene.drawSprites(p, st);
    } else if (live) {
        // girando em 3D: os azulejos guardados são de outro ângulo; o chão e o que fica de pé vão numa
        // camada do tamanho da tela (imagem: as plantas entram pelo caminho rápido, direto nos pixels)
        const double dpr = devicePixelRatioF() * spriteScale();
        const QSize px(qRound(sz.width() * dpr), qRound(sz.height() * dpr));
        if (m_spinLayer.size() != px) m_spinLayer = QImage(px, QImage::Format_ARGB32_Premultiplied);
        m_spinLayer.setDevicePixelRatio(dpr);
        m_spinLayer.fill(Qt::transparent);
        {
            QPainter q(&m_spinLayer);
            q.setRenderHint(QPainter::Antialiasing);
            SceneState ss = st;
            ss.spin = true;
            ss.aliased = m_opts.spriteQ <= 0;
            if (ss.info()) { m_scene.drawFields(q, ss); m_scene.drawRoads(q, ss); }
            if (!m_showClimate) m_scene.drawSprites(q, ss);
        }
        p.drawImage(QRectF(QPointF(0, 0), QSizeF(sz)), m_spinLayer);   // destino explícito: a camada pode ter menos pixels que a tela
    } else drawGroundLayer(p, st, sz);
    // girando ou inclinando, a pintura ainda é da vista anterior: o que pisa no chão espera ela chegar
    const bool steady = matches || exporting;

    // nuvens: moram no mundo; giram com a mesa e a câmera achata
    const double cop = (m_showClimate || atlas || ink) ? 0
        : std::max(0.0, std::min(1.0, (1.4 - m_zoom / m_fitZoom) / 0.7)) * (m_tool == Tool::Brush && !exporting ? 0.35 : 1);
    if (cop > 0.01 && !m_clouds.isNull() && m_world) {
        p.save();
        p.translate(m_panX, m_panY);
        p.scale(m_zoom, m_zoom);
        p.scale(1, sq());
        p.rotate(m_ang * 180 / M_PI);
        p.translate(-m_world->W / 2.0, -m_world->H / 2.0);
        p.setOpacity(cop);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(QRectF(-m_cloudPad, -m_cloudPad, m_clouds.width() * m_cloudDs, m_clouds.height() * m_cloudDs), m_clouds);
        p.restore();
    }

    // céu da hora: multiplica a cor, acende o lado do sol e escurece os cantos de noite
    if (!atlas && !ink && !m_showClimate) {
        const TimeOfDay T = timeOfDay(m_hour);
        const QRectF R(QPointF(0, 0), QSizeF(sz));
        p.save();
        if (T.mul[0] < 254.5 || T.mul[1] < 254.5 || T.mul[2] < 254.5) {
            p.setCompositionMode(QPainter::CompositionMode_Multiply);
            p.fillRect(R, QColor(qRound(T.mul[0]), qRound(T.mul[1]), qRound(T.mul[2])));
        }
        if (T.warm[3] > 0.004) {
            const double sx = T.sun.L[0] >= 0 ? R.width() : 0;
            QLinearGradient gr(QPointF(sx, R.height() * 0.35), QPointF(R.width() - sx, R.height() * 0.65));
            gr.setColorAt(0, QColor(qRound(T.warm[0]), qRound(T.warm[1]), qRound(T.warm[2]), qRound(T.warm[3] * 255)));
            gr.setColorAt(0.75, QColor(qRound(T.warm[0]), qRound(T.warm[1]), qRound(T.warm[2]), 0));
            p.setCompositionMode(QPainter::CompositionMode_Screen);
            p.fillRect(R, gr);
        }
        if (T.night > 0.01) {
            QRadialGradient vg(R.center(), std::hypot(R.width(), R.height()) * 0.6, R.center());
            const double r0 = std::min(R.width(), R.height()) * 0.35 / (std::hypot(R.width(), R.height()) * 0.6);
            vg.setColorAt(0, Qt::white);
            vg.setColorAt(r0, Qt::white);
            vg.setColorAt(1, QColor(qRound(255 - 110 * T.night), qRound(255 - 100 * T.night), qRound(255 - 70 * T.night)));
            p.setCompositionMode(QPainter::CompositionMode_Multiply);
            p.fillRect(R, vg);
        }
        p.restore();
        if (T.night > 0.01 && steady) m_scene.drawLights(p, st, T.night);   // janelas, tochas e faróis acesos
    }

    if (ink && steady) m_scene.drawOver(p, st);   // rosas dos ventos da Carta, borda gasta do papel

    // nomes por cima de tudo (legíveis até de noite), até do contorno do Explorar
    if (st.info() && steady) {
        drawTint(p, exporting);   // pintado por dado da ficha: por cima do chão, embaixo dos nomes
        if (!exporting && m_tool == Tool::Explore) drawExploreOutlines(p, st);
        m_scene.drawLabels(p, st);
        if (m_scene.labelsPending()) m_cacheTimer.start();   // nome com carimbo emprestado: o certo vem quando a mão parar
    }

    // ferramentas
    if (exporting) return;
    p.setRenderHint(QPainter::Antialiasing);
    // moldura: o retângulo do mundo no nível do mar (gira e inclina com a mesa; o relevo sobe por cima dela)
    if (m_opts.frame && m_world) {
        QTransform t;
        t.translate(m_panX, m_panY);
        t.scale(m_zoom, m_zoom * sq());
        t.rotate(m_ang * 180 / M_PI);
        t.translate(-m_world->W / 2.0, -m_world->H / 2.0);
        const double W = m_world->W, H = m_world->H;
        const QPolygonF box = t.map(QPolygonF(QRectF(0, 0, W, H)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 110), 3.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolygon(box);
        QPen dash(QColor(244, 236, 214, 235), 1.5, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
        dash.setDashPattern({ 6, 4 });
        p.setPen(dash);
        p.drawPolygon(box);
        // cantos marcados (dá pra achar a borda mesmo com o tracejado longe)
        const double c = std::min(W, H) * 0.04;
        const QPointF corners[4][3] = { { { 0, c }, { 0, 0 }, { c, 0 } }, { { W - c, 0 }, { W, 0 }, { W, c } },
                                        { { W, H - c }, { W, H }, { W - c, H } }, { { c, H }, { 0, H }, { 0, H - c } } };
        for (const auto& k : corners) {
            QPolygonF l; for (const QPointF& q : k) l << t.map(q);
            p.setPen(QPen(QColor(0, 0, 0, 120), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); p.drawPolyline(l);
            p.setPen(QPen(QColor(244, 236, 214), 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); p.drawPolyline(l);
        }
    }
    if (steady) drawToolOverlay(p, st);
    if (steady && m_tool == Tool::Explore) drawExplore(p, st);
    if (m_tool == Tool::Ruler) drawRuler(p, st);
    if (m_drag == Drag::Area) {
        const QRectF r = m_sel.normalized();
        p.fillRect(r, QColor(185, 164, 240, 30));
        QPen pen(QColor(185, 164, 240, 230), 1.5, Qt::DashLine);
        p.setPen(pen);
        p.drawRect(r.adjusted(0.5, 0.5, 0, 0));
    }
    if (m_tool == Tool::Brush && m_hasHover && m_drag != Drag::Pan && m_drag != Drag::Turn) {
        const double r = m_brushSize * m_zoom;
        const bool inv = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0, 0, 0, 115), 3));
        p.drawEllipse(m_hover, r, r * sq());
        p.setPen(QPen(inv ? QColor(217, 122, 95, 242) : QColor(240, 236, 226, 242), 1.4));
        p.drawEllipse(m_hover, r, r * sq());
    }
}

// plantações, estradas e sprites em azulejos presos ao mapa (coordenadas da tela sem o arrasto):
// arrastando, os azulejos só se deslocam e só o que entra na tela é desenhado
namespace { qint64 tileId(int i, int j) { return (static_cast<qint64>(i) << 32) ^ static_cast<quint32>(j); } }

QString Canvas::groundKey(bool withUser) const
{
    const Info* in = m_doc ? m_doc->info.get() : nullptr;
    const SpriteSun sun = spriteSun(m_hour);
    QString k = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9")
                    .arg(reinterpret_cast<quintptr>(m_base.get())).arg(m_ang, 0, 'g', 12).arg(m_pitch).arg(m_zoom, 0, 'g', 12).arg(m_fitZoom, 0, 'g', 12)
                    .arg(m_mode).arg(m_showClimate).arg(m_opts.sprites).arg(m_doc && m_doc->info ? m_doc->infoVer : -1)
        + QStringLiteral("|%1|%2|%3|%4|%5").arg(in ? in->user.showGen : true)
              .arg(m_world ? worldScale(*m_world) : 1).arg(sun.L[0], 0, 'f', 3).arg(sun.L[1], 0, 'f', 3).arg(devicePixelRatioF());
    if (m_opts.spriteSize != 1) k += QStringLiteral("|s%1").arg(m_opts.spriteSize, 0, 'f', 2);   // azulejos refeitos quando o tamanho muda
    if (withUser) k += QStringLiteral("|v%1|u%2|r%3").arg(m_doc ? m_doc->ver : -1).arg(in ? in->user.ver : -1).arg(m_sceneRev);
    return k;
}

double Canvas::maxLift() const
{
    if (!m_base || m_base->aux.lift.empty()) return 0;
    CARTO_PROF("relevo mais alto");
    float m = 0;
    for (float v : m_base->aux.lift) m = std::max(m, v);
    return m * m_base->g.step;
}

Canvas::TileBasis Canvas::tileBasis() const
{
    TileBasis b;
    b.keyNoUser = groundKey(false);
    b.docVer = m_doc ? m_doc->ver : -1;
    if (const Info* in = m_doc ? m_doc->info.get() : nullptr) {
        b.user = in->user;
        for (const Building& o : in->buildings) b.bRealm.push_back(o.realm);
        for (const Realm& r : in->realms) b.colors.push_back(r.color);
    }
    return b;
}

namespace {
// o que mudou entre duas camadas do usuário: os pontos (do mundo) de tudo que entrou, saiu ou mexeu
bool userDiff(const UserLayer& a, const UserLayer& b, std::vector<Pt>& pts)
{
    if (a.showGen != b.showGen || a.scale != b.scale) return false;
    auto each = [&](const auto& va, const auto& vb, auto same, auto add) {
        const size_t n = std::max(va.size(), vb.size());
        for (size_t i = 0; i < n; i++) {
            if (i < va.size() && i < vb.size() && same(va[i], vb[i])) continue;
            if (i < va.size()) add(va[i]);
            if (i < vb.size()) add(vb[i]);
        }
    };
    auto path = [&](const Path& p) { pts.insert(pts.end(), p.begin(), p.end()); };
    // artefato que cresceu (slider de tamanho) passa da folga dos azulejos vizinhos: aí refaz tudo
    bool big = false;
    each(a.arts, b.arts, [](const Art& x, const Art& y) { return x.id == y.id && x.kind == y.kind && x.x == y.x && x.y == y.y && x.yaw == y.yaw && x.size == y.size && x.realm == y.realm && x.v == y.v
                                                                     && x.sc == y.sc && x.style == y.style; },
         [&](const Art& x) { pts.push_back({ x.x, x.y }); if (x.sc > 1.5) big = true; });
    if (big) return false;
    each(a.houses, b.houses, [](const House& x, const House& y) { return x.x == y.x && x.y == y.y && x.yaw == y.yaw && x.floors == y.floors && x.timber == y.timber && x.v == y.v
                                                                         && x.city == y.city && x.bell == y.bell && x.prop == y.prop && x.big == y.big && x.boat == y.boat; },
         [&](const House& x) { pts.push_back({ x.x, x.y }); if (x.prop == QLatin1String("pier")) { pts.push_back({ x.x0, x.y0 }); pts.push_back({ x.x1, x.y1 }); } });
    each(a.walls, b.walls, [](const Wall& x, const Wall& y) { return x.pts == y.pts && x.kind == y.kind; }, [&](const Wall& x) { path(x.pts); });
    each(a.trees, b.trees, [](const Flora& x, const Flora& y) { return x.x == y.x && x.y == y.y && x.type == y.type && x.s == y.s; }, [&](const Flora& x) { pts.push_back({ x.x, x.y }); });
    each(a.fields, b.fields, [](const Field& x, const Field& y) { return x.x == y.x && x.y == y.y && x.w == y.w && x.d == y.d && x.yaw == y.yaw && x.crop == y.crop && x.v == y.v; },
         [&](const Field& x) { const double r = std::max(x.w, x.d); pts.push_back({ x.x - r, x.y - r }); pts.push_back({ x.x + r, x.y + r }); pts.push_back({ x.x - r, x.y + r }); pts.push_back({ x.x + r, x.y - r }); });
    each(a.bridges, b.bridges, [](const Path& x, const Path& y) { return x == y; }, path);
    each(a.roads, b.roads, [](const Road& x, const Road& y) { return x.kind == y.kind && x.pts == y.pts; }, [&](const Road& x) { path(x.pts); });
    // clareira aberta ou desfeita: a árvore do clima daquela casinha some ou volta
    if (a.clear != b.clear) {
        std::vector<int> d;
        std::set_symmetric_difference(a.clear.begin(), a.clear.end(), b.clear.begin(), b.clear.end(), std::back_inserter(d));
        for (int k : d) pts.push_back({ ((k & 0xffff) + 0.5) * kClearCell, ((k >> 16) + 0.5) * kClearCell });
    }
    return true;
}
QString roadsSig(const UserLayer& U)
{
    size_t h = qHash(U.roads.size());
    for (const Road& r : U.roads) {
        h = qHashMulti(h, r.kind, r.pts.size());
        for (const Pt& q : r.pts) h = qHashMulti(h, q[0], q[1]);
    }
    return QString::number(h, 16);
}
}

QImage Canvas::renderTile(const SceneState& st, int i, int j)
{
    CARTO_PROF("azulejo do chão");
    const double dpr = devicePixelRatioF() * spriteScale();   // qualidade dos sprites: menos pixels, serrilhado ao esticar
    QImage img(qRound(kTile * dpr), qRound(kTile * dpr), QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    QPainter q(&img);
    SceneState s2 = st;
    s2.panX = -static_cast<double>(i) * kTile;
    s2.panY = -static_cast<double>(j) * kTile;
    s2.vw = s2.vh = kTile;
    s2.clip = QRectF(0, 0, kTile, kTile);
    s2.planKey = m_sceneKey;
    s2.roadKey = m_roadKey;
    s2.aliased = m_opts.spriteQ <= 0;
    if (s2.info()) { m_scene.drawFields(q, s2); m_scene.drawRoads(q, s2); }
    if (!m_showClimate) m_scene.drawSprites(q, s2);
    q.end();
    return img;
}

void Canvas::drawGroundLayer(QPainter& p, const SceneState& st, QSize sz)
{
    if (!m_doc || (!st.info() && m_showClimate)) return;
    const QString key = groundKey();
    const bool viewSame = key == m_sceneKey && m_ang == m_cacheAng && sq() == m_cacheSq && m_zoom == m_cacheZoom;
    // girando, inclinando ou no zoom: os azulejos guardados vão junto com o mapa
    if (!m_tiles.isEmpty() && !viewSame && (!baseMatches() || m_lastMove.elapsed() < 130)) {
        const QTransform T = QTransform::fromTranslate(-m_cachePanX, -m_cachePanY) * QTransform::fromScale(1 / m_cacheZoom, 1 / (m_cacheZoom * m_cacheSq))
                           * QTransform().rotateRadians(m_ang - m_cacheAng) * QTransform::fromScale(m_zoom, m_zoom * sq()) * QTransform::fromTranslate(m_panX, m_panY);
        p.save();
        p.setTransform(T, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (auto it = m_tiles.cbegin(); it != m_tiles.cend(); ++it) {
            const int i = static_cast<int>(it.key() >> 32), j = static_cast<int>(static_cast<qint32>(it.key() & 0xffffffff));
            p.drawImage(QRectF(m_cachePanX + static_cast<double>(i) * kTile, m_cachePanY + static_cast<double>(j) * kTile, kTile, kTile), it.value());
        }
        p.restore();
        m_tileTimer.stop();
        m_cacheTimer.start();                 // refaz quando a mão parar
        return;
    }
    if (!baseMatches()) return;               // ainda sem pintura da vista de agora e sem nada guardado
    if (!viewSame) {
        // logo depois de mexer na vista (zoom, giro), os azulejos refeitos no detalhe novo
        // chegam com transição, venham inteiros ou aos pedaços; edição sem mexer na vista, seca
        if (!m_tiles.isEmpty() && m_lastMove.elapsed() < 800) m_fadeArm = true;
        // mesma vista e mesmo mapa, só a camada do usuário mudou: refaz só os azulejos em volta do que mexeu
        bool partial = false;
        const Info* in = m_doc->info.get();
        if (m_tileBasis && !m_tiles.isEmpty() && in && m_ang == m_cacheAng && sq() == m_cacheSq && m_zoom == m_cacheZoom) {
            TileBasis now = tileBasis();
            std::vector<Pt> pts;
            const bool sameTerrain = now.docVer == m_tileBasis->docVer;
            const bool stroked = m_terrainDirty && m_terrainDirty->from == m_tileBasis->docVer && m_terrainDirty->to == now.docVer;
            if (now.keyNoUser == m_tileBasis->keyNoUser && (sameTerrain || stroked) && now.bRealm == m_tileBasis->bRealm && now.colors == m_tileBasis->colors
                && userDiff(m_tileBasis->user, now.user, pts)) {
                CARTO_PROF("azulejos: só o que mexeu");
                const double ks = worldScale(*m_world), big = (40 * ks + 12) * m_zoom + 24;
                double x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
                double up = 1.6 * big;
                if (stroked) {
                    // o pedaço pincelado, amostrado numa grade; pra cima vai até onde o relevo mais alto
                    // (de antes ou de agora) pode tapar ou destapar o que fica atrás
                    const auto& b = m_terrainDirty->box;
                    const int n = 16;
                    for (int a = 0; a <= n; a++) for (int c = 0; c <= n; c++)
                        pts.push_back({ b[0] + (b[2] - b[0]) * double(a) / n, b[1] + (b[3] - b[1]) * double(c) / n });
                    now.maxLift = std::max(m_tileBasis->maxLift, maxLift());
                    up += m_zoom * sq() * now.maxLift;
                } else now.maxLift = m_tileBasis->maxLift;
                for (const Pt& q : pts) {
                    const auto g = m_scene.ground(st, q[0], q[1]);
                    if (!g) continue;
                    const double X = g->X - st.panX, Y = g->Y - st.panY;
                    x0 = std::min(x0, X); y0 = std::min(y0, Y); x1 = std::max(x1, X); y1 = std::max(y1, Y);
                }
                if (x0 <= x1) {
                    x0 -= big; x1 += big; y0 -= up; y1 += big;
                    for (auto it = m_tiles.begin(); it != m_tiles.end();) {
                        const int i = static_cast<int>(it.key() >> 32), j = static_cast<int>(static_cast<qint32>(it.key() & 0xffffffff));
                        const bool hit = i * double(kTile) < x1 && (i + 1) * double(kTile) > x0 && j * double(kTile) < y1 && (j + 1) * double(kTile) > y0;
                        if (hit) it = m_tiles.erase(it); else ++it;
                    }
                }
                partial = true;
                m_tileBasis = std::move(now);
            }
        }
        if (!partial) {
            m_tiles.clear();
            m_tileBasis = tileBasis();
        }
        m_terrainDirty.reset();
        m_sceneKey = key;
        m_roadKey = m_tileBasis->keyNoUser + QStringLiteral("|v%1|rd").arg(m_tileBasis->docVer) + (in ? roadsSig(in->user) : QString());
        m_cacheAng = m_ang; m_cacheSq = sq(); m_cacheZoom = m_zoom;
    }
    m_cachePanX = m_panX; m_cachePanY = m_panY;
    const int i0 = static_cast<int>(std::floor(-m_panX / kTile)), i1 = static_cast<int>(std::floor((sz.width() - m_panX - 1) / kTile));
    const int j0 = static_cast<int>(std::floor(-m_panY / kTile)), j1 = static_cast<int>(std::floor((sz.height() - m_panY - 1) / kTile));
    // longe demais da tela: sai da memória
    for (auto it = m_tiles.begin(); it != m_tiles.end();) {
        const int i = static_cast<int>(it.key() >> 32), j = static_cast<int>(static_cast<qint32>(it.key() & 0xffffffff));
        if (i < i0 - 2 || i > i1 + 2 || j < j0 - 2 || j > j1 + 2) it = m_tiles.erase(it); else ++it;
    }
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            auto it = m_tiles.find(tileId(i, j));
            if (it == m_tiles.end()) it = m_tiles.insert(tileId(i, j), renderTile(st, i, j));
            // destino explícito: com a qualidade dos sprites abaixo da Alta, o azulejo tem menos pixels que a
            // tela, e o drawImage(QPointF) com devicePixelRatio < 1 colava só um canto dele
            p.drawImage(QRectF(m_panX + static_cast<double>(i) * kTile, m_panY + static_cast<double>(j) * kTile, kTile, kTile), it.value());
        }
    // a volta da tela, adiantada aos poucos (um azulejo por vez entre os quadros)
    bool ring = false;
    for (int j = j0 - 1; j <= j1 + 1 && !ring; j++)
        for (int i = i0 - 1; i <= i1 + 1 && !ring; i++) ring = !m_tiles.contains(tileId(i, j));
    if (ring && !m_tileTimer.isActive() && !m_fading) m_tileTimer.start();   // durante a transição, espera (ver prefetchTile)
}

void Canvas::prefetchTile()
{
    // cada azulejo leva dezenas de ms na linha da tela: adiantar durante a transição
    // tirava os quadros dela, e ela virava um salto. Volta quando ela acaba (paintEvent).
    if (m_fading) return;
    if (!m_doc || !m_base || m_tiles.isEmpty() || !baseMatches()) return;
    if (groundKey() != m_sceneKey || m_ang != m_cacheAng || sq() != m_cacheSq || m_zoom != m_cacheZoom) return;
    if (m_lastMove.elapsed() < 130 && m_drag != Drag::Pan) return;     // girando ou no zoom: espera
    SceneState st = sceneState();
    st.vw = width(); st.vh = height();
    if (!st.info() && m_showClimate) return;
    const int i0 = static_cast<int>(std::floor(-m_panX / kTile)), i1 = static_cast<int>(std::floor((width() - m_panX - 1) / kTile));
    const int j0 = static_cast<int>(std::floor(-m_panY / kTile)), j1 = static_cast<int>(std::floor((height() - m_panY - 1) / kTile));
    const double cx = (i0 + i1) / 2.0, cy = (j0 + j1) / 2.0;
    int bi = 0, bj = 0;
    double best = INFINITY;
    for (int j = j0 - 1; j <= j1 + 1; j++)
        for (int i = i0 - 1; i <= i1 + 1; i++)
            if (!m_tiles.contains(tileId(i, j))) { const double d = std::hypot(i - cx, j - cy); if (d < best) { best = d; bi = i; bj = j; } }
    if (best == INFINITY) return;
    m_tiles.insert(tileId(bi, bj), renderTile(st, bi, bj));
    m_tileTimer.start();
}

void Canvas::startClouds()
{
    if (!m_world) return;
    const int ds = std::max(1, static_cast<int>(std::floor(m_world->W / 1500.0)));
    const QString key = QStringLiteral("%1|%2|%3").arg(m_world->seed).arg(m_world->W).arg(m_world->H);
    if (key == m_cloudKey && !m_clouds.isNull()) return;
    m_cloudKey = key;
    m_clouds = QImage();
    World shape;   // as nuvens só leem o tamanho do mundo: não segura o mundo de verdade na outra linha
    shape.W = m_world->W; shape.H = m_world->H;
    const int seed = m_world->seed;
    QPointer<Canvas> self(this);
    QThreadPool::globalInstance()->start([self, shape, seed, ds, key]() {
        const Clouds c = clouds(shape, seed, ds);
        QImage img = QImage(c.rgba.data(), c.W, c.H, c.W * 4, QImage::Format_RGBA8888).copy();
        const int pad = c.pad;
        QMetaObject::invokeMethod(qApp, [self, img, pad, ds, key]() {
            if (!self || self->m_cloudKey != key) return;
            self->m_clouds = img; self->m_cloudPad = pad; self->m_cloudDs = ds;
            self->update();
        }, Qt::QueuedConnection);
    });
}

bool Canvas::baseMatches() const
{
    return m_base && m_base->g.ang == m_ang && m_base->g.sq == sq();
}

int Canvas::lodStep() const
{
    const double k = m_zoom * devicePixelRatioF() * m_opts.lodBias;   // px da tela por px do mundo (o minimapa pede mais)
    return k >= 0.75 ? 1 : k >= 0.42 ? 2 : k >= 0.28 ? 3 : 4;
}

// Qualidade do terreno (25/11/2026, teste do Pe num Pentium T3400: um continente levava 20-25 s pra
// ficar nítido): Baixa pinta com metade da resolução (4× menos pixels), Média com 2/3, Ultra fica
// nítida de mais longe. O PNG exportado sai sempre na Alta (ver exportImage).
double Canvas::baseStep() const
{
    const int s = lodStep();
    switch (m_opts.terrainQ) {
    case 0: return s * 2.0;
    case 1: return s * 1.5;
    case 3: return std::max(1, s - 1);
    default: return s;
    }
}

double Canvas::spriteScale() const
{
    switch (m_opts.spriteQ) {
    case 0: return 0.5;
    case 1: return 0.75;
    case 3: return 1.5;
    default: return 1.0;
    }
}

void Canvas::qualityChanged()
{
    m_tiles.clear();
    m_sceneKey.clear();     // os azulejos voltam na resolução nova
    dropDetail();
    requestFull();
    update();
}

QTransform Canvas::baseTransform() const
{
    const Geom& g = m_base->g;
    const double s = g.step;
    return QTransform::fromScale(s, s) * QTransform::fromTranslate(-g.cu * s, -g.cv * s) * QTransform().rotateRadians(m_ang - g.ang)
         * QTransform::fromScale(m_zoom, m_zoom * sq()) * QTransform::fromTranslate(m_panX, m_panY);
}

void Canvas::resizeEvent(QResizeEvent*)
{
    const bool keep = std::fabs(m_zoom - m_fitZoom) < 1e-9;
    if (keep || !m_base) fit();
}

// ── mouse ──
void Canvas::mousePressEvent(QMouseEvent* e)
{
    setFocus();
    m_press = m_last = e->position();
    m_moved = false;
    if (m_flyTimer) m_flyTimer->stop();   // a mão manda: a viagem do Explorar para
    if (!m_world) return;
    if (e->button() == Qt::RightButton) {
        m_drag = Drag::Turn; m_ang0 = m_ang; m_pitch0 = m_pitch;
        return;
    }
    // Explorar: arrastar move o mapa; clicar sem arrastar escolhe (no soltar)
    const bool wantsPan = e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && ((e->modifiers() & Qt::AltModifier) || m_tool == Tool::Pan || m_tool == Tool::Explore));
    if (wantsPan) {
        m_drag = Drag::Pan; m_panX0 = m_panX; m_panY0 = m_panY;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    if (m_tool == Tool::Ruler) {
        // régua: cada clique marca um ponto; depois de terminada, o próximo clique começa outra
        if (m_rulerDone) { m_ruler.clear(); m_rulerDone = false; }
        const auto q = screenToWorld(e->position());
        m_ruler.push_back({ q[0], q[1] });
        update();
        return;
    }
    if (m_tool == Tool::Realm || m_tool == Tool::Build || m_tool == Tool::Names) {
        if (toolPress(e)) m_drag = Drag::Tool;
        update();
        return;
    }
    if (m_tool == Tool::Area) { m_drag = Drag::Area; m_sel = QRectF(m_press, m_press); update(); return; }
    if (m_tool == Tool::Brush) { m_drag = Drag::Stroke; startStroke(e->position(), e->modifiers() & Qt::ShiftModifier); }
}

void Canvas::mouseMoveEvent(QMouseEvent* e)
{
    const QPointF pos = e->position();
    m_hover = pos; m_hasHover = true;
    switch (m_drag) {
    case Drag::Turn: {
        const double dx = pos.x() - m_press.x(), dy = pos.y() - m_press.y();
        if (!m_moved && std::hypot(dx, dy) < 5) return;
        m_moved = true;
        setView(m_ang0 + dx * 0.006, m_pitch0 - dy * 0.25, true);
        return;
    }
    case Drag::Pan:
        m_panX = m_panX0 + pos.x() - m_press.x();
        m_panY = m_panY0 + pos.y() - m_press.y();
        update();
        emit viewChanged();
        return;
    case Drag::Area:
        m_sel.setBottomRight(pos);
        update();
        return;
    case Drag::Stroke:
        moveStroke(pos);
        return;
    case Drag::Tool:
        toolMove(e);
        return;
    default:
        if (m_tool == Tool::Explore) { exploreMove(pos); return; }
        if (m_tool != Tool::Pan && m_tool != Tool::Area) { toolMove(e); update(); }
    }
}

void Canvas::mouseReleaseEvent(QMouseEvent* e)
{
    const Drag d = m_drag;
    m_drag = Drag::None;
    if (m_tool == Tool::Pan) setCursor(Qt::OpenHandCursor);
    if (m_tool == Tool::Explore && d == Drag::Pan && e->button() == Qt::LeftButton) {
        setCursor(Qt::ArrowCursor);
        const QPointF dp = e->position() - m_press;
        if (std::hypot(dp.x(), dp.y()) < 4) {
            // conexão ou construção batizada ("art:<id>") primeiro; senão o território embaixo
            const QString link = exploreLinkAt(e->position());
            emit exploreClicked(link.isEmpty() || link.startsWith(QLatin1String("art:")) ? realmAtScreen(e->position()) : -1, link);
        }
        exploreMove(e->position());
        return;
    }
    switch (d) {
    case Drag::Turn:
        if (m_moved) { m_settle.stop(); requestFull(); }
        else emit ringRequested(e->position().toPoint());
        break;
    case Drag::Area: {
        const QRectF r = m_sel.normalized();
        update();
        const QPointF a = screenToPlane(r.topLeft()), b = screenToPlane(r.bottomRight());
        const PlaneRect pr{ a.x(), a.y(), b.x() - a.x(), b.y() - a.y() };
        if (pr.w < 40 || pr.h < 40 || !m_world) break;
        waitIdle();
        auto before = std::make_shared<World>(*m_world);
        if (addArea(*m_world, pr, m_ang, static_cast<int>(QRandomGenerator::global()->bounded(99999)))) {
            m_doc->touch();
            emit areaAdded(before);
            worldReplaced();
        }
        break;
    }
    case Drag::Stroke:
        endStroke();
        break;
    case Drag::Tool:
        toolRelease(e);
        update();
        break;
    default:
        break;
    }
}

void Canvas::wheelEvent(QWheelEvent* e)
{
    if (m_flyTimer) m_flyTimer->stop();
    const double dy = -e->angleDelta().y() * 100.0 / 120.0;
    if (e->modifiers() & Qt::ShiftModifier) { setView(m_ang + (dy ? dy : -e->angleDelta().x() * 100.0 / 120.0) * 0.003, m_pitch, true); return; }
    zoomBy(std::pow(1.0018, -dy), e->position());
}

void Canvas::leaveEvent(QEvent*)
{
    m_hasHover = false;
    if (m_tool == Tool::Explore) { m_xhovRealm = -1; m_xhovLink.clear(); emit exploreHover(-1, QString(), QPoint()); }
    if (m_tool != Tool::Pan) update();
}

SceneState Canvas::sceneState() const
{
    SceneState st;
    st.doc = m_doc;
    st.g = m_base ? &m_base->g : nullptr;
    st.aux = m_base ? &m_base->aux : nullptr;
    st.ang = m_ang; st.pitch = m_pitch; st.zoom = m_zoom; st.panX = m_panX; st.panY = m_panY; st.fitZoom = m_fitZoom;
    if (liveOn()) {   // girando em 3D: o quadro inteiro na vista do pedaço pintado (o chão confere com o relevo)
        const LiveTile& L = *m_liveTile;
        st.g = &L.g; st.aux = &L.aux;
        st.ang = L.ang; st.pitch = L.pitch;
        // girando: a vista do pedaço; já solto e esperando a nítida, arrastar e dar zoom seguem a mão
        if (m_liveSpin) { st.zoom = L.zoom; st.panX = L.panX; st.panY = L.panY; }
    }
    st.mode = m_mode; st.hour = m_hour; st.sprites = m_opts.sprites;
    st.vw = width(); st.vh = height();
    if (m_doc) { st.namesAuto = m_doc->labels.autoOn; st.density = m_doc->labels.density; }
    st.namesTool = m_tool == Tool::Names; st.selName = m_selName;
    st.labelScale = m_opts.labelScale;
    st.plainNames = m_tint.on();
    st.spriteSize = m_opts.spriteSize;
    return st;
}

// ── pincelada ──
void Canvas::startStroke(QPointF pos, bool inverse)
{
    CARTO_PROF("pincel: apertar");
    if (!m_world) return;
    waitIdle();
    if (!m_base || !baseMatches()) {
        // a pintura precisa ser da vista de agora pra repintar só o pedaço
        auto r = std::make_shared<Render>(carto::render(*m_world, currentView(baseStep()), prepareRealms()));
        adoptBase(r);
    }
    // o relevo mais alto de antes: quem a pincelada destapar atrás dele também se refaz
    if (m_tileBasis) m_tileBasis->maxLift = std::max(m_tileBasis->maxLift, maxLift());
    m_stroke = std::make_unique<Stroke>();
    m_stroke->bw = (m_world->W + 63) / 64;
    const auto q = screenToWorld(pos);
    m_stroke->lastX = q[0]; m_stroke->lastY = q[1];
    m_stroke->st.r = m_brushSize; m_stroke->st.strength = m_brushStr; m_stroke->st.inverse = inverse; m_stroke->st.riverLen = 0;
    dab(q[0], q[1], 0, 0);
    m_strokeTick.start();
}

void Canvas::dab(double qx, double qy, double nx, double ny)
{
    double x = qx, y = qy;
    if (m_brush == Brush::River) { const double o = riverOffset(*m_world, m_stroke->st.riverLen, m_stroke->st.r); x += nx * o; y += ny * o; }
    {   // guarda o "antes" dos blocos que esta carimbada pode tocar
        const World& w = *m_world;
        const double rr = m_stroke->st.r * 1.3 + 2;
        const int bx0 = std::max(0, static_cast<int>(std::floor(x - rr)) / 64), bx1 = std::min(w.W - 1, static_cast<int>(std::ceil(x + rr))) / 64;
        const int by0 = std::max(0, static_cast<int>(std::floor(y - rr)) / 64), by1 = std::min(w.H - 1, static_cast<int>(std::ceil(y + rr))) / 64;
        for (int by = by0; by <= by1; by++) for (int bx = bx0; bx <= bx1; bx++) {
            const int key = by * m_stroke->bw + bx;
            if (m_stroke->saved.count(key)) continue;
            Stroke::Blk& b = m_stroke->saved[key];
            const int X0 = bx * 64, Y0 = by * 64, X1 = std::min(w.W, X0 + 64), Y1 = std::min(w.H, Y0 + 64), ww = X1 - X0;
            for (auto* f : { &b.h, &b.m, &b.k }) f->resize(static_cast<size_t>(ww) * (Y1 - Y0));
            for (int yy = Y0; yy < Y1; yy++) {
                const size_t o = static_cast<size_t>(yy) * w.W + X0, d = static_cast<size_t>(yy - Y0) * ww;
                std::copy_n(w.h.begin() + o, ww, b.h.begin() + d);
                std::copy_n(w.m.begin() + o, ww, b.m.begin() + d);
                std::copy_n(w.k.begin() + o, ww, b.k.begin() + d);
            }
        }
    }
    const auto b = applyDab(*m_world, m_brush, x, y, m_stroke->st);
    if (m_brush == Brush::River) m_stroke->river.push_back({ x, y });
    if (!b) return;
    auto uni = [](std::optional<std::array<int, 4>>& a, const std::array<int, 4>& c) {
        if (!a) { a = c; return; }
        (*a)[0] = std::min((*a)[0], c[0]); (*a)[1] = std::min((*a)[1], c[1]); (*a)[2] = std::max((*a)[2], c[2]); (*a)[3] = std::max((*a)[3], c[3]);
    };
    uni(m_stroke->box, *b);
    uni(m_stroke->pending, *b);
}

void Canvas::moveStroke(QPointF pos)
{
    if (!m_stroke) return;
    const auto q = screenToWorld(pos);
    const double lx = m_stroke->lastX, ly = m_stroke->lastY;
    const double d = std::hypot(q[0] - lx, q[1] - ly);
    const double spacing = std::max(1.5, m_stroke->st.r * 0.25);
    if (d < spacing) return;
    const int n = static_cast<int>(std::ceil(d / spacing));
    const double nx = -(q[1] - ly) / d, ny = (q[0] - lx) / d;
    for (int i = 1; i <= n; i++) {
        m_stroke->st.riverLen += d / n;
        dab(lx + (q[0] - lx) * i / n, ly + (q[1] - ly) * i / n, nx, ny);
    }
    m_stroke->lastX = q[0]; m_stroke->lastY = q[1];
    if (!m_strokeTick.isActive()) m_strokeTick.start();
}

void Canvas::endStroke()
{
    CARTO_PROF("pincel: soltar");
    if (!m_stroke) return;
    m_strokeTick.stop();
    std::unique_ptr<Stroke> s = std::move(m_stroke);
    if (!s->box) { update(); return; }
    const bool floraFresh = m_doc->floraVer == m_doc->ver && m_doc->floraScale == worldScale(*m_world);
    const int verFrom = m_doc->ver;
    m_doc->touch();
    if (floraFresh) {
        const auto& fb = *s->box;
        updateFloraBox(*m_world, m_doc->flora, fb[0], fb[1], fb[2], fb[3], m_doc->info ? &m_doc->info->user : nullptr);
        m_doc->floraVer = m_doc->ver;
    }
    if (m_terrainDirty && m_terrainDirty->to == verFrom) {
        auto& d = m_terrainDirty->box;
        const auto& fb = *s->box;
        d = { std::min(d[0], fb[0]), std::min(d[1], fb[1]), std::max(d[2], fb[2]), std::max(d[3], fb[3]) };
        m_terrainDirty->to = m_doc->ver;
    } else m_terrainDirty = TerrainDirty{ verFrom, m_doc->ver, *s->box };
    int riverId = 0;
    if (s->river.size() >= 4) {
        River rv; rv.id = ++m_doc->riverSeq; rv.pts = resample(s->river, 6);
        m_doc->rivers.push_back(rv);
        riverId = rv.id;
    }
    const auto& b = *s->box;
    // o "antes": o mundo de agora com os blocos guardados por cima (fora deles nada mudou)
    Snapshot before = snapshotRect(*m_world, m_world->h, m_world->m, m_world->k, b[0], b[1], b[2], b[3]);
    {
        const int ww = b[2] - b[0];
        for (const auto& [key, blk] : s->saved) {
            const int X0 = (key % s->bw) * 64, Y0 = (key / s->bw) * 64, bwid = std::min(m_world->W, X0 + 64) - X0;
            const int bhgt = static_cast<int>(blk.h.size()) / std::max(1, bwid);
            for (int yy = std::max(Y0, b[1]); yy < std::min(Y0 + bhgt, b[3]); yy++)
                for (int xx = std::max(X0, b[0]); xx < std::min(X0 + bwid, b[2]); xx++) {
                    const size_t src = static_cast<size_t>(yy - Y0) * bwid + (xx - X0), dst = static_cast<size_t>(yy - b[1]) * ww + (xx - b[0]);
                    before.h[dst] = blk.h[src]; before.m[dst] = blk.m[src]; before.k[dst] = blk.k[src];
                }
        }
    }
    Snapshot after = snapshotRect(*m_world, m_world->h, m_world->m, m_world->k, b[0], b[1], b[2], b[3]);
    const auto t0 = Clock::now();
    paintBox(b, false);            // passada exata: acerta o mar raso longe da pincelada
    m_timing = tr("acabamento em %1 ms").arg(qRound(msSince(t0)));
    update();
    emit strokeFinished(before, after, riverId);
    emit statusChanged();
}

} // namespace carto
