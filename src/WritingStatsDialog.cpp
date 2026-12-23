#include "WritingStatsDialog.h"

#include "CounterPanelParts.h"
#include "Theme.h"
#include "WordCounter.h"

#include <QDate>
#include <QFile>
#include <QCoreApplication>
#include <QFrame>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QApplication>
#include <QJsonArray>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QSvgRenderer>
#include <QVBoxLayout>

namespace {

// Locale usada só pra formatação numérica — precisa acompanhar o idioma do
// app, não ficar fixa em pt-BR (ver app/language no QSettings).
QLocale statsLocale() {
    QSettings qs;
    const QString lang = qs.value(QStringLiteral("app/language")).toString();
    return lang.isEmpty() ? QLocale(QLocale::Portuguese, QLocale::Brazil) : QLocale(lang);
}

QPixmap renderIcon(const QString& path, const QColor& color, int sz = 14)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QString svg = QString::fromUtf8(f.readAll());

    static const QRegularExpression fillRx(QStringLiteral("fill=\"#[0-9a-fA-F]+\""));
    static const QRegularExpression strokeRx(QStringLiteral("stroke=\"#[0-9a-fA-F]+\""));
    svg.replace(fillRx,   QStringLiteral("fill=\"%1\"").arg(color.name()));
    svg.replace(strokeRx, QStringLiteral("stroke=\"%1\"").arg(color.name()));

    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pix(sz, sz);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    renderer.render(&p);
    return pix;
}

QString fmtMs(qint64 ms)
{
    const qint64 totalMin = ms / 60000;
    const qint64 h = totalMin / 60;
    const qint64 m = totalMin % 60;
    if (h > 0) return QStringLiteral("%1h %2min").arg(h).arg(m);
    return QStringLiteral("%1min").arg(m);
}

} // namespace

WritingStatsDialog::WritingStatsDialog(WordCounter* counter, QWidget* parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
    , m_counter(counter)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setAttribute(Qt::WA_DeleteOnClose, true);
    setObjectName(QStringLiteral("writingStatsDialog"));
    setModal(false);
    buildUi();
    qApp->installEventFilter(this);
}

bool WritingStatsDialog::eventFilter(QObject* watched, QEvent* event)
{
    // Clique em qualquer lugar fora da janela fecha. O clique segue adiante: se
    // caiu num botão do app, o botão funciona normalmente.
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::NonClientAreaMouseButtonPress) {
        auto* w = qobject_cast<QWidget*>(watched);
        if (w && w->window() != this && isVisible()) {
            const QPoint g = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
            if (!frameGeometry().contains(g)) close();
        }
    }
    return QDialog::eventFilter(watched, event);
}

void WritingStatsDialog::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) { close(); return; }
    QDialog::keyPressEvent(event);
}

