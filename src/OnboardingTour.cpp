#include "OnboardingTour.h"

#include "A11y.h"
#include "Theme.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QStyle>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace {
constexpr int kCardWidth = 330;   // corpo do balão, sem a seta (padrão; setCardWidth muda)
constexpr int kArrow = 7;         // quanto a seta sai do corpo
constexpr int kGap = 10;          // entre o anel e a ponta da seta
constexpr int kHolePad = 4;       // o anel fica um pouco fora do alvo
constexpr int kMargin = 8;        // o balão não encosta na beira da janela

int panelRadius()
{
    QString r = Theme::panelBorderRadius();
    r.remove(QStringLiteral("px"));
    bool ok = false;
    const int v = r.trimmed().toInt(&ok);
    return ok ? qBound(0, v, 16) : 10;
}

QColor onAccent()
{
    const QColor a(Theme::accentDefault());
    return a.lightnessF() > 0.62 ? QColor(QStringLiteral("#15161e")) : QColor(Qt::white);
}

// O ✓ (feito, verde) e a → (o que fazer, cor de destaque), desenhados.
QPixmap actionGlyph(bool done, qreal dpr)
{
    QPixmap pm(QSize(14, 16) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(done ? Theme::accentSuccess() : Theme::accentDefault()), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (done) {
        p.drawPolyline(QPolygonF({ QPointF(2.5, 8.5), QPointF(5.5, 11.5), QPointF(11.5, 4.5) }));
    } else {
        p.drawLine(QPointF(2.5, 8), QPointF(11, 8));
        p.drawPolyline(QPolygonF({ QPointF(7.5, 4.5), QPointF(11, 8), QPointF(7.5, 11.5) }));
    }
    return pm;
}
}

// A camada: escurece tudo menos o alvo, desenha o anel (que pulsa de leve) e a
// sombra do balão. Não pega clique no passeio (o app continua usável); na
// janelinha pega, pra ela ser uma pergunta de verdade.
class TourShade : public QWidget
{
public:
    explicit TourShade(QWidget* parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }
    QRect hole;        // vazio = escurece tudo
    QRect area;        // vazio = o host inteiro escurece; senão só esta parte (cantos redondos)
    QList<QRect> clear;   // painéis abertos durante o passeio: sem sombra, sem anel
    QRect cardRect;    // pra sombra
    qreal pulse = 0.0;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath dim;
        if (area.isNull()) dim.addRect(QRectF(rect()));
        else dim.addRoundedRect(QRectF(area), panelRadius(), panelRadius());
        if (!hole.isNull()) {
            QPainterPath h;
            h.addRoundedRect(QRectF(hole), 9, 9);
            dim = dim.subtracted(h);
        }
        for (const QRect& c : clear) {
            QPainterPath h;
            h.addRect(QRectF(c));
            dim = dim.subtracted(h);
        }
        p.fillPath(dim, QColor(8, 9, 16, 118));

        if (!cardRect.isNull()) {
            const int r = panelRadius();
            p.setPen(Qt::NoPen);
            for (int i = 1; i <= 8; ++i) {
                p.setBrush(QColor(0, 0, 0, 9));
                p.drawRoundedRect(QRectF(cardRect).adjusted(-i, -i + 4, i, i + 4), r + i, r + i);
            }
        }

        if (!hole.isNull()) {
            QColor acc(Theme::accentDefault());
            QColor glow = acc;
            glow.setAlphaF(0.24 - 0.14 * pulse);
            const qreal gw = 4.0 + 5.0 * pulse;
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(glow, gw));
            p.drawRoundedRect(QRectF(hole).adjusted(-gw / 2 - 1, -gw / 2 - 1, gw / 2 + 1, gw / 2 + 1), 9 + gw / 2, 9 + gw / 2);
            p.setPen(QPen(acc, 2));
            p.drawRoundedRect(QRectF(hole).adjusted(1, 1, -1, -1), 8, 8);
        }
    }
};

// O balão: corpo arredondado com a setinha num dos lados, pintado à mão pra a
// seta e a borda serem uma peça só.
class TourCard : public QWidget
{
public:
    explicit TourCard(QWidget* parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }
    // Lado do balão de onde sai a seta (Top = seta em cima, apontando pra cima).
    // arrowOn = false: sem seta (janelinha, fim, passo sem alvo).
    bool arrowOn = false;
    Qt::Edge arrowEdge = Qt::TopEdge;
    int arrowPos = 0;

