#include "NewProjectSheet.h"
#include "Fountain.h"

#include <QFile>
#include <QFileInfo>

#include "CoverStudio.h"
#include "CoverUtils.h"
#include "OnboardingTour.h"
#include "QuickCoverWidgets.h"
#include "Theme.h"
#include "TimelineTracksTypes.h"

#include <QDir>
#include <algorithm>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Tracks;

namespace {

constexpr int kSheetW = 660;
const char* kLastAuthorKey = "newProject/lastAuthor";
const char* kLastParentKey = "newProject/lastParentDir";

QString sanitizeProjectName(const QString& raw)
{
    QString s = raw;
    s.remove(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")));
    s = s.trimmed();
    if (s.isEmpty()) s = QObject::tr("Novo Projeto");
    return s;
}

} // namespace

// Gêneros em etiquetas: digita e Enter (ou vírgula) vira etiqueta; o ✕ tira;
// Backspace no campo vazio tira a última.
class TagEdit : public QFrame {
public:
    explicit TagEdit(QWidget* parent) : QFrame(parent)
    {
        setObjectName(QStringLiteral("sheetTags"));
        setFixedHeight(32);
        m_row = new QHBoxLayout(this);
        m_row->setContentsMargins(6, 0, 8, 0);
        m_row->setSpacing(5);
        m_edit = new QLineEdit(this);
        m_edit->setObjectName(QStringLiteral("sheetTagInput"));
        m_edit->setFont(uiFont(12.5));
        m_edit->setFrame(false);
        m_edit->setPlaceholderText(QCoreApplication::translate("NewProjectSheet", "+ gênero"));
        m_row->addWidget(m_edit, 1);
        m_edit->installEventFilter(this);
        QObject::connect(m_edit, &QLineEdit::textEdited, this, [this](const QString& s) {
            if (s.contains(QLatin1Char(','))) { commit(); }
        });
    }
    QStringList tags() const { return m_tags; }
    void setTags(const QStringList& tags)
    {
        while (!m_chips.isEmpty()) removeAt(int(m_chips.size()) - 1);
        m_edit->setText(tags.join(QLatin1Char(',')));
        commit();
    }
    QString joined() const
    {
        QStringList all = m_tags;
        const QString pending = m_edit->text().remove(QLatin1Char(',')).trimmed();
        if (!pending.isEmpty() && !all.contains(pending, Qt::CaseInsensitive)) all << pending;
        return all.join(QStringLiteral(", "));
    }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (o == m_edit && e->type() == QEvent::KeyPress) {
            auto* k = static_cast<QKeyEvent*>(e);
            if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) && !m_edit->text().trimmed().isEmpty()) {
                commit();
                return true;
            }
            if (k->key() == Qt::Key_Backspace && m_edit->text().isEmpty() && !m_chips.isEmpty()) {
                removeAt(int(m_chips.size()) - 1);
                return true;
            }
        }
        return QFrame::eventFilter(o, e);
    }

private:
    void commit()
    {
        const QStringList parts = m_edit->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (QString p : parts) {
            p = p.trimmed();
            if (p.isEmpty() || m_tags.contains(p, Qt::CaseInsensitive) || m_tags.size() >= 4) continue;
            m_tags << p;
            auto* chip = new QToolButton(this);
            chip->setObjectName(QStringLiteral("sheetTag"));
            chip->setText(p + QStringLiteral("  ✕"));
            chip->setToolTip(QCoreApplication::translate("NewProjectSheet", "Tirar"));
            chip->setCursor(Qt::PointingHandCursor);
            chip->setFocusPolicy(Qt::NoFocus);
            chip->setFixedHeight(20);
            chip->setFont(uiFont(11.5));
            QObject::connect(chip, &QToolButton::clicked, this, [this, chip]() { removeAt(int(m_chips.indexOf(chip))); });
            m_row->insertWidget(int(m_chips.size()), chip);
            m_chips << chip;
        }
        m_edit->clear();
    }
    void removeAt(int i)
    {
        if (i < 0 || i >= m_chips.size()) return;
        m_tags.removeAt(i);
        m_chips.takeAt(i)->deleteLater();
    }

    QHBoxLayout* m_row;
    QLineEdit* m_edit;
    QStringList m_tags;
    QList<QToolButton*> m_chips;
};

