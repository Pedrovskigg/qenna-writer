#include "WorldCatalog.h"
#include "BondTypes.h"

#include "ConstrutorStore.h"
#include "CharacterSheetPanel.h"
#include "ElementCreateDialog.h"
#include "ElementsStore.h"
#include "SystemKit.h"
#include "ProjectModel.h"
#include "TerritorioStore.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <climits>
#include <cmath>
#include <QLocale>

using K = WorldStore::Kind;
using namespace WorldSchema;

namespace {

QString tr(const char* s) { return QCoreApplication::translate("WorldCatalog", s); }

QColor mix(const QColor& a, const QColor& b, qreal t)
{
    return QColor::fromRgbF(a.redF() * (1 - t) + b.redF() * t, a.greenF() * (1 - t) + b.greenF() * t,
                            a.blueF() * (1 - t) + b.blueF() * t);
}

uint hashOf(const QString& s) { return qHash(s, 17u); }

const char* kindSvg(K k)
{
    switch (k) {
    case K::Place:     return R"(<path d="M12 21s-6-5.6-6-11a6 6 0 0 1 12 0c0 5.4-6 11-6 11z"/><circle cx="12" cy="10" r="2.2"/>)";
    case K::Character: return R"(<circle cx="12" cy="8" r="3.6"/><path d="M5 20c.8-4 3.6-6 7-6s6.2 2 7 6"/>)";
    case K::Faction:   return R"(<path d="M6 21V4"/><path d="M6 4h11l-2.5 4L17 12H6"/>)";
    case K::Species:   return R"(<path d="M5 19c0-8 5-13 14-14-1 9-6 14-14 14z"/><path d="M5 19l7-7"/>)";
    case K::Religion:  return R"(<path d="M12 3c3 4 5 6.5 5 10a5 5 0 0 1-10 0c0-2 1-3.5 2-4.5.3 1.6 1.2 2.5 2 2.5 0-3 0-5 1-8z"/>)";
    case K::Item:      return R"(<path d="M7 4h10l3 5-8 11L4 9z"/><path d="M4 9h16"/>)";
    case K::Language:  return R"(<path d="M4 5h16v10H9l-5 4z"/><path d="M8 10h8"/>)";
    case K::Event:     return R"(<rect x="4" y="5" width="16" height="15" rx="2"/><path d="M4 10h16M9 3v4M15 3v4"/>)";
    case K::System:    return R"(<circle cx="6" cy="6" r="2.4"/><circle cx="18" cy="8" r="2.4"/><circle cx="10" cy="18" r="2.4"/><path d="M8.4 6.4l7.2 1.2M7 8.2l2.1 7.5M16.6 10l-5 6"/>)";
    }
    return "";
}

QPixmap renderSvg(const QByteArray& body, const QColor& color, int px, qreal dpr)
{
    const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='"
                           + color.name().toLatin1()
                           + "' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'>" + body + "</svg>";
    QSvgRenderer r(svg);
    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    r.render(&p, QRectF(0, 0, px, px));
    return pm;
}

std::optional<int> yearField(const WorldStore* w, const QString& owner, const char* key)
{
    if (!w) return std::nullopt;
    const QJsonValue v = w->field(owner, QString::fromLatin1(key));
    if (v.isDouble()) return v.toInt();
    return std::nullopt;
}

QString link(const QString& key, const QString& name)
{
    return QStringLiteral("<a href=\"go:%1\">%2</a>").arg(key, name.toHtmlEscaped());
}

QString years(int n)
{
    // literal no translate(): o lupdate não acha o tr() solto deste namespace
    return n == 1 ? QCoreApplication::translate("WorldCatalog", "1 ano")
                  : QCoreApplication::translate("WorldCatalog", "%1 anos").arg(n);
}

} // namespace

// ---------------------------------------------------------------- tipos

QList<K> WorldCatalog::railKinds()
{
    return {K::Place, K::Character, K::Faction, K::Species, K::Religion, K::Item, K::Language, K::System, K::Event};
}

QString WorldCatalog::kindPlural(K k)
{
    switch (k) {
    case K::Place: return tr("Lugares");
    case K::Character: return tr("Personagens");
    case K::Faction: return tr("Facções");
    case K::Species: return tr("Espécies");
    case K::Religion: return tr("Religiões");
    case K::Item: return tr("Itens");
    case K::Language: return tr("Idiomas");
    case K::Event: return tr("Eventos");
    case K::System: return tr("Sistemas");
    }
    return {};
}

QString WorldCatalog::kindSingular(K k)
{
    switch (k) {
    case K::Place: return tr("Lugar");
    case K::Character: return tr("Personagem");
    case K::Faction: return tr("Facção");
    case K::Species: return tr("Espécie");
    case K::Religion: return tr("Religião");
    case K::Item: return tr("Item");
    case K::Language: return tr("Idioma");
    case K::Event: return tr("Evento");
    case K::System: return tr("Sistema");
    }
    return {};
}

QPixmap WorldCatalog::kindIcon(K k, const QColor& color, int px, qreal dpr)
{
    return renderSvg(QByteArray(kindSvg(k)), color, px, dpr);
}

QPixmap WorldCatalog::icon(const QString& name, const QColor& color, int px, qreal dpr)
{
    static const QHash<QString, QByteArray> svgs{
        {"lock", R"(<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>)"},
        {"plus", R"(<path d="M12 5v14M5 12h14"/>)"},
        {"search", R"(<circle cx="11" cy="11" r="6"/><path d="M20 20l-4.5-4.5"/>)"},
        {"x", R"(<path d="M6 6l12 12M18 6L6 18"/>)"},
        {"folder", R"(<path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/>)"},
        {"doc", R"(<path d="M7 3h7l4 4v14H7z"/><path d="M14 3v4h4"/>)"},
        {"docplus", R"(<path d="M7 3h7l4 4v14H7z"/><path d="M14 3v4h4"/><path d="M12.5 11v6M9.5 14h6"/>)"},
        {"folderplus", R"(<path d="M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/><path d="M12 10v6M9 13h6"/>)"},
        {"tree", R"(<path d="M5 5h6M5 12h6M5 19h6M14 5h5M14 12h5M14 19h5"/>)"},
        {"bm", R"(<path d="M7 4h10v16l-5-4-5 4z"/>)"},
        {"cm", R"(<path d="M4 5h16v11H9l-5 4z"/><path d="M8 9h8M8 12h5"/>)"},
        {"mem", R"(<path d="M9 18h6M10 21h4"/><path d="M12 3a6 6 0 0 0-3.5 10.9c.6.5 1 1.2 1 2.1h5c0-.9.4-1.6 1-2.1A6 6 0 0 0 12 3z"/>)"},
        {"list", R"(<path d="M9 6h11M9 12h11M9 18h11"/><circle cx="4.5" cy="6" r="1"/><circle cx="4.5" cy="12" r="1"/><circle cx="4.5" cy="18" r="1"/>)"},
        // Sistemas (04/12): regras numeradas e os ícones das 12 áreas, como no Lab
        {"rules", R"(<path d="M10 6h10M10 12h10M10 18h10"/><path d="M4 5l1.5-1v5M3.8 11.5c.4-.9 2.4-.9 2.4.4 0 1-2.4 1.7-2.4 3h2.6M3.8 17h2.4l-1.3 1.3c1.2 0 1.6.6 1.6 1.2 0 .9-1.6 1.3-2.6.6"/>)"},
        {"c_magic", R"(<path d="M12 3l1.8 5.2L19 10l-5.2 1.8L12 17l-1.8-5.2L5 10l5.2-1.8z"/><path d="M18.5 16.5l.7 2 2 .7-2 .7-.7 2-.7-2-2-.7 2-.7z"/>)"},
        {"c_politics", R"(<path d="M3 20h18M5 20v-8M9.5 20v-8M14.5 20v-8M19 20v-8M3 12h18L12 4z"/>)"},
        {"c_religion", R"(<path d="M12 3v18M6 9h12"/>)"},
        {"c_social", R"(<circle cx="8" cy="8" r="3"/><circle cx="16.5" cy="9" r="2.5"/><path d="M2.5 20c.6-3.6 2.8-5.5 5.5-5.5s4.9 1.9 5.5 5.5M14 15c3.4-.8 6.4.8 7.5 5"/>)"},
        {"c_economy", R"(<ellipse cx="12" cy="6" rx="7" ry="3"/><path d="M5 6v6c0 1.7 3.1 3 7 3s7-1.3 7-3V6M5 12v6c0 1.7 3.1 3 7 3s7-1.3 7-3v-6"/>)"},
        {"c_military", R"(<path d="M12 3l7 3v6c0 4.5-3 7.6-7 9-4-1.4-7-4.5-7-9V6z"/>)"},
        {"c_technology", R"(<circle cx="12" cy="12" r="3"/><path d="M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"/>)"},
        {"c_cosmology", R"svg(<circle cx="12" cy="12" r="4"/><ellipse cx="12" cy="12" rx="10" ry="3.6" transform="rotate(-20 12 12)"/>)svg"},
        {"c_faction", R"(<path d="M6 21V4"/><path d="M6 4h11l-2.5 4L17 12H6"/>)"},
        {"c_lineage", R"(<circle cx="12" cy="5" r="2.2"/><circle cx="6" cy="18" r="2.2"/><circle cx="18" cy="18" r="2.2"/><path d="M12 7.2V12M6 15.8V12h12v3.8"/>)"},
        {"c_mythology", R"(<path d="M4 19V6c2.5-1.5 5.5-1.5 8 0 2.5-1.5 5.5-1.5 8 0v13c-2.5-1.5-5.5-1.5-8 0-2.5-1.5-5.5-1.5-8 0z"/><path d="M12 6v13"/>)"},
        {"c_other", R"(<rect x="4" y="4" width="7" height="7" rx="1.5"/><rect x="13" y="4" width="7" height="7" rx="1.5"/><rect x="4" y="13" width="7" height="7" rx="1.5"/><path d="M16.5 13.5v6M13.5 16.5h6"/>)"},
    };
    return renderSvg(svgs.value(name), color, px, dpr);
}