    void setArrow(bool on, Qt::Edge edge)
    {
        arrowOn = on;
        arrowEdge = edge;
        const int a = on ? kArrow : 0;
        layout()->setContentsMargins(16 + (edge == Qt::LeftEdge ? a : 0), 13 + (edge == Qt::TopEdge ? a : 0),
                                     16 + (edge == Qt::RightEdge ? a : 0), 12 + (edge == Qt::BottomEdge ? a : 0));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QRectF body = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (arrowOn) {
            switch (arrowEdge) {
            case Qt::TopEdge: body.setTop(body.top() + kArrow); break;
            case Qt::BottomEdge: body.setBottom(body.bottom() - kArrow); break;
            case Qt::LeftEdge: body.setLeft(body.left() + kArrow); break;
            case Qt::RightEdge: body.setRight(body.right() - kArrow); break;
            }
        }
        const int r = panelRadius();
        QPainterPath path;
        path.addRoundedRect(body, r, r);
        if (arrowOn) {
            QPolygonF tri;
            const qreal a = kArrow, c = arrowPos;
            switch (arrowEdge) {
            case Qt::TopEdge: tri << QPointF(c - a, body.top() + 1) << QPointF(c, body.top() - a) << QPointF(c + a, body.top() + 1); break;
            case Qt::BottomEdge: tri << QPointF(c - a, body.bottom() - 1) << QPointF(c, body.bottom() + a) << QPointF(c + a, body.bottom() - 1); break;
            case Qt::LeftEdge: tri << QPointF(body.left() + 1, c - a) << QPointF(body.left() - a, c) << QPointF(body.left() + 1, c + a); break;
            case Qt::RightEdge: tri << QPointF(body.right() - 1, c - a) << QPointF(body.right() + a, c) << QPointF(body.right() - 1, c + a); break;
            }
            QPainterPath t;
            t.addPolygon(tri);
            t.closeSubpath();
            path = path.united(t);
        }
        p.fillPath(path, QColor(Theme::panelBackground()));
        p.setPen(QPen(QColor(Theme::panelBorder()), 1));
        p.drawPath(path);
    }
};

// As trilhas das seções (Barra de cima, da esquerda, da direita).
class TourPips : public QWidget
{
public:
    explicit TourPips(QWidget* parent) : QWidget(parent) { setFixedSize(3 * 22, 8); }
    int count = 3, current = 0;
    void set(int n, int cur)
    {
        count = n;
        current = cur;
        setFixedSize(n * 22, 8);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const QColor acc(Theme::accentDefault()), edge(Theme::panelBorder());
        QColor past = acc;
        past.setAlphaF(0.45);
        for (int i = 0; i < count; ++i) {
            p.setBrush(i == current ? acc : i < current ? past : edge);
            p.drawRoundedRect(QRectF(i * 22, 2, 18, 4), 2, 2);
        }
    }
};

