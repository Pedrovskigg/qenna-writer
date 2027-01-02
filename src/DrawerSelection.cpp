// Seleção de vários itens na gaveta (01/01/2027, ideia do Pe): Ctrl + clique marca um a um,
// Shift + clique marca do último até aqui, e a faixa no pé põe tags, move, agrupa ou manda pra
// lixeira todos de uma vez. Vale em todas as formas da gaveta: quem abre item passa por
// activateItem(), e quem aparece na tela se registra em markSelectable() (ou é uma das vistas
// desenhadas, ou a Tabela).
#include "DrawerListPanel.h"

#include "DrawerViews.h"
#include "FlowLayout.h"
#include "GroupBadge.h"
#include "PanelMotion.h"
#include "ProjectModel.h"
#include "SheetDialogs.h"
#include "Theme.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// O realce do item marcado: fica por cima, sem receber o mouse, do tamanho do alvo.
class SelectionMark : public QWidget {
public:
    SelectionMark(QWidget* target, std::function<QList<QRectF>()> rects, const QColor& color, bool checkLeft)
        : QWidget(target), m_rects(std::move(rects)), m_color(color), m_left(checkLeft)
    {
        setObjectName(QStringLiteral("selectionMark"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(target->rect());
        target->installEventFilter(this);
        show();
        raise();
    }

protected:
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (o == parent() && e->type() == QEvent::Resize) setGeometry(parentWidget()->rect());
        return false;
    }
    // rolar a tabela arrasta os filhos dela junto: a marca fica e se redesenha no lugar certo
    void moveEvent(QMoveEvent*) override { if (!pos().isNull()) { move(0, 0); update(); } }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor tint = m_color;
        tint.setAlphaF(0.16f);
        for (const QRectF& r0 : m_rects()) {
            const QRectF r = r0.adjusted(1, 1, -1, -1);
            p.setPen(QPen(m_color, 2));
            p.setBrush(tint);
            p.drawRoundedRect(r, 6, 6);
            if (r.height() < 56) continue;   // linha: a borda basta, e o ✓ cobriria o texto
            const QRectF c(m_left ? r.left() + 6 : r.right() - 24, r.top() + 6, 18, 18);
            p.setPen(Qt::NoPen);
            p.setBrush(m_color);
            p.drawEllipse(c);
            const bool dark = m_color.lightnessF() > 0.6f;
            p.setPen(QPen(dark ? QColor(30, 30, 30) : QColor(Qt::white), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(QPolygonF({ c.topLeft() + QPointF(5, 9.5), c.topLeft() + QPointF(8, 12.5), c.topLeft() + QPointF(13, 6) }));
        }
    }

private:
    std::function<QList<QRectF>()> m_rects;
    QColor m_color;
    bool m_left;
};

bool hasTag(const QStringList& list, const QString& tag) { return list.contains(tag, Qt::CaseInsensitive); }

} // namespace

void DrawerListPanel::markSelectable(QWidget* w, const QString& itemId)
{
    w->setProperty("selId", itemId);
    m_selWidgets << w;
}

void DrawerListPanel::activateItem(const QString& itemId)
{
    if (!selectionClick(itemId)) emit itemActivated(m_currentKey, itemId);
}

// true = o clique era de seleção. Clique comum solta o que estava marcado, como no Explorer.
bool DrawerListPanel::selectionClick(const QString& itemId)
{
    const auto mods = QGuiApplication::keyboardModifiers();
    if (!(mods & (Qt::ControlModifier | Qt::ShiftModifier))) {
        clearSelection();
        return false;
    }
    disarmHover();
    const QStringList shown = shownItemIds();
    const int from = shown.indexOf(m_selAnchor), to = shown.indexOf(itemId);
    if ((mods & Qt::ShiftModifier) && from >= 0 && to >= 0) {
        for (int i = qMin(from, to); i <= qMax(from, to); ++i)
            if (!m_selected.contains(shown.at(i))) m_selected << shown.at(i);
    } else {
        if (!m_selected.removeOne(itemId)) m_selected << itemId;
        m_selAnchor = itemId;
    }
    setFocus();   // Esc e Ctrl+A passam a valer pra seleção
    refreshSelection();
    return true;
}

void DrawerListPanel::clearSelection()
{
    m_selAnchor.clear();
    if (m_selected.isEmpty()) return;
    m_selected.clear();
    refreshSelection();
}

void DrawerListPanel::selectAllShown()
{
    for (const QString& id : shownItemIds())
        if (!m_selected.contains(id)) m_selected << id;
    setFocus();
    refreshSelection();
}

// Os itens à vista na ordem de leitura (de cima pra baixo, da esquerda pra direita).
QStringList DrawerListPanel::shownItemIds() const
{
    QList<QPair<QPoint, QString>> spots;
    for (const auto& w : m_selWidgets)
        if (w) spots.append({ w->mapTo(this, QPoint(0, 0)), w->property("selId").toString() });
    if (m_selView)
        for (const auto& s : m_selView->spots()) spots.append({ s.second.topLeft().toPoint(), s.first });
    if (m_selTable)
        for (int r = 0; r < m_selTable->rowCount(); ++r)
            if (auto* c = m_selTable->item(r, 0)) spots.append({ QPoint(0, r), c->data(Qt::UserRole).toString() });
    std::stable_sort(spots.begin(), spots.end(), [](const auto& a, const auto& b) {
        return a.first.y() != b.first.y() ? a.first.y() < b.first.y() : a.first.x() < b.first.x();
    });
    QStringList out;
    for (const auto& s : spots) if (!out.contains(s.second)) out << s.second;
    return out;
}

// Os marcados, na ordem da gaveta.
QStringList DrawerListPanel::selectedIds() const
{
    QStringList out;
    if (const Drawer* d = m_model ? m_model->findDrawer(m_currentKey) : nullptr)
        for (const DrawerItem& it : d->items) if (m_selected.contains(it.id)) out << it.id;
    return out;
}

// Arrastou um dos marcados: vão todos. Arrastou outro: só ele.
QStringList DrawerListPanel::dragIds(const QString& itemId) const
{
    return m_selected.contains(itemId) ? selectedIds() : QStringList{ itemId };
}

void DrawerListPanel::refreshSelection()
{
    m_selected = m_trashView ? QStringList() : selectedIds();   // quem saiu da gaveta sai da seleção
    const QColor color(currentDrawerColor());

    for (const auto& m : std::as_const(m_selMarks)) if (m) m->deleteLater();
    m_selMarks.clear();
    for (const auto& w : std::as_const(m_selWidgets)) {
        if (!w || !m_selected.contains(w->property("selId").toString())) continue;
        QWidget* t = w;
        m_selMarks << new SelectionMark(t, [t]() { return QList<QRectF>{ QRectF(t->rect()) }; }, color,
                                        t->objectName() == QStringLiteral("elemCard"));
    }
    if (m_selView && !m_selected.isEmpty()) {
        DwBondDragBase* v = m_selView;
        m_selMarks << new SelectionMark(v, [this, v]() {
            QList<QRectF> out;
            for (const auto& s : v->spots()) if (m_selected.contains(s.first)) out << s.second;
            return out;
        }, color, true);
    }
    if (m_selTable && !m_selected.isEmpty()) {
        QTableWidget* t = m_selTable;
        m_selMarks << new SelectionMark(t->viewport(), [this, t]() {
            QList<QRectF> out;
            for (int r = 0; r < t->rowCount(); ++r)
                if (auto* c = t->item(r, 0); c && m_selected.contains(c->data(Qt::UserRole).toString()))
                    out << QRectF(0, t->rowViewportPosition(r), t->viewport()->width(), t->rowHeight(r) - 1);
            return out;
        }, color, true);
    }

    if (m_selected.isEmpty()) {
        if (m_selBar) m_selBar->hide();
    } else {
        if (!m_selBar) buildSelectionBar();
        m_selBar->setStyleSheet(Theme::qss(QStringLiteral(
            "QWidget#drawerSelBar { background: %1; border: 1px solid %2; }"
            "QLabel#drawerSelCount { color: %3; font-size: 12.5px; font-weight: 600; }"
            "QPushButton#drawerSelLink { border: none; background: transparent; color: %4; font-size: 12px; padding: 3px 6px;"
            "  border-radius: @radius-control; }"
            "QPushButton#drawerSelLink:hover { background: %5; color: %3; }"
            "QPushButton#drawerSelAct { border: 1px solid %2; background: transparent; color: %6; font-size: 12px;"
            "  padding: 4px 9px; border-radius: @radius-control; }"
            "QPushButton#drawerSelAct:hover { background: %5; color: %3; border-color: %7; }"
            "QPushButton#drawerSelAct::menu-indicator { width: 0; image: none; }"))
            .arg(Theme::panelBackground(), Theme::panelBorder(), Theme::textBright(), Theme::textMuted(),
                 Theme::hoverOverlay(), Theme::textPrimary(), color.name()));
        m_selCount->setText(m_selected.size() == 1 ? tr("1 selecionado") : tr("%1 selecionados").arg(m_selected.size()));
        m_selBar->show();
    }
    if (m_toast && m_toast->isVisible()) placeToast();
}

void DrawerListPanel::buildSelectionBar()
{
    m_selBar = new QWidget(this);
    m_selBar->setObjectName(QStringLiteral("drawerSelBar"));
    m_selBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* v = new QVBoxLayout(m_selBar);
    v->setContentsMargins(12, 7, 12, 10);
    v->setSpacing(6);
    auto* top = new QHBoxLayout;
    top->setSpacing(4);
    m_selCount = new QLabel(m_selBar);
    m_selCount->setObjectName(QStringLiteral("drawerSelCount"));
    top->addWidget(m_selCount, 1);
    auto link = [this, top](const QString& text, const QString& tip, auto fn) {
        auto* b = new QPushButton(text, m_selBar);
        b->setObjectName(QStringLiteral("drawerSelLink"));
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, fn);
        top->addWidget(b);
    };
    link(tr("Todos"), tr("Selecionar todos os que aparecem (Ctrl+A)"), [this]() { selectAllShown(); });
    link(QStringLiteral("×"), tr("Limpar a seleção (Esc)"), [this]() { clearSelection(); });
    v->addLayout(top);

