#include "RealNewMap.h"

#include "GeoData.h"
#include "MapView.h"
#include "Theme.h"
#include "carto/CartoIcons.h"
#include "carto/CartoPanel.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace real {
namespace {

QString fold(const QString& s)
{
    const QString d = s.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(d.size());
    for (const QChar c : d) if (c.category() != QChar::Mark_NonSpacing) out += c.toLower();
    return out;
}

// o país de quem escreve, pra janela já abrir nele
QString homeCountry()
{
    const QString iso = QLocale::territoryToCode(QLocale::system().territory());
    for (const auto& c : GeoData::instance().countries())
        if (c.iso.compare(iso, Qt::CaseInsensitive) == 0) return c.nameEn;
    return QStringLiteral("Brazil");
}

bool hasStates(const QString& country)
{
    for (const auto& s : GeoData::instance().states()) if (s.country == country) return true;
    return false;
}

} // namespace

NewRealMap::NewRealMap(QWidget* parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    build();
    hide();
}

void NewRealMap::build()
{
    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("cartoCard"));
    auto* root = new QHBoxLayout(m_card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // a prévia: o Mapa-múndi de verdade, com o recorte apagando o resto
    auto* left = new QWidget(m_card);
    left->setMinimumWidth(320);
    m_map = new MapView(left);
    m_map->setPrefsGroup(QStringLiteral("realmap"));
    m_map->setMinimumHeight(200);
    m_map->clickHook = [](const QPoint&) { return true; };   // a prévia só mostra: clicar não abre ficha
    auto* ll = new QVBoxLayout(left);
    ll->setContentsMargins(1, 1, 0, 1);
    ll->addWidget(m_map);
    m_cap = new QLabel(left);
    m_cap->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_globeChip = new QToolButton(left);
    m_globeChip->setObjectName(QStringLiteral("cartoSeg"));
    m_globeChip->setCheckable(true);
    m_globeChip->setText(tr("Globo"));
    m_globeChip->setToolTip(tr("Alternar mapa plano / globo 3D"));
    m_globeChip->setCursor(Qt::PointingHandCursor);
    m_globeChip->setFocusPolicy(Qt::NoFocus);
    connect(m_globeChip, &QToolButton::clicked, this, [this](bool on) { m_map->setGlobeMode(on); preview(true); });
    left->installEventFilter(this);
    root->addWidget(left, 11);

    auto* side = new QWidget(m_card);
    auto* f = new QVBoxLayout(side);
    f->setContentsMargins(22, 20, 22, 20);
    f->setSpacing(8);
    auto* head = new QHBoxLayout();
    auto* titles = new QVBoxLayout();
    titles->setSpacing(2);
    m_title = new QLabel(tr("Novo mapa"), side);
    m_title->setObjectName(QStringLiteral("cartoCardTitle"));
    m_title->setStyleSheet(QStringLiteral("font-size: 22px;"));
    titles->addWidget(m_title);
    auto* sub = new QLabel(tr("O mapa do mundo da sua história."), side);
    sub->setObjectName(QStringLiteral("cartoNote"));
    titles->addWidget(sub);
    head->addLayout(titles, 1);
    m_close = new QToolButton(side);
    m_close->setObjectName(QStringLiteral("cartoBtn"));
    m_close->setFixedSize(28, 28);
    m_close->setIconSize(QSize(16, 16));
    m_close->setCursor(Qt::PointingHandCursor);
    m_close->setToolTip(tr("Fechar"));
    connect(m_close, &QToolButton::clicked, this, &NewRealMap::dismiss);
    head->addWidget(m_close, 0, Qt::AlignTop);
    f->addLayout(head);
    f->addSpacing(6);

    const auto cap = [&](const QString& t) { auto* c = new QLabel(t, side); c->setObjectName(QStringLiteral("cartoCaption")); return c; };
    const auto note = [&]() { auto* n = new QLabel(side); n->setObjectName(QStringLiteral("cartoNote")); n->setWordWrap(true); return n; };
    const auto seg = [&](QHBoxLayout* row, const QString& text) {
        auto* b = new QToolButton(side);
        b->setObjectName(QStringLiteral("cartoSeg"));
        b->setText(text);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        row->addWidget(b);
        return b;
    };

    f->addWidget(cap(tr("TIPO DE MUNDO")));
    auto* kinds = new QHBoxLayout();
    kinds->setSpacing(4);
    m_tabFan = seg(kinds, tr("Fantasia"));
    m_tabGal = seg(kinds, tr("Galáxia"));
    m_tabReal = seg(kinds, tr("Mundo real"));
    m_tabReal->setChecked(true);
    connect(m_tabFan, &QToolButton::clicked, this, [this]() { m_tabFan->setChecked(false); if (wantFantasy) wantFantasy(); });
    connect(m_tabGal, &QToolButton::clicked, this, [this]() { m_tabGal->setChecked(false); if (wantGalaxy) wantGalaxy(); });
    connect(m_tabReal, &QToolButton::clicked, this, [this]() { m_tabReal->setChecked(true); });
    f->addLayout(kinds);
    auto* kindNote = note();
    kindNote->setText(tr("A Terra de verdade, com países, estados e cidades. Os lugares reais chegam com a borda certa; o que a história inventa, você desenha por cima."));
    f->addWidget(kindNote);
    f->addSpacing(6);

    f->addWidget(cap(tr("O QUE ENTRA NO MAPA")));
    auto* scopes = new QHBoxLayout();
    scopes->setSpacing(4);
    m_scWorld = seg(scopes, tr("A Terra inteira"));
    m_scCountry = seg(scopes, tr("Um país"));
    m_scState = seg(scopes, tr("Um estado"));
    connect(m_scWorld, &QToolButton::clicked, this, [this]() { setType(QStringLiteral("world")); });
    connect(m_scCountry, &QToolButton::clicked, this, [this]() { setType(QStringLiteral("country")); });
    connect(m_scState, &QToolButton::clicked, this, [this]() { setType(QStringLiteral("state")); });
    f->addLayout(scopes);
    f->addSpacing(6);

    m_pickBox = new QWidget(side);
    auto* pb = new QVBoxLayout(m_pickBox);
    pb->setContentsMargins(0, 0, 0, 0);
    pb->setSpacing(6);
    m_pickLab = new QLabel(m_pickBox);
    m_pickLab->setObjectName(QStringLiteral("cartoCaption"));
    pb->addWidget(m_pickLab);
    m_pick = new QLineEdit(m_pickBox);
    m_pick->setObjectName(QStringLiteral("cartoField"));
    m_pick->setPlaceholderText(tr("Buscar…"));
    m_pick->installEventFilter(this);
    connect(m_pick, &QLineEdit::textEdited, this, &NewRealMap::suggest);
    pb->addWidget(m_pick);
    m_sug = new QListWidget(m_pickBox);
    m_sug->setObjectName(QStringLiteral("realSug"));
    m_sug->setFocusPolicy(Qt::NoFocus);
    m_sug->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_sug->hide();
    connect(m_sug, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        choose(it->data(Qt::UserRole).toString(), it->data(Qt::UserRole + 1).toString());
    });
    pb->addWidget(m_sug);
    m_pickNote = note();
    m_pickNote->setParent(m_pickBox);
    pb->addWidget(m_pickNote);
    f->addWidget(m_pickBox);

    m_rest = new QToolButton(side);
    m_rest->setObjectName(QStringLiteral("cartoCheck"));
    m_rest->setCheckable(true);
    m_rest->setChecked(true);
    m_rest->setText(tr("Mostrar o resto do mundo apagado"));
    m_rest->setToolTip(tr("Desmarcado, o que fica fora do recorte some no escuro."));
    m_rest->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_rest->setCursor(Qt::PointingHandCursor);
    m_rest->setFocusPolicy(Qt::NoFocus);
    connect(m_rest, &QToolButton::clicked, this, [this](bool on) { m_s.hideRest = !on; sync(); preview(false); });
    f->addWidget(m_rest);
    f->addSpacing(6);

    f->addWidget(cap(tr("NOME DO MAPA")));
    m_name = new QLineEdit(side);
    m_name->setObjectName(QStringLiteral("cartoField"));
    f->addWidget(m_name);
    auto* nameNote = note();
    nameNote->setText(tr("Em branco, fica o nome do lugar escolhido."));
    f->addWidget(nameNote);
    f->addStretch(1);

    auto* foot = new QHBoxLayout();
    foot->setSpacing(8);
    foot->addStretch(1);
    m_cancel = new QPushButton(tr("Cancelar"), side);
    m_cancel->setObjectName(QStringLiteral("cartoSize"));
    m_cancel->setCursor(Qt::PointingHandCursor);
    connect(m_cancel, &QPushButton::clicked, this, &NewRealMap::dismiss);
    foot->addWidget(m_cancel);
    m_go = new QPushButton(tr("Criar mapa"), side);
    m_go->setObjectName(QStringLiteral("cartoGo"));
    m_go->setCursor(Qt::PointingHandCursor);
    m_go->setMinimumWidth(130);
    connect(m_go, &QPushButton::clicked, this, &NewRealMap::accept);
    foot->addWidget(m_go);
    f->addLayout(foot);
    root->addWidget(side, 9);
}