NewProjectSheet::NewProjectSheet(const QStringList& fontFamilies, QWidget* parent)
    : SheetDialog(parent, kSheetW)
{
    setEyebrow(tr("Novo projeto"));
    const Palette pal = Palette::onPage();

    // "?" no cabeçalho: o passo a passo de como criar o projeto.
    m_helpBtn = new QToolButton(card());
    m_helpBtn->setObjectName(QStringLiteral("sheetHelp"));
    m_helpBtn->setText(QStringLiteral("?"));
    m_helpBtn->setFixedSize(28, 28);
    m_helpBtn->setCursor(Qt::PointingHandCursor);
    m_helpBtn->setFocusPolicy(Qt::NoFocus);
    m_helpBtn->setToolTip(tr("Como criar um projeto, passo a passo"));
    m_helpBtn->setStyleSheet(Theme::qss(QStringLiteral(
        "QToolButton#sheetHelp { background: transparent; border: 1px solid %1; border-radius: 14px; color: %2;"
        " font-size: 13px; font-weight: 600; padding: 0; }"
        "QToolButton#sheetHelp:hover { background: %3; color: %4; border-color: %4; }"))
        .arg(pal.border.name(), pal.dim.name(), alpha(pal.accent, 0.14).name(QColor::HexArgb), pal.accent.name()));
    connect(m_helpBtn, &QToolButton::clicked, this, &NewProjectSheet::startGuide);
    addHeaderWidget(m_helpBtn);
    QSettings st;
    m_rememberedAuthor = st.value(QLatin1String(kLastAuthorKey)).toString();
    m_parentDir = st.value(QLatin1String(kLastParentKey)).toString();
    if (m_parentDir.isEmpty() || !QDir(m_parentDir).exists())
        m_parentDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);

    QStringList families = fontFamilies;
    const QString serif = serifFont(12).family();
    if (families.isEmpty()) families << serif;
    m_spec = QuickCover::defaults(families.contains(serif) ? serif : families.first());

    auto* cols = new QHBoxLayout;
    cols->setSpacing(22);
    body()->addLayout(cols);

    // ── a capa ──
    auto* left = new QVBoxLayout;
    left->setSpacing(8);
    m_canvas = new QuickCoverCanvas(&m_spec, card());
    left->addWidget(m_canvas);
    left->addStretch(1);
    cols->addLayout(left);

    // ── lado direito: os campos ──
    m_right = new QStackedWidget(card());
    m_right->setMinimumHeight(360);
    cols->addWidget(m_right, 1);

    auto* fields = new QWidget(m_right);
    auto* fv = new QVBoxLayout(fields);
    fv->setContentsMargins(0, 0, 0, 0);
    fv->setSpacing(10);
    m_title = titleEdit(fields, false, 25);
    m_title->setPlaceholderText(tr("Título do projeto"));
    confirmOnEnter(m_title);
    fv->addWidget(m_title);

    auto group = [&](const QString& label, QWidget* w) {
        auto* g = new QVBoxLayout;
        g->setSpacing(5);
        g->addWidget(sectionLabel(label, fields));
        g->addWidget(w);
        fv->addLayout(g);
    };
    m_author = field(fields);
    m_author->setPlaceholderText(tr("Ex: Maria Silva"));
    m_author->setText(m_rememberedAuthor);
    {
        // "do último projeto" dentro do campo, à direita, enquanto não mudar
        auto* hl = new QHBoxLayout(m_author);
        hl->setContentsMargins(0, 0, 10, 0);
        hl->addStretch(1);
        m_authorHint = new QLabel(tr("do último projeto"), m_author);
        m_authorHint->setObjectName(QStringLiteral("sheetDim"));
        m_authorHint->setFont(uiFont(11));
        m_authorHint->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_authorHint->setVisible(!m_rememberedAuthor.isEmpty());
        hl->addWidget(m_authorHint);
    }
    confirmOnEnter(m_author);
    group(tr("Autor"), m_author);
    m_genres = new TagEdit(fields);
    group(tr("Gêneros"), m_genres);
    m_synopsis = textArea(fields, 206);
    m_synopsis->setPlaceholderText(tr("Escreva uma breve sinopse…"));
    group(tr("Sinopse (opcional)"), m_synopsis);

    m_typeBox = new QWidget(fields);
    {
        auto* g = new QVBoxLayout(m_typeBox);
        g->setContentsMargins(0, 0, 0, 0);
        g->setSpacing(5);
        g->addWidget(sectionLabel(tr("É um"), m_typeBox));
        m_type = new SheetChoice({ tr("Livro"), tr("Roteiro") }, m_typeBox);
        m_type->setCurrentIndex(0);
        g->addWidget(m_type);

        // Roteiro: dá pra trazer um que já existe (.fountain).
        m_importBox = new QWidget(m_typeBox);
        auto* ih = new QHBoxLayout(m_importBox);
        ih->setContentsMargins(0, 2, 0, 0);
        ih->setSpacing(6);
        m_importLabel = new QLabel(m_importBox);
        m_importLabel->setObjectName(QStringLiteral("sheetDim"));
        m_importLabel->setFont(uiFont(11));
        m_importLabel->setWordWrap(true);
        ih->addWidget(m_importLabel, 1);
        auto* pick = new QToolButton(m_importBox);
        pick->setStyleSheet(QStringLiteral(
            "QToolButton { background: transparent; border: none; color: %1; font-size: 11.5px; padding: 0; }"
            "QToolButton:hover { text-decoration: underline; }").arg(pal.accent.name()));
        pick->setCursor(Qt::PointingHandCursor);
        pick->setFocusPolicy(Qt::NoFocus);
        ih->addWidget(pick, 0, Qt::AlignTop);
        auto refreshImport = [this, pick]() {
            if (m_importPath.isEmpty()) {
                m_importLabel->setText(tr("Já tem o roteiro em outro programa? Traga o arquivo Fountain."));
                pick->setText(tr("escolher arquivo"));
            } else {
                QFile f(m_importPath);
                const Fountain::Document d = f.open(QIODevice::ReadOnly)
                    ? Fountain::parse(QString::fromUtf8(f.readAll())) : Fountain::Document();
                m_importLabel->setText(tr("%1 · %2 cenas · %3 personagens")
                    .arg(QFileInfo(m_importPath).fileName()).arg(d.sceneCount()).arg(d.characters().size()));
                pick->setText(tr("tirar"));
            }
        };
        connect(pick, &QToolButton::clicked, this, [this, refreshImport]() {
            if (!m_importPath.isEmpty()) { m_importPath.clear(); refreshImport(); return; }
            const QString path = QFileDialog::getOpenFileName(this, tr("Trazer roteiro"), QString(),
                tr("Roteiro Fountain (*.fountain *.spmd *.txt)"));
            if (path.isEmpty()) return;
            m_importPath = path;
            refreshImport();
        });
        refreshImport();
        m_importBox->setVisible(false);
        g->addWidget(m_importBox);
        connect(m_type, &SheetChoice::activated, this, [this]() {
            const bool sp = m_type->currentIndex() == 1;
            m_importBox->setVisible(sp);
            if (!sp) m_importPath.clear();
        });
    }
    fv->addWidget(m_typeBox);
    m_templateBox = new QWidget(fields);
    {
        auto* tg = new QVBoxLayout(m_templateBox);
        tg->setContentsMargins(0, 0, 0, 0);
        tg->setSpacing(5);
        tg->addWidget(sectionLabel(tr("Começa"), m_templateBox));
        m_template = new SheetChoice({ tr("Em branco"), tr("Com gavetas básicas"), tr("Completo") }, m_templateBox);
        m_template->setCurrentIndex(1);
        tg->addWidget(m_template);
        m_templateHint = new QLabel(m_templateBox);
        m_templateHint->setObjectName(QStringLiteral("sheetDim"));
        m_templateHint->setWordWrap(true);
        m_templateHint->setFont(uiFont(11));
        tg->addWidget(m_templateHint);
    }
    fv->addWidget(m_templateBox);
    fv->addStretch(1);
    m_right->addWidget(fields);

    auto refreshTemplateHint = [this]() {
        const int i = m_template->currentIndex();
        m_templateHint->setText(i == 0 ? tr("Projeto limpo, sem gavetas prontas. Dá pra criar depois.")
                              : i == 1 ? tr("Planejamento, Personagens, Cenários, Objetos e Notas. Dá pra mudar depois.")
                                       : tr("Lore, base de dados, pesquisa e planejamento detalhado. Dá pra mudar depois."));
    };
    connect(m_template, &SheetChoice::activated, this, refreshTemplateHint);
    refreshTemplateHint();

    connect(m_canvas, &QuickCoverCanvas::editRequested, this, &NewProjectSheet::openStudio);
    connect(m_canvas, &QuickCoverCanvas::loadRequested, this, &NewProjectSheet::loadCover);

    // ── rodapé: a pasta numa linha + Cancelar / Criar projeto ──
    QPushButton* ok = addFooter(tr("Criar projeto"), QString());
    auto* pathRow = new QWidget(card());
    auto* ph = new QHBoxLayout(pathRow);
    ph->setContentsMargins(0, 0, 0, 0);
    ph->setSpacing(6);
    auto* folderIco = new QLabel(pathRow);
    {
        QPixmap pm(QSize(14, 14) * 2);
        pm.setDevicePixelRatio(2.0);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(QStringLiteral("#e8b04a")));
        p.drawRoundedRect(QRectF(1, 3, 12, 9), 1.5, 1.5);
        p.drawRoundedRect(QRectF(1, 2, 5, 3), 1, 1);
        folderIco->setPixmap(pm);
    }
    ph->addWidget(folderIco);
    m_path = new QLabel(pathRow);
    m_path->setObjectName(QStringLiteral("sheetDim"));
    m_path->setTextFormat(Qt::RichText);
    m_path->setFont(uiFont(11.5));
    ph->addWidget(m_path, 1);
    auto* change = new QToolButton(pathRow);
    change->setObjectName(QStringLiteral("sheetPathLink"));
    // na cor de destaque, como link (o estilo vai no próprio botão: o do
    // QToolButton da folha ganhava dele)
    change->setStyleSheet(QStringLiteral(
        "QToolButton { background: transparent; border: none; color: %1; font-size: 11.5px; padding: 0; }"
        "QToolButton:hover { text-decoration: underline; }").arg(pal.accent.name()));
    change->setText(tr("trocar"));
    change->setCursor(Qt::PointingHandCursor);
    change->setFocusPolicy(Qt::NoFocus);
    connect(change, &QToolButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Onde salvar o projeto?"), m_parentDir);
        if (dir.isEmpty()) return;
        m_parentDir = dir;
        refreshPath();
    });
    ph->addWidget(change);
    pathRow->setMaximumWidth(kSheetW - 230);
    footer()->insertWidget(0, pathRow, 1);
    m_pathRow = pathRow;

    auto sync = [this, ok]() { ok->setEnabled(!m_title->text().trimmed().isEmpty()); };
    connect(m_title, &QLineEdit::textChanged, this, [this, sync]() { sync(); refreshPath(); refreshCanvasTexts(); });
    connect(m_author, &QLineEdit::textChanged, this, [this]() {
        m_authorHint->setVisible(!m_rememberedAuthor.isEmpty() && m_author->text() == m_rememberedAuthor);
        refreshCanvasTexts();
    });
    sync();

    applySheetTheme(Theme::qss(QStringLiteral(
        "QFrame#sheetTags { background: %1; border: 1px solid %2; border-radius: @radius-control; }"
        "QLineEdit#sheetTagInput { background: transparent; border: none; color: %3; padding: 0 2px; }"
        "QToolButton#sheetTag { background: %4; border: none; border-radius: 10px; color: %3; padding: 0 8px; }"
        "QToolButton#sheetTag:hover { background: %5; }")
        .arg(mix(pal.app, pal.page, 0.55).name(), pal.border.name(), pal.bright.name(),
             alpha(pal.accent, 0.16).name(QColor::HexArgb), alpha(pal.accent, 0.28).name(QColor::HexArgb))));
    refreshPath();
    refreshCanvasTexts();
}