OnboardingTour::OnboardingTour(QWidget* host, const QStringList& sections, const QList<Step>& steps,
                               const QString& endText)
    : QObject(host)
    , m_host(host)
    , m_sections(sections)
    , m_steps(steps)
    , m_endText(endText)
{
    for (int i = 0; i < m_steps.size(); ++i) m_done << false;

    m_shade = new TourShade(host);
    m_card = new TourCard(host);
    m_card->setProperty("tourCard", true);   // o Contador não encolhe com clique no balão
    m_card->setAccessibleName(tr("Tutorial"));

    auto* lay = new QVBoxLayout(m_card);
    lay->setSpacing(0);
    lay->setSizeConstraint(QLayout::SetNoConstraint);

    auto* head = new QHBoxLayout;
    head->setSpacing(8);
    m_pips = new TourPips(m_card);
    head->addWidget(m_pips, 0, Qt::AlignVCenter);
    m_where = new QLabel(m_card);
    m_where->setObjectName(QStringLiteral("tourWhere"));
    head->addWidget(m_where, 1);
    lay->addLayout(head);
    lay->addSpacing(6);

    m_title = new QLabel(m_card);
    m_title->setObjectName(QStringLiteral("tourTitle"));
    m_title->setWordWrap(true);
    lay->addWidget(m_title);
    lay->addSpacing(4);

    m_text = new QLabel(m_card);
    m_text->setObjectName(QStringLiteral("tourText"));
    m_text->setWordWrap(true);
    m_text->setTextFormat(Qt::RichText);
    // Com leitor de tela, o link do Painel de Ajuda (último balão) também abre no teclado.
    m_text->setTextInteractionFlags(A11y::screenReaderOn() ? (Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard)
                                                           : Qt::LinksAccessibleByMouse);
    m_text->setOpenExternalLinks(false);
    connect(m_text, &QLabel::linkActivated, this, [this](const QString& href) {
        if (href == QLatin1String("qenna-help")) openHelp();
    });
    lay->addWidget(m_text);

    m_actionRow = new QWidget(m_card);
    auto* ar = new QHBoxLayout(m_actionRow);
    ar->setContentsMargins(0, 8, 0, 0);
    ar->setSpacing(6);
    m_actionIcon = new QLabel(m_actionRow);
    m_actionIcon->setFixedSize(14, 16);
    ar->addWidget(m_actionIcon, 0, Qt::AlignTop);
    m_action = new QLabel(m_actionRow);
    m_action->setObjectName(QStringLiteral("tourAction"));
    m_action->setWordWrap(true);
    ar->addWidget(m_action, 1);
    lay->addWidget(m_actionRow);

    m_noAsk = new QCheckBox(tr("Não perguntar nos próximos projetos"), m_card);
    m_noAsk->setObjectName(QStringLiteral("tourNoAsk"));
    m_noAsk->setCursor(Qt::PointingHandCursor);
    lay->addSpacing(10);
    lay->addWidget(m_noAsk);

    lay->addSpacing(12);
    auto* foot = new QHBoxLayout;
    foot->setSpacing(6);
    auto mk = [this](const QString& text, const char* name) {
        auto* b = new QToolButton(m_card);
        b->setText(text);
        b->setObjectName(QString::fromLatin1(name));
        b->setCursor(Qt::PointingHandCursor);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        return b;
    };
    m_skip = mk(tr("Pular"), "tourFlat");
    m_skip->setToolTip(tr("Sai do passeio. Ele fica na Ajuda, pra quando quiser."));
    m_back = mk(tr("Voltar"), "tourGhost");
    m_next = mk(tr("Próximo"), "tourPrimary");
    m_later = mk(tr("Agora não"), "tourGhost");
    foot->addWidget(m_skip);
    foot->addStretch(1);
    foot->addWidget(m_later);
    foot->addWidget(m_back);
    foot->addWidget(m_next);
    lay->addLayout(foot);

    connect(m_skip, &QToolButton::clicked, this, [this]() { close(false); });
    connect(m_back, &QToolButton::clicked, this, [this]() { back(); });
    connect(m_next, &QToolButton::clicked, this, [this]() {
        if (m_state == Invite) {
            emit inviteAnswered(true, m_noAsk->isChecked());
            go(Tour, 0);
        } else if (m_state == End) {
            close(true);
        } else {
            next();
        }
    });
    connect(m_later, &QToolButton::clicked, this, [this]() {
        emit inviteAnswered(false, m_noAsk->isChecked());
        releaseFocus();
        m_state = Idle;
        m_shade->hide();
        m_card->hide();
        deleteLater();
    });

    m_clock.setInterval(120);
    connect(&m_clock, &QTimer::timeout, this, [this]() { refresh(false); });

    m_pulse.setStartValue(0.0);
    m_pulse.setKeyValueAt(0.5, 1.0);
    m_pulse.setEndValue(0.0);
    m_pulse.setDuration(1800);
    m_pulse.setLoopCount(-1);
    m_pulse.setEasingCurve(QEasingCurve::InOutSine);
    connect(&m_pulse, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_shade->pulse = v.toReal();
        if (!m_shade->hole.isNull()) m_shade->update(m_shade->hole.adjusted(-14, -14, 14, 14));
    });

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged, this, [this]() {
        applyStyle();
        refresh(true);
    });
    host->installEventFilter(this);
    applyStyle();
}

OnboardingTour::~OnboardingTour()
{
    qApp->removeEventFilter(this);
    delete m_shade;
    delete m_card;
}

void OnboardingTour::applyStyle()
{
    const QColor acc(Theme::accentDefault());
    const QString hoverAcc = acc.lighter(112).name();
    m_card->setStyleSheet(Theme::qss(QStringLiteral(
        "QLabel#tourWhere { color: %3; font-size: 12px; }"
        "QLabel#tourTitle { color: %1; font-size: 15px; font-weight: 600; }"
        "QLabel#tourText { color: %2; font-size: 13px; }"
        "QLabel#tourAction { color: %5; font-size: 12px; }"
        "QLabel#tourAction[done=\"true\"] { color: %6; }"
        "QCheckBox#tourNoAsk { color: %2; font-size: 12px; spacing: 7px; }"
        "QToolButton#tourFlat { background: transparent; border: none; color: %3; padding: 5px 6px; font-size: 12px; }"
        "QToolButton#tourFlat:hover { color: %1; }"
        "QToolButton#tourGhost { background: transparent; border: 1px solid %4; color: %1; padding: 5px 12px;"
        "  border-radius: @radius-control; font-size: 12px; }"
        "QToolButton#tourGhost:hover { border-color: %5; }"
        "QToolButton#tourPrimary { background: %5; border: 1px solid %5; color: %7; padding: 5px 14px;"
        "  border-radius: @radius-control; font-size: 12px; font-weight: 600; }"
        "QToolButton#tourPrimary:hover { background: %8; border-color: %8; }"))
        .arg(Theme::textBright(), Theme::textPrimary(), Theme::textMuted(), Theme::panelBorder(),
             Theme::accentDefault(), Theme::accentSuccess(), onAccent().name(), hoverAcc));
    m_pips->update();
    m_card->update();
    m_shade->update();
}

