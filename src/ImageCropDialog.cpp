#include "ImageCropDialog.h"

#include "ElementsStore.h"
#include "QuickCover.h"
#include "SheetDialogs.h"
#include "Theme.h"
#include "TimelineTracksTypes.h"

#include <QBuffer>
#include <QButtonGroup>
#include <QByteArray>
#include <QFileDialog>
#include <QGuiApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QThreadPool>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

namespace {
constexpr int kMaxDisplaySide = 520;
constexpr int kHandleHitRadius = 12; // px, raio de detecção do canto
constexpr int kMinSide = 24;         // px mínimo do quadrado, em coords de exibição
constexpr int kHandleSize = 10;      // px, tamanho visual da alça desenhada
constexpr int kLookWidth = 292;      // px, coluna do visual (filtros e ajustes)
constexpr int kTileIcon = 50;        // px, miniatura de cada filtro

QPointer<ElementsStore> g_elements;

QImage decodePhoto(const QString& dataUrl)
{
    return QImage::fromData(QByteArray::fromBase64(dataUrl.mid(dataUrl.indexOf(QLatin1Char(',')) + 1).toLatin1()));
}
}

// Widget que desenha a imagem + máscara + retângulo de crop, e trata
// mover/redimensionar via mouse. Não é exposto no header — só o
// ImageCropDialog precisa conhecer essa classe.
class CropCanvas : public QWidget {
public:
    explicit CropCanvas(const QPixmap& displayPixmap, QWidget* parent, bool square = true)
        : QWidget(parent), m_pixmap(displayPixmap), m_square(square)
    {
        setFixedSize(m_pixmap.size());
        setMouseTracking(true);
        setCursor(Qt::ArrowCursor);

        if (m_square) {
            // Retângulo inicial: centralizado, lado = menor dimensão da imagem
            // exibida — matematicamente idêntico ao crop automático de antes
            // (mesmo cálculo, só que em coords de exibição em vez de originais).
            const int side = qMin(m_pixmap.width(), m_pixmap.height());
            const int x = (m_pixmap.width() - side) / 2;
            const int y = (m_pixmap.height() - side) / 2;
            m_rect = QRect(x, y, side, side);
        } else {
            // Modo livre: começa na imagem inteira. Quem abriu o diálogo pode
            // não querer recortar nada — o estado inicial tem que ser "como
            // está", não um corte arbitrário já aplicado.
            m_rect = QRect(QPoint(0, 0), m_pixmap.size());
        }
    }

    QRect cropRect() const { return m_rect; }
    void setCropRect(const QRect& r) { m_rect = r.intersected(QRect(QPoint(0, 0), m_pixmap.size())); update(); }
    // true depois que a pessoa mexeu no recorte (sem isso, o recorte guardado
    // volta exatamente como era, sem erro de arredondamento da tela).
    bool touched() const { return m_touched; }
    void setPixmap(const QPixmap& pm) { m_pixmap = pm; update(); }
    std::function<void()> onCropped;   // soltou o mouse depois de mexer

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.drawPixmap(0, 0, m_pixmap);

        // Máscara escura fora do retângulo de crop.
        QPainterPath outer;
        outer.addRect(rect());
        QPainterPath inner;
        inner.addRect(m_rect);
        p.fillPath(outer.subtracted(inner), QColor(0, 0, 0, 140));

        // Borda do retângulo.
        QPen pen{QColor(Theme::accentDefault())};
        pen.setWidth(2);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(m_rect);

        // Alças nos 4 cantos.
        p.setBrush(QColor(Theme::accentDefault()));
        p.setPen(Qt::NoPen);
        for (const QPoint& corner : cornersOf(m_rect)) {
            p.drawRect(QRect(corner.x() - kHandleSize / 2, corner.y() - kHandleSize / 2,
                              kHandleSize, kHandleSize));
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) return;
        m_dragMode = hitTest(event->pos());
        m_dragStartMouse = event->pos();
        m_dragStartRect = m_rect;
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (m_dragMode == DragMode::None) {
            // Sem botão pressionado: só atualiza o cursor conforme o hover.
            setCursor(cursorFor(hitTest(event->pos())));
            return;
        }