void NewProjectSheet::refreshCanvasTexts()
{
    m_canvas->setTexts(m_title->text().trimmed().isEmpty() ? tr("Título") : m_title->text(), m_author->text());
}

void NewProjectSheet::refreshPath()
{
    // "Projetos › Nome": a pasta onde fica basta pra reconhecer (o caminho
    // inteiro está no tooltip)
    const QStringList parts = QDir::toNativeSeparators(m_parentDir).split(QDir::separator(), Qt::SkipEmptyParts);
    const QString tail = parts.isEmpty() ? m_parentDir : parts.last();
    const QString name = sanitizeProjectName(m_title->text());
    const QFontMetrics fm(m_path->font());
    const int room = qMax(80, m_path->width() > 10 ? m_path->width() : kSheetW - 330);
    const QString shownName = fm.elidedText(name, Qt::ElideRight, room / 2);
    const QString shownTail = fm.elidedText(tail, Qt::ElideLeft, qMax(40, room - fm.horizontalAdvance(shownName) - 20));
    m_path->setText(QStringLiteral("%1 › <b style='color:%2;font-weight:500'>%3</b>")
                        .arg(shownTail.toHtmlEscaped(), Palette::onPage().bright.name(), shownName.toHtmlEscaped()));
    m_path->setToolTip(QDir::toNativeSeparators(fullPath()));
}

