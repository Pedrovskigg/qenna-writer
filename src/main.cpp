#include <QApplication>
#include "PerfProbe.h"
#include "carto/CartoGl.h"
#include "AppPaths.h"
#include "TrechoFont.h"
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include "UiScale.h"
#include "WhatsNewDialog.h"
#include <QSplashScreen>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QTranslator>
#include <QVector>
#include <QtMath>

#include "CrashLogger.h"
#include "MainWindow.h"
#include "QuickCover.h"
#include "WindowChrome.h"
#include "Theme.h"
#include "Typist.h"
#include "TypistOverlay.h"
#include "SpellEditor.h"
#include "ThemesPanel.h"
#include "A11y.h"
#include "StatsPanel.h"
#include <QTextDocument>
#include <QHelpEvent>
#include <QToolTip>
#include "SettingsPanel.h"
#include <QAbstractItemView>
#include <QComboBox>
#include <memory>
#include <functional>
#include "SpellChecker.h"
#include "LousaScene.h"
#include <QMouseEvent>
#include <QToolButton>
#include <QAbstractButton>
#include <QListWidget>
#include <QTextBrowser>
#include "HelpPanel.h"
#include "BackupService.h"
#include "GanchoFios.h"
#include "StatsPartitura.h"
#include "ScreenplayBreakdown.h"
#include <QTextEdit>
#include "LousaView.h"
#include "LousaTypes.h"
#include "MapPinsStore.h"
#include "MapView.h"
#include <QAccessible>
#include <QFile>
#include <QTextStream>
#include <QKeyEvent>
#include "ManuscriptPanel.h"
#include "ColorVision.h"
#include "DocCache.h"
#include <QPushButton>
#include "EditorHost.h"
#include "ProjectModel.h"
#include <QTextBlock>

namespace {

// Subfamílias de tamanho óptico (ex: "Bodoni Moda 11pt", "Bodoni Moda 11pt Black")
// são registradas como famílias separadas pelo Qt mas são inúteis no picker —
// a família base ("Bodoni Moda") já cobre todos os pesos via variable font.
const QRegularExpression kOpticalSizeRe(QStringLiteral("\\d+pt"));

// Splash animada: o Q surge sozinho no centro, desliza pro lugar dele e as
// outras letras saem de trás dele, uma depois da outra, até formar QENNA; no
// fim, um reflexo de luz atravessa o logo. No caminho, cada letra vai trocando
// de mundo em cortes secos (os mundos do Q do menu), como a vinheta da Marvel,
// até assentar na arte dela; e o logo, que nasce em preto e branco, vai
// ganhando cor. kSplashMinMs é o tempo mínimo total na tela: o
// Qenna carrega rápido, e sem ele o logo montado apareceria por um piscar
// antes da janela assumir.
constexpr int kSplashQFadeMs = 285;      // Q aparecendo sozinho
constexpr int kSplashQAloneMs = 250;     // Q parado sozinho antes de abrir caminho
constexpr int kSplashSlideStartMs = kSplashQFadeMs + kSplashQAloneMs;
constexpr int kSplashQSlideMs = 1550;    // Q indo do centro pra ponta esquerda, sem pressa
constexpr int kSplashSlideMs = 780;      // viagem de cada letra
constexpr int kSplashStaggerMs = 65;     // atraso entre uma letra e a próxima
constexpr int kSplashShineGapMs = 60;    // respiro entre a última letra e o brilho
constexpr int kSplashShineMs = 450;      // reflexo de luz atravessando o logo
constexpr int kSplashColorEndMs = 1850;  // cor cheia um pouco antes do logo terminar de montar
constexpr int kSplashSettleMs = 1640;    // o Q para de piscar e assenta na arte dele...
constexpr int kSplashSettleStepMs = 95;  // ...e cada letra seguinte um pouco depois, em onda
constexpr int kSplashMinMs = 2675;
constexpr int kSplashFrameMs = 16;
constexpr qreal kSplashLetterDpr = 2.0;  // as letras vêm em 2x: nítidas em tela com zoom
constexpr qreal kSplashGap = 5.5;        // espaço entre letras, em px lógicos

struct SplashLetter {
    QPixmap color;           // arte da letra, 2x
    QPixmap gray;
    QSizeF size;             // px lógicos
    QStringList worlds;      // mundos que piscam, já na ordem de exibição
    QVector<qreal> cuts;     // instante de cada corte
    int settleMs = 0;
    int cachedWorld = -1;    // só o mundo da vez fica decodificado
    QPixmap worldColor;
    QPixmap worldGray;
};

struct SplashLetters {
    QVector<SplashLetter> letters; // Q, E, N, N, A
    QVector<qreal> finalX;
    QSizeF size;                   // logo montado, em px lógicos
};

// Preto e branco preservando o alpha (as letras são recortadas). Os pesos são
// os do saturate() do CSS: a prévia aprovada foi feita no navegador.
QPixmap grayscaled(const QImage &source)
{
    QImage img = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < img.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QRgb p = line[x];
            const int g = (54 * qRed(p) + 183 * qGreen(p) + 19 * qBlue(p)) >> 8;
            line[x] = qRgba(g, g, g, qAlpha(p));
        }
    }
    return QPixmap::fromImage(img);
}

// Cortes secos que vão desacelerando: rápidos no começo, cada mundo durando
// mais conforme a letra chega perto de assentar.
QVector<qreal> splashCuts(int startMs, int settleMs)
{
    QVector<qreal> cuts;
    for (qreal t = startMs; t < settleMs;) {
        cuts.append(t);
        const qreal p = (t - startMs) / qreal(settleMs - startMs);
        t += 55 + 150 * p * p;
    }
    return cuts;
}

SplashLetters loadSplashLetters()
{
    SplashLetters s;
    qreal x = 0;
    qreal h = 0;
    int i = 0;
    for (const char *name : {"q", "e", "n1", "n2", "a"}) {
        SplashLetter l;
        const QImage art(QStringLiteral(":/app/splash-letters/%1.png").arg(QLatin1String(name)));
        l.color = QPixmap::fromImage(art);
        l.color.setDevicePixelRatio(kSplashLetterDpr);
        l.gray = grayscaled(art);
        l.gray.setDevicePixelRatio(kSplashLetterDpr);
        l.size = l.color.deviceIndependentSize();

        const QString worldsDir = QStringLiteral(":/app/splash-worlds/%1/").arg(QLatin1String(name));
        for (const QString &file : QDir(worldsDir).entryList(QDir::Files, QDir::Name))
            l.worlds.append(worldsDir + file);
        // O Q já nasce piscando; as outras começam assim que saem de trás dele.
        const int startMs = i == 0 ? 0 : kSplashSlideStartMs + kSplashStaggerMs * (i - 1);
        l.settleMs = kSplashSettleMs + kSplashSettleStepMs * i;
        l.cuts = splashCuts(startMs, l.settleMs);

        if (!s.letters.isEmpty()) x += kSplashGap;
        s.finalX.append(x);
        x += l.size.width();
        h = qMax(h, l.size.height());
        s.letters.append(l);
        ++i;
    }
    s.size = QSizeF(x, h);
    return s;
}

int splashLettersDoneMs(const SplashLetters &s)
{
    return qMax(kSplashSlideStartMs + kSplashQSlideMs,
                kSplashSlideStartMs + kSplashStaggerMs * int(s.letters.size() - 2) + kSplashSlideMs);
}

int splashAnimationMs(const SplashLetters &s)
{
    return splashLettersDoneMs(s) + kSplashShineGapMs + kSplashShineMs;
}

// Pinta a letra no instante: um mundo enquanto pisca, a arte dela depois de
// assentar, misturando a versão cinza com a colorida na proporção da cor (a
// mesma conta do saturate() do CSS). A mistura é feita num pixmap à parte pra
// que a opacidade de entrada da letra caia sobre o resultado: compondo direto
// no quadro, as bordas anti-aliased somariam opacidade e ganhariam halo.
// Cada mundo só é decodificado quando o corte dele chega: aparece por ~100 ms,
// e carregar os 76 antes atrasaria a abertura no PC fraco.
void paintSplashLetter(QPainter &painter, SplashLetter &l, int index, int elapsedMs,
                       const QPointF &pos, qreal color, qreal dpr)
{
    const QPixmap *colorArt = &l.color;
    const QPixmap *grayArt = &l.gray;
    if (!l.worlds.isEmpty() && !l.cuts.isEmpty()
        && elapsedMs >= l.cuts.first() && elapsedMs < l.settleMs) {
        int n = 0;
        while (n + 1 < l.cuts.size() && l.cuts.at(n + 1) <= elapsedMs) ++n;
        const int world = (n + index * 3) % int(l.worlds.size());
        if (world != l.cachedWorld) {
            l.worldColor = QPixmap(l.worlds.at(world));
            l.worldGray = QPixmap();
            l.cachedWorld = world;
        }
        if (color < 1 && l.worldGray.isNull())
            l.worldGray = grayscaled(l.worldColor.toImage());
        colorArt = &l.worldColor;
        grayArt = &l.worldGray;
    }

    const QRectF target(pos, l.size);
    if (color >= 1 || color <= 0) {
        const QPixmap &art = color >= 1 ? *colorArt : *grayArt;
        painter.drawPixmap(target, art, QRectF(art.rect()));
        return;
    }
    QPixmap mixed(qCeil(l.size.width() * dpr), qCeil(l.size.height() * dpr));
    mixed.setDevicePixelRatio(dpr);
    mixed.fill(Qt::transparent);
    {
        QPainter p(&mixed);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF local(QPointF(0, 0), l.size);
        p.drawPixmap(local, *grayArt, QRectF(grayArt->rect()));
        p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        p.setOpacity(color);
        p.drawPixmap(local, *colorArt, QRectF(colorArt->rect()));
    }
    painter.drawPixmap(QRectF(pos, mixed.deviceIndependentSize()), mixed, QRectF(mixed.rect()));
}