        if (m_dragMode == DragMode::Move) {
            // Clamp simples: como o lado do retângulo nunca passa do tamanho
            // do pixmap (garantido pelo resize), um único passe de bordas
            // já é suficiente, sem precisar reconferir depois de ajustar.
            const QPoint delta = event->pos() - m_dragStartMouse;
            QRect r = m_dragStartRect.translated(delta);
            if (r.left() < 0) r.moveLeft(0);
            if (r.top() < 0) r.moveTop(0);
            if (r.right() > m_pixmap.width() - 1) r.moveRight(m_pixmap.width() - 1);
            if (r.bottom() > m_pixmap.height() - 1) r.moveBottom(m_pixmap.height() - 1);
            m_rect = r;
            update();
            return;
        }

        // Redimensionar: âncora é o canto OPOSTO ao que foi agarrado, fixo.
        // Recalcula sempre por min/max entre âncora e ponto atual (em vez de
        // se prender ao nome do modo) — evita bug de "cruzar" o mouse pro
        // outro lado da âncora.
        const QPoint anchor = anchorFor(m_dragMode, m_dragStartRect);

        if (!m_square) {
            // Livre: cada eixo anda sozinho. Mesmo princípio da âncora, só
            // que sem amarrar largura e altura uma na outra.
            const QPoint cur(qBound(0, event->pos().x(), m_pixmap.width()),
                             qBound(0, event->pos().y(), m_pixmap.height()));
            int left = qMin(anchor.x(), cur.x());
            int right = qMax(anchor.x(), cur.x());
            int top = qMin(anchor.y(), cur.y());
            int bottom = qMax(anchor.y(), cur.y());
            // Mínimo por eixo: cresce pro lado oposto à âncora, sem sair da
            // imagem (se não couber de um lado, cabe do outro).
            if (right - left < kMinSide) {
                if (anchor.x() <= cur.x()) right = qMin(m_pixmap.width(), left + kMinSide);
                else                       left = qMax(0, right - kMinSide);
            }
            if (bottom - top < kMinSide) {
                if (anchor.y() <= cur.y()) bottom = qMin(m_pixmap.height(), top + kMinSide);
                else                       top = qMax(0, bottom - kMinSide);
            }
            m_rect = QRect(left, top, right - left, bottom - top);
            update();
            return;
        }

        const QPoint cur = event->pos();
        const int dx = cur.x() - anchor.x();
        const int dy = cur.y() - anchor.y();
        const int maxSideX = (dx >= 0) ? (m_pixmap.width() - anchor.x()) : anchor.x();
        const int maxSideY = (dy >= 0) ? (m_pixmap.height() - anchor.y()) : anchor.y();
        int side = qMin(qMin(qAbs(dx), qAbs(dy)), qMin(maxSideX, maxSideY));
        side = qMax(side, kMinSide);

        const int x0 = (dx >= 0) ? anchor.x() : anchor.x() - side;
        const int y0 = (dy >= 0) ? anchor.y() : anchor.y() - side;
        m_rect = QRect(x0, y0, side, side);
        update();
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton || m_dragMode == DragMode::None) return;
        m_dragMode = DragMode::None;
        if (m_rect == m_dragStartRect) return;
        m_touched = true;
        if (onCropped) onCropped();
    }