    auto* acts = new QWidget(m_selBar);
    auto* flow = new FlowLayout(acts, 5);
    auto act = [this, acts, flow](const QString& text, auto fn) {
        auto* b = new QPushButton(text, acts);
        b->setObjectName(QStringLiteral("drawerSelAct"));
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, [b, fn]() { fn(b); });
        flow->addWidget(b);
    };
    auto popup = [this](QPushButton* b, void (DrawerListPanel::*fill)(QMenu*, const QStringList&)) {
        QMenu menu(this);
        menu.setStyleSheet(menuQss());
        (this->*fill)(&menu, selectedIds());
        const QSize s = menu.sizeHint();
        PanelMotion::animateMenu(&menu);
        menu.exec(b->mapToGlobal(QPoint(0, -s.height() - 4)));
    };
    act(tr("Tags"), [this](QPushButton*) { tagItems(selectedIds()); });
    act(tr("Mover"), [popup](QPushButton* b) { popup(b, &DrawerListPanel::fillMoveMenu); });
    act(tr("Grupo"), [popup](QPushButton* b) { popup(b, &DrawerListPanel::fillGroupMenu); });
    act(tr("Lixeira"), [this](QPushButton*) { trashItems(selectedIds()); });
    v->addWidget(acts);
    static_cast<QVBoxLayout*>(layout())->addWidget(m_selBar);
}