QPixmap splashFrame(SplashLetters &s, int elapsedMs, qreal dpr)
{
    QPixmap frame(qCeil(s.size.width() * dpr), qCeil(s.size.height() * dpr));
    frame.setDevicePixelRatio(dpr);
    frame.fill(Qt::transparent);
    if (s.letters.isEmpty()) return frame;

    const QEasingCurve slide(QEasingCurve::OutCubic);
    auto progress = [elapsedMs](int startMs, int durationMs) {
        return qBound(qreal(0), (elapsedMs - startMs) / qreal(durationMs), qreal(1));
    };
    // A cor começa a entrar assim que o Q termina de surgir e chega mais
    // depressa no começo: o cinza é só a largada.
    const qreal color = qSin(M_PI / 2 * progress(kSplashQFadeMs, kSplashColorEndMs - kSplashQFadeMs));

    // Q: parte do centro do logo e termina na ponta esquerda.
    const QSizeF qSize = s.letters.first().size;
    const qreal qStartX = (s.size.width() - qSize.width()) / 2;
    auto qXAt = [&](int ms) {
        const qreal p = qBound(qreal(0), (ms - kSplashSlideStartMs) / qreal(kSplashQSlideMs), qreal(1));
        return qStartX + (s.finalX.first() - qStartX) * slide.valueForProgress(p);
    };

    QPainter painter(&frame);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    // De trás pra frente: o A é a camada mais funda e o Q fica por cima de
    // todas, então cada letra sai literalmente de trás das anteriores.
    for (int i = int(s.letters.size()) - 1; i >= 1; --i) {
        const int startMs = kSplashSlideStartMs + kSplashStaggerMs * (i - 1);
        const qreal p = progress(startMs, kSplashSlideMs);
        if (p <= 0) continue;
        const qreal width = s.letters.at(i).size.width();
        // Nasce escondida atrás de onde o Q está no instante em que sai.
        const qreal fromX = qXAt(startMs) + (qSize.width() - width) / 2;
        const qreal x = fromX + (s.finalX.at(i) - fromX) * slide.valueForProgress(p);
        // Acende no começo da viagem: atrás do Q ela ainda espiaria pelos
        // cantos arredondados e pelo miolo dele.
        painter.setOpacity(QEasingCurve(QEasingCurve::InOutQuad).valueForProgress(qMin(qreal(1), p / qreal(0.3))));
        paintSplashLetter(painter, s.letters[i], i, elapsedMs, QPointF(x, 0), color, dpr);
    }

    painter.setOpacity(QEasingCurve(QEasingCurve::OutQuad).valueForProgress(progress(0, kSplashQFadeMs)));
    paintSplashLetter(painter, s.letters[0], 0, elapsedMs, QPointF(qXAt(elapsedMs), 0), color, dpr);

    // Logo montado: um reflexo de luz inclinado atravessa da esquerda pra
    // direita, como num letreiro. SourceAtop pinta só onde já tem letra, sem
    // mexer na transparência em volta. Acaba antes do carregamento, que
    // congela o quadro: o que fica parado na tela é o logo limpo.
    const qreal shine = progress(splashLettersDoneMs(s) + kSplashShineGapMs, kSplashShineMs);
    if (shine > 0 && shine < 1) {
        const qreal band = 150;
        const qreal cx = -band + (s.size.width() + 2 * band)
                       * QEasingCurve(QEasingCurve::InOutSine).valueForProgress(shine);
        const QPointF center(cx, s.size.height() / 2);
        const QPointF along = QPointF(1, 0.36) * (band / qSqrt(1 + 0.36 * 0.36));
        QLinearGradient light(center - along, center + along);
        light.setColorAt(0, QColor(255, 248, 230, 0));
        light.setColorAt(0.5, QColor(255, 248, 230, 125));
        light.setColorAt(1, QColor(255, 248, 230, 0));
        painter.setOpacity(1);
        painter.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        painter.fillRect(QRectF(0, 0, s.size.width(), s.size.height()), light);
    }
    return frame;
}

// Tarja preta atrás do logo, do Q ao A. Não existe no começo: nasce como uma
// linha fina no centro, se estica até as pontas e depois abre pra cima e pra
// baixo, devagar, inteira no último quadro da animação. O logo é
// montado no pixmap dele e só depois vai pra cima da tarja: o reflexo usa
// SourceAtop e, pintado direto sobre o preto, cobriria a tarja inteira.
constexpr qreal kSplashBandPadX = 24;  // folga da tarja além do Q e do A
constexpr qreal kSplashBandPadY = 48;  // folga da tarja acima e abaixo do logo
constexpr qreal kSplashBandLine = 2;   // espessura da linha em que ela nasce
constexpr qreal kSplashBandSpread = 0.4; // fração do tempo da linha se esticando
constexpr int kSplashBandInMs = 1300;  // a linha aparece aqui
// Tamanho da splash na tela. Tudo acima é medido no tamanho cheio das letras;
// a escala só entra aqui, com o logo já desenhado na resolução final.
constexpr qreal kSplashScale = 0.65;

QPixmap splashCanvasFrame(SplashLetters &s, int elapsedMs, qreal dpr)
{
    const QSizeF canvas(s.size.width() + 2 * kSplashBandPadX, s.size.height() + 2 * kSplashBandPadY);
    QPixmap frame(qCeil(canvas.width() * kSplashScale * dpr), qCeil(canvas.height() * kSplashScale * dpr));
    frame.setDevicePixelRatio(dpr);
    frame.fill(Qt::transparent);

    const QPixmap logo = splashFrame(s, elapsedMs, dpr * kSplashScale);
    QPainter painter(&frame);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.scale(kSplashScale, kSplashScale);
    const int endMs = splashAnimationMs(s);
    const qreal band = qBound(qreal(0), (elapsedMs - kSplashBandInMs) / qreal(endMs - kSplashBandInMs), qreal(1));
    if (band > 0) {
        const qreal wide = QEasingCurve(QEasingCurve::InOutSine)
            .valueForProgress(qMin(qreal(1), band / kSplashBandSpread));
        const qreal tall = QEasingCurve(QEasingCurve::InOutSine)
            .valueForProgress(qMax(qreal(0), (band - kSplashBandSpread) / (1 - kSplashBandSpread)));
        const qreal w = canvas.width() * wide;
        const qreal h = kSplashBandLine + (canvas.height() - kSplashBandLine) * tall;
        painter.fillRect(QRectF((canvas.width() - w) / 2, (canvas.height() - h) / 2, w, h), Qt::black);
    }
    const QPointF at(kSplashBandPadX, kSplashBandPadY);
    painter.drawPixmap(QRectF(at, logo.deviceIndependentSize()), logo, QRectF(logo.rect()));
    return frame;
}

QStringList registerCustomFonts()
{
    QString fontsDir = appAssetsDir() + QStringLiteral("/fonts");
    if (!QDir(fontsDir).exists()) {
        fontsDir = QString::fromUtf8(DEV_ASSETS_DIR) + QStringLiteral("/fonts");
    }
    if (!QDir(fontsDir).exists()) {
        return {};
    }

    QSet<QString> families;
    QDirIterator it(fontsDir,
                    {QStringLiteral("*.ttf"), QStringLiteral("*.otf")},
                    QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const int id = QFontDatabase::addApplicationFont(path);
        if (id != -1) {
            for (const QString &family : QFontDatabase::applicationFontFamilies(id)) {
                if (kOpticalSizeRe.match(family).hasMatch()) continue;
                families.insert(family);
                TrechoFont::appFontFiles()[family.toLower()].append(path);
            }
        }
    }
    QStringList result = families.values();
    result.sort(Qt::CaseInsensitive);
    return result;
}

// Quotes.cpp cacheia o ciclo embaralhado como texto bruto (não traduzido) em
// QSettings, pra persistir entre sessões — ver Quotes::next(). Esse cache
// carrega o nome do app dentro do próprio texto de vários quotes, então
// arrastar essas duas chaves de um rebrand pro outro deixaria quotes com o
// nome antigo grudado no texto até o cache expirar sozinho. As duas
// migrações abaixo pulam essas chaves de propósito, forçando o ciclo a ser
// regerado do zero (com o texto atual) assim que uma migração acontece.
const QSet<QString> kQuoteCacheKeysToSkip = {
    QStringLiteral("quotes/cycle"),
    QStringLiteral("quotes/pointer"),
};

// Migração única do rebranding Mira Writing → Qiyva Writer: copia todas as
// chaves do registro antigo (HKCU\Software\Mira Writing\Mira Writing) pra
// chave nova, preservando tema, idioma, progresso do contador de palavras,
// projetos recentes, etc. Idempotente — roda uma vez só, marcada por flag
// na chave nova. Não mexe em logs de crash (dado de baixo valor).
void migrateSettingsFromMira()
{
    QSettings newSettings(QStringLiteral("Qiyva Writer"), QStringLiteral("Qiyva Writer"));
    if (newSettings.value(QStringLiteral("migratedFromMira"), false).toBool())
        return;

    QSettings oldSettings(QStringLiteral("Mira Writing"), QStringLiteral("Mira Writing"));
    const QStringList keys = oldSettings.allKeys();
    for (const QString &key : keys) {
        if (kQuoteCacheKeysToSkip.contains(key)) continue;
        newSettings.setValue(key, oldSettings.value(key));
    }
    newSettings.setValue(QStringLiteral("migratedFromMira"), true);
}

// Migração única do rebranding Qiyva Writer → Qenna Writer: mesmo esquema da
// migração acima, mas partindo da chave "Qiyva Writer" (que só existiu por
// pouco tempo em produção). Roda depois da migração de Mira, então cobre os
// dois saltos possíveis (Mira→Qenna direto, ou Mira→Qiyva→Qenna).
void migrateSettingsFromQiyva()
{
    QSettings newSettings(QStringLiteral("Qenna Writer"), QStringLiteral("Qenna Writer"));
    if (newSettings.value(QStringLiteral("migratedFromQiyva"), false).toBool())
        return;

    QSettings oldSettings(QStringLiteral("Qiyva Writer"), QStringLiteral("Qiyva Writer"));
    const QStringList keys = oldSettings.allKeys();
    for (const QString &key : keys) {
        if (kQuoteCacheKeysToSkip.contains(key)) continue;
        newSettings.setValue(key, oldSettings.value(key));
    }
    newSettings.setValue(QStringLiteral("migratedFromQiyva"), true);
}

// Todo tooltip do Qt (QTipLabel, objectName "qtooltip_label") ganha um estilo
// PRÓPRIO com as cores do tema na hora de aparecer. Sem isso, um painel com
// "background: transparent" sem seletor (tem dezenas no app) cascateia até a
// etiqueta do tooltip, que fica transparente: o Windows pinta preto por baixo
// e o texto sai na cor do tema (ilegível em tema claro). Estilo do próprio
// widget ganha de qualquer estilo herdado.
class TooltipThemeFilter : public QObject {
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() != QEvent::Show || o->objectName() != QLatin1String("qtooltip_label")) return false;
        auto* w = qobject_cast<QWidget*>(o);
        if (!w) return false;
        QColor bg = Theme::toColor(Theme::panelBackground());
        bg.setAlpha(255);
        const QString qss = Theme::qss(QStringLiteral(
            "* { background-color: %1; color: %2; border: 1px solid %3;"
            " border-radius: @radius-control; padding: 4px 8px; }"))
            .arg(bg.name(), Theme::textPrimary(), Theme::panelBorder());
        if (w->styleSheet() != qss) w->setStyleSheet(qss);
        return false;
    }
};

// O sistema fala "en_US", "es_MX", "pt_PT"; o app só conhece estes códigos. O
// QTranslator acha o qenna_en a partir de "en_US" sozinho, mas o código cru ia
// pra app/language, e o combo de idioma (que procura "en") caía no primeiro da
// lista: "Português (BR)" com a interface inteira em inglês.
QString appLanguageCode(const QString &code)
{
    static const QStringList known = {
        QStringLiteral("pt_BR"), QStringLiteral("en"), QStringLiteral("es"),
        QStringLiteral("it"), QStringLiteral("fr") };
    if (known.contains(code)) return code;
    if (code.startsWith(QLatin1String("pt"))) return QStringLiteral("pt_BR");
    const QString two = code.left(2);
    return known.contains(two) ? two : QString();
}

// Teste de fumaça (compilação do macOS na nuvem): com QENNA_SMOKE=<pasta>, o
// app fotografa o Main Menu, aciona a Nova ideia e fotografa o editor. Sem a
// variável, nada disso existe.
void grabTopLevels(const QString &dir, const QString &tag)
{
    QDir().mkpath(dir);
    int i = 0;
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (!w->isVisible() || w->width() < 50) continue;
        const QString file = QStringLiteral("%1/%2-%3-%4.png")
            .arg(dir, tag, QString::number(i++), QString::fromLatin1(w->metaObject()->className()));
        w->grab().save(file);
        qInfo("smoke: %s %dx%d", qPrintable(file), w->width(), w->height());
    }
}

