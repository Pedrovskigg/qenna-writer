#include "ProjectModel.h"
#include "SceneUtils.h"
// Só pelas cores das pílulas de status (workStatuses()). O catálogo já carrega
// rótulo traduzido, que também é apresentação — mesma natureza de ChapterType.
#include "Theme.h"
#include "ScreenDefaults.h"
#include "SpellChecker.h"
#include "DrawerCreateDialog.h" // autoIconFromTitle: ícone das gavetas dos modelos

#include <QDebug>
#include <QHash>
#include <QJsonValue>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSet>

#include <algorithm>
#include <functional>

QJsonObject pageBackgroundToJson(const PageBackground& b) {
    QJsonObject o;
    o.insert(QStringLiteral("mode"), b.mode);
    if (!b.image.isEmpty()) o.insert(QStringLiteral("image"), b.image);
    if (!b.color.isEmpty()) o.insert(QStringLiteral("color"), b.color);
    o.insert(QStringLiteral("opacity"), b.opacity);
    if (b.blur) o.insert(QStringLiteral("blur"), b.blur);
    if (b.fit != QLatin1String("cover")) o.insert(QStringLiteral("fit"), b.fit);
    if (b.fixed) o.insert(QStringLiteral("fixed"), true);
    return o;
}

PageBackground pageBackgroundFromJson(const QJsonObject& o) {
    PageBackground b;
    if (o.isEmpty()) return b;
    b.mode = o.value(QStringLiteral("mode")).toString();
    b.image = o.value(QStringLiteral("image")).toString();
    b.color = o.value(QStringLiteral("color")).toString();
    b.opacity = qBound(0, o.value(QStringLiteral("opacity")).toInt(22), 100);
    b.blur = qBound(0, o.value(QStringLiteral("blur")).toInt(0), 40);
    b.fit = o.value(QStringLiteral("fit")).toString(QStringLiteral("cover"));
    b.fixed = o.value(QStringLiteral("fixed")).toBool(false);
    return b;
}

namespace {

QString jsonString(const QJsonValue& v) {
    return v.isString() ? v.toString() : QString();
}

QString jsonStringOrEmpty(const QJsonValue& v) {
    if (v.isString()) return v.toString();
    return QString();
}

QJsonValue stringOrNull(const QString& s) {
    return s.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(s);
}

QJsonObject variationToJson(const Variation& v) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), v.id);
    o.insert(QStringLiteral("label"), v.label);
    o.insert(QStringLiteral("isPrimary"), v.isPrimary);
    return o;
}

Variation variationFromJson(const QJsonObject& o) {
    Variation v;
    v.id = jsonString(o.value(QStringLiteral("id")));
    v.label = jsonString(o.value(QStringLiteral("label")));
    v.isPrimary = o.value(QStringLiteral("isPrimary")).toBool(false);
    return v;
}

QJsonObject sceneToJson(const Scene& s) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), s.id);
    o.insert(QStringLiteral("title"), s.title);
    o.insert(QStringLiteral("order"), s.order);
    if (!s.variations.isEmpty()) {
        QJsonArray arr;
        for (const auto& v : s.variations) arr.append(variationToJson(v));
        o.insert(QStringLiteral("variations"), arr);
    }
    if (!s.activeVariationId.isEmpty()) {
        o.insert(QStringLiteral("activeVariationId"), s.activeVariationId);
    }
    if (!s.timeMarker.isEmpty()) o.insert(QStringLiteral("timeMarker"), s.timeMarker);
    if (!s.summary.isEmpty()) o.insert(QStringLiteral("summary"), s.summary);
    if (s.povOther) o.insert(QStringLiteral("povOther"), true);
    if (!s.status.isEmpty()) o.insert(QStringLiteral("status"), s.status);
    if (!s.background.mode.isEmpty()) o.insert(QStringLiteral("background"), pageBackgroundToJson(s.background));
    return o;
}

Scene sceneFromJson(const QJsonObject& o) {
    Scene s;
    s.id = jsonString(o.value(QStringLiteral("id")));
    s.title = jsonString(o.value(QStringLiteral("title")));
    s.order = o.value(QStringLiteral("order")).toInt(0);
    const QJsonArray vars = o.value(QStringLiteral("variations")).toArray();
    for (const auto& vv : vars) s.variations.append(variationFromJson(vv.toObject()));
    s.activeVariationId = jsonString(o.value(QStringLiteral("activeVariationId")));
    s.timeMarker = jsonString(o.value(QStringLiteral("timeMarker")));
    s.summary = jsonString(o.value(QStringLiteral("summary")));
    s.povOther = o.value(QStringLiteral("povOther")).toBool(false);
    s.status = jsonString(o.value(QStringLiteral("status")));
    s.background = pageBackgroundFromJson(o.value(QStringLiteral("background")).toObject());
    return s;
}

// Uma cena só "vale" ser gravada quando carrega algo que não dá pra recriar a
// partir do HTML do capítulo. Ver a condição de gravação em chapterToJson.
bool sceneHasMeta(const Scene& s) {
    return !s.title.isEmpty() || !s.timeMarker.isEmpty() || !s.summary.isEmpty()
        || !s.status.isEmpty() || s.povOther || !s.variations.isEmpty() || !s.background.mode.isEmpty();
}

QJsonObject chapterToJson(const Chapter& c, int fallbackOrder) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), c.id);
    o.insert(QStringLiteral("manuscriptId"), stringOrNull(c.manuscriptId));
    o.insert(QStringLiteral("title"), c.title);
    o.insert(QStringLiteral("file"), c.file);
    o.insert(QStringLiteral("order"), c.order > 0 ? c.order : fallbackOrder);
    // Historicamente só gravava com 2+ cenas: com uma só, a "cena" é o capítulo
    // inteiro e o registro era redundante. Só que isso silenciosamente jogava
    // fora título/marcador/resumo/status de quem editasse a cena única — agora
    // grava também nesse caso, desde que haja o que preservar.
    if (c.scenes.size() > 1 || (c.scenes.size() == 1 && sceneHasMeta(c.scenes.first()))) {
        QJsonArray arr;
        for (const auto& s : c.scenes) arr.append(sceneToJson(s));
        o.insert(QStringLiteral("scenes"), arr);
    }
    if (!c.timeMarker.isEmpty()) o.insert(QStringLiteral("timeMarker"), c.timeMarker);
    if (!c.summary.isEmpty()) o.insert(QStringLiteral("summary"), c.summary);
    if (c.povOther) o.insert(QStringLiteral("povOther"), true);
    if (c.type != QStringLiteral("chapter")) o.insert(QStringLiteral("type"), c.type);
    if (!c.typeLabel.isEmpty()) o.insert(QStringLiteral("typeLabel"), c.typeLabel);
    if (!c.status.isEmpty()) o.insert(QStringLiteral("status"), c.status);
    if (!c.pov.isEmpty()) o.insert(QStringLiteral("pov"), c.pov);
    if (!c.vignette.isEmpty()) o.insert(QStringLiteral("vignette"), c.vignette);
    if (!c.vignetteImage.isEmpty()) o.insert(QStringLiteral("vignetteImage"), c.vignetteImage);
    if (!c.vignetteColor.isEmpty()) o.insert(QStringLiteral("vignetteColor"), c.vignetteColor);
    if (!c.background.mode.isEmpty()) o.insert(QStringLiteral("background"), pageBackgroundToJson(c.background));
    return o;
}

Chapter chapterFromJson(const QJsonObject& o) {
    Chapter c;
    c.id = jsonString(o.value(QStringLiteral("id")));
    c.manuscriptId = jsonStringOrEmpty(o.value(QStringLiteral("manuscriptId")));
    c.title = jsonString(o.value(QStringLiteral("title")));
    c.file = jsonString(o.value(QStringLiteral("file")));
    c.order = o.value(QStringLiteral("order")).toInt(0);
    const QJsonArray scenes = o.value(QStringLiteral("scenes")).toArray();
    for (const auto& sv : scenes) c.scenes.append(sceneFromJson(sv.toObject()));
    c.timeMarker = jsonString(o.value(QStringLiteral("timeMarker")));
    c.summary = jsonString(o.value(QStringLiteral("summary")));
    c.povOther = o.value(QStringLiteral("povOther")).toBool(false);
    const QString typeVal = jsonString(o.value(QStringLiteral("type")));
    c.type = typeVal.isEmpty() ? QStringLiteral("chapter") : typeVal;
    c.typeLabel = jsonString(o.value(QStringLiteral("typeLabel")));
    c.status = jsonString(o.value(QStringLiteral("status")));
    c.pov = jsonString(o.value(QStringLiteral("pov")));
    c.vignette = jsonString(o.value(QStringLiteral("vignette")));
    c.vignetteImage = jsonString(o.value(QStringLiteral("vignetteImage")));
    c.vignetteColor = jsonString(o.value(QStringLiteral("vignetteColor")));
    c.background = pageBackgroundFromJson(o.value(QStringLiteral("background")).toObject());
    return c;
}

QJsonObject manuscriptToJson(const Manuscript& m) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), m.id);
    o.insert(QStringLiteral("title"), m.title);
    o.insert(QStringLiteral("html"), m.html);
    if (!m.storyStartMarker.isEmpty())
        o.insert(QStringLiteral("storyStartMarker"), m.storyStartMarker);
    if (!m.synopsis.isEmpty())
        o.insert(QStringLiteral("synopsis"), m.synopsis);
    if (!m.coverDataUrl.isEmpty())
        o.insert(QStringLiteral("coverDataUrl"), m.coverDataUrl);
    if (!m.parts.isEmpty()) {
        QJsonArray arr;
        for (const auto& p : m.parts) {
            QJsonObject po;
            po.insert(QStringLiteral("id"), p.id);
            po.insert(QStringLiteral("title"), p.title);
            po.insert(QStringLiteral("color"), p.color);
            po.insert(QStringLiteral("startChapterId"), p.startChapterId);
            arr.append(po);
        }
        o.insert(QStringLiteral("parts"), arr);
    }
    if (!m.vignette.isEmpty()) o.insert(QStringLiteral("vignette"), m.vignette);
    if (m.background.isSet()) o.insert(QStringLiteral("background"), pageBackgroundToJson(m.background));
    return o;
}

Manuscript manuscriptFromJson(const QJsonObject& o) {
    Manuscript m;
    m.id = jsonString(o.value(QStringLiteral("id")));
    m.title = jsonString(o.value(QStringLiteral("title")));
    m.html = jsonString(o.value(QStringLiteral("html")));
    m.storyStartMarker = jsonString(o.value(QStringLiteral("storyStartMarker")));
    m.synopsis = jsonString(o.value(QStringLiteral("synopsis")));
    m.coverDataUrl = jsonString(o.value(QStringLiteral("coverDataUrl")));
    const QJsonArray parts = o.value(QStringLiteral("parts")).toArray();
    for (const auto& pv : parts) {
        const QJsonObject po = pv.toObject();
        ManuscriptPart p;
        p.id = jsonString(po.value(QStringLiteral("id")));
        p.title = jsonString(po.value(QStringLiteral("title")));
        p.color = jsonString(po.value(QStringLiteral("color")));
        p.startChapterId = jsonString(po.value(QStringLiteral("startChapterId")));
        if (!p.id.isEmpty() && !p.startChapterId.isEmpty()) m.parts.append(p);
    }
    m.vignette = jsonString(o.value(QStringLiteral("vignette")));
    m.background = pageBackgroundFromJson(o.value(QStringLiteral("background")).toObject());
    return m;
}

QJsonObject groupToJson(const Group& g) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), g.id);
    o.insert(QStringLiteral("title"), g.title);
    o.insert(QStringLiteral("color"), g.color);
    if (!g.parentId.isEmpty()) o.insert(QStringLiteral("parentId"), g.parentId);
    if (g.social()) o.insert(QStringLiteral("kind"), g.kind);
    if (g.map) o.insert(QStringLiteral("map"), true);
    if (!g.actsIn.isEmpty()) o.insert(QStringLiteral("actsIn"), QJsonArray::fromStringList(g.actsIn));
    return o;
}

Group groupFromJson(const QJsonObject& o) {
    Group g;
    g.id    = jsonString(o.value(QStringLiteral("id")));
    g.title = jsonString(o.value(QStringLiteral("title")));
    g.color = jsonString(o.value(QStringLiteral("color")));
    g.parentId = jsonString(o.value(QStringLiteral("parentId")));
    if (jsonString(o.value(QStringLiteral("kind"))) == QLatin1String("social")) g.kind = QStringLiteral("social");
    g.map = o.value(QStringLiteral("map")).toBool();
    for (const QJsonValue& v : o.value(QStringLiteral("actsIn")).toArray())
        if (!v.toString().isEmpty()) g.actsIn << v.toString();
    return g;
}

QJsonObject folderToJson(const Folder& f) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), f.id);
    o.insert(QStringLiteral("title"), f.title);
    o.insert(QStringLiteral("parentId"), stringOrNull(f.parentId));
    o.insert(QStringLiteral("markerId"), stringOrNull(f.markerId));
    return o;
}

Folder folderFromJson(const QJsonObject& o) {
    Folder f;
    f.id = jsonString(o.value(QStringLiteral("id")));
    f.title = jsonString(o.value(QStringLiteral("title")));
    f.parentId = jsonStringOrEmpty(o.value(QStringLiteral("parentId")));
    f.markerId = jsonStringOrEmpty(o.value(QStringLiteral("markerId")));
    return f;
}