bool WorldCatalog::canCreate(K k)
{
    // 14/12: o Criador anda sozinho. Personagem e objeto nascem aqui do mesmo
    // jeito que nascem na gaveta; evento abre a janela de novo evento da Timeline.
    return k == K::Place || k == K::System || k == K::Character || k == K::Item || k == K::Event
        || WorldStore::isOwnKind(k);
}

bool WorldCatalog::canRename(K k)
{
    return canCreate(k) && k != K::Event;   // o título do evento é da Timeline
}

// ---------------------------------------------------------------- entradas

QList<WorldCatalog::Entry> WorldCatalog::entries(K kind) const
{
    QList<Entry> out;
    if (WorldStore::isOwnKind(kind)) {
        if (!m.world) return out;
        for (const auto& e : m.world->entities(kind)) {
            Entry en;
            en.kind = kind;
            en.id = e.id;
            en.name = e.name;
            en.subtitle = e.subtitle;
            out.append(en);
        }
        return out;
    }
    if (kind == K::Place) {
        if (!m.places) return out;
        for (const auto& t : m.places->territorios()) {
            Entry en;
            en.kind = kind;
            en.id = t.id;
            en.name = t.name;
            out.append(en);
        }
        return out;
    }
    if (kind == K::Character || kind == K::Item) {
        if (!m.project) return out;
        const QString type = kind == K::Character ? QStringLiteral("character") : QStringLiteral("object");
        for (const auto& d : m.project->drawers()) {
            if (d.drawerElementType != type) continue;
            for (const auto& it : d.items) {
                if (it.isChapter) continue;
                Entry en;
                en.kind = kind;
                en.id = it.id;
                en.name = it.title;
                en.drawerKey = d.key;
                en.drawerTitle = d.title;
                en.subtitle = d.title;
                if (m.elements && !it.elementId.isEmpty())
                    if (const auto* el = m.elements->findElement(it.elementId)) en.gender = el->gender;
                out.append(en);
            }
        }
        return out;
    }
    if (kind == K::System) {
        if (!m.systems) return out;
        for (const auto& sy : m.systems->systems()) {
            Entry en;
            en.kind = kind;
            en.id = sy.id;
            en.name = sy.name;
            const auto& c = SystemKit::category(sy.categoryId);
            const int stop = SystemKit::clampStop(c.id, sy.sliderIndex);
            en.subtitle = c.waypoints.isEmpty() ? c.displayName
                                                : QStringLiteral("%1 · %2").arg(c.displayName, c.waypoints[stop].label);
            out.append(en);
        }
        return out;
    }
    if (kind == K::Event && m.events) {
        for (const auto& ev : m.events()) {
            Entry en;
            en.kind = kind;
            en.id = ev.id;
            en.name = ev.title.isEmpty() ? tr("(evento sem título)") : ev.title;
            out.append(en);
        }
    }
    return out;
}

std::optional<WorldCatalog::Entry> WorldCatalog::entry(K kind, const QString& id) const
{
    if (id.isEmpty()) return std::nullopt;
    if (WorldStore::isOwnKind(kind)) {
        const auto* e = m.world ? m.world->entity(id) : nullptr;
        if (!e || e->kind != kind || e->trashedAt) return std::nullopt;
        Entry en;
        en.kind = kind; en.id = id; en.name = e->name; en.subtitle = e->subtitle;
        return en;
    }
    if (kind == K::Place) {
        const auto* t = m.places ? m.places->territorio(id) : nullptr;
        if (!t) return std::nullopt;
        Entry en;
        en.kind = kind; en.id = id; en.name = t->name;
        return en;
    }
    for (const auto& en : entries(kind)) if (en.id == id) return en;
    return std::nullopt;
}

std::optional<WorldCatalog::Entry> WorldCatalog::entryByKey(const QString& ownerKey) const
{
    K kind;
    QString id;
    if (!WorldStore::splitOwnerKey(ownerKey, &kind, &id)) return std::nullopt;
    return entry(kind, id);
}

QString WorldCatalog::name(K kind, const QString& id) const
{
    const auto e = entry(kind, id);
    return e ? e->name : QStringLiteral("?");
}

QString WorldCatalog::nameByKey(const QString& ownerKey) const
{
    const auto e = entryByKey(ownerKey);
    return e ? e->name : QStringLiteral("?");
}

QString WorldCatalog::create(K kind, const QString& name)
{
    if (WorldStore::isOwnKind(kind)) return m.world ? m.world->addEntity(kind, name) : QString();
    if (kind == K::System && m.systems) return m.systems->addSystem(name, QStringLiteral("other"), SystemKit::middleStop(QStringLiteral("other")));
    if (kind == K::Place && m.places) return m.places->addTerritorio(name);
    if (kind == K::Event && m.createEvent) return m.createEvent(QString());
    if ((kind == K::Character || kind == K::Item) && m.project) {
        // Mesmo caminho do "+" da gaveta: o elemento (pra o texto reconhecer o
        // nome) e o documento na primeira gaveta do tipo. Sem gaveta do tipo,
        // ela nasce agora, igual à dos projetos novos.
        const bool chr = kind == K::Character;
        const QString type = chr ? QStringLiteral("character") : QStringLiteral("object");
        QString drawerKey;
        for (const auto& d : m.project->drawers())
            if (d.drawerElementType == type) { drawerKey = d.key; break; }
        if (drawerKey.isEmpty()) {
            Drawer d;
            d.key = QStringLiteral("drawer_") + ProjectModel::uid();
            d.title = chr ? tr("Personagens") : tr("Objetos");
            d.color = chr ? QStringLiteral("#ff4d4d") : QStringLiteral("#ff9f43");
            d.drawerElementType = type;
            d.drawerElementIcon = chr ? QStringLiteral("user") : QStringLiteral("cube");
            m.project->addDrawer(d);
            drawerKey = d.key;
        }
        QString elementId;
        if (m.elements) {
            Element el;
            el.name = name;
            el.type = type;
            el.icon = chr ? QStringLiteral("user") : QStringLiteral("cube");
            elementId = m.elements->addElement(el);
        }
        DrawerItem it;
        it.id = ProjectModel::uid();
        it.title = name;
        it.elementType = type;
        it.elementId = elementId;
        // ficha ou documento livre: a mesma escolha que vale pra gaveta (Configurações)
        const bool asSheet = chr ? ElementCreateDialog::newCharacterAsSheet() : ElementCreateDialog::newElementAsSheet(type);
        if (asSheet) {
            it.isSheet = true;
            it.sheet = ProjectModel::defaultElementSheet(type);
            it.sheet.layout = CharacterSheetPanel::defaultLayout(type);
        } else {
            it.hasInlineHtml = true;
            it.html = QStringLiteral("<p></p>");
        }
        if (!m.project->addDrawerItem(drawerKey, it)) return {};
        if (m.saveProject) m.saveProject();
        return it.id;
    }
    return {};
}

bool WorldCatalog::trashItem(ProjectModel* project, ElementsStore* elements, const QString& itemId)
{
    if (!project) return false;
    const DrawerItem* it = project->findDrawerItem(itemId);
    if (!it) return false;
    // o elemento sai junto (senão vira fantasma no detector de falas e nas Estatísticas), a menos que
    // outro item da gaveta também use ele
    QJsonObject extra;
    const QString elementId = it->elementId;
    if (elements && !elementId.isEmpty()) {
        bool shared = false;
        for (const auto& d : project->drawers())
            for (const auto& x : d.items) if (x.id != itemId && x.elementId == elementId) shared = true;
        if (const Element* el = elements->findElement(elementId); el && !shared) {
            extra.insert(QStringLiteral("element"), ElementsStore::elementJson(*el));
        }
    }
    if (!project->trashDrawerItem(itemId, extra)) return false;
    if (elements && extra.contains(QStringLiteral("element"))) {
        elements->removeElement(elementId);
        elements->save();
    }
    return true;
}