// QENNA_SMOKE_TYPIST=1: aplica o Penina Typist, datilografa um texto e
// fotografa a máquina batendo, parada, abaixada, sem as letras tortinhas e
// com outro Personalizar.
SpellEditor *smokeEditor()
{
    SpellEditor *best = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        for (SpellEditor *e : top->findChildren<SpellEditor *>())
            if (e->isVisible() && (!best || e->width() > best->width())) best = e;
    return best;
}

void smokeType(const QString &text, int i, std::function<void(int)> onChar, std::function<void()> done)
{
    if (i >= text.size()) { done(); return; }
    SpellEditor *e = smokeEditor();
    if (!e) { qInfo("smoke: editor NAO achado"); done(); return; }
    const QChar ch = text.at(i);
    const bool enter = ch == QChar(0x0A);
    const int key = enter ? int(Qt::Key_Return) : ch == QLatin1Char(' ') ? int(Qt::Key_Space)
                  : ch.toUpper().unicode() < 128 ? int(ch.toUpper().unicode()) : int(Qt::Key_unknown);
    const QString tx = enter ? QString(QChar(0x0D)) : QString(ch);
    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, tx);
    QApplication::sendEvent(e, &press);
    if (onChar) onChar(i);
    QTimer::singleShot(25, qApp, [=]() {
        if (SpellEditor *e2 = smokeEditor()) {
            QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, tx);
            QApplication::sendEvent(e2, &release);
        }
        QTimer::singleShot(30, qApp, [=]() { smokeType(text, i + 1, onChar, done); });
    });
}

