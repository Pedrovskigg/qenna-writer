#include "CoverRings.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QHash>
#include <QJSEngine>
#include <QStringList>
#include <QtMath>

#include <cmath>
#include <cstring>

namespace CoverRings {

namespace {

QString tl(const char* s) { return QCoreApplication::translate("QuickCover", s); }

QJSEngine* g_js = nullptr;
bool g_failed = false;

void dropEngine() { delete g_js; g_js = nullptr; }

QJSEngine* engine()
{
    if (g_js || g_failed) return g_js;
    // tudo num texto só: os arquivos dividem as mesmas constantes
    QString code;
    for (const char* f : { "pincel", "aneis", "aneis2", "aneis3" }) {
        QFile file(QStringLiteral(":/cover-rings/%1.js").arg(QLatin1String(f)));
        if (!file.open(QIODevice::ReadOnly)) { qWarning() << "CoverRings: falta" << f; g_failed = true; return nullptr; }
        code += QString::fromUtf8(file.readAll()) + QLatin1Char('\n');
    }
    auto* js = new QJSEngine;
    const QJSValue r = js->evaluate(code, QStringLiteral("cover-rings.js"));
    if (r.isError()) {
        qWarning() << "CoverRings:" << r.toString() << r.property(QStringLiteral("lineNumber")).toInt();
        delete js;
        g_failed = true;
        return nullptr;
    }
    g_js = js;
    qAddPostRoutine(dropEngine);   // antes do fim do aplicativo, não depois
    return g_js;
}

// Arco como o do canvas: ângulos em radianos, sentido horário na tela, com
// uma linha até o começo se o traço já estiver em algum lugar.
void addArc(QPainterPath& p, bool& open, const double* a)
{
    const double cx = a[0], cy = a[1], rx = a[2], ry = a[3], rot = a[4], a0 = a[5];
    const bool ccw = a[7] != 0;
    const double turn = 2 * M_PI;
    double sweep = ccw ? a0 - a[6] : a[6] - a0;
    const bool full = sweep >= turn;
    if (full) sweep = turn;
    else { sweep = std::fmod(sweep, turn); if (sweep < 0) sweep += turn; }
    if (ccw) sweep = -sweep;
    const double cr = std::cos(rot), sr = std::sin(rot);
    auto at = [&](double ux, double uy) {
        const double x = ux * rx, y = uy * ry;
        return QPointF(cx + x * cr - y * sr, cy + x * sr + y * cr);
    };
    const QPointF first = at(std::cos(a0), std::sin(a0));
    if (open) p.lineTo(first); else p.moveTo(first);
    open = true;
    const int n = qMax(1, qCeil(qAbs(sweep) / M_PI_2 - 1e-9));
    const double d = sweep / n, k = 4.0 / 3.0 * std::tan(d / 4);
    for (int i = 0; i < n; ++i) {
        const double t0 = a0 + i * d, t1 = t0 + d;
        const double c0 = std::cos(t0), s0 = std::sin(t0), c1 = std::cos(t1), s1 = std::sin(t1);
        p.cubicTo(at(c0 - k * s0, s0 + k * c0), at(c1 + k * s1, s1 - k * c1), at(c1, s1));
    }
    if (full) p.closeSubpath();
}

const QVector<Ring>& table()
{
    static const QVector<Ring> t = {
        { "runas", QT_TRANSLATE_NOOP("QuickCover", "Runas"), QT_TRANSLATE_NOOP("QuickCover", "Runas"), 30, 12, 48,
          { 0.93, 0.44, "none", "#dff1ff", 26, "#4fa8ff", 1.1, 0, false, 1, true } },
        { "foice", QT_TRANSLATE_NOOP("QuickCover", "Lâmina"), QT_TRANSLATE_NOOP("QuickCover", "Fios em volta"), 3, 0, 10,
          { 0.86, 0.4, "silver", "#ffffff", 0, "#ffffff", 1.1, 0, true, 1, true } },
        { "mostra", QT_TRANSLATE_NOOP("QuickCover", "Mostrador"), QT_TRANSLATE_NOOP("QuickCover", "Marcas"), 12, 6, 24,
          { 1.02, 0.43, "none", "#e5322d", 14, "#ff2a1f", 1, 0, false, 1, true } },
        { "partido", QT_TRANSLATE_NOOP("QuickCover", "Partido"), QT_TRANSLATE_NOOP("QuickCover", "Quebras"), 5, 1, 12,
          { 1.16, 0.42, "none", "#ffffff", 0, "#ffffff", 1, 0, true, 0.92, true } },
        { "fios", QT_TRANSLATE_NOOP("QuickCover", "Fios"), QT_TRANSLATE_NOOP("QuickCover", "Fios"), 9, 1, 22,
          { 1.02, 0.36, "none", "#ffffff", 0, "#ffffff", 1, 0.42, false, 1, true } },
        { "pincel", QT_TRANSLATE_NOOP("QuickCover", "Pincel"), QT_TRANSLATE_NOOP("QuickCover", "Cerdas"), 70, 20, 120,
          { 0.84, 0.36, "none", "#c8261c", 0, "#c8261c", 1, 0, false, 1, false } },
        { "rosacea", QT_TRANSLATE_NOOP("QuickCover", "Rosácea"), QT_TRANSLATE_NOOP("QuickCover", "Pétalas"), 12, 6, 20,
          { 0.98, 0.385, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "astro", QT_TRANSLATE_NOOP("QuickCover", "Astrolábio"), QT_TRANSLATE_NOOP("QuickCover", "Marcas"), 36, 12, 60,
          { 0.96, 0.36, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "raios", QT_TRANSLATE_NOOP("QuickCover", "Sol"), QT_TRANSLATE_NOOP("QuickCover", "Raios"), 24, 8, 48,
          { 1.06, 0.4, "gold", "#ffd98a", 0, "#ffd98a", 1, 0.44, false, 1, true } },
        { "louros", QT_TRANSLATE_NOOP("QuickCover", "Louros"), QT_TRANSLATE_NOOP("QuickCover", "Folhas"), 15, 6, 26,
          { 0.86, 0.425, "copper", "#c87941", 0, "#c87941", 1.15, 0, false, 1, true } },
        { "espinhos", QT_TRANSLATE_NOOP("QuickCover", "Espinhos"), QT_TRANSLATE_NOOP("QuickCover", "Espinhos"), 34, 10, 70,
          { 0.88, 0.445, "emboss", "#e4efe0", 0, "#e4efe0", 1.1, 0, false, 1, true } },
        { "tranca", QT_TRANSLATE_NOOP("QuickCover", "Trançado"), QT_TRANSLATE_NOOP("QuickCover", "Voltas"), 16, 6, 30,
          { 0.93, 0.47, "silver", "#d8dde2", 0, "#d8dde2", 1, 0, false, 1, true } },
        { "luas", QT_TRANSLATE_NOOP("QuickCover", "Luas"), QT_TRANSLATE_NOOP("QuickCover", "Luas"), 12, 4, 20,
          { 0.78, 0.455, "none", "#f4fff9", 12, "#5fe3b0", 1.1, 0, false, 1, true } },
        { "relogio", QT_TRANSLATE_NOOP("QuickCover", "Relógio"), QT_TRANSLATE_NOOP("QuickCover", "Minutos"), 60, 12, 120,
          { 0.88, 0.39, "none", "#ffffff", 0, "#ffffff", 1, 0, false, 0.95, true } },
        { "serpente", QT_TRANSLATE_NOOP("QuickCover", "Serpente"), QT_TRANSLATE_NOOP("QuickCover", "Escamas"), 52, 20, 90,
          { 0.86, 0.455, "gold", "#d4af37", 0, "#d4af37", 1.25, 0, false, 1, true } },
        { "orbitas", QT_TRANSLATE_NOOP("QuickCover", "Órbitas"), QT_TRANSLATE_NOOP("QuickCover", "Órbitas"), 6, 2, 10,
          { 0.9, 0.36, "none", "#ffffff", 7, "#ffb46b", 1.1, 0, false, 1, true } },
        { "selo", QT_TRANSLATE_NOOP("QuickCover", "Selo"), QT_TRANSLATE_NOOP("QuickCover", "Pontas"), 7, 5, 12,
          { 0.92, 0.385, "none", "#ffb08a", 26, "#ff3d14", 1, 0, false, 1, true } },
        { "asas", QT_TRANSLATE_NOOP("QuickCover", "Asas"), QT_TRANSLATE_NOOP("QuickCover", "Penas"), 15, 7, 26,
          { 0.98, 0.41, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "flores", QT_TRANSLATE_NOOP("QuickCover", "Guirlanda"), QT_TRANSLATE_NOOP("QuickCover", "Flores"), 11, 3, 21,
          { 0.92, 0.435, "none", "#fffafa", 0, "#fffafa", 1.1, 0, false, 1, true } },
        { "arabesco", QT_TRANSLATE_NOOP("QuickCover", "Arabesco"), QT_TRANSLATE_NOOP("QuickCover", "Volutas"), 12, 6, 20,
          { 0.88, 0.435, "silver", "#e2e6ea", 0, "#e2e6ea", 1, 0, false, 1, true } },
        { "arvore", QT_TRANSLATE_NOOP("QuickCover", "Árvore"), QT_TRANSLATE_NOOP("QuickCover", "Galhos"), 7, 4, 9,
          { 0.9, 0.385, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "chamas", QT_TRANSLATE_NOOP("QuickCover", "Chamas"), QT_TRANSLATE_NOOP("QuickCover", "Labaredas"), 26, 10, 48,
          { 0.8, 0.445, "none", "#ffb45e", 22, "#ff4a12", 1, 0, false, 1, true } },
        { "engren", QT_TRANSLATE_NOOP("QuickCover", "Engrenagens"), QT_TRANSLATE_NOOP("QuickCover", "Dentes"), 40, 16, 72,
          { 0.94, 0.44, "copper", "#c87941", 0, "#c87941", 1, 0, false, 1, true } },
        { "labir", QT_TRANSLATE_NOOP("QuickCover", "Labirinto"), QT_TRANSLATE_NOOP("QuickCover", "Voltas"), 7, 3, 12,
          { 0.86, 0.385, "none", "#ffffff", 0, "#ffffff", 1, 0, false, 0.95, true } },
        { "digital", QT_TRANSLATE_NOOP("QuickCover", "Digital"), QT_TRANSLATE_NOOP("QuickCover", "Linhas"), 17, 6, 26,
          { 0.8, 0.385, "none", "#eef4f6", 0, "#eef4f6", 1, 0, false, 0.95, true } },
        { "teia", QT_TRANSLATE_NOOP("QuickCover", "Teia"), QT_TRANSLATE_NOOP("QuickCover", "Fios"), 17, 8, 30,
          { 0.9, 0.385, "none", "#efe8ff", 0, "#efe8ff", 1, 0, false, 0.95, true } },
        { "vidro", QT_TRANSLATE_NOOP("QuickCover", "Estilhaços"), QT_TRANSLATE_NOOP("QuickCover", "Cacos"), 34, 14, 64,
          { 0.86, 0.475, "emboss", "#f4f6f8", 0, "#f4f6f8", 1, 0, false, 1, true } },
        { "revoada", QT_TRANSLATE_NOOP("QuickCover", "Revoada"), QT_TRANSLATE_NOOP("QuickCover", "Pássaros"), 30, 8, 60,
          { 0.92, 0.44, "none", "#10151d", 0, "#10151d", 1, 0, false, 1, false } },
        { "partitura", QT_TRANSLATE_NOOP("QuickCover", "Partitura"), QT_TRANSLATE_NOOP("QuickCover", "Notas"), 20, 6, 36,
          { 0.94, 0.445, "none", "#ffe7ae", 5, "#ffb84a", 1.25, 0, false, 1, true } },
        { "corrente", QT_TRANSLATE_NOOP("QuickCover", "Corrente"), QT_TRANSLATE_NOOP("QuickCover", "Elos"), 22, 10, 40,
          { 0.94, 0.455, "silver", "#d8dde2", 0, "#d8dde2", 1, 0, false, 1, true } },
        { "tenta", QT_TRANSLATE_NOOP("QuickCover", "Tentáculos"), QT_TRANSLATE_NOOP("QuickCover", "Braços"), 8, 4, 13,
          { 0.8, 0.455, "custom", "#4f9c86", 0, "#4f9c86", 1, 0, false, 1, true } },
        { "mandala", QT_TRANSLATE_NOOP("QuickCover", "Mandala"), QT_TRANSLATE_NOOP("QuickCover", "Pétalas"), 16, 8, 28,
          { 0.88, 0.385, "none", "#ffffff", 0, "#ffffff", 1, 0, false, 0.96, true } },
        { "constel", QT_TRANSLATE_NOOP("QuickCover", "Constelação"), QT_TRANSLATE_NOOP("QuickCover", "Estrelas"), 70, 0, 220,
          { 0.94, 0.385, "none", "#ffffff", 6, "#ffb27a", 1, 0, false, 0.96, true } },
        { "deco", QT_TRANSLATE_NOOP("QuickCover", "Art déco"), QT_TRANSLATE_NOOP("QuickCover", "Raios"), 72, 24, 120,
          { 0.9, 0.45, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "cristais", QT_TRANSLATE_NOOP("QuickCover", "Cristais"), QT_TRANSLATE_NOOP("QuickCover", "Cristais"), 64, 20, 110,
          { 0.9, 0.44, "none", "#f4fdff", 0, "#f4fdff", 1, 0, false, 1, true } },
        { "pontos", QT_TRANSLATE_NOOP("QuickCover", "Pontos"), QT_TRANSLATE_NOOP("QuickCover", "Pontos por volta"), 64, 24, 110,
          { 0.9, 0.385, "none", "#ff5d8f", 0, "#ff5d8f", 1, 0, false, 1, false } },
        { "espadas", QT_TRANSLATE_NOOP("QuickCover", "Espadas"), QT_TRANSLATE_NOOP("QuickCover", "Espadas"), 16, 4, 28,
          { 0.9, 0.385, "silver", "#d8dde2", 0, "#d8dde2", 1, 0, false, 1, true } },
        { "dragao", QT_TRANSLATE_NOOP("QuickCover", "Dragão"), QT_TRANSLATE_NOOP("QuickCover", "Espinhos"), 40, 14, 70,
          { 0.8, 0.45, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "coroa", QT_TRANSLATE_NOOP("QuickCover", "Coroa"), QT_TRANSLATE_NOOP("QuickCover", "Pontas"), 12, 5, 20,
          { 0.92, 0.445, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "caveiras", QT_TRANSLATE_NOOP("QuickCover", "Caveiras"), QT_TRANSLATE_NOOP("QuickCover", "Caveiras"), 12, 4, 20,
          { 0.94, 0.455, "none", "#f3e9d6", 0, "#f3e9d6", 1, 0, false, 1, true } },
        { "sakura", QT_TRANSLATE_NOOP("QuickCover", "Cerejeira"), QT_TRANSLATE_NOOP("QuickCover", "Flores"), 19, 5, 34,
          { 0.94, 0.375, "none", "#fff0f4", 0, "#fff0f4", 1, 0, false, 1, true } },
        { "cogu", QT_TRANSLATE_NOOP("QuickCover", "Cogumelos"), QT_TRANSLATE_NOOP("QuickCover", "Cogumelos"), 26, 7, 44,
          { 0.94, 0.445, "none", "#fff4d8", 0, "#fff4d8", 1, 0, false, 1, true } },
        { "olhos", QT_TRANSLATE_NOOP("QuickCover", "Olhos"), QT_TRANSLATE_NOOP("QuickCover", "Olhos"), 11, 4, 18,
          { 0.94, 0.44, "none", "#e4ffe9", 8, "#3ddc72", 1, 0, false, 1, true } },
        { "ventos", QT_TRANSLATE_NOOP("QuickCover", "Rosa dos ventos"), QT_TRANSLATE_NOOP("QuickCover", "Marcas"), 32, 8, 72,
          { 0.82, 0.385, "none", "#fff0d0", 0, "#fff0d0", 1, 0, false, 1, true } },
        { "meandro", QT_TRANSLATE_NOOP("QuickCover", "Meandro"), QT_TRANSLATE_NOOP("QuickCover", "Voltas"), 26, 10, 44,
          { 0.86, 0.455, "gold", "#d4af37", 0, "#d4af37", 1, 0, false, 1, true } },
        { "renda", QT_TRANSLATE_NOOP("QuickCover", "Renda"), QT_TRANSLATE_NOOP("QuickCover", "Babados"), 20, 8, 32,
          { 0.94, 0.445, "none", "#ffffff", 0, "#ffffff", 1, 0, false, 1, true } },
        { "sangue", QT_TRANSLATE_NOOP("QuickCover", "Sangue"), QT_TRANSLATE_NOOP("QuickCover", "Escorridos"), 17, 0, 40,
          { 0.88, 0.42, "none", "#a30d15", 0, "#a30d15", 1, 0, false, 1, false } },
        { "portal", QT_TRANSLATE_NOOP("QuickCover", "Portal"), QT_TRANSLATE_NOOP("QuickCover", "Faíscas"), 70, 15, 130,
          { 0.88, 0.37, "none", "#ffd08a", 20, "#ff7a18", 1, 0, false, 1, true } },
        { "horizonte", QT_TRANSLATE_NOOP("QuickCover", "Buraco negro"), QT_TRANSLATE_NOOP("QuickCover", "Linhas do disco"), 44, 10, 90,
          { 0.96, 0.31, "none", "#ffd9a8", 16, "#ff8a2a", 1, 0, false, 1, true } },
        { "circuito", QT_TRANSLATE_NOOP("QuickCover", "Circuito"), QT_TRANSLATE_NOOP("QuickCover", "Trilhas"), 60, 16, 110,
          { 1, 0.445, "none", "#7df5ff", 12, "#12c4d8", 1, 0, false, 1, true } },
        { "glitch", QT_TRANSLATE_NOOP("QuickCover", "Interferência"), QT_TRANSLATE_NOOP("QuickCover", "Cortes"), 24, 3, 60,
          { 0.92, 0.45, "none", "#ffffff", 10, "#ff2f6d", 1, 0, false, 1, true } },
        { "eletrico", QT_TRANSLATE_NOOP("QuickCover", "Elétrico"), QT_TRANSLATE_NOOP("QuickCover", "Raios"), 22, 0, 50,
          { 0.9, 0.38, "none", "#e6f3ff", 24, "#3f8dff", 1, 0, false, 1, true } },
        { "dna", QT_TRANSLATE_NOOP("QuickCover", "DNA"), QT_TRANSLATE_NOOP("QuickCover", "Voltas"), 9, 4, 16,
          { 0.92, 0.455, "none", "#eaf7ff", 0, "#eaf7ff", 1, 0, false, 1, true } },
        { "tambor", QT_TRANSLATE_NOOP("QuickCover", "Tambor"), QT_TRANSLATE_NOOP("QuickCover", "Câmaras"), 6, 5, 9,
          { 0.8, 0.385, "silver", "#d8dde2", 0, "#d8dde2", 1, 0, false, 1, true } },
        { "barbante", QT_TRANSLATE_NOOP("QuickCover", "Barbante"), QT_TRANSLATE_NOOP("QuickCover", "Alfinetes"), 15, 5, 30,
          { 0.98, 0.38, "none", "#e2352c", 0, "#e2352c", 1, 0, false, 1, true } },
        { "freq", QT_TRANSLATE_NOOP("QuickCover", "Frequência"), QT_TRANSLATE_NOOP("QuickCover", "Barras"), 110, 24, 200,
          { 0.86, 0.465, "none", "#ff5a4e", 12, "#ff2a3a", 1, 0, false, 1, true } },
        { "violao", QT_TRANSLATE_NOOP("QuickCover", "Violão"), QT_TRANSLATE_NOOP("QuickCover", "Mosaico"), 48, 16, 90,
          { 0.9, 0.365, "gold", "#d4af37", 0, "#d4af37", 1, 0, true, 1, true } },
        { "gatos", QT_TRANSLATE_NOOP("QuickCover", "Patinhas"), QT_TRANSLATE_NOOP("QuickCover", "Patinhas"), 18, 4, 32,
          { 0.94, 0.485, "none", "#ffffff", 0, "#ffffff", 1, 0, false, 1, true } },
        { "ondas", QT_TRANSLATE_NOOP("QuickCover", "Ondas"), QT_TRANSLATE_NOOP("QuickCover", "Escamas"), 24, 10, 40,
          { 0.94, 0.455, "none", "#f2fbff", 0, "#f2fbff", 1, 0, false, 1, true } },
        { "filme", QT_TRANSLATE_NOOP("QuickCover", "Película"), QT_TRANSLATE_NOOP("QuickCover", "Quadros"), 16, 6, 28,
          { 0.92, 0.455, "none", "#fff1d0", 0, "#fff1d0", 1, 0, false, 1, true } },
    };
    return t;
}

} // namespace

const QVector<Ring>& all() { return table(); }

const Ring* find(const QString& key)
{
    for (const Ring& r : table())
        if (key == QLatin1String(r.key)) return &r;
    return nullptr;
}

const QVector<Group>& groups()
{
    static const QVector<Group> g = {
        { QT_TRANSLATE_NOOP("QuickCover", "Fantasia"),
          { "runas", "selo", "espadas", "dragao", "coroa", "portal", "arvore", "chamas", "cristais", "cogu", "tranca", "asas" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Sombrio"),
          { "foice", "espinhos", "serpente", "sangue", "caveiras", "olhos", "teia", "tenta", "corrente" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Romance e época"),
          { "flores", "sakura", "arabesco", "renda", "louros", "meandro", "rosacea", "mandala", "deco" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Suspense e crime"),
          { "mostra", "relogio", "digital", "labir", "vidro", "tambor", "barbante", "filme" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Céu e viagem"),
          { "raios", "luas", "orbitas", "constel", "horizonte", "astro", "ventos" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Máquinas e ficção científica"),
          { "partido", "engren", "circuito", "glitch", "eletrico", "dna" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Natureza e música"),
          { "revoada", "ondas", "gatos", "partitura", "freq", "violao" } },
        { QT_TRANSLATE_NOOP("QuickCover", "Simples"), { "fios", "pincel", "pontos" } },
    };
    return g;
}

QString name(const QString& key)
{
    const Ring* r = find(key);
    return r ? tl(r->name) : QString();
}

QString countLabel(const QString& key)
{
    const Ring* r = find(key);
    return r ? tl(r->label) : QString();
}

QString groupTitle(const Group& g) { return tl(g.title); }

Art art(const QString& key, double R, double weight, int n)
{
    // os últimos ficam guardados: arrastar a capa não refaz o desenho
    static QHash<QString, Art> cache;
    static QStringList order;
    const QString id = QStringLiteral("%1|%2|%3|%4").arg(key).arg(R, 0, 'f', 2).arg(weight, 0, 'f', 3).arg(n);
    if (const auto it = cache.constFind(id); it != cache.constEnd()) return it.value();

    Art out;
    QJSEngine* js = find(key) ? engine() : nullptr;
    if (!js) return out;
    const QJSValue v = js->globalObject().property(QStringLiteral("__anel")).call({ key, R, weight, n });
    if (v.isError()) {
        qWarning() << "CoverRings:" << key << v.toString() << v.property(QStringLiteral("lineNumber")).toInt();
        return out;
    }
    const QByteArray raw = qjsvalue_cast<QByteArray>(v);
    const int count = int(raw.size() / qsizetype(sizeof(double)));
    QVector<double> d(count);
    if (count) std::memcpy(d.data(), raw.constData(), size_t(count) * sizeof(double));

    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    bool open = false;
    double lastWidth = 1;      // o canvas ignora espessura inválida e fica com a anterior
    auto finite = [&](int from, int k) {
        for (int i = from; i < from + k; ++i) if (!std::isfinite(d.at(i))) return false;
        return true;
    };
    auto emitOp = [&](Op op) {
        if (op.stroke) {
            if (std::isfinite(op.width) && op.width > 0) lastWidth = op.width;
            op.width = lastWidth;
        }
        op.alpha = std::isfinite(op.alpha) && op.alpha >= 0 && op.alpha <= 1 ? op.alpha : 1.0;
        op.path = path;
        if (!path.isEmpty()) {
            if (!op.cut) {
                const double m = op.stroke ? op.width / 2 : 0;
                out.bounds = out.bounds.united(path.boundingRect().adjusted(-m - .01, -m - .01, m + .01, m + .01));
            }
            out.ops.push_back(op);
        }
        path = QPainterPath();
        path.setFillRule(Qt::WindingFill);
        open = false;
    };
    static const int args[] = { 0, 2, 2, 4, 6, 8, 0 };
    for (int i = 0; i < count;) {
        const int c = int(d.at(i++));
        if (c >= 1 && c <= 6) {
            const int k = args[c];
            if (i + k > count) break;
            const double* a = d.constData() + i;
            if (finite(i, k)) {
                if (!open && (c == 2 || c == 3 || c == 4)) { path.moveTo(a[0], a[1]); open = true; }
                if (c == 1) { path.moveTo(a[0], a[1]); open = true; }
                else if (c == 2) path.lineTo(a[0], a[1]);
                else if (c == 3) path.quadTo(a[0], a[1], a[2], a[3]);
                else if (c == 4) path.cubicTo(a[0], a[1], a[2], a[3], a[4], a[5]);
                else if (c == 5) addArc(path, open, a);
                else if (open) path.closeSubpath();
            }
            i += k;
            continue;
        }
        Op op;
        if (c == 10 && i + 3 <= count) { op.stroke = true; op.width = d.at(i); op.alpha = d.at(i + 1); op.round = d.at(i + 2) != 0; i += 3; }
        else if (c == 11 && i < count) { op.alpha = d.at(i); i += 1; }
        else if (c == 12 && i + 2 <= count) { op.cut = op.stroke = true; op.width = d.at(i); op.round = d.at(i + 1) != 0; i += 2; }
        else if (c == 13) op.cut = true;
        else break;
        emitOp(op);
    }
    cache.insert(id, out);
    order << id;
    while (order.size() > 24) cache.remove(order.takeFirst());
    return out;
}

} // namespace CoverRings