QJsonObject sheetFieldToJson(const SheetField& f) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), f.id);
    o.insert(QStringLiteral("label"), f.label);
    o.insert(QStringLiteral("kind"), f.kind);
    o.insert(QStringLiteral("value"), f.value);
    o.insert(QStringLiteral("column"), f.column);
    o.insert(QStringLiteral("order"), f.order);
    return o;
}

SheetField sheetFieldFromJson(const QJsonObject& o) {
    SheetField f;
    f.id = jsonStringOrEmpty(o.value(QStringLiteral("id")));
    f.label = jsonStringOrEmpty(o.value(QStringLiteral("label")));
    f.kind = o.contains(QStringLiteral("kind"))
        ? jsonStringOrEmpty(o.value(QStringLiteral("kind"))) : QStringLiteral("text");
    f.value = jsonStringOrEmpty(o.value(QStringLiteral("value")));
    f.column = o.contains(QStringLiteral("column"))
        ? jsonStringOrEmpty(o.value(QStringLiteral("column"))) : QStringLiteral("left");
    f.order = o.value(QStringLiteral("order")).toInt(0);
    return f;
}

QJsonObject characterSheetToJson(const CharacterSheet& s) {
    QJsonObject o;
    o.insert(QStringLiteral("columns"), s.columns);
    if (!s.layout.isEmpty()) o.insert(QStringLiteral("layout"), s.layout);
    if (!s.quote.isEmpty()) o.insert(QStringLiteral("quote"), s.quote);
    QJsonArray arr;
    for (const auto& f : s.fields) arr.append(sheetFieldToJson(f));
    o.insert(QStringLiteral("fields"), arr);
    return o;
}

CharacterSheet characterSheetFromJson(const QJsonObject& o) {
    CharacterSheet s;
    s.columns = o.value(QStringLiteral("columns")).toInt(2);
    s.layout = o.value(QStringLiteral("layout")).toString();
    s.quote = o.value(QStringLiteral("quote")).toString();
    const QJsonArray arr = o.value(QStringLiteral("fields")).toArray();
    for (const auto& fv : arr) s.fields.append(sheetFieldFromJson(fv.toObject()));
    return s;
}

QJsonObject drawerItemToJson(const DrawerItem& it) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), it.id);
    o.insert(QStringLiteral("title"), it.title);
    o.insert(QStringLiteral("folderId"), stringOrNull(it.folderId));
    o.insert(QStringLiteral("markerId"), stringOrNull(it.markerId));
    o.insert(QStringLiteral("elementId"), stringOrNull(it.elementId));
    o.insert(QStringLiteral("elementType"), stringOrNull(it.elementType));
    o.insert(QStringLiteral("elementIcon"), stringOrNull(it.elementIcon));
    if (!it.file.isEmpty()) {
        o.insert(QStringLiteral("file"), it.file);
    } else {
        o.insert(QStringLiteral("html"), it.hasInlineHtml ? it.html : QStringLiteral("<p></p>"));
    }
    o.insert(QStringLiteral("isChapter"), it.isChapter);
    o.insert(QStringLiteral("chapterRef"), stringOrNull(it.chapterRef));
    o.insert(QStringLiteral("role"), stringOrNull(it.role));
    if (!it.charStatus.isEmpty())       o.insert(QStringLiteral("charStatus"), it.charStatus);
    if (!it.charStatusDetail.isEmpty()) o.insert(QStringLiteral("charStatusDetail"), it.charStatusDetail);
    if (!it.charLocation.isEmpty())     o.insert(QStringLiteral("charLocation"), it.charLocation);
    if (!it.origemTerritorioId.isEmpty())
        o.insert(QStringLiteral("origemTerritorioId"), it.origemTerritorioId);
    if (!it.localAtualTerritorioId.isEmpty())
        o.insert(QStringLiteral("localAtualTerritorioId"), it.localAtualTerritorioId);
    if (it.isSheet) {
        o.insert(QStringLiteral("isSheet"), true);
        o.insert(QStringLiteral("sheet"), characterSheetToJson(it.sheet));
    }
    if (!it.tags.isEmpty()) o.insert(QStringLiteral("tags"), QJsonArray::fromStringList(it.tags));
    return o;
}

DrawerItem drawerItemFromJson(const QJsonObject& o) {
    DrawerItem it;
    it.id = jsonString(o.value(QStringLiteral("id")));
    it.title = jsonString(o.value(QStringLiteral("title")));
    it.folderId = jsonStringOrEmpty(o.value(QStringLiteral("folderId")));
    it.markerId = jsonStringOrEmpty(o.value(QStringLiteral("markerId")));
    it.elementId = jsonStringOrEmpty(o.value(QStringLiteral("elementId")));
    it.elementType = jsonStringOrEmpty(o.value(QStringLiteral("elementType")));
    it.elementIcon = jsonStringOrEmpty(o.value(QStringLiteral("elementIcon")));
    it.file = jsonStringOrEmpty(o.value(QStringLiteral("file")));
    if (o.contains(QStringLiteral("html"))) {
        it.html = jsonStringOrEmpty(o.value(QStringLiteral("html")));
        it.hasInlineHtml = true;
    }
    it.isChapter = o.value(QStringLiteral("isChapter")).toBool(false);
    it.chapterRef = jsonStringOrEmpty(o.value(QStringLiteral("chapterRef")));
    it.role = jsonStringOrEmpty(o.value(QStringLiteral("role")));
    it.charStatus       = jsonStringOrEmpty(o.value(QStringLiteral("charStatus")));
    it.charStatusDetail = jsonStringOrEmpty(o.value(QStringLiteral("charStatusDetail")));
    it.charLocation     = jsonStringOrEmpty(o.value(QStringLiteral("charLocation")));
    it.origemTerritorioId     = jsonStringOrEmpty(o.value(QStringLiteral("origemTerritorioId")));
    it.localAtualTerritorioId = jsonStringOrEmpty(o.value(QStringLiteral("localAtualTerritorioId")));
    for (const auto& tv : o.value(QStringLiteral("tags")).toArray())
        if (!tv.toString().trimmed().isEmpty()) it.tags.append(tv.toString().trimmed());
    if (o.value(QStringLiteral("isSheet")).toBool(false)) {
        it.isSheet = true;
        it.sheet = characterSheetFromJson(o.value(QStringLiteral("sheet")).toObject());
    }
    return it;
}

QJsonObject drawerToJson(const Drawer& d) {
    QJsonObject o;
    o.insert(QStringLiteral("key"), d.key);
    o.insert(QStringLiteral("title"), d.title);
    o.insert(QStringLiteral("color"), d.color);
    o.insert(QStringLiteral("drawerIcon"), stringOrNull(d.drawerIcon));
    o.insert(QStringLiteral("drawerElementType"), stringOrNull(d.drawerElementType));
    o.insert(QStringLiteral("drawerElementIcon"), stringOrNull(d.drawerElementIcon));
    QJsonArray folders;
    for (const auto& f : d.folders) folders.append(folderToJson(f));
    o.insert(QStringLiteral("folders"), folders);
    if (d.manualFolderOrder) o.insert(QStringLiteral("folderOrder"), QStringLiteral("manual"));
    QJsonArray items;
    for (const auto& it : d.items) items.append(drawerItemToJson(it));
    o.insert(QStringLiteral("items"), items);
    return o;
}

QJsonObject characterBondToJson(const CharacterBond& b) {
    QJsonObject o;
    o.insert(QStringLiteral("id"), b.id);
    o.insert(QStringLiteral("drawerKey"), b.drawerKey);
    o.insert(QStringLiteral("fromItemId"), b.fromItemId);
    o.insert(QStringLiteral("toItemId"), b.toItemId);
    o.insert(QStringLiteral("type"), b.type);
    o.insert(QStringLiteral("description"), b.description);
    o.insert(QStringLiteral("color"), b.color);
    return o;
}

CharacterBond characterBondFromJson(const QJsonObject& o) {
    CharacterBond b;
    b.id = jsonString(o.value(QStringLiteral("id")));
    b.drawerKey = jsonString(o.value(QStringLiteral("drawerKey")));
    b.fromItemId = jsonString(o.value(QStringLiteral("fromItemId")));
    b.toItemId = jsonString(o.value(QStringLiteral("toItemId")));
    b.type = jsonString(o.value(QStringLiteral("type")));
    b.description = jsonString(o.value(QStringLiteral("description")));
    b.color = jsonString(o.value(QStringLiteral("color")));
    return b;
}

Drawer drawerFromJson(const QJsonObject& o) {
    Drawer d;
    d.key = jsonString(o.value(QStringLiteral("key")));
    d.title = jsonString(o.value(QStringLiteral("title")));
    d.color = jsonString(o.value(QStringLiteral("color")));
    d.drawerIcon = jsonStringOrEmpty(o.value(QStringLiteral("drawerIcon")));
    d.drawerElementType = jsonStringOrEmpty(o.value(QStringLiteral("drawerElementType")));
    d.drawerElementIcon = jsonStringOrEmpty(o.value(QStringLiteral("drawerElementIcon")));
    // Gaveta sem ícone nenhum só nascia dos modelos de projeto novo (as criadas
    // pelo autor sempre ganham um), e aparecia como letra na barra. Ganha o
    // ícone pelo nome, igual à criada à mão (22/12).
    if (d.drawerIcon.isEmpty() && d.drawerElementIcon.isEmpty())
        d.drawerIcon = DrawerCreateDialog::autoIconFromTitle(d.title);
    const QJsonArray folders = o.value(QStringLiteral("folders")).toArray();
    for (const auto& fv : folders) d.folders.append(folderFromJson(fv.toObject()));
    d.manualFolderOrder = o.value(QStringLiteral("folderOrder")).toString() == QLatin1String("manual");
    const QJsonArray items = o.value(QStringLiteral("items")).toArray();
    for (const auto& iv : items) d.items.append(drawerItemFromJson(iv.toObject()));
    return d;
}

} // namespace

ProjectModel::ProjectModel(QObject* parent)
    : QObject(parent) {}

void ProjectModel::setProjectName(const QString& name) {
    if (m_projectName == name) return;
    m_projectName = name;
    emit projectNameChanged();
}

void ProjectModel::setProjectType(const QString& type) {
    m_projectType = type.isEmpty() ? QStringLiteral("book") : type;
}

int ProjectModel::defaultManuscriptAlignment() const {
    return m_settings.value(QStringLiteral("defaultManuscriptAlignment")).toInt(0);
}
void ProjectModel::setDefaultManuscriptAlignment(int alignment) {
    m_settings.insert(QStringLiteral("defaultManuscriptAlignment"), alignment);
}
int ProjectModel::defaultDrawerAlignment() const {
    return m_settings.value(QStringLiteral("defaultDrawerAlignment")).toInt(0);
}
void ProjectModel::setDefaultDrawerAlignment(int alignment) {
    m_settings.insert(QStringLiteral("defaultDrawerAlignment"), alignment);
}

void ProjectModel::setManuscripts(const QList<Manuscript>& list) {
    m_manuscripts = list;
    emit manuscriptsChanged();
}

void ProjectModel::setChapters(const QList<Chapter>& list) {
    m_chapters = list;
    emit chaptersChanged();
}

void ProjectModel::setDrawers(const QList<Drawer>& list) {
    m_drawers = list;
    emit drawersChanged();
}

void ProjectModel::setActiveManuscriptId(const QString& id) {
    if (m_activeManuscriptId == id) return;
    m_activeManuscriptId = id;
    emit activeManuscriptChanged();
}

void ProjectModel::setActiveChapterId(const QString& id) {
    if (m_activeChapterId == id) return;
    m_activeChapterId = id;
    emit activeChapterChanged();
}

void ProjectModel::setSettings(const QJsonObject& s) {
    m_settings = s;
    emit settingsChanged();
}

void ProjectModel::setWordCounterSettings(const QJsonObject& wc) {
    m_settings.insert(QStringLiteral("wordCounter"), wc);
    emit wordCounterSettingsChanged();
}

bool ProjectModel::firstLineIndentEnabled() const {
    const auto v = m_settings.value(QStringLiteral("firstLineIndent"));
    if (v.isUndefined() || v.isNull()) return true;
    return v.toBool(true);
}

void ProjectModel::setFirstLineIndentEnabled(bool enabled) {
    if (firstLineIndentEnabled() == enabled) return;
    m_settings.insert(QStringLiteral("firstLineIndent"), enabled);
    emit settingsChanged();
}

bool ProjectModel::showScenePopupOnHr() const {
    const auto v = m_settings.value(QStringLiteral("showScenePopupOnHr"));
    if (v.isUndefined() || v.isNull()) return true;
    return v.toBool(true);
}

void ProjectModel::setShowScenePopupOnHr(bool enabled) {
    if (showScenePopupOnHr() == enabled) return;
    m_settings.insert(QStringLiteral("showScenePopupOnHr"), enabled);
    emit settingsChanged();
}

bool ProjectModel::legacyCharacterTracksEnabled() const {
    const auto v = m_settings.value(QStringLiteral("legacyCharacterTracksEnabled"));
    if (v.isUndefined() || v.isNull()) return false;
    return v.toBool(false);
}

void ProjectModel::setLegacyCharacterTracksEnabled(bool enabled) {
    if (legacyCharacterTracksEnabled() == enabled) return;
    m_settings.insert(QStringLiteral("legacyCharacterTracksEnabled"), enabled);
    emit settingsChanged();
}