void runTypistSmoke(const QString &dir)
{
    // QENNA_SMOKE_TYPIST_MODE=head|machine: quem anda nas fotos 3 a 7
    const QString mode = qEnvironmentVariable("QENNA_SMOKE_TYPIST_MODE");
    if (!mode.isEmpty()) {
        Typist::Look l = Typist::look();
        l.mode = mode;
        Typist::setLook(l);
    }
    Theme::Manager::instance()->setCurrent(Typist::kThemeId);
    QTimer::singleShot(2500, qApp, [dir]() {
        grabTopLevels(dir, QStringLiteral("3-typist-vazio"));
        if (SpellEditor *e = smokeEditor()) e->setFocus();
        const QString nl(QChar(0x0A));
        const QString text = QStringLiteral("Era uma vez uma máquina de escrever que chegou aos cem downloads.") + nl
            + QStringLiteral("Ela batia cada letra com vontade, e a campainha tocava no fim da linha "
                             "como se dissesse: mais uma.") + nl + QStringLiteral("E o carro voltava.");
        smokeType(text, 0, [dir](int i) {
            if (i == 40) QTimer::singleShot(30, qApp, [dir]() { grabTopLevels(dir, QStringLiteral("4-batendo")); });
        }, [dir]() {
            QTimer::singleShot(600, qApp, [dir]() {
                grabTopLevels(dir, QStringLiteral("5-escrito"));
                QTimer::singleShot(4200, qApp, [dir]() {
                    grabTopLevels(dir, QStringLiteral("6-abaixada"));
                    Typist::Look l = Typist::look();
                    l.jitter = false;
                    Typist::setLook(l);
                    QTimer::singleShot(1500, qApp, [dir]() {
                        grabTopLevels(dir, QStringLiteral("7-retinho"));
                        Typist::Look l2 = Typist::look();
                        l2.jitter = true;
                        l2.machine = QStringLiteral("#409492");
                        l2.desk = QStringLiteral("oak");
                        l2.window = QStringLiteral("night");
                        l2.wall = QStringLiteral("brick");
                        l2.paper = QStringLiteral("#fbfaf6");
                        l2.mode = QStringLiteral("machine");
                        Typist::setLook(l2);
                        QTimer::singleShot(1500, qApp, [dir]() {
                            smokeType(QStringLiteral(" Outra cor."), 0, nullptr, [dir]() {
                                QTimer::singleShot(600, qApp, [dir]() {
                                    grabTopLevels(dir, QStringLiteral("8-variante"));
                                    // a ficha toma o lugar da folha: a máquina sai e volta
                                    TypistOverlay *ov = nullptr;
                                    for (QWidget *w : QApplication::topLevelWidgets())
                                        if (!ov) ov = w->findChild<TypistOverlay *>();
                                    if (ov) {
                                        ov->setSuspended(true);
                                        QApplication::processEvents();
                                        grabTopLevels(dir, QStringLiteral("8b-suspensa"));
                                        ov->setSuspended(false);
                                        QApplication::processEvents();
                                        grabTopLevels(dir, QStringLiteral("8c-voltou"));
                                    }
                                    // o Personalizar no painel de Temas
                                    QWidget *mw = nullptr;
                                    for (QWidget *w : QApplication::topLevelWidgets())
                                        if (w->isVisible() && w->inherits("MainWindow")) mw = w;
                                    auto *tp = new ThemesPanel(mw);
                                    tp->resize(1500, 960);
                                    tp->show();
                                    QTimer::singleShot(2500, qApp, [dir, tp]() {
                                        tp->grab().save(dir + QStringLiteral("/9-painel.png"));
                                        tp->close();
                                        Typist::resetLook();
                                        qInfo("smoke: fim");
                                        QTimer::singleShot(500, qApp, []() { qApp->quit(); });
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });
    });
}

// QENNA_SMOKE_A11Y=1 (issue #4): anda de teclado pela escolha de tema inicial e pela grade do painel de
// Temas, como faria quem usa leitor de tela, e escreve no a11y.txt o que o leitor anunciaria.
static void a11yLog(const QString &dir, const QString &line)
{
    QFile f(dir + QStringLiteral("/a11y.txt"));
    if (f.open(QIODevice::Append | QIODevice::Text)) QTextStream(&f) << line << Qt::endl;
}
static void a11yDescribe(const QString &dir, const QString &tag, QWidget *w)
{
    QAccessibleInterface *ai = w ? QAccessible::queryAccessibleInterface(w) : nullptr;
    if (!ai) { a11yLog(dir, tag + QStringLiteral(": sem interface")); return; }
    a11yLog(dir, QStringLiteral("%1: \"%2\" (%3 itens)").arg(tag, ai->text(QAccessible::Name)).arg(ai->childCount()));
    for (int i = 0; i < qMin(ai->childCount(), 12); ++i) {
        QAccessibleInterface *c = ai->child(i);
        if (!c) continue;
        const auto st = c->state();
        a11yLog(dir, QStringLiteral("   [%1] role=%2 \"%3\" — %4%5%6").arg(i).arg(int(c->role()))
                         .arg(c->text(QAccessible::Name), c->text(QAccessible::Description),
                              st.focused ? QStringLiteral(" [FOCO]") : QString(),
                              st.selected ? QStringLiteral(" [ESCOLHIDO]") : QString()));
    }
    if (QAccessibleInterface *f = ai->focusChild())
        a11yLog(dir, QStringLiteral("   foco anunciado: \"%1\"").arg(f->text(QAccessible::Name)));
}
static void a11yKey(QWidget *w, int key)
{
    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &press);
}
static void runA11ySmoke(const QString &dir)
{
    QWidget *welcome = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        for (QWidget *w : top->findChildren<QWidget *>())
            if (w->inherits("ThemeWelcome") && w->isVisible()) welcome = w;
    if (welcome) {
        welcome->setFocus();
        a11yDescribe(dir, QStringLiteral("Escolha inicial, aberta"), welcome);
        a11yKey(welcome, Qt::Key_Right); a11yKey(welcome, Qt::Key_Right); a11yKey(welcome, Qt::Key_Right);
        QApplication::processEvents();
        a11yDescribe(dir, QStringLiteral("Escolha inicial, 3 setas"), welcome);
        grabTopLevels(dir, QStringLiteral("a11y-1-escolha"));
        a11yKey(welcome, Qt::Key_Return);
    } else {
        a11yLog(dir, QStringLiteral("Escolha inicial: NAO apareceu"));
    }
    QTimer::singleShot(2500, qApp, [dir]() {
        QWidget *mw = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible() && w->inherits("MainWindow")) mw = w;
        auto *tp = new ThemesPanel(mw);
        tp->resize(1500, 960);
        tp->show();
        QTimer::singleShot(2000, qApp, [dir, tp]() {
            QWidget *grid = nullptr;
            for (QWidget *w : tp->findChildren<QWidget *>()) if (dynamic_cast<A11yItemSource *>(w)) grid = w;
            if (!grid) { a11yLog(dir, QStringLiteral("Grade: NAO achada")); qApp->quit(); return; }
            grid->setFocus();
            QApplication::processEvents();
            a11yDescribe(dir, QStringLiteral("Grade, com foco"), grid);
            a11yKey(grid, Qt::Key_Right); a11yKey(grid, Qt::Key_Down);
            QApplication::processEvents();
            a11yDescribe(dir, QStringLiteral("Grade, direita + baixo"), grid);
            tp->grab().save(dir + QStringLiteral("/a11y-2-grade.png"));
            tp->close();
            // Lousa: três cartões, Tab duas vezes
            auto *scene = new LousaScene(qApp);
            auto *lv = new LousaView(scene);
            lv->resize(900, 600);
            CanvasCard n1; n1.id = QStringLiteral("a"); n1.type = QStringLiteral("note"); n1.x = 40; n1.y = 40; n1.content = QStringLiteral("Klara descobre o envelope");
            CanvasCard n2; n2.id = QStringLiteral("b"); n2.type = QStringLiteral("chapter"); n2.x = 300; n2.y = 50; n2.title = QStringLiteral("Capítulo 3");
            CanvasCard n3; n3.id = QStringLiteral("c"); n3.type = QStringLiteral("image"); n3.x = 60; n3.y = 320; n3.description = QStringLiteral("A rua do Alto Leste");
            scene->addCard(n1); scene->addCard(n2); scene->addCard(n3);
            CanvasConnection l1; l1.id = QStringLiteral("l1"); l1.fromId = QStringLiteral("a"); l1.toId = QStringLiteral("b"); l1.label = QStringLiteral("abre");
            CanvasConnection l2; l2.id = QStringLiteral("l2"); l2.fromId = QStringLiteral("c"); l2.toId = QStringLiteral("a"); l2.arrow = false;
            scene->addConnection(l1); scene->addConnection(l2);
            lv->show(); lv->setFocus();
            QApplication::processEvents();
            a11yKey(lv, Qt::Key_Tab); a11yKey(lv, Qt::Key_Tab);
            QApplication::processEvents();
            a11yDescribe(dir, QStringLiteral("Lousa, Tab duas vezes"), lv);
            lv->grab().save(dir + QStringLiteral("/a11y-3-lousa.png"));
            lv->close();
            // Mapa: dois pins, Tab uma vez
            auto *store = new MapPinsStore(qApp);
            MapPinsStore::Pin p1; p1.label = QStringLiteral("São Paulo"); p1.lon = -46.63; p1.lat = -23.55; p1.note = QStringLiteral("Onde tudo começa");
            MapPinsStore::Pin p2; p2.label = QStringLiteral("Lisboa"); p2.lon = -9.14; p2.lat = 38.72;
            store->addPin(p1); store->addPin(p2);
            auto *mv = new MapView;
            mv->setPinsStore(store);
            mv->resize(900, 500);
            mv->show(); mv->setFocus();
            QApplication::processEvents();
            a11yKey(mv, Qt::Key_Tab);
            QApplication::processEvents();
            a11yDescribe(dir, QStringLiteral("Mapa, Tab uma vez"), mv);
            QTimer::singleShot(1500, qApp, [dir, mv]() {
                mv->grab().save(dir + QStringLiteral("/a11y-4-mapa.png"));
                mv->close();
                // Contorno do foco: um botão da barra recebe o foco pelo Tab
                QWidget *mw = nullptr;
                for (QWidget *w : QApplication::topLevelWidgets())
                    if (w->isVisible() && w->inherits("MainWindow")) mw = w;
                QToolButton *btn = nullptr;
                if (mw) for (QToolButton *b : mw->findChildren<QToolButton *>())
                    if (!btn && b->isVisible() && b->window() == mw
                        && b->focusPolicy() != Qt::NoFocus && !b->toolTip().isEmpty() && b->mapTo(mw, QPoint(0, 0)).y() < 60) btn = b;
                if (btn) {
                    mw->activateWindow();
                    // o contorno só acende depois de um Tab de tecla de verdade
                    QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
                    QCoreApplication::sendEvent(btn, &tab);
                    btn->setFocus(Qt::TabFocusReason);
                    QApplication::processEvents(); QApplication::processEvents();
                    QWidget *ring = mw->findChild<QWidget *>(QStringLiteral("qennaFocusRing"));
                    const QRect bg(btn->mapTo(mw, QPoint(0, 0)), btn->size());
                    a11yLog(dir, QStringLiteral("Contorno, Tab em \"%1\" %2,%3 %4x%5: %6").arg(btn->toolTip()).arg(bg.x()).arg(bg.y()).arg(bg.width()).arg(bg.height())
                                     .arg(ring && ring->isVisible() ? QStringLiteral("VISIVEL em %1,%2 %3x%4").arg(ring->x()).arg(ring->y()).arg(ring->width()).arg(ring->height())
                                                                    : QStringLiteral("NAO apareceu")));
                    mw->grab().save(dir + QStringLiteral("/a11y-5-contorno.png"));
                    QMouseEvent press(QEvent::MouseButtonPress, QPointF(5, 5), QPointF(5, 5), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(mw, &press);
                    QApplication::processEvents();
                    a11yLog(dir, QStringLiteral("Contorno, depois de um clique: %1").arg(ring && ring->isVisible() ? QStringLiteral("CONTINUA") : QStringLiteral("sumiu")));
                } else {
                    a11yLog(dir, QStringLiteral("Contorno: botao NAO achado"));
                }
                qInfo("smoke: fim");
                QTimer::singleShot(500, qApp, []() { qApp->quit(); });
            });
        });
    });
}

// Dica longa em texto puro: o Qt não quebra linha nela, e a dica atravessava a tela inteira
// ("Corrigir nomes automaticamente" nas Configurações, 09/12/2026). Na hora de mostrar, a dica
// longa vai como texto formatado, que o Qt quebra numa largura de leitura. A propriedade toolTip
// do widget não muda (o leitor de tela continua lendo o texto limpo).
class LongToolTipWrapper : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (ev->type() != QEvent::ToolTip || !obj->isWidgetType()) return false;
        auto *w = static_cast<QWidget *>(obj);
        const QString tip = w->toolTip();
        if (tip.size() < 70 || Qt::mightBeRichText(tip)) return false;
        const QString html = QStringLiteral("<p style='white-space:pre-wrap'>%1</p>").arg(tip.toHtmlEscaped());
        QToolTip::showText(static_cast<QHelpEvent *>(ev)->globalPos(), html, w);
        return true;
    }
};

// QENNA_SMOKE_SPELL=<arquivo>: baixa alguns dicionários (inclusive os convertidos de ISO-8859) e
// confere palavra certa e errada em cada um. Escreve o resultado no arquivo e fecha o app.
void runSpellSmoke(const QString &outPath)
{
    struct Case { QString code; QStringList good; QStringList bad; };
    auto cases = std::make_shared<QList<Case>>(QList<Case>{
        { QStringLiteral("de_DE"), { QStringLiteral("Straße"), QStringLiteral("Häuser"), QStringLiteral("schön"), QStringLiteral("Mädchen") }, { QStringLiteral("Strasee"), QStringLiteral("Hausser") } },
        { QStringLiteral("pl_PL"), { QStringLiteral("źdźbło"), QStringLiteral("żółć"), QStringLiteral("książka"), QStringLiteral("Łódź") }, { QStringLiteral("ksiazkaa") } },
        { QStringLiteral("el_GR"), { QStringLiteral("καλημέρα"), QStringLiteral("θάλασσα"), QStringLiteral("Αθήνα") }, { QStringLiteral("καλημρεα") } },
        { QStringLiteral("et_EE"), { QStringLiteral("tänan"), QStringLiteral("šokolaad"), QStringLiteral("õhtu") }, { QStringLiteral("tanaann") } },
        { QStringLiteral("pt_PT"), { QStringLiteral("facto"), QStringLiteral("acção"), QStringLiteral("coração") }, { QStringLiteral("coraçaoo") } },
        { QStringLiteral("ru_RU"), { QStringLiteral("привет"), QStringLiteral("книга") }, { QStringLiteral("привэт") } },
    });
    auto *sc = new SpellChecker(qApp);
    auto log = std::make_shared<QString>();
    auto idx = std::make_shared<int>(0);
    auto next = std::make_shared<std::function<void()>>();
    *next = [=]() {
        if (*idx >= cases->size()) {
            QFile f(outPath);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) f.write(log->toUtf8());
            qInfo("smoke: spell fim");
            QTimer::singleShot(200, qApp, &QCoreApplication::quit);
            return;
        }
        const Case c = cases->at(*idx);
        sc->setLanguage(c.code);
        if (sc->isEnabled()) {
            *log += c.code + QStringLiteral(" (já instalado)\n");
        }
    };
    QObject::connect(sc, &SpellChecker::dictionaryDownloadFinished, qApp, [=](const QString &code, bool ok, const QString &err) {
        const Case c = cases->at(*idx);
        *log += QStringLiteral("%1 baixado=%2 %3 ligado=%4 rótulo=%5\n").arg(code, ok ? QStringLiteral("sim") : QStringLiteral("NAO"), err,
                 sc->isEnabled() ? QStringLiteral("sim") : QStringLiteral("NAO"), SpellChecker::labelForLanguage(code));
        for (const QString &w : c.good) *log += QStringLiteral("  certa  %1: %2\n").arg(w, sc->isCorrect(w) ? QStringLiteral("ok") : QStringLiteral("FALHOU"));
        for (const QString &w : c.bad) *log += QStringLiteral("  errada %1: %2 (sugere %3)\n").arg(w, !sc->isCorrect(w) ? QStringLiteral("ok") : QStringLiteral("FALHOU"), sc->suggest(w).mid(0, 3).join(QStringLiteral(", ")));
        ++*idx;
        (*next)();
    });
    QTimer::singleShot(1500, qApp, [=]() { (*next)(); });
}

// QENNA_SMOKE_BACKUPUI=<pasta> (21/12/2026): fotografa a seção Backup das Configurações ligada.
void runBackupUiSmoke(const QString &dir)
{
    QTimer::singleShot(4000, qApp, [dir]() {
        auto *panel = new SettingsPanel(nullptr);
        panel->resize(900, 760);
        panel->setBackupMode(1);
        panel->setBackupFolder(QStringLiteral("D:/Backups do Qenna"));
        panel->setBackupIntervalMinutes(20);
        panel->setBackupStatusText(QStringLiteral("Último backup: há 3 minutos"));
        panel->show();
        for (QComboBox *c : panel->findChildren<QComboBox *>())
            if (c->findData(50) >= 0 && c->itemText(0) == QCoreApplication::translate("SettingsPanel", "Todos")) c->setCurrentIndex(c->findData(10));
        for (QAbstractButton *b : panel->findChildren<QAbstractButton *>())
            if (b->text().trimmed() == QCoreApplication::translate("SettingsPanel", "Backup")) { b->click(); break; }
        QTimer::singleShot(1200, qApp, [dir, panel]() {
            QDir().mkpath(dir);
            panel->grab().save(dir + QStringLiteral("/backup-ui.png"));
            qApp->quit();
        });
    });
}

// QENNA_SMOKE_SPELLUI=<pasta>: abre as Configurações e fotografa a lista de idiomas do corretor aberta.
void runSpellUiSmoke(const QString &dir)
{
    QTimer::singleShot(6000, qApp, [dir]() {
        auto *panel = new SettingsPanel(nullptr);
        panel->setAvailableSpellLanguages(SpellChecker::availableLanguages(), SpellChecker::downloadableLanguages());
        panel->show();
        QTimer::singleShot(1500, qApp, [dir]() {
            QComboBox *combo = nullptr;
            for (QWidget *w : QApplication::topLevelWidgets())
                if (w->inherits("SettingsPanel"))
                    for (QComboBox *c : w->findChildren<QComboBox *>())
                        if (c->findText(QStringLiteral("Baixar outro idioma:")) >= 0) combo = c;
            qInfo("smoke: combo %s itens=%d", combo ? "achado" : "NAO achado", combo ? combo->count() : 0);
            if (!combo) { qApp->quit(); return; }
            combo->setEnabled(true);
            combo->showPopup();
            QTimer::singleShot(800, qApp, [dir, combo]() {
                QDir().mkpath(dir);
                QWidget *pop = combo->view()->window();
                combo->view()->scrollTo(combo->model()->index(combo->findText(QStringLiteral("Baixar outro idioma:")), 0), QAbstractItemView::PositionAtTop);
                QTimer::singleShot(300, qApp, [dir, pop]() {
                    pop->grab().save(dir + QStringLiteral("/combo.png"));
                    qInfo("smoke: fim");
                    qApp->quit();
                });
            });
        });
    });
}

// QENNA_SMOKE_BACKUP=<pasta> (21/12/2026): com um projeto que abre sozinho, liga o backup automático
// de 20 min (sem backup anterior, ele vence na hora) e o "ao fechar", espera o automático rodar em
// segundo plano (o aviso não pode aparecer), mexe num arquivo e fecha a janela: o backup de fechar
// tem que sair e o app fechar sozinho. Escreve backup.txt na pasta.
void runBackupSmoke(const QString &dir)
{
    QDir().mkpath(dir + QStringLiteral("/destino"));
    auto log = [dir](const QString &line) {
        QFile f(dir + QStringLiteral("/backup.txt"));
        if (f.open(QIODevice::Append | QIODevice::Text)) QTextStream(&f) << line << Qt::endl;
    };
    BackupService::Settings bs;
    bs.mode = BackupService::Mode::Automatic;
    bs.folder = dir + QStringLiteral("/destino");
    bs.intervalMinutes = 20;
    bs.onClose = true;
    bs.keep = qEnvironmentVariableIntValue("QENNA_SMOKE_BACKUP_KEEP");
    BackupService::saveSettings(bs);
    const bool touch = !qEnvironmentVariableIsSet("QENNA_SMOKE_BACKUP_NOTOUCH");
    const int wait = qEnvironmentVariableIsSet("QENNA_SMOKE_BACKUP_WAIT") ? qEnvironmentVariableIntValue("QENNA_SMOKE_BACKUP_WAIT") : 95000;
    auto zips = [dir]() { return QDir(dir + QStringLiteral("/destino")).entryList({ QStringLiteral("*.zip") }, QDir::Files); };
    auto toastShown = []() {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (auto *t = w->findChild<QFrame *>(QStringLiteral("backupToast"))) if (t->isVisible()) return true;
        return false;
    };
    // o relógio do backup olha a cada 60 s: aos 30 s e aos 62-90 s, o aviso não pode ter aparecido
    auto sawToast = std::make_shared<bool>(false);
    auto *watch = new QTimer(qApp);
    QObject::connect(watch, &QTimer::timeout, qApp, [toastShown, sawToast]() { if (toastShown()) *sawToast = true; });
    watch->start(100);
    QTimer::singleShot(wait, qApp, [dir, log, zips, sawToast, watch, touch]() {
        watch->stop();
        log(QStringLiteral("automatico: %1 zip(s), aviso apareceu: %2").arg(zips().size()).arg(*sawToast ? QStringLiteral("SIM") : QStringLiteral("nao")));
        QWidget *mw = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets()) if (w->isVisible() && w->inherits("MainWindow")) mw = w;
        if (!mw) { log(QStringLiteral("janela NAO achada")); qApp->quit(); return; }
        // nada mudou: fechar agora nao deveria fazer outro backup. Mexe num arquivo pra ele fazer.
        const QString proj = QSettings().value(QStringLiteral("autoOpenProject")).toString();
        QFile mark(proj + QStringLiteral("/smoke-backup-mexeu.txt"));
        if (touch && mark.open(QIODevice::WriteOnly)) { mark.write(QDateTime::currentDateTime().toString(Qt::ISODateWithMs).toUtf8()); mark.close(); }
        log(touch ? QStringLiteral("mexi num arquivo, fechando a janela") : QStringLiteral("sem mexer em nada, fechando a janela"));
        auto *clock = new QElapsedTimer;
        clock->start();
        QObject::connect(qApp, &QCoreApplication::aboutToQuit, [log, clock]() {
            log(QStringLiteral("fechou %1 ms depois do clique").arg(clock->elapsed()));
        });
        QObject::connect(qApp, &QCoreApplication::aboutToQuit, [log, zips]() {
            log(QStringLiteral("app fechou: %1 zip(s): %2").arg(zips().size()).arg(zips().join(QStringLiteral(" | "))));
        });
        QMetaObject::invokeMethod(mw, "close", Qt::QueuedConnection);
        QTimer::singleShot(1500, qApp, [log]() {
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *t = w->findChild<QFrame *>(QStringLiteral("backupToast"))) if (t->isVisible()) {
                    const auto labels = t->findChildren<QLabel *>();
                    log(QStringLiteral("durante o fechamento, aviso: %1").arg(labels.isEmpty() ? QString() : labels.first()->text()));
                }
        });
        QTimer::singleShot(60000, qApp, [log]() { log(QStringLiteral("TEMPO ESGOTADO: o app nao fechou")); qApp->quit(); });
    });
}

// QENNA_SMOKE_STATS=<pasta>: com um projeto que abre sozinho (autoOpenProject no perfil de teste),
// abre o painel de Estatísticas e fotografa.
void runStatsSmoke(const QString &dir)
{
    QTimer::singleShot(9000, qApp, [dir]() {
        StatsPanel *sp = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (!sp) sp = w->findChild<StatsPanel *>();
        qInfo("smoke: stats %s", sp ? "achado" : "NAO achado");
        if (sp) sp->openPanel();
        QTimer::singleShot(3000, qApp, [dir, sp]() {
            QDir().mkpath(dir);
            if (sp) sp->grab().save(dir + QStringLiteral("/stats.png"));
            if (sp) for (StatsPartitura *pt : sp->findChildren<StatsPartitura *>())
                if (pt->isVisible()) a11yDescribe(dir, QStringLiteral("Estatisticas, partitura"), pt);
            grabTopLevels(dir, QStringLiteral("stats-win"));
            qInfo("smoke: fim");
        });
    });
}

// QENNA_SMOKE_SCENEBTN=<pasta>: com um projeto que abre sozinho, abre um capítulo com
// cenas, corta cenas pelo botão "Nova cena" em quatro pontos (meio, fim e começo de
// parágrafo, linha vazia), confere se os dados das cenas seguem o texto e fotografa
// a gaveta de manuscrito em todos os estilos.
void runSceneBtnSmoke(const QString &dir)
{
    QTimer::singleShot(9000, qApp, [dir]() {
        QDir().mkpath(dir);
        auto log = std::make_shared<QStringList>();
        auto flush = [dir, log]() {
            QFile f(dir + QStringLiteral("/scene.txt"));
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) { QTextStream ts(&f); ts << log->join(QLatin1Char('\n')); }
        };
        ManuscriptPanel *panel = nullptr; EditorHost *host = nullptr; ProjectModel *model = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (!panel) panel = w->findChild<ManuscriptPanel *>();
            if (!host) host = w->findChild<EditorHost *>();
            if (!model) model = w->findChild<ProjectModel *>();
        }
        if (!panel || !host || !model) { *log << QStringLiteral("faltou peça"); flush(); qInfo("smoke: fim"); return; }
        model->setShowScenePopupOnHr(false);
        QString chId, msId;
        for (const Chapter &c : model->chapters())
            if (c.scenes.size() >= 2) { chId = c.id; msId = c.manuscriptId; break; }
        if (chId.isEmpty()) { *log << QStringLiteral("nenhum capítulo com cenas"); flush(); qInfo("smoke: fim"); return; }
        for (int i = 0; i < model->findChapter(chId)->scenes.size(); ++i)
            model->updateSceneTitle(chId, i, QStringLiteral("S%1").arg(i));
        QMetaObject::invokeMethod(panel, "chapterActivated", Q_ARG(QString, msId), Q_ARG(QString, chId));

        auto dump = [log, model, host, chId](const QString &tag) {
            const Chapter *c = model->findChapter(chId);
            QStringList t;
            if (c) for (const Scene &sc : c->scenes) t << sc.title;
            int hrs = 0, empties = 0;
            QTextDocument *d = host->editor()->document();
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
                if (b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) ++hrs;
                else if (b.text().trimmed().isEmpty()) ++empties;
            }
            const QTextBlock cb = host->editor()->textCursor().block();
            *log << QStringLiteral("[%1] cenas=%2 (%3) | quebras=%4 vazios=%5 | cursor no bloco %6: \"%7\" | antes: %8")
                .arg(tag).arg(t.size()).arg(t.join(QStringLiteral(", "))).arg(hrs).arg(empties)
                .arg(cb.blockNumber()).arg(cb.text().left(30))
                .arg(cb.previous().blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)
                     ? QStringLiteral("QUEBRA") : QStringLiteral("\"") + cb.previous().text().left(30) + QStringLiteral("\""));
        };
        // põe o cursor no n-ésimo parágrafo com texto (contado do começo), na posição pedida
        auto place = [host](int nth, int where /*0 começo, 1 meio, 2 fim, 3 linha vazia nova*/) {
            QTextEdit *ed = host->editor();
            int seen = 0;
            for (QTextBlock b = ed->document()->begin(); b.isValid(); b = b.next()) {
                if (b.text().trimmed().size() < 20) continue;
                if (seen++ < nth) continue;
                QTextCursor c(b);
                if (where == 1) c.setPosition(b.position() + b.length() / 2);
                else if (where >= 2) c.movePosition(QTextCursor::EndOfBlock);
                if (where == 3) c.insertBlock();
                ed->setTextCursor(c);
                return true;
            }
            return false;
        };
        QTimer::singleShot(2500, qApp, [=]() {
            dump(QStringLiteral("antes"));
            const char *names[] = { "meio", "fim", "comeco", "vazio" };
            const int where[] = { 1, 2, 0, 3 };
            for (int k = 0; k < 4; ++k) {
                place(1 + k * 2, where[k]);
                QMetaObject::invokeMethod(panel, "newSceneRequested");
                QCoreApplication::processEvents();
                dump(QString::fromLatin1(names[k]));
            }
            host->editor()->undo();
            QTimer::singleShot(4000, qApp, [=]() {
                dump(QStringLiteral("depois de 1 Ctrl+Z"));
                // Backspace logo depois da quebra que abre a cena "S2": a S2 some, a S3 fica
                const Chapter *c = model->findChapter(chId);
                int target = -1;
                if (c) for (int i = 1; i < c->scenes.size(); ++i) if (c->scenes.at(i).title == QStringLiteral("S2")) target = i;
                int j = 0;
                for (QTextBlock b = host->editor()->document()->begin(); b.isValid() && target > 0; b = b.next()) {
                    if (!b.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) continue;
                    if (++j == target) {
                        host->editor()->setTextCursor(QTextCursor(b.next()));
                        host->editor()->setFocus();
                        QKeyEvent kp(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
                        QApplication::sendEvent(host->editor(), &kp);
                        break;
                    }
                }
            });
            QTimer::singleShot(8500, qApp, [=]() {
                dump(QStringLiteral("depois do Backspace na quebra da S2"));
                // fora de capítulo: o botão só avisa
                host->disable();
                QMetaObject::invokeMethod(panel, "newSceneRequested");
                *log << QStringLiteral("sem capítulo aberto: ok (aviso)");
                flush();
                QMetaObject::invokeMethod(panel, "chapterActivated", Q_ARG(QString, msId), Q_ARG(QString, chId));
                panel->open();
                auto idx = std::make_shared<int>(0);
                auto *timer = new QTimer(qApp);
                timer->setInterval(900);
                QObject::connect(timer, &QTimer::timeout, qApp, [=]() {
                    if (*idx > 0) panel->grab().save(dir + QStringLiteral("/style-%1.png").arg(*idx - 1, 2, 10, QLatin1Char('0')));
                    if (*idx > 31) { timer->stop(); qInfo("smoke: fim"); return; }
                    panel->setStyleIndex(*idx);
                    ++*idx;
                });
                timer->start();
            });
        });
    });
}

// QENNA_SMOKE_CVD=<pasta>: Visão de cores. Confere as cores de sentido em cada modo e que
// um grifo da paleta aparece trocado na tela mas é salvo com a cor original.
void runCvdSmoke(const QString &dir)
{
    QTimer::singleShot(9000, qApp, [dir]() {
        QDir().mkpath(dir);
        QStringList log;
        ManuscriptPanel *panel = nullptr; EditorHost *host = nullptr; ProjectModel *model = nullptr; DocCache *cache = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (!panel) panel = w->findChild<ManuscriptPanel *>();
            if (!host) host = w->findChild<EditorHost *>();
            if (!model) model = w->findChild<ProjectModel *>();
            if (!cache) cache = w->findChild<DocCache *>();
        }
        const char *names[] = { "normal", "protan", "deutan", "tritan" };
        for (int m = 0; m < 4; ++m) {
            ColorVision::setMode(ColorVision::Mode(m));
            log << QStringLiteral("%1: sucesso %2 perigo %3 aviso %4 info %5 | soft %6")
                .arg(QLatin1String(names[m]), Theme::accentSuccess(), Theme::accentDanger(), Theme::accentWarning(),
                     Theme::accentInfo(), Theme::accentSuccessSoft());
        }
        ColorVision::setMode(ColorVision::Normal);
        if (!panel || !host || !model || !cache || model->chapters().isEmpty()) {
            log << QStringLiteral("faltou peça");
        } else {
            const Chapter &c = model->chapters().first();
            QMetaObject::invokeMethod(panel, "chapterActivated", Q_ARG(QString, c.manuscriptId), Q_ARG(QString, c.id));
            QCoreApplication::processEvents();
            QTextEdit *ed = host->editor();
            auto bgAt = [ed](int pos) {
                QTextCursor k(ed->document()); k.setPosition(pos + 1);
                return k.charFormat().background().style() == Qt::NoBrush ? QStringLiteral("-") : k.charFormat().background().color().name();
            };
            auto stored = [host, cache]() {
                host->syncEditorToCache();
                const QString h = cache->get(host->activeKey());
                QStringList found;
                for (const char *x : { "#a5d6a7", "#f0f075", "#88f288", "#9ef075" }) if (h.contains(QLatin1String(x))) found << QLatin1String(x);
                return found.join(QLatin1Char(','));
            };
            // grifo verde da paleta (sem comentário: mora no texto) no começo do capítulo
            QTextCursor k(ed->document());
            k.movePosition(QTextCursor::Start);
            k.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 12);
            QTextCharFormat f; f.setBackground(QColor(QStringLiteral("#a5d6a7")));
            k.mergeCharFormat(f);
            const int pos = 0;
            log << QStringLiteral("normal  : tela %1 | salvo %2").arg(bgAt(pos), stored());
            ColorVision::setMode(ColorVision::Deutan);
            log << QStringLiteral("deutan  : tela %1 | salvo %2").arg(bgAt(pos), stored());
            ColorVision::setMode(ColorVision::Protan);
            log << QStringLiteral("protan  : tela %1 | salvo %2").arg(bgAt(pos), stored());
            // reabrir o capítulo com o modo ligado
            host->disable();
            QMetaObject::invokeMethod(panel, "chapterActivated", Q_ARG(QString, c.manuscriptId), Q_ARG(QString, c.id));
            QCoreApplication::processEvents();
            log << QStringLiteral("reaberto: tela %1 | salvo %2").arg(bgAt(pos), stored());
            ColorVision::setMode(ColorVision::Normal);
            log << QStringLiteral("normal  : tela %1 | salvo %2").arg(bgAt(pos), stored());
            ed->undo();
            log << QStringLiteral("Ctrl+Z  : tela %1 | salvo %2").arg(bgAt(pos), stored());
        }
        ColorVision::setMode(ColorVision::Deutan);
        // foto da seção Acessibilidade das Configurações (escolhida pelo trilho)
        for (QWidget *w : QApplication::topLevelWidgets())
            for (QObject *tb : w->findChildren<QObject *>()) if (tb->inherits("TopToolbar")) { QMetaObject::invokeMethod(tb, "settingsRequested"); break; }
        for (QWidget *w : QApplication::topLevelWidgets())
            if (SettingsPanel *sp = w->findChild<SettingsPanel *>()) {
                QSettings().setValue(QStringLiteral("settings/lastCategory"), int(1));
                sp->show(); sp->raise();
                for (QPushButton *b : sp->findChildren<QPushButton *>())
                    if (b->objectName() == QLatin1String("settingsNavItem") && b->text() == QCoreApplication::translate("SettingsPanel", "Acessibilidade")) b->click();
                QCoreApplication::processEvents();
                sp->grab().save(dir + QStringLiteral("/settings.png"));
                break;
            }
        ColorVision::setMode(ColorVision::Normal);
        QFile out(dir + QStringLiteral("/cvd.txt"));
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) QTextStream(&out) << log.join(QLatin1Char('\n'));
        qInfo("smoke: fim");
    });
}

// QENNA_SMOKE_CLOSEPROJ=<pasta>, QENNA_SMOKE_PROJECT=<projeto (uma CÓPIA)>:
// abre o projeto pelo menu, volta pro menu e pede "Nova ideia". Antes, com
// projeto aberto atrás do menu, o botão não fazia nada (não existia "fechar
// projeto"). Fotografa cada passo e anota em closeproj.txt.
void runCloseProjectSmoke(const QString &dir, const QString &project)
{
    auto log = std::make_shared<QStringList>();
    auto find = [](const char *cls) -> QWidget * {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->inherits(cls)) return w;
        return nullptr;
    };
    auto note = [log](const QString &l) { log->append(l); qInfo("closeproj: %s", qUtf8Printable(l)); };
    auto finish = [dir, log]() {
        QDir().mkpath(dir);
        QFile out(dir + QStringLiteral("/closeproj.txt"));
        if (out.open(QIODevice::WriteOnly | QIODevice::Text)) QTextStream(&out) << log->join(QLatin1Char('\n'));
        qApp->quit();
    };
    auto state = [find, note](const QString &tag) {
        QWidget *mw = find("MainWindow");
        QWidget *menu = find("MainMenuDialog");
        note(QStringLiteral("%1: editor %2 \"%3\" | menu %4").arg(tag,
             mw && mw->isVisible() ? QStringLiteral("visível") : QStringLiteral("escondido"),
             mw ? mw->windowTitle() : QString(),
             menu && menu->isVisible() ? QStringLiteral("visível") : QStringLiteral("fechado")));
    };
    QTimer::singleShot(8000, qApp, [=]() {
        state(QStringLiteral("0 início"));
        QWidget *menu = find("MainMenuDialog");
        if (!menu) { note(QStringLiteral("menu NAO achado")); finish(); return; }
        QMetaObject::invokeMethod(menu, "openRecentRequested", Q_ARG(QString, project));
        QTimer::singleShot(6000, qApp, [=]() {
            state(QStringLiteral("1 projeto aberto"));
            grabTopLevels(dir, QStringLiteral("1-projeto"));
            QWidget *mw = find("MainWindow");
            QObject *bar = nullptr;
            if (mw) for (QObject *o : mw->findChildren<QObject *>()) if (o->inherits("TopToolbar")) { bar = o; break; }
            if (!bar) { note(QStringLiteral("toolbar NAO achada")); finish(); return; }
            QMetaObject::invokeMethod(bar, "mainMenuRequested");
            QTimer::singleShot(4000, qApp, [=]() {
                state(QStringLiteral("2 menu com projeto atrás"));
                grabTopLevels(dir, QStringLiteral("2-menu"));
                QWidget *menu2 = find("MainMenuDialog");
                if (menu2) QMetaObject::invokeMethod(menu2, "newIdeaRequested");
                QTimer::singleShot(5000, qApp, [=]() {
                    state(QStringLiteral("3 depois do Nova ideia"));
                    grabTopLevels(dir, QStringLiteral("3-ideia"));
                    for (const char *f : { "C:/lousas.json", "C:/mapas.json", "C:/timeline.json", "C:/canvas.json", "C:/mapas" })
                        if (QFileInfo::exists(QString::fromLatin1(f))) note(QStringLiteral("ARQUIVO NA RAIZ: %1").arg(QString::fromLatin1(f)));
                    note(QStringLiteral("fim"));
                    finish();
                });
            });
        });
    });
}

// QENNA_SMOKE_TOUR=1 (21/12/2026): abre o passeio pela Ajuda, como o leitor de tela faria anda de Tab e
// Enter por ele, e escreve no a11y.txt onde o foco está. Com QENNA_A11Y_FORCE_SR=1 + QENNA_A11Y_SPEECH, o
// que o leitor falaria vai pro arquivo de fala.
static QString tourFocusName()
{
    QWidget *f = QApplication::focusWidget();
    if (!f) return QStringLiteral("(nenhum)");
    QString n = f->metaObject()->className();
    if (auto *b = qobject_cast<QAbstractButton *>(f)) n += QStringLiteral(" \"%1\"").arg(b->text());
    if (!f->objectName().isEmpty()) n += QStringLiteral(" #") + f->objectName();
    return n;
}
static void runTourSmoke(const QString &dir)
{
    QWidget *mw = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->inherits("MainWindow")) mw = w;
    if (!mw) { a11yLog(dir, QStringLiteral("Passeio: janela NAO achada")); qApp->quit(); return; }
    mw->activateWindow();
    QWidget *editor = nullptr;
    for (QTextEdit *t : mw->findChildren<QTextEdit *>()) if (!editor && t->isVisible() && !t->isReadOnly()) editor = t;
    if (editor) editor->setFocus(Qt::MouseFocusReason);
    QApplication::processEvents();
    a11yLog(dir, QStringLiteral("Passeio, antes: foco em %1").arg(tourFocusName()));
    QObject *help = nullptr;
    for (QObject *o : mw->findChildren<QObject *>()) if (o->inherits("HelpPanel")) help = o;
    const bool ok = help && QMetaObject::invokeMethod(help, "tourRequested");
    a11yLog(dir, QStringLiteral("Passeio pedido pela Ajuda: %1").arg(ok ? QStringLiteral("sim") : QStringLiteral("NAO")));
    QTimer::singleShot(1500, qApp, [dir, mw]() {
        a11yLog(dir, QStringLiteral("Passeio aberto: foco em %1").arg(tourFocusName()));
        grabTopLevels(dir, QStringLiteral("tour-1"));
        auto key = [](int k, Qt::KeyboardModifiers m = Qt::NoModifier) {
            QWidget *f = QApplication::focusWidget();
            if (!f) return;
            QKeyEvent press(QEvent::KeyPress, k, m);
            QCoreApplication::sendEvent(f, &press);
            QApplication::processEvents();
        };
        for (int i = 0; i < 3; ++i) { key(Qt::Key_Tab); a11yLog(dir, QStringLiteral("  Tab: foco em %1").arg(tourFocusName())); }
        key(Qt::Key_Backtab, Qt::ShiftModifier);
        a11yLog(dir, QStringLiteral("  Shift+Tab: foco em %1").arg(tourFocusName()));
        for (QToolButton *b : mw->findChildren<QToolButton *>(QStringLiteral("tourPrimary"))) if (b->isVisible()) b->setFocus(Qt::TabFocusReason);
        for (int i = 0; i < 3; ++i) {
            key(Qt::Key_Return);
            QApplication::processEvents();
            a11yLog(dir, QStringLiteral("  Enter: foco em %1").arg(tourFocusName()));
        }
        grabTopLevels(dir, QStringLiteral("tour-2"));
        QTimer::singleShot(800, qApp, [dir, key]() {
            key(Qt::Key_Escape);
            QTimer::singleShot(300, qApp, [dir]() {
                a11yLog(dir, QStringLiteral("Esc: foco em %1").arg(tourFocusName()));
                qInfo("smoke: fim");
                QTimer::singleShot(300, qApp, []() { qApp->quit(); });
            });
        });
    });
}

