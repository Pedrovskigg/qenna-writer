#include "ScriptTheme.h"

#include "AnimBackgroundEngines.h"
#include "ScriptCanvas.h"
#include "ZipReader.h"
#include "ZipWriter.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QHash>
#include <QImage>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSValue>
#include <QJSValueIterator>
#include <QCoreApplication>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QSoundEffect>
#include <QUrl>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <cmath>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace ScriptTheme {

namespace {

// Quanto um roteiro pode levar numa chamada antes de ser cortado. Montar a cena
// pode demorar mais (cachear a arte); um quadro, não.
constexpr int kLoadMs = 3000;
// (um quadro que monta um cache grande, a mesa inteira por exemplo, pode passar de 400 ms)
constexpr int kCallMs = 1500;
// Pacote: só estes tipos saem do zip.
const QStringList& allowedSuffixes()
{
    static const QStringList s = { QStringLiteral("js"), QStringLiteral("json"), QStringLiteral("png"),
                                   QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("webp"),
                                   QStringLiteral("svg"), QStringLiteral("wav"), QStringLiteral("ogg"),
                                   QStringLiteral("mp3"), QStringLiteral("ttf"), QStringLiteral("otf"),
                                   QStringLiteral("txt"), QStringLiteral("md") };
    return s;
}

// Caminho relativo seguro dentro do pacote: sem "..", sem raiz, sem barra invertida.
bool safeRelative(const QString& rel)
{
    if (rel.isEmpty() || rel.size() > 200) return false;
    if (rel.contains(QLatin1Char('\\')) || rel.contains(QLatin1Char(':')) || rel.startsWith(QLatin1Char('/'))) return false;
    for (const QString& part : rel.split(QLatin1Char('/'))) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) return false;
        if (part.startsWith(QLatin1Char('.'))) return false;
    }
    return allowedSuffixes().contains(QFileInfo(rel).suffix().toLower());
}

void writeLog(const QString& line)
{
    qWarning("[tema de roteiro] %s", qUtf8Printable(line));
    const QString path = themesRoot() + QStringLiteral("/log.txt");
    QDir().mkpath(themesRoot());
    QFile f(path);
    if (f.size() > 256 * 1024) f.remove();
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        f.write((QDateTime::currentDateTime().toString(QStringLiteral("dd/MM HH:mm:ss ")) + line + QLatin1Char('\n')).toUtf8());
        f.close();
    }
}

// O vigia: uma linha à parte que interrompe o roteiro se uma chamada passar do tempo.
class Watchdog {
public:
    explicit Watchdog(QJSEngine* e) : m_engine(e), m_thread([this]() { loop(); }) {}
    ~Watchdog()
    {
        {
            std::lock_guard<std::mutex> lk(m_mu);
            m_quit = true;
        }
        m_cv.notify_all();
        m_thread.join();
    }
    void arm(int ms)
    {
        {
            std::lock_guard<std::mutex> lk(m_mu);
            m_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
            m_armed = true;
            m_fired = false;
        }
        m_cv.notify_all();
    }
    bool disarm()
    {
        std::lock_guard<std::mutex> lk(m_mu);
        m_armed = false;
        return m_fired;
    }
private:
    void loop()
    {
        std::unique_lock<std::mutex> lk(m_mu);
        while (!m_quit) {
            if (!m_armed) { m_cv.wait(lk); continue; }
            if (m_cv.wait_until(lk, m_deadline) == std::cv_status::timeout && m_armed && !m_quit
                && std::chrono::steady_clock::now() >= m_deadline) {
                m_fired = true;
                m_armed = false;
                m_engine->setInterrupted(true);
            }
        }
    }
    QJSEngine* m_engine;
    std::mutex m_mu;
    std::condition_variable m_cv;
    bool m_quit = false;
    bool m_armed = false;
    bool m_fired = false;
    std::chrono::steady_clock::time_point m_deadline;
    std::thread m_thread;
};

class Engine;

// O tema de roteiro que está na mesa de verdade agora (o ScriptOverlay ligado).
QString g_liveDir;
bool g_jitter = false;

void setJitter(bool on)
{
    if (g_jitter == on) return;
    g_jitter = on;
    emit Notifier::instance()->jitterChanged();
}

QString appLanguage()
{
    return QSettings().value(QStringLiteral("app/language"), QStringLiteral("pt_BR")).toString().left(2).toLower();
}

// Um texto do roteiro: "Mesa" ou { pt: "Mesa", en: "Desk", es: ..., it: ..., fr: ... }.
QString localized(const QJSValue& v)
{
    if (v.isString()) return v.toString();
    if (!v.isObject()) return QString();
    const QString lang = appLanguage();
    for (const QString& k : { lang, QStringLiteral("pt"), QStringLiteral("en") }) {
        const QJSValue t = v.property(k);
        if (t.isString()) return t.toString();
    }
    QJSValueIterator it(v);
    while (it.hasNext()) {
        it.next();
        if (it.value().isString()) return it.value().toString();
    }
    return QString();
}

// Qenna.editor: o que o roteiro pode pedir ao editor (só funciona na mesa de verdade).
class EditorApi : public QObject {
    Q_OBJECT
public:
    explicit EditorApi(Engine* e) : m_e(e) {}
    // A linha que se escreve fica nessa altura (unidades da cena); `below` = quanto
    // reservar embaixo dela (a máquina cobre o pé da folha). scroll = rolar até ela agora;
    // keepTop = só a reserva de baixo muda (o respiro de cima fica: o papel não pula).
    Q_INVOKABLE void lineAt(double y, double below = -1, bool scroll = true, bool keepTop = false);
    // A linha que se escreve fica nessa altura (unidades da cena) sem a folha encurtar: a
    // rolagem ganha folga em cima e embaixo, como no modo máquina de escrever do app (o texto
    // de baixo continua à vista e a roda do mouse rola livre). Cada tecla traz a linha de volta.
    // scroll = levar a linha pra lá agora. release() solta.
    Q_INVOKABLE void holdLine(double y, bool scroll = true);
    // A folha volta a ser como sempre foi.
    Q_INVOKABLE void release();
    // Mais quadros da frente da folha: o app chama tick(dt) enquanto ele devolver true.
    Q_INVOKABLE void repaint();
    // A folha anda dx pro lado (unidades da cena; 0 = no lugar). Junto vão o halo e a rolagem.
    Q_INVOKABLE void moveSheet(double dx);
    // A sombra da folha na mesa acaba nessa altura (a folha entra numa máquina); < 0 = inteira.
    Q_INVOKABLE void shadowBottom(double y);
    // Letras tortinhas, como numa máquina de escrever.
    Q_INVOKABLE void jitter(bool on);
    // Aperta uma tecla no editor ("Enter", "Backspace", "Tab", "Space", "KeyA"...).
    Q_INVOKABLE void press(const QString& code);
    // Escreve um texto no editor, como se fosse digitado.
    Q_INVOKABLE void type(const QString& text);
    // Chama tick(dt) de novo daqui a `seconds` (sem pedir quadros até lá): pra esperar uma pausa.
    Q_INVOKABLE void wake(double seconds);
    // Rola o texto até essa posição (unidades da cena; app.scroll diz onde está e até onde vai).
    Q_INVOKABLE void scrollTo(double y);
    // Mostra ou esconde a barra de rolagem do lado da folha (o tema faz a dele).
    Q_INVOKABLE void scrollbar(bool on);
    // Tema com a mesa parada (still): a mesa mudou (página, posição...), repinta ela inteira.
    Q_INVOKABLE void repaintDesk();
private:
    Engine* m_e;
};