int ProjectModel::paragraphSpacingBefore() const {
    const auto v = m_settings.value(QStringLiteral("paragraphSpacingBefore"));
    if (v.isUndefined() || v.isNull()) return 0;
    return qBound(0, v.toInt(0), 32);
}

void ProjectModel::setParagraphSpacingBefore(int px) {
    const int clamped = qBound(0, px, 32);
    if (paragraphSpacingBefore() == clamped) return;
    m_settings.insert(QStringLiteral("paragraphSpacingBefore"), clamped);
    emit settingsChanged();
}

int ProjectModel::paragraphSpacingAfter() const {
    const auto v = m_settings.value(QStringLiteral("paragraphSpacingAfter"));
    if (v.isUndefined() || v.isNull()) return 0;
    return qBound(0, v.toInt(0), 32);
}

void ProjectModel::setParagraphSpacingAfter(int px) {
    const int clamped = qBound(0, px, 32);
    if (paragraphSpacingAfter() == clamped) return;
    m_settings.insert(QStringLiteral("paragraphSpacingAfter"), clamped);
    emit settingsChanged();
}

int ProjectModel::lineHeightPercent() const {
    const auto v = m_settings.value(QStringLiteral("lineHeightPercent"));
    if (v.isUndefined() || v.isNull()) return 115;
    return qBound(80, v.toInt(115), 400);
}

void ProjectModel::setLineHeightPercent(int percent) {
    const int clamped = qBound(80, percent, 400);
    if (lineHeightPercent() == clamped) return;
    m_settings.insert(QStringLiteral("lineHeightPercent"), clamped);
    emit settingsChanged();
}

QString ProjectModel::fontFamily() const {
    const auto v = m_settings.value(QStringLiteral("fontFamily"));
    if (v.isUndefined() || v.isNull() || v.toString().isEmpty()) return QStringLiteral("Alegreya");
    return v.toString();
}

void ProjectModel::setFontFamily(const QString& family) {
    if (family.isEmpty() || fontFamily() == family) return;
    m_settings.insert(QStringLiteral("fontFamily"), family);
    emit settingsChanged();
}

qreal ProjectModel::fontSize() const {
    const auto v = m_settings.value(QStringLiteral("fontSize"));
    // Projeto sem fontSize salvo ainda (ex.: recém-criado): parte de um "chute"
    // que considera a resolução da tela, pra não nascer grande demais numa tela
    // pequena — ver ScreenDefaults::recommendedFontSize().
    if (v.isUndefined() || v.isNull()) return ScreenDefaults::recommendedFontSize();
    return qBound(6.0, v.toDouble(16.0), 200.0);
}

void ProjectModel::setFontSize(qreal pt) {
    const qreal clamped = qBound(6.0, pt, 200.0);
    if (qFuzzyCompare(fontSize(), clamped)) return;
    m_settings.insert(QStringLiteral("fontSize"), clamped);
    emit settingsChanged();
}

QString ProjectModel::spellLanguageSetting() const {
    const auto v = m_settings.value(QStringLiteral("spellLanguage"));
    if (v.isUndefined() || v.isNull()) return QString();
    return v.toString();
}

QString ProjectModel::spellLanguage() const {
    return SpellChecker::resolveLanguage(spellLanguageSetting());
}

void ProjectModel::setSpellLanguage(const QString& code) {
    if (spellLanguageSetting() == code) return;
    if (code.isEmpty()) {
        m_settings.remove(QStringLiteral("spellLanguage"));
    } else {
        m_settings.insert(QStringLiteral("spellLanguage"), code);
    }
    emit settingsChanged();
}

void ProjectModel::setUi(const QJsonObject& u) {
    m_ui = u;
    emit uiChanged();
}

void ProjectModel::setDataExtras(const QJsonObject& d) {
    m_dataExtras = d;
}

QString ProjectModel::projectAuthor() const {
    return m_dataExtras.value(QStringLiteral("projectDetails")).toObject()
        .value(QStringLiteral("author")).toString();
}

QString ProjectModel::projectGenres() const {
    return m_dataExtras.value(QStringLiteral("projectDetails")).toObject()
        .value(QStringLiteral("genres")).toString();
}

QString ProjectModel::projectSynopsis() const {
    return m_dataExtras.value(QStringLiteral("projectDetails")).toObject()
        .value(QStringLiteral("synopsis")).toString();
}

QString ProjectModel::projectCoverDataUrl() const {
    const QJsonObject pd = m_dataExtras.value(QStringLiteral("projectDetails")).toObject();
    const QString full = pd.value(QStringLiteral("coverFull")).toString();
    if (!full.isEmpty()) return full;
    return pd.value(QStringLiteral("cover")).toString();
}

QString ProjectModel::manuscriptEffectiveTitle(const QString& manuscriptId) const {
    const Manuscript* m = findManuscript(manuscriptId);
    if (m && !m->title.trimmed().isEmpty()) return m->title;
    return m_projectName;
}

QString ProjectModel::manuscriptEffectiveSynopsis(const QString& manuscriptId) const {
    const Manuscript* m = findManuscript(manuscriptId);
    if (m && !m->synopsis.trimmed().isEmpty()) return m->synopsis;
    return projectSynopsis();
}

QString ProjectModel::manuscriptEffectiveCoverDataUrl(const QString& manuscriptId) const {
    const Manuscript* m = findManuscript(manuscriptId);
    if (m && !m->coverDataUrl.isEmpty()) return m->coverDataUrl;
    return projectCoverDataUrl();
}

QList<const Chapter*> ProjectModel::orderedChaptersForManuscript(const QString& manuscriptId) const {
    QList<const Chapter*> result;
    for (const Chapter& ch : m_chapters) {
        const QString msId = ch.manuscriptId.isEmpty() ? manuscriptId : ch.manuscriptId;
        if (msId == manuscriptId) result.append(&ch);
    }
    std::sort(result.begin(), result.end(),
              [](const Chapter* a, const Chapter* b) { return a->order < b->order; });
    return result;
}

void ProjectModel::setProjectDetails(const QString& name, const QString& author,
                                     const QString& genres, const QString& synopsis,
                                     const QString& coverDataUrl) {
    bool changed = false;

    if (m_projectName != name) {
        m_projectName = name;
        emit projectNameChanged();
        changed = true;
    }

    QJsonObject pd = m_dataExtras.value(QStringLiteral("projectDetails")).toObject();
    auto setStr = [&](const QString& key, const QString& value) {
        const QString cur = pd.value(key).toString();
        if (cur == value) return;
        if (value.isEmpty()) pd.remove(key);
        else pd.insert(key, value);
        changed = true;
    };
    setStr(QStringLiteral("author"), author);
    setStr(QStringLiteral("genres"), genres);
    setStr(QStringLiteral("synopsis"), synopsis);
    // Compat Mira 1: gravamos em ambas as chaves (cover e coverFull).
    // Capa trocada por outro caminho (imagem escolhida, removida): a textura
    // sem texto e os ajustes da capa rápida eram da capa velha.
    if (pd.value(QStringLiteral("coverFull")).toString() != coverDataUrl) {
        if (pd.contains(QStringLiteral("coverBg")) || pd.contains(QStringLiteral("quickCover"))) changed = true;
        pd.remove(QStringLiteral("coverBg"));
        pd.remove(QStringLiteral("quickCover"));
    }
    setStr(QStringLiteral("cover"), coverDataUrl);
    setStr(QStringLiteral("coverFull"), coverDataUrl);

    if (!pd.isEmpty()) m_dataExtras.insert(QStringLiteral("projectDetails"), pd);
    else m_dataExtras.remove(QStringLiteral("projectDetails"));

    if (changed) emit projectDetailsChanged();
}

void ProjectModel::setProjectCoverExtras(const QString& coverBgDataUrl, const QJsonObject& quickCover) {
    QJsonObject pd = m_dataExtras.value(QStringLiteral("projectDetails")).toObject();
    if (coverBgDataUrl.isEmpty()) pd.remove(QStringLiteral("coverBg"));
    else pd.insert(QStringLiteral("coverBg"), coverBgDataUrl);
    if (quickCover.isEmpty()) pd.remove(QStringLiteral("quickCover"));
    else pd.insert(QStringLiteral("quickCover"), quickCover);
    if (!pd.isEmpty()) m_dataExtras.insert(QStringLiteral("projectDetails"), pd);
    emit projectDetailsChanged();
}

QJsonObject ProjectModel::projectQuickCover() const {
    return m_dataExtras.value(QStringLiteral("projectDetails")).toObject()
        .value(QStringLiteral("quickCover")).toObject();
}

void ProjectModel::addDrawer(const Drawer& drawer) {
    m_drawers.append(drawer);
    emit drawersChanged();
}

void ProjectModel::seedFromTemplate(const QString& templateId) {
    // Projeto novo nasce com o corretor ligado no idioma do app. Projeto antigo
    // sem a chave continua desligado — pode ter sido o autor quem desligou.
    m_settings.insert(QStringLiteral("spellLanguage"), SpellChecker::followAppValue());

    auto mkItem = [](const QString& title) {
        DrawerItem it;
        it.id = uid();
        it.title = title;
        it.html = QStringLiteral("<p></p>");
        it.hasInlineHtml = true;
        return it;
    };
    auto mkDrawer = [](const QString& title, const QString& color,
                       const QString& elementType = QString(),
                       const QString& elementIcon = QString(),
                       const QList<DrawerItem>& items = {}) {
        Drawer d;
        d.key = QStringLiteral("drawer_") + uid();
        d.title = title;
        d.color = color;
        d.drawerElementType = elementType;
        d.drawerElementIcon = elementIcon;
        // Sem tipo de elemento, o ícone vem do nome (senão a barra mostra letra).
        if (elementIcon.isEmpty()) d.drawerIcon = DrawerCreateDialog::autoIconFromTitle(title);
        d.items = items;
        return d;
    };

    QList<Drawer> seeds;
    if (templateId == QLatin1String("basic")) {
        seeds << mkDrawer(tr("Planejamento"), QStringLiteral("#2b79ff"),
                          QString(), QString(),
                          { mkItem(tr("Sinopse")),
                            mkItem(tr("Fios narrativos")),
                            mkItem(tr("Ambientação")) });
        seeds << mkDrawer(tr("Personagens"), QStringLiteral("#ff4d4d"),
                          QStringLiteral("character"), QStringLiteral("user"));
        seeds << mkDrawer(tr("Cenários"), QStringLiteral("#39d98a"),
                          QStringLiteral("setting"), QStringLiteral("map"));
        seeds << mkDrawer(tr("Objetos"), QStringLiteral("#ff9f43"),
                          QStringLiteral("object"), QStringLiteral("cube"));
        seeds << mkDrawer(tr("Notas"), QStringLiteral("#ffd84d"));
    } else if (templateId == QLatin1String("advanced")) {
        seeds << mkDrawer(tr("Planejamento"), QStringLiteral("#2b79ff"),
                          QString(), QString(),
                          { mkItem(tr("Sinopse")),
                            mkItem(tr("Ambientação")),
                            mkItem(tr("Fios narrativos")),
                            mkItem(tr("Trama")),
                            mkItem(tr("Fábula")),
                            mkItem(tr("Roteiro")) });
        seeds << mkDrawer(tr("Lore"), QStringLiteral("#9b59b6"));
        seeds << mkDrawer(tr("Base de dados"), QStringLiteral("#1abc9c"));
        seeds << mkDrawer(tr("Pesquisa"), QStringLiteral("#e67e22"));
        seeds << mkDrawer(tr("Personagens"), QStringLiteral("#ff4d4d"),
                          QStringLiteral("character"), QStringLiteral("user"));
        seeds << mkDrawer(tr("Cenários"), QStringLiteral("#39d98a"),
                          QStringLiteral("setting"), QStringLiteral("map"));
        seeds << mkDrawer(tr("Objetos"), QStringLiteral("#ff9f43"),
                          QStringLiteral("object"), QStringLiteral("cube"));
        seeds << mkDrawer(tr("Notas"), QStringLiteral("#ffd84d"));
    }
    // "blank" ou desconhecido → nenhum drawer.

    for (const Drawer& d : seeds) m_drawers.append(d);
    if (!seeds.isEmpty()) emit drawersChanged();
}

