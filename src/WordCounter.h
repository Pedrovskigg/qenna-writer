#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTime>
#include <QVector>

#include <functional>

class ProjectModel;
class DocCache;
class EditorHost;
class QTimer;

// Configurações persistidas em settings.wordCounter do project.mira.json.
// Espelha o DEFAULT_WORD_COUNTER do Mira 1.
struct WordCounterSettings {
    // Escopo dos cards do contador (no que conta "palavras totais"):
    //   "manuscript" | "active" | "drawers" | "all"
    QString scope = QStringLiteral("manuscript");

    // Escopo da meta diária:
    //   "manuscript" — só conta progresso quando estiver em chapter/scene
    //   "all-items"  — só em drawer
    //   "all-items-manuscript" — em ambos
    QString goalScope = QStringLiteral("manuscript");

    // "words" | "time"
    QString goalType = QStringLiteral("words");
    int goalTargetWords = 500;
    int goalTargetMinutes = 30;

    // Início do "dia" da meta (epoch ms). Dia dura 24h.
    qint64 goalDayStartAt = 0;
    QString goalDayKey;

    // progress[YYYY-MM-DD] = { words, timeMs, goalType, goalTargetWords, goalTargetMinutes }
    QJsonObject progress;

    // Folgas (Fase 3) — campos reservados, ainda não usados na Fase 1.
    QJsonObject offDays;
    int offDayEvery = 7;
    QString offDayEveryChangedAt;
    int folgasEarnedAtChange = 0;

    // Personalização do contador compacto
    QString compactSlot1 = QStringLiteral("words");
    QString compactSlot1Scope;          // "" | "manuscript" | "all" (relevante só em métricas "de sessão")
    QString compactSlot2 = QStringLiteral("chars");
    QString compactSlot2Scope;
    bool compactShowGoalBar = true;

    QJsonObject toJson() const;
    static WordCounterSettings fromJson(const QJsonObject& o);
};

// Meta do mês (Lab "Meta do mês", 22/12/2026): soma dos dias. A meta de cada
// dia é a que ele tinha (progress[dia].goalTarget*); dia de folga não conta;
// dia futuro usa a meta de hoje; dia antes do primeiro registro não conta
// (a pessoa nem usava o Qenna). Valores em palavras, ou em minutos quando a
// meta é de tempo.
struct MonthGoal {
    QDate month;              // 1º dia do mês
    int days = 0;             // dias do mês
    int elapsed = 0;          // dias já vividos (mês passado = days; futuro = 0)
    bool current = false;     // é o mês de hoje
    bool time = false;        // meta em tempo: valores em minutos
    int offDays = 0;          // folgas marcadas no mês
    int activeDays = 0;       // dias do mês que entram na meta (sem folga, depois do 1º registro)
    double total = 0;         // escrito no mês
    double target = 0;        // meta do mês
    QVector<double> actual;   // acumulado: [0] = 0, [d] = até o fim do dia d
    QVector<double> ideal;    // meta acumulada no mesmo formato
    double fraction() const { return target > 0 ? total / target : 0; }
    // Pra onde o ritmo atual leva até o fim do mês (mês fechado: o total).
    double projection() const { return current && elapsed > 0 ? total / elapsed * days : total; }
    double remaining() const { return qMax(0.0, target - total); }
    int daysLeft() const { return current ? days - elapsed + 1 : 0; }  // contando hoje
};

// Conta palavras por escopo. Mantém cache interno por key (chapter/item) pra
// evitar re-leitura/relayout. Cache é invalidado por sinais do model e do cache de docs.
class WordCounter : public QObject {
    Q_OBJECT
public:
    WordCounter(ProjectModel* model, DocCache* cache, EditorHost* host, QObject* parent = nullptr);

    void setProjectRoot(const QString& root);

    int countScene(const QString& chapterId, int sceneIndex) const;
    int countChapter(const QString& chapterId) const;

    // Trechos incertos fora da conta (texto fantasma, 23/12/2026): quantas
    // palavras do capítulo (sceneIndex -1) ou da cena não entram no número.
    // Não mexe na meta do dia (ela conta o que foi escrito, não o que fica).
    void setExcludedWordsProvider(std::function<int(const QString& chapterId, int sceneIndex)> provider);
    void refreshExclusions();
    int countManuscript(const QString& manuscriptId) const;
    int countItem(const QString& itemId) const;
    int countDrawer(const QString& drawerKey) const;
    int countProject() const;

    int countProjectChars() const;

    // Contagem segundo escopo ativo dos cards (settings.scope).
    int countActiveScopeWords() const;
    int countActiveScopeChars() const;