// O objeto `Qenna` que o roteiro enxerga.
class Api : public QObject {
    Q_OBJECT
public:
    explicit Api(Engine* e) : m_e(e) {}
    Q_INVOKABLE void theme(const QJSValue& def);
    Q_INVOKABLE QJSValue image(const QString& path);
    Q_INVOKABLE QJSValue canvas(int w, int h);
    Q_INVOKABLE QJSValue include(const QString& path);
    Q_INVOKABLE void log(const QJSValue& a, const QJSValue& b = QJSValue(), const QJSValue& c = QJSValue(),
                         const QJSValue& d = QJSValue());
    // Toca um som do pacote ("som/tecla.wav"); volume 0..1. Só na mesa de verdade.
    Q_INVOKABLE void sound(const QString& path, double volume = 1);
    // Milissegundos desde que o roteiro carregou (pra animar dentro de key()).
    Q_INVOKABLE double now() const;
private:
    Engine* m_e;
};

struct FrameInfo {
    double W = 1440, H = AnimBg::kSceneH;
    QRectF sheet;
    double time = 0;
    bool live = false;
    bool dark = true;
    double hour = 12;
    QColor app, page, ink, accent;
    bool hasLive = false;
    Live liveInfo;
};

// Um roteiro carregado (uma pasta). Fica vivo enquanto o app estiver aberto;
// mudou um arquivo na pasta, recarrega (e as mesas recriam a instância).
class Engine : public QObject {
public:
    static Engine* forDir(const QString& dir)
    {
        static QHash<QString, Engine*> all;
        const QString key = QDir::cleanPath(dir);
        auto it = all.find(key);
        if (it != all.end()) return it.value();
        // guarda antes de carregar: quem o carregamento avisar pode perguntar por ele de novo
        auto* e = new Engine(key);
        all.insert(key, e);
        e->load();
        return e;
    }

    bool ok() const { return m_js && m_def.isObject() && m_error.isEmpty(); }
    int generation() const { return m_gen; }
    QString error() const { return m_error; }
    QJSEngine* js() const { return m_js.get(); }
    const QString& dir() const { return m_dir; }
    double now() const { return m_clock.isValid() ? double(m_clock.elapsed()) : 0.0; }
    bool keySounds() const { return m_keySounds; }
    bool still() const { return m_still; }
    bool quietFront() const { return m_quietFront; }
    QString title() const { return m_title; }
    // Qenna.theme({ chrome(settings) { return {...}; } }): como a casca do app se veste com este tema.
    QVariantMap chrome()
    {
        if (!ok()) return {};
        const QJSValue fn = m_def.property(QStringLiteral("chrome"));
        if (!fn.isCallable()) return {};
        const QJSValue r = call(fn, m_def, { settingsObject() }, kCallMs, QStringLiteral("chrome"));
        return r.isObject() ? r.toVariant().toMap() : QVariantMap();
    }
    void reload() { load(); }
    void load();

    // Uma mesa nova: chama def.create(app). Devolve o número da instância (-1 = falhou).
    int createInstance(bool live)
    {
        if (!ok()) return -1;
        Inst in;
        in.app = m_js->newObject();
        {
            FrameInfo f0;
            f0.live = live;
            fillApp(in.app, f0);
        }
        in.app.setProperty(QStringLiteral("settings"), settingsObject());
        in.ctx = new ScriptContext(m_js.get(), m_js.get());
        QJSEngine::setObjectOwnership(in.ctx, QJSEngine::CppOwnership);
        in.ctxValue = m_js->newQObject(in.ctx);
        const QJSValue create = m_def.property(QStringLiteral("create"));
        if (create.isCallable()) {
            const QJSValue r = call(create, m_def, { in.app }, kLoadMs, QStringLiteral("create"));
            if (!ok()) return -1;
            in.obj = r.isObject() ? r : m_js->newObject();
        } else {
            in.obj = m_def;   // tema sem create: o próprio objeto é a instância
        }
        const int id = ++m_nextId;
        m_insts.insert(id, in);
        return id;
    }
    void dropInstance(int id)
    {
        auto it = m_insts.find(id);
        if (it == m_insts.end()) return;
        if (it->ctx) it->ctx->deleteLater();
        m_insts.erase(it);
        if (id == m_liveId) m_liveId = -1;
        if (id == m_previewId) m_previewId = -1;
    }

    void step(int id, double dt)
    {
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return;
        const QJSValue fn = it->obj.property(QStringLiteral("step"));
        if (fn.isCallable()) call(fn, it->obj, { QJSValue(dt) }, kCallMs, QStringLiteral("step"));
    }

    void paint(int id, const QString& method, QPainter& p, const FrameInfo& f)
    {
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return;
        const QJSValue fn = it->obj.property(method);
        if (!fn.isCallable()) return;
        fillApp(it->app, f);
        if (f.hasLive) fillLive(it->app, f.liveInfo);
        // pixels do aparelho por unidade: pra montar telas na resolução certa
        it->app.setProperty(QStringLiteral("pixelRatio"), qMax(0.1, std::sqrt(std::abs(p.deviceTransform().determinant()))));
        it->ctx->bind(&p);
        p.save();
        call(fn, it->obj, { it->ctxValue }, kCallMs, method);
        it->ctx->unbind();
        p.restore();
    }

    // ---- a mesa de verdade (etapa 2) ----
    void setLiveInstance(int id)
    {
        if (id == m_liveId) return;
        m_liveId = id;
        // mesa nova (tema recarregado, janela refeita) com a frente ligada: ela fica sabendo
        if (m_host.active) liveEvent(QStringLiteral("start"));
    }
    int liveInstance() const { return m_insts.contains(m_liveId) ? m_liveId : -1; }
    void setLive(const Live& l) { m_live = l; }
    const Live& live() const { return m_live; }
    void setHost(const EditorHost& h)
    {
        m_host = h;
        if (h.active) g_liveDir = m_dir;
        else if (g_liveDir == m_dir) g_liveDir.clear();
    }
    const EditorHost& host() const { return m_host; }
    void rememberLiveFrame(const FrameInfo& f)
    {
        m_lastLive = f;
        m_haveLive = true;
        m_lastLiveAt = now();
    }
    bool hasMethod(int id, const QString& name) const
    {
        auto it = m_insts.constFind(id);
        return it != m_insts.constEnd() && ok() && it->obj.property(name).isCallable();
    }
    FrameInfo liveFrame() const
    {
        FrameInfo f = m_lastLive;
        f.time += (now() - m_lastLiveAt) / 1000.0;
        f.hasLive = m_live.valid;
        f.liveInfo = m_live;
        if (m_live.valid) f.sheet = m_live.sheet;
        return f;
    }
    void paintFront(QPainter& p)
    {
        const int id = liveInstance();
        if (id < 0 || !m_haveLive) return;
        paint(id, QStringLiteral("front"), p, liveFrame());
    }
    bool tick(double dt)
    {
        const int id = liveInstance();
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return false;
        const QJSValue fn = it->obj.property(QStringLiteral("tick"));
        if (!fn.isCallable()) return false;
        if (m_haveLive) fillApp(it->app, liveFrame());
        if (m_live.valid) fillLive(it->app, m_live);
        return call(fn, it->obj, { QJSValue(dt) }, kCallMs, QStringLiteral("tick")).toBool();
    }
    void key(const Key& k, bool up)
    {
        const QString method = up ? QStringLiteral("keyup") : QStringLiteral("key");
        const int id = liveInstance();
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return;
        const QJSValue fn = it->obj.property(method);
        if (!fn.isCallable()) return;
        if (m_haveLive) fillApp(it->app, liveFrame());
        if (m_live.valid) fillLive(it->app, m_live);
        QJSValue e = m_js->newObject();
        e.setProperty(QStringLiteral("code"), k.code);
        e.setProperty(QStringLiteral("text"), k.text);
        e.setProperty(QStringLiteral("kind"), k.kind);
        e.setProperty(QStringLiteral("ctrl"), k.ctrl);
        e.setProperty(QStringLiteral("shift"), k.shift);
        e.setProperty(QStringLiteral("alt"), k.alt);
        e.setProperty(QStringLiteral("repeat"), k.repeat);
        call(fn, it->obj, { e }, kCallMs, method);
    }
    bool pointer(const Pointer& pe)
    {
        const int id = liveInstance();
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return false;
        const QJSValue fn = it->obj.property(QStringLiteral("pointer"));
        if (!fn.isCallable()) return false;
        if (m_haveLive) fillApp(it->app, liveFrame());
        if (m_live.valid) fillLive(it->app, m_live);
        QJSValue e = m_js->newObject();
        e.setProperty(QStringLiteral("type"), pe.type);
        e.setProperty(QStringLiteral("x"), pe.x);
        e.setProperty(QStringLiteral("y"), pe.y);
        e.setProperty(QStringLiteral("dx"), pe.dx);
        e.setProperty(QStringLiteral("dy"), pe.dy);
        e.setProperty(QStringLiteral("button"), pe.button);
        return call(fn, it->obj, { e }, kCallMs, QStringLiteral("pointer")).toBool();
    }
    void liveEvent(const QString& name)
    {
        const int id = liveInstance();
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return;
        if (m_haveLive) fillApp(it->app, liveFrame());
        if (m_live.valid) fillLive(it->app, m_live);
        event(id, name);
    }