void NewProjectSheet::openStudio()
{
    // como estava, pra voltar se o autor cancelar o Estúdio
    const QuickCover::Spec specBefore = m_spec;
    const bool asIsBefore = m_asIs, openedBefore = m_openedOnce;
    const QString loadedBefore = m_loadedCover;

    if (m_asIs || !m_loadedCover.isEmpty()) {
        // a capa de antes (ou a carregada) vira ponto de partida: o fundo sem
        // texto (o Cover Creator grava um) com título e autor por cima; sem
        // ele, a capa inteira como foto e nenhum texto (senão sairia título
        // sobre título)
        const bool loaded = !m_loadedCover.isEmpty();
        m_asIs = false;
        m_openedOnce = true;
        QString family;
        for (const QuickCover::Layer& l : std::as_const(m_spec.layers))
            if (l.isText() && !l.isSymbol()) { family = l.family; break; }
        m_spec = QuickCover::defaults(family);
        m_spec.image = QStringLiteral("custom");
        if (!loaded && !m_existing.coverBg.isEmpty()) {
            m_spec.customImage = m_existing.coverBg;
        } else {
            m_spec.customImage = loaded ? m_loadedCover : m_existing.cover;
            m_spec.layers.erase(std::remove_if(m_spec.layers.begin(), m_spec.layers.end(),
                                               [](const QuickCover::Layer& l) { return l.isText(); }),
                                m_spec.layers.end());
        }
        m_loadedCover.clear();
    }
    if (!m_openedOnce) {
        m_openedOnce = true;
        // primeira vez: já abre com uma foto, o degradê embaixo e um pouco de
        // grão — o ponto de partida que mostra o que a ferramenta faz
        if (m_spec.image.isEmpty() && m_spec.fadeType == 0 && m_spec.grain == 0) {
            const QStringList names = QuickCover::imageNames();
            const QString preferred = QStringLiteral("derived-kanagawa-wave.jpg");
            if (!names.isEmpty()) m_spec.image = names.contains(preferred) ? preferred : names.first();
            m_spec.fadeType = 1;
            m_spec.grain = 25;
        }
    }
    const QString title = m_title->text().trimmed().isEmpty() ? tr("Título") : m_title->text();
    CoverStudio studio(m_spec, title, m_author->text(), this);
    if (studio.exec() == QDialog::Accepted) {
        m_spec = studio.spec();
        m_canvas->setStaticCover(QPixmap());
        if (studio.title() != title) m_title->setText(studio.title());
        if (studio.author() != m_author->text()) m_author->setText(studio.author());
    } else {
        m_spec = specBefore;
        m_asIs = asIsBefore;
        m_openedOnce = openedBefore;
        m_loadedCover = loadedBefore;
    }
    refreshCanvasTexts();
    m_canvas->refresh();
}

