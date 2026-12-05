#include "TypistSound.h"

#include "Typist.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QRandomGenerator>
#include <QSoundEffect>
#include <QStandardPaths>
#include <QUrl>
#include <QtMath>

#include <cmath>
#include <vector>

namespace {

constexpr int kRate = 44100;

struct Synth {
    std::vector<float> buf;
    QRandomGenerator rng{ 11 };
    explicit Synth(double seconds) : buf(size_t(seconds * kRate) + 1, 0.0f) {}

    // Envelope exponencial: sobe em 2 ms até g e cai até sumir em dur.
    static double env(double t, double dur, double g, double attack = 0.002)
    {
        if (t < 0 || t > dur) return 0;
        if (t < attack) return 0.0001 * std::pow(g / 0.0001, t / attack);
        return g * std::pow(0.0001 / g, (t - attack) / qMax(1e-4, dur - attack));
    }

    // Ruído por um passa-faixa (biquad do RBJ), como o BiquadFilter do WebAudio.
    void burst(double t0, double dur, double f, double q, double g, double f1 = -1)
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        const int s0 = int(t0 * kRate), n = int(dur * kRate);
        for (int i = 0; i < n && size_t(s0 + i) < buf.size(); ++i) {
            const double t = double(i) / kRate;
            const double ff = f1 > 0 ? f * std::pow(f1 / f, t / dur) : f;
            const double w0 = 2 * M_PI * ff / kRate, alpha = std::sin(w0) / (2 * q);
            const double a0 = 1 + alpha, b0 = alpha / a0, b2 = -alpha / a0, a1 = -2 * std::cos(w0) / a0, a2 = (1 - alpha) / a0;
            const double x = rng.generateDouble() * 2 - 1;
            const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            buf[size_t(s0 + i)] += float(y * env(t, dur, g));
        }
    }

    // Baque grave: um seno que cai de f0 pra f1.
    void thump(double t0, double f0, double f1, double dur, double g)
    {
        double ph = 0;
        const int s0 = int(t0 * kRate), n = int(dur * kRate);
        for (int i = 0; i < n && size_t(s0 + i) < buf.size(); ++i) {
            const double t = double(i) / kRate;
            const double f = f0 * std::pow(f1 / f0, t / dur);
            ph += 2 * M_PI * f / kRate;
            buf[size_t(s0 + i)] += float(std::sin(ph) * g * std::pow(0.0001 / g, t / dur));
        }
    }

    void tone(double t0, double f, double dur, double g)
    {
        const int s0 = int(t0 * kRate), n = int(dur * kRate);
        for (int i = 0; i < n && size_t(s0 + i) < buf.size(); ++i) {
            const double t = double(i) / kRate;
            buf[size_t(s0 + i)] += float(std::sin(2 * M_PI * f * t) * env(t, dur, g, 0.003));
        }
    }

    bool save(const QString& path) const
    {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return false;
        const quint32 dataBytes = quint32(buf.size() * 2);
        auto u32 = [&](quint32 v) { char b[4] = { char(v), char(v >> 8), char(v >> 16), char(v >> 24) }; f.write(b, 4); };
        auto u16 = [&](quint16 v) { char b[2] = { char(v), char(v >> 8) }; f.write(b, 2); };
        f.write("RIFF", 4); u32(36 + dataBytes); f.write("WAVE", 4);
        f.write("fmt ", 4); u32(16); u16(1); u16(1); u32(kRate); u32(kRate * 2); u16(2); u16(16);
        f.write("data", 4); u32(dataBytes);
        QByteArray pcm(int(dataBytes), Qt::Uninitialized);
        auto* out = reinterpret_cast<qint16*>(pcm.data());
        for (size_t i = 0; i < buf.size(); ++i) out[i] = qint16(qBound(-1.0f, buf[i] * 0.85f, 1.0f) * 32767);
        f.write(pcm);
        return true;
    }
};

} // namespace