    // Ficha aberta no painel: enquanto setado, a contagem ativa reflete essa
    // ficha (independe do escopo). Passar "" ao fechar. Reconta ao re-setar.
    void setActiveSheetItem(const QString& itemId);
    QString activeSheetItem() const { return m_activeSheetItem; }

    // Settings — getters e setters granulares (escrevem em project.settings.wordCounter)
    // Composto: campos "de meta" (progress, goalType/Target*, goalScope, offDays,
    // folgas) vêm do armazém global quando isUnifiedGoalEnabled(); os demais
    // (scope, compactSlot*) são sempre por projeto. Ver activeGoal() no .cpp.
    WordCounterSettings settings() const;
    void setScope(const QString& scope);
    void setGoalScope(const QString& goalScope);
    void setGoalType(const QString& goalType);
    void setGoalTargetWords(int words);
    void setGoalTargetMinutes(int minutes);

    // Meta unificada entre projetos (opcional, preferência global via QSettings).
    // Quando ativa, progresso/meta/streaks/folgas passam a ser compartilhados
    // entre todos os projetos abertos no app em vez de isolados por projeto.
    bool isUnifiedGoalEnabled() const { return m_unifiedEnabled; }
    void setUnifiedGoalEnabled(bool on);

    // Meta diária
    QString currentGoalDayKey() const;
    qint64 currentGoalDayStartAt() const;
    int progressWords() const;
    qint64 progressTimeMs() const;
    bool isGoalMet() const;
    qint64 goalDayRemainingMs() const;

    // Reseta o "dia" da meta agora (botão ↻). Apaga o progresso de hoje de propósito.
    void resetGoalDay();

    // Horário (hh:mm) em que a meta reseta todo dia, derivado de goalDayStartAt.
    QTime goalResetTime() const;
    // Reagenda o horário de reset SEM apagar o progresso já registrado hoje —
    // mantém a âncora rolante de 24h (não volta a virar por meia-noite de
    // calendário, que foi a causa do bug antigo de pular dia). Se o novo
    // horário empurrar "hoje" pra outra chave de calendário, migra (soma,
    // se já houver algo lá) em vez de deixar órfão.
    bool setGoalResetTime(int hour, int minute);

    // Folgas — Mira 1 Style.
    enum class OffDayType { None, Legit, Stolen };
    int remainingFolgas() const;
    OffDayType offDayType(const QString& dateKey) const;
    bool setOffDay(const QString& dateKey, OffDayType type);
    // Aplica nova cadência. Faz banking: salva folgas ganhas até agora em folgasEarnedAtChange
    // e marca offDayEveryChangedAt = hoje. Lock só desbloqueia após N dias batidos desde então.
    bool setOffDayEvery(int every);
    int daysUntilOffDayChange() const; // 0 quando desbloqueado
    bool isOffDayChangeLocked() const;

    // Dia bateu meta (considerando snapshot do dia).
    bool dayMetGoal(const QString& dateKey) const;

    // Meta do mês que contém `anyDay` (ver MonthGoal).
    MonthGoal monthGoal(const QDate& anyDay) const;
    // Dia da meta de hoje (janela rolante de 24h, não o calendário).
    QDate goalToday() const;
    // Primeiro dia com registro (inválido se não há nenhum).
    QDate firstRecordedDay() const;

    // Nome legível de uma chave de doc editado ("ch:ms:chId" / "it:itemId").
    QString docDisplayName(const QString& docKey) const;

    // Estatísticas
    int currentStreak() const;
    int longestStreak() const;
    int estimatedPages() const;   // palavras do escopo ativo / 250; roteiro: páginas de verdade; modo de página: as folhas do editor
    // Modo de página: quem sabe quantas folhas cada documento ocupa é a MainWindow
    // (mesma fonte, entrelinha, recuo e largura do editor). stamp: a "cara" da
    // folha agora (vazia = modo de página desligado, volta a ser palavras / 250);
    // mudou, as contagens guardadas caem. open: folhas do documento aberto no
    // editor, ao vivo. paginate: folhas de um HTML montado por fora.
    void setSheetCounter(std::function<QString()> stamp, std::function<int()> open,
                         std::function<int(const QString& html, bool manuscript)> paginate);
    void refreshSheets() { scheduleEmit(); }
    bool isScreenplay() const;
    void writingAverages(int& activeDays, int& wordsPerDay, int& minutesPerDay) const;

    // Palavras escritas hoje por escopo fixo (independente de goalScope)
    int sessionWordsManuscript() const;
    int sessionWordsAll() const;

