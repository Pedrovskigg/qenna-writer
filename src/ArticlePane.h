#pragma once

// Criador de Mundos 3.0 — a coluna do artigo (etapa 3), como no Lab:
//   - barra fixa e PEQUENA acima do título: B, I, U, Título, Lista (o Pe pediu
//     menor; a barra flutuante não aparecia pra ele e foi trocada por esta);
//   - título editável + botão "Segredo" do artigo inteiro;
//   - tira fina na borda direita: artigos e pastas, + artigo, + pasta,
//     marcadores, comentários e memórias (com contador);
//   - menu de seleção: Marcador, Comentário, Memória (vai pro Pensário), Segredo;
//   - menção automática: nome de qualquer coisa do mundo ganha um sublinhado,
//     o mouse em cima mostra o cartão, Ctrl+clique abre a ficha.
// Fica viva enquanto a ficha da esquerda se refaz: digitar nunca perde o foco.

#include "WorldArticles.h"

#include <QPointer>
#include <QTextEdit>
#include <QWidget>

class QLabel;
class QLineEdit;
class QToolButton;
class QTreeWidget;
class QTimer;
class QVBoxLayout;
class QFrame;
class QTextEdit;
class SpellHighlighter;
class SystemRulesPane;
class CharacterSheetPanel;

class ArticleEditor : public QTextEdit {
    Q_OBJECT
public:
    static constexpr int MarkProperty = 0x10B0;   // QTextFormat::UserProperty + 0xB0

    explicit ArticleEditor(QWidget* parent = nullptr);
    void setMarkKinds(const QHash<QString, QString>& kinds) { m_kinds = kinds; refreshDecor(); }
    void setMentions(const QList<WorldArticles::NameHit>& hits) { m_mentions = hits; refreshDecor(); }
    void applyMark(const QString& id, int start, int end);
    void removeMark(const QString& id);
    QList<WorldArticles::Mark> collectMarks(const QString& art) const;
    QString markAt(int pos, QString* kind = nullptr) const;
    void refreshDecor();

signals:
    void selectionReady();
    void mentionHovered(const QString& key, const QPoint& globalPos);
    void mentionLeft();
    void mentionActivated(const QString& key);
    void commentClicked(const QString& markId);

protected:
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void keyReleaseEvent(QKeyEvent* e) override;

private:
    QString mentionAt(int pos) const;
    QHash<QString, QString> m_kinds;              // id da marca → tipo
    QList<WorldArticles::NameHit> m_mentions;
    QString m_hoverKey;
};

class ArticlePane : public QWidget {
    Q_OBJECT
public:
    ArticlePane(WorldCatalog* catalog, WorldArticles* book, QWidget* parent = nullptr);

    void setOwner(const QString& ownerKey);       // troca de ficha
    void openArticle(const QString& art);
    QString owner() const { return m_owner; }
    void externalChanged();                        // algo mudou fora (outra janela, outra ficha)
    void flush();                                  // grava o que estiver pendente
    void applyTheme();
    void setYear(int year) { m_year = year; }
    void setReaderMode(bool on);   // "Como o leitor vê": esconde artigos e trechos secretos, só leitura
    // Sistemas (04/12): a coluna tem duas vistas, Regras (a principal) e Artigos.
    void showRules(const QString& flashNodeId = QString());
    bool rulesShown() const;

signals:
    void navigateRequested(const QString& ownerKey, const QString& art);

protected:
    void resizeEvent(QResizeEvent* e) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildUi();
    void loadArticle();
    void rebuildStrip();
    void rebuildPanel();
    void scheduleSave();
    void saveNow();
    void updateMentions();
    void showSelectionMenu();
    void hideSelectionMenu();
    void markSelection(const QString& kind);
    void openCommentBox(const QString& markId);
    void showCard(const QString& key, const QPoint& globalPos);
    void setPanel(const QString& panel);
    void syncFormatButtons();
    void format(const QString& cmd);
    void syncMode();
    QWidget* makeSwitch(QWidget* parent);
    void refreshSwitches();
    void hoverCard(const QString& key, const QPoint& gp);
    void leaveCard();

    WorldCatalog* m_cat;
    WorldArticles* m_book;
    QString m_owner;
    QString m_art;
    QString m_panel;                                // "", "tree", "bm", "cm", "mem"
    QString m_targetFolder;                         // onde nasce o próximo artigo
    QString m_renaming;
    int m_year = 0;
    bool m_loading = false;
    bool m_dirty = false;
    bool m_reader = false;
    QLabel* m_readerBanner = nullptr;

    QWidget* m_toolbar = nullptr;
    QLabel* m_crumb = nullptr;
    QLineEdit* m_title = nullptr;
    QToolButton* m_secretBtn = nullptr;
    QLabel* m_note = nullptr;
    ArticleEditor* m_editor = nullptr;
    // Personagem/objeto com ficha estruturada (14/12/2026): o "Visão geral" É a ficha da
    // gaveta, editável aqui mesmo (o mesmo componente do editor, fonte única).
    QPointer<CharacterSheetPanel> m_sheet;
    QString sheetItemFor(const QString& owner, const QString& art) const;
    QWidget* m_panelBox = nullptr;
    QVBoxLayout* m_panelLayout = nullptr;
    QWidget* m_strip = nullptr;
    QVBoxLayout* m_stripLayout = nullptr;
    QFrame* m_selMenu = nullptr;
    QToolButton* m_secMenuBtn = nullptr;
    QFrame* m_commentBox = nullptr;
    QTextEdit* m_commentEdit = nullptr;
    QString m_commentId;
    bool m_commentIsNew = false;
    QFrame* m_card = nullptr;
    QTimer* m_saveTimer = nullptr;
    QTimer* m_mentionTimer = nullptr;
    QTimer* m_cardTimer = nullptr;
    QLabel* m_toast = nullptr;
    QPointer<SpellHighlighter> m_spell;
    QHash<QString, QToolButton*> m_fmtButtons;
    QWidget* m_col = nullptr;
    SystemRulesPane* m_rules = nullptr;
    QList<QWidget*> m_switches;                     // a chave "Regras | Artigos" (uma em cada vista)
    QHash<QString, bool> m_artMode;                 // sistema aberto em Artigos (o padrão é Regras)
};