void NewProjectSheet::showEvent(QShowEvent* e)
{
    SheetDialog::showEvent(e);
    if (m_openStudioOnShow) {
        m_openStudioOnShow = false;
        QTimer::singleShot(0, this, &NewProjectSheet::openStudio);
    }
}

void NewProjectSheet::loadCover()
{
    // uma capa pronta, feita fora do Qenna: entra como está, sem texto por cima
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString path = QFileDialog::getOpenFileName(this, tr("Escolher imagem da capa"), dir,
                                                      tr("Imagens (*.png *.jpg *.jpeg *.webp *.bmp)"));
    if (path.isEmpty()) return;
    const QString url = CoverUtils::loadCoverAsDataUrl(path);
    if (url.isEmpty()) return;
    m_loadedCover = url;
    m_asIs = false;
    m_canvas->setStaticCover(CoverUtils::pixmapFromDataUrl(url));
}

void NewProjectSheet::setExisting(const Existing& e)
{
    m_editMode = true;
    m_existing = e;
    if (m_helpBtn) m_helpBtn->hide();   // o passo a passo é de criar, não de editar
    setEyebrow(tr("Editar projeto"));
    if (m_okBtn) m_okBtn->setText(tr("Salvar"));
    m_typeBox->hide();
    m_templateBox->hide();
    m_pathRow->hide();
    m_title->setText(e.name);
    m_author->setText(e.author);
    m_authorHint->hide();
    m_rememberedAuthor.clear();
    m_genres->setTags(e.genres.split(QLatin1Char(','), Qt::SkipEmptyParts));
    m_synopsis->setPlainText(e.synopsis);
    if (!e.quickCover.isEmpty()) {
        // feita na capa rápida: reabre de onde parou
        QString family;
        for (const QuickCover::Layer& l : std::as_const(m_spec.layers))
            if (l.isText() && !l.isSymbol()) { family = l.family; break; }
        m_spec = QuickCover::fromJson(e.quickCover, family);
        m_openedOnce = true;
    } else if (!e.cover.isEmpty()) {
        // veio de fora (Cover Creator, imagem escolhida): fica como está
        m_asIs = true;
        m_canvas->setStaticCover(CoverUtils::pixmapFromDataUrl(e.cover));
    }
    refreshCanvasTexts();
}