void OnboardingTour::openInvite()
{
    go(Invite);
}

void OnboardingTour::startTour()
{
    const int first = nextShown(0, +1);
    if (first < 0) { close(true); return; }
    go(Tour, first);
}

namespace {
std::function<void(const QString&)>& helpOpener()
{
    static std::function<void(const QString&)> f;
    return f;
}
} // namespace

void OnboardingTour::setHelpOpener(std::function<void(const QString&)> open)
{
    helpOpener() = std::move(open);
}

QString OnboardingTour::helpNote() const
{
    if (m_helpTopic.isEmpty() || !helpOpener()) return QString();
    const QString link = QStringLiteral("<a href='qenna-help' style='color:%1;text-decoration:none;font-weight:600;'>%2</a>")
                             .arg(Theme::accentDefault(), tr("Painel de Ajuda"));
    return QStringLiteral("<br><br>") + tr("Caso ainda tenha dúvidas, você pode consultar a documentação de ajuda completa no %1.").arg(link);
}

void OnboardingTour::openHelp()
{
    const QString topic = m_helpTopic;
    const auto open = helpOpener();
    close(true);   // apaga o passeio (deleteLater): nada de this daqui pra baixo
    if (open) open(topic);
}

void OnboardingTour::stop()
{
    if (m_state != Idle) close(false);
}

void OnboardingTour::setSkipTip(const QString& tip)
{
    m_skip->setToolTip(tip);
}

bool OnboardingTour::skipped(int i) const
{
    if (i < 0 || i >= m_steps.size()) return true;
    const Step& s = m_steps.at(i);
    return s.skip && s.skip();
}

int OnboardingTour::nextShown(int from, int dir) const
{
    for (int i = from; i >= 0 && i < m_steps.size(); i += dir)
        if (!skipped(i)) return i;
    return -1;
}

void OnboardingTour::markDone(const QString& key)
{
    if (m_state != Tour || key.isEmpty() || m_step < 0 || m_step >= m_steps.size()) return;
    if (m_steps.at(m_step).key != key || m_done.at(m_step)) return;
    m_done[m_step] = true;
    refresh(true);
}

void OnboardingTour::go(State s, int step)
{
    if (!m_host) return;
    m_state = s;
    if (s == Tour) {
        m_step = qBound(0, step, int(m_steps.size()) - 1);
        if (m_steps.isEmpty()) { m_state = End; }
        else if (m_steps.at(m_step).enter) m_steps.at(m_step).enter();
    }
    // A janelinha é uma pergunta: segura o clique. O passeio deixa passar.
    m_shade->setAttribute(Qt::WA_TransparentForMouseEvents, m_state != Invite);
    m_shade->setGeometry(m_host->rect());
    m_shade->show();
    m_card->show();
    m_shade->raise();
    m_card->raise();
    qApp->removeEventFilter(this);
    qApp->installEventFilter(this);
    if (m_state == Tour) {
        if (m_pulse.state() != QAbstractAnimation::Running) m_pulse.start();
    } else {
        m_pulse.stop();
        m_shade->pulse = 0.0;
    }
    m_clock.start();
    refresh(true);
    ensureOnTop();
}

void OnboardingTour::next()
{
    if (m_state != Tour) return;
    const int n = nextShown(m_step + 1, +1);
    if (n >= 0) go(Tour, n);
    else if (m_endText.isEmpty()) close(true);   // dicas de ferramenta: acabou no último balão
    else go(End);
}

void OnboardingTour::back()
{
    if (m_state == End) {
        const int last = nextShown(int(m_steps.size()) - 1, -1);
        if (last >= 0) go(Tour, last);
        return;
    }
    if (m_state != Tour) return;
    const int p = nextShown(m_step - 1, -1);
    if (p >= 0) go(Tour, p);
}

void OnboardingTour::close(bool completed)
{
    releaseFocus();
    m_state = Idle;
    m_clock.stop();
    m_pulse.stop();
    qApp->removeEventFilter(this);
    m_shade->hide();
    m_card->hide();
    emit finished(completed);
    deleteLater();
}

QRect OnboardingTour::currentTarget() const
{
    if (m_state != Tour || m_step < 0 || m_step >= m_steps.size()) return QRect();
    const Step& s = m_steps.at(m_step);
    if (!s.target) return QRect();
    const QRect r = s.target();
    if (r.isNull() || r.width() < 2 || r.height() < 2) return QRect();
    return r.intersected(m_host ? m_host->rect() : r);
}