    void event(int id, const QString& name)
    {
        auto it = m_insts.find(id);
        if (it == m_insts.end() || !ok()) return;
        const QJSValue fn = it->obj.property(QStringLiteral("event"));
        if (fn.isCallable()) call(fn, it->obj, { QJSValue(name) }, kCallMs, QStringLiteral("event"));
    }

    // ---- prévia (painel de Temas) ----
    void paintPreview(QPainter& p, const Preview& pv)
    {
        if (!ok()) return;
        if (!m_insts.contains(m_previewId)) m_previewId = createInstance(false);
        if (m_previewId < 0 || !hasMethod(m_previewId, QStringLiteral("front"))) return;
        FrameInfo f;
        f.W = pv.W;
        f.H = AnimBg::kSceneH;
        f.sheet = pv.sheet;
        f.live = false;
        f.dark = pv.dark;
        f.app = pv.app;
        f.page = pv.page;
        f.ink = pv.ink;
        f.accent = pv.accent;
        paint(m_previewId, QStringLiteral("front"), p, f);
    }

    // ---- Personalizar ----
    const QList<Setting>& settingsSpec() const { return m_spec; }
    QString settingsGroup() const { return QStringLiteral("scriptThemes/") + QFileInfo(m_dir).fileName(); }
    // O grupo do valor de agora, nos itens guardados por opção de outro (vazio = a chave de sempre).
    QString perGroup(const Setting& s) const
    {
        if (s.per.isEmpty()) return {};
        const QString pv = value(s.per).toString();
        return s.perKey.contains(pv) ? s.perKey.value(pv) : pv;
    }
    QString storeKey(const Setting& s) const
    {
        const QString g = perGroup(s);
        return settingsGroup() + QLatin1Char('/') + s.id + (g.isEmpty() ? QString() : QStringLiteral("__") + g);
    }
    QVariant defaultFor(const Setting& s) const
    {
        if (!s.per.isEmpty()) {
            const QString g = perGroup(s), pv = value(s.per).toString();
            if (s.perDefault.contains(g)) return s.perDefault.value(g);
            if (s.perDefault.contains(pv)) return s.perDefault.value(pv);
        }
        return s.def;
    }
    QVariant value(const QString& id) const
    {
        for (const Setting& s : m_spec) {
            if (s.id != id) continue;
            QSettings q;
            const QVariant v = q.value(storeKey(s));
            if (!v.isValid()) return defaultFor(s);
            if (s.type == QLatin1String("toggle")) return v.toBool();
            if (s.type == QLatin1String("slider")) return qBound(s.min, v.toInt(), s.max);
            return v.toString();
        }
        return {};
    }
    void setValue(const QString& id, const QVariant& v)
    {
        QString key = settingsGroup() + QLatin1Char('/') + id;
        for (const Setting& s : m_spec) if (s.id == id) key = storeKey(s);
        QSettings q;
        q.setValue(key, v);
        settingsChanged();
    }
    void resetValues()
    {
        QSettings q;
        q.remove(settingsGroup());
        settingsChanged();
    }
    // O estado inteiro do Personalizar, com padrão incluído e cada grupo dos itens guardados por
    // opção (a Luz de cabeceira: a luz de cada posição da haste). É o que um preset guarda (19/12).
    QVariant normalized(const Setting& s, const QVariant& v) const
    {
        if (s.type == QLatin1String("toggle")) return v.toBool();
        if (s.type == QLatin1String("slider")) return qBound(s.min, int(std::lround(v.toDouble())), s.max);
        return v.toString();
    }
    const Setting* specFor(const QString& key) const
    {
        const QString id = key.section(QStringLiteral("__"), 0, 0);
        for (const Setting& s : m_spec) if (s.id == id) return &s;
        return nullptr;
    }
    QVariantMap fullState() const
    {
        QVariantMap m;
        QSettings q;
        for (const Setting& s : m_spec) {
            if (s.per.isEmpty()) { m.insert(s.id, value(s.id)); continue; }
            const Setting* ps = nullptr;
            for (const Setting& x : m_spec) if (x.id == s.per) ps = &x;
            if (!ps) { m.insert(s.id, value(s.id)); continue; }
            QSet<QString> done;
            for (const Option& o : ps->options) {
                const QString g = s.perKey.contains(o.id) ? s.perKey.value(o.id) : o.id;
                if (done.contains(g)) continue;
                done.insert(g);
                const QString key = s.id + (g.isEmpty() ? QString() : QStringLiteral("__") + g);
                const QVariant stored = q.value(settingsGroup() + QLatin1Char('/') + key);
                QVariant def = s.def;
                if (s.perDefault.contains(g)) def = s.perDefault.value(g);
                else if (s.perDefault.contains(o.id)) def = s.perDefault.value(o.id);
                m.insert(key, normalized(s, stored.isValid() ? stored : def));
            }
        }
        return m;
    }
    QVariantMap normalizedState(const QVariantMap& in) const
    {
        QVariantMap m;
        for (auto it = in.begin(); it != in.end(); ++it)
            if (const Setting* s = specFor(it.key())) m.insert(it.key(), normalized(*s, it.value()));
        return m;
    }
    void applyState(const QVariantMap& in)
    {
        const QVariantMap m = normalizedState(in);
        QSettings q;
        q.remove(settingsGroup());
        for (auto it = m.begin(); it != m.end(); ++it) q.setValue(settingsGroup() + QLatin1Char('/') + it.key(), it.value());
        settingsChanged();
    }
    QString presetsKey() const { return QStringLiteral("scriptThemePresets/") + QFileInfo(m_dir).fileName(); }

    bool atDefault() const
    {
        for (const Setting& s : m_spec)
            if (value(s.id) != defaultFor(s)) return false;
        return true;
    }

