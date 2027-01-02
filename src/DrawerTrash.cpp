// Lixeira da gaveta (15/12/2026, pedido do Pe: "Letra B, mas faz com todos os docs de gaveta").
// Antes, "Excluir" num item da gaveta apagava de vez depois de um "não pode ser desfeita". Agora o
// item vai pra mesma lixeira do Criador de Mundos (data.drawerTrash), com um aviso de Desfazer no pé,
// e a lixeira de cada gaveta abre pelo menu ⋯, no lugar da lista.
#include "DrawerListPanel.h"

#include "CoverUtils.h"
#include "PanelMotion.h"
#include "ProjectModel.h"
#include "Theme.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString trashAgo(qint64 ms)
{
    if (ms <= 0) return QString();
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(ms);
    const qint64 secs = when.secsTo(QDateTime::currentDateTime());
    if (secs < 60) return DrawerListPanel::tr("agora há pouco");
    if (secs < 3600) return DrawerListPanel::tr("há %n minuto(s)", nullptr, int(secs / 60));
    if (secs < 86400) return DrawerListPanel::tr("há %n hora(s)", nullptr, int(secs / 3600));
    if (secs < 86400 * 30) return DrawerListPanel::tr("há %n dia(s)", nullptr, int(secs / 86400));
    return DrawerListPanel::tr("em %1").arg(QLocale().toString(when.date(), QLocale::ShortFormat));
}

// Foto do personagem/objeto em tons de cinza (está na lixeira); sem foto, a inicial; documento, uma folha.
QPixmap trashThumb(const ProjectModel::TrashedItem& t, int px, qreal dpr)
{
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, px, px), 4, 4);
    QPixmap photo = t.image.isEmpty() ? QPixmap() : CoverUtils::pixmapFromDataUrl(t.image);
    if (!photo.isNull()) {
        QImage img = photo.toImage().convertToFormat(QImage::Format_Grayscale8);
        const QSize s = img.size().scaled(QSize(px, px) * dpr, Qt::KeepAspectRatioByExpanding);
        img = img.scaled(s, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        img = img.copy((img.width() - int(px * dpr)) / 2, (img.height() - int(px * dpr)) / 2, int(px * dpr), int(px * dpr));
        QPixmap g = QPixmap::fromImage(img);
        g.setDevicePixelRatio(dpr);
        p.setClipPath(clip);
        p.setOpacity(0.8);
        p.drawPixmap(0, 0, g);
        return pm;
    }
    QColor ink(Theme::textMuted());
    QColor fill(Theme::hoverOverlay());
    p.setPen(Qt::NoPen);
    p.setBrush(fill.alpha() < 40 ? QColor(ink.red(), ink.green(), ink.blue(), 40) : fill);
    p.drawPath(clip);
    if (t.elementType.isEmpty()) {
        // uma folha com a ponta dobrada e três linhas
        const qreal w = px * 0.46, h = px * 0.58, x = (px - w) / 2, y = (px - h) / 2, f = w * 0.3;
        QPainterPath page;
        page.moveTo(x, y);
        page.lineTo(x + w - f, y);
        page.lineTo(x + w, y + f);
        page.lineTo(x + w, y + h);
        page.lineTo(x, y + h);
        page.closeSubpath();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ink, 1.4));
        p.drawPath(page);
        for (int i = 0; i < 3; ++i) {
            const qreal ly = y + h * (0.45 + i * 0.17);
            p.drawLine(QPointF(x + w * 0.2, ly), QPointF(x + w * (i == 2 ? 0.55 : 0.8), ly));
        }
        return pm;
    }
    QFont fnt = p.font();
    fnt.setPixelSize(px * 0.42);
    fnt.setBold(true);
    p.setFont(fnt);
    p.setPen(ink);
    p.drawText(QRectF(0, 0, px, px), Qt::AlignCenter, t.title.trimmed().left(1).toUpper());
    return pm;
}

} // namespace

QList<ProjectModel::TrashedItem> DrawerListPanel::trashHere() const
{
    QList<ProjectModel::TrashedItem> out;
    if (!m_model || m_currentKey.isEmpty()) return out;
    const Drawer* here = m_model->findDrawer(m_currentKey);
    if (!here) return out;
    for (const auto& t : m_model->trashedDrawerItems()) {
        if (t.drawerKey == m_currentKey) { out.append(t); continue; }
        // a gaveta de origem foi apagada depois: o item aparece nas gavetas do mesmo tipo, pra não ficar
        // preso numa lixeira que ninguém mais abre
        if (!m_model->findDrawer(t.drawerKey) && t.elementType == here->drawerElementType) out.append(t);
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.trashedAt > b.trashedAt; });
    return out;
}

void DrawerListPanel::showTrash(bool on)
{
    if (m_trashView == on) { if (on) rebuildContents(); return; }
    if (on && m_searchBtn && m_searchBtn->isChecked()) m_searchBtn->setChecked(false);
    clearSelection();
    m_trashView = on;
    PanelMotion::swapOut(motionArea());
    rebuildContents();
    playIntro(40);
}