void DrawerListPanel::showSelectionMenu(const QPoint& globalPos)
{
    const QStringList ids = selectedIds();
    QMenu menu(this);
    menu.setStyleSheet(menuQss());
    menu.addAction(tr("%1 selecionados").arg(ids.size()))->setEnabled(false);
    menu.addSeparator();
    menu.addAction(tr("Tags…"), this, [this, ids]() { tagItems(ids); });
    fillMoveMenu(menu.addMenu(tr("Mover para")), ids);
    fillGroupMenu(menu.addMenu(tr("Adicionar ao grupo")), ids);
    menu.addSeparator();
    menu.addAction(tr("Mandar pra lixeira"), this, [this, ids]() { trashItems(ids); });
    PanelMotion::animateMenu(&menu);
    menu.exec(globalPos);
}

void DrawerListPanel::fillMoveMenu(QMenu* menu, const QStringList& ids)
{
    const Drawer* drawer = m_model ? m_model->findDrawer(m_currentKey) : nullptr;
    if (!drawer) return;
    auto add = [this, ids](QMenu* to, const QString& label, const QString& key, const QString& folder) {
        connect(to->addAction(label), &QAction::triggered, this, [this, ids, key, folder]() { moveItems(ids, key, folder); });
    };
    const QString here = m_currentKey;
    menu->addSection(drawer->title.isEmpty() ? tr("Esta gaveta") : drawer->title);
    add(menu, tr("Raiz da gaveta"), here, QString());
    for (const auto& f : drawer->folders) add(menu, QStringLiteral("📁 %1").arg(f.title), here, f.id);
    if (ids.size() > 1)
        connect(menu->addAction(tr("Nova pasta…")), &QAction::triggered, this, [this, ids, here]() {
            bool ok = false;
            const QString title = Sheets::askText(this, tr("Nova pasta"), tr("Nome da pasta"), QString(), &ok, tr("Criar")).trimmed();
            if (!ok || title.isEmpty() || !m_model) return;
            Folder f;
            f.id = ProjectModel::uid();
            f.title = title;
            f.parentId = m_currentFolderId;
            if (m_model->addDrawerFolder(here, f)) moveItems(ids, here, f.id);
        });
    bool first = true;
    for (const auto& other : m_model->drawers()) {
        if (other.key == here) continue;
        if (first) menu->addSection(tr("Outras gavetas"));
        first = false;
        const QString title = other.title.isEmpty() ? tr("(sem nome)") : other.title;
        if (other.folders.isEmpty()) { add(menu, title, other.key, QString()); continue; }
        QMenu* sub = menu->addMenu(title);
        add(sub, tr("Raiz da gaveta"), other.key, QString());
        for (const auto& f : other.folders) add(sub, QStringLiteral("📁 %1").arg(f.title), other.key, f.id);
    }
}