    // ---- som ----
    void playSound(const QString& rel, double volume)
    {
        if (!m_host.active || g_liveDir != m_dir) return;   // prévia não faz barulho
        if (!safeRelative(rel) || !rel.endsWith(QLatin1String(".wav"), Qt::CaseInsensitive)) {
            writeLog(QStringLiteral("som recusado (só .wav do pacote): %1").arg(rel));
            return;
        }
        const double vol = qBound(0.0, volume, 1.0);
        if (vol <= 0) return;
        auto it = m_sounds.find(rel);
        if (it == m_sounds.end()) {
            if (m_sounds.size() >= 64) return;
            const QString path = m_dir + QLatin1Char('/') + rel;
            if (!QFileInfo::exists(path)) { writeLog(QStringLiteral("som não existe: %1").arg(rel)); return; }
            QVector<QSoundEffect*> pool;
            for (int i = 0; i < 4; ++i) {
                auto* fx = new QSoundEffect(this);
                fx->setSource(QUrl::fromLocalFile(path));
                pool.append(fx);
            }
            it = m_sounds.insert(rel, pool);
        }
        int& n = m_soundNext[rel];
        QSoundEffect* fx = it->at(n % it->size());
        ++n;
        fx->setVolume(vol);
        fx->play();
    }

    // ---- chamados pela Api ----
    void setDefinition(const QJSValue& def) { m_def = def; }
    QJSValue loadImage(const QString& rel)
    {
        if (!safeRelative(rel)) { writeLog(QStringLiteral("imagem recusada: %1").arg(rel)); return QJSValue(QJSValue::NullValue); }
        auto it = m_images.constFind(rel);
        if (it == m_images.constEnd()) {
            QImage img(m_dir + QLatin1Char('/') + rel);
            if (img.isNull()) { writeLog(QStringLiteral("imagem não abriu: %1").arg(rel)); return QJSValue(QJSValue::NullValue); }
            it = m_images.insert(rel, img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
        }
        auto* obj = new ScriptImage(it.value());
        return m_js->newQObject(obj);
    }
    QJSValue makeCanvas(int w, int h)
    {
        auto* s = new ScriptSurface(m_js.get(), w, h);
        return m_js->newQObject(s);
    }
    QJSValue includeFile(const QString& rel)
    {
        if (!safeRelative(rel) || !rel.endsWith(QLatin1String(".js"))) {
            return m_js->evaluate(QStringLiteral("throw new Error('include recusado: %1')").arg(QString(rel).replace(QLatin1Char('\''), QLatin1Char(' '))));
        }
        if (m_included.contains(rel)) return QJSValue();
        m_included.insert(rel);
        return evaluateFile(rel);
    }

private:
    struct Inst {
        QJSValue obj, app, ctxValue;
        ScriptContext* ctx = nullptr;
    };

    explicit Engine(const QString& dir) : m_dir(dir)
    {
        m_watch = new QFileSystemWatcher(this);
        m_reloadTimer = new QTimer(this);
        m_reloadTimer->setSingleShot(true);
        m_reloadTimer->setInterval(350);
        connect(m_reloadTimer, &QTimer::timeout, this, [this]() { loadNow(); });
        connect(m_watch, &QFileSystemWatcher::fileChanged, this, [this]() { m_reloadTimer->start(); });
        connect(m_watch, &QFileSystemWatcher::directoryChanged, this, [this]() { m_reloadTimer->start(); });
    }

    void loadNow()
    {
        // uma chamada do roteiro em andamento (um evento que recarregou no meio): deixa pra depois
        if (m_depth > 0) { m_reloadTimer->start(); return; }
        const bool first = m_gen == 0;
        m_insts.clear();
        m_liveId = -1;
        m_previewId = -1;
        m_haveLive = false;
        m_images.clear();
        m_included.clear();
        m_def = QJSValue();
        m_settingsObj = QJSValue();
        m_spec.clear();
        m_keySounds = false;
        m_still = false;
        m_quietFront = false;
        m_title.clear();
        m_error.clear();
        m_watchdog.reset();
        m_js.reset();
        for (const auto& pool : std::as_const(m_sounds)) qDeleteAll(pool);
        m_sounds.clear();
        m_soundNext.clear();
        ++m_gen;
        m_clock.start();
        m_js = std::make_unique<QJSEngine>();
        // nenhuma extensão: sem console, sem timers, sem tradução, sem nada de fora
        m_api = new Api(this);
        m_api->setParent(m_js.get());
        QJSEngine::setObjectOwnership(m_api, QJSEngine::CppOwnership);
        QJSValue qenna = m_js->newQObject(m_api);
        auto* ed = new EditorApi(this);
        ed->setParent(m_js.get());
        QJSEngine::setObjectOwnership(ed, QJSEngine::CppOwnership);
        qenna.setProperty(QStringLiteral("editor"), m_js->newQObject(ed));
        m_js->globalObject().setProperty(QStringLiteral("Qenna"), qenna);
        m_watchdog = std::make_unique<Watchdog>(m_js.get());

        // vigia a pasta e os arquivos (editar o roteiro recarrega na hora)
        if (!m_watch->files().isEmpty()) m_watch->removePaths(m_watch->files());
        if (!m_watch->directories().isEmpty()) m_watch->removePaths(m_watch->directories());
        // (o que mora dentro do app, ":/...", não muda: nada a vigiar)
        if (!m_dir.startsWith(QLatin1Char(':')) && QFileInfo(m_dir).isDir()) {
            m_watch->addPath(m_dir);
            for (QDirIterator it(m_dir, { QStringLiteral("*.js"), QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.webp") },
                                 QDir::Files, QDirIterator::Subdirectories); it.hasNext();)
                m_watch->addPath(it.next());
        }

        if (!QFileInfo::exists(m_dir + QStringLiteral("/main.js"))) {
            setError(QStringLiteral("o pacote não tem main.js"));
        } else {
            m_included.insert(QStringLiteral("main.js"));
            evaluateFile(QStringLiteral("main.js"));
            if (m_error.isEmpty() && !m_def.isObject()) setError(QStringLiteral("o roteiro não chamou Qenna.theme({...})"));
        }
        if (m_error.isEmpty()) {
            readSpec();
            m_keySounds = m_def.property(QStringLiteral("keySounds")).toBool();
            m_still = m_def.property(QStringLiteral("still")).toBool();
            m_quietFront = m_def.property(QStringLiteral("quietFront")).toBool();
            m_title = localized(m_def.property(QStringLiteral("settingsTitle")));
            writeLog(QStringLiteral("carregado: %1 (geração %2)").arg(m_dir).arg(m_gen));
        }
        if (!first) announce();
    }

    // Avisa o app depois que a chamada de agora acabar (quem ouve pode perguntar pelo motor).
    void announce()
    {
        const QString d = m_dir;
        QTimer::singleShot(0, Notifier::instance(), [d]() { emit Notifier::instance()->reloaded(d); });
    }

    void readSpec()
    {
        const QJSValue arr = m_def.property(QStringLiteral("settings"));
        const int n = qMin(40, arr.property(QStringLiteral("length")).toInt());
        static const QStringList kinds = { QStringLiteral("swatches"), QStringLiteral("chips"), QStringLiteral("toggle"), QStringLiteral("slider") };
        for (int i = 0; i < n; ++i) {
            const QJSValue o = arr.property(quint32(i));
            Setting s;
            s.id = o.property(QStringLiteral("id")).toString();
            s.type = o.property(QStringLiteral("type")).toString();
            static const QRegularExpression idRe(QStringLiteral("^[A-Za-z][A-Za-z0-9_]{0,40}$"));
            if (!idRe.match(s.id).hasMatch() || !kinds.contains(s.type)) {
                writeLog(QStringLiteral("Personalizar: item %1 ignorado (id ou tipo)").arg(i));
                continue;
            }
            s.label = localized(o.property(QStringLiteral("label")));
            s.tab = localized(o.property(QStringLiteral("tab"))).left(40);
            s.custom = o.property(QStringLiteral("custom")).toBool();
            s.page = o.property(QStringLiteral("page")).toBool();
            s.enabledBy = o.property(QStringLiteral("enabledBy")).toString();
            {   // showWhen: { idDeUmChips: ["opção", ...] } (só a primeira chave conta)
                QJSValueIterator wi(o.property(QStringLiteral("showWhen")));
                if (wi.hasNext()) {
                    wi.next();
                    if (idRe.match(wi.name()).hasMatch() && wi.name() != s.id) {
                        const QJSValue list = wi.value();
                        const int nw = qMin(24, list.property(QStringLiteral("length")).toInt());
                        for (int k = 0; k < nw; ++k) s.showWhenIn.append(list.property(quint32(k)).toString());
                        if (list.isString()) s.showWhenIn.append(list.toString());
                        if (!s.showWhenIn.isEmpty()) s.showWhen = wi.name();
                    }
                }
            }
            const QJSValue mn = o.property(QStringLiteral("min")), mx = o.property(QStringLiteral("max"));
            if (mn.isNumber()) s.min = mn.toInt();
            if (mx.isNumber()) s.max = qMax(s.min + 1, mx.toInt());
            const QJSValue dv = o.property(QStringLiteral("div")), dc = o.property(QStringLiteral("decimals"));
            if (dv.isNumber() && dv.toNumber() > 0) s.div = dv.toNumber();
            if (dc.isNumber()) s.decimals = qBound(0, dc.toInt(), 3);
            s.suffix = o.property(QStringLiteral("suffix")).isString() ? o.property(QStringLiteral("suffix")).toString().left(8) : QString();
            const QJSValue opts = o.property(QStringLiteral("options"));
            const int no = qMin(24, opts.property(QStringLiteral("length")).toInt());
            for (int k = 0; k < no; ++k) {
                const QJSValue op = opts.property(quint32(k));
                Option x;
                x.id = op.property(QStringLiteral("id")).toString();
                x.label = localized(op.property(QStringLiteral("label")));
                x.color = op.property(QStringLiteral("color")).toString();
                if (!x.id.isEmpty()) s.options.append(x);
            }
            const QJSValue d = o.property(QStringLiteral("default"));
            auto typed = [&s](const QJSValue& x) -> QVariant {
                if (s.type == QLatin1String("toggle")) return x.toBool();
                if (s.type == QLatin1String("slider")) return qBound(s.min, x.isNumber() ? x.toInt() : s.min, s.max);
                return x.isString() ? x.toString() : (s.options.isEmpty() ? QString() : s.options.first().id);
            };
            s.def = typed(d);
            const QJSValue per = o.property(QStringLiteral("per"));
            if (per.isString() && per.toString() != s.id && idRe.match(per.toString()).hasMatch()) {
                s.per = per.toString();
                static const QRegularExpression keyRe(QStringLiteral("^[A-Za-z0-9_]{0,40}$"));
                QJSValueIterator ki(o.property(QStringLiteral("perKey")));
                while (ki.hasNext()) {
                    ki.next();
                    const QString g = ki.value().toString();
                    if (keyRe.match(g).hasMatch()) s.perKey.insert(ki.name(), g);
                }
                QJSValueIterator di(o.property(QStringLiteral("perDefault")));
                while (di.hasNext()) { di.next(); s.perDefault.insert(di.name(), typed(di.value())); }
            }
            m_spec.append(s);
        }
    }

    QJSValue settingsObject()
    {
        if (!m_settingsObj.isObject()) {
            m_settingsObj = m_js->newObject();
            for (const Setting& s : std::as_const(m_spec)) {
                const QVariant v = value(s.id);
                if (s.type == QLatin1String("toggle")) m_settingsObj.setProperty(s.id, v.toBool());
                else if (s.type == QLatin1String("slider")) m_settingsObj.setProperty(s.id, v.toInt());
                else m_settingsObj.setProperty(s.id, v.toString());
            }
        }
        return m_settingsObj;
    }

    void settingsChanged()
    {
        m_settingsObj = QJSValue();
        if (m_js) {
            const QJSValue obj = settingsObject();
            for (auto it = m_insts.begin(); it != m_insts.end(); ++it) it->app.setProperty(QStringLiteral("settings"), obj);
            const QList<int> ids = m_insts.keys();
            for (int id : ids) event(id, QStringLiteral("settings"));
        }
        emit Notifier::instance()->settingsChanged(m_dir);
        if (m_host.repaint) m_host.repaint();
    }

    QJSValue evaluateFile(const QString& rel)
    {
        QFile f(m_dir + QLatin1Char('/') + rel);
        if (!f.open(QIODevice::ReadOnly)) { setError(QStringLiteral("não abriu %1").arg(rel)); return {}; }
        const QString code = QString::fromUtf8(f.readAll());
        f.close();
        const bool outer = m_depth == 0;
        if (outer) m_watchdog->arm(kLoadMs);
        ++m_depth;
        const QJSValue r = m_js->evaluate(code, rel);
        --m_depth;
        const bool fired = outer && m_watchdog->disarm();
        if (fired) { m_js->setInterrupted(false); setError(QStringLiteral("%1 travou ao carregar (laço sem fim?)").arg(rel)); return {}; }
        if (r.isError()) setError(describe(r));
        return r;
    }

    QJSValue call(const QJSValue& fn, const QJSValue& self, const QJSValueList& args, int ms, const QString& what)
    {
        if (!m_error.isEmpty()) return {};
        // chamada dentro de chamada (o roteiro pediu algo ao editor que avisou o roteiro):
        // o vigia é da chamada de fora
        const bool outer = m_depth == 0;
        if (outer) m_watchdog->arm(ms);
        ++m_depth;
        QJSValue fnCopy = fn;
        const QJSValue r = fnCopy.callWithInstance(self, args);
        --m_depth;
        const bool fired = outer && m_watchdog->disarm();
        if (fired || (outer && m_js->isInterrupted())) {
            m_js->setInterrupted(false);
            setError(QStringLiteral("%1() passou de %2 ms e foi cortado").arg(what).arg(ms));
            return {};
        }
        if (r.isError()) setError(QStringLiteral("%1(): %2").arg(what, describe(r)));
        return r;
    }

    static QString describe(const QJSValue& err)
    {
        QString s = err.toString();
        const QJSValue file = err.property(QStringLiteral("fileName"));
        const QJSValue line = err.property(QStringLiteral("lineNumber"));
        if (line.isNumber()) s += QStringLiteral(" (%1, linha %2)").arg(file.isString() ? QFileInfo(file.toString()).fileName() : QStringLiteral("?")).arg(line.toInt());
        return s;
    }

    void setError(const QString& e)
    {
        if (!m_error.isEmpty()) return;
        m_error = e;
        writeLog(QStringLiteral("%1: %2").arg(QFileInfo(m_dir).fileName(), e));
        // o tema parou: ele não segura mais nada no editor
        if (m_host.active && g_liveDir == m_dir) {
            setJitter(false);
            if (m_host.release) m_host.release();
            if (m_host.moveSheet) m_host.moveSheet(0);
            if (m_host.shadowBottom) m_host.shadowBottom(-1);
            if (m_host.scrollbar) m_host.scrollbar(true);
        }
        if (m_gen > 1 || m_loaded) announce();
        // Tropeço de um tema que já vinha rodando bem (um quadro que falhou uma vez, uma
        // engasgada do PC): recarrega sozinho em vez de apagar até alguém clicar em
        // "Tentar de novo". Erro que volta logo (o roteiro quebrado de verdade) fica na tela.
        const bool ranFine = m_loaded && m_clock.isValid() && m_clock.elapsed() > 5000;
        const bool recentRecover = m_recovered.isValid() && m_recovered.elapsed() < 30000;
        if (ranFine && !recentRecover) {
            m_recovered.start();
            writeLog(QStringLiteral("%1: recarregando sozinho depois do erro").arg(QFileInfo(m_dir).fileName()));
            QTimer::singleShot(0, this, [this]() { loadNow(); });
        }
    }

    void fillApp(QJSValue& app, const FrameInfo& f)
    {
        app.setProperty(QStringLiteral("width"), f.W);
        app.setProperty(QStringLiteral("height"), f.H);
        app.setProperty(QStringLiteral("time"), f.time);
        app.setProperty(QStringLiteral("live"), f.live);
        app.setProperty(QStringLiteral("dark"), f.dark);
        app.setProperty(QStringLiteral("hour"), f.hour);
        QJSValue sheet = app.property(QStringLiteral("sheet"));
        if (!sheet.isObject()) { sheet = m_js->newObject(); app.setProperty(QStringLiteral("sheet"), sheet); }
        sheet.setProperty(QStringLiteral("x"), f.sheet.x());
        sheet.setProperty(QStringLiteral("y"), f.sheet.y());
        sheet.setProperty(QStringLiteral("w"), f.sheet.width());
        sheet.setProperty(QStringLiteral("h"), f.sheet.height());
        QJSValue pal = app.property(QStringLiteral("palette"));
        if (!pal.isObject()) { pal = m_js->newObject(); app.setProperty(QStringLiteral("palette"), pal); }
        pal.setProperty(QStringLiteral("app"), f.app.name(QColor::HexArgb));
        pal.setProperty(QStringLiteral("page"), f.page.name(QColor::HexArgb));
        pal.setProperty(QStringLiteral("ink"), f.ink.name(QColor::HexArgb));
        pal.setProperty(QStringLiteral("accent"), f.accent.name(QColor::HexArgb));
    }

    void rect(QJSValue& app, const QString& name, const QRectF& r)
    {
        QJSValue o = app.property(name);
        if (!o.isObject()) { o = m_js->newObject(); app.setProperty(name, o); }
        o.setProperty(QStringLiteral("x"), r.x());
        o.setProperty(QStringLiteral("y"), r.y());
        o.setProperty(QStringLiteral("w"), r.width());
        o.setProperty(QStringLiteral("h"), r.height());
    }

    void fillLive(QJSValue& app, const Live& l)
    {
        QJSValue caret = app.property(QStringLiteral("caret"));
        if (!caret.isObject()) { caret = m_js->newObject(); app.setProperty(QStringLiteral("caret"), caret); }
        caret.setProperty(QStringLiteral("x"), l.caret.x());
        caret.setProperty(QStringLiteral("y"), l.caret.y());
        caret.setProperty(QStringLiteral("h"), l.caret.height());
        caret.setProperty(QStringLiteral("docY"), l.caretDocY);
        app.setProperty(QStringLiteral("scale"), l.scale);
        app.setProperty(QStringLiteral("lineHeight"), l.lineHeight);
        app.setProperty(QStringLiteral("charWidth"), l.charWidth);
        app.setProperty(QStringLiteral("margin"), l.margin);
        app.setProperty(QStringLiteral("sheetShift"), l.sheetShift);
        app.setProperty(QStringLiteral("pageMode"), l.pageMode);
        app.setProperty(QStringLiteral("characterSheet"), l.characterSheet);
        QJSValue sc = app.property(QStringLiteral("scroll"));
        if (!sc.isObject()) { sc = m_js->newObject(); app.setProperty(QStringLiteral("scroll"), sc); }
        sc.setProperty(QStringLiteral("pos"), l.scrollPos);
        sc.setProperty(QStringLiteral("max"), l.scrollMax);
        sc.setProperty(QStringLiteral("page"), l.scrollPage);
        rect(app, QStringLiteral("sheet"), l.sheet);
        rect(app, QStringLiteral("view"), l.view);
        rect(app, QStringLiteral("text"), l.text);
        rect(app, QStringLiteral("editor"), l.editor);
    }

    int m_liveId = -1;
    int m_previewId = -1;
    Live m_live;
    EditorHost m_host;
    FrameInfo m_lastLive;
    bool m_haveLive = false;
    double m_lastLiveAt = 0;
    QString m_dir;
    std::unique_ptr<QJSEngine> m_js;
    std::unique_ptr<Watchdog> m_watchdog;
    Api* m_api = nullptr;
    QJSValue m_def;
    QJSValue m_settingsObj;
    QList<Setting> m_spec;
    bool m_keySounds = false;
    bool m_still = false;        // a mesa não anda: o app não repinta ela a cada quadro
    bool m_quietFront = false;   // a frente só repinta quando o roteiro pede
    QString m_title;
    QString m_error;
    int m_gen = 0;
    int m_nextId = 0;
    int m_depth = 0;
    bool m_loaded = false;
    QElapsedTimer m_clock;
    QElapsedTimer m_recovered;   // a última vez que o tema se recuperou sozinho de um erro
    QHash<int, Inst> m_insts;
    QHash<QString, QImage> m_images;
    QSet<QString> m_included;
    QHash<QString, QVector<QSoundEffect*>> m_sounds;
    QHash<QString, int> m_soundNext;
    QFileSystemWatcher* m_watch = nullptr;
    QTimer* m_reloadTimer = nullptr;
};

void Engine::load()
{
    loadNow();
    m_loaded = true;
}

void Api::theme(const QJSValue& def) { m_e->setDefinition(def); }
QJSValue Api::image(const QString& path) { return m_e->loadImage(path); }
QJSValue Api::canvas(int w, int h) { return m_e->makeCanvas(w, h); }
QJSValue Api::include(const QString& path) { return m_e->includeFile(path); }
void Api::log(const QJSValue& a, const QJSValue& b, const QJSValue& c, const QJSValue& d)
{
    QStringList parts;
    for (const QJSValue& v : { a, b, c, d }) if (!v.isUndefined()) parts << v.toString();
    writeLog(QFileInfo(m_e->dir()).fileName() + QStringLiteral(": ") + parts.join(QLatin1Char(' ')));
}
void Api::sound(const QString& path, double volume) { m_e->playSound(path, volume); }
double Api::now() const { return m_e->now(); }

void EditorApi::lineAt(double y, double below, bool scroll, bool keepTop)
{
    if (m_e->host().lineAt && std::isfinite(y) && std::isfinite(below)) m_e->host().lineAt(y, below, scroll, keepTop);
}
void EditorApi::holdLine(double y, bool scroll) { if (m_e->host().holdLine && std::isfinite(y)) m_e->host().holdLine(y, scroll); }
void EditorApi::release() { if (m_e->host().release) m_e->host().release(); }
void EditorApi::repaint() { if (m_e->host().repaint) m_e->host().repaint(); }
void EditorApi::moveSheet(double dx) { if (m_e->host().moveSheet && std::isfinite(dx)) m_e->host().moveSheet(dx); }
void EditorApi::shadowBottom(double y) { if (m_e->host().shadowBottom && std::isfinite(y)) m_e->host().shadowBottom(y); }
void EditorApi::jitter(bool on) { if (m_e->host().active && g_liveDir == m_e->dir()) setJitter(on); }
void EditorApi::press(const QString& code) { if (m_e->host().press) m_e->host().press(code); }
void EditorApi::type(const QString& text) { if (m_e->host().type && text.size() <= 2000) m_e->host().type(text); }
void EditorApi::scrollTo(double y) { if (m_e->host().scrollTo && std::isfinite(y)) m_e->host().scrollTo(y); }
void EditorApi::repaintDesk() { const QString d = m_e->dir(); QTimer::singleShot(0, Notifier::instance(), [d]() { emit Notifier::instance()->deskDirty(d); }); }
void EditorApi::scrollbar(bool on) { if (m_e->host().scrollbar) m_e->host().scrollbar(on); }
void EditorApi::wake(double seconds) { if (m_e->host().wake && std::isfinite(seconds)) m_e->host().wake(qBound(0.0, seconds, 3600.0)); }

// ---- a camada da mesa ----

class Layer : public AnimBg::Layer {
public:
    explicit Layer(const QString& dir) : m_dir(dir) {}
    ~Layer() override
    {
        if (m_engine && m_id >= 0 && m_engine->generation() == m_gen) m_engine->dropInstance(m_id);
    }
    void init(AnimBg::Ctx& c) override
    {
        m_ctx = &c;
        m_live = c.live;
        ensure();
    }
    void resized(AnimBg::Ctx& c) override { m_ctx = &c; }
    void step(double dt, AnimBg::Ctx& c) override
    {
        m_ctx = &c;
        m_live = c.live;
        m_time += dt;
        if (ensure()) m_engine->step(m_id, dt);
    }
    void paint(QPainter& p, const AnimBg::Pal& pal, AnimBg::Ctx& c) override
    {
        m_ctx = &c;
        m_live = c.live;
        if (!ensure()) return;
        FrameInfo f;
        f.W = c.W;
        f.H = c.H;
        f.live = c.live;
        f.time = m_time;
        f.dark = pal.dark;
        f.hour = c.hour;
        f.app = pal.app;
        f.page = pal.page;
        f.ink = pal.pageInk;
        f.accent = pal.acc;
        if (c.live && m_engine->live().valid) {
            f.sheet = m_engine->live().sheet;
            f.hasLive = true;
            f.liveInfo = m_engine->live();
        } else if (c.live && c.zones.left.width() + c.zones.right.width() > 0 && c.zones.right.left() > c.zones.left.right()) {
            f.sheet = QRectF(c.zones.left.right(), 0, c.zones.right.left() - c.zones.left.right(), c.H);
        } else {
            // a prévia do painel de Temas: folha de 410 a 1076 numa janela de 1440
            f.sheet = QRectF(c.W * (410.0 / 1440.0), c.H * 0.06, c.W * (666.0 / 1440.0), c.H * 0.94);
        }
        if (c.live) {
            m_engine->rememberLiveFrame(f);
            m_engine->setLiveInstance(m_id);
        }
        m_engine->paint(m_id, QStringLiteral("back"), p, f);
    }
    void event(const QString& name) override
    {
        if (ensure()) m_engine->event(m_id, name);
    }

private:
    bool ensure()
    {
        if (QThread::currentThread() != QCoreApplication::instance()->thread()) return false;
        if (!m_engine) m_engine = Engine::forDir(m_dir);
        if (!m_engine->ok()) return false;
        if (m_gen != m_engine->generation() || m_id < 0) {
            m_gen = m_engine->generation();
            m_id = m_engine->createInstance(m_live);
        }
        return m_id >= 0;
    }
    QString m_dir;
    Engine* m_engine = nullptr;
    int m_id = -1;
    int m_gen = -1;
    double m_time = 0;
    bool m_live = false;
    AnimBg::Ctx* m_ctx = nullptr;
};

} // namespace

QString themesRoot()
{
    return QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/script-themes"));
}

std::unique_ptr<AnimBg::Layer> makeLayer(const QString& dir)
{
    return std::make_unique<Layer>(dir);
}

QString lastError(const QString& dir)
{
    if (dir.isEmpty()) return {};
    return Engine::forDir(dir)->error();
}

void setLive(const QString& dir, const Live& live) { if (!dir.isEmpty()) Engine::forDir(dir)->setLive(live); }
bool stillBack(const QString& dir) { return !dir.isEmpty() && Engine::forDir(dir)->still(); }
bool quietFront(const QString& dir) { return !dir.isEmpty() && Engine::forDir(dir)->quietFront(); }

bool hasFront(const QString& dir)
{
    if (dir.isEmpty()) return false;
    Engine* e = Engine::forDir(dir);
    return e->hasMethod(e->liveInstance(), QStringLiteral("front"));
}
void paintFront(const QString& dir, QPainter& p) { if (!dir.isEmpty()) Engine::forDir(dir)->paintFront(p); }
bool tickFront(const QString& dir, double dt) { return !dir.isEmpty() && Engine::forDir(dir)->tick(dt); }
void sendKey(const QString& dir, const Key& k) { if (!dir.isEmpty()) Engine::forDir(dir)->key(k, false); }
void sendKeyUp(const QString& dir, const Key& k) { if (!dir.isEmpty()) Engine::forDir(dir)->key(k, true); }
bool sendPointer(const QString& dir, const Pointer& e) { return !dir.isEmpty() && Engine::forDir(dir)->pointer(e); }
void sendEvent(const QString& dir, const QString& name) { if (!dir.isEmpty()) Engine::forDir(dir)->liveEvent(name); }
void setEditorHost(const QString& dir, const EditorHost& host)
{
    if (dir.isEmpty()) return;
    Engine::forDir(dir)->setHost(host);
    if (!host.active) setJitter(false);
}

bool jitterActive() { return g_jitter; }
bool ownsKeySound() { return !g_liveDir.isEmpty() && Engine::forDir(g_liveDir)->keySounds(); }

QList<Setting> settings(const QString& dir) { return dir.isEmpty() ? QList<Setting>() : Engine::forDir(dir)->settingsSpec(); }
QVariant settingValue(const QString& dir, const QString& id) { return dir.isEmpty() ? QVariant() : Engine::forDir(dir)->value(id); }
void setSettingValue(const QString& dir, const QString& id, const QVariant& value)
{
    if (dir.isEmpty()) return;
    Engine* e = Engine::forDir(dir);
    if (e->value(id) == value) return;
    e->setValue(id, value);
}
void resetSettings(const QString& dir) { if (!dir.isEmpty()) Engine::forDir(dir)->resetValues(); }
bool settingsAtDefault(const QString& dir) { return dir.isEmpty() || Engine::forDir(dir)->atDefault(); }

QString settingsTitle(const QString& dir) { return dir.isEmpty() ? QString() : Engine::forDir(dir)->title(); }

// ---- configurações salvas (presets), 19/12/2026 ----
namespace {
void writePresets(const QString& dir, const QList<Preset>& list)
{
    QJsonArray arr;
    for (const Preset& p : list) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), p.name);
        o.insert(QStringLiteral("values"), QJsonObject::fromVariantMap(p.values));
        arr.append(o);
    }
    QSettings().setValue(Engine::forDir(dir)->presetsKey(), QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    emit Notifier::instance()->presetsChanged(dir);
}
}

