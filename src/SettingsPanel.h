#pragma once

#include <QDialog>
#include <QList>
#include <QPair>
#include <QString>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QVBoxLayout;
class BugReportView;

// Configurações em categorias: trilho à esquerda (com busca no topo) e uma
// categoria por vez à direita, cada opção numa linha — nome, uma frase curta
// e o controle alinhado à direita. A explicação longa de cada opção vira o
// tooltip da linha e entra na busca.
class SettingsPanel : public QDialog {
    Q_OBJECT
public:
    explicit SettingsPanel(QWidget* parent = nullptr);

    // Popula a lista de idiomas disponíveis. {code, label}.
    // downloadable: os que dá pra baixar (aparecem embaixo, em "Baixar outro idioma"; escolher baixa).
    void setAvailableSpellLanguages(const QList<QPair<QString, QString>>& langs,
                                    const QList<QPair<QString, QString>>& downloadable = {});
    void setSpellEnabled(bool enabled);
    void setSpellLanguage(const QString& code);

    bool spellEnabled() const;
    QString spellLanguage() const;

    bool detectionEnabled() const;
    void setDetectionEnabled(bool enabled);

    bool autoNavEnabled() const;
    void setAutoNavEnabled(bool enabled);

    bool unifiedGoalEnabled() const;
    void setUnifiedGoalEnabled(bool enabled);

    int maxDocs() const;
    void setMaxDocs(int n);

    bool mentionManuscriptsEnabled() const;
    void setMentionManuscriptsEnabled(bool enabled);

    bool showScenePopupOnHr() const;
    void setShowScenePopupOnHr(bool enabled);

    bool romanChapterNumbers() const;
    void setRomanChapterNumbers(bool enabled);

    // Teto do slider de comprimento de página (px). Acima disso a folha seria
    // cortada fora da janela; no máximo ela bate exatamente na tela.
    void setPageHeightMaximum(int px);

    // Feedback de progresso do rescan em lote (texto do botão + habilitado).
    void setRescanScenesButtonText(const QString& text);
    void setRescanScenesButtonEnabled(bool enabled);

    // 0 = Qt::TopEdge (padrão), 1 = Qt::RightEdge — ver TopToolbar::barSide().
    void setTopToolbarSide(int side);
    // 0 clássica, 1 faixa completa, 2 simplificada, 3 só abas (TopToolbar::BarStyle).
    void setTopToolbarStyle(int style);
    void setRibbonFloating(bool floating);
    // A faixa também liga o modo de página: a chave daqui acompanha.
    void setPageModeChecked(bool on);
    void setLeftBarSide(int side);
    // Estilo (LeftBar::BarStyle) e comprimento (LeftBar::BarLength) da barra
    // lateral, quando mudam pelo clique direito na própria barra.
    void setLeftBarLook(int style, int length);

    // --- Backup completo de projeto ---
    // mode: 0=Desligado, 1=Automático, 2=Só lembrete (ver BackupService::Mode).
    void setBackupMode(int mode);
    void setBackupFolder(const QString& folder);
    void setBackupIntervalMinutes(int minutes);
    // Texto pronto tipo "Último backup: há 2 horas" ou "Nunca fez backup".
    void setBackupStatusText(const QString& text);
    void setBackupRunButtonEnabled(bool enabled);

signals:
    // Botão "Detectar presença por cena em todos os capítulos".
    void rescanAllScenesRequested();
    void spellEnabledChanged(bool enabled);
    void glossaryInTextChanged(bool on);
    void spellLanguageChanged(const QString& code);
    void detectionEnabledChanged(bool enabled);
    void dialogueDetectionEnabledChanged(bool enabled);
    void autoNavEnabledChanged(bool enabled);
    // Modo de página (folhas separadas, tipo Word) ligado/desligado.
    void pageModeChanged(bool on);
    void unifiedGoalEnabledChanged(bool enabled);
    void maxDocsChanged(int n);
    void mentionManuscriptsEnabledChanged(bool enabled);
    void showScenePopupOnHrChanged(bool enabled);
    void romanChapterNumbersChanged(bool enabled);
    // Linha "Tema" em Aparência: abre o painel de Temas.
    void themesRequested();

    // Pediu pra trocar de lado — MainWindow decide se confirma descarte de
    // alterações + reinicia (troca de lado não é ao vivo, ver TopToolbar).
    // value: 0=Qt::TopEdge, 1=Qt::RightEdge.
    void topToolbarSideChanged(int value);
    void topToolbarStyleChanged(int style);
    void ribbonFloatingChanged(bool floating);
    void leftBarSideChanged(int value);
    void leftBarStyleChanged(int style);
    void leftBarLengthChanged(int length);
    void rightBarToggled(bool on);
    // Largura da barra flutuante: 0 automática, 1 da folha, 2 personalizada.
    void topToolbarWidthChanged(int mode, int px);