void DrawerListPanel::fillGroupMenu(QMenu* menu, const QStringList& ids)
{
    if (!m_model || ids.isEmpty()) return;
    // o grupo que todos têm aparece marcado (e clicar nele tira)
    QString common;
    bool any = false;
    for (int i = 0; i < ids.size(); ++i) {
        const DrawerItem* it = m_model->findDrawerItem(ids.at(i));
        const QString g = it ? it->markerId : QString();
        if (!g.isEmpty()) any = true;
        if (i == 0) common = g;
        else if (common != g) common.clear();
    }
    bool hasGroups = false;
    for (const auto& [gp, depth] : m_model->groupTree()) {   // em ordem de árvore, com recuo
        const Group& g = *gp;
        hasGroups = true;
        auto* a = menu->addAction(QString(std::min(depth, 6) * 3, QLatin1Char(' ')) + g.title);
        a->setCheckable(true);
        a->setChecked(g.id == common);
        QPixmap dot(12, 12);   // o selo do grupo (Lugar cheio, Social em contorno)
        dot.fill(Qt::transparent);
        QPainter p(&dot);
        GroupBadge::draw(p, QPointF(6, 6), 5.5, QColor(g.color), g.social());
        p.end();
        a->setIcon(QIcon(dot));
        const QString gid = g.id == common ? QString() : g.id;
        connect(a, &QAction::triggered, this, [this, ids, gid]() { groupItems(ids, gid); });
    }
    if (hasGroups) menu->addSeparator();
    connect(menu->addAction(tr("Novo grupo...")), &QAction::triggered, this, [this, ids]() { showNewGroupDialog(ids); });
    if (any) connect(menu->addAction(tr("Remover do grupo")), &QAction::triggered, this, [this, ids]() { groupItems(ids, QString()); });
}

// Aviso com Desfazer: o estado de antes de cada item volta inteiro, no mesmo lugar.
void DrawerListPanel::announce(const QString& text, const QList<ProjectModel::ItemPlace>& before)
{
    showToast(text, [this, before]() { if (m_model) m_model->restoreDrawerItemPlaces(before); });
}