QList<Preset> presets(const QString& dir)
{
    QList<Preset> out;
    if (dir.isEmpty()) return out;
    Engine* e = Engine::forDir(dir);
    const QJsonArray arr = QJsonDocument::fromJson(QSettings().value(e->presetsKey()).toString().toUtf8()).array();
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        Preset p;
        p.name = o.value(QStringLiteral("name")).toString();
        p.values = e->normalizedState(o.value(QStringLiteral("values")).toObject().toVariantMap());
        if (!p.name.isEmpty()) out.append(p);
    }
    return out;
}

QString savePreset(const QString& dir, const QString& wanted)
{
    if (dir.isEmpty()) return {};
    QList<Preset> list = presets(dir);
    QString base = wanted.trimmed();
    if (base.isEmpty()) base = QCoreApplication::translate("ScriptTheme", "Configuração %1").arg(list.size() + 1);
    // nome repetido não apaga a outra: ganha um número
    QString name = base;
    auto taken = [&](const QString& n) { for (const Preset& p : list) if (p.name.compare(n, Qt::CaseInsensitive) == 0) return true; return false; };
    for (int i = 2; taken(name); ++i) name = QStringLiteral("%1 (%2)").arg(base).arg(i);
    list.append({ name, Engine::forDir(dir)->fullState() });
    writePresets(dir, list);
    return name;
}