    // --- Backup completo de projeto ---
    void backupModeChanged(int mode);
    void backupIntervalMinutesChanged(int minutes);
    void backupFolderChanged(const QString& folder);
    void backupRunNowRequested();

private:
    enum Category { Appearance, Accessibility, Writing, Spelling, Characters, Timeline, Assistant, Backup, Advanced, Bugs, CategoryCount };

    struct Row {
        QWidget* widget = nullptr;
        QLabel* title = nullptr;
        QString plainTitle;
        QString haystack;   // título + frase + explicação longa, pra busca
        int category = 0;
        bool sub = false;
    };
    struct Section {
        QWidget* widget = nullptr;
        QLabel* bigTitle = nullptr;
        QLabel* subtitle = nullptr;
        QLabel* smallTitle = nullptr;
        QVBoxLayout* rows = nullptr;
    };

    QWidget* addRow(int category, const QString& title, const QString& desc, QWidget* control,
                    const QString& longHint = QString(), bool sub = false, QLabel* descLabel = nullptr);
    void buildNav(QWidget* nav);
    void selectCategory(int category);
    void applyFilter();
    void refreshThemeName();

    void onCheckToggled(bool checked);
    void onLanguageChanged(int index);
    void syncPageLayoutFromManager();
    QString pageHeightLabelText(int v) const;
    void applyTheme();

    QVector<Row> m_rows;
    Section m_sections[CategoryCount];
    QPushButton* m_navItems[CategoryCount] = {};
    QLabel* m_navCounts[CategoryCount] = {};
    int m_category = Appearance;
    QLineEdit* m_search = nullptr;
    QScrollArea* m_pane = nullptr;
    QLabel* m_noResults = nullptr;
    BugReportView* m_bugView = nullptr;   // "Reportar um bug" (ou "Central de bugs", no app do autor)
    bool m_bugNews = false;
    QPushButton* m_themeButton = nullptr;

    QSlider* m_uiScaleSlider = nullptr;
    QLabel* m_uiScaleValue = nullptr;
    QCheckBox* m_spellCheck;
    QComboBox* m_langCombo;
    QCheckBox* m_detectionCheck    = nullptr;
    QPushButton* m_rescanScenesBtn = nullptr;
    QCheckBox* m_autoNavCheck               = nullptr;
    QCheckBox* m_unifiedGoalCheck           = nullptr;
    QSpinBox*  m_maxDocsSpinBox             = nullptr;
    QCheckBox* m_mentionManuscriptsCheck    = nullptr;
    QCheckBox* m_scenePopupCheck            = nullptr;
    QCheckBox* m_romanNumeralsCheck         = nullptr;
    QSlider* m_pageWidthSlider = nullptr;
    QSlider* m_pageHeightSlider = nullptr;
    QSlider* m_hMarginSlider = nullptr;
    QSlider* m_vMarginSlider = nullptr;
    QLabel* m_pageWidthValue = nullptr;
    QLabel* m_pageHeightValue = nullptr;
    QLabel* m_hMarginValue = nullptr;
    QLabel* m_vMarginValue = nullptr;
    QComboBox* m_aiProviderCombo = nullptr;
    QLineEdit* m_aiApiKeyEdit  = nullptr;
    QLineEdit* m_aiBaseUrlEdit = nullptr;
    QLineEdit* m_aiModelEdit   = nullptr;
    QCheckBox* m_aiAutoScanCheck = nullptr;
    QComboBox* m_imgModelCombo   = nullptr;
    QComboBox* m_imgQualityCombo = nullptr;
    QComboBox* m_imgSizeCombo    = nullptr;
    QComboBox*   m_toolbarSideCombo    = nullptr;
    QComboBox*   m_toolbarStyleCombo   = nullptr;
    QComboBox*   m_ribbonPlaceCombo    = nullptr;
    QCheckBox*   m_pageModeCheck       = nullptr;
    QComboBox*   m_sceneBreakCombo     = nullptr;
    QComboBox*   m_leftBarSideCombo   = nullptr;
    QComboBox*   m_leftBarStyleCombo  = nullptr;
    QComboBox*   m_leftBarLengthCombo = nullptr;
    QComboBox*   m_backupModeCombo     = nullptr;
    QLineEdit*   m_backupFolderEdit    = nullptr;
    QPushButton* m_backupFolderBtn     = nullptr;
    QComboBox*   m_backupIntervalCombo = nullptr;
    QPushButton* m_backupRunBtn        = nullptr;
    QLabel*      m_backupStatusLabel   = nullptr;
    QWidget*     m_backupIntervalRow   = nullptr;
    QCheckBox*   m_backupOnCloseCheck  = nullptr;
    QComboBox*   m_backupKeepCombo     = nullptr;
    QWidget*     m_backupKeepRow       = nullptr;
    bool m_blockSignals = false;
    bool m_blockLayoutSignals = false;
};
