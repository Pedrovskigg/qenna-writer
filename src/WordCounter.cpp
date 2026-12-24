#include "WordCounter.h"
#include "Exporter.h"

#include "CrashLogger.h"
#include "DocCache.h"
#include "EditorHost.h"
#include "ProjectModel.h"
#include "ProjectStorage.h"
#include "SceneUtils.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSettings>
#include <QTextDocument>
#include <QTimer>
#include <limits>

namespace {

constexpr qint64 kGoalDayMs = 24LL * 60 * 60 * 1000;
constexpr int kTimeTickMs = 1000;
constexpr int kCursorIdleMs = 4000;
constexpr int kDeltaMaxMs = 5000;
constexpr int kGlobalRefreshMs = 3000;

const QString kUnifiedGoalKey = QStringLiteral("wordCounter/unifiedGoal");
const QString kUnifiedSeededKey = QStringLiteral("wordCounter/unifiedSeeded");
const QString kUnifiedDataKey = QStringLiteral("wordCounter/unifiedData");

QString stripTagsAndEntities(const QString& html) {
    static const QRegularExpression styleBlockRe(
        QStringLiteral("<style\\b[^>]*>.*?</style\\s*>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression scriptBlockRe(
        QStringLiteral("<script\\b[^>]*>.*?</script\\s*>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression commentRe(
        QStringLiteral("<!--.*?-->"),
        QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression tagRe(QStringLiteral("<[^>]*>"));
    static const QRegularExpression entityRe(QStringLiteral("&[#A-Za-z0-9]+;"));
    QString text = html;
    text.replace(styleBlockRe, QStringLiteral(" "));
    text.replace(scriptBlockRe, QStringLiteral(" "));
    text.replace(commentRe, QStringLiteral(" "));
    text.replace(tagRe, QStringLiteral(" "));
    text.replace(entityRe, QStringLiteral(" "));
    return text;
}

QString dateKey(const QDateTime& dt) {
    return dt.toString(QStringLiteral("yyyy-MM-dd"));
}

QString dateKey(qint64 epochMs) {
    return dateKey(QDateTime::fromMSecsSinceEpoch(epochMs));
}

// Início da janela de 24h "atual", encadeando a partir de storedStartAt em vez
// de cair pra data-calendário real assim que uma janela expira. Sem isso, ficar
// mais de 24h sem escrever fazia o dia "pular" pra hoje (real), sumindo com a
// janela intermediária que ainda nem tinha vencido — e junto o streak, que
// olhava pra essa janela fantasma como se já tivesse falhado.
qint64 currentWindowStart(qint64 storedStartAt, qint64 now) {
    if (storedStartAt <= 0) return now;
    const qint64 elapsed = now - storedStartAt;
    if (elapsed < kGoalDayMs) return storedStartAt;
    const qint64 periods = elapsed / kGoalDayMs;
    return storedStartAt + periods * kGoalDayMs;
}

}

QJsonObject WordCounterSettings::toJson() const {
    QJsonObject o;
    o.insert(QStringLiteral("scope"), scope);
    o.insert(QStringLiteral("goalScope"), goalScope);
    o.insert(QStringLiteral("goalType"), goalType);
    o.insert(QStringLiteral("goalTargetWords"), goalTargetWords);
    o.insert(QStringLiteral("goalTargetMinutes"), goalTargetMinutes);
    o.insert(QStringLiteral("goalDayStartAt"), goalDayStartAt);
    o.insert(QStringLiteral("goalDayKey"), goalDayKey);
    o.insert(QStringLiteral("progress"), progress);
    o.insert(QStringLiteral("offDays"), offDays);
    o.insert(QStringLiteral("offDayEvery"), offDayEvery);
    o.insert(QStringLiteral("offDayEveryChangedAt"), offDayEveryChangedAt);
    o.insert(QStringLiteral("folgasEarnedAtChange"), folgasEarnedAtChange);
    o.insert(QStringLiteral("compactSlot1"), compactSlot1);
    o.insert(QStringLiteral("compactSlot1Scope"), compactSlot1Scope);
    o.insert(QStringLiteral("compactSlot2"), compactSlot2);
    o.insert(QStringLiteral("compactSlot2Scope"), compactSlot2Scope);
    o.insert(QStringLiteral("compactShowGoalBar"), compactShowGoalBar);
    return o;
}

WordCounterSettings WordCounterSettings::fromJson(const QJsonObject& o) {
    WordCounterSettings s;
    if (o.contains(QStringLiteral("scope"))) s.scope = o.value(QStringLiteral("scope")).toString(s.scope);
    if (o.contains(QStringLiteral("goalScope"))) s.goalScope = o.value(QStringLiteral("goalScope")).toString(s.goalScope);
    if (o.contains(QStringLiteral("goalType"))) s.goalType = o.value(QStringLiteral("goalType")).toString(s.goalType);
    s.goalTargetWords = o.value(QStringLiteral("goalTargetWords")).toInt(s.goalTargetWords);
    s.goalTargetMinutes = o.value(QStringLiteral("goalTargetMinutes")).toInt(s.goalTargetMinutes);
    if (o.contains(QStringLiteral("goalDayStartAt"))) s.goalDayStartAt = static_cast<qint64>(o.value(QStringLiteral("goalDayStartAt")).toDouble(0));
    s.goalDayKey = o.value(QStringLiteral("goalDayKey")).toString();
    s.progress = o.value(QStringLiteral("progress")).toObject();
    s.offDays = o.value(QStringLiteral("offDays")).toObject();
    s.offDayEvery = o.value(QStringLiteral("offDayEvery")).toInt(7);
    s.offDayEveryChangedAt = o.value(QStringLiteral("offDayEveryChangedAt")).toString();
    s.folgasEarnedAtChange = o.value(QStringLiteral("folgasEarnedAtChange")).toInt(0);
    s.compactSlot1 = o.value(QStringLiteral("compactSlot1")).toString(s.compactSlot1);
    s.compactSlot1Scope = o.value(QStringLiteral("compactSlot1Scope")).toString(s.compactSlot1Scope);
    s.compactSlot2 = o.value(QStringLiteral("compactSlot2")).toString(s.compactSlot2);
    s.compactSlot2Scope = o.value(QStringLiteral("compactSlot2Scope")).toString(s.compactSlot2Scope);
    s.compactShowGoalBar = o.value(QStringLiteral("compactShowGoalBar")).toBool(true);
    return s;
}

int WordCounter::countWordsInPlain(const QString& text) {
    if (text.isEmpty()) return 0;
    int count = 0;
    bool inWord = false;
    for (const QChar& ch : text) {
        const bool isWordChar = ch.isLetterOrNumber() || ch == QLatin1Char('\'') || ch == QChar(0x2019);
        if (isWordChar) {
            if (!inWord) { inWord = true; ++count; }
        } else {
            inWord = false;
        }
    }
    return count;
}

int WordCounter::countWordsInHtml(const QString& html) {
    if (html.isEmpty()) return 0;
    return countWordsInPlain(stripTagsAndEntities(html));
}

int WordCounter::countCharsInHtml(const QString& html) {
    if (html.isEmpty()) return 0;
    QString plain = stripTagsAndEntities(html);
    static const QRegularExpression wsRe(QStringLiteral("\\s+"));
    plain.replace(wsRe, QStringLiteral(" "));
    return plain.trimmed().size();
}

WordCounter::WordCounter(ProjectModel* model, DocCache* cache, EditorHost* host, QObject* parent)
    : QObject(parent)
    , m_model(model)
    , m_cache(cache)
    , m_host(host)
    , m_emitDebounce(new QTimer(this))
    , m_globalRefreshTimer(new QTimer(this))
    , m_timeTickTimer(new QTimer(this))
{
    m_emitDebounce->setSingleShot(true);
    m_emitDebounce->setInterval(250);

    m_screenplayPagesTimer = new QTimer(this);
    m_screenplayPagesTimer->setSingleShot(true);
    m_screenplayPagesTimer->setInterval(1500);
    connect(m_screenplayPagesTimer, &QTimer::timeout, this, [this]() {
        if (m_screenplayPagesDirty) recountScreenplayPages();
    });
    connect(m_emitDebounce, &QTimer::timeout, this, &WordCounter::emitChange);

    m_globalRefreshTimer->setInterval(kGlobalRefreshMs);
    connect(m_globalRefreshTimer, &QTimer::timeout, this, &WordCounter::refreshGlobalIfChanged);

    m_timeTickTimer->setInterval(kTimeTickMs);
    connect(m_timeTickTimer, &QTimer::timeout, this, &WordCounter::onTimeTick);
    m_timeTickTimer->start();

    if (m_cache) {
        connect(m_cache, &DocCache::contentChanged, this, &WordCounter::onCacheContentChanged);
    }
    if (m_model) {
        connect(m_model, &ProjectModel::chaptersChanged, this, &WordCounter::onChaptersChanged);
        connect(m_model, &ProjectModel::drawersChanged, this, &WordCounter::onDrawersChanged);
        connect(m_model, &ProjectModel::loaded, this, &WordCounter::onProjectLoaded);
        connect(m_model, &ProjectModel::settingsChanged, this, [this]() { loadSettingsFromModel(); });
    }
    if (m_host) {
        connect(m_host, &EditorHost::contentFlushed, this, &WordCounter::onEditorContentFlushed);
    }

    loadSettingsFromModel();
}

void WordCounter::setProjectRoot(const QString& root) {
    m_root = root;
    m_screenplayPages = -1;
    m_chapterCounts.clear();
    m_itemCounts.clear();
    m_chapterCharCounts.clear();
    m_itemCharCounts.clear();
    m_chapterSheets.clear();
    m_itemSheets.clear();
    m_goalWordSnapshot.clear();
    scheduleEmit();
}

void WordCounter::onCacheContentChanged(const QString& key) {
    if (key.startsWith(QStringLiteral("ch:"))) {
        m_screenplayPagesDirty = true;
        if (m_screenplayPagesTimer->isActive()) m_screenplayPagesTimer->start();
        const int secondColon = key.indexOf(QLatin1Char(':'), 3);
        if (secondColon > 0) {
            const QString chId = key.mid(secondColon + 1);
            m_chapterCounts.remove(chId);
            m_chapterCharCounts.remove(chId);
            m_chapterSheets.remove(chId);
        }
    } else if (key.startsWith(QStringLiteral("it:"))) {
        const QString itemId = key.mid(3);
        m_itemCounts.remove(itemId);
        m_itemCharCounts.remove(itemId);
        m_itemSheets.remove(itemId);
    }
    scheduleEmit();
}

void WordCounter::onChaptersChanged() {
    m_screenplayPagesDirty = true;
    scheduleEmit();
}

void WordCounter::onDrawersChanged() {
    if (m_model) {
        auto sweep = [this](QHash<QString,int>& hash) {
            for (auto it = hash.begin(); it != hash.end(); ) {
                const QString id = it.key();
                const DrawerItem* item = m_model->findDrawerItem(id);
                if (!item || (item->file.isEmpty() && item->hasInlineHtml)) {
                    it = hash.erase(it);
                } else {
                    ++it;
                }
            }
        };
        sweep(m_itemCounts);
        sweep(m_itemCharCounts);
        sweep(m_itemSheets);
    }
    scheduleEmit();
}

void WordCounter::onProjectLoaded() {
    m_screenplayPages = -1;
    m_chapterCounts.clear();
    m_itemCounts.clear();
    m_chapterCharCounts.clear();
    m_itemCharCounts.clear();
    m_chapterSheets.clear();
    m_itemSheets.clear();
    m_goalWordSnapshot.clear();
    loadSettingsFromModel();
    scheduleEmit();
}

void WordCounter::scheduleEmit() {
    if (!m_emitDebounce->isActive()) m_emitDebounce->start();
}

void WordCounter::emitChange() {
    emit countsChanged();
}

QString WordCounter::chapterHtml(const QString& chapterId) const {
    if (!m_model) return QString();
    const Chapter* ch = m_model->findChapter(chapterId);
    if (!ch) return QString();
    const QString key = DocCache::chapterKey(ch->manuscriptId, ch->id);
    if (m_cache && m_cache->has(key)) return m_cache->get(key);
    if (!m_root.isEmpty() && !ch->file.isEmpty()) {
        bool ok = false;
        const QString html = ProjectStorage::readChapter(m_root, ch->file, &ok);
        return ok ? html : QString();
    }
    return QString();
}

QString WordCounter::itemHtml(const QString& itemId) const {
    if (!m_model) return QString();
    const DrawerItem* item = m_model->findDrawerItem(itemId);
    if (!item) return QString();
    // Ficha: conta só o que o usuário escreveu (valores dos campos), não os
    // rótulos fixos (Idade, História...) nem nome/foto vindos do Element.
    // Extrai texto plano de cada campo (o html dos blocos traz <style>/CSS que
    // o strip por regex contaria como palavras).
    if (item->isSheet) {
        QString text;
        for (const SheetField& f : item->sheet.fields) {
            if (f.value.isEmpty()) continue;
            if (f.kind == QStringLiteral("text")) {
                QTextDocument doc;
                doc.setHtml(f.value);
                text += doc.toPlainText();
            } else {
                text += f.value;
            }
            text += QLatin1Char(' ');
        }
        return text;
    }
    const QString key = DocCache::itemKey(itemId);
    if (m_cache && m_cache->has(key)) return m_cache->get(key);
    if (!item->file.isEmpty() && !m_root.isEmpty()) {
        const QString absPath = ProjectStorage::joinPath(m_root, item->file);
        bool ok = false;
        const QString html = ProjectStorage::readText(absPath, &ok);
        return ok ? html : QString();
    }
    return item->hasInlineHtml ? item->html : QString();
}

int WordCounter::countScene(const QString& chapterId, int sceneIndex) const {
    const QString chHtml = chapterHtml(chapterId);
    const QString segment = SceneUtils::getSceneHtml(chHtml, sceneIndex);
    const int n = countWordsInHtml(segment);
    return m_excludedWords ? qMax(0, n - m_excludedWords(chapterId, sceneIndex)) : n;
}

void WordCounter::setExcludedWordsProvider(std::function<int(const QString&, int)> provider)
{
    m_excludedWords = std::move(provider);
    refreshExclusions();
}

void WordCounter::refreshExclusions()
{
    m_chapterCounts.clear();
    scheduleEmit();
}

int WordCounter::countChapter(const QString& chapterId) const {
    auto it = m_chapterCounts.constFind(chapterId);
    if (it != m_chapterCounts.constEnd()) return it.value();
    const QString html = chapterHtml(chapterId);
    int n = countWordsInHtml(html);
    if (m_excludedWords) n = qMax(0, n - m_excludedWords(chapterId, -1));
    m_chapterCounts.insert(chapterId, n);
    return n;
}

int WordCounter::countManuscript(const QString& manuscriptId) const {
    if (!m_model) return 0;
    int total = 0;
    for (const auto& ch : m_model->chapters()) {
        if (ch.manuscriptId == manuscriptId) total += countChapter(ch.id);
    }
    return total;
}

int WordCounter::countItem(const QString& itemId) const {
    auto it = m_itemCounts.constFind(itemId);
    if (it != m_itemCounts.constEnd()) return it.value();
    const QString html = itemHtml(itemId);
    const int n = countWordsInHtml(html);
    m_itemCounts.insert(itemId, n);
    return n;
}

int WordCounter::countDrawer(const QString& drawerKey) const {
    if (!m_model) return 0;
    const Drawer* d = m_model->findDrawer(drawerKey);
    if (!d) return 0;
    int total = 0;
    for (const auto& item : d->items) total += countItem(item.id);
    return total;
}

int WordCounter::countProject() const {
    if (!m_model) return 0;
    int total = 0;
    for (const auto& ch : m_model->chapters()) total += countChapter(ch.id);
    for (const auto& d : m_model->drawers())
        for (const auto& item : d.items) total += countItem(item.id);
    return total;
}

int WordCounter::countProjectChars() const {
    if (!m_model) return 0;
    int total = 0;
    for (const auto& ch : m_model->chapters()) {
        auto it = m_chapterCharCounts.constFind(ch.id);
        if (it != m_chapterCharCounts.constEnd()) total += it.value();
        else {
            const int n = countCharsInHtml(chapterHtml(ch.id));
            m_chapterCharCounts.insert(ch.id, n);
            total += n;
        }
    }
    for (const auto& d : m_model->drawers())
        for (const auto& item : d.items) {
            auto it = m_itemCharCounts.constFind(item.id);
            if (it != m_itemCharCounts.constEnd()) total += it.value();
            else {
                const int n = countCharsInHtml(itemHtml(item.id));
                m_itemCharCounts.insert(item.id, n);
                total += n;
            }
        }
    return total;
}

void WordCounter::setActiveSheetItem(const QString& itemId) {
    // Invalida o cache do item (atual e novo) pra forçar recontagem do conteúdo.
    if (!m_activeSheetItem.isEmpty()) {
        m_itemCounts.remove(m_activeSheetItem);
        m_itemCharCounts.remove(m_activeSheetItem);
    }
    m_activeSheetItem = itemId;
    if (!itemId.isEmpty()) {
        m_itemCounts.remove(itemId);
        m_itemCharCounts.remove(itemId);
    }
    emit countsChanged();
}

int WordCounter::countActiveScopeWords() const {
    if (!m_model) return 0;
    // Ficha aberta: o contador reflete a ficha enquanto ela está em foco.
    if (!m_activeSheetItem.isEmpty()) return countItem(m_activeSheetItem);
    const QString sc = m_settings.scope;
    if (sc == QStringLiteral("active") && m_host) {
        const auto vm = m_host->viewMode();
        switch (vm.type) {
        case EditorHost::SceneDoc: return countScene(vm.chapterId, vm.sceneIndex);
        case EditorHost::ChapterDoc: return countChapter(vm.chapterId);
        case EditorHost::DrawerDoc: return countItem(vm.itemId);
        case EditorHost::BookDoc: return countManuscript(vm.manuscriptId);   // o livro inteiro aberto
        default: return 0;
        }
    }
    if (sc == QStringLiteral("drawers")) {
        int total = 0;
        for (const auto& d : m_model->drawers())
            for (const auto& item : d.items) total += countItem(item.id);
        return total;
    }
    if (sc == QStringLiteral("all")) return countProject();
    // default: "manuscript" — todos os chapters
    int total = 0;
    for (const auto& ch : m_model->chapters()) total += countChapter(ch.id);
    return total;
}

int WordCounter::countActiveScopeChars() const {
    if (!m_model) return 0;
    if (!m_activeSheetItem.isEmpty()) return countCharsInHtml(itemHtml(m_activeSheetItem));
    const QString sc = m_settings.scope;
    auto charsForChapter = [this](const QString& chId) -> int {
        auto it = m_chapterCharCounts.constFind(chId);
        if (it != m_chapterCharCounts.constEnd()) return it.value();
        const int n = countCharsInHtml(chapterHtml(chId));
        m_chapterCharCounts.insert(chId, n);
        return n;
    };
    auto charsForItem = [this](const QString& id) -> int {
        auto it = m_itemCharCounts.constFind(id);
        if (it != m_itemCharCounts.constEnd()) return it.value();
        const int n = countCharsInHtml(itemHtml(id));
        m_itemCharCounts.insert(id, n);
        return n;
    };
    if (sc == QStringLiteral("active") && m_host) {
        const auto vm = m_host->viewMode();
        switch (vm.type) {
        case EditorHost::SceneDoc: {
            const QString seg = SceneUtils::getSceneHtml(chapterHtml(vm.chapterId), vm.sceneIndex);
            return countCharsInHtml(seg);
        }
        case EditorHost::ChapterDoc: return charsForChapter(vm.chapterId);
        case EditorHost::DrawerDoc: return charsForItem(vm.itemId);
        case EditorHost::BookDoc: {
            int total = 0;
            for (const Chapter* ch : m_model->orderedChaptersForManuscript(vm.manuscriptId)) total += charsForChapter(ch->id);
            return total;
        }
        default: return 0;
        }
    }
    if (sc == QStringLiteral("drawers")) {
        int total = 0;
        for (const auto& d : m_model->drawers())
            for (const auto& item : d.items) total += charsForItem(item.id);
        return total;
    }
    if (sc == QStringLiteral("all")) return countProjectChars();
    int total = 0;
    for (const auto& ch : m_model->chapters()) total += charsForChapter(ch.id);
    return total;
}

void WordCounter::loadSettingsFromModel() {
    if (!m_model) return;
    // Snapshot do progresso do dia ativo ANTES de recarregar, só pra detectar
    // se a recarga (disparada por qualquer settingsChanged do projeto, não só
    // por mudança do próprio contador) fez o progresso de hoje regredir.
    // Suspeita de bug real (relato do usuário: meta zera no meio da escrita,
    // longe da virada de dia) — vira breadcrumb condicional em vez de log
    // sempre, porque loadSettingsFromModel roda a cada settingsChanged do
    // projeto inteiro (fonte comum de ruído, ex. corretor ortográfico).
    const QString prevKey = m_settings.goalDayKey;
    const int prevWords = m_settings.progress.value(prevKey).toObject()
        .value(QStringLiteral("words")).toInt(0);

    const QJsonObject all = m_model->settings();
    const QJsonObject wc = all.value(QStringLiteral("wordCounter")).toObject();
    m_settings = WordCounterSettings::fromJson(wc);
    // Roteiro se mede em página: quem nunca mexeu nos espaços do contador vê
    // páginas na frente e palavras do lado.
    if (m_model->isScreenplay() && !wc.contains(QStringLiteral("compactSlot1"))) {
        m_settings.compactSlot1 = QStringLiteral("pages");
        m_settings.compactSlot2 = QStringLiteral("words");
    }
    // Semeia offDayEveryChangedAt com hoje (lock começa a partir de agora pra projetos antigos)
    if (m_settings.offDayEveryChangedAt.isEmpty()) {
        m_settings.offDayEveryChangedAt = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd"));
    }

    if (!prevKey.isEmpty()) {
        const int newWords = m_settings.progress.value(prevKey).toObject()
            .value(QStringLiteral("words")).toInt(0);
        if (newWords < prevWords) {
            CrashLogger::log(QStringLiteral(
                "WordCounter::loadSettingsFromModel REGRESSAO dia=%1 antes=%2 depois=%3 wcVazio=%4")
                .arg(prevKey).arg(prevWords).arg(newWords).arg(wc.isEmpty() ? "sim" : "nao"));
        }
    }

    refreshUnifiedState();

    emit settingsChanged();
    scheduleEmit();
}

void WordCounter::writeSettingsToModel() {
    if (!m_model) return;
    m_model->setWordCounterSettings(m_settings.toJson());
}

WordCounterSettings WordCounter::settings() const {
    if (!m_unifiedEnabled) return m_settings;
    // Campos "de meta" vêm do armazém global; scope/compactSlot* (cosméticos,
    // por projeto) continuam vindo de m_settings.
    WordCounterSettings s = m_settings;
    s.goalScope = m_globalSettings.goalScope;
    s.goalType = m_globalSettings.goalType;
    s.goalTargetWords = m_globalSettings.goalTargetWords;
    s.goalTargetMinutes = m_globalSettings.goalTargetMinutes;
    s.goalDayStartAt = m_globalSettings.goalDayStartAt;
    s.goalDayKey = m_globalSettings.goalDayKey;
    s.progress = m_globalSettings.progress;
    s.offDays = m_globalSettings.offDays;
    s.offDayEvery = m_globalSettings.offDayEvery;
    s.offDayEveryChangedAt = m_globalSettings.offDayEveryChangedAt;
    s.folgasEarnedAtChange = m_globalSettings.folgasEarnedAtChange;
    return s;
}

WordCounterSettings& WordCounter::activeGoal() {
    return m_unifiedEnabled ? m_globalSettings : m_settings;
}

const WordCounterSettings& WordCounter::activeGoal() const {
    return m_unifiedEnabled ? m_globalSettings : m_settings;
}

void WordCounter::persistGoalSettings() {
    if (m_unifiedEnabled) writeGlobalGoalSettings();
    else writeSettingsToModel();
}

void WordCounter::loadGlobalGoalSettings() {
    const QString json = QSettings().value(kUnifiedDataKey).toString();
    if (json.isEmpty()) { m_globalSettings = WordCounterSettings(); return; }
    m_globalSettings = WordCounterSettings::fromJson(
        QJsonDocument::fromJson(json.toUtf8()).object());
}

void WordCounter::writeGlobalGoalSettings() {
    QSettings qs;
    qs.setValue(kUnifiedDataKey, QString::fromUtf8(
        QJsonDocument(m_globalSettings.toJson()).toJson(QJsonDocument::Compact)));
    qs.sync();
}

void WordCounter::refreshUnifiedState() {
    QSettings qs;
    const bool enabled = qs.value(kUnifiedGoalKey, false).toBool();
    m_unifiedEnabled = enabled;
    if (enabled) {
        loadGlobalGoalSettings();
        if (!m_globalRefreshTimer->isActive()) m_globalRefreshTimer->start();
    } else if (m_globalRefreshTimer->isActive()) {
        m_globalRefreshTimer->stop();
    }
}

void WordCounter::refreshGlobalIfChanged() {
    if (!m_unifiedEnabled) return;
    const QString currentJson = QString::fromUtf8(
        QJsonDocument(m_globalSettings.toJson()).toJson(QJsonDocument::Compact));
    const QString diskJson = QSettings().value(kUnifiedDataKey).toString();
    if (diskJson == currentJson) return; // nada mudou (nem por outro processo, nem por nós)
    loadGlobalGoalSettings();
    emit settingsChanged();
    emit progressChanged();
    scheduleEmit();
}

void WordCounter::setUnifiedGoalEnabled(bool on) {
    if (on == m_unifiedEnabled) return;
    QSettings qs;
    if (on) {
        loadGlobalGoalSettings();
        if (!qs.value(kUnifiedSeededKey, false).toBool()) {
            // Primeira vez que a meta unificada é ligada em qualquer projeto:
            // semeia o armazém global com a meta/progresso ATUAL deste projeto,
            // em vez de começar do zero (evita a sensação de perder progresso
            // só por ativar o toggle).
            m_globalSettings.goalScope = m_settings.goalScope;
            m_globalSettings.goalType = m_settings.goalType;
            m_globalSettings.goalTargetWords = m_settings.goalTargetWords;
            m_globalSettings.goalTargetMinutes = m_settings.goalTargetMinutes;
            m_globalSettings.goalDayStartAt = m_settings.goalDayStartAt;
            m_globalSettings.goalDayKey = m_settings.goalDayKey;
            m_globalSettings.progress = m_settings.progress;
            m_globalSettings.offDays = m_settings.offDays;
            m_globalSettings.offDayEvery = m_settings.offDayEvery;
            m_globalSettings.offDayEveryChangedAt = m_settings.offDayEveryChangedAt;
            m_globalSettings.folgasEarnedAtChange = m_settings.folgasEarnedAtChange;
            writeGlobalGoalSettings();
            qs.setValue(kUnifiedSeededKey, true);
        }
        m_globalRefreshTimer->start();
    } else {
        m_globalRefreshTimer->stop();
    }
    m_unifiedEnabled = on;
    qs.setValue(kUnifiedGoalKey, on);
    emit settingsChanged();
    emit progressChanged();
    scheduleEmit();
}

void WordCounter::setScope(const QString& scope) {
    if (m_settings.scope == scope) return;
    m_settings.scope = scope;
    writeSettingsToModel();
    emit settingsChanged();
    scheduleEmit();
}

void WordCounter::setGoalScope(const QString& goalScope) {
    if (activeGoal().goalScope == goalScope) return;
    activeGoal().goalScope = goalScope;
    persistGoalSettings();
    emit settingsChanged();
}

void WordCounter::setGoalType(const QString& goalType) {
    if (activeGoal().goalType == goalType) return;
    activeGoal().goalType = goalType;
    persistGoalSettings();
    emit settingsChanged();
}

void WordCounter::setGoalTargetWords(int words) {
    if (activeGoal().goalTargetWords == words) return;
    activeGoal().goalTargetWords = words;
    persistGoalSettings();
    emit settingsChanged();
}

void WordCounter::setGoalTargetMinutes(int minutes) {
    if (activeGoal().goalTargetMinutes == minutes) return;
    activeGoal().goalTargetMinutes = minutes;
    persistGoalSettings();
    emit settingsChanged();
}

void WordCounter::ensureCurrentDayKey() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    WordCounterSettings& g = activeGoal();
    // Dia rolante de 24h, encadeado: se ficou mais de uma janela sem escrever,
    // avança pro início da janela ATUAL (múltiplo de 24h a partir da âncora
    // original), não pra "agora" — senão a janela intermediária nunca fica
    // registrada e o streak enxerga um buraco que nem chegou a vencer ainda.
    const qint64 windowStart = currentWindowStart(g.goalDayStartAt, now);
    if (windowStart != g.goalDayStartAt) {
        g.goalDayStartAt = windowStart;
        g.goalDayKey = dateKey(windowStart);
    }
}

QString WordCounter::currentGoalDayKey() const {
    const WordCounterSettings& g = activeGoal();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    return dateKey(currentWindowStart(g.goalDayStartAt, now));
}

qint64 WordCounter::currentGoalDayStartAt() const {
    const WordCounterSettings& g = activeGoal();
    return currentWindowStart(g.goalDayStartAt, QDateTime::currentMSecsSinceEpoch());
}

qint64 WordCounter::goalDayRemainingMs() const {
    const WordCounterSettings& g = activeGoal();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 windowStart = currentWindowStart(g.goalDayStartAt, now);
    return qMax<qint64>(0, (windowStart + kGoalDayMs) - now);
}

int WordCounter::progressWords() const {
    const QString key = currentGoalDayKey();
    const QJsonObject today = activeGoal().progress.value(key).toObject();
    return today.value(QStringLiteral("words")).toInt(0);
}

qint64 WordCounter::progressTimeMs() const {
    const QString key = currentGoalDayKey();
    const QJsonObject today = activeGoal().progress.value(key).toObject();
    return static_cast<qint64>(today.value(QStringLiteral("timeMs")).toDouble(0)) + m_pendingTimeMs;
}

bool WordCounter::isGoalMet() const {
    const WordCounterSettings& g = activeGoal();
    if (g.goalType == QStringLiteral("time")) {
        return progressTimeMs() >= static_cast<qint64>(g.goalTargetMinutes) * 60000;
    }
    return progressWords() >= g.goalTargetWords;
}

void WordCounter::resetGoalDay() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString key = dateKey(now);
    WordCounterSettings& g = activeGoal();
    // Zera o progresso do dia atual (mantém histórico anterior intacto).
    g.progress.remove(key);
    g.goalDayStartAt = now;
    g.goalDayKey = key;
    // Reseta também o snapshot de palavras pra não contar como delta o que já estava no editor.
    m_goalWordSnapshot.clear();
    persistGoalSettings();
    emit progressChanged();
    emit settingsChanged();
}

QTime WordCounter::goalResetTime() const {
    const WordCounterSettings& g = activeGoal();
    if (g.goalDayStartAt <= 0) return QTime(0, 0);
    return QDateTime::fromMSecsSinceEpoch(g.goalDayStartAt).time();
}

bool WordCounter::setGoalResetTime(int hour, int minute) {
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    WordCounterSettings& g = activeGoal();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    // A nova âncora é a ocorrência mais recente do horário escolhido (hoje ou
    // ontem, o que já tiver passado) — representa o INÍCIO da janela em
    // andamento. Continua sendo uma âncora de 24h rolante, só reposicionada;
    // nunca vira "meia-noite de calendário" de novo.
    QDateTime candidate(QDateTime::currentDateTime().date(), QTime(hour, minute));
    if (candidate.toMSecsSinceEpoch() > now) candidate = candidate.addDays(-1);
    const qint64 newAnchor = candidate.toMSecsSinceEpoch();

    const QString oldKey = dateKey(currentWindowStart(g.goalDayStartAt, now));
    const QString newKey = dateKey(newAnchor);

    if (newKey != oldKey && g.progress.contains(oldKey)) {
        QJsonObject moving = g.progress.value(oldKey).toObject();
        g.progress.remove(oldKey);
        if (g.progress.contains(newKey)) {
            // Já tem algo na chave de destino (raro): soma em vez de sobrescrever.
            QJsonObject target = g.progress.value(newKey).toObject();
            for (const auto& field : {QStringLiteral("words"), QStringLiteral("wordsAll"), QStringLiteral("wordsManuscript")}) {
                target.insert(field, target.value(field).toInt(0) + moving.value(field).toInt(0));
            }
            target.insert(QStringLiteral("timeMs"), static_cast<double>(
                static_cast<qint64>(target.value(QStringLiteral("timeMs")).toDouble(0)) +
                static_cast<qint64>(moving.value(QStringLiteral("timeMs")).toDouble(0))));
            QJsonArray docs = target.value(QStringLiteral("docs")).toArray();
            for (const QJsonValue& d : moving.value(QStringLiteral("docs")).toArray())
                if (!docs.contains(d)) docs.append(d);
            target.insert(QStringLiteral("docs"), docs);
            g.progress.insert(newKey, target);
        } else {
            g.progress.insert(newKey, moving);
        }
    }

    g.goalDayStartAt = newAnchor;
    g.goalDayKey = newKey;
    persistGoalSettings();
    emit settingsChanged();
    emit progressChanged();
    return true;
}

bool WordCounter::dayMetGoal(const QString& dateKey) const {
    const WordCounterSettings& g = activeGoal();
    const QJsonObject day = g.progress.value(dateKey).toObject();
    if (day.isEmpty()) return false;
    const QString type = day.value(QStringLiteral("goalType")).toString(g.goalType);
    const int tWords = day.value(QStringLiteral("goalTargetWords")).toInt(g.goalTargetWords);
    const int tMinutes = day.value(QStringLiteral("goalTargetMinutes")).toInt(g.goalTargetMinutes);
    if (type == QStringLiteral("time")) {
        const qint64 ms = static_cast<qint64>(day.value(QStringLiteral("timeMs")).toDouble(0));
        return tMinutes > 0 && ms >= static_cast<qint64>(tMinutes) * 60000;
    }
    return tWords > 0 && day.value(QStringLiteral("words")).toInt(0) >= tWords;
}

QDate WordCounter::goalToday() const {
    const QDate d = QDate::fromString(currentGoalDayKey(), Qt::ISODate);
    return d.isValid() ? d : QDate::currentDate();
}

QDate WordCounter::firstRecordedDay() const {
    // Chaves yyyy-MM-dd: a menor em ordem de texto é a mais antiga.
    QString first;
    const QJsonObject& prog = activeGoal().progress;
    for (auto it = prog.begin(); it != prog.end(); ++it) {
        const QJsonObject day = it.value().toObject();
        if (day.value(QStringLiteral("words")).toInt(0) <= 0
            && day.value(QStringLiteral("timeMs")).toDouble(0) <= 0) continue;
        if (first.isEmpty() || it.key() < first) first = it.key();
    }
    return QDate::fromString(first, Qt::ISODate);
}

MonthGoal WordCounter::monthGoal(const QDate& anyDay) const {
    MonthGoal mg;
    const WordCounterSettings& g = activeGoal();
    mg.month = QDate(anyDay.year(), anyDay.month(), 1);
    mg.days = mg.month.daysInMonth();
    mg.time = g.goalType == QLatin1String("time");
    const QDate today = goalToday();
    mg.current = (mg.month.year() == today.year() && mg.month.month() == today.month());
    if (mg.month > today) mg.elapsed = 0;
    else mg.elapsed = mg.current ? today.day() : mg.days;
    QDate first = firstRecordedDay();
    if (!first.isValid() || first > today) first = today;

    mg.actual.fill(0.0, mg.days + 1);
    mg.ideal.fill(0.0, mg.days + 1);
    for (int d = 1; d <= mg.days; ++d) {
        const QDate date(mg.month.year(), mg.month.month(), d);
        const QString key = date.toString(Qt::ISODate);
        const QJsonObject day = g.progress.value(key).toObject();
        double value = 0;
        if (d <= mg.elapsed && !day.isEmpty()) {
            if (mg.time) {
                const qint64 ms = qBound<qint64>(0, static_cast<qint64>(day.value(QStringLiteral("timeMs")).toDouble(0)), kGoalDayMs);
                value = ms / 60000.0;
            } else {
                value = qMax(0, day.value(QStringLiteral("words")).toInt(0));
            }
        }
        double target = 0;
        const bool off = offDayType(key) != OffDayType::None;
        if (off) ++mg.offDays;
        if (!off && date >= first) {
            // A meta que o dia tinha; dia sem registro (passado ou futuro) usa a de hoje.
            if (!day.isEmpty() && date < today)
                target = mg.time ? day.value(QStringLiteral("goalTargetMinutes")).toInt(g.goalTargetMinutes)
                                 : day.value(QStringLiteral("goalTargetWords")).toInt(g.goalTargetWords);
            else
                target = mg.time ? g.goalTargetMinutes : g.goalTargetWords;
            target = qMax(0.0, target);
            ++mg.activeDays;
        }
        mg.actual[d] = mg.actual[d - 1] + value;
        mg.ideal[d] = mg.ideal[d - 1] + target;
    }
    mg.total = mg.actual[mg.days];
    mg.target = mg.ideal[mg.days];
    return mg;
}

WordCounter::OffDayType WordCounter::offDayType(const QString& dateKey) const {
    const QJsonValue v = activeGoal().offDays.value(dateKey);
    if (v.isUndefined()) return OffDayType::None;
    if (v.isString() && v.toString() == QStringLiteral("stolen")) return OffDayType::Stolen;
    if (v.toBool(false)) return OffDayType::Legit;
    return OffDayType::None;
}

int WordCounter::remainingFolgas() const {
    const WordCounterSettings& g = activeGoal();
    const int every = g.offDayEvery;
    if (every == 999) return 0;          // nunca
    if (every == 0) return 999;          // ilimitado
    const QString since = g.offDayEveryChangedAt;
    int metSince = 0;
    int usedLegit = 0;
    const QJsonObject& prog = g.progress;
    for (auto it = prog.begin(); it != prog.end(); ++it) {
        const QString k = it.key();
        if (since.isEmpty() || k >= since) {
            if (dayMetGoal(k)) ++metSince;
        }
    }
    for (auto it = g.offDays.begin(); it != g.offDays.end(); ++it) {
        if (offDayType(it.key()) == OffDayType::Legit) ++usedLegit;
    }
    const int earnedSince = metSince / every;
    return qMax(0, g.folgasEarnedAtChange + earnedSince - usedLegit);
}

bool WordCounter::setOffDay(const QString& dateKey, OffDayType type) {
    WordCounterSettings& g = activeGoal();
    if (type == OffDayType::None) {
        if (!g.offDays.contains(dateKey)) return false;
        g.offDays.remove(dateKey);
    } else if (type == OffDayType::Legit) {
        g.offDays.insert(dateKey, true);
    } else { // Stolen
        g.offDays.insert(dateKey, QStringLiteral("stolen"));
    }
    persistGoalSettings();
    emit settingsChanged();
    emit progressChanged();
    return true;
}

bool WordCounter::setOffDayEvery(int every) {
    WordCounterSettings& g = activeGoal();
    if (g.offDayEvery == every) return true;
    // Banking: salva ganhas até agora antes de mudar.
    const int prevRemaining = remainingFolgas();
    // Soma folgas usadas (legit) com remaining → total ganho até agora.
    int usedLegit = 0;
    for (auto it = g.offDays.begin(); it != g.offDays.end(); ++it) {
        if (offDayType(it.key()) == OffDayType::Legit) ++usedLegit;
    }
    g.folgasEarnedAtChange = prevRemaining + usedLegit;
    g.offDayEvery = every;
    g.offDayEveryChangedAt = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd"));
    persistGoalSettings();
    emit settingsChanged();
    return true;
}

int WordCounter::daysUntilOffDayChange() const {
    const WordCounterSettings& g = activeGoal();
    const int every = g.offDayEvery;
    if (every == 0 || every == 999) return 0; // sem lock
    const QString since = g.offDayEveryChangedAt;
    if (since.isEmpty()) return 0;
    int metSince = 0;
    const QJsonObject& prog = g.progress;
    for (auto it = prog.begin(); it != prog.end(); ++it) {
        if (it.key() >= since && dayMetGoal(it.key())) ++metSince;
    }
    return qMax(0, every - metSince);
}

bool WordCounter::isOffDayChangeLocked() const {
    return daysUntilOffDayChange() > 0;
}

int WordCounter::currentStreak() const {
    // "Hoje" pra fins de streak é o dia da META (janela rolante de 24h), não o
    // dia do calendário real — senão escrever tarde da noite faz o streak
    // olhar pro dia seguinte (ainda sem nada escrito) como referência.
    const QString todayKey = currentGoalDayKey();
    const QDate today = QDate::fromString(todayKey, QStringLiteral("yyyy-MM-dd"));
    const WordCounterSettings& g = activeGoal();
    const bool todayMet = dayMetGoal(todayKey);
    const bool todayIsOff = g.offDays.contains(todayKey);
    const int startOffset = (todayMet || todayIsOff) ? 0 : 1;
    int streak = 0;
    for (int i = startOffset; i < 3650; ++i) {
        const QDate d = today.addDays(-i);
        const QString key = d.toString(QStringLiteral("yyyy-MM-dd"));
        if (g.offDays.contains(key)) continue;
        if (!dayMetGoal(key)) break;
        ++streak;
    }
    return streak;
}

int WordCounter::longestStreak() const {
    const WordCounterSettings& g = activeGoal();
    QStringList keys = g.progress.keys();
    keys.sort();
    int best = 0, current = 0;
    QDate previousDate;
    for (const QString& key : keys) {
        const QDate date = QDate::fromString(key, QStringLiteral("yyyy-MM-dd"));
        if (!date.isValid()) continue;
        const bool met = dayMetGoal(key);
        if (!met) {
            current = 0;
            previousDate = date;
            continue;
        }
        if (!previousDate.isValid()) {
            current = 1;
        } else {
            const int diffDays = previousDate.daysTo(date);
            if (diffDays == 1) {
                current += 1;
            } else {
                bool allOff = true;
                for (int i = 1; i < diffDays; ++i) {
                    const QString iKey = previousDate.addDays(i).toString(QStringLiteral("yyyy-MM-dd"));
                    if (!g.offDays.contains(iKey)) { allOff = false; break; }
                }
                current = allOff ? current + 1 : 1;
            }
        }
        if (current > best) best = current;
        previousDate = date;
    }
    return best;
}

bool WordCounter::isScreenplay() const {
    return m_model && m_model->isScreenplay();
}

QString WordCounter::screenplayPagesKey(QStringList* htmls) const {
    // Escopo: o mesmo das palavras. A chave diz qual texto foi contado.
    QString key = m_settings.scope;
    if (m_settings.scope == QStringLiteral("active") && m_host) {
        const auto vm = m_host->viewMode();
        if (vm.type == EditorHost::SceneDoc) {
            key += QStringLiteral(":%1:%2").arg(vm.chapterId).arg(vm.sceneIndex);
            if (htmls) *htmls << SceneUtils::getSceneHtml(chapterHtml(vm.chapterId), vm.sceneIndex);
        } else if (vm.type == EditorHost::ChapterDoc) {
            key += QStringLiteral(":") + vm.chapterId;
            if (htmls) *htmls << chapterHtml(vm.chapterId);
        } else if (vm.type == EditorHost::BookDoc) {
            key += QStringLiteral(":book:") + vm.manuscriptId;
            if (htmls)
                for (const Chapter* ch : m_model->orderedChaptersForManuscript(vm.manuscriptId)) *htmls << chapterHtml(ch->id);
        }
    } else if (htmls) {
        for (const Manuscript& ms : m_model->manuscripts())
            for (const Chapter* ch : m_model->orderedChaptersForManuscript(ms.id))
                *htmls << chapterHtml(ch->id);
    }
    return key;
}

void WordCounter::recountScreenplayPages() {
    QStringList htmls;
    m_screenplayPagesKey = screenplayPagesKey(&htmls);
    m_screenplayPages = Exporter::screenplayPageCount(htmls);
    m_screenplayPagesDirty = false;
    scheduleEmit();
}

int WordCounter::screenplayPages() const {
    const bool sameText = !m_screenplayPagesDirty && m_screenplayPages >= 0;
    const bool sameScope = screenplayPagesKey(nullptr) == m_screenplayPagesKey;
    if (sameText && sameScope) return m_screenplayPages;
    // Primeira contagem, ou trocou o que se conta: na hora. Texto mudou: depois
    // que a digitação parar.
    if (m_screenplayPages < 0 || !sameScope) {
        const_cast<WordCounter*>(this)->recountScreenplayPages();
        return m_screenplayPages;
    }
    if (!m_screenplayPagesTimer->isActive()) m_screenplayPagesTimer->start();
    return m_screenplayPages;
}

int WordCounter::estimatedPages() const {
    if (isScreenplay() && m_activeSheetItem.isEmpty() && m_settings.scope != QStringLiteral("drawers")
        && m_settings.scope != QStringLiteral("all"))
        return screenplayPages();
    if (!isScreenplay() && m_activeSheetItem.isEmpty()) {
        const int sheets = sheetPages();
        if (sheets >= 0) return sheets;
    }
    const int w = countActiveScopeWords();
    if (w <= 0) return 0;
    return qMax(1, (w + 249) / 250);
}

void WordCounter::setSheetCounter(std::function<QString()> stamp, std::function<int()> open,
                                  std::function<int(const QString&, bool)> paginate) {
    m_sheetStamp = std::move(stamp);
    m_sheetOpen = std::move(open);
    m_sheetPaginate = std::move(paginate);
    scheduleEmit();
}

int WordCounter::sheetPages() const {
    if (!m_model || !m_sheetStamp || !m_sheetOpen || !m_sheetPaginate) return -1;
    const QString stamp = m_sheetStamp();
    if (stamp.isEmpty()) return -1;
    if (stamp != m_sheetStampSeen) {
        m_chapterSheets.clear();
        m_itemSheets.clear();
        m_sheetStampSeen = stamp;
    }
    const EditorHost::ViewMode vm = m_host ? m_host->viewMode() : EditorHost::ViewMode{};
    QElapsedTimer clock;
    clock.start();
    bool pending = false;
    // Documento sem palavras não conta folha (o editor mostra uma em branco, mas
    // não é página do livro).
    auto chapterSheets = [&](const QString& id) -> int {
        const int words = countChapter(id);
        if (words <= 0) return 0;
        if (vm.type == EditorHost::ChapterDoc && vm.chapterId == id) return m_sheetOpen();
        const auto it = m_chapterSheets.constFind(id);
        if (it != m_chapterSheets.constEnd()) return it.value();
        if (clock.elapsed() > 40) { pending = true; return (words + 249) / 250; }
        const int n = m_sheetPaginate(chapterHtml(id), true);
        m_chapterSheets.insert(id, n);
        return n;
    };
    auto itemSheets = [&](const DrawerItem& item) -> int {
        const int words = countItem(item.id);
        if (words <= 0) return 0;
        if (item.isSheet) return (words + 249) / 250;   // ficha não vira folha no editor
        if (vm.type == EditorHost::DrawerDoc && vm.itemId == item.id) return m_sheetOpen();
        const auto it = m_itemSheets.constFind(item.id);
        if (it != m_itemSheets.constEnd()) return it.value();
        if (clock.elapsed() > 40) { pending = true; return (words + 249) / 250; }
        const int n = m_sheetPaginate(itemHtml(item.id), false);
        m_itemSheets.insert(item.id, n);
        return n;
    };
    const QString sc = m_settings.scope;
    if (sc == QStringLiteral("active")) {
        if (vm.type != EditorHost::ChapterDoc && vm.type != EditorHost::SceneDoc && vm.type != EditorHost::DrawerDoc) return 0;
        return countActiveScopeWords() > 0 ? m_sheetOpen() : 0;
    }
    int total = 0;
    if (sc != QStringLiteral("drawers"))
        for (const auto& ch : m_model->chapters()) total += chapterSheets(ch.id);
    if (sc == QStringLiteral("drawers") || sc == QStringLiteral("all"))
        for (const auto& d : m_model->drawers())
            for (const auto& item : d.items) total += itemSheets(item);
    if (pending) QTimer::singleShot(0, const_cast<WordCounter*>(this), &WordCounter::scheduleEmit);
    return total;
}

void WordCounter::writingAverages(int& activeDays, int& wordsPerDay, int& minutesPerDay) const {
    activeDays = 0;
    qint64 totalWords = 0;
    qint64 totalTimeMs = 0;
    const QJsonObject& prog = activeGoal().progress;
    for (auto it = prog.begin(); it != prog.end(); ++it) {
        const QJsonObject day = it.value().toObject();
        // Blinda contra entrada de dia corrompida (achamos um fóssil real:
        // 2026-05-01 tinha timeMs=123459601204953040, ~3,9 milhões de anos
        // num dia só) — nenhum dia pode ter mais que 24h de tempo nem
        // palavras negativas, então trava cada dia antes de somar.
        const qint64 w = qMax<qint64>(0, day.value(QStringLiteral("words")).toInt(0));
        const qint64 t = qBound<qint64>(0, static_cast<qint64>(day.value(QStringLiteral("timeMs")).toDouble(0)), kGoalDayMs);
        if (w <= 0 && t <= 0) continue;
        ++activeDays;
        totalWords += w;
        totalTimeMs += t;
    }
    if (activeDays == 0) { wordsPerDay = 0; minutesPerDay = 0; return; }
    constexpr qint64 kIntSafeMax = 2000000000LL;
    wordsPerDay = static_cast<int>(qBound<qint64>(0, totalWords / activeDays, kIntSafeMax));
    minutesPerDay = static_cast<int>(qBound<qint64>(0, (totalTimeMs / activeDays) / 60000, kIntSafeMax));
}

int WordCounter::sessionWordsManuscript() const {
    const QString key = currentGoalDayKey();
    return activeGoal().progress.value(key).toObject()
        .value(QStringLiteral("wordsManuscript")).toInt(0);
}

int WordCounter::sessionWordsAll() const {
    const QString key = currentGoalDayKey();
    return activeGoal().progress.value(key).toObject()
        .value(QStringLiteral("wordsAll")).toInt(0);
}

void WordCounter::setCompactSlot1(const QString& metric, const QString& scope) {
    if (m_settings.compactSlot1 == metric && m_settings.compactSlot1Scope == scope) return;
    m_settings.compactSlot1 = metric;
    m_settings.compactSlot1Scope = scope;
    writeSettingsToModel();
    emit settingsChanged();
}

void WordCounter::setCompactSlot2(const QString& metric, const QString& scope) {
    if (m_settings.compactSlot2 == metric && m_settings.compactSlot2Scope == scope) return;
    m_settings.compactSlot2 = metric;
    m_settings.compactSlot2Scope = scope;
    writeSettingsToModel();
    emit settingsChanged();
}

void WordCounter::setCompactShowGoalBar(bool show) {
    if (m_settings.compactShowGoalBar == show) return;
    m_settings.compactShowGoalBar = show;
    writeSettingsToModel();
    emit settingsChanged();
}

void WordCounter::updateGoalProgress(int deltaGoalWords, qint64 deltaTimeMs, int deltaSessionManuscript, int deltaSessionAll, const QString& editedKey) {
    // o tempo guardado na memória pega carona em qualquer anotação
    deltaTimeMs += m_pendingTimeMs;
    m_pendingTimeMs = 0;
    const bool any = deltaGoalWords > 0 || deltaTimeMs > 0 || deltaSessionManuscript > 0 || deltaSessionAll > 0;
    if (!any) return;
    ensureCurrentDayKey();
    WordCounterSettings& g = activeGoal();
    const QString key = g.goalDayKey;
    QJsonObject today = g.progress.value(key).toObject();

    // Registra o documento editado hoje (sem duplicar). Só passa a valer dos dias
    // em diante — dias anteriores não têm esse histórico.
    if (!editedKey.isEmpty()) {
        QJsonArray docs = today.value(QStringLiteral("docs")).toArray();
        if (!docs.contains(editedKey)) {
            docs.append(editedKey);
            today.insert(QStringLiteral("docs"), docs);
        }
    }
    if (deltaGoalWords > 0)
        today.insert(QStringLiteral("words"),
            today.value(QStringLiteral("words")).toInt(0) + deltaGoalWords);
    if (deltaTimeMs > 0)
        today.insert(QStringLiteral("timeMs"), static_cast<double>(
            static_cast<qint64>(today.value(QStringLiteral("timeMs")).toDouble(0)) + deltaTimeMs));
    if (deltaSessionManuscript > 0)
        today.insert(QStringLiteral("wordsManuscript"),
            today.value(QStringLiteral("wordsManuscript")).toInt(0) + deltaSessionManuscript);
    if (deltaSessionAll > 0)
        today.insert(QStringLiteral("wordsAll"),
            today.value(QStringLiteral("wordsAll")).toInt(0) + deltaSessionAll);
    if (!today.contains(QStringLiteral("goalType"))) {
        today.insert(QStringLiteral("goalType"), g.goalType);
        today.insert(QStringLiteral("goalTargetWords"), g.goalTargetWords);
        today.insert(QStringLiteral("goalTargetMinutes"), g.goalTargetMinutes);
    }
    g.progress.insert(key, today);
    persistGoalSettings();
    emit progressChanged();
}

bool WordCounter::shouldCountTimeNow() const {
    if (!m_host) return false;
    const auto vm = m_host->viewMode();
    const QString gs = activeGoal().goalScope;
    auto isManuscriptView = [](EditorHost::ViewModeType t) {
        return t == EditorHost::ChapterDoc || t == EditorHost::SceneDoc || t == EditorHost::ManuscriptDoc
            || t == EditorHost::BookDoc;
    };
    if (gs == QStringLiteral("manuscript")) return isManuscriptView(vm.type);
    if (gs == QStringLiteral("all-items-manuscript")) return isManuscriptView(vm.type) || vm.type == EditorHost::DrawerDoc;
    if (gs == QStringLiteral("all-items")) return vm.type == EditorHost::DrawerDoc;
    return false;
}

QString WordCounter::viewModeScope() const {
    if (!m_host) return QString();
    const auto vm = m_host->viewMode();
    if (vm.type == EditorHost::ChapterDoc || vm.type == EditorHost::SceneDoc || vm.type == EditorHost::BookDoc)
        return QStringLiteral("manuscript");
    if (vm.type == EditorHost::DrawerDoc) return QStringLiteral("drawer");
    return QString();
}

QString WordCounter::keyForCurrentEdit() const {
    if (!m_host) return QString();
    return m_host->activeKey();
}

void WordCounter::registerCursorActivity() {
    m_lastCursorActivityAt = QDateTime::currentMSecsSinceEpoch();
}

qint64 WordCounter::msSinceActivity() const {
    if (m_lastCursorActivityAt == 0) return std::numeric_limits<qint64>::max();
    return QDateTime::currentMSecsSinceEpoch() - m_lastCursorActivityAt;
}

void WordCounter::onTimeTick() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 lastTick = m_lastTimeTickAt > 0 ? m_lastTimeTickAt : now;
    m_lastTimeTickAt = now;
    if (m_lastCursorActivityAt == 0) return;
    const bool recentlyActive = (now - m_lastCursorActivityAt) <= kCursorIdleMs;
    if (!recentlyActive) return;
    if (!shouldCountTimeNow()) return;
    const qint64 delta = now - lastTick;
    if (delta > 0 && delta < kDeltaMaxMs) {
        // Soma na memória e anota a cada 15 s: anotar a cada segundo regravava
        // as metas e redesenhava os painéis do contador uma vez por segundo de
        // digitação (o editor engasgava num Pentium T3400, 25/11/2026).
        m_pendingTimeMs += delta;
        if (m_pendingTimeMs >= 15000) updateGoalProgress(0, 0, 0, 0);
    }
}