bool ProjectModel::addDrawerItem(const QString& drawerKey, const DrawerItem& item) {
    for (auto& d : m_drawers) {
        if (d.key == drawerKey) {
            d.items.append(item);
            emit drawersChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::addDrawerFolder(const QString& drawerKey, const Folder& folder) {
    for (auto& d : m_drawers) {
        if (d.key == drawerKey) {
            d.folders.append(folder);
            emit drawersChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::moveDrawerItem(const QString& drawerKey, const QString& itemId, const QString& newFolderId) {
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        for (auto& it : d.items) {
            if (it.id == itemId) {
                if (it.folderId == newFolderId) return true;
                it.folderId = newFolderId;
                emit drawersChanged();
                return true;
            }
        }
    }
    return false;
}

bool ProjectModel::moveDrawerItemToDrawer(const QString& srcDrawerKey, const QString& itemId,
                                          const QString& destDrawerKey, const QString& destFolderId) {
    if (srcDrawerKey == destDrawerKey) {
        return moveDrawerItem(srcDrawerKey, itemId, destFolderId);
    }
    int srcIdx = -1, destIdx = -1;
    for (int i = 0; i < m_drawers.size(); ++i) {
        if (m_drawers.at(i).key == srcDrawerKey)  srcIdx = i;
        if (m_drawers.at(i).key == destDrawerKey) destIdx = i;
    }
    if (srcIdx < 0 || destIdx < 0) return false;

    DrawerItem moved;
    bool found = false;
    {
        Drawer& src = m_drawers[srcIdx];
        for (int j = 0; j < src.items.size(); ++j) {
            if (src.items.at(j).id == itemId) {
                moved = src.items.at(j);
                src.items.removeAt(j);
                found = true;
                break;
            }
        }
    }
    if (!found) return false;

    moved.folderId = destFolderId;
    m_drawers[destIdx].items.append(moved);
    emit drawersChanged();
    return true;
}

bool ProjectModel::moveDrawerFolder(const QString& drawerKey, const QString& folderId, const QString& newParentId) {
    if (folderId == newParentId) return false; // não pode ser pai de si
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        for (auto& f : d.folders) {
            if (f.id == folderId) {
                if (f.parentId == newParentId) return true;
                f.parentId = newParentId;
                emit drawersChanged();
                return true;
            }
        }
    }
    return false;
}

bool ProjectModel::renameDrawerFolder(const QString& drawerKey, const QString& folderId, const QString& title) {
    const QString t = title.trimmed();
    if (t.isEmpty()) return false;
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        for (auto& f : d.folders) {
            if (f.id != folderId) continue;
            if (f.title == t) return true;
            f.title = t;
            emit drawersChanged();
            return true;
        }
    }
    return false;
}

QList<Folder> ProjectModel::childFolders(const Drawer& d, const QString& parentId) {
    QList<Folder> kids;
    for (const Folder& f : d.folders) if (f.parentId == parentId) kids << f;
    if (!d.manualFolderOrder) {
        std::stable_sort(kids.begin(), kids.end(), [](const Folder& a, const Folder& b) {
            return QString::localeAwareCompare(a.title, b.title) < 0;
        });
    }
    return kids;
}

bool ProjectModel::reorderDrawerFolder(const QString& drawerKey, const QString& folderId,
                                       const QString& targetFolderId, bool before) {
    if (folderId == targetFolderId) return false;
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        // Primeira arrumação à mão: congela a ordem alfabética que a pessoa
        // estava vendo, pra nada mais mudar de lugar além da pasta arrastada.
        if (!d.manualFolderOrder) {
            std::stable_sort(d.folders.begin(), d.folders.end(), [](const Folder& a, const Folder& b) {
                return QString::localeAwareCompare(a.title, b.title) < 0;
            });
            d.manualFolderOrder = true;
        }
        int src = -1, dst = -1;
        for (int i = 0; i < d.folders.size(); ++i) {
            if (d.folders.at(i).id == folderId) src = i;
            if (d.folders.at(i).id == targetFolderId) dst = i;
        }
        if (src < 0 || dst < 0) return false;
        // Não deixa a pasta virar irmã de uma pasta que mora dentro dela.
        const QString newParent = d.folders.at(dst).parentId;
        for (QString up = newParent; !up.isEmpty();) {
            if (up == folderId) return false;
            QString next;
            for (const Folder& f : d.folders) if (f.id == up) { next = f.parentId; break; }
            up = next;
        }
        Folder moved = d.folders.takeAt(src);
        moved.parentId = newParent;
        if (src < dst) --dst;
        d.folders.insert(before ? dst : dst + 1, moved);
        emit drawersChanged();
        return true;
    }
    return false;
}

const Drawer* ProjectModel::findDrawer(const QString& key) const {
    for (const auto& d : m_drawers) {
        if (d.key == key) return &d;
    }
    return nullptr;
}

bool ProjectModel::reorderDrawer(const QString& drawerKey, int targetIndex) {
    int srcIdx = -1;
    for (int i = 0; i < m_drawers.size(); ++i) {
        if (m_drawers.at(i).key == drawerKey) { srcIdx = i; break; }
    }
    if (srcIdx < 0) return false;
    if (targetIndex < 0) targetIndex = 0;
    if (targetIndex > m_drawers.size()) targetIndex = m_drawers.size();
    // Ajuste: ao remover antes do índice destino, o índice cai 1
    if (srcIdx < targetIndex) --targetIndex;
    if (srcIdx == targetIndex) return true;
    Drawer moved = m_drawers.takeAt(srcIdx);
    m_drawers.insert(targetIndex, moved);
    emit drawersChanged();
    return true;
}

bool ProjectModel::reorderDrawerItem(const QString& drawerKey, const QString& itemId, int targetIndex) {
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        int srcIdx = -1;
        for (int i = 0; i < d.items.size(); ++i) {
            if (d.items.at(i).id == itemId) { srcIdx = i; break; }
        }
        if (srcIdx < 0) return false;
        if (targetIndex < 0) targetIndex = 0;
        if (targetIndex > d.items.size()) targetIndex = d.items.size();
        if (srcIdx < targetIndex) --targetIndex;
        if (srcIdx == targetIndex) return true;
        DrawerItem moved = d.items.takeAt(srcIdx);
        d.items.insert(targetIndex, moved);
        emit drawersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::removeDrawerItem(const QString& itemId) {
    for (auto& d : m_drawers) {
        for (int i = 0; i < d.items.size(); ++i) {
            if (d.items.at(i).id == itemId) {
                d.items.removeAt(i);
                emit drawersChanged();
                return true;
            }
        }
    }
    return false;
}

QList<ProjectModel::TrashedItem> ProjectModel::trashedDrawerItems() const
{
    QList<TrashedItem> out;
    for (const auto& v : m_dataExtras.value(QStringLiteral("drawerTrash")).toArray()) {
        const QJsonObject o = v.toObject();
        const QJsonObject it = o.value(QStringLiteral("item")).toObject();
        TrashedItem t;
        t.id = it.value(QStringLiteral("id")).toString();
        t.title = it.value(QStringLiteral("title")).toString();
        t.elementType = it.value(QStringLiteral("elementType")).toString();
        t.drawerKey = o.value(QStringLiteral("drawerKey")).toString();
        t.role = it.value(QStringLiteral("role")).toString();
        t.isSheet = it.value(QStringLiteral("isSheet")).toBool();
        t.image = o.value(QStringLiteral("extra")).toObject().value(QStringLiteral("element")).toObject()
                      .value(QStringLiteral("image")).toString();
        t.trashedAt = o.value(QStringLiteral("trashedAt")).toVariant().toLongLong();
        if (!t.id.isEmpty()) out.append(t);
    }
    return out;
}

bool ProjectModel::trashDrawerItem(const QString& itemId, const QJsonObject& extra)
{
    QString drawerKey;
    const DrawerItem* item = nullptr;
    for (const auto& d : m_drawers)
        for (const auto& it : d.items)
            if (it.id == itemId) { drawerKey = d.key; item = &it; }
    if (!item) return false;
    QJsonObject entry;
    entry.insert(QStringLiteral("item"), drawerItemToJson(*item));
    entry.insert(QStringLiteral("drawerKey"), drawerKey);
    entry.insert(QStringLiteral("trashedAt"), QDateTime::currentMSecsSinceEpoch());
    QJsonArray bonds;
    for (const auto& b : m_characterBonds)
        if (b.fromItemId == itemId || b.toItemId == itemId) bonds.append(characterBondToJson(b));
    if (!bonds.isEmpty()) entry.insert(QStringLiteral("bonds"), bonds);
    if (!extra.isEmpty()) entry.insert(QStringLiteral("extra"), extra);
    QJsonArray trash = m_dataExtras.value(QStringLiteral("drawerTrash")).toArray();
    trash.append(entry);
    m_dataExtras.insert(QStringLiteral("drawerTrash"), trash);
    removeBondsForItem(itemId);
    removeDrawerItem(itemId);   // o texto do item continua no disco: volta junto ao restaurar (mesmo id)
    return true;
}

bool ProjectModel::purgeDrawerItem(const QString& itemId)
{
    QJsonArray trash = m_dataExtras.value(QStringLiteral("drawerTrash")).toArray();
    for (int i = 0; i < trash.size(); ++i) {
        if (trash[i].toObject().value(QStringLiteral("item")).toObject().value(QStringLiteral("id")).toString() != itemId) continue;
        trash.removeAt(i);
        m_dataExtras.insert(QStringLiteral("drawerTrash"), trash);
        emit drawersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::restoreDrawerItem(const QString& itemId, QJsonObject* extraOut, const QString& fallbackKey)
{
    QJsonArray trash = m_dataExtras.value(QStringLiteral("drawerTrash")).toArray();
    for (int i = 0; i < trash.size(); ++i) {
        const QJsonObject entry = trash[i].toObject();
        DrawerItem it = drawerItemFromJson(entry.value(QStringLiteral("item")).toObject());
        if (it.id != itemId) continue;
        if (findDrawerItem(itemId)) return false;
        // a mesma gaveta; se ela sumiu, uma do mesmo tipo; se não há, uma nova
        QString key = entry.value(QStringLiteral("drawerKey")).toString();
        if (!findDrawer(key)) {
            key = findDrawer(fallbackKey) ? fallbackKey : QString();
            if (key.isEmpty())
                for (const auto& d : m_drawers)
                    if (!it.elementType.isEmpty() && d.drawerElementType == it.elementType) { key = d.key; break; }
        }
        if (key.isEmpty()) {
            Drawer d;
            d.key = QStringLiteral("drawer_") + uid();
            const bool chr = it.elementType == QStringLiteral("character");
            d.title = chr ? tr("Personagens") : it.elementType == QStringLiteral("object") ? tr("Objetos") : tr("Restaurados");
            d.color = chr ? QStringLiteral("#ff4d4d") : QStringLiteral("#ff9f43");
            d.drawerElementType = it.elementType;
            d.drawerElementIcon = chr ? QStringLiteral("user") : QStringLiteral("cube");
            addDrawer(d);
            key = d.key;
        }
        if (const Drawer* d = findDrawer(key)) {
            bool folderOk = it.folderId.isEmpty();
            for (const auto& f : d->folders) if (f.id == it.folderId) folderOk = true;
            if (!folderOk) it.folderId.clear();
        }
        trash.removeAt(i);
        m_dataExtras.insert(QStringLiteral("drawerTrash"), trash);
        addDrawerItem(key, it);
        bool bondsBack = false;
        for (const auto& bv : entry.value(QStringLiteral("bonds")).toArray()) {
            const CharacterBond b = characterBondFromJson(bv.toObject());
            const QString other = b.fromItemId == itemId ? b.toItemId : b.fromItemId;
            if (!findDrawerItem(other)) continue;   // a outra ponta também precisa existir
            bool dup = false;
            for (const auto& x : m_characterBonds) if (x.id == b.id) dup = true;
            if (!dup) { m_characterBonds.append(b); bondsBack = true; }
        }
        if (bondsBack) emit characterBondsChanged();
        if (extraOut) *extraOut = entry.value(QStringLiteral("extra")).toObject();
        return true;
    }
    return false;
}

bool ProjectModel::removeDrawerFolder(const QString& drawerKey, const QString& folderId) {
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        // Bloqueia se tiver items ou subpastas dentro
        for (const auto& it : d.items) {
            if (it.folderId == folderId) return false;
        }
        for (const auto& f : d.folders) {
            if (f.parentId == folderId) return false;
        }
        for (int i = 0; i < d.folders.size(); ++i) {
            if (d.folders.at(i).id == folderId) {
                d.folders.removeAt(i);
                emit drawersChanged();
                return true;
            }
        }
    }
    return false;
}

bool ProjectModel::removeDrawer(const QString& drawerKey) {
    for (int i = 0; i < m_drawers.size(); ++i) {
        if (m_drawers.at(i).key != drawerKey) continue;
        // Só permite remover se vazia (sem items e sem folders)
        if (!m_drawers.at(i).items.isEmpty() || !m_drawers.at(i).folders.isEmpty()) return false;
        m_drawers.removeAt(i);
        emit drawersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::drawerIsEmpty(const QString& drawerKey) const {
    const Drawer* d = findDrawer(drawerKey);
    if (!d) return true;
    return d->items.isEmpty() && d->folders.isEmpty();
}

bool ProjectModel::updateDrawer(const QString& drawerKey, const QString& title, const QString& color,
                                const QString& iconId, const QString& elementType, const QString& elementIcon) {
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        bool changed = false;
        if (!title.isNull() && d.title != title) { d.title = title; changed = true; }
        if (!color.isNull() && d.color != color) { d.color = color; changed = true; }
        if (!iconId.isNull() && d.drawerIcon != iconId) { d.drawerIcon = iconId; changed = true; }
        if (!elementType.isNull() && d.drawerElementType != elementType) {
            d.drawerElementType = elementType;
            changed = true;
        }
        if (!elementIcon.isNull() && d.drawerElementIcon != elementIcon) {
            d.drawerElementIcon = elementIcon;
            changed = true;
        }
        if (changed) emit drawersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateDrawerItemHtml(const QString& itemId, const QString& html) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            if (!it.file.isEmpty()) return false; // file-backed não muda inline
            if (it.html == html && it.hasInlineHtml) return true;
            it.html = html;
            it.hasInlineHtml = true;
            return true;
        }
    }
    return false;
}

bool ProjectModel::updateDrawerItemSheet(const QString& itemId, const CharacterSheet& sheet) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            it.isSheet = true;
            it.sheet = sheet;
            emit drawerItemSheetChanged(itemId);
            return true;
        }
    }
    return false;
}

bool ProjectModel::updateDrawerItemMeta(const QString& itemId, const QString& title, const QString& role) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            bool changed = false;
            if (!title.isNull() && it.title != title) { it.title = title; changed = true; }
            if (it.role != role) { it.role = role; changed = true; }
            if (changed) emit drawersChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::updateDrawerItemConsistency(const QString& itemId, const QString& status,
                                               const QString& statusDetail, const QString& location) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            bool changed = false;
            if (it.charStatus != status)             { it.charStatus = status;             changed = true; }
            if (it.charStatusDetail != statusDetail) { it.charStatusDetail = statusDetail; changed = true; }
            if (it.charLocation != location)         { it.charLocation = location;         changed = true; }
            if (changed) emit drawersChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::updateDrawerItemTerritorios(const QString& itemId, const QString& origemTerritorioId,
                                               const QString& localAtualTerritorioId) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            bool changed = false;
            if (it.origemTerritorioId != origemTerritorioId) {
                it.origemTerritorioId = origemTerritorioId; changed = true;
            }
            if (it.localAtualTerritorioId != localAtualTerritorioId) {
                it.localAtualTerritorioId = localAtualTerritorioId; changed = true;
            }
            if (changed) emit drawersChanged();
            return true;
        }
    }
    return false;
}

