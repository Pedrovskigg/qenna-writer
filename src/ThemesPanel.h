#pragma once

#include "AnimBackground.h"
#include "Theme.h"

#include <QDialog>

#include <functional>
#include <QHash>
#include <QList>
#include <QString>

class QAbstractButton;
class QAction;
class QCheckBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTimeEdit;
class QTimer;
class QToolButton;
class QWidget;

namespace ThemesPanelDetail {
class RailItem;
class ThemeGridView;
class ComparePreview;
class SimilarStrip;
class Dot;
class LoreCard;
}

// Painel de Temas ("Silenciosa", 2026-09-26). Três colunas:
//   trilho (busca, categorias com contagem, Meus temas, Dia e noite)
//   grade de miniaturas pintadas (uma só widget, sem um widget por tema)
//   prévia da janela do Qenna dividida entre o tema em uso e o escolhido,
//   com contraste, "Parecidos com este" e Aplicar + ⋯.
// Passar o mouse na grade mostra o tema na prévia; clicar seleciona;
// duplo clique aplica. O ⤢ da prévia amplia a comparação por cima do painel.
class ThemesPanel : public QDialog {
    Q_OBJECT
public:
    explicit ThemesPanel(QWidget* parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private slots:
    void onApplyClicked();
    void onNewClicked();
    void onDuplicateClicked();
    void onEditClicked();
    void onDeleteClicked();
    void onExportClicked();
    void onImportClicked();
    void onThemeChanged();
    void onCustomThemesChanged();
    void onFavoritesChanged();
    void onAutoSwitchToggled(bool checked);
    void onDayRoleToggled(bool checked);
    void onNightRoleToggled(bool checked);
    void onAutoSwitchTimeChanged();
    void onAutoSwitchConfigChanged();
    void onSearchTextChanged(const QString& text);

private:
    QWidget* buildRail();
    QWidget* buildGridPage();
    void setFilter(const QString& key);
    QWidget* buildDayNightPage();
    QWidget* buildSide();
    QWidget* buildFooter();
    void buildZoom();

    void setView(const QString& key);
    void rebuildGrid();
    void refreshCounts();
    void refreshSide();
    void refreshFooter();
    void refreshAutoSwitchUi();
    void applyStyle();
    void setScene(int scene);
    void setCut(qreal cut);
    void setZoomVisible(bool on);
    void selectId(const QString& id);
    void onGridHover(const QString& id);
    void showMoreMenu();
    void showSortMenu();
    void sortList(QList<Theme::MiraTheme>& list) const;
    void refreshSortButton();
    void showCatPhoto(const QString& id);
    // Temas Animados: a seção Animação do lado (hora, chuva, camadas).
    QWidget* buildAnimSection(QWidget* side);
    void refreshAnim();
    void editAnim(const std::function<void(AnimBg::Config&)>& change);
    // Themes Especiais: o Personalizar do Penina Typist (máquina, folha,
    // mesa, janela, letras tortinhas, som, quem anda, abaixar na pausa).
    QWidget* buildTypistSection(QWidget* side);
    void refreshTypist();
    // Temas de roteiro: o Personalizar que o próprio roteiro declara (e o erro dele, se parou).
    QWidget* buildScriptSection(QWidget* side);
    void rebuildScript();
    void refreshScript();

    QString shownId() const;
    const Theme::MiraTheme* themeById(const QString& id) const;

    // Estado
    QString m_view = QStringLiteral("all");   // all|favorites|light|warm|dark|colorful|estampados|animados|mine|daynight
    QString m_searchText;
    QString m_selectedId;
    QString m_hoverId;
    int m_scene = 0;
    qreal m_cut = 0.5;

    // Trilho
    QLineEdit* m_searchEdit = nullptr;
    QAction* m_searchIcon = nullptr;
    bool m_scrolledToCurrent = false;
    QHash<QString, ThemesPanelDetail::RailItem*> m_railItems;
    // Filtro em cima da grade ("" = tudo, "added" = novidades, "used" = últimos
    // usados); vale dentro da categoria do trilho.
    QString m_filter;
    QHash<QString, QPushButton*> m_filterChips;
    // Ordem da grade ("" = a do Qenna, com as recomendações primeiro; "new",
    // "old" = pela versão em que o tema saiu; "az" = pelo nome). Fica salva.
    QString m_sort;
    QPushButton* m_sortButton = nullptr;

    // Meio
    QStackedWidget* m_middle = nullptr;
    QScrollArea* m_gridScroll = nullptr;
    ThemesPanelDetail::ThemeGridView* m_grid = nullptr;
    QTimer* m_hoverTimer = nullptr;

    // Lado
    QList<QPushButton*> m_sceneTabs;
    ThemesPanelDetail::ComparePreview* m_preview = nullptr;
    QLabel* m_nameLabel = nullptr;
    // A primeira letra do Night Session pisca e vira L (20/12/2026): o relógio do pisca
    class QTimer* m_flickerTimer = nullptr;
    void tickFlicker();
    QWidget* m_specialOrnament = nullptr;   // adorno dos Themes Especiais
    QToolButton* m_favButton = nullptr;
    QLabel* m_recBadge = nullptr;
    QLabel* m_authorLabel = nullptr;   // "por Fulano" + descrição, quando o tema tem autor
    ThemesPanelDetail::LoreCard* m_loreCard = nullptr;
    ThemesPanelDetail::Dot* m_dotText = nullptr;
    ThemesPanelDetail::Dot* m_dotMuted = nullptr;
    QLabel* m_contrastText = nullptr;
    QLabel* m_contrastTextUsing = nullptr;
    QLabel* m_contrastMuted = nullptr;
    QLabel* m_contrastMutedUsing = nullptr;
    ThemesPanelDetail::SimilarStrip* m_similar = nullptr;
    QPushButton* m_applyButton = nullptr;
    QPushButton* m_customizeButton = nullptr;
    QToolButton* m_moreButton = nullptr;
    // Animação (só nos temas Animados; toma o lugar de "Parecidos com este")
    QScrollArea* m_sideScroll = nullptr;
    QWidget* m_similarWrap = nullptr;
    QWidget* m_animWrap = nullptr;
    QList<QPushButton*> m_todButtons;
    QList<QPushButton*> m_rainButtons;
    QList<QCheckBox*> m_extraChecks;
    QLabel* m_animNote = nullptr;
    QCheckBox* m_realCheck = nullptr;
    QPushButton* m_animReset = nullptr;
    QTimer* m_animTimer = nullptr;
    // Penina Typist
    QWidget* m_typistWrap = nullptr;
    QLabel* m_typMachineKey = nullptr;
    QLabel* m_typPaperKey = nullptr;
    QLabel* m_typDeskKey = nullptr;
    QList<QAbstractButton*> m_typMachine, m_typPaper, m_typDesk;
    QList<QPushButton*> m_typWindow, m_typWall, m_typFrame, m_typMode, m_typIdle;
    QCheckBox* m_typJitter = nullptr;
    QCheckBox* m_typSound = nullptr;
    class QSlider* m_typVolume = nullptr;
    QPushButton* m_typReset = nullptr;
    // Tema de roteiro
    struct ScriptRow {
        QString id, type;
        QLabel* key = nullptr;
        QString label;
        QList<QAbstractButton*> buttons;
        QCheckBox* check = nullptr;
        class QSlider* slider = nullptr;
        QLabel* value = nullptr;   // o número do lado do slider
    };
    QWidget* m_scriptWrap = nullptr;
    QWidget* m_scriptBody = nullptr;
    QString m_scriptBuiltFor;
    QList<ScriptRow> m_scriptRows;
    QLabel* m_scriptError = nullptr;
    QPushButton* m_scriptRetry = nullptr;
    QPushButton* m_scriptReset = nullptr;
    // Configurações salvas do tema de roteiro (19/12/2026)
    void buildPresetRow(QWidget* body, class QVBoxLayout* v, const QString& dir);
    void openPresetMenu(const QString& dir);
    void showPresetNote(const QString& text, bool undo);
    QPushButton* m_presetPick = nullptr;
    QWidget* m_presetSaveRow = nullptr;
    QWidget* m_presetEditRow = nullptr;
    class QLineEdit* m_presetEdit = nullptr;
    QWidget* m_presetNoteRow = nullptr;
    QLabel* m_presetNote = nullptr;
    QPushButton* m_presetUndo = nullptr;
    QString m_presetUndoDir;
    int m_presetUndoIndex = -1;
    QString m_presetUndoName;
    QVariantMap m_presetUndoValues;
    int m_presetNoteToken = 0;

    // Rodapé
    QLabel* m_usingLabel = nullptr;
    QPushButton* m_importButton = nullptr;
    QPushButton* m_closeButton = nullptr;

    // Zoom da prévia
    QWidget* m_zoom = nullptr;
    QList<QPushButton*> m_zoomTabs;
    QLabel* m_zoomNames = nullptr;
    ThemesPanelDetail::ComparePreview* m_zoomPreview = nullptr;

    // Dia e noite (conteúdo de antes, agora como página do trilho)
    QCheckBox* m_autoSwitchCheck = nullptr;
    QWidget* m_autoSwitchBody = nullptr;
    QCheckBox* m_dayRoleCheck = nullptr;
    QCheckBox* m_nightRoleCheck = nullptr;
    QLabel* m_dayThemeLabel = nullptr;
    QLabel* m_nightThemeLabel = nullptr;
    QLabel* m_roleHint = nullptr;
    QTimeEdit* m_dayStartEdit = nullptr;
    QTimeEdit* m_nightStartEdit = nullptr;
    bool m_syncingAutoSwitchUi = false;
};