void applyPreset(const QString& dir, const Preset& p)
{
    if (!dir.isEmpty()) Engine::forDir(dir)->applyState(p.values);
}

void removePreset(const QString& dir, int index)
{
    QList<Preset> list = presets(dir);
    if (index < 0 || index >= list.size()) return;
    list.removeAt(index);
    writePresets(dir, list);
}

void insertPreset(const QString& dir, int index, const Preset& p)
{
    QList<Preset> list = presets(dir);
    list.insert(qBound(0, index, int(list.size())), p);
    writePresets(dir, list);
}

int currentPreset(const QString& dir)
{
    if (dir.isEmpty()) return -1;
    const QVariantMap now = Engine::forDir(dir)->fullState();
    const QList<Preset> list = presets(dir);
    for (int i = 0; i < list.size(); ++i) if (list.at(i).values == now) return i;
    return -1;
}

QString stateKey(const QString& dir)
{
    if (dir.isEmpty()) return {};
    Engine* e = Engine::forDir(dir);
    QStringList parts{ QString::number(e->generation()), e->error().isEmpty() ? QStringLiteral("ok") : QStringLiteral("err") };
    for (const Setting& s : e->settingsSpec()) parts << e->value(s.id).toString();
    return parts.join(QLatin1Char('|'));
}