void ProjectModel::clearTerritorioReferences(const QString& territorioId) {
    bool changed = false;
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.origemTerritorioId == territorioId)     { it.origemTerritorioId.clear();     changed = true; }
            if (it.localAtualTerritorioId == territorioId) { it.localAtualTerritorioId.clear(); changed = true; }
        }
    }
    if (changed) emit drawersChanged();
}

bool ProjectModel::setDrawerItemElement(const QString& itemId, const QString& elementType,
                                        const QString& elementIcon, const QString& elementId) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            bool changed = false;
            if (it.elementType != elementType) { it.elementType = elementType; changed = true; }
            if (it.elementIcon != elementIcon) { it.elementIcon = elementIcon; changed = true; }
            if (it.elementId != elementId)     { it.elementId = elementId;     changed = true; }
            if (changed) emit drawersChanged();
            return true;
        }
    }
    return false;
}

const DrawerItem* ProjectModel::findDrawerItem(const QString& itemId, QString* outDrawerKey) const {
    for (const auto& d : m_drawers) {
        for (const auto& it : d.items) {
            if (it.id == itemId) {
                if (outDrawerKey) *outDrawerKey = d.key;
                return &it;
            }
        }
    }
    return nullptr;
}

// ---- Grupos ----------------------------------------------------------------

const Group* ProjectModel::findGroup(const QString& id) const {
    for (const auto& g : m_groups)
        if (g.id == id) return &g;
    return nullptr;
}

void ProjectModel::setGroups(const QList<Group>& list) {
    m_groups = list;
    emit groupsChanged();
}

QString ProjectModel::addGroup(const QString& title, const QString& color, const QString& parentId, const QString& kind) {
    Group g;
    g.id    = uid();
    g.title = title;
    g.color = color;
    g.parentId = findGroup(parentId) ? parentId : QString();
    g.kind = kind == QLatin1String("social") ? kind : QStringLiteral("place");
    m_groups.append(g);
    emit groupsChanged();
    return g.id;
}