void NewRealMap::applyTheme()
{
    setStyleSheet(carto::Panel::chromeQss());   // o mesmo visual das janelas do Mapa, onde quer que more
    m_close->setIcon(carto::icon(QStringLiteral("close"), Theme::toColor(Theme::textMuted()), Theme::toColor(Theme::accentDefault()), 16));
    m_sug->setStyleSheet(QStringLiteral(
        "QListWidget#realSug { background: %1; border: 1px solid %2; border-radius: 8px; color: %3; font-size: 12px; padding: 3px; outline: none; }"
        "QListWidget#realSug::item { padding: 5px 7px; border-radius: 6px; }"
        "QListWidget#realSug::item:hover, QListWidget#realSug::item:selected { background: %4; color: %3; }")
        .arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textPrimary(), Theme::hoverOverlay()));
    m_cap->setStyleSheet(QStringLiteral("color: rgba(236,233,225,.85); font-size: 11px; background: transparent;"));
    sync();
}

void NewRealMap::open(bool first)
{
    m_first = first;
    m_s = Scope();
    m_s.type = QStringLiteral("country");
    m_s.country = homeCountry();
    m_name->clear();
    m_pick->clear();
    m_sug->hide();
    m_close->setVisible(!first);
    m_cancel->setVisible(!first);
    m_map->setGlobeMode(true);
    m_globeChip->setChecked(true);
    applyTheme();
    setGeometry(parentWidget()->rect());
    parentWidget()->installEventFilter(this);
    show();
    raise();
    setFocus();
    sync();
    // o tamanho da prévia só existe depois de mostrar
    QTimer::singleShot(0, this, [this]() { preview(true); });
}