// QENNA_SMOKE_HELP=1 (21/12/2026): abre a Ajuda como o F1, diz onde o foco caiu, o que a lista
// anuncia e, em todos os tópicos, quantos prints o leitor ouve com o passo ("Imagem: ...").
static void runHelpSmoke(const QString &dir)
{
    QWidget *mw = nullptr;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->isVisible() && w->inherits("MainWindow")) mw = w;
    QObject *bar = nullptr;
    if (mw) for (QObject *o : mw->findChildren<QObject *>()) if (o->inherits("TopToolbar")) bar = o;
    const bool ok = bar && QMetaObject::invokeMethod(bar, "helpRequested");
    a11yLog(dir, QStringLiteral("Ajuda pedida (F1): %1").arg(ok ? QStringLiteral("sim") : QStringLiteral("NAO")));
    QTimer::singleShot(1500, qApp, [dir]() {
        HelpPanel *help = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets()) if (auto *h = qobject_cast<HelpPanel *>(w)) if (h->isVisible()) help = h;
        if (!help) { a11yLog(dir, QStringLiteral("Ajuda: NAO abriu")); qApp->quit(); return; }
        a11yLog(dir, QStringLiteral("Ajuda aberta: foco em %1").arg(tourFocusName()));
        if (QWidget *f = QApplication::focusWidget()) {
            if (QAccessibleInterface *ai = QAccessible::queryAccessibleInterface(f)) {
                QAccessibleInterface *fc = ai->focusChild();
                a11yLog(dir, QStringLiteral("   o leitor diz: \"%1\"").arg(fc ? fc->text(QAccessible::Name) : ai->text(QAccessible::Name)));
            }
        }
        if (auto *list = help->findChild<QListWidget *>(QStringLiteral("helpList")))
            if (QAccessibleInterface *ai = QAccessible::queryAccessibleInterface(list))
                for (int i = 0; i < ai->childCount(); ++i)
                    if (QAccessibleInterface *c = ai->child(i)) a11yLog(dir, QStringLiteral("   lista [%1]: \"%2\"").arg(i).arg(c->text(QAccessible::Name)));
        auto *content = help->findChild<QTextBrowser *>(QStringLiteral("helpContent"));
        const QStringList ids { QStringLiteral("comece-aqui"), QStringLiteral("barras"), QStringLiteral("manuscritos"), QStringLiteral("gavetas"),
            QStringLiteral("exportacao"), QStringLiteral("editor"), QStringLiteral("meta-diaria-contador"), QStringLiteral("menu-referencia"),
            QStringLiteral("marcadores"), QStringLiteral("memorias"), QStringLiteral("funcao-timeline"), QStringLiteral("criar-capas"),
            QStringLiteral("criar-documentos"), QStringLiteral("funcao-temas"), QStringLiteral("construtor"), QStringLiteral("pensario"),
            QStringLiteral("ganchos"), QStringLiteral("outline"), QStringLiteral("criador-artigos"), QStringLiteral("criador-vistas"),
            QStringLiteral("criador-sistemas"), QStringLiteral("criador-mapa"), QStringLiteral("lousa"), QStringLiteral("mesa"),
            QStringLiteral("vinculos"), QStringLiteral("mapa-mundi"), QStringLiteral("mapa"), QStringLiteral("galaxy-maps"),
            QStringLiteral("glossario"), QStringLiteral("som-imersivo"), QStringLiteral("lembretes"), QStringLiteral("variacao-cenas") };
        int shots = 0, named = 0;
        for (const QString &id : ids) {
            help->openTopic(id);
            QApplication::processEvents();
            QAccessibleInterface *ai = content ? QAccessible::queryAccessibleInterface(content) : nullptr;
            QAccessibleTextInterface *ti = ai ? ai->textInterface() : nullptr;
            const QString text = ti ? ti->text(0, ti->characterCount()) : QString();
            const int n = int(content->toHtml().count(QStringLiteral("zoom:")));
            const int k = int(text.count(QStringLiteral("Imagem: ")));
            shots += n; named += k;
            QString sample;
            const int at = text.indexOf(QStringLiteral("Imagem: "));
            if (at >= 0) sample = text.mid(at, 90).replace(QChar(0xFFFC), QStringLiteral("[img]")).replace(QLatin1Char('\n'), QLatin1Char(' '));
            a11yLog(dir, QStringLiteral("   %1: %2 prints, %3 com passo  %4").arg(id).arg(n).arg(k).arg(sample));
        }
        a11yLog(dir, QStringLiteral("Total: %1 prints, %2 com passo").arg(shots).arg(named));
        help->grab().save(dir + QStringLiteral("/help.png"));
        qInfo("smoke: fim");
        QTimer::singleShot(300, qApp, []() { qApp->quit(); });
    });
}