void WritingStatsDialog::buildUi()
{
    const QJsonObject& prog = m_counter ? m_counter->settings().progress : QJsonObject{};
    QLocale loc = statsLocale();
    // Qt::DayOfWeek: 1 = segunda ... 7 = domingo.
    const QString weekdays[] = {
        tr("Segunda"), tr("Terça"),   tr("Quarta"),
        tr("Quinta"),  tr("Sexta"),   tr("Sábado"),
        tr("Domingo")
    };
    // O que é "do mês" e "do dia da semana" segue o tipo da meta (palavras ou minutos).
    const bool timeGoal = m_counter && m_counter->settings().goalType == QLatin1String("time");

    // ── Cálculo das estatísticas ──────────────────────────────────────────────

    int totalDaysMet = 0;
    int recordWords  = 0;
    QString recordDate;
    qint64 totalTimeMs = 0;
    qint64 totalWords  = 0;
    QHash<QString, int> docDays;                  // docKey → dias que aparece

    for (const QString& dateKey : prog.keys()) {
        const QJsonObject day = prog.value(dateKey).toObject();
        const int w    = day.value(QStringLiteral("words")).toInt(0);
        const qint64 t = static_cast<qint64>(day.value(QStringLiteral("timeMs")).toDouble(0));
        if (w == 0 && t == 0) continue;

        totalWords  += w;
        totalTimeMs += t;
        if (m_counter && m_counter->dayMetGoal(dateKey)) ++totalDaysMet;
        if (w > recordWords) { recordWords = w; recordDate = dateKey; }

        for (const auto& v : day.value(QStringLiteral("docs")).toArray())
            docDays[v.toString()]++;
    }

    // Documento mais trabalhado
    QString topDocKey; int topDocDays = 0;
    for (auto it = docDays.cbegin(); it != docDays.cend(); ++it)
        if (it.value() > topDocDays) { topDocDays = it.value(); topDocKey = it.key(); }
    const QString topDocName = (!topDocKey.isEmpty() && m_counter)
        ? m_counter->docDisplayName(topDocKey) : QString();

    const int streak    = m_counter ? m_counter->currentStreak()  : 0;
    const int maxStreak = m_counter ? m_counter->longestStreak()  : 0;
    int activeDays = 0, wordsPerDay = 0, minutesPerDay = 0;
    if (m_counter) m_counter->writingAverages(activeDays, wordsPerDay, minutesPerDay);

    // Meses (Lab "Meta do mês", 22/12/2026): do primeiro registro até hoje.
    const QDate today = m_counter ? m_counter->goalToday() : QDate::currentDate();
    const QDate first = m_counter ? m_counter->firstRecordedDay() : QDate();
    QVector<MonthGoal> closed;   // meses fechados com alguma meta ou escrita
    QVector<MonthGoal> recent;   // os últimos 6, com o de hoje
    MonthGoal cur;
    MonthGoal prev;              // o mês passado, se já havia registro nele
    if (m_counter && first.isValid()) {
        const QDate firstMonth(first.year(), first.month(), 1);
        const QDate curMonth(today.year(), today.month(), 1);
        for (QDate m = firstMonth; m <= curMonth; m = m.addMonths(1)) {
            const MonthGoal mg = m_counter->monthGoal(m);
            if (mg.current) cur = mg;
            else if (mg.target > 0 || mg.total > 0) closed.append(mg);
            if (m == curMonth.addMonths(-1)) prev = mg;
            if (m >= curMonth.addMonths(-5)) recent.append(mg);
        }
    }
    int metMonths = 0;
    double sumMonths = 0;
    int bestMonth = -1;
    for (int i = 0; i < closed.size(); ++i) {
        const MonthGoal& mg = closed[i];
        if (mg.target > 0 && mg.total >= mg.target) ++metMonths;
        sumMonths += mg.total;
        if (bestMonth < 0 || mg.total > closed[bestMonth].total) bestMonth = i;
    }

    // Dias da semana: a média de TODOS os dias desde o primeiro registro (dia
    // sem escrita conta como zero; folga não entra), pra o "menos" querer dizer
    // alguma coisa. Hoje fica de fora porque ainda não acabou.
    double wdSum[8] = { 0 };
    int wdCount[8] = { 0 };
    if (m_counter && first.isValid()) {
        for (QDate d = first; d < today; d = d.addDays(1)) {
            const QString k = d.toString(Qt::ISODate);
            if (m_counter->offDayType(k) != WordCounter::OffDayType::None) continue;
            const QJsonObject day = prog.value(k).toObject();
            const double v = timeGoal
                ? qBound<qint64>(0, static_cast<qint64>(day.value(QStringLiteral("timeMs")).toDouble(0)), 86400000LL) / 60000.0
                : qMax(0, day.value(QStringLiteral("words")).toInt(0));
            wdSum[d.dayOfWeek()] += v;
            ++wdCount[d.dayOfWeek()];
        }
    }
    int bestWd = -1, worstWd = -1, wdDays = 0;
    double bestWdAvg = -1, worstWdAvg = 0;
    for (int w = 1; w <= 7; ++w) {
        if (wdCount[w] == 0) continue;
        wdDays += wdCount[w];
        const double a = wdSum[w] / wdCount[w];
        if (a > bestWdAvg) { bestWdAvg = a; bestWd = w; }
        if (worstWd < 0 || a < worstWdAvg) { worstWdAvg = a; worstWd = w; }
    }
    // Duas semanas inteiras antes de desenhar as barras e apontar o dia mais fraco.
    const bool showWeek = wdDays >= 14 && bestWdAvg > 0;

    auto fmtAmount = [&](double v, bool withUnit) -> QString {
        if (timeGoal) {
            const int mins = int(qRound64(v));
            const int h = mins / 60, m = mins % 60;
            if (h > 0 && m > 0) return tr("%1 h %2 min").arg(h).arg(m);
            if (h > 0) return tr("%1 h").arg(h);
            return tr("%1 min").arg(m);
        }
        const QString n = loc.toString(qRound64(v));
        return withUnit ? tr("%1 palavras").arg(n) : n;
    };
    // Curto, pra caber em cima das barras.
    auto fmtShort = [&](double v) -> QString {
        if (timeGoal) {
            const int mins = int(qRound64(v));
            return mins >= 60 ? tr("%1h%2").arg(mins / 60).arg(mins % 60, 2, 10, QLatin1Char('0'))
                              : tr("%1min").arg(mins);
        }
        if (v >= 10000) return tr("%1 mil").arg(loc.toString(v / 1000.0, 'f', 1));
        return loc.toString(qRound64(v));
    };
    auto monthCap = [&](const QDate& m) {
        QString n = loc.standaloneMonthName(m.month(), QLocale::LongFormat);
        if (!n.isEmpty()) n[0] = n[0].toUpper();
        if (m.year() != today.year()) n += QLatin1Char(' ') + QString::number(m.year());
        return n;
    };

    // ── UI ───────────────────────────────────────────────────────────────────

    const QColor iconColor = QColor(Theme::textMuted());
    const QColor accentColor = QColor(Theme::accentDefault());

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // Header
    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("statsHeader"));
    auto* headerLay = new QHBoxLayout(header);
    headerLay->setContentsMargins(14, 10, 8, 10);
    headerLay->setSpacing(6);

    auto* titleLbl = new QLabel(tr("Estatísticas"), header);
    titleLbl->setObjectName(QStringLiteral("statsTitle"));
    headerLay->addWidget(titleLbl);
    headerLay->addStretch();

    auto* closeBtn = new QPushButton(QStringLiteral("✕"), header);
    closeBtn->setObjectName(QStringLiteral("statsClose"));
    closeBtn->setFixedSize(22, 22);
    closeBtn->setCursor(Qt::PointingHandCursor);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);
    headerLay->addWidget(closeBtn);

    outer->addWidget(header);

    // Separador
    auto* sep0 = new QFrame(this);
    sep0->setFrameShape(QFrame::HLine);
    sep0->setObjectName(QStringLiteral("statsSep"));
    outer->addWidget(sep0);

    // Corpo de conteúdo, com rolagem: com os meses e os dias da semana a janela
    // ficou comprida demais pra telas pequenas (pedido do Pe, 23/12).
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("statsScroll"));
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidgetResizable(true);
    auto* body = new QWidget(scroll);
    body->setObjectName(QStringLiteral("statsBody"));
    auto* bodyLay = new QVBoxLayout(body);
    bodyLay->setContentsMargins(14, 12, 14, 14);
    bodyLay->setSpacing(8);

    // Helper: linha de stat com ícone SVG
    auto addStat = [&](const QString& iconPath, const QString& label, const QString& value,
                       bool accent = false) {
        auto* row = new QHBoxLayout();
        row->setSpacing(8);

        auto* iconLbl = new QLabel(body);
        iconLbl->setFixedSize(14, 14);
        const QPixmap pix = renderIcon(iconPath, accent ? accentColor : iconColor, 14);
        if (!pix.isNull()) iconLbl->setPixmap(pix);
        row->addWidget(iconLbl);

        auto* labelLbl = new QLabel(label, body);
        labelLbl->setObjectName(QStringLiteral("statsLabel"));
        row->addWidget(labelLbl);

        row->addStretch();

        auto* valueLbl = new QLabel(value, body);
        valueLbl->setObjectName(accent
            ? QStringLiteral("statsValueAccent")
            : QStringLiteral("statsValue"));
        row->addWidget(valueLbl);

        bodyLay->addLayout(row);
    };

    // Helper: separador de seção
    auto addSection = [&](const QString& title) {
        if (bodyLay->count() > 0) {
            auto* s = new QFrame(body);
            s->setFrameShape(QFrame::HLine);
            s->setObjectName(QStringLiteral("statsSep"));
            bodyLay->addWidget(s);
        }
        auto* lbl = new QLabel(title.toUpper(), body);
        lbl->setObjectName(QStringLiteral("statsSectionTitle"));
        bodyLay->addWidget(lbl);
    };

    // — Conquistas —
    addSection(tr("Conquistas"));
    addStat(QStringLiteral(":/icons/check.svg"),
            tr("Dias com meta batida"),
            loc.toString(totalDaysMet));
    addStat(QStringLiteral(":/icons/stats-streak.svg"),
            tr("Streak atual"),
            tr("%1 dia(s)").arg(streak),
            streak >= 3);
    addStat(QStringLiteral(":/icons/elements/crown.svg"),
            tr("Maior streak"),
            tr("%1 dia(s)").arg(maxStreak));
    if (!closed.isEmpty()) {
        addStat(QStringLiteral(":/icons/elements/star.svg"),
                tr("Meses com meta batida"),
                tr("%1 de %2").arg(metMonths).arg(closed.size()));
    }

    // — Produção —
    addSection(tr("Produção"));
    addStat(QStringLiteral(":/icons/elements/book.svg"),
            tr("Total de palavras escritas"),
            loc.toString(static_cast<int>(totalWords)));
    addStat(QStringLiteral(":/icons/stats-clock.svg"),
            tr("Tempo total de escrita"),
            fmtMs(totalTimeMs));
    if (recordWords > 0) {
        const QDate rd = QDate::fromString(recordDate, Qt::ISODate);
        const QString rdStr = rd.isValid()
            ? rd.toString(QStringLiteral("dd/MM/yy"))
            : recordDate;
        addStat(QStringLiteral(":/icons/elements/star.svg"),
                tr("Recorde diário"),
                tr("%1 pal. (%2)").arg(loc.toString(recordWords)).arg(rdStr),
                true);
    }
    addStat(QStringLiteral(":/icons/leftbar/timeline.svg"),
            tr("Dias ativos"),
            loc.toString(activeDays));
    addStat(QStringLiteral(":/icons/stats-chart.svg"),
            tr("Média por dia ativo"),
            tr("%1 palavras").arg(loc.toString(wordsPerDay)));
    if (!closed.isEmpty()) {
        addStat(QStringLiteral(":/icons/leftbar/timeline.svg"),
                tr("Média por mês"),
                fmtAmount(sumMonths / closed.size(), true));
        if (bestMonth >= 0 && closed[bestMonth].total > 0) {
            addStat(QStringLiteral(":/icons/elements/crown.svg"),
                    tr("Melhor mês"),
                    tr("%1 (%2)").arg(monthCap(closed[bestMonth].month),
                                      fmtAmount(closed[bestMonth].total, false)));
        }
    }

    // — Mês a mês — (os últimos 6, com um risquinho na altura da meta de cada um)
    if (recent.size() >= 2) {
        addSection(tr("Mês a mês"));
        double bestRecent = -1;
        for (const MonthGoal& mg : recent)
            if (!mg.current && mg.total > bestRecent) bestRecent = mg.total;
        QVector<CounterBarChart::Bar> bars;
        QStringList spoken;
        for (const MonthGoal& mg : recent) {
            CounterBarChart::Bar b;
            b.value = mg.total;
            b.target = mg.target > 0 ? mg.target : -1;
            QString shortName = loc.standaloneMonthName(mg.month.month(), QLocale::ShortFormat);
            if (shortName.endsWith(QLatin1Char('.'))) shortName.chop(1);
            b.label = shortName.toLower();
            const bool done = mg.target > 0 && mg.total >= mg.target;
            if (mg.current) b.tone = done ? CounterBarChart::Tone::SuccessFaded : CounterBarChart::Tone::AccentFaded;
            else            b.tone = done ? CounterBarChart::Tone::Success : CounterBarChart::Tone::Accent;
            b.strongLabel = mg.current;
            if (mg.current || (mg.total > 0 && mg.total == bestRecent)) b.valueText = fmtShort(mg.total);
            QString tip = monthCap(mg.month);
            if (mg.current) tip += tr(" (até hoje)");
            tip += QLatin1Char('\n') + (mg.target > 0
                ? tr("%1 de %2 · %3%").arg(fmtAmount(mg.total, false), fmtAmount(mg.target, true))
                      .arg(int(mg.fraction() * 100))
                : fmtAmount(mg.total, true));
            if (done) tip += QStringLiteral(" ★");
            b.tooltip = tip;
            spoken << tip.replace(QLatin1Char('\n'), QStringLiteral(": "));
            bars.append(b);
        }
        auto* chart = new CounterBarChart(body);
        chart->setBars(bars, 112);
        chart->setAccessibleName(tr("Mês a mês"));
        chart->setAccessibleDescription(spoken.join(QStringLiteral(". ")));
        bodyLay->addWidget(chart);

        // Comparação justa: até o mesmo dia do mês passado, não o mês inteiro.
        if (prev.days > 0 && (prev.total > 0 || prev.target > 0)) {
            const int dayN = qMin(today.day(), prev.days);
            const double prevSame = prev.actual.value(dayN);
            QString cmp = tr("Até o dia %1: <b>%2</b> em %3, %4 em %5")
                .arg(today.day())
                .arg(fmtAmount(cur.total, false),
                     loc.monthName(cur.month.month(), QLocale::LongFormat),
                     fmtAmount(prevSame, false),
                     loc.monthName(prev.month.month(), QLocale::LongFormat));
            if (prevSame > 0) {
                const int diff = int(qRound((cur.total / prevSame - 1.0) * 100.0));
                const QString c = diff >= 0 ? Theme::toColor(Theme::accentSuccess()).name()
                                            : Theme::toColor(Theme::textMuted()).name();
                cmp += QStringLiteral(" <span style='color:%1;'>(%2%3%)</span>")
                           .arg(c, diff >= 0 ? QStringLiteral("+") : QStringLiteral("−"))
                           .arg(qAbs(diff));
            }
            auto* cmpLbl = new QLabel(cmp, body);
            cmpLbl->setObjectName(QStringLiteral("statsCmp"));
            cmpLbl->setTextFormat(Qt::RichText);
            cmpLbl->setWordWrap(true);
            bodyLay->addWidget(cmpLbl);
        }
    }

    // — Hábitos —
    addSection(tr("Hábitos"));
    if (showWeek) {
        // Segunda a domingo; as letras são as do calendário do contador.
        static const char* const kLetter[8] = { "", "S", "T", "Q", "Q", "S", "S", "D" };
        static const char* const kLetterCtx[8] = { "",
            "calendar weekday abbrev: Monday", "calendar weekday abbrev: Tuesday",
            "calendar weekday abbrev: Wednesday", "calendar weekday abbrev: Thursday",
            "calendar weekday abbrev: Friday", "calendar weekday abbrev: Saturday",
            "calendar weekday abbrev: Sunday" };
        QVector<CounterBarChart::Bar> bars;
        QStringList spoken;
        for (int w = 1; w <= 7; ++w) {
            CounterBarChart::Bar b;
            const double avg = wdCount[w] ? wdSum[w] / wdCount[w] : 0;
            b.value = avg;
            b.label = QCoreApplication::translate("WordCounterCalendar", kLetter[w], kLetterCtx[w]);
            const bool isBest = w == bestWd, isWorst = w == worstWd && worstWd != bestWd;
            b.tone = isBest ? CounterBarChart::Tone::Accent
                   : isWorst ? CounterBarChart::Tone::Faint : CounterBarChart::Tone::Muted;
            b.strongLabel = isBest || isWorst;
            if (isBest || isWorst) b.valueText = fmtShort(avg);
            b.tooltip = tr("%1: média de ~%2 por dia").arg(weekdays[w - 1], fmtAmount(avg, true));
            spoken << b.tooltip;
            bars.append(b);
        }
        auto* chart = new CounterBarChart(body);
        chart->setBars(bars, 74);
        chart->setAccessibleName(tr("Dias da semana"));
        chart->setAccessibleDescription(spoken.join(QStringLiteral(". ")));
        bodyLay->addWidget(chart);
    }
    if (bestWd >= 1 && bestWd <= 7 && bestWdAvg > 0) {
        addStat(QStringLiteral(":/icons/leftbar/timeline.svg"),
                tr("Dia mais produtivo"),
                timeGoal ? tr("%1 (~%2)").arg(weekdays[bestWd - 1], fmtAmount(bestWdAvg, false))
                         : tr("%1 (~%2 pal.)").arg(weekdays[bestWd - 1])
                               .arg(loc.toString(int(qRound(bestWdAvg / 10.0) * 10))));
    }
    if (showWeek && worstWd >= 1 && worstWd != bestWd) {
        addStat(QStringLiteral(":/icons/stats-chart.svg"),
                tr("Dia menos produtivo"),
                timeGoal ? tr("%1 (~%2)").arg(weekdays[worstWd - 1], fmtAmount(worstWdAvg, false))
                         : tr("%1 (~%2 pal.)").arg(weekdays[worstWd - 1])
                               .arg(loc.toString(int(qRound(worstWdAvg / 10.0) * 10))));
    }
    if (!topDocName.isEmpty()) {
        addStat(QStringLiteral(":/icons/elements/chapter.svg"),
                tr("Doc. mais trabalhado"),
                tr("%1 (%2d)").arg(topDocName).arg(topDocDays));
    }

    scroll->setWidget(body);
    outer->addWidget(scroll);

    // ── Stylesheet ───────────────────────────────────────────────────────────
    setStyleSheet(Theme::qss(QStringLiteral(R"(
        QDialog#writingStatsDialog {
            background: %1;
            border: 1px solid %3;
            border-radius: @radius-panel;
        }
        QWidget#statsHeader, QWidget#statsBody { background: transparent; }
        QScrollArea#statsScroll { background: transparent; border: none; }
        QScrollArea#statsScroll > QWidget > QWidget#statsBody { background: transparent; }
        QScrollArea#statsScroll QScrollBar:vertical { width: 8px; background: transparent; margin: 0; }
        QScrollArea#statsScroll QScrollBar::handle:vertical { background: %7; border-radius: 3px; min-height: 24px; margin: 0 2px; }
        QScrollArea#statsScroll QScrollBar::add-line:vertical,
        QScrollArea#statsScroll QScrollBar::sub-line:vertical { height: 0; }
        QScrollArea#statsScroll QScrollBar::add-page:vertical,
        QScrollArea#statsScroll QScrollBar::sub-page:vertical { background: transparent; }
        QLabel#statsCmp { color: %4; font-size: 10px; }
        QLabel#statsTitle {
            color: %5;
            font-size: 12px;
            font-weight: 700;
        }
        QPushButton#statsClose {
            background: transparent;
            color: %4;
            border: none;
            border-radius: @radius-control;
            font-size: 10px;
        }
        QPushButton#statsClose:hover { background: %2; color: %5; }
        QFrame#statsSep {
            background: %3;
            border: none;
            max-height: 1px;
            margin: 2px 0;
        }
        QLabel#statsSectionTitle {
            color: %6;
            font-size: 9px;
            font-weight: 800;
            letter-spacing: 0.8px;
        }
        QLabel#statsLabel {
            color: %4;
            font-size: 11px;
        }
        QLabel#statsValue {
            color: %5;
            font-size: 11px;
            font-weight: 600;
        }
        QLabel#statsValueAccent {
            color: %6;
            font-size: 11px;
            font-weight: 700;
        }
    )"))
        .arg(Theme::panelBackground(),  // 1
             Theme::hoverOverlay(),     // 2
             Theme::panelBorder(),      // 3
             Theme::textPrimary(),      // 4
             Theme::textBright(),       // 5
             Theme::accentDefault(),    // 6
             Theme::subtleBorder()));   // 7

    setFixedWidth(310);
    // Altura: a do conteúdo, até um limite; passou disso, rola.
    QScreen* scr = parentWidget() && parentWidget()->screen() ? parentWidget()->screen()
                                                              : QGuiApplication::primaryScreen();
    const int maxBody = qMax(240, qMin(560, (scr ? scr->availableGeometry().height() : 800) - 140));
    QLayout* bl = body->layout();
    bl->activate();
    const int contentH = bl->hasHeightForWidth() ? bl->totalHeightForWidth(310) : bl->sizeHint().height();
    scroll->setFixedHeight(qMin(contentH, maxBody));
    adjustSize();
}