bool WorldCatalog::restoreItem(ProjectModel* project, ElementsStore* elements, const QString& itemId,
                               const QString& fallbackDrawerKey)
{
    if (!project) return false;
    QJsonObject extra;
    if (!project->restoreDrawerItem(itemId, &extra, fallbackDrawerKey)) return false;
    const QJsonObject el = extra.value(QStringLiteral("element")).toObject();
    if (elements && !el.isEmpty()) {
        const Element e = ElementsStore::elementFromJsonObject(el);
        if (!e.id.isEmpty() && !elements->findElement(e.id)) elements->addElement(e);
        elements->save();
    }
    return true;
}

bool WorldCatalog::trashDrawerEntry(const QString& itemId)
{
    if (!trashItem(m.project, m.elements, itemId)) return false;
    if (m.saveProject) m.saveProject();
    return true;
}

bool WorldCatalog::restoreDrawerEntry(const QString& itemId)
{
    if (!restoreItem(m.project, m.elements, itemId)) return false;
    if (m.saveProject) m.saveProject();
    return true;
}

QString WorldCatalog::nameTaken(K kind, const QString& name, const QString& exceptId) const
{
    const QString n = name.trimmed();
    if (n.isEmpty()) return {};
    for (const auto& e : entries(kind))
        if (e.id != exceptId && e.name.trimmed().compare(n, Qt::CaseInsensitive) == 0) return e.id;
    return {};
}

void WorldCatalog::renameDrawerEntry(const QString& itemId, const QString& name)
{
    if (!m.project) return;
    const DrawerItem* it = m.project->findDrawerItem(itemId);
    if (!it || it->title == name) return;
    const QString oldTitle = it->title;
    const QString elementId = it->elementId;
    m.project->updateDrawerItemMeta(itemId, name, it->role);
    if (m.elements && !elementId.isEmpty())
        if (const Element* el = m.elements->findElement(elementId)) {
            Element copy = *el;
            copy.name = name;
            m.elements->updateElement(copy.id, copy);
        }
    if (m.saveProject) m.saveProject();
    // o mesmo convite da gaveta: trocar o nome antigo no texto do projeto
    if (m.renamed && !elementId.isEmpty() && !oldTitle.isEmpty()) m.renamed(elementId, oldTitle, name);
}

// ---------------------------------------------------------------- cores e imagens

QColor WorldCatalog::colorOf(K kind, const QString& id, int year) const
{
    static const QList<QColor> facPalette{QColor("#6e9bd1"), QColor("#d0665a"), QColor("#d9b25a"),
                                          QColor("#b98fd6"), QColor("#6fb88a"), QColor("#e39a8a")};
    switch (kind) {
    case K::Faction: {
        const auto* e = m.world ? m.world->entity(id) : nullptr;
        if (e && QColor::isValidColorName(e->color)) return QColor(e->color);
        return facPalette.at(int(hashOf(id) % uint(facPalette.size())));
    }
    case K::Character: {
        if (m.world) {
            const QJsonArray facs = m.world->field(WorldStore::ownerKey(kind, id), "factions").toArray();
            if (!facs.isEmpty()) return colorOf(K::Faction, facs.first().toString(), year);
        }
        return QColor("#aca69a");
    }
    case K::Place: {
        if (m.world) {
            const auto c = currentAt(readReign(m.world->field(WorldStore::ownerKey(kind, id), "control")), year);
            if (c) return colorOf(K::Faction, c->id, year);
        }
        return QColor("#aca69a");
    }
    case K::Species: return QColor("#8fbf9f");
    case K::Religion: return QColor("#e3a56b");
    case K::Item: return QColor("#d6c08a");
    case K::Language: return QColor("#8fb3c9");
    case K::Event: return QColor("#c7a3d9");
    case K::System: {
        const auto* sy = m.systems ? m.systems->system(id) : nullptr;
        return SystemKit::color(sy ? sy->categoryId : QString());
    }
    }
    return QColor("#d97757");
}

QImage WorldCatalog::decodeDataUrl(const QString& cacheKey, const QString& dataUrl) const
{
    if (dataUrl.isEmpty()) return {};
    const QString key = cacheKey + QLatin1Char('#') + QString::number(dataUrl.size());
    if (m_imageCache.contains(key)) return m_imageCache.value(key);
    QImage img;
    const int comma = dataUrl.indexOf(QLatin1Char(','));
    if (dataUrl.startsWith(QStringLiteral("data:")) && comma > 0)
        img = QImage::fromData(QByteArray::fromBase64(dataUrl.mid(comma + 1).toLatin1()));
    m_imageCache.insert(key, img);
    return img;
}

QImage WorldCatalog::silhouette(const Entry& e, const QColor& tint) const
{
    const QString g = e.gender.toLower();
    const bool female = g.startsWith(QLatin1Char('f')) || g.contains(QStringLiteral("fem"));
    const int n = int(hashOf(e.id) % 19u) + 1;
    const QString res = QStringLiteral(":/silhouettes/%1%2.png").arg(female ? QStringLiteral("f") : QStringLiteral("m"))
                            .arg(n, 2, 10, QLatin1Char('0'));
    const QString key = res + tint.name();
    if (m_imageCache.contains(key)) return m_imageCache.value(key);
    // Mesma receita do Lab: canal verde = traço, vermelho forte = corpo,
    // vermelho escuro = cabelo. A cor da facção tinge tudo.
    QImage src = QImage(res).convertToFormat(QImage::Format_ARGB32).scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QColor ground(28, 27, 25), light(236, 233, 225);
    const QColor bg = mix(tint, ground, .55), body = mix(tint, light, .62), hair = mix(tint, ground, .2), line = mix(tint, ground, .75);
    QImage out(256, 256, QImage::Format_ARGB32);
    out.fill(bg);
    for (int y = 0; y < src.height() && y < 256; ++y) {
        const QRgb* s = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        QRgb* o = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < src.width() && x < 256; ++x) {
            const int a = qAlpha(s[x]);
            if (a < 8) continue;
            const QColor c = (qGreen(s[x]) > qRed(s[x]) && qGreen(s[x]) > 60) ? line : (qRed(s[x]) > 150 ? body : hair);
            o[x] = mix(QColor(o[x]), c, a / 255.0).rgb();
        }
    }
    m_imageCache.insert(key, out);
    return out;
}