void OnboardingTour::refresh(bool force)
{
    if (!m_host || m_state == Idle) return;
    const bool hadFocus = cardHasFocus();
    bool changed = trackPanels() || force;

    if (m_state == Tour) {
        const Step& s = m_steps.at(m_step);
        if (!m_done.at(m_step) && s.poll && s.poll()) { m_done[m_step] = true; changed = true; }
        const QString text = s.text ? s.text() : QString();
        const QString did = (m_done.at(m_step) && s.did) ? s.did() : QString();
        // Voltar e "Entendi" dependem de quais passos aparecem agora (um passo
        // pode pular conforme o que está marcado na ferramenta).
        const bool backOn = nextShown(m_step - 1, -1) >= 0;
        const bool lastOn = m_endText.isEmpty() && nextShown(m_step + 1, +1) < 0;
        const QString sig = text + QLatin1Char(backOn ? '1' : '0') + QLatin1Char(lastOn ? '1' : '0');
        if (sig != m_lastText || did != m_lastDid) changed = true;
        const QRect t = currentTarget();
        if (t != m_lastTarget) changed = true;
        if (!changed) { ensureOnTop(); return; }
        m_lastText = sig;
        m_lastDid = did;
        m_lastTarget = t;

        int inSec = 0, k = 0;
        for (int i = 0; i < m_steps.size(); ++i) {
            // Balão que pula (não tem o que mostrar agora) não entra na conta.
            if (m_steps.at(i).section != s.section || (i != m_step && skipped(i))) continue;
            ++inSec;
            if (i <= m_step) ++k;
        }
        static_cast<TourPips*>(m_pips)->set(int(m_sections.size()), s.section);
        m_pips->setVisible(m_sections.size() > 1);   // uma ferramenta só: sem trilhas
        m_where->setText(tr("%1 · %2 de %3").arg(m_sections.value(s.section)).arg(k).arg(inSec));
        m_where->show();
        m_title->setText(s.title);
        m_text->setText(lastOn ? text + helpNote() : text);
        m_text->show();
        if (s.todo.isEmpty()) {
            m_actionRow->hide();
        } else {
            const bool ok = m_done.at(m_step);
            m_action->setText(ok ? did : s.todo);
            m_action->setProperty("done", ok);
            m_action->style()->unpolish(m_action);
            m_action->style()->polish(m_action);
            m_actionIcon->setPixmap(actionGlyph(ok, m_card->devicePixelRatioF()));
            m_actionRow->show();
        }
        m_noAsk->hide();
        m_later->hide();
        m_skip->show();
        m_back->setVisible(backOn);
        m_next->setText(lastOn ? tr("Entendi") : tr("Próximo"));
        m_shade->hole = t.isNull() ? QRect() : t.adjusted(-kHolePad, -kHolePad, kHolePad, kHolePad);
    } else if (m_state == Invite) {
        if (!changed) { ensureOnTop(); return; }
        m_pips->hide();
        m_where->hide();
        m_title->setText(tr("Quer uma ajuda pra começar?"));
        m_text->setText(tr("Um passeio curtinho pelas três barras do Qenna: o que tem em cada uma e onde ficam as coisas. "
                           "Dá pra sair quando quiser."));
        m_text->show();
        m_actionRow->hide();
        m_noAsk->show();
        m_skip->hide();
        m_back->hide();
        m_later->show();
        m_next->setText(tr("Quero ajuda"));
        m_shade->hole = QRect();
    } else {   // End
        if (!changed) { ensureOnTop(); return; }
        m_pips->hide();
        m_where->hide();
        m_title->setText(tr("Pronto, é isso"));
        m_text->setText(m_endText + helpNote());
        m_text->show();
        m_actionRow->hide();
        m_noAsk->hide();
        m_later->hide();
        m_skip->hide();
        m_back->show();
        m_next->setText(tr("Começar a escrever"));
        m_shade->hole = QRect();
        m_lastTarget = QRect();
    }
    place();
    ensureOnTop();
    speak(hadFocus);
}

namespace {
QString sentence(QString s)
{
    s = s.simplified();
    if (s.isEmpty()) return s;
    const QChar last = s.back();
    if (last != QLatin1Char('.') && last != QLatin1Char('!') && last != QLatin1Char('?') && last != QLatin1Char(':')
        && last != QChar(0x2026))
        s += QLatin1Char('.');
    return s;
}
}

bool OnboardingTour::cardHasFocus() const
{
    QWidget* f = QApplication::focusWidget();
    return f && m_card && (f == m_card || m_card->isAncestorOf(f));
}