bool ProjectModel::setGroupParent(const QString& id, const QString& parentId) {
    if (id == parentId || (!parentId.isEmpty() && (!findGroup(parentId) || groupIsInside(parentId, id)))) return false;
    for (auto& g : m_groups) {
        if (g.id != id) continue;
        if (g.parentId == parentId) return false;
        g.parentId = parentId;
        emit groupsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::setGroupKind(const QString& id, const QString& kind) {
    const QString k = kind == QLatin1String("social") ? kind : QStringLiteral("place");
    for (auto& g : m_groups) {
        if (g.id != id || g.kind == k) continue;
        g.kind = k;
        // gente não é chão: ninguém "atua" num grupo social
        if (g.social()) for (auto& o : m_groups) o.actsIn.removeAll(id);
        emit groupsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::setGroupMap(const QString& id, bool map) {
    for (auto& g : m_groups) {
        if (g.id != id || g.map == map) continue;
        g.map = map;
        emit groupsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::setGroupActsIn(const QString& id, const QStringList& places) {
    for (auto& g : m_groups) {
        if (g.id != id) continue;
        QStringList clean;
        for (const QString& p : places) if (p != id && findGroup(p) && !clean.contains(p)) clean << p;
        if (clean == g.actsIn) return false;
        g.actsIn = clean;
        emit groupsChanged();
        return true;
    }
    return false;
}

QList<const Group*> ProjectModel::groupChildren(const QString& parentId) const {
    QList<const Group*> out;
    for (const auto& g : m_groups) {
        // pai que não existe mais = solto (projeto antigo, arquivo mexido à mão)
        const QString p = findGroup(g.parentId) ? g.parentId : QString();
        if (p == parentId) out << &g;
    }
    return out;
}

QList<const Group*> ProjectModel::groupPath(const QString& id) const {
    QList<const Group*> out;
    const Group* g = findGroup(id);
    while (g && out.size() < 64) {   // 64: trava contra ciclo vindo de arquivo
        if (out.contains(g)) break;
        out.prepend(g);
        g = findGroup(g->parentId);
    }
    return out;
}

bool ProjectModel::groupIsInside(const QString& id, const QString& ancestorId) const {
    for (const Group* g : groupPath(id)) if (g->id == ancestorId) return true;
    return false;
}

QString ProjectModel::groupPathText(const QString& id) const {
    QStringList names;
    for (const Group* g : groupPath(id)) names << g->title;
    return names.join(QStringLiteral(" › "));
}

QList<QPair<const Group*, int>> ProjectModel::groupTree() const {
    QList<QPair<const Group*, int>> out;
    QSet<QString> seen;
    std::function<void(const QString&, int)> walk = [&](const QString& parent, int depth) {
        for (const Group* g : groupChildren(parent)) {
            if (seen.contains(g->id)) continue;
            seen.insert(g->id);
            out.append({ g, depth });
            walk(g->id, depth + 1);
        }
    };
    walk(QString(), 0);
    // quem ficou de fora (ciclo vindo de arquivo) entra solto no fim
    for (const auto& g : m_groups) if (!seen.contains(g.id)) out.append({ &g, 0 });
    return out;
}

bool ProjectModel::updateGroup(const QString& id, const QString& title, const QString& color) {
    for (auto& g : m_groups) {
        if (g.id == id) {
            g.title = title;
            g.color = color;
            emit groupsChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::removeGroup(const QString& id) {
    int idx = -1;
    for (int i = 0; i < m_groups.size(); ++i)
        if (m_groups[i].id == id) { idx = i; break; }
    if (idx < 0) return false;
    const QString up = m_groups[idx].parentId;
    m_groups.removeAt(idx);
    // os filhos sobem um nível; quem atuava nele deixa de atuar
    for (auto& g : m_groups) {
        if (g.parentId == id) g.parentId = up;
        g.actsIn.removeAll(id);
    }
    // Limpa markerId de todos os itens/pastas que referenciavam este grupo
    for (auto& d : m_drawers) {
        for (auto& f : d.folders)
            if (f.markerId == id) f.markerId.clear();
        for (auto& it : d.items)
            if (it.markerId == id) it.markerId.clear();
    }
    emit groupsChanged();
    emit drawersChanged();
    return true;
}

bool ProjectModel::setDrawerItemGroup(const QString& itemId, const QString& groupId) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id == itemId) {
                it.markerId = groupId;
                emit drawersChanged();
                return true;
            }
        }
    }
    return false;
}

bool ProjectModel::setDrawerItemTags(const QString& itemId, const QStringList& tags) {
    for (auto& d : m_drawers) {
        for (auto& it : d.items) {
            if (it.id != itemId) continue;
            if (it.tags == tags) return false;
            it.tags = tags;
            emit drawersChanged();
            return true;
        }
    }
    return false;
}

QList<ProjectModel::ItemPlace> ProjectModel::drawerItemPlaces(const QStringList& ids) const {
    QList<ItemPlace> out;
    for (const auto& d : m_drawers)
        for (int i = 0; i < d.items.size(); ++i)
            if (ids.contains(d.items.at(i).id)) out.append({ d.key, i, d.items.at(i) });
    return out;
}

// Só devolve o que a seleção muda (gaveta, pasta, lugar na fila, grupo e tags): o nome, o
// texto ou a ficha mexidos nesse meio-tempo continuam como estão.
bool ProjectModel::restoreDrawerItemPlaces(const QList<ItemPlace>& places) {
    QList<ItemPlace> back;
    for (const ItemPlace& p : places) {
        if (!findDrawer(p.drawerKey)) continue;   // a gaveta de antes sumiu: o item fica onde está
        for (auto& d : m_drawers)
            for (int i = 0; i < d.items.size(); ++i) {
                if (d.items.at(i).id != p.item.id) continue;
                ItemPlace now{ p.drawerKey, p.index, d.items.takeAt(i) };
                now.item.folderId = p.item.folderId;
                now.item.markerId = p.item.markerId;
                now.item.tags = p.item.tags;
                back.append(now);
                break;
            }
    }
    if (back.isEmpty()) return false;
    std::stable_sort(back.begin(), back.end(), [](const ItemPlace& a, const ItemPlace& b) { return a.index < b.index; });
    for (ItemPlace& p : back)
        for (auto& d : m_drawers) {
            if (d.key != p.drawerKey) continue;
            bool folderOk = p.item.folderId.isEmpty();
            for (const auto& f : d.folders) if (f.id == p.item.folderId) folderOk = true;
            if (!folderOk) p.item.folderId.clear();
            d.items.insert(qBound(0, p.index, int(d.items.size())), p.item);
        }
    emit drawersChanged();
    return true;
}

bool ProjectModel::moveDrawerItems(const QStringList& ids, const QString& destDrawerKey, const QString& destFolderId) {
    int dest = -1;
    for (int i = 0; i < m_drawers.size(); ++i) if (m_drawers.at(i).key == destDrawerKey) dest = i;
    if (dest < 0) return false;
    bool changed = false;
    QList<DrawerItem> arriving;
    for (int di = 0; di < m_drawers.size(); ++di) {
        auto& items = m_drawers[di].items;
        for (int i = 0; i < items.size(); ++i) {
            if (!ids.contains(items.at(i).id)) continue;
            if (di == dest) {
                if (items.at(i).folderId == destFolderId) continue;
                items[i].folderId = destFolderId;
            } else {
                arriving.append(items.takeAt(i--));
                arriving.last().folderId = destFolderId;
            }
            changed = true;
        }
    }
    m_drawers[dest].items.append(arriving);
    if (changed) emit drawersChanged();
    return changed;
}

bool ProjectModel::reorderDrawerItems(const QString& drawerKey, const QStringList& ids, int targetIndex) {
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        QList<DrawerItem> moved, rest;
        int at = 0;
        for (int i = 0; i < d.items.size(); ++i) {
            if (ids.contains(d.items.at(i).id)) { moved.append(d.items.at(i)); continue; }
            if (i < targetIndex) ++at;
            rest.append(d.items.at(i));
        }
        if (moved.isEmpty()) return false;
        const QList<DrawerItem> next = rest.mid(0, at) + moved + rest.mid(at);
        bool same = true;
        for (int i = 0; i < next.size(); ++i) if (next.at(i).id != d.items.at(i).id) same = false;
        if (same) return true;
        d.items = next;
        emit drawersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::editDrawerItems(const QStringList& ids, const std::function<void(DrawerItem&)>& fn) {
    bool any = false;
    for (auto& d : m_drawers)
        for (auto& it : d.items)
            if (ids.contains(it.id)) { fn(it); any = true; }
    if (any) emit drawersChanged();
    return any;
}

bool ProjectModel::setDrawerFolderGroup(const QString& drawerKey, const QString& folderId, const QString& groupId) {
    for (auto& d : m_drawers) {
        if (d.key != drawerKey) continue;
        for (auto& f : d.folders) {
            if (f.id == folderId) {
                f.markerId = groupId;
                emit drawersChanged();
                return true;
            }
        }
    }
    return false;
}

// ---- CharacterBonds --------------------------------------------------------

QList<CharacterBond> ProjectModel::characterBondsForDrawer(const QString& drawerKey) const {
    QList<CharacterBond> out;
    for (const auto& b : m_characterBonds) {
        if (b.drawerKey == drawerKey) out.append(b);
    }
    return out;
}

QList<CharacterBond> ProjectModel::characterBondsForItem(const QString& itemId) const {
    QList<CharacterBond> out;
    if (itemId.isEmpty()) return out;
    for (const auto& b : m_characterBonds) {
        if (b.fromItemId == itemId || b.toItemId == itemId) out.append(b);
    }
    return out;
}

QString ProjectModel::addCharacterBond(const QString& drawerKey, const QString& fromItemId,
                                       const QString& toItemId, const QString& type,
                                       const QString& description, const QString& color) {
    if (drawerKey.isEmpty() || fromItemId.isEmpty() || toItemId.isEmpty()) return QString();
    if (fromItemId == toItemId) return QString();
    // Não duplica: se já existe um bond ligando esses dois itens nesta gaveta
    // (independente da direção), retorna o id existente.
    for (const auto& b : m_characterBonds) {
        if (b.drawerKey != drawerKey) continue;
        if ((b.fromItemId == fromItemId && b.toItemId == toItemId) ||
            (b.fromItemId == toItemId && b.toItemId == fromItemId)) {
            return b.id;
        }
    }
    CharacterBond b;
    b.id = ProjectModel::uid();
    b.drawerKey = drawerKey;
    b.fromItemId = fromItemId;
    b.toItemId = toItemId;
    b.type = type;
    b.description = description;
    b.color = color.isEmpty() ? QStringLiteral("#4a9eff") : color;
    m_characterBonds.append(b);
    emit characterBondsChanged();
    return b.id;
}

bool ProjectModel::updateCharacterBond(const QString& bondId, const QString& type,
                                       const QString& description, const QString& color) {
    for (auto& b : m_characterBonds) {
        if (b.id != bondId) continue;
        bool changed = false;
        if (b.type != type) { b.type = type; changed = true; }
        if (b.description != description) { b.description = description; changed = true; }
        const QString newColor = color.isEmpty() ? b.color : color;
        if (b.color != newColor) { b.color = newColor; changed = true; }
        if (changed) emit characterBondsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::removeCharacterBond(const QString& bondId) {
    for (int i = 0; i < m_characterBonds.size(); ++i) {
        if (m_characterBonds.at(i).id == bondId) {
            m_characterBonds.removeAt(i);
            emit characterBondsChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::restoreCharacterBond(const CharacterBond& b) {
    if (b.id.isEmpty() || !findDrawerItem(b.fromItemId) || !findDrawerItem(b.toItemId)) return false;
    for (const auto& x : m_characterBonds) if (x.id == b.id) return false;
    m_characterBonds.append(b);
    emit characterBondsChanged();
    return true;
}

void ProjectModel::removeBondsForItem(const QString& itemId) {
    const int before = m_characterBonds.size();
    m_characterBonds.erase(std::remove_if(m_characterBonds.begin(), m_characterBonds.end(),
        [&](const CharacterBond& b) { return b.fromItemId == itemId || b.toItemId == itemId; }),
        m_characterBonds.end());
    if (m_characterBonds.size() != before) emit characterBondsChanged();
}

void ProjectModel::removeBondsForDrawer(const QString& drawerKey) {
    const int before = m_characterBonds.size();
    m_characterBonds.erase(std::remove_if(m_characterBonds.begin(), m_characterBonds.end(),
        [&](const CharacterBond& b) { return b.drawerKey == drawerKey; }),
        m_characterBonds.end());
    if (m_characterBonds.size() != before) emit characterBondsChanged();
}

const CharacterBond* ProjectModel::findCharacterBond(const QString& bondId) const {
    for (const auto& b : m_characterBonds) {
        if (b.id == bondId) return &b;
    }
    return nullptr;
}

void ProjectModel::addManuscript(const Manuscript& manuscript) {
    m_manuscripts.append(manuscript);
    emit manuscriptsChanged();
}

bool ProjectModel::updateManuscriptTitle(const QString& id, const QString& title) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        if (m.title == title) return true;
        m.title = title;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateManuscriptStoryStart(const QString& id, const QString& marker) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        if (m.storyStartMarker == marker) return true;
        m.storyStartMarker = marker;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateManuscriptSynopsis(const QString& id, const QString& synopsis) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        if (m.synopsis == synopsis) return true;
        m.synopsis = synopsis;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::setManuscriptParts(const QString& id, const QList<ManuscriptPart>& parts) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        m.parts = parts;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::setManuscriptVignette(const QString& id, const QString& family) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        if (m.vignette == family) return true;
        m.vignette = family;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateManuscriptCover(const QString& id, const QString& coverDataUrl) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        if (m.coverDataUrl == coverDataUrl) return true;
        m.coverDataUrl = coverDataUrl;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

const Manuscript* ProjectModel::findManuscript(const QString& id) const {
    for (const auto& m : m_manuscripts) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

bool ProjectModel::removeManuscript(const QString& id) {
    int idx = -1;
    for (int i = 0; i < m_manuscripts.size(); ++i) {
        if (m_manuscripts.at(i).id == id) { idx = i; break; }
    }
    if (idx < 0) return false;
    m_manuscripts.removeAt(idx);
    // Remove todos os capítulos deste manuscrito.
    for (int i = m_chapters.size() - 1; i >= 0; --i) {
        if (m_chapters.at(i).manuscriptId == id) m_chapters.removeAt(i);
    }
    if (m_activeManuscriptId == id) m_activeManuscriptId.clear();
    if (!m_activeManuscriptId.isEmpty()) {
        bool found = false;
        for (const auto& m : m_manuscripts) { if (m.id == m_activeManuscriptId) { found = true; break; } }
        if (!found) m_activeManuscriptId.clear();
    }
    emit chaptersChanged();
    emit manuscriptsChanged();
    return true;
}

void ProjectModel::addChapter(const Chapter& chapter) {
    Chapter c = chapter;
    if (c.file.isEmpty() && !c.id.isEmpty()) {
        c.file = chapterDefaultFile(c.manuscriptId, c.id);
    }
    if (c.order == 0) {
        int maxOrder = 0;
        for (const auto& existing : m_chapters) {
            if (existing.manuscriptId == c.manuscriptId && existing.order > maxOrder) {
                maxOrder = existing.order;
            }
        }
        c.order = maxOrder + 1;
    }
    m_chapters.append(c);
    emit chaptersChanged();
}

bool ProjectModel::updateChapterScenes(const QString& chapterId, const QList<Scene>& scenes) {
    for (auto& c : m_chapters) {
        if (c.id == chapterId) {
            if (c.scenes.size() == scenes.size()) {
                bool same = true;
                for (int i = 0; i < scenes.size(); ++i) {
                    if (c.scenes[i].id != scenes[i].id || c.scenes[i].order != scenes[i].order) {
                        same = false; break;
                    }
                }
                if (same) return true;
            }
            c.scenes = scenes;
            emit chaptersChanged();
            return true;
        }
    }
    return false;
}

bool ProjectModel::reassignChapterManuscript(const QString& chapterId, const QString& newManuscriptId) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.manuscriptId == newManuscriptId) return true;
        c.manuscriptId = newManuscriptId;
        c.file = chapterDefaultFile(newManuscriptId, chapterId);
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterTitle(const QString& chapterId, const QString& title) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.title == title) return true;
        c.title = title;
        emit chaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterTimeMarker(const QString& chapterId, const QString& marker) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.timeMarker == marker) return true;
        c.timeMarker = marker;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterSummary(const QString& chapterId, const QString& summary) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.summary == summary) return true;
        c.summary = summary;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterPovOther(const QString& chapterId, bool value) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.povOther == value) return true;
        c.povOther = value;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterType(const QString& chapterId, const QString& type, const QString& typeLabel) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.type == type && c.typeLabel == typeLabel) return true;
        c.type = type;
        c.typeLabel = typeLabel;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::removeChapter(const QString& chapterId) {
    for (int i = 0; i < m_chapters.size(); ++i) {
        if (m_chapters.at(i).id != chapterId) continue;
        const QString msId = m_chapters.at(i).manuscriptId;
        m_chapters.removeAt(i);
        // Re-numerar a ordem dos capítulos restantes do mesmo manuscrito.
        int n = 1;
        for (auto& c : m_chapters) {
            if (c.manuscriptId == msId) { c.order = n++; }
        }
        if (m_activeChapterId == chapterId) m_activeChapterId.clear();
        emit chaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::reorderChapter(const QString& chapterId, int targetIndex) {
    // Reordena entre os capítulos do mesmo manuscrito.
    int srcIdx = -1;
    QString msId;
    for (int i = 0; i < m_chapters.size(); ++i) {
        if (m_chapters.at(i).id == chapterId) {
            srcIdx = i;
            msId = m_chapters.at(i).manuscriptId;
            break;
        }
    }
    if (srcIdx < 0) return false;

    // Lista de índices globais dos capítulos do manuscrito, na ordem atual.
    QList<int> indicesInMs;
    for (int i = 0; i < m_chapters.size(); ++i) {
        if (m_chapters.at(i).manuscriptId == msId) indicesInMs.append(i);
    }
    const int posInMs = indicesInMs.indexOf(srcIdx);
    if (posInMs < 0) return false;

    if (targetIndex < 0) targetIndex = 0;
    if (targetIndex > indicesInMs.size()) targetIndex = indicesInMs.size();
    if (posInMs < targetIndex) --targetIndex;
    if (posInMs == targetIndex) return true;

    Chapter moved = m_chapters.takeAt(srcIdx);
    // Após remover, recomputa onde inserir no array global.
    int globalInsertPos;
    if (targetIndex >= indicesInMs.size() - 1) {
        // Inserir depois do último cap do manuscrito.
        int lastIdx = -1;
        for (int i = 0; i < m_chapters.size(); ++i) {
            if (m_chapters.at(i).manuscriptId == msId) lastIdx = i;
        }
        globalInsertPos = lastIdx + 1;
    } else {
        // Pegar o targetIndex-ésimo cap do manuscrito no array recalculado.
        int seen = 0;
        globalInsertPos = m_chapters.size();
        for (int i = 0; i < m_chapters.size(); ++i) {
            if (m_chapters.at(i).manuscriptId == msId) {
                if (seen == targetIndex) { globalInsertPos = i; break; }
                ++seen;
            }
        }
    }
    m_chapters.insert(globalInsertPos, moved);

    // Re-numerar a ordem dos capítulos do manuscrito.
    int n = 1;
    for (auto& c : m_chapters) {
        if (c.manuscriptId == msId) c.order = n++;
    }
    emit chaptersChanged();
    return true;
}

bool ProjectModel::updateSceneTitle(const QString& chapterId, int sceneIndex, const QString& title) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        if (c.scenes[sceneIndex].title == title) return true;
        c.scenes[sceneIndex].title = title;
        emit chaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateSceneTimeMarker(const QString& chapterId, int sceneIndex, const QString& marker) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        if (c.scenes[sceneIndex].timeMarker == marker) return true;
        c.scenes[sceneIndex].timeMarker = marker;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateSceneSummary(const QString& chapterId, int sceneIndex, const QString& summary) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        if (c.scenes[sceneIndex].summary == summary) return true;
        c.scenes[sceneIndex].summary = summary;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateScenePovOther(const QString& chapterId, int sceneIndex, bool value) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        if (c.scenes[sceneIndex].povOther == value) return true;
        c.scenes[sceneIndex].povOther = value;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterPov(const QString& chapterId, const QString& elementId) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.pov == elementId) return true;
        c.pov = elementId;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterVignette(const QString& chapterId, const QString& family) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.vignette == family) return true;
        c.vignette = family;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterVignetteImage(const QString& chapterId, const QString& dataUrl) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.vignetteImage == dataUrl) return true;
        c.vignetteImage = dataUrl;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterBackground(const QString& chapterId, const PageBackground& bg) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.background == bg) return true;
        c.background = bg;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateSceneBackground(const QString& chapterId, int sceneIndex, const PageBackground& bg) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        if (c.scenes[sceneIndex].background == bg) return true;
        c.scenes[sceneIndex].background = bg;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateManuscriptBackground(const QString& id, const PageBackground& bg) {
    for (auto& m : m_manuscripts) {
        if (m.id != id) continue;
        if (m.background == bg) return true;
        m.background = bg;
        emit manuscriptsChanged();
        return true;
    }
    return false;
}

PageBackground ProjectModel::effectiveBackground(const QString& chapterId, int sceneIndex) const {
    const Chapter* c = findChapter(chapterId);
    if (!c) return PageBackground();
    // "nenhum" volta como "none" (e não vazio): quem chama sabe que é pra não
    // cair no fundo do tema
    PageBackground none;
    none.mode = QStringLiteral("none");
    if (sceneIndex >= 0 && sceneIndex < c->scenes.size()) {
        const PageBackground& s = c->scenes[sceneIndex].background;
        if (s.isSet()) return s;
        if (s.mode == QLatin1String("none")) return none;
    }
    if (c->background.isSet()) return c->background;
    if (c->background.mode == QLatin1String("none")) return none;
    if (const Manuscript* m = findManuscript(c->manuscriptId)) return m->background;
    return PageBackground();
}

bool ProjectModel::updateChapterVignetteColor(const QString& chapterId, const QString& color) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.vignetteColor == color) return true;
        c.vignetteColor = color;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateChapterStatus(const QString& chapterId, const QString& status) {
    if (!status.isEmpty() && findWorkStatusLabel(status).isEmpty()) return false;
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (c.status == status) return true;
        c.status = status;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::updateSceneStatus(const QString& chapterId, int sceneIndex, const QString& status) {
    if (!status.isEmpty() && findWorkStatusLabel(status).isEmpty()) return false;
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        if (c.scenes[sceneIndex].status == status) return true;
        c.scenes[sceneIndex].status = status;
        notifyChaptersChanged();
        return true;
    }
    return false;
}

bool ProjectModel::moveSceneMetaToChapter(const QString& srcChapterId, int srcIndex,
                                          const QString& dstChapterId, int dstIndex) {
    if (srcChapterId == dstChapterId) return false; // reorder interno tem caminho próprio

    Chapter* src = nullptr;
    Chapter* dst = nullptr;
    for (auto& c : m_chapters) {
        if (c.id == srcChapterId) src = &c;
        else if (c.id == dstChapterId) dst = &c;
    }
    if (!src || !dst) return false;
    if (srcIndex < 0 || srcIndex >= src->scenes.size()) return false;

    // Último pedaço do capítulo de origem: mover deixaria o capítulo sem
    // nenhuma cena, estado que o resto do app não espera (todo capítulo tem ao
    // menos a cena implícita que é o texto inteiro). Quem chama trata como
    // recusa e não mexe no HTML.
    if (src->scenes.size() <= 1) return false;

    Scene moved = src->scenes.takeAt(srcIndex);

    // Convenção do app (ver buildScenesFromHtml): capítulo sem delimitador
    // "----" tem ZERO cenas, não uma. Se a origem ficou com uma só, o texto
    // restante volta a ser o capítulo inteiro e a lista tem que esvaziar —
    // manter uma cena órfã aqui faria a próxima reconstrução a partir do HTML
    // discordar do modelo. O metadado dessa cena remanescente se perde, igual
    // ao que já acontece hoje quando o usuário apaga o "----" na mão.
    if (src->scenes.size() == 1) src->scenes.clear();

    // No destino vale o inverso: um capítulo monolítico (zero cenas) que
    // recebe uma cena passa a ter DUAS — a que chegou mais o texto que já
    // estava lá, que deixa de ser implícito e vira cena de verdade.
    if (dst->scenes.isEmpty()) {
        Scene existing;
        existing.id = uid();
        existing.title = tr("Cena 1");
        dst->scenes.append(existing);
    }

    const int insertAt = qBound(0, dstIndex, dst->scenes.size());
    dst->scenes.insert(insertAt, moved);

    for (int i = 0; i < src->scenes.size(); ++i) src->scenes[i].order = i;
    for (int i = 0; i < dst->scenes.size(); ++i) dst->scenes[i].order = i;

    notifyChaptersChanged();
    return true;
}

void ProjectModel::notifyChaptersChanged() {
    if (m_batching) { m_batchChaptersDirty = true; return; }
    emit chaptersChanged();
}

void ProjectModel::beginBatchUpdate() {
    m_batching = true;
    m_batchChaptersDirty = false;
}

void ProjectModel::endBatchUpdate() {
    m_batching = false;
    if (m_batchChaptersDirty) {
        m_batchChaptersDirty = false;
        emit chaptersChanged();
    }
}

const Chapter* ProjectModel::findChapter(const QString& chapterId) const {
    for (const auto& c : m_chapters) {
        if (c.id == chapterId) return &c;
    }
    return nullptr;
}

const Scene* ProjectModel::findScene(const QString& chapterId, int sceneIndex) const {
    const Chapter* ch = findChapter(chapterId);
    if (!ch || sceneIndex < 0 || sceneIndex >= ch->scenes.size()) return nullptr;
    return &ch->scenes.at(sceneIndex);
}

QString ProjectModel::createSceneVariation(const QString& chapterId, int sceneIndex, const QString& label) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return QString();
        Scene& scene = c.scenes[sceneIndex];

        Variation v;
        v.id = ProjectModel::uid();
        v.label = label.isEmpty() ? QStringLiteral("Variação %1").arg(scene.variations.size() + 1) : label;
        v.isPrimary = scene.variations.isEmpty();
        scene.variations.append(v);
        if (scene.activeVariationId.isEmpty() || scene.variations.size() == 1) {
            scene.activeVariationId = v.id;
        }
        emit chaptersChanged();
        return v.id;
    }
    return QString();
}

bool ProjectModel::switchActiveVariation(const QString& chapterId, int sceneIndex, const QString& variationId) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        Scene& scene = c.scenes[sceneIndex];
        for (const auto& v : scene.variations) {
            if (v.id == variationId) {
                if (scene.activeVariationId == variationId) return true;
                scene.activeVariationId = variationId;
                emit chaptersChanged();
                return true;
            }
        }
        return false;
    }
    return false;
}