private:
    enum class DragMode { None, Move, ResizeTL, ResizeTR, ResizeBL, ResizeBR };

    static QVector<QPoint> cornersOf(const QRect& r)
    {
        return { r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight() };
    }

    static QPoint anchorFor(DragMode mode, const QRect& startRect)
    {
        switch (mode) {
            case DragMode::ResizeTL: return startRect.bottomRight();
            case DragMode::ResizeTR: return startRect.bottomLeft();
            case DragMode::ResizeBL: return startRect.topRight();
            case DragMode::ResizeBR: return startRect.topLeft();
            default: return startRect.topLeft();
        }
    }

    DragMode hitTest(const QPoint& p) const
    {
        auto near = [&](const QPoint& corner) {
            return qAbs(p.x() - corner.x()) <= kHandleHitRadius
                && qAbs(p.y() - corner.y()) <= kHandleHitRadius;
        };
        if (near(m_rect.topLeft()))     return DragMode::ResizeTL;
        if (near(m_rect.topRight()))    return DragMode::ResizeTR;
        if (near(m_rect.bottomLeft()))  return DragMode::ResizeBL;
        if (near(m_rect.bottomRight())) return DragMode::ResizeBR;
        if (m_rect.contains(p))         return DragMode::Move;
        return DragMode::None;
    }

    static Qt::CursorShape cursorFor(DragMode mode)
    {
        switch (mode) {
            case DragMode::ResizeTL:
            case DragMode::ResizeBR: return Qt::SizeFDiagCursor;
            case DragMode::ResizeTR:
            case DragMode::ResizeBL: return Qt::SizeBDiagCursor;
            case DragMode::Move:     return Qt::SizeAllCursor;
            default:                 return Qt::ArrowCursor;
        }
    }

    QPixmap  m_pixmap;
    QRect    m_rect;
    bool     m_square = true;
    bool     m_touched = false;
    DragMode m_dragMode = DragMode::None;
    QPoint   m_dragStartMouse;
    QRect    m_dragStartRect;
};

ImageCropDialog::ImageCropDialog(const QImage& original, QWidget* parent, bool square, const PhotoRecipe& recipe,
                                 const QString& elementType, const QString& opened)
    : QDialog(parent), m_original(original), m_square(square), m_recipe(recipe), m_look(recipe.look),
      m_type(elementType), m_opened(opened)
{
    setModal(true);
    setWindowTitle(tr("Ajustar recorte da foto"));
    setStyleSheet(Theme::qss(QStringLiteral(
        "QDialog { background: %1; border: 1px solid %2; }"
        "QLabel#cropHint { color: %3; font-size: 11px; }"
        "QPushButton {"
        "  background: transparent; color: %4;"
        "  border: 1px solid %2; border-radius: @radius-control;"
        "  padding: 5px 14px; font-size: 12px;"
        "}"
        "QPushButton:hover { background: %5; }"
        "QPushButton:disabled { color: %3; }"
        "QPushButton#cropOk { border-color: %6; }"
    ).arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textMuted(),
          Theme::textBright(), Theme::hoverOverlay(), Theme::accentDefault())));

    const qreal scale = qMin(1.0, qreal(kMaxDisplaySide) / qMax(m_original.width(), m_original.height()));
    const QSize displaySize = m_original.size() * scale;
    m_display = m_original.scaled(displaySize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QPixmap displayPixmap = QPixmap::fromImage(m_look.apply(m_display));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);

    auto* hint = new QLabel(tr("Arraste para mover, puxe os cantos para redimensionar"), this);
    hint->setObjectName(QStringLiteral("cropHint"));
    root->addWidget(hint);

    m_canvas = new CropCanvas(displayPixmap, this, m_square);
    if (m_square) {
        if (!m_recipe.crop.isEmpty()) {
            const QRectF c = m_recipe.crop;
            const int side = qRound(c.width() * displayPixmap.width());
            m_canvas->setCropRect(QRect(qRound(c.x() * displayPixmap.width()), qRound(c.y() * displayPixmap.height()),
                                        side, side));
        }
        auto* mid = new QHBoxLayout();
        mid->setSpacing(18);
        mid->addWidget(m_canvas, 1, Qt::AlignCenter);
        mid->addWidget(buildLookPanel(), 0, Qt::AlignTop);
        root->addLayout(mid);
    } else {
        root->addWidget(m_canvas, 0, Qt::AlignHCenter);
    }

    auto* row = new QHBoxLayout();
    row->addStretch(1);
    m_cancelBtn = new QPushButton(tr("Cancelar"), this);
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    connect(m_cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    row->addWidget(m_cancelBtn);

    m_okBtn = new QPushButton(m_square ? tr("Usar foto") : tr("Usar recorte"), this);
    m_okBtn->setObjectName(QStringLiteral("cropOk"));
    m_okBtn->setDefault(true);
    m_okBtn->setCursor(Qt::PointingHandCursor);
    connect(m_okBtn, &QPushButton::clicked, this, &QDialog::accept);
    row->addWidget(m_okBtn);

    root->addLayout(row);
}