// QENNA_SMOKE_A11Y2=1 (21/12/2026): Ganchos, Partitura e roteiro das Estatísticas com dados de teste;
// Tab, setas e Enter, e o que o leitor anunciaria vai pro a11y.txt.
static void runA11ySmoke2(const QString &dir)
{
    auto tabIn = [](QWidget *w) { w->show(); w->activateWindow(); w->setFocus(Qt::TabFocusReason); QApplication::processEvents(); };
    auto key = [](QWidget *w, int k) { QKeyEvent e(QEvent::KeyPress, k, Qt::NoModifier); QCoreApplication::sendEvent(w, &e); QApplication::processEvents(); };

    // Ganchos
    auto *fios = new GanchoFios(nullptr);
    fios->resize(560, 200);
    QString clicked;
    fios->onClick = [&clicked, fios](const QString &id) { clicked = id; fios->setSelected(id); };
    GanchoFios::Row g1; g1.id = QStringLiteral("g1"); g1.name = QStringLiteral("O envelope"); g1.sub = QStringLiteral("em aberto há 3 capítulos");
    g1.plant = 0; g1.due = 2; g1.overdue = true;
    GanchoFios::Row g2; g2.id = QStringLiteral("g2"); g2.name = QStringLiteral("A chave do carro"); g2.sub = QStringLiteral("cumprido no cap. 3");
    g2.state = GanchoStore::State::Paid; g2.plant = 1; g2.pay = 2;
    fios->setData({ g1, g2 }, { QStringLiteral("A corrida"), QStringLiteral("Alto Leste"), QStringLiteral("A delegacia"), QStringLiteral("Miya") }, QStringLiteral("g1"));
    tabIn(fios);
    a11yDescribe(dir, QStringLiteral("Ganchos, Tab"), fios);
    key(fios, Qt::Key_Down);
    a11yDescribe(dir, QStringLiteral("Ganchos, seta pra baixo"), fios);
    a11yLog(dir, QStringLiteral("   clique feito pela seta: %1").arg(clicked));
    fios->grab().save(dir + QStringLiteral("/a11y2-ganchos.png"));
    fios->close();

    // Partitura: lombada e linhas
    QVector<StatsPartitura::ChapterCol> chs;
    for (int i = 0; i < 4; ++i) { StatsPartitura::ChapterCol c; c.id = QString::number(i); c.title = QStringLiteral("Capítulo %1").arg(i + 1); c.words = 1200 + i * 300; c.dialoguePct = 20 + i * 5; c.scenes = 2; chs << c; }
    auto *lomb = new StatsPartitura(StatsPartitura::Mode::Lombada);
    lomb->resize(560, 80);
    lomb->setChapters(chs);
    int hovered = -2;
    QObject::connect(lomb, &StatsPartitura::chapterHovered, [&hovered](int i) { hovered = i; });
    tabIn(lomb);
    key(lomb, Qt::Key_Right);
    a11yDescribe(dir, QStringLiteral("Lombada, Tab + seta"), lomb);
    a11yLog(dir, QStringLiteral("   capitulo mostrado no painel: %1").arg(hovered));
    lomb->grab().save(dir + QStringLiteral("/a11y2-lombada.png"));
    lomb->close();
    auto *rows = new StatsPartitura(StatsPartitura::Mode::Rows);
    rows->resize(560, 120);
    rows->setChapters(chs);
    StatsPartitura::Row r1; r1.elementId = QStringLiteral("k"); r1.name = QStringLiteral("Klara"); r1.perChapter = { 2, 1, 0, 2 }; r1.pct = 62; r1.color = Qt::red;
    StatsPartitura::Row r2; r2.elementId = QStringLiteral("m"); r2.name = QStringLiteral("Miya"); r2.perChapter = { 0, 0, 1, 2 }; r2.pct = 38; r2.color = Qt::blue;
    rows->setRows({ r1, r2 });
    QString opened;
    QObject::connect(rows, &StatsPartitura::rowClicked, [&opened](const QString &id) { opened = id; });
    tabIn(rows);
    key(rows, Qt::Key_Down);
    a11yDescribe(dir, QStringLiteral("Personagens, Tab + seta"), rows);
    key(rows, Qt::Key_Return);
    a11yLog(dir, QStringLiteral("   Enter abriu: %1").arg(opened));
    rows->grab().save(dir + QStringLiteral("/a11y2-linhas.png"));
    rows->close();

    // Roteiro
    ScreenplayBreakdownData::Data d;
    ScreenplayBreakdownData::SceneRow s1; s1.number = 1; s1.heading = QStringLiteral("INT. DELEGACIA - NOITE"); s1.interior = true; s1.night = true; s1.speakers = { QStringLiteral("KLARA"), QStringLiteral("WALLISON") }; s1.pages = 1.625;
    ScreenplayBreakdownData::SceneRow s2; s2.number = 2; s2.heading = QStringLiteral("EXT. RUA DO ALTO LESTE - DIA"); s2.exterior = true; s2.pages = 0.375;
    d.scenes = { s1, s2 };
    auto *bd = new ScreenplayBreakdown;
    bd->resize(560, 300);
    bd->setData(d);
    tabIn(bd);
    key(bd, Qt::Key_Down);
    a11yDescribe(dir, QStringLiteral("Roteiro, Tab + seta"), bd);
    bd->grab().save(dir + QStringLiteral("/a11y2-roteiro.png"));
    bd->close();
    qInfo("smoke: fim");
    QTimer::singleShot(300, qApp, []() { qApp->quit(); });
}