void WordCounter::onEditorContentFlushed(const QString& key) {
    if (!m_model) return;
    const bool isChapter = key.startsWith(QStringLiteral("ch:"));
    const bool isItem = key.startsWith(QStringLiteral("it:"));
    if (!isChapter && !isItem) return;

    const QString html = m_cache ? m_cache->get(key) : QString();
    const int now = countWordsInHtml(html);
    const auto it = m_goalWordSnapshot.constFind(key);
    const bool hasPrev = (it != m_goalWordSnapshot.constEnd());
    const int prev = hasPrev ? it.value() : 0;
    m_goalWordSnapshot.insert(key, now);
    if (!hasPrev) return;
    const int delta = now - prev;
    if (delta <= 0) return;

    // Filtra meta diária pelo goalScope; métricas de sessão sempre rastreiam.
    const QString gs = activeGoal().goalScope;
    const bool countsForGoal =
        (gs == QStringLiteral("manuscript") && isChapter) ||
        (gs == QStringLiteral("all-items") && isItem) ||
        gs == QStringLiteral("all-items-manuscript");

    updateGoalProgress(
        countsForGoal ? delta : 0,
        0,
        isChapter ? delta : 0,   // wordsManuscript
        delta,                   // wordsAll (capítulos + gavetas)
        key                      // documento editado neste dia
    );
}

QString WordCounter::docDisplayName(const QString& docKey) const {
    if (!m_model) return docKey;
    if (docKey.startsWith(QStringLiteral("ch:"))) {
        const QString chId = docKey.section(QChar(':'), 2); // "ch:ms:chId" → chId
        if (const Chapter* ch = m_model->findChapter(chId))
            return ch->title.trimmed().isEmpty() ? tr("Capítulo") : ch->title;
        return tr("Capítulo removido");
    }
    if (docKey.startsWith(QStringLiteral("it:"))) {
        const QString itemId = docKey.mid(3);
        if (const DrawerItem* it = m_model->findDrawerItem(itemId))
            return it->title.trimmed().isEmpty() ? tr("Documento") : it->title;
        return tr("Documento removido");
    }
    return docKey;
}