// Coluna da direita: os mesmos filtros e ajustes do Estúdio da capa.
QWidget* ImageCropDialog::buildLookPanel()
{
    using namespace Tracks;
    const Palette pal = Palette::current();
    auto css = [](const QColor& c) { return c.name(QColor::HexArgb); };
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("lookPanel"));
    panel->setFixedWidth(kLookWidth);
    panel->setStyleSheet(Theme::qss(QStringLiteral(
        "QLabel { color: %1; font-size: 12px; background: transparent; }"
        "QLabel#lookVal { color: %2; font-size: 11.5px; }"
        "QToolButton { background: transparent; border: 1px solid %3; border-radius: 9px; color: %2;"
        "  font-size: 10.5px; padding: 4px 2px 3px 2px; }"
        "QToolButton:hover { border-color: %4; color: %1; }"
        "QToolButton:checked { border: 2px solid %5; padding: 3px 1px 2px 1px; background: %6; color: %7; }"
        "QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: %3; }"
        "QSlider::sub-page:horizontal { height: 4px; border-radius: 2px; background: %5; }"
        "QSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; background: %7; }"))
        .arg(pal.ink.name(), pal.dim.name(), css(alpha(pal.ink, 0.18)), css(alpha(pal.ink, 0.45)), pal.accent.name(),
             css(alpha(pal.accent, 0.15)), pal.bright.name()));

    auto* v = new QVBoxLayout(panel);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);

    auto* grid = new QGridLayout;
    grid->setSpacing(6);
    m_tiles = new QButtonGroup(this);
    const QList<QuickCover::Choice> filters = QuickCover::filters();
    for (int i = 0; i < filters.size(); ++i) {
        auto* b = new QToolButton(panel);
        b->setText(QString(filters.at(i).label).replace(QLatin1Char('&'), QLatin1String("&&")));   // "P&B" não é atalho
        b->setToolTip(filters.at(i).label);
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIconSize(QSize(kTileIcon, kTileIcon));
        b->setFixedWidth((kLookWidth - 3 * 6) / 4);
        b->setCheckable(true);
        b->setChecked(m_look.filter == filters.at(i).key);
        b->setCursor(Qt::PointingHandCursor);
        b->setProperty("filter", filters.at(i).key);
        m_tiles->addButton(b, i);
        grid->addWidget(b, i / 4, i % 4);
    }
    connect(m_tiles, &QButtonGroup::idClicked, this, [this](int id) {
        m_look.filter = m_tiles->button(id)->property("filter").toString();
        lookChanged();
    });
    v->addLayout(grid);
    v->addSpacing(4);

    auto slider = [&](const QString& label, int PhotoLook::* field, int min, int max) {
        auto* h = new QHBoxLayout;
        h->setSpacing(8);
        auto* l = new QLabel(label, panel);
        l->setFixedWidth(84);
        h->addWidget(l);
        auto* s = new QSlider(Qt::Horizontal, panel);
        s->setRange(min, max);
        s->setAccessibleName(label);
        h->addWidget(s, 1);
        auto* val = new QLabel(panel);
        val->setObjectName(QStringLiteral("lookVal"));
        val->setFixedWidth(32);
        val->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        h->addWidget(val);
        v->addLayout(h);
        connect(s, &QSlider::valueChanged, this, [this, val, field](int x) {
            val->setText(QString::number(x));
            if (m_syncing) return;
            m_look.*field = x;
            lookChanged();
        });
        m_syncSliders << [this, s, val, field]() {
            s->setValue(m_look.*field);
            val->setText(QString::number(m_look.*field));
        };
    };
    slider(tr("Brilho"), &PhotoLook::brightness, 40, 160);
    slider(tr("Contraste"), &PhotoLook::contrast, 40, 180);
    slider(tr("Saturação"), &PhotoLook::saturation, 0, 200);
    slider(tr("Temperatura"), &PhotoLook::temperature, -100, 100);
    v->addSpacing(4);

    m_repeatBtn = new QPushButton(tr("Repetir o último visual"), panel);
    m_repeatBtn->setToolTip(tr("Usa nesta foto o filtro e os ajustes da última que você montou neste projeto"));
    m_repeatBtn->setCursor(Qt::PointingHandCursor);
    m_repeatBtn->setAutoDefault(false);
    connect(m_repeatBtn, &QPushButton::clicked, this, [this]() { setLook(m_last); });
    v->addWidget(m_repeatBtn);
    m_clearBtn = new QPushButton(tr("Voltar às cores originais"), panel);
    m_clearBtn->setCursor(Qt::PointingHandCursor);
    m_clearBtn->setAutoDefault(false);
    connect(m_clearBtn, &QPushButton::clicked, this, [this]() { setLook(PhotoLook()); });
    v->addWidget(m_clearBtn);

    if (!m_type.isEmpty() && g_elements) {
        const bool chr = m_type == QLatin1String("character"), place = m_type == QLatin1String("setting");
        m_allBtn = new QPushButton(chr ? tr("Aplicar em todos os personagens") : place ? tr("Aplicar em todos os cenários")
                                                                                       : tr("Aplicar em todos os objetos"), panel);
        m_allBtn->setToolTip(tr("Usa este filtro e estes ajustes em todas as fotos, cada uma com o próprio recorte"));
        m_undoAllBtn = new QPushButton(tr("Desfazer o \"aplicar em todos\""), panel);
        m_undoAllBtn->setToolTip(tr("Devolve as fotos de antes. As que você trocou ou ajustou depois ficam como estão"));
        for (QPushButton* b : { m_allBtn, m_undoAllBtn }) {
            b->setCursor(Qt::PointingHandCursor);
            b->setAutoDefault(false);
            v->addWidget(b);
        }
        connect(m_allBtn, &QPushButton::clicked, this, &ImageCropDialog::applyToAll);
        connect(m_undoAllBtn, &QPushButton::clicked, this, &ImageCropDialog::undoAll);
        // sozinho no elenco, não há "todos"
        m_allBtn->setVisible(photosOfType() > (m_opened.isEmpty() ? 0 : 1));
        bool undoable = false;
        for (const PhotoOriginals::Swap& s : PhotoOriginals::undoFor(m_type)) {
            const Element* e = g_elements->findElement(s.elementId);
            if (e && PhotoOriginals::keyOf(e->image) == s.after) { undoable = true; break; }
        }
        m_undoAllBtn->setVisible(undoable);
    }

    m_last = PhotoOriginals::lastLook();
    m_repeatBtn->setVisible(!m_last.isPlain());

    // A prévia espera um instante: arrastar o controle não enfileira redesenho.
    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(15);
    connect(m_previewTimer, &QTimer::timeout, this, [this]() {
        m_canvas->setPixmap(QPixmap::fromImage(m_look.apply(m_display)));
    });
    m_canvas->onCropped = [this]() { refreshTiles(); };
    refreshTiles();
    setLook(m_look);
    return panel;
}