QPixmap WorldCatalog::portrait(const Entry& e, int px, qreal dpr, int year) const
{
    QImage img;
    if (e.kind == K::Character || e.kind == K::Item) {
        if (m.project && m.elements) {
            for (const auto& d : m.project->drawers()) {
                if (d.key != e.drawerKey) continue;
                for (const auto& it : d.items) if (it.id == e.id && !it.elementId.isEmpty())
                    if (const auto* el = m.elements->findElement(it.elementId)) img = decodeDataUrl(el->id, el->image);
            }
        }
        if (img.isNull() && e.kind == K::Character) img = silhouette(e, colorOf(e.kind, e.id, year));
    } else if (e.kind == K::Place && m.places) {
        if (const auto* t = m.places->territorio(e.id)) img = decodeDataUrl(t->id, t->avatarDataUrl);
    } else if (e.kind == K::System) {
        // como no Lab: o ícone da área num quadrado da cor dela (a imagem fica na faixa)
        const auto* sy = m.systems ? m.systems->system(e.id) : nullptr;
        const QString cat = sy ? sy->categoryId : QString();
        QPixmap pm(QSize(px, px) * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(SystemKit::color(cat));
        p.drawRoundedRect(QRectF(0, 0, px, px), px * .22, px * .22);
        const int ip = qMax(10, int(px * .56));
        p.drawPixmap(QPointF((px - ip) / 2.0, (px - ip) / 2.0), SystemKit::icon(cat, QColor(28, 27, 25), ip, dpr));
        return pm;
    } else if (WorldStore::isOwnKind(e.kind) && m.world) {
        const QString path = m.world->entityImagePath(e.id);
        if (!path.isEmpty()) {
            if (!m_imageCache.contains(path)) m_imageCache.insert(path, QImage(path));
            img = m_imageCache.value(path);
        }
    }

    QPixmap pm(QSize(px, px) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    const bool round = e.kind == K::Character;
    if (round) clip.addEllipse(QRectF(0, 0, px, px));
    else clip.addRoundedRect(QRectF(0, 0, px, px), px * .22, px * .22);
    p.setClipPath(clip);
    if (!img.isNull()) {
        const QImage s = img.scaled(QSize(px, px) * dpr, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const QRect src((s.width() - int(px * dpr)) / 2, (s.height() - int(px * dpr)) / 2, int(px * dpr), int(px * dpr));
        p.drawImage(QRectF(0, 0, px, px), s, src);
    } else {
        const QColor c = colorOf(e.kind, e.id, year);
        p.fillRect(QRectF(0, 0, px, px), c);
        QStringList words;
        for (const QString& w : e.name.split(QLatin1Char(' '), Qt::SkipEmptyParts))
            if (!QStringList{"de", "da", "do", "dos", "das", "e"}.contains(w.toLower())) words << w;
        QString ini;
        for (int i = 0; i < words.size() && i < 2; ++i) ini += words[i].left(1).toUpper();
        QFont f(QStringLiteral("Georgia"));
        f.setBold(true);
        f.setPixelSize(qMax(9, int(px * .38)));
        p.setFont(f);
        p.setPen(QColor(28, 27, 25));
        p.drawText(QRectF(0, 0, px, px), Qt::AlignCenter, ini);
    }
    return pm;
}

QImage WorldCatalog::bannerImage(const Entry& e) const
{
    if (e.kind == K::Place && m.places) {
        if (const auto* t = m.places->territorio(e.id)) return decodeDataUrl(t->id, t->avatarDataUrl);
    }
    if (e.kind == K::Character) {
        const QString origin = characterOrigin(e.id);
        if (!origin.isEmpty()) {
            if (const auto* t = m.places ? m.places->territorio(origin) : nullptr) return decodeDataUrl(t->id, t->avatarDataUrl);
        }
    }
    if (e.kind == K::Event) {
        const QString place = eventPlace(e.id);
        if (const auto* t = (m.places && !place.isEmpty()) ? m.places->territorio(place) : nullptr)
            return decodeDataUrl(t->id, t->avatarDataUrl);
    }
    if (WorldStore::isOwnKind(e.kind) && m.world) {
        const QString path = m.world->entityImagePath(e.id);
        if (!path.isEmpty()) return QImage(path);
    }
    if (e.kind == K::System && m.world) {
        const QString path = m.world->ownerImagePath(e.key());
        if (!path.isEmpty()) {
            if (!m_imageCache.contains(path)) m_imageCache.insert(path, QImage(path));
            return m_imageCache.value(path);
        }
    }
    return {};
}

// ---------------------------------------------------------------- valores de fora

QString WorldCatalog::placeProfile(const QString& placeId, const QString& key) const
{
    const auto* t = m.places ? m.places->territorio(placeId) : nullptr;
    return t ? t->profile.value(key) : QString();
}

QString WorldCatalog::characterOrigin(const QString& itemId) const
{
    if (!m.project) return {};
    for (const auto& d : m.project->drawers())
        for (const auto& it : d.items)
            if (it.id == itemId) return it.origemTerritorioId;
    return {};
}

QString WorldCatalog::eventPlace(const QString& eventId) const
{
    if (!m.events) return {};
    for (const auto& ev : m.events()) if (ev.id == eventId) return ev.placeId;
    return {};
}

namespace {
const QStringList& parentTypes() { static const QStringList l{"Pai", "Mãe"}; return l; }
const QStringList& childTypes() { static const QStringList l{"Filho", "Filha"}; return l; }
const QStringList& spouseTypes() { static const QStringList l{"Cônjuge", "Casados", "Casadas"}; return l; }
const QStringList& familyTypes()
{
    static const QStringList l{"Pai", "Mãe", "Filho", "Filha", "Irmão", "Irmã", "Avô", "Avó", "Tio", "Tia",
                               "Primo", "Prima", "Cônjuge", "Divorciados", "Divorciadas", "Casados", "Casadas"};
    return l;
}
}

QList<WorldCatalog::Kin> WorldCatalog::parentLinks() const
{
    QList<Kin> out;
    if (!m.project) return out;
    for (const auto& b : m.project->characterBonds()) {
        const bool pt = parentTypes().contains(b.type), ct = childTypes().contains(b.type);
        if (!pt && !ct) continue;
        Kin k;
        k.bondId = b.id;
        k.fromItem = b.fromItemId;
        QString parent;
        const QString ov = m.world ? m.world->field(WorldStore::ownerKey(K::Character, b.fromItemId), QStringLiteral("_bondDir"))
                                         .toObject().value(b.id).toString() : QString();
        if (ov == b.fromItemId || ov == b.toItemId) {
            parent = ov;
        } else {
            const auto ba = yearField(m.world, WorldStore::ownerKey(K::Character, b.fromItemId), "birth");
            const auto bb = yearField(m.world, WorldStore::ownerKey(K::Character, b.toItemId), "birth");
            if (ba && bb && *ba != *bb) {
                parent = *ba < *bb ? b.fromItemId : b.toItemId;
            } else {
                // "Pai" escrito na ficha de A = B é o pai de A; "Filho" = B é o filho de A.
                parent = pt ? b.toItemId : b.fromItemId;
                k.uncertain = true;
            }
        }
        k.parent = parent;
        k.child = parent == b.fromItemId ? b.toItemId : b.fromItemId;
        out.append(k);
    }
    return out;
}

QStringList WorldCatalog::spousesOf(const QString& itemId) const
{
    QStringList out;
    if (!m.project) return out;
    for (const auto& b : m.project->characterBondsForItem(itemId))
        if (spouseTypes().contains(b.type)) out << (b.fromItemId == itemId ? b.toItemId : b.fromItemId);
    return out;
}

bool WorldCatalog::setParentOf(const QString& bondId, const QString& parentItemId)
{
    if (!m.world || !m.project) return false;
    const CharacterBond* b = m.project->findCharacterBond(bondId);
    if (!b || (parentItemId != b->fromItemId && parentItemId != b->toItemId)) return false;
    const QString owner = WorldStore::ownerKey(K::Character, b->fromItemId);
    QJsonObject dirs = m.world->field(owner, QStringLiteral("_bondDir")).toObject();
    dirs.insert(bondId, parentItemId);
    return m.world->setField(owner, QStringLiteral("_bondDir"), dirs);
}

bool WorldCatalog::flipBond(const QString& bondId)
{
    if (!m.world) return false;
    for (const auto& k : parentLinks()) {
        if (k.bondId != bondId) continue;
        const QString owner = WorldStore::ownerKey(K::Character, k.fromItem);
        QJsonObject dirs = m.world->field(owner, QStringLiteral("_bondDir")).toObject();
        dirs.insert(bondId, k.child);   // quem era filho vira o pai
        return m.world->setField(owner, QStringLiteral("_bondDir"), dirs);
    }
    return false;
}

QList<WorldCatalog::Bond> WorldCatalog::familyBonds(const QString& itemId) const
{
    QList<Bond> out;
    if (!m.project) return out;
    QHash<QString, Kin> kin;
    for (const auto& k : parentLinks()) kin.insert(k.bondId, k);
    for (const auto& b : m.project->characterBondsForItem(itemId)) {
        if (!familyTypes().contains(b.type)) continue;
        Bond out1{b.fromItemId == itemId ? b.toItemId : b.fromItemId, b.type, BondTypes::displayName(b.type), b.id};
        if (kin.contains(b.id)) {
            const Kin& k = kin.value(b.id);
            const bool otherIsParent = k.parent == out1.otherId;
            if (parentTypes().contains(b.type)) out1.role = otherIsParent ? BondTypes::displayName(b.type) : tr("Filho(a)");
            else out1.role = otherIsParent ? tr("Pai/Mãe") : BondTypes::displayName(b.type);
        }
        out.append(out1);
    }
    return out;
}

// ---------------------------------------------------------------- tempo

std::optional<int> WorldCatalog::systemSince(const QString& id) const
{
    return yearField(m.world, WorldStore::ownerKey(K::System, id), "since");
}

std::optional<int> WorldCatalog::systemUntil(const QString& id) const
{
    return yearField(m.world, WorldStore::ownerKey(K::System, id), "until");
}

bool WorldCatalog::systemGone(const QString& id, int year) const
{
    const auto a = systemSince(id), b = systemUntil(id);
    return (a && year < *a) || (b && year >= *b);
}

WorldCatalog::Life WorldCatalog::lifeAt(const QString& itemId, int year) const
{
    const QString owner = WorldStore::ownerKey(K::Character, itemId);
    const auto birth = yearField(m.world, owner, "birth");
    const auto death = yearField(m.world, owner, "death");
    if (!birth && !death) return Life::Unknown;
    if (birth && year < *birth) return Life::Unborn;
    if (death && year > *death) return Life::Dead;
    return Life::Alive;
}

WorldCatalog::Range WorldCatalog::yearRange() const
{
    int lo = INT_MAX, hi = INT_MIN;
    const auto see = [&](const QJsonValue& v) { if (v.isDouble()) { lo = qMin(lo, v.toInt()); hi = qMax(hi, v.toInt()); } };
    if (m.world) {
        for (const QString& owner : m.world->owners()) {
            const QJsonObject f = m.world->fields(owner);
            for (auto it = f.begin(); it != f.end(); ++it) {
                if (it.value().isDouble()) see(it.value());
                else if (it.value().isArray())
                    for (const auto& p : it.value().toArray())
                        if (p.isObject()) { see(p.toObject().value("from")); see(p.toObject().value("to")); }
            }
        }
        for (const auto& r : m.world->relations()) {
            if (r.from) see(*r.from);
            if (r.to) see(*r.to);
        }
    }
    const int ref = m.world ? m.world->world().refYear : 0;
    if (lo == INT_MAX) return {ref - 50, ref + 50};
    lo = qMin(lo, ref);
    hi = qMax(hi, ref);
    // Folga dos dois lados, mas sem esticar a régua por causa de um elfo de 400 anos.
    lo = qMax(lo - 10, ref - 400);
    hi = hi + 10;
    if (hi - lo < 40) { lo -= (40 - (hi - lo)) / 2; hi = lo + 40; }
    return {lo, hi};
}

int WorldCatalog::defaultYear() const
{
    return m.world ? m.world->world().refYear : 0;
}

QString WorldCatalog::statusHtml(const Entry& e, int year) const
{
    const QString owner = e.key();
    const WorldStore* w = m.world;
    if (e.kind == K::Character) {
        const auto birth = yearField(w, owner, "birth");
        const auto death = yearField(w, owner, "death");
        switch (lifeAt(e.id, year)) {
        case Life::Unborn: return tr("Em %1 ainda não nasceu. Nasce em %2.").arg(year).arg(*birth);
        case Life::Dead:
            return birth ? tr("Morreu em %1, aos %2 anos.").arg(*death).arg(*death - *birth) : tr("Morreu em %1.").arg(*death);
        case Life::Alive:
            return birth ? tr("Em %1: vive, %2.").arg(year).arg(years(year - *birth)) : tr("Em %1: vive.").arg(year);
        case Life::Unknown: return {};
        }
    }
    if (!w) return {};
    if (e.kind == K::Place) {
        QStringList parts;
        if (const auto g = currentAt(readReign(w->field(owner, "rulers")), year))
            parts << tr("governado por %1").arg(link(WorldStore::ownerKey(K::Character, g->id), name(K::Character, g->id)));
        if (const auto c = currentAt(readReign(w->field(owner, "control")), year))
            parts << tr("sob %1").arg(link(WorldStore::ownerKey(K::Faction, c->id), name(K::Faction, c->id)));
        return parts.isEmpty() ? QString() : tr("Em %1: %2.").arg(year).arg(parts.join(QStringLiteral(", ")));
    }
    if (e.kind == K::Faction) {
        QString s;
        if (const auto l = currentAt(readReign(w->field(owner, "leaders")), year))
            s = tr("Em %1: liderada por %2").arg(year).arg(link(WorldStore::ownerKey(K::Character, l->id), name(K::Character, l->id)));
        QStringList wars;
        for (const auto& r : w->relationsOf(e.id))
            if (r.kind == QStringLiteral("war") && activeAt(r.from, r.to, year)) {
                const QString other = r.a == e.id ? r.b : r.a;
                wars << link(WorldStore::ownerKey(K::Faction, other), name(K::Faction, other));
            }
        if (!wars.isEmpty()) s += (s.isEmpty() ? tr("Em %1: em guerra com %2").arg(year) : tr(", em guerra com %1")).arg(wars.join(tr(" e ")));
        return s.isEmpty() ? QString() : s + QLatin1Char('.');
    }
    if (e.kind == K::Item) {
        const auto made = yearField(w, owner, "created");
        if (made && year < *made) return tr("Em %1 ainda não existe.").arg(year);
        if (const auto h = currentAt(readReign(w->field(owner, "holders")), year))
            return tr("Em %1: com %2.").arg(year).arg(link(WorldStore::ownerKey(K::Character, h->id), name(K::Character, h->id)));
        return {};
    }
    if (e.kind == K::System) {
        const auto since = yearField(w, owner, "since");
        const auto until = yearField(w, owner, "until");
        if (since && year < *since) return tr("Em %1 ainda não existe. Surge em %2.").arg(year).arg(*since);
        if (until && year >= *until) return tr("Deixou de valer em %1.").arg(*until);
        QStringList where;
        if (const auto* sy = m.systems ? m.systems->system(e.id) : nullptr)
            for (const QString& pid : sy->territoryIds)
                if (entry(K::Place, pid)) where << link(WorldStore::ownerKey(K::Place, pid), name(K::Place, pid));
        QStringList users;
        for (const auto& v : w->field(owner, "users").toArray()) {
            const QString pid = v.toString();
            if (!entry(K::Character, pid)) continue;
            const Life l = lifeAt(pid, year);
            if (l == Life::Alive || l == Life::Unknown) users << link(WorldStore::ownerKey(K::Character, pid), name(K::Character, pid));
        }
        QString s = where.isEmpty() ? tr("Em %1: vale no mundo todo").arg(year)
                                    : tr("Em %1: vale em %2").arg(year).arg(where.join(tr(" e ")));
        if (since) s += tr(" há %1").arg(years(year - *since));
        if (!users.isEmpty())
            s += (users.size() == 1 ? tr(". Uma pessoa usa hoje: %1") : tr(". %1 pessoas usam hoje: %2").arg(users.size()))
                     .arg(users.join(QStringLiteral(", ")));
        return s + QLatin1Char('.');
    }
    if (e.kind == K::Event) {
        const auto a = yearField(w, owner, "year");
        if (!a) return {};
        const auto b = yearField(w, owner, "endYear");
        if (year < *a) return tr("Daqui a %1.").arg(years(*a - year));
        if (b && year <= *b) return tr("Em curso em %1 (%2º ano).").arg(year).arg(year - *a + 1);
        if (year == *a) return tr("Acontece neste ano.");
        return tr("Há %1.").arg(years(year - (b ? *b : *a)));
    }
    return {};
}

// ---------------------------------------------------------------- ligações que o mundo fez sozinho

QList<WorldCatalog::Back> WorldCatalog::backlinks(const QString& ownerKey) const
{
    QList<Back> out;
    if (m.world) {
        const auto idx = reverseIndex(*m.world);
        for (const auto& r : idx.value(ownerKey)) {
            if (!entryByKey(r.sourceOwner)) continue;   // dono apagado ou na lixeira
            Back b;
            b.label = r.label;
            b.ownerKey = r.sourceOwner;
            b.from = r.from;
            b.to = r.to;
            b.hasPeriod = r.hasPeriod;
            b.secret = r.secret;
            out.append(b);
        }
    }
    K kind;
    QString id;
    if (!WorldStore::splitOwnerKey(ownerKey, &kind, &id)) return out;
    // Donos de fora: origem do personagem (gaveta) e local do evento (Timeline).
    if (kind == K::Place) {
        for (const auto& c : entries(K::Character))
            if (characterOrigin(c.id) == id) out.append({tr("Terra natal de"), c.key(), {}, {}, false, false});
        if (m.events)
            for (const auto& ev : m.events())
                if (ev.placeId == id) out.append({tr("Palco de"), WorldStore::ownerKey(K::Event, ev.id), {}, {}, false, false});
        if (m.systems)
            for (const auto& sy : m.systems->systems())
                if (sy.territoryIds.contains(id)) out.append({tr("Sistemas que valem aqui"), WorldStore::ownerKey(K::System, sy.id), {}, {}, false, false});
    }
    return out;
}

// ---------------------------------------------------------------- cronologia

QList<WorldCatalog::ChronItem> WorldCatalog::chronology(const Entry& e) const
{
    QList<ChronItem> out;
    const WorldStore* w = m.world;
    if (!w) return out;
    const auto add = [&](std::optional<int> y, const QString& html, const QString& tag = QString(), int order = -1, bool secret = false) {
        if (!y) return;
        ChronItem it;
        it.year = *y;
        it.html = html;
        it.tag = tag;
        it.order = order >= 0 ? order : (tag == tr("família") ? 0 : tag.isEmpty() ? 2 : 1);
        it.secret = secret;
        out.append(it);
    };
    const QString me = e.key();
    const auto L = [this](K k, const QString& id) { return link(WorldStore::ownerKey(k, id), name(k, id)); };
    const auto eventYears = [&](const Entry& ev, std::optional<int>* a, std::optional<int>* b) {
        *a = yearField(w, ev.key(), "year");
        *b = yearField(w, ev.key(), "endYear");
    };

    if (e.kind == K::Character) {
        const QString origin = characterOrigin(e.id);
        add(yearField(w, me, "birth"), origin.isEmpty() || !entry(K::Place, origin) ? tr("Nasce") : tr("Nasce em %1").arg(L(K::Place, origin)));
        static const QHash<QString, const char*> verbs{{"rulers", QT_TRANSLATE_NOOP("WorldCatalog", "Passa a governar %1")},
                                                       {"leaders", QT_TRANSLATE_NOOP("WorldCatalog", "Passa a liderar %1")},
                                                       {"holders", QT_TRANSLATE_NOOP("WorldCatalog", "Fica com %1")}};
        for (const QString& owner : w->owners()) {
            K ok; QString oid;
            if (!WorldStore::splitOwnerKey(owner, &ok, &oid) || !entry(ok, oid)) continue;
            for (auto it = verbs.cbegin(); it != verbs.cend(); ++it)
                for (const auto& p : readReign(w->field(owner, it.key())))
                    if (p.id == e.id) add(p.from, tr(it.value()).arg(L(ok, oid)), QString(), 2, w->isSecret(owner, it.key()));
        }
        for (const auto& k : parentLinks()) {
            if (k.child == e.id) add(yearField(w, WorldStore::ownerKey(K::Character, k.parent), "death"), tr("Morte de %1").arg(L(K::Character, k.parent)), tr("família"));
            if (k.parent == e.id) add(yearField(w, WorldStore::ownerKey(K::Character, k.child), "birth"), tr("Nascimento de %1").arg(L(K::Character, k.child)), tr("família"));
        }
        const auto myDeath = yearField(w, me, "death");
        for (const auto& s : spousesOf(e.id)) {
            const auto d = yearField(w, WorldStore::ownerKey(K::Character, s), "death");
            if (d && (!myDeath || *d <= *myDeath)) add(d, tr("Morte de %1").arg(L(K::Character, s)), tr("família"));
        }
        for (const auto& ev : entries(K::Event)) {
            const QJsonArray parts = w->field(ev.key(), "participants").toArray();
            bool in = false;
            for (const auto& p : parts) if (p.toString() == e.id) in = true;
            if (!in) continue;
            std::optional<int> a, b;
            eventYears(ev, &a, &b);
            if (parts.size() == 1 && a && myDeath && *a == *myDeath) continue;   // "Morte de X" já é o "Morre"
            add(a, L(K::Event, ev.id) + (b ? QStringLiteral(" <span style='opacity:.6'>%1</span>").arg(tr("até %1").arg(*b)) : QString()), tr("evento"));
        }
        add(myDeath, tr("Morre"), QString(), 3);
    } else if (e.kind == K::Place) {
        for (const auto& p : readReign(w->field(me, "rulers"))) add(p.from, tr("%1 passa a governar").arg(L(K::Character, p.id)), QString(), 2, w->isSecret(me, "rulers"));
        const auto ctrl = readReign(w->field(me, "control"));
        for (int i = 1; i < ctrl.size(); ++i) add(ctrl[i].from, tr("Passa ao controle de %1").arg(L(K::Faction, ctrl[i].id)), QString(), 2, w->isSecret(me, "control"));
        QStringList inside{e.id};
        for (const auto& pl : entries(K::Place)) if (w->field(pl.key(), "parent").toString() == e.id) inside << pl.id;
        for (const auto& ev : entries(K::Event)) {
            const QString where = eventPlace(ev.id);
            if (!inside.contains(where)) continue;
            std::optional<int> a, b;
            eventYears(ev, &a, &b);
            add(a, L(K::Event, ev.id) + (where != e.id ? QStringLiteral(" <span style='opacity:.6'>%1</span>").arg(tr("em %1").arg(name(K::Place, where).toHtmlEscaped())) : QString()), tr("evento"));
        }
    } else if (e.kind == K::Faction) {
        for (const auto& p : readReign(w->field(me, "leaders"))) add(p.from, tr("%1 passa a liderar").arg(L(K::Character, p.id)), QString(), 2, w->isSecret(me, "leaders"));
        for (const auto& r : w->relationsOf(e.id)) {
            const QString other = r.a == e.id ? r.b : r.a;
            if (!entry(K::Faction, other)) continue;
            add(r.from, tr("%1 com %2").arg(relationLabel(r.kind), L(K::Faction, other)) + (r.name.isEmpty() ? QString() : QStringLiteral(": ") + r.name.toHtmlEscaped()), tr("diplomacia"));
            if (r.to) {
                bool continues = false;
                for (const auto& x : w->relationsOf(e.id))
                    if (x.id != r.id && x.from == r.to && ((x.a == r.a && x.b == r.b) || (x.a == r.b && x.b == r.a))) continues = true;
                if (!continues) add(r.to, tr("Fim: %1 com %2").arg(relationLabel(r.kind).toLower(), L(K::Faction, other)), tr("diplomacia"));
            }
        }
        for (const auto& ev : entries(K::Event)) {
            for (const auto& s : w->field(ev.key(), "sides").toArray())
                if (s.toString() == e.id) { std::optional<int> a, b; eventYears(ev, &a, &b); add(a, L(K::Event, ev.id), tr("evento")); }
        }
    } else if (e.kind == K::System) {
        add(yearField(w, me, "since"), tr("Surge"));
        add(yearField(w, me, "until"), tr("Deixa de valer"), QString(), 3);
    } else if (e.kind == K::Item) {
        add(yearField(w, me, "created"), tr("É criado"));
        for (const auto& p : readReign(w->field(me, "holders"))) add(p.from, tr("Passa para %1").arg(L(K::Character, p.id)), QString(), 2, w->isSecret(me, "holders"));
    }
    std::stable_sort(out.begin(), out.end(), [](const ChronItem& a, const ChronItem& b) {
        return a.year != b.year ? a.year < b.year : a.order < b.order;
    });
    return out;
}

QString WorldCatalog::relationLabel(const QString& kind)
{
    if (kind == QStringLiteral("war")) return tr("Guerra");
    if (kind == QStringLiteral("alliance")) return tr("Aliança");
    if (kind == QStringLiteral("vassal")) return tr("Vassalagem");
    if (kind == QStringLiteral("trade")) return tr("Comércio");
    if (kind == QStringLiteral("hostility")) return tr("Hostilidade");
    if (kind == QStringLiteral("truce")) return tr("Trégua");
    return kind;
}

// ---------------------------------------------------------------- população

namespace {
double hashUnit(const QString& s)
{
    uint h = 2166136261u;
    for (QChar ch : s) h = (h ^ ch.unicode()) * 16777619u;
    return h / 4294967296.0;
}
double popFactor(const QString& id, int y, int ref)
{
    const double h1 = hashUnit(id) * 6.283, h2 = hashUnit(id + QLatin1Char('~')) * 6.283, g = .0008 + hashUnit(id + QLatin1Char('g')) * .0016;
    const auto raw = [&](int yy) { return 1 + .024 * std::sin(yy * .23 + h1) + .013 * std::sin(yy * .61 + h2) + g * (yy - ref); };
    return raw(y) / raw(ref);
}
qint64 roundPop(double v)
{
    if (v >= 100000) return qRound64(v / 100) * 100;
    if (v >= 10000) return qRound64(v / 10) * 10;
    return qRound64(v);
}
}

std::optional<qint64> WorldCatalog::basePopulation(const QString& placeId) const
{
    QString digits;
    for (QChar ch : placeProfile(placeId, QStringLiteral("population"))) if (ch.isDigit()) digits += ch;
    if (digits.isEmpty() || digits.size() > 15) return std::nullopt;
    return digits.toLongLong();
}

bool WorldCatalog::setBasePopulation(const QString& placeId, std::optional<qint64> value)
{
    if (!m.places) return false;
    return m.places->setProfileValue(placeId, QStringLiteral("population"), value ? QString::number(*value) : QString());
}

QStringList WorldCatalog::childPlaces(const QString& parentId) const
{
    QStringList out;
    for (const auto& p : entries(K::Place)) {
        const QString parent = m.world ? m.world->field(p.key(), "parent").toString() : QString();
        const bool top = parent.isEmpty() || !entry(K::Place, parent);
        if (parentId.isEmpty() ? top : parent == parentId) out << p.id;
    }
    return out;
}

std::optional<qint64> WorldCatalog::populationAt(const QString& placeId, int year) const
{
    const auto base = basePopulation(placeId);
    if (!base) return std::nullopt;
    const int ref = defaultYear();
    // Guerra longa morde 12%% onde acontece (3%% no território de cima) e passa em uns 12 anos.
    const auto dip = [&](int y) {
        double d = 0;
        if (!m.world) return d;
        for (const auto& ev : entries(K::Event)) {
            const auto a = yearField(m.world, ev.key(), "year"), b = yearField(m.world, ev.key(), "endYear");
            if (!a || !b) continue;
            const QString where = eventPlace(ev.id);
            const double depth = where == placeId ? .12 : (m.world->field(WorldStore::ownerKey(K::Place, where), "parent").toString() == placeId ? .03 : 0);
            if (depth <= 0) continue;
            double k = 0;
            if (y >= *a && y <= *b) k = double(y - *a) / qMax(1, *b - *a);
            else if (y > *b) k = qMax(0.0, 1 - (y - *b) / 12.0);
            d += depth * k;
        }
        return qMin(d, .5);
    };
    return roundPop(*base * popFactor(placeId, year, ref) * (1 - dip(year)) / (1 - dip(ref)));
}

std::optional<qint64> WorldCatalog::worldPopulationAt(int year) const
{
    if (!m.world || !m.world->world().population) return std::nullopt;
    return roundPop(*m.world->world().population * popFactor(QStringLiteral("mundo:") + m.world->world().name, year, defaultYear()));
}

// ---------------------------------------------------------------- coerência

QList<WorldCatalog::Alert> WorldCatalog::alerts() const
{
    QList<Alert> out;
    const WorldStore* w = m.world;
    if (!w) return out;
    const auto put = [&](const QString& kind, const QString& title, const QString& detail, const QStringList& keys) {
        Alert a;
        a.kind = kind;
        a.title = title;
        a.detail = detail;
        a.keys = keys;
        a.id = QString::number(qHash(title + QLatin1Char('|') + detail), 16);
        out.append(a);
    };
    const auto birth = [&](const QString& id) { return yearField(w, WorldStore::ownerKey(K::Character, id), "birth"); };
    const auto death = [&](const QString& id) { return yearField(w, WorldStore::ownerKey(K::Character, id), "death"); };

    // reinado, liderança ou posse fora da vida da pessoa
    for (const QString& owner : w->owners()) {
        K ok; QString oid;
        if (!WorldStore::splitOwnerKey(owner, &ok, &oid) || !entry(ok, oid)) continue;
        for (const auto& sec : sections(ok))
            for (const auto& def : sec.fields) {
                if (def.type != FieldType::Reign || def.target != K::Character) continue;
                for (const auto& p : readReign(w->field(owner, def.key))) {
                    if (!entry(K::Character, p.id)) continue;
                    const QString who = name(K::Character, p.id), where = name(ok, oid), what = label(def.label);
                    const auto b = birth(p.id), d = death(p.id);
                    if (b && p.from && *p.from < *b)
                        put(tr("Ficha"), tr("%1 em “%2” antes de nascer").arg(who, what),
                            tr("%1: a partir de %2, mas %3 nasce em %4.").arg(where).arg(*p.from).arg(who).arg(*b),
                            {WorldStore::ownerKey(K::Character, p.id), owner});
                    if (d && (!p.to || *p.to > *d + 1))
                        put(tr("Ficha"), tr("%1 continua em “%2” depois de morrer").arg(who, what),
                            tr("%1: %2 até %3, mas %4 morreu em %5.").arg(where, p.from ? QString::number(*p.from) : QStringLiteral("?"),
                                                                            p.to ? QString::number(*p.to) : tr("hoje"), who).arg(*d),
                            {WorldStore::ownerKey(K::Character, p.id), owner});
                }
            }
    }
    // família (só os vínculos com direção certa: palpite não vira acusação)
    for (const auto& k : parentLinks()) {
        if (k.uncertain || !entry(K::Character, k.parent) || !entry(K::Character, k.child)) continue;
        const auto pb = birth(k.parent), cb = birth(k.child), pd = death(k.parent);
        const QString par = name(K::Character, k.parent), kid = name(K::Character, k.child);
        const QStringList keys{WorldStore::ownerKey(K::Character, k.child), WorldStore::ownerKey(K::Character, k.parent)};
        if (pb && cb && *cb - *pb < 13)
            put(tr("Família"), tr("%1 jovem demais").arg(par), tr("%1 teria %2 anos quando %3 nasceu (%4).").arg(par).arg(*cb - *pb).arg(kid).arg(*cb), keys);
        if (pd && cb && *cb > *pd + 1)
            put(tr("Família"), tr("%1 nasce depois da morte de %2").arg(kid, par), tr("%1 nasce em %2; %3 morreu em %4.").arg(kid).arg(*cb).arg(par).arg(*pd), keys);
    }
    // população: os de dentro não podem passar do total (somar menos pode: é o povo de fora das cidades)
    const auto fmt = [](qint64 n) { return QLocale().toString(n); };
    for (const auto& pl : entries(K::Place)) {
        const auto total = basePopulation(pl.id);
        if (!total) continue;
        qint64 sum = 0;
        QStringList keys{pl.key()};
        for (const auto& kid : childPlaces(pl.id)) if (const auto v = basePopulation(kid)) { sum += *v; keys << WorldStore::ownerKey(K::Place, kid); }
        if (sum > *total)
            put(tr("População"), tr("A população de %1 não fecha").arg(pl.name),
                tr("Os lugares dentro de %1 somam %2, mas %1 tem %3. Sobram %4 pessoas.").arg(pl.name, fmt(sum), fmt(*total), fmt(sum - *total)), keys.mid(0, 3));
    }
    if (w->world().population) {
        qint64 sum = 0;
        QStringList keys;
        for (const auto& top : childPlaces(QString())) if (const auto v = basePopulation(top)) { sum += *v; keys << WorldStore::ownerKey(K::Place, top); }
        if (sum > *w->world().population && !keys.isEmpty())
            put(tr("População"), tr("A população do mundo não fecha"),
                tr("Os territórios somam %1, mas o mundo tem %2. Sobram %3 pessoas.").arg(fmt(sum), fmt(*w->world().population), fmt(sum - *w->world().population)), keys.mid(0, 3));
    }
    // participante de evento que não existia ou já tinha morrido
    for (const auto& ev : entries(K::Event)) {
        const auto a = yearField(w, ev.key(), "year");
        if (!a) continue;
        const auto b = yearField(w, ev.key(), "endYear").value_or(*a);
        for (const auto& pv : w->field(ev.key(), "participants").toArray()) {
            const QString pid = pv.toString();
            if (!entry(K::Character, pid)) continue;
            const QString who = name(K::Character, pid);
            const auto d = death(pid), bb = birth(pid);
            if (d && *d < *a) put(tr("Evento"), tr("%1 em “%2”").arg(who, ev.name), tr("O evento é de %1, mas %2 morreu em %3.").arg(*a).arg(who).arg(*d), {WorldStore::ownerKey(K::Character, pid), ev.key()});
            if (bb && *bb > b) put(tr("Evento"), tr("%1 em “%2”").arg(who, ev.name), tr("O evento é de %1, mas %2 só nasce em %3.").arg(*a).arg(who).arg(*bb), {WorldStore::ownerKey(K::Character, pid), ev.key()});
        }
    }

    // sistemas: quem usa sendo de povo que não pode, ou fora do tempo do sistema
    for (const auto& sy : entries(K::System)) {
        const QString owner = sy.key();
        const auto since = yearField(w, owner, "since"), until = yearField(w, owner, "until");
        QStringList may, mayNames;
        for (const auto& v : w->field(owner, "may").toArray())
            if (entry(K::Species, v.toString())) { may << v.toString(); mayNames << name(K::Species, v.toString()); }
        for (const auto& v : w->field(owner, "users").toArray()) {
            const QString pid = v.toString();
            if (!entry(K::Character, pid)) continue;
            const QString who = name(K::Character, pid);
            const QStringList keys{WorldStore::ownerKey(K::Character, pid), owner};
            const QString sp = w->field(WorldStore::ownerKey(K::Character, pid), "species").toString();
            if (!may.isEmpty() && !sp.isEmpty() && entry(K::Species, sp) && !may.contains(sp))
                put(tr("Sistema"), tr("%1 em “%2”").arg(who, sy.name),
                    tr("%1 é de %2, mas só %3 podem usar %4.").arg(who, name(K::Species, sp), mayNames.join(tr(" e ")), sy.name), keys);
            const auto d = death(pid), b = birth(pid);
            if (since && d && *d < *since)
                put(tr("Sistema"), tr("%1 em “%2”").arg(who, sy.name), tr("%1 só surge em %2, e %3 morreu em %4.").arg(sy.name).arg(*since).arg(who).arg(*d), keys);
            if (until && b && *b > *until)
                put(tr("Sistema"), tr("%1 em “%2”").arg(who, sy.name), tr("%1 deixa de valer em %2, e %3 só nasce em %4.").arg(sy.name).arg(*until).arg(who).arg(*b), keys);
        }
        if (since && until && *until < *since)
            put(tr("Sistema"), tr("“%1” acaba antes de começar").arg(sy.name), tr("Surge em %1 e deixa de valer em %2.").arg(*since).arg(*until), {owner});
    }

    // personagem presente num capítulo que se passa fora da vida dele
    if (m.presence && m.project) {
        QHash<QString, std::pair<int, QString>> chYear;   // id do capítulo → (ano, título)
        for (const Chapter& ch : m.project->chapters()) {
            std::optional<int> y = markerYear(ch.timeMarker);
            if (!y) for (const Scene& sc : ch.scenes) if ((y = markerYear(sc.timeMarker))) break;
            if (y) chYear.insert(ch.id, {*y, ch.title.isEmpty() ? tr("Capítulo %1").arg(ch.order + 1) : ch.title});
        }
        if (!chYear.isEmpty()) {
            QList<std::pair<QString, QString>> people;   // (id, nome)
            for (const auto& e : entries(K::Character))
                if (birth(e.id) || death(e.id)) people.append({e.id, e.name.trimmed()});
            QStringList names;
            for (const auto& p : people) if (!p.second.isEmpty()) names << p.second;
            names.sort();
            if (names != m_presenceNames || !m_presenceAge.isValid() || m_presenceAge.elapsed() > 4000) {
                m_presenceCache.clear();
                m_presenceNames = names;
                m_presenceAge.start();
                if (!names.isEmpty()) {
                    QHash<QString, CharPresenceResult> res;
                    int scenes = 0, chapters = 0;
                    m.presence(names, &res, &scenes, &chapters);
                    for (auto it = res.cbegin(); it != res.cend(); ++it) {
                        QStringList ids;
                        for (const auto& c : it->chapters) ids << c.id;
                        m_presenceCache.insert(it.key(), ids);
                    }
                }
            }
            for (const auto& p : people) {
                const auto d = death(p.first), bb = birth(p.first);
                for (const QString& cid : m_presenceCache.value(p.second.toLower())) {
                    const auto it = chYear.constFind(cid);
                    if (it == chYear.cend()) continue;
                    const int y = it->first;
                    const QStringList keys{WorldStore::ownerKey(K::Character, p.first)};
                    if (d && y > *d)
                        put(tr("Manuscrito"), tr("%1 em “%2”").arg(p.second, it->second),
                            tr("O capítulo se passa em %1, mas %2 morreu em %3. Se é lembrança ou flashback, pode ignorar.").arg(y).arg(p.second).arg(*d), keys);
                    else if (bb && y < *bb)
                        put(tr("Manuscrito"), tr("%1 em “%2”").arg(p.second, it->second),
                            tr("O capítulo se passa em %1, mas %2 só nasce em %3.").arg(y).arg(p.second).arg(*bb), keys);
                }
            }
        }
    }
    return out;
}

std::optional<int> WorldCatalog::markerYear(const QString& marker) const
{
    const QString t = marker.trimmed();
    if (t.isEmpty()) return std::nullopt;
    static const QRegularExpression word(QStringLiteral("(?<![\\p{L}])(?:ano|year|año|anno|année|an)\\s+(-?\\d{1,6})"),
                                         QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression date(QStringLiteral("^\\d{1,2}[/.-]\\d{1,2}[/.-](-?\\d{1,6})$"));
    static const QRegularExpression bare(QStringLiteral("^(-?\\d{1,6})$"));
    for (const auto* rx : {&word, &date, &bare}) {
        const auto mm = rx->match(t);
        if (mm.hasMatch()) return mm.captured(1).toInt();
    }
    if (m.world)
        for (const auto& era : m.world->world().calendar.eras) {
            if (era.abbr.trimmed().isEmpty()) continue;
            const QRegularExpression rx(QStringLiteral("(-?\\d{1,6})\\s*%1(?![\\p{L}])").arg(QRegularExpression::escape(era.abbr.trimmed())),
                                        QRegularExpression::UseUnicodePropertiesOption);
            const auto mm = rx.match(t);
            if (mm.hasMatch()) return mm.captured(1).toInt();
        }
    return std::nullopt;
}

bool WorldCatalog::isIgnored(const Alert& a) const
{
    if (!m.world || a.keys.isEmpty()) return false;
    for (const auto& v : m.world->field(a.keys.first(), "_ignoredAlerts").toArray()) if (v.toString() == a.id) return true;
    return false;
}

void WorldCatalog::setIgnored(const Alert& a, bool ignored)
{
    if (!m.world || a.keys.isEmpty()) return;
    QJsonArray list = m.world->field(a.keys.first(), "_ignoredAlerts").toArray();
    for (int i = list.size() - 1; i >= 0; --i) if (list[i].toString() == a.id) list.removeAt(i);
    if (ignored) list.append(a.id);
    m.world->setField(a.keys.first(), "_ignoredAlerts", list);
}

void WorldCatalog::clearIgnored()
{
    if (!m.world) return;
    for (const QString& owner : m.world->owners())
        if (m.world->fields(owner).contains("_ignoredAlerts")) m.world->setField(owner, "_ignoredAlerts", QJsonValue());
}

// ---------------------------------------------------------------- calendário do mundo

WorldStore::Calendar WorldCatalog::calendarPreset(const QString& id)
{
    WorldStore::Calendar c;
    if (id == QStringLiteral("real")) {
        const QList<QPair<const char*, int>> months{{QT_TRANSLATE_NOOP("WorldCatalog", "Janeiro"), 31}, {QT_TRANSLATE_NOOP("WorldCatalog", "Fevereiro"), 28},
            {QT_TRANSLATE_NOOP("WorldCatalog", "Março"), 31}, {QT_TRANSLATE_NOOP("WorldCatalog", "Abril"), 30}, {QT_TRANSLATE_NOOP("WorldCatalog", "Maio"), 31},
            {QT_TRANSLATE_NOOP("WorldCatalog", "Junho"), 30}, {QT_TRANSLATE_NOOP("WorldCatalog", "Julho"), 31}, {QT_TRANSLATE_NOOP("WorldCatalog", "Agosto"), 31},
            {QT_TRANSLATE_NOOP("WorldCatalog", "Setembro"), 30}, {QT_TRANSLATE_NOOP("WorldCatalog", "Outubro"), 31},
            {QT_TRANSLATE_NOOP("WorldCatalog", "Novembro"), 30}, {QT_TRANSLATE_NOOP("WorldCatalog", "Dezembro"), 31}};
        for (const auto& m : months) c.months.append({tr(m.first), m.second});
        for (const char* d : {QT_TRANSLATE_NOOP("WorldCatalog", "Domingo"), QT_TRANSLATE_NOOP("WorldCatalog", "Segunda"), QT_TRANSLATE_NOOP("WorldCatalog", "Terça"),
                              QT_TRANSLATE_NOOP("WorldCatalog", "Quarta"), QT_TRANSLATE_NOOP("WorldCatalog", "Quinta"), QT_TRANSLATE_NOOP("WorldCatalog", "Sexta"),
                              QT_TRANSLATE_NOOP("WorldCatalog", "Sábado")})
            c.weekdays << tr(d);
        c.moons.append({tr("Lua"), 29, 14, QStringLiteral("#dfe6ee")});
        c.eras.append({tr("Era Comum"), tr("d.C."), 1});
        return c;
    }
    for (int i = 1; i <= 12; ++i) c.months.append({tr("Mês %1").arg(i), 30});
    for (int i = 1; i <= 7; ++i) c.weekdays << tr("Dia %1").arg(i);
    c.extraDays = 5;
    c.extraName = tr("Dias de festa");
    c.moons.append({tr("Lua"), 28, 14, QStringLiteral("#dfe6ee")});
    c.eras.append({tr("Primeira Era"), tr("PE"), 0});
    return c;
}

const WorldStore::Era* WorldCatalog::eraAt(int year) const
{
    if (!m.world) return nullptr;
    const WorldStore::Era* best = nullptr;
    for (const auto& e : m.world->world().calendar.eras)
        if (e.startYear <= year && (!best || e.startYear >= best->startYear)) best = &e;
    return best;
}

QString WorldCatalog::eraAbbr(int year) const
{
    const auto* e = eraAt(year);
    return e ? e->abbr : QString();
}

int WorldCatalog::yearLength() const
{
    if (!m.world) return 0;
    int n = m.world->world().calendar.extraDays;
    for (const auto& mo : m.world->world().calendar.months) n += mo.days;
    return n;
}

int WorldCatalog::monthCount() const
{
    if (!m.world) return 0;
    const auto& c = m.world->world().calendar;
    return c.months.size() + (c.extraDays > 0 ? 1 : 0);
}

QString WorldCatalog::monthName(int mo) const
{
    if (!m.world) return {};
    const auto& c = m.world->world().calendar;
    if (mo >= 0 && mo < c.months.size()) return c.months[mo].name;
    if (mo == c.months.size() && c.extraDays > 0) return c.extraName.isEmpty() ? tr("Dias fora dos meses") : c.extraName;
    return QStringLiteral("—");
}

int WorldCatalog::monthDays(int mo) const
{
    if (!m.world) return 0;
    const auto& c = m.world->world().calendar;
    if (mo >= 0 && mo < c.months.size()) return c.months[mo].days;
    return mo == c.months.size() ? c.extraDays : 0;
}

qint64 WorldCatalog::absoluteDay(int year, int month, int day) const
{
    qint64 start = qint64(year) * qMax(1, yearLength());
    if (m.world) {
        const auto& c = m.world->world().calendar;
        for (int i = 0; i < month && i < c.months.size(); ++i) start += c.months[i].days;
    }
    return start + day - 1;
}

int WorldCatalog::moonPhase(const WorldStore::Moon& moon, qint64 absDay)
{
    const int p = qMax(2, moon.period);
    return int((((absDay - (moon.offset - 1)) % p) + p) % p);
}