QList<QWidget*> OnboardingTour::focusChain() const
{
    QList<QWidget*> out;
    // Na ordem em que se lê: o link da Ajuda (no texto), a caixinha, depois o rodapé.
    const bool link = m_text->textInteractionFlags().testFlag(Qt::LinksAccessibleByKeyboard)
        && m_text->text().contains(QLatin1String("qenna-help"));
    for (QWidget* w : { link ? static_cast<QWidget*>(m_text) : nullptr, static_cast<QWidget*>(m_noAsk),
                        static_cast<QWidget*>(m_skip), static_cast<QWidget*>(m_later), static_cast<QWidget*>(m_back),
                        static_cast<QWidget*>(m_next) })
        if (w && !w->isHidden() && w->isEnabled()) out << w;
    return out;
}

void OnboardingTour::releaseFocus()
{
    if (!m_srFocused || !cardHasFocus()) return;   // sem leitor, o foco nunca foi mexido
    if (m_returnFocus && m_returnFocus->isVisible() && m_returnFocus->isEnabled()) m_returnFocus->setFocus(Qt::OtherFocusReason);
    else if (m_host) m_host->setFocus(Qt::OtherFocusReason);
}

QString OnboardingTour::targetName() const
{
    const QRect t = currentTarget();
    if (t.isNull() || !m_host) return QString();
    // O maior widget visível que cabe no anel e tem nome. Um botão pequeno no
    // meio de uma barra inteira não serve (diria "Salvar" num passo sobre a
    // barra toda): precisa cobrir boa parte do anel. Camada por cima de tudo
    // (do tamanho da janela) não cabe no anel e fica de fora sozinha.
    const QRect fit = t.adjusted(-2 * kHolePad, -2 * kHolePad, 2 * kHolePad, 2 * kHolePad);
    const qint64 area = qint64(t.width()) * t.height();
    QString best;
    qint64 bestArea = 0;
    std::function<void(QWidget*)> walk = [&](QWidget* parent) {
        for (QObject* o : parent->children()) {
            auto* w = qobject_cast<QWidget*>(o);
            if (!w || w == m_card || w == m_shade || w->isWindow() || w->isHidden()) continue;
            const QRect r(w->mapTo(m_host.data(), QPoint(0, 0)), w->size());
            if (!r.intersects(t)) continue;
            const qint64 a = qint64(r.width()) * r.height();
            if (fit.contains(r) && a * 10 >= area * 4 && a > bestArea) {
                QAccessibleInterface* ai = QAccessible::queryAccessibleInterface(w);
                const QString n = ai ? ai->text(QAccessible::Name).simplified() : QString();
                if (!n.isEmpty()) { best = n; bestArea = a; }
            }
            walk(w);
        }
    };
    walk(m_host.data());
    return best;
}

void OnboardingTour::speak(bool hadFocus)
{
    if (!A11y::screenReaderOn() || m_state == Idle) return;
    QStringList parts;
    if (!m_where->isHidden()) parts << sentence(m_where->text());
    parts << sentence(m_title->text());
    parts << sentence(QTextDocumentFragment::fromHtml(m_text->text()).toPlainText());
    const QString target = targetName();
    if (!target.isEmpty()) parts << tr("Aponta para: %1.").arg(target);
    const bool done = m_state == Tour && m_step >= 0 && m_step < m_done.size() && m_done.at(m_step);
    const QString act = m_actionRow->isHidden() ? QString() : sentence(m_action->text());
    if (!act.isEmpty()) parts << act;
    parts.removeAll(QString());
    const QString full = parts.join(QLatin1Char(' '));
    m_card->setAccessibleDescription(full);
    m_next->setAccessibleDescription(full);

    const QString key = QString::number(int(m_state)) + QLatin1Char('|') + QString::number(m_step) + QLatin1Char('|')
        + m_title->text() + QLatin1Char('|') + m_text->text();
    const QString did = done ? act : QString();
    if (!hadFocus && !m_srFocused) {
        // 1ª vez: o foco vem pro balão. O leitor lê o botão e a explicação.
        QWidget* f = QApplication::focusWidget();
        if (f && !cardHasFocus()) m_returnFocus = f;
        m_srFocused = true;
        m_next->setFocus(Qt::TabFocusReason);
        A11y::speechLog(QStringLiteral("FOCO: %1 | %2").arg(m_next->text(), full));
    } else if (key != m_spokenKey) {
        A11y::announce(m_card, full);
    } else if (!did.isEmpty() && did != m_spokenDid) {
        A11y::announce(m_card, did);
    }
    // O botão que tinha o foco sumiu (o Voltar no primeiro passo): o foco fica no balão.
    if (hadFocus && !cardHasFocus()) m_next->setFocus(Qt::TabFocusReason);
    m_spokenKey = key;
    m_spokenDid = did;
}