void ImageCropDialog::setLook(const PhotoLook& look)
{
    m_look = look;
    m_syncing = true;
    for (const auto& sync : std::as_const(m_syncSliders)) sync();
    m_syncing = false;
    for (QAbstractButton* b : m_tiles->buttons())
        if (b->property("filter").toString() == m_look.filter) b->setChecked(true);
    lookChanged();
}

void ImageCropDialog::lookChanged()
{
    m_repeatBtn->setEnabled(m_look != m_last);
    m_clearBtn->setEnabled(!m_look.isPlain());
    if (!m_previewTimer->isActive()) m_previewTimer->start();
}

void ImageCropDialog::setElements(ElementsStore* store) { g_elements = store; }

int ImageCropDialog::photosOfType() const
{
    int n = 0;
    if (g_elements)
        for (const Element& e : g_elements->elements())
            if (e.type == m_type && !e.image.isEmpty()) ++n;
    return n;
}

void ImageCropDialog::applyToAll()
{
    if (!g_elements) return;
    const int count = photosOfType();
    const QString text = (m_look.isPlain()
        ? tr("Todas as fotos (%1) voltam às cores originais.")
        : tr("Todas as fotos (%1) ficam com este filtro e estes ajustes, no lugar dos que tinham.")).arg(count);
    if (!Sheets::confirm(this, m_allBtn->text(), text + QLatin1Char(' ')
                             + tr("Cada uma continua com o próprio recorte, e dá pra desfazer nesta mesma janela."),
                         QString(), tr("Aplicar"))) return;

    // Uma conta por foto (dois elementos podem usar a mesma), em paralelo:
    // elenco grande em PC antigo não pode travar a janela por muito tempo.
    struct Job { QString before, after; bool failed = false; };
    QList<Job> jobs;
    QHash<QString, int> index;
    const QList<Element> all = g_elements->elements();
    for (const Element& e : all) {
        if (e.type != m_type || e.image.isEmpty() || index.contains(e.image)) continue;
        index.insert(e.image, jobs.size());
        jobs << Job{ e.image, QString(), false };
    }
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    {
        QThreadPool pool;
        const PhotoLook look = m_look;
        Job* data = jobs.data();
        for (int i = 0; i < jobs.size(); ++i)
            pool.start([data, i, look]() {
                Job& j = data[i];
                QImage original;
                PhotoRecipe r;
                if (!PhotoOriginals::find(j.before, &original, &r)) original = decodePhoto(j.before);
                if (r.look == look) return;                       // já está assim
                if (original.isNull()) { j.failed = true; return; }
                const QRect rect = recipeRect(original.size(), r.crop);
                r.crop = QRectF(qreal(rect.x()) / original.width(), qreal(rect.y()) / original.height(),
                                qreal(rect.width()) / original.width(), qreal(rect.height()) / original.height());
                r.look = look;
                const QString done = cropAndEncode(original, rect, look);
                // sem a original guardada não teria volta: melhor não mexer nesta
                if (PhotoOriginals::remember(done, original, r)) j.after = done;
                else j.failed = true;
            });
        pool.waitForDone();
    }
    QHash<QString, QString> images;
    QList<PhotoOriginals::Swap> swaps;
    int failed = 0;
    for (const Element& e : all) {
        if (e.type != m_type || e.image.isEmpty()) continue;
        const Job& j = jobs.at(index.value(e.image));
        if (j.failed) ++failed;
        if (j.after.isEmpty() || j.after == e.image) continue;
        images.insert(e.id, j.after);
        swaps << PhotoOriginals::Swap{ e.id, e.image, j.after };
    }
    const bool safe = swaps.isEmpty() || PhotoOriginals::saveUndo(m_type, swaps);
    if (safe && g_elements->setImages(images)) g_elements->save();
    QGuiApplication::restoreOverrideCursor();
    if (!safe) {
        QMessageBox::warning(this, windowTitle(), tr("Não consegui guardar as fotos de antes, então não mudei nenhuma."));
        return;
    }
    if (failed > 0)
        QMessageBox::warning(this, windowTitle(), tr("Fotos que não consegui mudar e ficaram como estavam: %1").arg(failed));
    accept();   // esta foto entra junto, como no "Usar foto"
}