Chrome chrome(const QString& dir)
{
    Chrome c;
    if (dir.isEmpty()) return c;
    const QVariantMap m = Engine::forDir(dir)->chrome();
    const QString look = m.value(QStringLiteral("look")).toString();
    if (look != QLatin1String("tinta") && look != QLatin1String("vidro")) return c;
    c.look = look;
    c.lamp = QColor(m.value(QStringLiteral("lamp")).toString());
    c.paper = QColor(m.value(QStringLiteral("paper")).toString());
    c.ink = QColor(m.value(QStringLiteral("ink")).toString());
    c.side = m.value(QStringLiteral("side")).toString();
    c.sheet = QColor(m.value(QStringLiteral("sheet")).toString());
    if (m.contains(QStringLiteral("cursorLight"))) c.cursorLight = m.value(QStringLiteral("cursorLight")).toDouble();
    if (!(c.cursorLight > 0)) c.cursorLight = 1.0;
    if (!c.lamp.isValid()) c.lamp = QColor(0xff, 0xf1, 0xd9);
    if (!c.paper.isValid()) c.paper = QColor(0xee, 0xe7, 0xd8);
    if (!c.ink.isValid()) c.ink = QColor(0x2b, 0x22, 0x19);
    return c;
}

QString pageColor(const QString& dir)
{
    if (dir.isEmpty()) return {};
    Engine* e = Engine::forDir(dir);
    for (const Setting& s : e->settingsSpec()) {
        if (!s.page) continue;
        const QString v = e->value(s.id).toString();
        for (const Option& o : s.options)
            if (o.id == v) return QColor(o.color).isValid() ? QColor(o.color).name() : QString();
        return QColor(v).isValid() ? QColor(v).name() : QString();
    }
    return {};
}