void runSmokeTest(const QString &dir)
{
    QTimer::singleShot(10000, qApp, [dir]() {
        grabTopLevels(dir, QStringLiteral("1-menu"));
        bool fired = false;
        for (QWidget *w : QApplication::topLevelWidgets()) {
            if (w->isVisible() && w->inherits("MainMenuDialog")) {
                fired = QMetaObject::invokeMethod(w, "newIdeaRequested");
                break;
            }
        }
        qInfo("smoke: nova ideia %s", fired ? "acionada" : "NAO achada");
        QTimer::singleShot(10000, qApp, [dir]() {
            grabTopLevels(dir, QStringLiteral("2-editor"));
            if (qEnvironmentVariableIsSet("QENNA_SMOKE_TYPIST")) { runTypistSmoke(dir); return; }
            if (qEnvironmentVariableIsSet("QENNA_SMOKE_A11Y")) { runA11ySmoke(dir); return; }
            if (qEnvironmentVariableIsSet("QENNA_SMOKE_TOUR")) { runTourSmoke(dir); return; }
            if (qEnvironmentVariableIsSet("QENNA_SMOKE_HELP")) { runHelpSmoke(dir); return; }
            if (qEnvironmentVariableIsSet("QENNA_SMOKE_A11Y2")) { runA11ySmoke2(dir); return; }
            // tema escuro, pra conferir a barra de título nos prints da tela
            Theme::Manager::instance()->setCurrent(QStringLiteral("grace-dark"));
            QTimer::singleShot(3000, qApp, [dir]() {
                grabTopLevels(dir, QStringLiteral("3-escuro"));
                qInfo("smoke: fim");
            });
        });
    });
}

}