void OnboardingTour::place()
{
    if (!m_host) return;
    const QRect host = m_host->rect();
    if (m_shade->geometry() != host) m_shade->setGeometry(host);
    const QRect t = m_shade->hole;
    const bool arrow = (m_state == Tour) && !t.isNull();

    // Lado: alvo no alto (a barra de cima) → balão embaixo; alvo na metade
    // esquerda → à direita dele; na direita → à esquerda.
    Qt::Edge edge = Qt::TopEdge;   // lado do balão por onde a seta sai
    if (arrow) {
        // Só peça deitada no alto (a barra de cima) ganha balão embaixo; a
        // plaquinha da RightBar, em pé, ganha balão do lado.
        if (t.top() < host.height() * 0.15 && t.width() >= t.height()) edge = Qt::TopEdge;
        else if (t.center().x() < host.width() / 2) edge = Qt::LeftEdge;
        else edge = Qt::RightEdge;
        if (m_state == Tour && m_step >= 0 && m_step < m_steps.size() && m_steps.at(m_step).side != Qt::Edge(0))
            edge = m_steps.at(m_step).side;
    }
    m_shade->area = m_dimArea ? m_dimArea() : QRect();
    // Alvo largo demais pra ter balão do lado (o Elenco inteiro da Timeline,
    // 11/12/2026): o balão desce pra baixo dele, senão saía da janela.
    if (arrow && edge != Qt::TopEdge && edge != Qt::BottomEdge) {
        const int sideW = (m_cardWidth > 0 ? m_cardWidth : kCardWidth) + kArrow;
        if (t.left() - sideW - kGap < kMargin && t.right() + kGap + sideW > host.width() - kMargin) edge = Qt::TopEdge;
    }
    m_card->setArrow(arrow, edge);
    const int w = qMin((m_cardWidth > 0 ? m_cardWidth : kCardWidth) + ((arrow && (edge == Qt::LeftEdge || edge == Qt::RightEdge)) ? kArrow : 0), host.width() - 2 * kMargin);
    m_card->setFixedWidth(w);
    m_card->layout()->invalidate();
    const int h = m_card->layout()->totalHeightForWidth(w);
    m_card->setFixedHeight(h);

    int x = 0, y = 0;
    if (!arrow) {
        x = (host.width() - w) / 2;
        y = (host.height() - h) / 2;
    } else if (edge == Qt::BottomEdge) {   // em cima do alvo (a barra com a Mesa aberta, 12/12/2026)
        x = qBound(kMargin, t.center().x() - w / 2, qMax(kMargin, host.width() - w - kMargin));
        y = qMax(kMargin, t.top() - h - kGap + kHolePad / 2);
        m_card->arrowPos = qBound(18, t.center().x() - x, w - 18);
    } else if (edge == Qt::TopEdge) {
        x = qBound(kMargin, t.center().x() - w / 2, qMax(kMargin, host.width() - w - kMargin));
        y = qMin(t.bottom() + kGap - kHolePad / 2, qMax(kMargin, host.height() - h - kMargin));
        m_card->arrowPos = qBound(18, t.center().x() - x, w - 18);
    } else {
        // A faixa de nomes da barra aberta ao lado do alvo: o balão sai depois
        // dela, pra não tampar os nomes ("passe o mouse e os nomes aparecem").
        int left = t.left(), right = t.right();
        for (const auto& b : std::as_const(m_bright)) {
            if (!b || b->objectName() != QLatin1String("barLabels")) continue;
            const QRect lr(b->mapTo(m_host, QPoint(0, 0)), b->size());
            if (lr.top() >= t.bottom() || lr.bottom() <= t.top()) continue;
            left = qMin(left, lr.left());
            right = qMax(right, lr.right());
        }
        if (edge == Qt::LeftEdge) {
            x = right + kGap;
            if (x + w > host.width() - kMargin) { edge = Qt::RightEdge; m_card->setArrow(true, edge); x = left - w - kGap; }
        } else {
            x = left - w - kGap;
            if (x < kMargin) { edge = Qt::LeftEdge; m_card->setArrow(true, edge); x = right + kGap; }
        }
        y = qBound(kMargin, t.center().y() - h / 2, qMax(kMargin, host.height() - h - kMargin));
        m_card->arrowPos = qBound(18, t.center().y() - y, h - 18);
    }
    m_card->setGeometry(x, y, w, h);

    QRect body = m_card->geometry();
    if (arrow) {
        if (edge == Qt::TopEdge) body.setTop(body.top() + kArrow);
        else if (edge == Qt::BottomEdge) body.setBottom(body.bottom() - kArrow);
        else if (edge == Qt::LeftEdge) body.setLeft(body.left() + kArrow);
        else if (edge == Qt::RightEdge) body.setRight(body.right() - kArrow);
    }
    m_shade->cardRect = body;
    m_shade->update();
    m_card->update();
}

void OnboardingTour::addPanelHost(QWidget* w)
{
    if (w && w != m_host) m_panelHosts << w;
}