void NewProjectSheet::reject()
{
    if (m_guide) { m_guide->stop(); return; }
    SheetDialog::reject();
}

void NewProjectSheet::startGuide()
{
    if (m_guide || m_editMode) return;
    constexpr int kRoom = 380;   // faixa transparente à direita da folha, onde o balão fica

    // Rect de um ou mais widgets, nas coordenadas da folha (o host do passeio).
    auto rectOf = [this](std::initializer_list<QWidget*> ws, int pad) {
        QRect r;
        for (QWidget* w : ws)
            if (w && w->isVisible()) r = r.united(QRect(w->mapTo(this, QPoint(0, 0)), w->size()));
        return r.isNull() ? r : r.adjusted(-pad, -pad, pad, pad);
    };
    const bool script = m_type && m_type->currentIndex() == 1;

    QList<OnboardingTour::Step> steps;
    auto add = [&steps](const QString& title, const QString& text, std::function<QRect()> target) -> OnboardingTour::Step& {
        OnboardingTour::Step s;
        s.title = title;
        s.text = [text]() { return text; };
        s.target = std::move(target);
        s.side = Qt::LeftEdge;   // o balão sempre à direita, na faixa nova
        steps << s;
        return steps.last();
    };

    add(tr("A capa"),
        tr("É opcional. Passe o mouse na capa: <b>Capa rápida</b> abre o Estúdio, onde você monta uma capa com fundo, "
           "fonte e cores, e <b>Carregar capa</b> usa uma imagem do seu computador. Dá pra fazer ou trocar depois."),
        [this, rectOf]() { return rectOf({ m_canvas }, 4); });

    {
        OnboardingTour::Step& s = add(tr("O título"),
            tr("O nome do projeto. É o único campo obrigatório: sem ele, o botão <b>Criar projeto</b> fica apagado. "
               "O título vai pra capa e dá nome à pasta do projeto."),
            [this, rectOf]() { return rectOf({ m_title }, 4); });
        s.todo = tr("Escreva o título do projeto.");
        s.did = [this]() { return tr("Isso. \"%1\" já está na capa.").arg(m_title->text().trimmed().toHtmlEscaped()); };
        s.poll = [this]() { return !m_title->text().trimmed().isEmpty(); };
    }

    add(tr("Autor"),
        tr("O nome que vai na capa. O Qenna lembra o do último projeto, então na próxima vez ele já vem preenchido."),
        [this, rectOf]() { return rectOf({ m_author }, 4); });

    add(tr("Gêneros"),
        tr("Opcional. Escreva um gênero e aperte Enter (ou vírgula) pra ele virar uma etiqueta: fantasia, romance, "
           "suspense... O ✕ de cada etiqueta tira ela."),
        [this, rectOf]() { return rectOf({ m_genres }, 4); });

    add(tr("Sinopse"),
        tr("Opcional. Um resumo curto da história, pra você lembrar do que se trata. Dá pra escrever depois."),
        [this, rectOf]() { return rectOf({ m_synopsis }, 4); });

    add(tr("Livro ou roteiro"),
        tr("Escolha agora: o tipo não muda depois de criado. <b>Livro</b> é dividido em capítulos e cenas. <b>Roteiro</b> "
           "escreve no formato de cinema, em sequências e cenas, e deixa trazer um roteiro que você já tem em outro "
           "programa (arquivo Fountain)."),
        [this, rectOf]() { return rectOf({ m_typeBox }, 4); });

    add(tr("Com o que começa"),
        tr("Gavetas são as pastas da barra da esquerda, pra personagens, cenários, objetos e notas. <b>Em branco</b> "
           "começa sem nenhuma, <b>Com gavetas básicas</b> traz as mais comuns e <b>Completo</b> traz um kit maior. "
           "Na dúvida, fique com as básicas: dá pra criar e apagar gavetas depois."),
        [this, rectOf]() { return rectOf({ m_templateBox }, 4); });

    add(tr("Onde fica salvo"),
        tr("O projeto é uma pasta no seu computador, com o nome do título. <b>trocar</b> escolhe outro lugar, e o "
           "Qenna lembra o último que você usou."),
        [this, rectOf]() { return rectOf({ m_pathRow }, 4); });

    add(tr("Criar projeto"),
        script
            ? tr("Pronto. O projeto abre direto na Sequência 1, com o cursor piscando: é só começar a escrever. Tudo "
                 "grava sozinho, não precisa salvar.")
            : tr("Pronto. O projeto abre direto no Capítulo 1, com o cursor piscando: é só começar a escrever. Tudo "
                 "grava sozinho, não precisa salvar."),
        [this, rectOf]() { return rectOf({ m_okBtn }, 4); });

    // Abre a faixa do balão à direita, mantendo a folha + balão centrados onde a folha estava.
    m_guideSavedMargins = layout()->contentsMargins();
    m_guideSavedPos = pos();
    QMargins m = m_guideSavedMargins;
    m.setRight(m.right() + kRoom);
    layout()->setContentsMargins(m);
    layout()->activate();
    move(m_guideSavedPos - QPoint(kRoom / 2, 0));

    m_guide = new OnboardingTour(this, { tr("Novo projeto") }, steps, QString());
    m_guide->setHelpTopic(QStringLiteral("comece-aqui"));
    m_guide->setSkipTip(tr("Fecha o passo a passo."));
    m_guide->setDimArea([this]() { return QRect(card()->mapTo(this, QPoint(0, 0)), card()->size()); });
    connect(m_guide, &OnboardingTour::finished, this, [this](bool) { endGuide(); });
    m_guide->startTour();
}

