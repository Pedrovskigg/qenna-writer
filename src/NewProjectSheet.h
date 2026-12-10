#pragma once
// Folha de Novo projeto: tudo numa folha (no lugar das três janelas de antes —
// template, detalhes, pasta). À esquerda a capa, que abre o Estúdio da capa
// rápida com o mouse (ver QuickCover e CoverStudio); à direita título, autor
// (lembrado do último projeto), gêneros, sinopse, livro ou roteiro e com o
// que o projeto começa. A pasta é uma linha no rodapé, lembrando a última usada.

#include "QuickCover.h"
#include "SheetDialog.h"

#include <QJsonObject>
#include <QMargins>
#include <QPoint>
#include <QPointer>
#include <QStringList>

class OnboardingTour;
class QLabel;
class QLineEdit;
class QToolButton;
class QStackedWidget;
class QTextEdit;
class QuickCoverCanvas;
class TagEdit;

class NewProjectSheet : public SheetDialog {
    Q_OBJECT
public:
    NewProjectSheet(const QStringList& fontFamilies, QWidget* parent = nullptr);

    // Editar projeto (menu de contexto do card no menu principal): a mesma
    // folha, sem "Começa" e sem a pasta (não mudam depois de criado). A capa
    // de antes aparece como está; só vira capa rápida se o autor clicar nela.
    struct Existing {
        QString name, author, genres, synopsis;
        QString cover, coverBg;      // data URLs
        QJsonObject quickCover;      // ajustes da capa rápida, se ela foi usada
    };
    void setExisting(const Existing& e);
    // true = a capa não foi mexida: grava a de antes (cover/coverBg/quickCover iguais)
    bool keepsOriginalCover() const { return m_asIs; }
    // Abre já no Estúdio da capa ("Criar capa" no menu do livro, no menu principal).
    void openCoverEditor() { m_openStudioOnShow = true; }

    QString projectName() const;
    QString author() const;
    QString genres() const;
    QString synopsis() const;
    QString projectType() const;   // "book" | "screenplay"
    QString templateId() const;    // "blank" | "basic" | "advanced"
    // Roteiro que já existe (.fountain) pra trazer pro projeto; vazio = começa em branco.
    QString importPath() const { return m_importPath; }
    QString fullPath() const;      // <pasta escolhida>/<nome do projeto>
    // A capa pronta (com texto), a mesma sem texto (textura do menu principal)
    // e os ajustes da capa rápida, pra reabrir de onde parou.
    QString coverDataUrl() const { return m_coverFull; }
    QString coverBgDataUrl() const { return m_coverBg; }
    // Capa carregada pronta (imagem do computador) não tem ajustes de capa rápida.
    QJsonObject quickCoverJson() const { return m_loadedCover.isEmpty() ? QuickCover::toJson(m_spec) : QJsonObject(); }

public slots:
    void accept() override;
    void reject() override;   // com o tutorial aberto, o Esc fecha só o tutorial

protected:
    void showEvent(QShowEvent* e) override;

private:
    void openStudio();
    void loadCover();
    void refreshPath();
    void refreshCanvasTexts();
    // O "?" do cabeçalho (10/12/2026, pedido do Pe): passo a passo de como
    // criar o projeto, com os balões do passeio. A folha ganha uma faixa
    // transparente à direita enquanto ele está aberto, pro balão caber.
    void startGuide();
    void endGuide();
    QPointer<OnboardingTour> m_guide;
    QToolButton* m_helpBtn = nullptr;
    QMargins m_guideSavedMargins;
    QPoint m_guideSavedPos;

    QuickCover::Spec m_spec;
    bool m_openedOnce = false;
    bool m_openStudioOnShow = false;
    bool m_editMode = false;
    bool m_asIs = false;             // editando: a capa de antes, intocada
    Existing m_existing;
    QWidget* m_typeBox = nullptr;
    QWidget* m_templateBox = nullptr;
    QWidget* m_importBox = nullptr;
    QLabel* m_importLabel = nullptr;
    QString m_importPath;
    QWidget* m_pathRow = nullptr;
    QuickCoverCanvas* m_canvas = nullptr;
    QStackedWidget* m_right = nullptr;
    QLineEdit* m_title = nullptr;
    QLineEdit* m_author = nullptr;
    QLabel* m_authorHint = nullptr;
    TagEdit* m_genres = nullptr;
    QTextEdit* m_synopsis = nullptr;
    class SheetChoice* m_type = nullptr;
    class SheetChoice* m_template = nullptr;
    QLabel* m_templateHint = nullptr;
    QLabel* m_path = nullptr;
    QString m_parentDir;
    QString m_rememberedAuthor;
    QString m_coverFull;
    QString m_coverBg;
    QString m_loadedCover;           // capa pronta carregada do computador (data URL)
};