void DrawerListPanel::buildTrash()
{
    const QList<ProjectModel::TrashedItem> items = trashHere();
    const Drawer* drawer = m_model ? m_model->findDrawer(m_currentKey) : nullptr;

    auto* page = new QWidget(m_altHost);
    page->setObjectName(QStringLiteral("drawerTrash"));
    page->setStyleSheet(Theme::qss(QStringLiteral(R"(
        #drawerTrash { background: transparent; }
        QToolButton#trashBack { border: none; background: transparent; color: %1; font-size: 13px; padding: 4px 6px;
            border-radius: @radius-control; }
        QToolButton#trashBack:hover { background: %3; color: %2; }
        QLabel#trashTitle { color: %2; font-family: 'Lora','Crimson Text',serif; font-size: 15px; font-weight: 600; }
        QPushButton#trashLink { border: none; background: transparent; color: %4; font-weight: 600; font-size: 12.5px;
            padding: 4px 6px; border-radius: @radius-control; }
        QPushButton#trashLink:hover { background: %3; }
        QWidget#trashRow { border-bottom: 1px solid %5; }
        QLabel#trashName { color: %2; font-size: 13px; font-weight: 600; }
        QLabel#trashMeta { color: %1; font-size: 11.5px; }
        QLabel#trashNote, QLabel#trashEmpty { color: %1; font-size: 12px; }
        QToolButton#trashMore { border: none; background: transparent; color: %1; font-size: 15px; padding: 0 4px;
            border-radius: @radius-control; }
        QToolButton#trashMore:hover { background: %3; color: %2; }
    )")).arg(Theme::textMuted(), Theme::textBright(), Theme::hoverOverlay(), currentDrawerColor(), Theme::panelBorder()));
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(12, 10, 12, 8);
    lay->setSpacing(0);

    // Linha de cima: Voltar e Restaurar tudo; embaixo, o título inteiro (a gaveta é estreita).
    auto* bar = new QHBoxLayout;
    bar->setSpacing(6);
    auto* back = new QToolButton(page);
    back->setObjectName(QStringLiteral("trashBack"));
    back->setText(QStringLiteral("‹  %1").arg(tr("Voltar")));
    back->setCursor(Qt::PointingHandCursor);
    connect(back, &QToolButton::clicked, this, [this]() { showTrash(false); });
    bar->addWidget(back);
    bar->addStretch(1);
    if (items.size() > 1) {
        auto* all = new QPushButton(tr("Restaurar tudo"), page);
        all->setObjectName(QStringLiteral("trashLink"));
        all->setCursor(Qt::PointingHandCursor);
        connect(all, &QPushButton::clicked, this, [this]() {
            const QString key = m_currentKey;
            const auto list = trashHere();
            for (const auto& t : list) emit restoreItemRequested(key, t.id);
        });
        bar->addWidget(all);
    }
    lay->addLayout(bar);
    auto* title = new QLabel(tr("Lixeira de %1").arg(drawer && !drawer->title.isEmpty() ? drawer->title : tr("(sem nome)")), page);
    title->setObjectName(QStringLiteral("trashTitle"));
    title->setWordWrap(true);
    title->setContentsMargins(6, 6, 6, 0);
    lay->addWidget(title);
    lay->addSpacing(8);

    if (items.isEmpty()) {
        auto* empty = new QLabel(tr("A lixeira está vazia."), page);
        empty->setObjectName(QStringLiteral("trashEmpty"));
        empty->setAlignment(Qt::AlignCenter);
        lay->addSpacing(30);
        lay->addWidget(empty);
        lay->addStretch(1);
        m_altLayout->addWidget(page);
        return;
    }

    auto* scroll = new QScrollArea(page);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; }"));
    auto* host = new QWidget(scroll);
    host->setStyleSheet(QStringLiteral("background: transparent;"));
    auto* list = new QVBoxLayout(host);
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(0);
    const qreal dpr = devicePixelRatioF();
    for (const auto& t : items) {
        auto* row = new QWidget(host);
        row->setObjectName(QStringLiteral("trashRow"));
        row->setAttribute(Qt::WA_StyledBackground, true);
        row->setContextMenuPolicy(Qt::CustomContextMenu);
        const QString id = t.id;
        connect(row, &QWidget::customContextMenuRequested, this, [this, row, id](const QPoint& pos) {
            showTrashItemMenu(id, row->mapToGlobal(pos));
        });
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(4, 8, 2, 8);
        h->setSpacing(10);
        auto* thumb = new QLabel(row);
        thumb->setFixedSize(36, 36);
        thumb->setPixmap(trashThumb(t, 36, dpr));
        h->addWidget(thumb);
        auto* txt = new QVBoxLayout;
        txt->setSpacing(1);
        auto* name = new QLabel(t.title.isEmpty() ? tr("(sem título)") : t.title, row);
        name->setToolTip(name->text());
        name->setObjectName(QStringLiteral("trashName"));
        name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        txt->addWidget(name);
        const QString ago = trashAgo(t.trashedAt);
        auto* meta = new QLabel(ago.isEmpty() ? tr("na lixeira") : ago, row);
        meta->setObjectName(QStringLiteral("trashMeta"));
        meta->setToolTip(tr("Foi pra lixeira %1").arg(ago));
        meta->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        txt->addWidget(meta);
        h->addLayout(txt, 1);
        auto* restore = new QPushButton(tr("Restaurar"), row);
        restore->setObjectName(QStringLiteral("trashLink"));
        restore->setCursor(Qt::PointingHandCursor);
        connect(restore, &QPushButton::clicked, this, [this, id]() { emit restoreItemRequested(m_currentKey, id); });
        h->addWidget(restore);
        auto* more = new QToolButton(row);
        more->setObjectName(QStringLiteral("trashMore"));
        more->setText(QStringLiteral("⋯"));
        more->setCursor(Qt::PointingHandCursor);
        more->setToolTip(tr("Mais"));
        connect(more, &QToolButton::clicked, this, [this, more, id]() {
            showTrashItemMenu(id, more->mapToGlobal(QPoint(0, more->height())));
        });
        h->addWidget(more);
        list->addWidget(row);
    }
    auto* note = new QLabel(tr("Botão direito num item também restaura. Nada aqui some sozinho."), host);
    note->setObjectName(QStringLiteral("trashNote"));
    note->setWordWrap(true);
    note->setContentsMargins(4, 10, 4, 0);
    list->addWidget(note);
    list->addStretch(1);
    scroll->setWidget(host);
    lay->addWidget(scroll, 1);
    m_altLayout->addWidget(page);
}