void NewRealMap::dismiss()
{
    if (m_first) return;
    hide();
    if (dismissed) dismissed();
}

void NewRealMap::setType(const QString& type)
{
    m_s.type = type;
    if (type == QLatin1String("state")) {
        if (m_s.state.isEmpty() || stateIndex(m_s.country, m_s.state) < 0) {
            // o primeiro estado do país escolhido; país sem estados no mapa: São Paulo
            m_s.state.clear();
            for (const auto& s : GeoData::instance().states())
                if (s.country == m_s.country) { m_s.state = s.name; break; }
            if (m_s.state.isEmpty()) { m_s.country = QStringLiteral("Brazil"); m_s.state = QStringLiteral("São Paulo"); }
        }
    }
    m_pick->clear();
    m_sug->hide();
    sync();
    preview(true);
}

void NewRealMap::sync()
{
    m_loading = true;
    m_scWorld->setChecked(m_s.type == QLatin1String("world"));
    m_scCountry->setChecked(m_s.type == QLatin1String("country"));
    m_scState->setChecked(m_s.type == QLatin1String("state"));
    const bool pick = m_s.type != QLatin1String("world");
    m_pickBox->setVisible(pick);
    m_rest->setVisible(pick);
    m_pickLab->setText(m_s.type == QLatin1String("state") ? tr("QUAL ESTADO") : tr("QUAL PAÍS"));
    if (pick && m_pick->text().isEmpty()) m_pick->setPlaceholderText(scopeName(m_s).isEmpty() ? tr("Buscar…") : scopeName(m_s));
    const QColor muted = Theme::toColor(Theme::textMuted()), a = Theme::toColor(Theme::accentDefault());
    m_rest->setChecked(!m_s.hideRest);
    m_rest->setIcon(carto::icon(m_rest->isChecked() ? QStringLiteral("check") : QStringLiteral("box"), muted, a));
    m_pickNote->setVisible(m_s.type == QLatin1String("state"));
    m_pickNote->setText(tr("Por enquanto, o mapa traz os estados de nove países: Brasil, Estados Unidos, Canadá, Rússia, China, Índia, Indonésia, Austrália e África do Sul. Nos outros, escolha o país e desenhe as regiões por cima."));
    const QString place = scopeName(m_s);
    m_name->setPlaceholderText(place.isEmpty() ? tr("Terra") : place);
    m_cap->setText(m_s.type == QLatin1String("world") ? tr("A Terra inteira")
                   : m_s.type == QLatin1String("state") ? tr("%1 · estado de %2").arg(place, countryDisplay(m_s.country))
                                                         : tr("%1 · país").arg(place));
    m_cap->adjustSize();
    m_loading = false;
}