QString optionLabel(const Setting& s, const QString& value)
{
    for (const Option& o : s.options)
        if (o.id == value || (!o.color.isEmpty() && o.color.compare(value, Qt::CaseInsensitive) == 0)) return o.label;
    return QCoreApplication::translate("ScriptTheme", "personalizada");
}

void paintPreviewFront(const QString& dir, QPainter& p, const Preview& pv)
{
    if (dir.isEmpty() || QThread::currentThread() != QCoreApplication::instance()->thread()) return;
    p.save();
    Engine::forDir(dir)->paintPreview(p, pv);
    p.restore();
}

void reload(const QString& dir) { if (!dir.isEmpty()) Engine::forDir(dir)->reload(); }

Notifier* Notifier::instance()
{
    static Notifier* n = new Notifier;
    return n;
}

QString extractFromZip(const ZipReader& zip, const QString& uuid, QString* error)
{
    QStringList entries;
    for (const QString& n : zip.fileNames())
        if (n.startsWith(kZipFolder) && !n.endsWith(QLatin1Char('/'))) entries << n;
    if (entries.isEmpty()) return {};
    const QString safeId = QString(uuid).remove(QRegularExpression(QStringLiteral("[^A-Za-z0-9-]")));
    if (safeId.isEmpty()) { if (error) *error = QStringLiteral("tema sem identidade"); return {}; }
    const QString dest = themesRoot() + QLatin1Char('/') + safeId;
    // pasta nova a cada importação: um tema reimportado (versão nova) não mistura arquivos velhos
    QDir(dest).removeRecursively();
    for (const QString& n : entries) {
        const QString rel = n.mid(kZipFolder.size());
        if (!safeRelative(rel)) { writeLog(QStringLiteral("pacote: arquivo recusado %1").arg(rel)); continue; }
        bool ok = false;
        const QByteArray bytes = zip.fileData(n, &ok);
        if (!ok) continue;
        const QString path = dest + QLatin1Char('/') + rel;
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) continue;
        f.write(bytes);
        f.close();
    }
    if (!QFileInfo::exists(dest + QStringLiteral("/main.js"))) {
        if (error) *error = QStringLiteral("o roteiro do tema não veio (falta main.js)");
        return {};
    }
    return dest;
}

bool addToZip(ZipWriter& zip, const QString& dir, QString* error)
{
    const QDir base(dir);
    if (!base.exists(QStringLiteral("main.js"))) { if (error) *error = QStringLiteral("a pasta do roteiro não tem main.js"); return false; }
    for (QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
        const QString path = it.next();
        const QString rel = base.relativeFilePath(path);
        if (!safeRelative(rel)) continue;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray bytes = f.readAll();
        f.close();
        const QString suf = QFileInfo(rel).suffix().toLower();
        const bool packed = suf == QLatin1String("png") || suf == QLatin1String("jpg") || suf == QLatin1String("jpeg")
                         || suf == QLatin1String("webp") || suf == QLatin1String("ogg") || suf == QLatin1String("mp3");
        zip.addFile(kZipFolder + rel, bytes, !packed);
    }
    return true;
}

} // namespace ScriptTheme

#include "ScriptTheme.moc"