void ImageCropDialog::undoAll()
{
    if (!g_elements) return;
    const QString opened = m_opened.isEmpty() ? QString() : PhotoOriginals::keyOf(m_opened);
    QHash<QString, QString> images;
    for (const PhotoOriginals::Swap& s : PhotoOriginals::undoFor(m_type)) {
        const Element* e = g_elements->findElement(s.elementId);
        if (!e || s.before.isEmpty() || PhotoOriginals::keyOf(e->image) != s.after) continue;   // mudou depois: fica
        images.insert(s.elementId, s.before);
        if (s.after == opened) m_restored = s.before;
    }
    if (g_elements->setImages(images)) g_elements->save();
    PhotoOriginals::clearUndo(m_type);
    if (!m_restored.isEmpty()) { accept(); return; }
    m_undoAllBtn->hide();
}

void ImageCropDialog::refreshTiles()
{
    const qreal dpr = devicePixelRatioF();
    const int px = qRound(kTileIcon * dpr);
    const QImage face = m_display.copy(m_canvas->cropRect())
                            .scaled(px, px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    for (QAbstractButton* b : m_tiles->buttons()) {
        QPixmap pm = QPixmap::fromImage(QuickCover::filtered(face, b->property("filter").toString()));
        pm.setDevicePixelRatio(dpr);
        b->setIcon(QIcon(pm));
    }
}

QString ImageCropDialog::cropAndEncode(const QImage& original, const QRect& cropRect, const PhotoLook& look)
{
    const QImage cropped = original.copy(cropRect);
    // 640: o pôster do personagem mostra a foto com ~400 de largura, e com o
    // zoom do Windows em 125-150% isso vira 500-600 pixels de verdade. Com 400
    // a foto esticava e borrava. Foto menor que isso não é ampliada aqui.
    const int side = qMin(640, qMax(cropped.width(), cropped.height()));
    const QImage scaled = look.apply(cropped.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));

    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    scaled.save(&buf, "JPEG", 92);
    return QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(bytes.toBase64());
}