bool ProjectModel::setPrimaryVariation(const QString& chapterId, int sceneIndex, const QString& variationId) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        Scene& scene = c.scenes[sceneIndex];
        bool found = false;
        for (auto& v : scene.variations) {
            v.isPrimary = (v.id == variationId);
            if (v.isPrimary) found = true;
        }
        if (found) emit chaptersChanged();
        return found;
    }
    return false;
}

bool ProjectModel::removeVariation(const QString& chapterId, int sceneIndex, const QString& variationId) {
    for (auto& c : m_chapters) {
        if (c.id != chapterId) continue;
        if (sceneIndex < 0 || sceneIndex >= c.scenes.size()) return false;
        Scene& scene = c.scenes[sceneIndex];
        if (scene.variations.size() <= 1) return false; // não permite remover a única
        const bool wasActive = (scene.activeVariationId == variationId);
        const bool wasPrimary = std::any_of(scene.variations.cbegin(), scene.variations.cend(),
            [&](const Variation& v) { return v.id == variationId && v.isPrimary; });
        const int before = scene.variations.size();
        scene.variations.erase(std::remove_if(scene.variations.begin(), scene.variations.end(),
            [&](const Variation& v) { return v.id == variationId; }), scene.variations.end());
        if (scene.variations.size() == before) return false;

        if (wasActive) scene.activeVariationId = scene.variations.first().id;
        if (wasPrimary) scene.variations.first().isPrimary = true;
        emit chaptersChanged();
        return true;
    }
    return false;
}

QList<Scene> ProjectModel::buildScenesFromHtml(const QString& html, const QList<Scene>& existing) {
    const int segmentCount = SceneUtils::countSceneDelimiters(html) + 1;
    if (segmentCount <= 1) return {};
    QList<Scene> scenes;
    scenes.reserve(segmentCount);
    for (int i = 0; i < segmentCount; ++i) {
        if (i < existing.size()) {
            Scene s = existing.at(i);
            s.order = i;
            scenes.append(s);
        } else {
            Scene s;
            s.id = ProjectModel::uid();
            s.title = tr("Cena %1").arg(i + 1);
            s.order = i;
            scenes.append(s);
        }
    }
    return scenes;
}

QJsonObject ProjectModel::toJson() const {
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("projectName"), m_projectName.isEmpty() ? QStringLiteral("Projeto") : m_projectName);
    if (!m_projectType.isEmpty() && m_projectType != QStringLiteral("book"))
        root.insert(QStringLiteral("projectType"), m_projectType);

    QJsonArray chapters;
    int idx = 0;
    for (const auto& c : m_chapters) {
        chapters.append(chapterToJson(c, idx + 1));
        ++idx;
    }
    root.insert(QStringLiteral("chapters"), chapters);

    QJsonArray drawers;
    for (const auto& d : m_drawers) drawers.append(drawerToJson(d));
    root.insert(QStringLiteral("drawers"), drawers);

    root.insert(QStringLiteral("settings"), m_settings);
    root.insert(QStringLiteral("ui"), m_ui);

    QJsonObject data = m_dataExtras;
    QJsonArray manuscripts;
    for (const auto& m : m_manuscripts) manuscripts.append(manuscriptToJson(m));
    data.insert(QStringLiteral("manuscripts"), manuscripts);
    data.insert(QStringLiteral("activeManuscriptId"), stringOrNull(m_activeManuscriptId));
    data.insert(QStringLiteral("activeChapterId"), stringOrNull(m_activeChapterId));

    // Vínculos entre personagens — compat 1:1 com Mira 1 (data.characterBonds,
    // array plano com 7 campos por bond).
    QJsonArray bonds;
    for (const auto& b : m_characterBonds) bonds.append(characterBondToJson(b));
    data.insert(QStringLiteral("characterBonds"), bonds);

    // Grupos — compat Mira 1: data.markers [{ id, title, color }]
    QJsonArray markers;
    for (const auto& g : m_groups) markers.append(groupToJson(g));
    data.insert(QStringLiteral("markers"), markers);

    root.insert(QStringLiteral("data"), data);

    return root;
}

void ProjectModel::loadFromJson(const QJsonObject& root) {
    m_projectName = jsonString(root.value(QStringLiteral("projectName")));
    if (m_projectName.isEmpty()) m_projectName = jsonString(root.value(QStringLiteral("name")));
    m_projectType = root.contains(QStringLiteral("projectType"))
        ? jsonString(root.value(QStringLiteral("projectType"))) : QStringLiteral("book");

    m_chapters.clear();
    const QJsonArray chapters = root.value(QStringLiteral("chapters")).toArray();
    for (const auto& cv : chapters) m_chapters.append(chapterFromJson(cv.toObject()));

    m_drawers.clear();
    const QJsonArray drawers = root.value(QStringLiteral("drawers")).toArray();
    for (const auto& dv : drawers) m_drawers.append(drawerFromJson(dv.toObject()));

    m_settings = root.value(QStringLiteral("settings")).toObject();
    m_ui = root.value(QStringLiteral("ui")).toObject();

    QJsonObject data = root.value(QStringLiteral("data")).toObject();

    // Migração: versões antigas salvavam wordCounter em data.wordCounter;
    // versões novas usam settings.wordCounter. Copia entradas de progress
    // que ainda não existem no destino (operação idempotente).
    {
        const QJsonObject dataWc      = data.value(QStringLiteral("wordCounter")).toObject();
        const QJsonObject dataProgress = dataWc.value(QStringLiteral("progress")).toObject();
        if (!dataProgress.isEmpty()) {
            QJsonObject settingsWc      = m_settings.value(QStringLiteral("wordCounter")).toObject();
            QJsonObject settingsProgress = settingsWc.value(QStringLiteral("progress")).toObject();
            bool changed = false;
            for (const QString& key : dataProgress.keys()) {
                if (!settingsProgress.contains(key)) {
                    settingsProgress.insert(key, dataProgress.value(key));
                    changed = true;
                }
            }
            if (changed) {
                settingsWc.insert(QStringLiteral("progress"), settingsProgress);
                m_settings.insert(QStringLiteral("wordCounter"), settingsWc);
            }
        }
    }
    m_manuscripts.clear();
    const QJsonArray manuscripts = data.value(QStringLiteral("manuscripts")).toArray();
    for (const auto& mv : manuscripts) m_manuscripts.append(manuscriptFromJson(mv.toObject()));
    m_activeManuscriptId = jsonStringOrEmpty(data.value(QStringLiteral("activeManuscriptId")));
    recoverOrphanManuscripts();
    if (!m_activeManuscriptId.isEmpty() && !findManuscript(m_activeManuscriptId))
        m_activeManuscriptId.clear();
    if (m_activeManuscriptId.isEmpty() && !m_manuscripts.isEmpty())
        m_activeManuscriptId = m_manuscripts.first().id;
    m_activeChapterId = jsonStringOrEmpty(data.value(QStringLiteral("activeChapterId")));

    m_characterBonds.clear();
    const QJsonArray bonds = data.value(QStringLiteral("characterBonds")).toArray();
    for (const auto& bv : bonds) m_characterBonds.append(characterBondFromJson(bv.toObject()));

    m_groups.clear();
    const QJsonArray markers = data.value(QStringLiteral("markers")).toArray();
    for (const auto& mv : markers) m_groups.append(groupFromJson(mv.toObject()));

    QJsonObject extras = data;
    extras.remove(QStringLiteral("manuscripts"));
    extras.remove(QStringLiteral("activeManuscriptId"));
    extras.remove(QStringLiteral("activeChapterId"));
    extras.remove(QStringLiteral("characterBonds"));
    extras.remove(QStringLiteral("markers"));
    m_dataExtras = extras;

    emit projectNameChanged();
    emit manuscriptsChanged();
    emit chaptersChanged();
    emit drawersChanged();
    emit activeManuscriptChanged();
    emit activeChapterChanged();
    emit settingsChanged();
    emit uiChanged();
    emit groupsChanged();
    emit characterBondsChanged();
    emit loaded();
}

// Capítulo cujo manuscriptId não existe em data.manuscripts fica órfão: o
// texto está inteiro no disco, mas nenhuma tela lista, e o usuário conclui
// que perdeu o livro (o projeto Blake ficou assim de abril a setembro). Aqui
// o manuscrito é recriado com o MESMO id, então os caminhos de arquivo dos
// capítulos continuam valendo. Se o ativo era um manuscrito sem capítulo
// (fantasma), o recuperado com mais capítulos assume.
void ProjectModel::recoverOrphanManuscripts() {
    QStringList orphanIds;
    QHash<QString, int> chapterCount;
    for (const Chapter& c : m_chapters) {
        if (c.manuscriptId.isEmpty()) continue;
        ++chapterCount[c.manuscriptId];
        if (!findManuscript(c.manuscriptId) && !orphanIds.contains(c.manuscriptId))
            orphanIds.append(c.manuscriptId);
    }
    if (orphanIds.isEmpty()) return;

    const bool onlyOne = m_manuscripts.isEmpty() && orphanIds.size() == 1;
    for (const QString& id : orphanIds) {
        Manuscript m;
        m.id = id;
        m.title = onlyOne ? m_projectName : tr("Manuscrito recuperado");
        m_manuscripts.append(m);
        qWarning() << "ProjectModel: manuscrito" << id << "recriado para"
                   << chapterCount.value(id) << "capítulo(s) órfão(s)";
    }

    if (chapterCount.value(m_activeManuscriptId) == 0) {
        QString best = orphanIds.first();
        for (const QString& id : orphanIds)
            if (chapterCount.value(id) > chapterCount.value(best)) best = id;
        m_activeManuscriptId = best;
    }
}

void ProjectModel::clear() {
    m_projectName.clear();
    m_manuscripts.clear();
    m_chapters.clear();
    m_drawers.clear();
    m_groups.clear();
    m_characterBonds.clear();
    m_activeManuscriptId.clear();
    m_activeChapterId.clear();
    m_settings = QJsonObject();
    m_ui = QJsonObject();
    m_dataExtras = QJsonObject();
    emit projectNameChanged();
    emit manuscriptsChanged();
    emit chaptersChanged();
    emit drawersChanged();
    emit activeManuscriptChanged();
    emit activeChapterChanged();
    emit settingsChanged();
    emit uiChanged();
    emit characterBondsChanged();
}