TypistSound* TypistSound::instance()
{
    static TypistSound* s = new TypistSound(qApp);
    return s;
}

TypistSound::TypistSound(QObject* parent) : QObject(parent) {}

bool TypistSound::ensure()
{
    if (m_ready) return true;
    if (m_failed) return false;
    m_dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/typist-sounds-v1");
    QDir().mkpath(m_dir);
    auto make = [&](const QString& name, double secs, const std::function<void(Synth&)>& fn) {
        const QString path = m_dir + QLatin1Char('/') + name + QStringLiteral(".wav");
        if (!QFile::exists(path)) {
            Synth s(secs);
            fn(s);
            if (!s.save(path)) return false;
        }
        QVector<QSoundEffect*> pool;
        for (int i = 0; i < 3; ++i) {
            auto* fx = new QSoundEffect(this);
            fx->setSource(QUrl::fromLocalFile(path));
            pool.append(fx);
        }
        m_fx.insert(name, pool);
        return true;
    };
    bool ok = true;
    const double vs[4] = { 0.88, 0.96, 1.04, 1.12 };
    for (int i = 0; i < 4; ++i) {
        const double v = vs[i];
        ok = ok && make(QStringLiteral("key%1").arg(i), 0.14, [v](Synth& s) {
            s.burst(0, 0.035, 2600 * v, 1.2, 0.5);
            s.burst(0.012, 0.05, 5200 * v, 2, 0.17);
            s.thump(0, 170 * v, 70, 0.06, 0.32);
            s.burst(0.05, 0.03, 1400, 1.5, 0.1);
        });
    }
    ok = ok && make(QStringLiteral("space"), 0.12, [](Synth& s) { s.burst(0, 0.06, 900, 1, 0.38); s.thump(0, 110, 55, 0.08, 0.38); });
    ok = ok && make(QStringLiteral("back"), 0.08, [](Synth& s) { s.burst(0, 0.03, 1800, 1.5, 0.22); s.thump(0, 140, 70, 0.05, 0.18); });
    ok = ok && make(QStringLiteral("bell"), 1.4, [](Synth& s) {
        s.tone(0, 2350, 1.3, 0.22);
        s.tone(0, 2350 * 2.71, 0.55, 0.07);
        s.tone(0, 2350 * 5.1, 0.28, 0.03);
    });
    for (bool shortRun : { false, true }) {
        const double D = shortRun ? 0.28 : 0.42;
        ok = ok && make(shortRun ? QStringLiteral("retShort") : QStringLiteral("ret"), D + 0.14, [D](Synth& s) {
            for (int i = 0; i < 3; ++i) s.burst(0.02 + i * 0.035, 0.02, 3200, 3, 0.22);
            s.burst(0, D, 500, 3, 0.16, 1800);
            s.burst(D, 0.05, 1200, 1, 0.45);
            s.thump(D, 120, 50, 0.1, 0.45);
        });
    }
    m_ready = ok;
    m_failed = !ok;
    return ok;
}

void TypistSound::play(const QString& name)
{
    const Typist::Look l = Typist::look();
    if (!l.sound || l.volume <= 0) return;
    if (!ensure()) return;
    auto it = m_fx.find(name);
    if (it == m_fx.end() || it->isEmpty()) return;
    int& n = m_next[name];
    QSoundEffect* fx = it->at(n % it->size());
    ++n;
    fx->setVolume(l.volume / 100.0);
    fx->play();
}

void TypistSound::key()
{
    m_keyVariant = (m_keyVariant + 1 + int(QRandomGenerator::global()->bounded(3))) % 4;
    play(QStringLiteral("key%1").arg(m_keyVariant));
}
void TypistSound::space() { play(QStringLiteral("space")); }
void TypistSound::back() { play(QStringLiteral("back")); }
void TypistSound::bell() { play(QStringLiteral("bell")); }
void TypistSound::carriageReturn(bool shortRun) { play(shortRun ? QStringLiteral("retShort") : QStringLiteral("ret")); }