void NewRealMap::suggest()
{
    const QString q = fold(m_pick->text().trimmed());
    m_sug->clear();
    if (q.isEmpty()) { m_sug->hide(); return; }
    const GeoData& geo = GeoData::instance();
    struct Hit { int rank; QString label, country, state; };
    QVector<Hit> hits;
    auto rank = [&](const QString& name) { const QString f = fold(name); return f.startsWith(q) ? 0 : f.contains(q) ? 1 : -1; };
    if (m_s.type == QLatin1String("state")) {
        for (const auto& s : geo.states()) {
            const int r = std::max(rank(s.name), -1);
            if (r < 0) continue;
            hits.push_back({ r, s.name + QStringLiteral("  ·  ") + countryDisplay(s.country), s.country, s.name });
        }
    } else {
        for (const auto& c : geo.countries()) {
            int r = rank(c.name);
            if (r < 0) r = rank(c.nameEn);
            if (r < 0) continue;
            hits.push_back({ r, c.name, c.nameEn, QString() });
        }
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.rank != b.rank ? a.rank < b.rank : a.label.localeAwareCompare(b.label) < 0; });
    for (int i = 0; i < hits.size() && i < 6; ++i) {
        auto* it = new QListWidgetItem(hits[i].label, m_sug);
        it->setData(Qt::UserRole, hits[i].country);
        it->setData(Qt::UserRole + 1, hits[i].state);
    }
    if (m_sug->count() == 0) {
        auto* it = new QListWidgetItem(m_s.type == QLatin1String("state") ? tr("Nenhum estado com esse nome no mapa.") : tr("Nenhum país com esse nome."), m_sug);
        it->setFlags(Qt::NoItemFlags);
    } else m_sug->setCurrentRow(0);
    const int rowH = m_sug->sizeHintForRow(0) > 0 ? m_sug->sizeHintForRow(0) : 26;
    m_sug->setFixedHeight(std::min(6, m_sug->count()) * rowH + 10);
    m_sug->show();
}