int main(int argc, char *argv[])
{
    // MOTOR DE FONTES — precisa ser escolhido ANTES do QApplication.
    //
    // O padrão no Windows é o DirectWrite, e ele NÃO entrega ao gerador de PDF
    // o arquivo da fonte quando ela foi carregada pelo app (as 123 famílias que
    // vêm na pasta fonts/). Sem o arquivo, o Qt desiste de embutir e desenha
    // cada letra como contorno vetorial: o PDF de um manuscrito passa de ~120 KB
    // para ~30 MB, e o texto deixa de ser texto — não dá pra selecionar, buscar
    // nem copiar, e nenhuma editora aceita isso.
    //
    // Medido no mesmo capítulo, mesma fonte (Alegreya, do bundle):
    //   directwrite  30.713 KB   fonte NÃO embutida
    //   gdi             135 KB   fonte embutida
    //   freetype        124 KB   fonte embutida
    //
    // FreeType resolve porque guarda o caminho do arquivo da fonte, que é
    // exatamente o que o gerador de PDF procura. Fontes do sistema (Georgia,
    // Times) já funcionavam nos três — o problema era só com as do bundle.
    //
    // Se algum dia isso for revertido, o sintoma volta como "exportação de PDF
    // gigante" ou "margem enorme no PDF", que não parecem problema de fonte.
#ifdef Q_OS_WIN
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "windows:fontengine=freetype");
#endif

    // Zoom do app inteiro (Configurações › Aparência): o Qt só lê o
    // QT_SCALE_FACTOR antes do QApplication nascer.
    UiScale::applyAppZoomBeforeApp(qEnvironmentVariableIsSet("QENNA_FRESH_PROFILE")
        ? QStringLiteral("Qenna Writer (Fresh Test)") : QStringLiteral("Qenna Writer"));

    QennaApplication app(argc, argv);   // QENNA_PERF=1 liga o cronômetro (PerfProbe.h)

    // Modo de teste: QENNA_FRESH_PROFILE=1 faz o QSettings (registro do
    // Windows) apontar pra uma chave separada, sempre vazia — simula "abrir o
    // app pela primeira vez" (sem tema/chave de API/última resolução salvos)
    // sem tocar no perfil de verdade. Útil pra testar os defaults que reagem à
    // resolução da tela (ver ScreenDefaults) em várias resoluções seguidas:
    // repita o launch com a variável setada, nada fica gravado no perfil real.
    const bool freshProfile = qEnvironmentVariableIsSet("QENNA_FRESH_PROFILE");
    const QString appName = freshProfile
        ? QStringLiteral("Qenna Writer (Fresh Test)")
        : QStringLiteral("Qenna Writer");

    if (!freshProfile) {
        migrateSettingsFromMira();
        migrateSettingsFromQiyva();
    }

    QApplication::setApplicationName(appName);
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setOrganizationName(appName);
    // OpenGL do Mapa (experimental): se a sessão anterior usou o OpenGL e não fechou direito, ele volta desligado
    carto::GlSpin::startupGuard();
    // Tem que ser a primeira leitura do QSettings depois de nomear o app: logo
    // abaixo o idioma detectado já é gravado, e o registro deixaria de parecer
    // vazio numa instalação nova.
    const bool freshInstall = QSettings().allKeys().isEmpty();
    WhatsNewDialog::markFreshInstall(freshInstall);
    // Tema da primeira abertura (escolha do Pe, 08/12/2026): Code Dark Dimmed.
    // O Grafite separava fundo e painel por 3 tons, e janela por cima (What's
    // New, Main Menu) sumia no fundo. Gravado só em instalação nova: quem já
    // usa o Qenna e nunca escolheu tema continua no Grafite, que segue sendo
    // o padrão de quem não tem tema salvo. Gravado antes do Theme::Manager
    // nascer, pra o Grafite não entrar nos "recentes" de quem nunca usou.
    if (freshInstall) {
        QSettings().setValue(QStringLiteral("theme/currentId"), QStringLiteral("code-dark-dimmed"));
        // O tema salvo acima fazia a MainWindow achar que era usuário antigo (tem theme/currentId)
        // e pular a escolha de tema do primeiro projeto. Marca explícita de "ainda não escolheu".
        QSettings().setValue(QStringLiteral("onboarding/themeChosen"), false);
        // Quem chega agora nunca viu o Mapa na LeftBar: o aviso de mudança não é pra ele.
        QSettings().setValue(QStringLiteral("onboarding/mapMoved"), true);
    }
    QApplication::setWindowIcon(QIcon(":/app/mira.png"));
#ifdef Q_OS_LINUX
    // No Wayland a janela não carrega ícone próprio: o sistema acha o ícone e o
    // nome pelo .desktop com este nome (resources/linux/qenna-writer.desktop).
    QGuiApplication::setDesktopFileName(QStringLiteral("qenna-writer"));
#endif

    CrashLogger::install();

    const qreal splashDpr = QGuiApplication::primaryScreen()
        ? QGuiApplication::primaryScreen()->devicePixelRatio() : qreal(1);

    // A vinheta pode ser desligada nas Configurações: aí o app abre direto.
    const bool showSplash = QSettings().value(QStringLiteral("app/openingVignette"), true).toBool();

    QSplashScreen splash;
    splash.setAttribute(Qt::WA_TranslucentBackground);
    splash.setWindowFlag(Qt::FramelessWindowHint);
    QElapsedTimer splashClock;

    // As letras se montam aqui, antes do carregamento, porque daqui até
    // splash.finish() tudo é síncrono: não há event loop, então um QTimer
    // nunca dispararia. As artes só vivem durante a animação: depois o splash
    // fica com o último quadro e a memória volta.
    if (showSplash) {
        SplashLetters splashLetters = loadSplashLetters();
        splash.setPixmap(splashCanvasFrame(splashLetters, 0, splashDpr));
        splash.show();
        app.processEvents();
        splashClock.start();

        const int totalMs = splashAnimationMs(splashLetters);
        forever {
            const int elapsed = int(qMin<qint64>(splashClock.elapsed(), totalMs));
            splash.setPixmap(splashCanvasFrame(splashLetters, elapsed, splashDpr));
            QApplication::processEvents();
            if (elapsed >= totalMs)
                break;
            QThread::msleep(kSplashFrameMs);
        }
    }

    // Stylesheet global vive em Theme::globalStyleSheet() — derivada do tema
    // corrente. MainWindow::onThemeChanged() reaplica em troca de tema.
    app.setStyleSheet(Theme::globalStyleSheet());
    Theme::applyToolTipPalette();
    app.installEventFilter(new TooltipThemeFilter(&app));
    // Leitor de tela: todo controle sem nome ganha o da dica / placeholder (issue #4).
    // QENNA_A11Y_NONAMER desliga (pra medir o antes); QENNA_A11Y_DUMP=<arquivo> lista quem segue sem nome.
    if (!qEnvironmentVariableIsSet("QENNA_A11Y_NONAMER")) A11yNamer::install();
    app.installEventFilter(new LongToolTipWrapper(&app));
    if (qEnvironmentVariableIsSet("QENNA_A11Y_DUMP")) {
        const QString dumpFile = qEnvironmentVariable("QENNA_A11Y_DUMP");
        auto* dumpTimer = new QTimer(&app);
        QObject::connect(dumpTimer, &QTimer::timeout, &app, [dumpFile]() { A11yNamer::dumpUnnamed(dumpFile); });
        dumpTimer->start(700);
    }

    QTranslator translator;
    {
        // Preferência do usuário tem prioridade; cai no locale do sistema como fallback.
        QSettings qs;
        const QString savedLang = qs.value(QStringLiteral("app/language")).toString();
        // quem já tinha "en_US" gravado de versões antigas volta pro código certo
        const QString prefLang = appLanguageCode(savedLang);
        if (!prefLang.isEmpty() && prefLang != savedLang)
            qs.setValue(QStringLiteral("app/language"), prefLang);
        bool loaded = false;
        QString resolvedLang;
        if (!prefLang.isEmpty()) {
            loaded = translator.load(QStringLiteral(":/i18n/qenna_") + prefLang);
            if (loaded) resolvedLang = prefLang;
        }
        if (!loaded) {
            for (const QString &locale : QLocale::system().uiLanguages()) {
                const QString code = appLanguageCode(QLocale(locale).name());
                if (code.isEmpty()) continue;
                if (translator.load(QStringLiteral(":/i18n/qenna_") + code)) {
                    loaded = true;
                    resolvedLang = code;
                    break;
                }
            }
        }
        // Locale do sistema sem tradução disponível: cai pro inglês (não pro
        // pt-BR do código-fonte) — só quem já é falante de português tende a
        // ter o Windows configurado em pt-BR.
        if (!loaded) {
            loaded = translator.load(QStringLiteral(":/i18n/qenna_en"));
            if (loaded) resolvedLang = QStringLiteral("en");
        }
        if (loaded) QApplication::installTranslator(&translator);
        // Textos do próprio Qt (Fechar, Cancelar, menu de copiar/colar). O
        // inglês não tem arquivo e segue o padrão do Qt.
        static QTranslator qtBaseTranslator;
        if (!resolvedLang.isEmpty() && qtBaseTranslator.load(QStringLiteral(":/i18n/qtbase_") + resolvedLang))
            QApplication::installTranslator(&qtBaseTranslator);
        // Primeira execução (sem preferência salva ainda): grava o idioma
        // detectado em app/language, senão o combo do Main Menu e os pontos
        // que leem essa chave direto (fora do QTranslator — GeoData,
        // WordCountPanel, etc.) ficariam presos assumindo pt-BR por default
        // enquanto a UI já mostra outro idioma.
        if (prefLang.isEmpty() && !resolvedLang.isEmpty()) {
            qs.setValue(QStringLiteral("app/language"), resolvedLang);
        }
    }

    const QStringList customFontFamilies = registerCustomFonts();

    // Mescla fontes customizadas com fontes do sistema (Calibri, Arial, Times
    // New Roman, Cambria, etc.), aplicando o mesmo filtro de subfamílias ópticas.
    QSet<QString> allFamilies(customFontFamilies.begin(), customFontFamilies.end());
    for (const QString &f : QFontDatabase::families()) {
        if (!kOpticalSizeRe.match(f).hasMatch())
            allFamilies.insert(f);
    }
    QStringList allFontFamilies = allFamilies.values();
    allFontFamilies.sort(Qt::CaseInsensitive);

    MainWindow window;
    window.setAvailableFontFamilies(allFontFamilies);
    QuickCover::setBundledFamilies(customFontFamilies);
    // toda janela com barra do sistema (Lousa, Timeline, avisos…) no tema, não só o editor
    WindowChrome::install();

    // Segura o splash até o tempo mínimo. Não é atraso fixo: se o carregamento
    // já passou disso — projeto grande, disco lento — não espera nada.
    while (showSplash && splashClock.elapsed() < kSplashMinMs) {
        QApplication::processEvents();
        QThread::msleep(kSplashFrameMs);
    }

    // Só revela a janela se já tem projeto carregado (autoOpen). Sem projeto,
    // o construtor agenda a abertura do Main Menu — e a MainWindow ganha
    // show() depois, quando o usuário escolher/criar um projeto.
    if (window.hasProjectLoaded()) {
        window.show();
        if (showSplash) splash.finish(&window);
    } else if (showSplash) {
        splash.close();
    }

    const QString smokeDir = qEnvironmentVariable("QENNA_SMOKE");
    if (!smokeDir.isEmpty()) runSmokeTest(smokeDir);
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_SPELLUI")) runSpellUiSmoke(qEnvironmentVariable("QENNA_SMOKE_SPELLUI"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_SPELL")) runSpellSmoke(qEnvironmentVariable("QENNA_SMOKE_SPELL"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_STATS")) runStatsSmoke(qEnvironmentVariable("QENNA_SMOKE_STATS"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_BACKUP")) runBackupSmoke(qEnvironmentVariable("QENNA_SMOKE_BACKUP"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_BACKUPUI")) runBackupUiSmoke(qEnvironmentVariable("QENNA_SMOKE_BACKUPUI"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_CVD")) runCvdSmoke(qEnvironmentVariable("QENNA_SMOKE_CVD"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_SCENEBTN")) runSceneBtnSmoke(qEnvironmentVariable("QENNA_SMOKE_SCENEBTN"));
    if (qEnvironmentVariableIsSet("QENNA_SMOKE_CLOSEPROJ"))
        runCloseProjectSmoke(qEnvironmentVariable("QENNA_SMOKE_CLOSEPROJ"), qEnvironmentVariable("QENNA_SMOKE_PROJECT"));
#ifdef Q_OS_LINUX
    // Teste da atualização pelo .deb (linux-build.yml): QENNA_TEST_DEB_UPDATE=
    // <arquivo.deb> instala esse .deb como se fosse a versão nova baixada.
    const QString debTest = qEnvironmentVariable("QENNA_TEST_DEB_UPDATE");
    if (!debTest.isEmpty())
        QTimer::singleShot(5000, &window, [&window, debTest]() { window.runDebUpdateTest(debTest); });
#endif

    return app.exec();
}