bool OnboardingTour::trackPanels()
{
    if (!m_host) return false;
    // O que estava aberto quando o passeio começou fica escurecido. Um painel
    // que a pessoa abrir DURANTE o passeio (Manuscritos, uma gaveta, a faixa
    // de nomes da barra) ganha um recorte na sombra e aparece claro: quem
    // abriu quer ver. Sem mexer na ordem das camadas do app.
    QSet<QWidget*> now;
    QList<QWidget*> nowList;
    QList<QWidget*> roots { m_host.data() };
    for (const auto& h : m_panelHosts) if (h) roots << h.data();
    for (QWidget* root : roots) {
        for (QObject* o : root->children()) {
            auto* w = qobject_cast<QWidget*>(o);
            if (!w || w == m_shade || w == m_card || w->isWindow() || !w->isVisible()) continue;
            if (roots.contains(w)) continue;
            now.insert(w);
            nowList << w;
        }
    }
    if (!m_snapshot) {
        m_initialKids = now;
        m_snapshot = true;
    }
    m_initialKids.intersect(now);   // fechou e abriu de novo: aí já conta como aberto agora

    QList<QPointer<QWidget>> bright;
    QList<QRect> rects;
    for (QWidget* w : std::as_const(nowList)) {
        if (m_initialKids.contains(w)) continue;
        // Tela cheia (um modo, uma camada do app): não é painel.
        if (w->width() >= m_host->width() - 2 && w->height() >= m_host->height() - 2) continue;
        bright << w;
        rects << QRect(w->mapTo(m_host, QPoint(0, 0)), w->size());
    }
    const bool changed = rects != m_shade->clear;
    m_bright = bright;
    if (changed) {
        m_shade->clear = rects;
        m_shade->update();
    }
    return changed;
}

void OnboardingTour::ensureOnTop()
{
    if (!m_host) return;
    // A camada e o balão ficam por cima de tudo que mora direto na janela.
    const QObjectList kids = m_host->children();
    const int iShade = int(kids.indexOf(m_shade));
    const int iCard = int(kids.indexOf(m_card));
    bool covered = iCard < iShade;
    for (int i = iShade + 1; !covered && i < kids.size(); ++i) {
        auto* w = qobject_cast<QWidget*>(kids.at(i));
        if (!w || w == m_card || !w->isVisible() || w->isWindow()) continue;
        covered = true;
    }
    if (!covered) return;
    m_shade->raise();
    m_card->raise();
}

bool OnboardingTour::eventFilter(QObject* watched, QEvent* e)
{
    if (watched == m_host && e->type() == QEvent::Resize) {
        refresh(true);
        return false;
    }
    if (e->type() == QEvent::KeyPress && m_state != Idle) {
        auto* ke = static_cast<QKeyEvent*>(e);
        // Leitor de tela no balão: o Tab gira só pelos botões dele (como numa
        // janelinha), e o Enter aperta o botão com foco (o Qt só aperta no Espaço).
        if (cardHasFocus() && !(ke->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
            if ((ke->key() == Qt::Key_Tab || ke->key() == Qt::Key_Backtab) && A11y::screenReaderOn()) {
                const QList<QWidget*> chain = focusChain();
                if (!chain.isEmpty()) {
                    const bool backward = ke->key() == Qt::Key_Backtab || (ke->modifiers() & Qt::ShiftModifier);
                    int i = int(chain.indexOf(QApplication::focusWidget()));
                    i = i < 0 ? 0 : (i + (backward ? -1 : 1) + int(chain.size())) % int(chain.size());
                    chain.at(i)->setFocus(backward ? Qt::BacktabFocusReason : Qt::TabFocusReason);
                    A11y::speechLog(QStringLiteral("TAB: %1").arg(chain.at(i)->accessibleName().isEmpty()
                        ? (qobject_cast<QAbstractButton*>(chain.at(i)) ? qobject_cast<QAbstractButton*>(chain.at(i))->text() : QStringLiteral("texto"))
                        : chain.at(i)->accessibleName()));
                }
                return true;
            }
            if ((ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) && !ke->isAutoRepeat()) {
                if (auto* b = qobject_cast<QToolButton*>(QApplication::focusWidget())) { b->click(); return true; }
            }
        }
        if (ke->key() == Qt::Key_Escape && !ke->isAutoRepeat()
            && !QApplication::activePopupWidget() && !QApplication::activeModalWidget()
            && QApplication::activeWindow() == (m_host ? m_host->window() : nullptr)) {
            QWidget* f = QApplication::focusWidget();
            const bool typing = f && m_state != Invite
                && (qobject_cast<QLineEdit*>(f) || qobject_cast<QAbstractSpinBox*>(f));
            const bool toolBusy = m_state == Tour && m_escBusy && m_escBusy();
            if (!typing && !toolBusy) {
                if (m_state == Invite) m_later->click();
                else close(false);
                return true;
            }
        }
    }
    return QObject::eventFilter(watched, e);
}