void NewRealMap::choose(const QString& country, const QString& state)
{
    if (country.isEmpty()) return;
    m_s.country = country;
    m_s.state = state;
    m_pick->clear();
    m_sug->hide();
    sync();
    preview(true);
}

void NewRealMap::preview(bool fly)
{
    m_map->setScope(scopeRings(m_s), m_s.hideRest);
    if (!fly) return;
    const QRectF b = scopeBounds(m_s);
    if (b.isNull()) {
        // a Terra inteira: o globo de longe, no meio do Atlântico; o plano enquadrado
        bool globe = true;
        m_map->viewState(&globe, nullptr, nullptr, nullptr);
        if (globe) m_map->setViewState(true, -40.0, 12.0, 1.0);
        else m_map->flyToBounds(QRectF(-180, -90, 360, 180));
        return;
    }
    m_map->flyToBounds(b);
}

void NewRealMap::accept()
{
    // o que está digitado e não foi escolhido vale a primeira sugestão
    if (!m_pick->text().trimmed().isEmpty() && m_sug->isVisible() && m_sug->count() > 0 && (m_sug->item(0)->flags() & Qt::ItemIsEnabled)) {
        QListWidgetItem* it = m_sug->currentItem() ? m_sug->currentItem() : m_sug->item(0);
        choose(it->data(Qt::UserRole).toString(), it->data(Qt::UserRole + 1).toString());
    }
    Scope s = m_s;
    if (s.type == QLatin1String("world")) { s.country.clear(); s.state.clear(); s.hideRest = false; }
    if (s.type == QLatin1String("country")) s.state.clear();
    QString name = m_name->text().trimmed();
    if (name.isEmpty()) name = scopeName(s).isEmpty() ? tr("Terra") : scopeName(s);
    hide();
    if (accepted) accepted(s, name);
}

void NewRealMap::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(0, 0, 0, 150));
}

bool NewRealMap::eventFilter(QObject* o, QEvent* e)
{
    if (o == parentWidget() && e->type() == QEvent::Resize && isVisible()) setGeometry(parentWidget()->rect());
    if (o == m_map->parentWidget() && e->type() == QEvent::Resize) {
        QWidget* l = m_map->parentWidget();
        m_globeChip->adjustSize();
        m_globeChip->move(l->width() - m_globeChip->width() - 14, 14);
        m_globeChip->raise();
        m_cap->move(16, l->height() - m_cap->height() - 14);
        m_cap->raise();
    }
    if (o == m_pick && e->type() == QEvent::KeyPress) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (m_sug->isVisible() && (k->key() == Qt::Key_Down || k->key() == Qt::Key_Up)) {
            const int n = m_sug->count();
            if (n > 0) m_sug->setCurrentRow((m_sug->currentRow() + (k->key() == Qt::Key_Down ? 1 : n - 1)) % n);
            return true;
        }
        if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
            if (m_sug->isVisible() && m_sug->currentItem() && (m_sug->currentItem()->flags() & Qt::ItemIsEnabled))
                choose(m_sug->currentItem()->data(Qt::UserRole).toString(), m_sug->currentItem()->data(Qt::UserRole + 1).toString());
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}

void NewRealMap::resizeEvent(QResizeEvent*)
{
    const int w = std::min(1060, width() - 40), h = std::min(640, height() - 40);
    m_card->setGeometry((width() - w) / 2, (height() - h) / 2, w, h);
}
void NewRealMap::mousePressEvent(QMouseEvent*) {}
void NewRealMap::wheelEvent(QWheelEvent*) {}
void NewRealMap::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) { dismiss(); return; }
    QWidget::keyPressEvent(e);
}

} // namespace real
