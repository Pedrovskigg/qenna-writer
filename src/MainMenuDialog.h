#pragma once

class QAction;
class QMenu;

#include <QDialog>
#include <QHash>
#include <QImage>
#include <QPixmap>
#include <QString>
#include <QStringList>

class QComboBox;
class QFrame;
class QGraphicsOpacityEffect;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QTimer;
class QVariantAnimation;
class QVBoxLayout;
class QPoint;
class StackView;
class LampMenuOverlay;
struct LibraryHooks;

// Tela inicial / menu do app — figurino próprio do Mira 2, layout editorial
// em duas colunas (deliberadamente diferente do topo-centralizado do Mira 1):
//   - Barra lateral à esquerda: logo em bom tamanho, quote literário rotativo
//     numa caixa de altura estável, e botões Novo/Carregar com ícones. Seletor
//     de idioma discreto no rodapé da barra.
//   - Área principal à direita: cabeçalho "Biblioteca" + contagem e as
//     vistas (ver LibraryViews):
//       * Continuar (padrão): o último projeto em destaque, com o Onde parei,
//         a meta de hoje e um botão que volta pro cursor; os outros embaixo.
//       * Vitrine: grade de capas com informação, busca e ordem.
//       * Cinema: a capa do projeto desfocada no fundo, carrossel embaixo.
//       * Seu dia: lista compacta + coluna com meta, sequência, semana e
//         lembretes de hoje.
//       * Estante: prateleiras com as capas de frente, o atual puxado pra fora.
//       * Pilha: livro herói em destaque e os demais numa faixa lateral em
//         "peek" — roda do mouse gira o baralho — ver StackView.
//     Sem projeto nenhum, no lugar das vistas entram as boas-vindas.
//
// Aparece automaticamente no startup quando não há projeto carregado, e
// é invocado também quando o usuário pede "Carregar projeto" pela barra.
class UpdateBanner;
class RecadosStrip;

class MainMenuDialog : public QDialog {
    Q_OBJECT
public:
    explicit MainMenuDialog(QWidget* parent = nullptr);

    void setRecentProjects(const QStringList& paths);
    void setAutoOpenPath(const QString& path);
    // Faixa de versão nova no topo da área principal (quem manda nela é o
    // MainWindow, que é quem baixa).
    UpdateBanner* updateBanner() const { return m_updateBanner; }

signals:
    void newProjectRequested();
    void newIdeaRequested();
    void loadProjectRequested();
    void openRecentRequested(const QString& path);
    // Abre o projeto e volta pro último ponto do "Onde parei" (cursor na frase).
    void resumeRequested(const QString& path);
    void removeRecentRequested(const QString& path);
    void deleteProjectRequested(const QString& path);
    void autoOpenChanged(const QString& path, bool enabled);
    // Emitido quando o user clica em "Verificar atualizações".
    void checkUpdatesRequested();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void applyDialogStyle();

private:
    // A ordem é a dos botões do cabeçalho (e o índice deles).
    enum class ViewMode { Continuar, Vitrine, Cinema, SeuDia, Estante, Pilha, Destaque };

    void buildUi();
    void buildSidebar(QVBoxLayout* col);
    void buildMainArea(QVBoxLayout* col);
    void refreshRecents();
    // Monta de novo a vista ativa a partir de m_recentPaths.
    void populateActiveView();
    // O que as vistas podem pedir (abrir, continuar, menu…), já adiado pro
    // próximo giro do loop.
    LibraryHooks makeHooks();
    // Botão direito num projeto, em qualquer vista.
    void showProjectMenu(const QString& path, const QPoint& globalPos);
    // Grava o idioma e reinicia o app (seletor da barra e das boas-vindas).
    void applyLanguage(const QString& lang);
    void setViewMode(ViewMode mode);
    void rotateQuote();
    // Troca o texto do quote pelo próximo e reagenda o timer, com fade-in.
    // Chamado ao fim do fade-out de rotateQuote (ou direto na 1ª exibição).
    void showNextQuote();
    // --- Logo rotativo da sidebar ---
    // Varre assets/logo/main-menu-Q em busca das artes da letra Q. A pasta é
    // copiada pro lado do executável pelo alvo sync-runtime-assets, então
    // basta jogar um PNG novo lá: nada neste arquivo precisa mudar.
    void loadLogoVariants();
    // Arte do índice, já normalizada e cacheada — carregada na primeira vez
    // que é pedida, não todas de uma vez na abertura do menu.
    QImage logoVariant(int index);
    // Faz o crossfade da arte atual pra próxima e reagenda o timer.
    void rotateLogo();
    // Atalho secreto: duplo clique no Q passa um brilho e prende a arte atual
    // (gravado em mainMenu/pinnedLogo); outro duplo clique solta a rotação.
    void toggleLogoPin();
    // Menu de contexto do Q: "Cor sólida do tema" troca a arte pela silhueta
    // na cor de destaque (mainMenu/logoSolid), pausando a rotação.
    void showLogoMenu(const QPoint& globalPos);
    void setLogoSolid(bool solid);
    // Arte atual, ou a silhueta na cor de destaque em modo cor sólida.
    QImage currentLogoImage();
    // Abre o diálogo de edição do projeto (nome/autor/gêneros/sinopse/capa)
    // e grava as alterações direto no índice. Atualiza o grid no fim.
    // openCover: já abre na capa rápida ("Criar capa" no menu do livro).
    void editProject(const QString& path, bool openCover = false);
    // Mostra o diálogo de confirmação com countdown; ao confirmar, emite
    // deleteProjectRequested para o MainWindow fazer a exclusão de fato.
    void confirmDeleteProject(const QString& path);
    // Recolore os ícones dos botões de ação conforme o tema atual (SVG tintado
    // no load não acompanha troca de tema sozinho).
    void refreshActionIcons();
    // Luz de cabeceira (18/12/2026): com a casca em tinta, o menu ganha a lâmpada por cima
    // (LampMenu) e guarda a vista à parte, que começa no Destaque (a M1 do Lab).
    void syncLampMode();