QRect ImageCropDialog::recipeRect(const QSize& original, const QRectF& crop)
{
    if (crop.isEmpty()) {
        const int side = qMin(original.width(), original.height());
        return QRect((original.width() - side) / 2, (original.height() - side) / 2, side, side);
    }
    const int side = qRound(crop.width() * original.width());
    const QRect r = QRect(qRound(crop.x() * original.width()), qRound(crop.y() * original.height()), side, side)
                        .intersected(QRect(QPoint(0, 0), original));
    const int s = qMin(r.width(), r.height());
    return QRect(r.topLeft(), QSize(s, s));
}

QRect ImageCropDialog::resultRect() const
{
    if (m_square && !m_canvas->touched()) return recipeRect(m_original.size(), m_recipe.crop);
    const qreal scale = qMin(1.0, qreal(kMaxDisplaySide) / qMax(m_original.width(), m_original.height()));
    const QRect dispRect = m_canvas->cropRect();

    QRect cropRect(
        qRound(dispRect.x() / scale), qRound(dispRect.y() / scale),
        qRound(dispRect.width() / scale), qRound(dispRect.height() / scale));
    cropRect = cropRect.intersected(QRect(0, 0, m_original.width(), m_original.height()));

    if (m_square) {
        // Corrige possível desvio de 1px entre lado calculado e o intersected —
        // sempre reforça quadrado a partir do menor lado resultante.
        const int side = qMin(cropRect.width(), cropRect.height());
        cropRect.setWidth(side);
        cropRect.setHeight(side);
    }
    return cropRect;
}