QString ProjectModel::uid() {
    static const char alphabet[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    constexpr int alen = sizeof(alphabet) - 1;
    QString out;
    out.reserve(9);
    auto* rng = QRandomGenerator::global();
    for (int i = 0; i < 9; ++i) {
        out.append(QLatin1Char(alphabet[rng->bounded(alen)]));
    }
    return out;
}

QString ProjectModel::chapterDefaultFile(const QString& manuscriptId, const QString& chapterId) {
    if (!manuscriptId.isEmpty()) {
        return QStringLiteral("content/manuscripts/ms_%1/chapters/ch_%2.html")
            .arg(manuscriptId, chapterId);
    }
    return QStringLiteral("content/chapters/ch_%1.html").arg(chapterId);
}

QList<ChapterType> ProjectModel::chapterTypes() {
    return {
        { QStringLiteral("chapter"),   tr("Capítulo") },
        { QStringLiteral("prologue"),  tr("Prólogo") },
        { QStringLiteral("epilogue"),  tr("Epílogo") },
        { QStringLiteral("interlude"), tr("Interlúdio") },
    };
}

QList<WorkStatus> ProjectModel::workStatuses() {
    // Mesma regra de chapterTypes(): nada de static local, senão os tr()
    // travam no idioma do primeiro chamador do processo.
    return {
        { QStringLiteral("draft"),   tr("Rascunho"), Theme::accentWarning() },
        { QStringLiteral("revised"), tr("Revisado"), Theme::accentInfo() },
        { QStringLiteral("final"),   tr("Final"),    Theme::accentSuccess() },
    };
}

QString ProjectModel::findWorkStatusLabel(const QString& id) {
    if (id.isEmpty()) return QString();
    for (const auto& st : workStatuses())
        if (st.id == id) return st.label;
    return QString();
}

QString ProjectModel::findWorkStatusColor(const QString& id) {
    if (id.isEmpty()) return QString();
    for (const auto& st : workStatuses())
        if (st.id == id) return st.color;
    return QString();
}

QString ProjectModel::findChapterTypeLabel(const QString& id) {
    // Não cachear a lista traduzida: os tr() dentro de chapterTypes() têm que
    // ser reavaliados a cada chamada, senão travam no idioma do primeiro
    // chamador do processo (uma lista static local só roda a inicialização
    // uma vez). O catálogo tem 4 itens fixos — custo irrelevante. Retorna
    // por valor, não ponteiro: um ponteiro pra dentro desta lista local
    // ficaria pendurado assim que a função retornasse.
    const QList<ChapterType> types = chapterTypes();
    for (const auto& t : types) {
        if (t.id == id) return t.label;
    }
    return QString();
}

QString ProjectModel::chapterTypeName(const Chapter& chapter) const {
    if (chapter.type == QStringLiteral("custom")) {
        const QString lbl = chapter.typeLabel.trimmed();
        return lbl.isEmpty() ? tr("Outro") : lbl;
    }
    // Roteiro (07/12): o capítulo comum vira "Sequência" (o mesmo nome que o
    // import do .fountain já dá). Prólogo, epílogo e interlúdio ficam.
    if (isScreenplay() && (chapter.type.isEmpty() || chapter.type == QStringLiteral("chapter")))
        return tr("Sequência");
    const QString label = findChapterTypeLabel(chapter.type);
    return label.isEmpty() ? tr("Capítulo") : label;
}

QString ProjectModel::chapterBucketKey(const Chapter& chapter) const {
    const QString typeId = chapter.type.isEmpty() ? QStringLiteral("chapter") : chapter.type;
    if (typeId != QStringLiteral("custom")) return typeId;
    // Tipos "custom" com rótulos diferentes ("Nota do Autor" vs "Apêndice")
    // não devem compartilhar numeração — a chave usa o texto do rótulo.
    return QStringLiteral("custom:") + chapterTypeName(chapter).toLower();
}

int ProjectModel::bucketPosition(const Chapter& probe, const QString& excludeId) const {
    const QString typeId = probe.type.isEmpty() ? QStringLiteral("chapter") : probe.type;
    const QString bucketKey = chapterBucketKey(probe);

    QList<const Chapter*> bucket;
    for (const auto& c : m_chapters) {
        if (!excludeId.isEmpty() && c.id == excludeId) continue;
        if (c.manuscriptId != probe.manuscriptId) continue;
        if (chapterBucketKey(c) == bucketKey) bucket.append(&c);
    }
    bucket.append(&probe);

    // "chapter" sempre numerado, mesmo sozinho (comportamento anterior preservado).
    // Tipos especiais só ganham número a partir da segunda ocorrência.
    if (bucket.size() <= 1 && typeId != QStringLiteral("chapter")) return 0;

    std::sort(bucket.begin(), bucket.end(),
              [](const Chapter* a, const Chapter* b) { return a->order < b->order; });
    for (int i = 0; i < bucket.size(); ++i) {
        if (bucket.at(i) == &probe) return i + 1;
    }
    return 0; // inalcançável — probe está sempre no bucket
}

int ProjectModel::chapterNumberInBucket(const Chapter& chapter) const {
    return bucketPosition(chapter, chapter.id);
}

QString ProjectModel::toRomanNumeral(int n) {
    if (n <= 0) return QString::number(n);
    static const QList<QPair<int, QLatin1String>> table = {
        { 1000, QLatin1String("M") },  { 900, QLatin1String("CM") },
        { 500,  QLatin1String("D") },  { 400, QLatin1String("CD") },
        { 100,  QLatin1String("C") },  { 90,  QLatin1String("XC") },
        { 50,   QLatin1String("L") },  { 40,  QLatin1String("XL") },
        { 10,   QLatin1String("X") },  { 9,   QLatin1String("IX") },
        { 5,    QLatin1String("V") },  { 4,   QLatin1String("IV") },
        { 1,    QLatin1String("I") },
    };
    QString result;
    for (const auto& [value, symbol] : table) {
        while (n >= value) { result += symbol; n -= value; }
    }
    return result;
}

bool ProjectModel::romanChapterNumbers() const {
    const auto v = m_settings.value(QStringLiteral("romanChapterNumbers"));
    if (v.isUndefined() || v.isNull()) return false;
    return v.toBool(false);
}

void ProjectModel::setRomanChapterNumbers(bool enabled) {
    if (romanChapterNumbers() == enabled) return;
    m_settings.insert(QStringLiteral("romanChapterNumbers"), enabled);
    emit settingsChanged();
}

QString ProjectModel::chapterDisplayLabel(const Chapter& chapter) const {
    const int n = chapterNumberInBucket(chapter);
    const QString baseLabel = chapterTypeName(chapter);
    if (n <= 0) return baseLabel;
    const QString numText = romanChapterNumbers() ? toRomanNumeral(n) : QString::number(n);
    return QStringLiteral("%1 %2").arg(baseLabel, numText);
}

QString ProjectModel::chapterDisplayLabel(const QString& chapterId) const {
    const Chapter* c = findChapter(chapterId);
    return c ? chapterDisplayLabel(*c) : QString();
}

QString ProjectModel::chapterNumberLabel(const Chapter& chapter) const {
    const int n = chapterNumberInBucket(chapter);
    if (n <= 0) return QString();
    return romanChapterNumbers() ? toRomanNumeral(n) : QString::number(n);
}

QString ProjectModel::previewChapterDisplayLabel(const QString& manuscriptId, const QString& type,
                                                  const QString& typeLabel, const QString& excludeChapterId) const {
    Chapter probe;
    probe.manuscriptId = manuscriptId;
    probe.type = type.isEmpty() ? QStringLiteral("chapter") : type;
    probe.typeLabel = typeLabel;

    const Chapter* existing = excludeChapterId.isEmpty() ? nullptr : findChapter(excludeChapterId);
    if (existing) {
        // Edição: usa a posição real do capítulo (order), pra simular "e se
        // eu trocasse o tipo agora" sem mudar onde ele está na sequência.
        probe.id = existing->id;
        probe.order = existing->order;
    } else {
        // Criação: novo capítulo sempre entra no fim do manuscrito.
        int maxOrder = 0;
        for (const auto& c : m_chapters)
            if (c.manuscriptId == manuscriptId && c.order > maxOrder) maxOrder = c.order;
        probe.order = maxOrder + 1;
    }

    const QString baseLabel = chapterTypeName(probe);
    const int n = bucketPosition(probe, excludeChapterId);
    if (n <= 0) return baseLabel;
    const QString numText = romanChapterNumbers() ? toRomanNumeral(n) : QString::number(n);
    return QStringLiteral("%1 %2").arg(baseLabel, numText);
}

QString ProjectModel::characterSheetToHtml(const CharacterSheet& sheet, const QString& name,
                                           const QString& aliases, const QString& imageDataUrl) {
    // Extrai o conteúdo de <body> de um html completo (o QTextEdit gera doc inteiro).
    auto innerBody = [](const QString& full) -> QString {
        const int bs = full.indexOf(QLatin1String("<body"), 0, Qt::CaseInsensitive);
        if (bs < 0) return full;
        const int gt = full.indexOf(QLatin1Char('>'), bs);
        const int be = full.lastIndexOf(QLatin1String("</body>"), -1, Qt::CaseInsensitive);
        if (gt < 0 || be < 0) return full;
        return full.mid(gt + 1, be - gt - 1);
    };
    QString h;
    if (!imageDataUrl.isEmpty())
        h += QStringLiteral("<p><img src=\"%1\" width=\"210\"></p>").arg(imageDataUrl);
    if (!name.isEmpty())
        h += QStringLiteral("<h2>%1</h2>").arg(name.toHtmlEscaped());
    if (!aliases.isEmpty())
        h += QStringLiteral("<p><i>%1</i></p>").arg(aliases.toHtmlEscaped());
    for (const SheetField& f : sheet.fields) {
        const QString label = f.label.toHtmlEscaped();
        if (f.kind == QStringLiteral("data")) {
            h += QStringLiteral("<p><b>%1:</b> %2</p>").arg(label, f.value.toHtmlEscaped());
        } else {
            h += QStringLiteral("<p><b>%1</b></p>").arg(label);
            const QString body = innerBody(f.value).trimmed();
            h += body.isEmpty() ? QStringLiteral("<p></p>") : body;
        }
    }
    return h;
}

QJsonObject ProjectModel::characterSheetToJson(const CharacterSheet& sheet) {
    return ::characterSheetToJson(sheet);
}

CharacterSheet ProjectModel::characterSheetFromJson(const QJsonObject& obj) {
    return ::characterSheetFromJson(obj);
}

CharacterSheet ProjectModel::defaultElementSheet(const QString& elementType)
{
    if (elementType == QStringLiteral("character")) return defaultCharacterSheet();
    CharacterSheet s;
    s.layout = QStringLiteral("prontuario");
    auto add = [&s](const QString& label, const QString& kind) {
        SheetField f;
        f.id = ProjectModel::uid();
        f.label = label;
        f.kind = kind;
        f.column = kind == QStringLiteral("data") ? QStringLiteral("left") : QStringLiteral("right");
        f.order = s.fields.size();
        s.fields.append(f);
    };
    if (elementType == QStringLiteral("setting")) {
        add(tr("Tipo de lugar"), QStringLiteral("data"));
        add(tr("Localização"), QStringLiteral("data"));
        add(tr("Atmosfera"), QStringLiteral("text"));
        add(tr("Descrição Geral"), QStringLiteral("text"));
        add(tr("História e marcas"), QStringLiteral("text"));
    } else if (elementType == QStringLiteral("object")) {
        add(tr("Tipo de objeto"), QStringLiteral("data"));
        add(tr("Origem"), QStringLiteral("data"));
        add(tr("Com quem está"), QStringLiteral("data"));
        add(tr("Estado atual"), QStringLiteral("data"));
        add(tr("Traço distintivo"), QStringLiteral("data"));
        add(tr("Aparência e presença"), QStringLiteral("text"));
        add(tr("Uso e limites"), QStringLiteral("text"));
        add(tr("História e vínculos"), QStringLiteral("text"));
        add(tr("Importância na história"), QStringLiteral("text"));
    }
    return s;
}

CharacterSheet ProjectModel::defaultCharacterSheet() {
    CharacterSheet s;
    s.columns = 2;
    auto add = [&s](const QString& label, const QString& kind, const QString& column) {
        SheetField f;
        f.id = ProjectModel::uid();
        f.label = label;
        f.kind = kind;
        f.column = column;
        f.order = s.fields.size();
        s.fields.append(f);
    };
    // Dados básicos (coluna esquerda) — nome/apelido/foto vêm do Element vinculado.
    add(tr("Idade"),        QStringLiteral("data"), QStringLiteral("left"));
    add(tr("Origem"),       QStringLiteral("data"), QStringLiteral("left"));
    add(tr("Gênero"),       QStringLiteral("data"), QStringLiteral("left"));
    add(tr("Estado civil"), QStringLiteral("data"), QStringLiteral("left"));
    add(tr("Ocupação"),     QStringLiteral("data"), QStringLiteral("left"));
    // Blocos narrativos (coluna direita).
    add(tr("História"),         QStringLiteral("text"), QStringLiteral("right"));
    add(tr("Conexões"),         QStringLiteral("text"), QStringLiteral("right"));
    add(tr("Função narrativa"), QStringLiteral("text"), QStringLiteral("right"));
    add(tr("Desenvolvimento"),  QStringLiteral("text"), QStringLiteral("right"));
    return s;
}