    // --- Barra lateral ---
    QLabel* m_quoteLabel = nullptr;
    QGraphicsOpacityEffect* m_quoteOpacity = nullptr;
    QLabel* m_logoLabel = nullptr;
    QTimer* m_quoteTimer = nullptr;
    // Caminhos das artes do Q, em ordem alfabética. Vazio = logo fixo antigo.
    QStringList m_logoPaths;
    QHash<int, QImage> m_logoFrames;
    int m_logoIndex = -1;
    QTimer* m_logoTimer = nullptr;
    QVariantAnimation* m_logoAnim = nullptr;
    QVariantAnimation* m_logoShine = nullptr;
    bool m_logoPinned = false;
    bool m_logoSolid = false;
    QPushButton* m_newBtn = nullptr;
    QPushButton* m_newIdeaBtn = nullptr;
    QPushButton* m_loadBtn = nullptr;
    QPushButton* m_infoBtn = nullptr;
    QPushButton* m_trashBtn = nullptr;
    QComboBox* m_langCombo = nullptr;
    // Luz de cabeceira (18/12/2026): a coluna vira a do Lab (Q pequeno, frase com a assinatura,
    // botões contornados, pé em links). As peças são as mesmas; layoutSidebar() troca a ordem.
    QVBoxLayout* m_sideCol = nullptr;
    QWidget* m_sideTopRow = nullptr;    // "Ver atualizações" + sininho (coluna de sempre)
    QWidget* m_sideLangRow = nullptr;   // idioma + ↑ + sobre + lixeira (coluna de sempre)
    bool m_sideLamp = false;
    bool m_sideLaidOut = false;
    void layoutSidebar(bool lamp);
    // "Idioma: ..." e os links Mensageiro · Ver atualizações · Buscar versão nova · Sobre · Lixeira.
    QLabel* m_footerLabel = nullptr;
    QString m_quoteText;   // a frase que está na tela (re-pintada quando o tema muda)
    void refreshFooter();
    void renderQuote();
    void openFooterLink(const QString& key);

    // --- Área principal ---
    QLabel* m_headingLabel = nullptr;
    QLabel* m_countLabel = nullptr;
    UpdateBanner* m_updateBanner = nullptr;
    RecadosStrip* m_recadosStrip = nullptr;
    QWidget* m_header = nullptr;          // título + botão das vistas + recados
    QPushButton* m_viewPick = nullptr;    // "Continuar ▾": abre a lista das vistas
    QMenu* m_viewMenu = nullptr;
    QList<QAction*> m_viewActions;        // índice = ViewMode
    QStringList m_viewNames;
    QWidget* m_viewHost = nullptr;        // onde a vista ativa mora
    QWidget* m_currentView = nullptr;     // vista montada agora (menos a Pilha)
    StackView* m_stackView = nullptr;     // pilha — fixa, só esconde

    ViewMode m_viewMode = ViewMode::Continuar;
    ViewMode m_normalView = ViewMode::Continuar;   // a vista de fora do tema, enquanto a lâmpada usa a dela
    bool m_lampViews = false;
    LampMenuOverlay* m_lamp = nullptr;
    QWidget* m_sidebar = nullptr;
    QWidget* m_mainArea = nullptr;
    QVBoxLayout* m_mainCol = nullptr;
    QStringList m_recentPaths;
    QString m_autoOpenPath;
};