void DrawerListPanel::moveItems(const QStringList& ids, const QString& destKey, const QString& folderId)
{
    if (!m_model || ids.isEmpty()) return;
    const auto before = m_model->drawerItemPlaces(ids);
    if (!m_model->moveDrawerItems(ids, destKey, folderId) || ids.size() < 2) return;
    clearSelection();
    const Drawer* d = m_model->findDrawer(destKey);
    QString where = d && !d->title.isEmpty() ? d->title : tr("(sem nome)");
    if (d) for (const auto& f : d->folders) if (f.id == folderId) where = f.title;
    announce(tr("%1 itens movidos pra \"%2\".").arg(ids.size()).arg(where), before);
}

void DrawerListPanel::groupItems(const QStringList& ids, const QString& groupId)
{
    if (!m_model || ids.isEmpty()) return;
    const auto before = m_model->drawerItemPlaces(ids);
    if (!m_model->editDrawerItems(ids, [groupId](DrawerItem& it) { it.markerId = groupId; }) || ids.size() < 2) return;
    announce(groupId.isEmpty() ? tr("%1 itens sem grupo.").arg(ids.size()) : tr("%1 itens no grupo.").arg(ids.size()), before);
}

// A folha mostra as tags que TODOS têm. O que entrar se soma às de cada um; o que sair, sai de
// todos. Tag que só alguns têm fica quieta onde está.
void DrawerListPanel::tagItems(const QStringList& ids)
{
    if (!m_model || ids.isEmpty()) return;
    QStringList common;
    bool first = true;
    for (const QString& id : ids) {
        const DrawerItem* it = m_model->findDrawerItem(id);
        if (!it) continue;
        if (first) common = it->tags;
        else common.erase(std::remove_if(common.begin(), common.end(), [it](const QString& t) { return !hasTag(it->tags, t); }), common.end());
        first = false;
    }
    QStringList tags = common;
    const QString what = ids.size() == 1 ? QString()
        : tr("Aqui estão as tags que os %1 têm em comum. As que você puser se somam às de cada um, e as que tirar saem de todos.").arg(ids.size());
    if (!Sheets::askTags(this, tr("Tags"), what, &tags) || !m_model) return;
    QStringList added, removed;
    for (const QString& t : tags) if (!hasTag(common, t)) added << t;
    for (const QString& t : common) if (!hasTag(tags, t)) removed << t;
    if (added.isEmpty() && removed.isEmpty()) return;
    const auto before = m_model->drawerItemPlaces(ids);
    const bool changed = m_model->editDrawerItems(ids, [&](DrawerItem& it) {
        it.tags.erase(std::remove_if(it.tags.begin(), it.tags.end(), [&](const QString& t) { return hasTag(removed, t); }), it.tags.end());
        for (const QString& t : added) if (!hasTag(it.tags, t)) it.tags << t;
    });
    if (changed) announce(ids.size() == 1 ? tr("Tags atualizadas.") : tr("Tags atualizadas em %1 itens.").arg(ids.size()), before);
}

void DrawerListPanel::trashItems(const QStringList& ids)
{
    if (ids.isEmpty()) return;
    const QString key = m_currentKey;
    clearSelection();
    if (ids.size() == 1) emit deleteItemRequested(key, ids.first());
    else emit deleteItemsRequested(key, ids);
}

bool DrawerListPanel::event(QEvent* e)
{
    // Com itens marcados e o foco na gaveta, Esc e Ctrl+A são da seleção, não do editor.
    if (!m_selected.isEmpty() && (e->type() == QEvent::ShortcutOverride || e->type() == QEvent::KeyPress)) {
        auto* ke = static_cast<QKeyEvent*>(e);
        const bool esc = ke->key() == Qt::Key_Escape, all = ke->matches(QKeySequence::SelectAll);
        if (esc || all) {
            if (e->type() == QEvent::KeyPress) { if (esc) clearSelection(); else selectAllShown(); }
            e->accept();
            return true;
        }
    }
    return QWidget::event(e);
}
