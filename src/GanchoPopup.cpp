#include "GanchoPopup.h"

#include "Theme.h"

#include <QApplication>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include "GanchoDueStepper.h"
#include <QVBoxLayout>

namespace {
constexpr int kWidth = 340;
constexpr int kListMaxH = 260;
}

GanchoPopup::GanchoPopup(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("ganchoPopup"));
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint
                   | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint);
    setFocusPolicy(Qt::ClickFocus);

    buildUi();
    applyTheme();

    auto* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(20);
    shadow->setColor(QColor(0, 0, 0, 180));
    shadow->setOffset(0, 3);
    setGraphicsEffect(shadow);

    connect(Theme::Manager::instance(), &Theme::Manager::themeChanged,
            this, &GanchoPopup::applyTheme);
    hide();
    qApp->installEventFilter(this);
}

void GanchoPopup::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 10, 12, 12);
    root->setSpacing(8);

    m_header = new QLabel(this);
    m_header->setObjectName(QStringLiteral("gpHeader"));
    root->addWidget(m_header);

    m_source = new QLabel(this);
    m_source->setObjectName(QStringLiteral("gpSource"));
    m_source->setWordWrap(true);
    root->addWidget(m_source);

    m_preview = new QLabel(this);
    m_preview->setObjectName(QStringLiteral("gpPreview"));
    m_preview->setWordWrap(true);
    root->addWidget(m_preview);

    // ---- Marcar ----
    m_createBox = new QWidget(this);
    auto* cl = new QVBoxLayout(m_createBox);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(6);
    auto* nameLabel = new QLabel(tr("Nome do gancho"), m_createBox);
    nameLabel->setObjectName(QStringLiteral("gpFieldLabel"));
    cl->addWidget(nameLabel);
    m_nameEdit = new QLineEdit(m_createBox);
    m_nameEdit->setObjectName(QStringLiteral("gpName"));
    m_nameEdit->setPlaceholderText(tr("Ex: A carta sem remetente"));
    connect(m_nameEdit, &QLineEdit::returnPressed, this, &GanchoPopup::emitCreate);
    connect(m_nameEdit, &QLineEdit::textChanged, this, [this](const QString& t) {
        if (m_okBtn) m_okBtn->setEnabled(!t.trimmed().isEmpty());
    });
    cl->addWidget(m_nameEdit);
    // Prazo (ideia do Pe): passou do capítulo e o gancho ainda está aberto, o
    // Qenna avisa. Opcional; "Sem prazo" é o padrão.
    auto* dueRow = new QHBoxLayout();
    dueRow->setSpacing(8);
    auto* dueLabel = new QLabel(tr("Fechar em até"), m_createBox);
    dueLabel->setObjectName(QStringLiteral("gpFieldLabel"));
    dueRow->addWidget(dueLabel);
    m_dueSpin = new GanchoDueStepper(m_createBox);
    m_dueSpin->setToolTip(tr("Quantos capítulos depois deste o gancho deve fechar. Chegando lá com ele aberto, o Qenna avisa."));
    dueRow->addWidget(m_dueSpin);
    dueRow->addStretch(1);
    cl->addLayout(dueRow);
    auto* row = new QHBoxLayout();
    row->addStretch(1);
    m_cancelBtn = new QPushButton(tr("Cancelar"), m_createBox);
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    connect(m_cancelBtn, &QPushButton::clicked, this, [this]() { hide(); emit cancelled(); });
    row->addWidget(m_cancelBtn);
    m_okBtn = new QPushButton(tr("Marcar"), m_createBox);
    m_okBtn->setObjectName(QStringLiteral("gpOk"));
    m_okBtn->setCursor(Qt::PointingHandCursor);
    connect(m_okBtn, &QPushButton::clicked, this, &GanchoPopup::emitCreate);
    row->addWidget(m_okBtn);
    cl->addLayout(row);
    root->addWidget(m_createBox);

    // ---- Cumprimento ----
    m_fulfillBox = new QWidget(this);
    auto* fl = new QVBoxLayout(m_fulfillBox);
    fl->setContentsMargins(0, 0, 0, 0);
    fl->setSpacing(4);
    m_empty = new QLabel(tr("Nenhum gancho ainda. Marque primeiro o trecho que abre a ponta, "
                            "com \"Marcar como gancho\"."), m_fulfillBox);
    m_empty->setObjectName(QStringLiteral("gpEmpty"));
    m_empty->setWordWrap(true);
    fl->addWidget(m_empty);
    m_scroll = new QScrollArea(m_fulfillBox);
    m_scroll->setObjectName(QStringLiteral("gpScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_optionsHost = new QWidget(m_scroll);
    m_optionsHost->setObjectName(QStringLiteral("gpOptions"));
    m_optionsLay = new QVBoxLayout(m_optionsHost);
    m_optionsLay->setContentsMargins(0, 0, 0, 0);
    m_optionsLay->setSpacing(2);
    m_scroll->setWidget(m_optionsHost);
    fl->addWidget(m_scroll);
    root->addWidget(m_fulfillBox);

    setFixedWidth(kWidth);
}

void GanchoPopup::applyTheme()
{
    setStyleSheet(Theme::qss(QStringLiteral(
        "QFrame#ganchoPopup {"
        "  background: %1; border: 1px solid %2; border-radius: @radius-panel;"
        "}"
        "QLabel#gpHeader { color: %3; font-size: 13px; font-weight: 600; }"
        "QLabel#gpSource { color: %4; font-size: 11px; }"
        "QLabel#gpPreview {"
        "  color: %4; font-size: 12px; font-style: italic;"
        "  font-family: 'Lora','Crimson Text',serif;"
        "  background: %5; border: none; border-left: 2px solid %9;"
        "  border-radius: 0; padding: 5px 8px;"
        "}"
        "QLabel#gpFieldLabel, QLabel#gpSection { color: %4; font-size: 11px; }"
        "QLabel#gpSection { font-weight: 600; padding-top: 4px; }"
        "QLabel#gpEmpty { color: %4; font-size: 12px; }"
        "QLineEdit {"
        "  background: %5; color: %3;"
        "  border: 1px solid %2; border-radius: @radius-control;"
        "  padding: 4px 6px; font-size: 12px;"
        "}"
        "QLineEdit:focus { border-color: %8; }"
        "QToolButton#dueStep {"
        "  background: %5; color: %3; border: 1px solid %2;"
        "  border-radius: @radius-control; font-size: 14px; font-weight: 600;"
        "}"
        "QToolButton#dueStep:hover { border-color: %8; }"
        "QToolButton#dueStep:pressed { background: %6; }"
        "QToolButton#dueStep:disabled { color: %4; }"
        "QLabel#dueValue { color: %3; font-size: 12px; }"
        "QScrollArea#gpScroll, QWidget#gpOptions { background: transparent; }"
        "QPushButton {"
        "  background: transparent; color: %3;"
        "  border: 1px solid %2; border-radius: @radius-control;"
        "  padding: 4px 12px; font-size: 11px;"
        "}"
        "QPushButton:hover { background: %6; }"
        "QPushButton:disabled { color: %4; }"
        "QPushButton#gpOk { border-color: %8; }"
        "QPushButton#gpOption {"
        "  border: none; border-radius: @radius-control; padding: 0; text-align: left;"
        "}"
        "QPushButton#gpOption:hover { background: %6; }"
        "QLabel#gpOptTitle { color: %3; font-size: 12px; background: transparent; }"
        "QLabel#gpOptSub { color: %4; font-size: 11px; background: transparent; }"
    ).arg(Theme::panelBackground(),   // 1
          Theme::panelBorder(),       // 2
          Theme::textPrimary(),       // 3
          Theme::textMuted(),         // 4
          Theme::inputBackground(),   // 5 (a cor de campo dos painéis: a da folha pode ser clara num tema de painel escuro)
          Theme::hoverOverlay(),      // 6
          Theme::textBright(),        // 7
          Theme::accentDefault(),     // 8
          Theme::accentDanger())));   // 9 (o fio vermelho dos ganchos)
}

void GanchoPopup::setCommon(const QString& selectedText, const QString& sourceLabel)
{
    m_source->setText(sourceLabel);
    m_source->setVisible(!sourceLabel.isEmpty());
    QString clean = selectedText;
    clean.replace(QChar(0x2029), QChar('\n'));
    clean = clean.simplified();
    if (clean.size() > 160) clean = clean.left(160) + QStringLiteral("…");
    m_preview->setText(clean);
}

void GanchoPopup::presentCreate(const QPoint& globalAnchor, const QString& selectedText,
                                const QString& sourceLabel, const QString& suggestedName)
{
    m_header->setText(tr("Marcar como gancho"));
    setCommon(selectedText, sourceLabel);
    m_createBox->setVisible(true);
    m_fulfillBox->setVisible(false);
    m_nameEdit->setText(suggestedName);
    m_dueSpin->setValue(0);
    m_okBtn->setEnabled(!suggestedName.trimmed().isEmpty());
    placeAt(globalAnchor);
    m_nameEdit->setFocus();
    m_nameEdit->selectAll();
}

void GanchoPopup::clearOptions()
{
    while (QLayoutItem* it = m_optionsLay->takeAt(0)) {
        if (QWidget* w = it->widget()) w->deleteLater();
        delete it;
    }
}

void GanchoPopup::addOptionSection(const QString& title, const QVector<Option>& options, bool echo)
{
    if (options.isEmpty()) return;
    auto* t = new QLabel(title, m_optionsHost);
    t->setObjectName(QStringLiteral("gpSection"));
    t->setWordWrap(true);
    m_optionsLay->addWidget(t);
    t->show();   // filho novo de quem já apareceu uma vez nasce escondido
    for (const Option& o : options) {
        auto* b = new QPushButton(m_optionsHost);
        b->setObjectName(QStringLiteral("gpOption"));
        b->setCursor(Qt::PointingHandCursor);
        auto* l = new QVBoxLayout(b);
        l->setContentsMargins(8, 5, 8, 5);
        l->setSpacing(0);
        auto* a = new QLabel(o.title, b);
        a->setObjectName(QStringLiteral("gpOptTitle"));
        a->setAttribute(Qt::WA_TransparentForMouseEvents);
        a->setWordWrap(true);
        l->addWidget(a);
        if (!o.subtitle.isEmpty()) {
            auto* s = new QLabel(o.subtitle, b);
            s->setObjectName(QStringLiteral("gpOptSub"));
            s->setAttribute(Qt::WA_TransparentForMouseEvents);
            l->addWidget(s);
        }
        b->setMinimumHeight(l->sizeHint().height());
        const QString id = o.id;
        connect(b, &QPushButton::clicked, this, [this, id, echo]() {
            hide();
            emit fulfillChosen(id, echo);
        });
        m_optionsLay->addWidget(b);
        b->show();
    }
}

void GanchoPopup::presentFulfill(const QPoint& globalAnchor, const QString& selectedText,
                                 const QString& sourceLabel, const QVector<Option>& open,
                                 const QVector<Option>& paid)
{
    m_header->setText(tr("Cumprimento de gancho"));
    setCommon(selectedText, sourceLabel);
    m_createBox->setVisible(false);
    m_fulfillBox->setVisible(true);
    clearOptions();
    addOptionSection(tr("Este trecho cumpre qual gancho?"), open, false);
    addOptionSection(open.isEmpty() ? tr("Nenhum gancho em aberto. Este trecho volta a um já cumprido? (eco)")
                                    : tr("Ou volta a um já cumprido (eco)"), paid, true);
    m_optionsLay->addStretch(1);
    const bool none = open.isEmpty() && paid.isEmpty();
    m_empty->setVisible(none);
    m_scroll->setVisible(!none);
    m_optionsHost->adjustSize();
    m_scroll->setFixedHeight(qMin(kListMaxH, m_optionsLay->sizeHint().height() + 4));
    placeAt(globalAnchor);
    setFocus();
}

void GanchoPopup::placeAt(const QPoint& globalAnchor)
{
    adjustSize();
    QPoint pos = globalAnchor;
    if (const QScreen* screen = QGuiApplication::screenAt(pos)) {
        const QRect avail = screen->availableGeometry();
        if (pos.x() + width() > avail.right()) pos.setX(avail.right() - width() - 4);
        if (pos.y() + height() > avail.bottom()) pos.setY(avail.bottom() - height() - 4);
        if (pos.x() < avail.left()) pos.setX(avail.left() + 4);
        if (pos.y() < avail.top()) pos.setY(avail.top() + 4);
    }
    move(pos);
    show();
    raise();
    activateWindow();
}

void GanchoPopup::emitCreate()
{
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty()) return;
    const int due = m_dueSpin ? m_dueSpin->value() : 0;
    hide();
    emit createConfirmed(name, due);
}

bool GanchoPopup::eventFilter(QObject* /*watched*/, QEvent* event)
{
    if (!isVisible()) return false;
    if (event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            hide();
            emit cancelled();
            return true;
        }
    } else if (event->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(event);
        const QPoint gp = me->globalPosition().toPoint();
        if (frameGeometry().contains(gp)) return false;
        for (QWidget* w = QApplication::widgetAt(gp); w; w = w->parentWidget())
            if (w == this) return false;
        hide();
        emit cancelled();
    }
    return false;
}