    // Personalização do contador compacto
    void setCompactSlot1(const QString& metric, const QString& scope);
    void setCompactSlot2(const QString& metric, const QString& scope);
    void setCompactShowGoalBar(bool show);

    static int countWordsInHtml(const QString& html);
    static int countWordsInPlain(const QString& text);
    static int countCharsInHtml(const QString& html);

signals:
    void countsChanged();
    void settingsChanged();
    void progressChanged();

private:
    // Páginas do roteiro: paginar o texto inteiro custa caro, então guarda o
    // resultado até o texto (ou o escopo) mudar.
    int screenplayPages() const;
    // Modo de página: soma as folhas do escopo. Capítulo aberto conta ao vivo; os
    // outros são paginados por fora e guardados. Pra não travar, cada chamada
    // pagina no máximo ~40 ms; o resto entra por palavras / 250 e a conta
    // termina nas chamadas seguintes. -1 = modo de página desligado.
    int sheetPages() const;
    std::function<QString()> m_sheetStamp;
    std::function<int()> m_sheetOpen;
    std::function<int(const QString&, bool)> m_sheetPaginate;
    mutable QString m_sheetStampSeen;
    mutable QHash<QString, int> m_chapterSheets;
    mutable QHash<QString, int> m_itemSheets;
    void recountScreenplayPages();
    QString screenplayPagesKey(QStringList* htmls) const;
    // Páginas do roteiro: o último valor contado fica na tela; quando o texto
    // muda, a recontagem espera a pessoa parar de digitar (paginar 100 páginas
    // leva ~0,1 s — no meio da digitação seria um tranco a cada palavra).
    int m_screenplayPages = -1;
    bool m_screenplayPagesDirty = true;
    QString m_screenplayPagesKey;
    QTimer* m_screenplayPagesTimer = nullptr;

private slots:
    void onCacheContentChanged(const QString& key);
    void onChaptersChanged();
    void onDrawersChanged();
    void scheduleEmit();
    void emitChange();
    void onTimeTick();
    void onEditorContentFlushed(const QString& key);

public slots:
    void registerCursorActivity();
    // Milissegundos desde a última tecla, clique ou seleção no editor
    // (muito grande se ainda não houve nenhuma).
    qint64 msSinceActivity() const;
    void onProjectLoaded();

private:
    QString chapterHtml(const QString& chapterId) const;
    QString itemHtml(const QString& itemId) const;
    void loadSettingsFromModel();
    void writeSettingsToModel();
    void ensureCurrentDayKey();
    void updateGoalProgress(int deltaGoalWords, qint64 deltaTimeMs, int deltaSessionManuscript = 0, int deltaSessionAll = 0, const QString& editedKey = QString());
    bool shouldCountTimeNow() const;
    QString viewModeScope() const; // scope name pra rastrear baseline
    QString keyForCurrentEdit() const; // chapter ou item

    // Meta unificada — fonte de dados "de meta" ativa (global ou local) e
    // persistência dela no armazém certo. Ver comentário de settings() acima.
    WordCounterSettings& activeGoal();
    const WordCounterSettings& activeGoal() const;
    void persistGoalSettings();
    void loadGlobalGoalSettings();
    void writeGlobalGoalSettings();
    void refreshUnifiedState();     // relê o toggle global; garante m_globalSettings/timer coerentes
    void refreshGlobalIfChanged();  // tick do m_globalRefreshTimer: só recarrega/emite se algo mudou

    ProjectModel* m_model;
    DocCache* m_cache;
    EditorHost* m_host;
    QString m_root;
    WordCounterSettings m_settings;
    bool m_unifiedEnabled = false;
    WordCounterSettings m_globalSettings;
    mutable QHash<QString, int> m_chapterCounts;       // chapterId -> words
    std::function<int(const QString&, int)> m_excludedWords;
    mutable QHash<QString, int> m_itemCounts;          // itemId -> words
    mutable QHash<QString, int> m_chapterCharCounts;   // chapterId -> chars
    mutable QHash<QString, int> m_itemCharCounts;      // itemId -> chars
    QHash<QString, int> m_goalWordSnapshot;            // key -> last known word count, pra diff
    QString m_activeSheetItem;                          // ficha em foco no painel (override de contagem)
    QTimer* m_emitDebounce;
    QTimer* m_globalRefreshTimer;
    QTimer* m_timeTickTimer;
    qint64 m_lastTimeTickAt = 0;
    qint64 m_pendingTimeMs = 0;   // tempo de escrita ainda não anotado no progresso (ver onTimeTick)
    qint64 m_lastCursorActivityAt = 0;
};