void DrawerListPanel::showTrashItemMenu(const QString& itemId, const QPoint& globalPos)
{
    QMenu menu(this);
    menu.setStyleSheet(menuQss());
    const QString key = m_currentKey;
    menu.addAction(tr("Restaurar"), this, [this, key, itemId]() { emit restoreItemRequested(key, itemId); });
    menu.addSeparator();
    menu.addAction(tr("Excluir de vez…"), this, [this, key, itemId]() { emit purgeItemRequested(key, itemId); });
    PanelMotion::animateMenu(&menu);
    menu.exec(globalPos);
}

void DrawerListPanel::showToast(const QString& text, std::function<void()> undo)
{
    if (!m_toast) {
        m_toast = new QWidget(this);
        m_toast->setObjectName(QStringLiteral("drawerToast"));
        m_toast->setAttribute(Qt::WA_StyledBackground, true);
        auto* h = new QHBoxLayout(m_toast);
        h->setContentsMargins(12, 7, 6, 7);
        h->setSpacing(8);
        m_toastText = new QLabel(m_toast);
        m_toastText->setObjectName(QStringLiteral("drawerToastText"));
        m_toastText->setWordWrap(true);
        h->addWidget(m_toastText, 1);
        m_toastUndo = new QPushButton(tr("Desfazer"), m_toast);
        m_toastUndo->setObjectName(QStringLiteral("drawerToastUndo"));
        m_toastUndo->setCursor(Qt::PointingHandCursor);
        connect(m_toastUndo, &QPushButton::clicked, this, [this]() {
            auto fn = std::move(m_toastUndoFn);
            m_toastUndoFn = {};
            m_toast->hide();
            if (fn) fn();
        });
        h->addWidget(m_toastUndo);
        m_toastTimer = new QTimer(this);
        m_toastTimer->setSingleShot(true);
        connect(m_toastTimer, &QTimer::timeout, this, [this]() { m_toast->hide(); m_toastUndoFn = {}; });
    }
    m_toast->setStyleSheet(Theme::qss(QStringLiteral(
        "QWidget#drawerToast { background: %1; border: 1px solid %3; border-radius: 8px; }"
        "QLabel#drawerToastText { color: %2; font-size: 12.5px; }"
        "QPushButton#drawerToastUndo { border: none; background: transparent; color: %3; font-weight: 700;"
        "  font-size: 12.5px; padding: 3px 6px; }"))
        .arg(Theme::panelBackground(), Theme::textBright(), currentDrawerColor()));
    m_toastUndoFn = std::move(undo);
    m_toastText->setText(text);
    m_toastUndo->setVisible(bool(m_toastUndoFn));
    placeToast();
    m_toast->show();
    m_toast->raise();
    m_toastTimer->start(m_toastUndoFn ? 7000 : 2600);
}

void DrawerListPanel::placeToast()
{
    if (!m_toast) return;
    const int w = qMax(120, width() - 24);
    m_toast->setFixedWidth(w);
    m_toast->adjustSize();
    const int bar = m_selBar && !m_selBar->isHidden() ? m_selBar->sizeHint().height() : 0;   // não cobre a faixa da seleção
    m_toast->move(12, height() - m_toast->height() - 12 - bar);
}