void NewProjectSheet::endGuide()
{
    layout()->setContentsMargins(m_guideSavedMargins);
    layout()->activate();
    move(m_guideSavedPos);
    if (m_title) m_title->setFocus();
}

void NewProjectSheet::accept()
{
    if (m_guide) m_guide->stop();
    if (m_title->text().trimmed().isEmpty()) { m_title->setFocus(); return; }
    if (m_asIs) {
        // capa intocada: a de antes, igualzinha
        m_coverFull = m_existing.cover;
        m_coverBg = m_existing.coverBg;
        SheetDialog::accept();
        return;
    }
    if (!m_loadedCover.isEmpty()) {
        // capa carregada: ela mesma, sem versão sem texto
        m_coverFull = m_loadedCover;
        m_coverBg.clear();
    } else {
        // a capa vira a capa do projeto: com texto (coverFull) e sem (coverBg)
        const QSize size(800, 1200);
        m_coverFull = QuickCover::toDataUrl(QuickCover::render(m_spec, size, true, m_title->text(), m_author->text()));
        m_coverBg = QuickCover::toDataUrl(QuickCover::render(m_spec, size, false, m_title->text(), m_author->text()));
    }
    if (!m_editMode) {
        QSettings st;
        if (!m_author->text().trimmed().isEmpty()) st.setValue(QLatin1String(kLastAuthorKey), m_author->text().trimmed());
        st.setValue(QLatin1String(kLastParentKey), m_parentDir);
    }
    SheetDialog::accept();
}

QString NewProjectSheet::projectName() const { return m_title->text().trimmed(); }
QString NewProjectSheet::author() const { return m_author->text().trimmed(); }
QString NewProjectSheet::genres() const { return m_genres->joined(); }
QString NewProjectSheet::synopsis() const { return m_synopsis->toPlainText().trimmed(); }
QString NewProjectSheet::projectType() const
{
    return m_type->currentIndex() == 1 ? QStringLiteral("screenplay") : QStringLiteral("book");
}
QString NewProjectSheet::templateId() const
{
    const int i = m_template->currentIndex();
    return i == 0 ? QStringLiteral("blank") : i == 2 ? QStringLiteral("advanced") : QStringLiteral("basic");
}
QString NewProjectSheet::fullPath() const
{
    return QDir(m_parentDir).filePath(sanitizeProjectName(m_title->text()));
}