QString ImageCropDialog::resultDataUrl() const
{
    return cropAndEncode(m_original, resultRect(), m_look);
}

QString ImageCropDialog::pickAndCropImage(QWidget* parent, const QString& elementType, const QString& fileDialogTitle)
{
    const QString path = QFileDialog::getOpenFileName(parent, fileDialogTitle, QString(),
        tr("Imagens (*.png *.jpg *.jpeg *.gif *.bmp *.webp)"));
    if (path.isEmpty()) return QString();

    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QImage img = reader.read();
    if (img.isNull()) return QString();

    return runPhoto(img, PhotoRecipe(), parent, tr("Ajustar foto"), elementType);
}

QString ImageCropDialog::runPhoto(const QImage& original, const PhotoRecipe& recipe, QWidget* parent,
                                  const QString& title, const QString& elementType, const QString& opened,
                                  bool* changed)
{
    ImageCropDialog dlg(original, parent, /*square=*/true, recipe, elementType, opened);
    dlg.setWindowTitle(title);
    if (dlg.exec() != QDialog::Accepted) return QString();
    if (!dlg.m_restored.isEmpty()) {
        if (changed) *changed = true;
        return dlg.m_restored;
    }
    if (changed) *changed = dlg.m_canvas->touched() || dlg.m_look != recipe.look;

    const QRect r = dlg.resultRect();
    const QString dataUrl = dlg.resultDataUrl();
    PhotoRecipe done = recipe;
    done.crop = QRectF(qreal(r.x()) / original.width(), qreal(r.y()) / original.height(),
                       qreal(r.width()) / original.width(), qreal(r.height()) / original.height());
    done.look = dlg.m_look;
    PhotoOriginals::remember(dataUrl, original, done);
    PhotoOriginals::setLastLook(dlg.m_look);
    return dataUrl;
}

QString ImageCropDialog::adjustPhoto(const QString& photoDataUrl, QWidget* parent, const QString& elementType)
{
    const QString opened = photoDataUrl;   // cópia: "Aplicar em todos" pode trocar a foto na origem
    QImage original;
    PhotoRecipe recipe;
    if (!PhotoOriginals::find(opened, &original, &recipe))
        original = decodePhoto(opened);
    if (original.isNull()) return QString();
    bool changed = false;
    const QString dataUrl = runPhoto(original, recipe, parent, tr("Ajustar foto"), elementType, opened, &changed);
    return changed ? dataUrl : QString();
}

QString ImageCropDialog::cropImage(const QImage& source, QWidget* parent, const QString& elementType,
                                   const QString& dialogTitle)
{
    if (source.isNull()) return QString();

    return runPhoto(source, PhotoRecipe(), parent, dialogTitle, elementType);
}

QImage ImageCropDialog::cropRegion(const QImage& source, QWidget* parent,
                                    const QString& dialogTitle)
{
    if (source.isNull()) return QImage();

    ImageCropDialog dlg(source, parent, /*square=*/false);
    dlg.setWindowTitle(dialogTitle);
    if (dlg.exec() != QDialog::Accepted) return QImage();

    const QRect r = dlg.resultRect();
    if (r.isEmpty()) return QImage();
    // Sem scaled() e sem reencode: a imagem do editor guarda a resolução que
    // o usuário escolheu, e a largura de exibição é problema do
    // ImageInsertDialog.
    return source.copy(r);
}

QString ImageCropDialog::autoSquareDataUrl(const QImage& source)
{
    if (source.isNull()) return QString();

    // Mesmo cálculo do retângulo inicial do CropCanvas (linhas ~41-44 acima),
    // só que direto em coordenadas da imagem original — não há display
    // escalado envolvido aqui, então não precisa da conversão de escala que
    // resultDataUrl() faz.
    const int side = qMin(source.width(), source.height());
    const int x = (source.width() - side) / 2;
    const int y = (source.height() - side) / 2;
    return cropAndEncode(source, QRect(x, y, side, side));
}
