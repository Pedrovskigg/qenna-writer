#pragma once

#include <QDialog>
#include <QImage>
#include <QList>
#include <QString>

#include <functional>

#include "PhotoOriginals.h"

class QButtonGroup;
class QLabel;
class QPushButton;
class QTimer;
class CropCanvas;
class ElementsStore;

// Diálogo modal de recorte manual de foto — abre o seletor de arquivo, deixa
// o usuário arrastar/redimensionar um quadrado sobre a imagem original (em
// vez do crop automático centralizado de sempre) e devolve o resultado final
// pronto (quadrado 400x400 JPEG base64) pra salvar em Element::image. Único
// ponto de crop manual do app — substitui as duas cópias de crop automático
// que existiam em ElementCreateDialog e CharacterSheetPanel.
//
// Na foto (modo quadrado) a janela também tem o visual: os filtros e ajustes do
// Estúdio da capa, com a prévia no próprio recorte (30/12/2026, ideia do Pe).
// A original e a receita ficam em PhotoOriginals, pra "Ajustar" reabrir tudo.
class ImageCropDialog : public QDialog {
    Q_OBJECT
public:
    // Abre QFileDialog::getOpenFileName; se o usuário escolher um arquivo,
    // carrega a imagem, abre o diálogo de crop, e devolve a data URL final
    // (quadrado 400x400 JPEG base64). Retorna QString() se o usuário cancelar
    // em qualquer etapa (seleção de arquivo ou crop) ou a imagem não carregar.
    // elementType ("character", "setting", "object") liga o "Aplicar em todos".
    static QString pickAndCropImage(QWidget* parent, const QString& elementType,
                                     const QString& fileDialogTitle = tr("Selecionar foto"));

    // De onde vêm as fotos do "Aplicar em todos" (o elenco do projeto aberto).
    static void setElements(ElementsStore* store);

    // Mesmo diálogo de crop interativo, mas a partir de uma QImage já em
    // memória (sem QFileDialog) — usado depois de uma imagem gerada por IA.
    static QString cropImage(const QImage& source, QWidget* parent, const QString& elementType,
                              const QString& dialogTitle = tr("Ajustar recorte da foto"));

    // Reabre uma foto que já está no elemento, com a original, o recorte e o
    // visual de quando ela foi montada. Foto antiga, sem original guardada: parte
    // dela como está. QString() = cancelou ou não mudou nada.
    static QString adjustPhoto(const QString& photoDataUrl, QWidget* parent, const QString& elementType);

    // Sem UI — recorte automático (quadrado central), mesmo cálculo do
    // retângulo inicial do crop interativo. Usado no caminho headless (tool
    // de IA no chat), onde não há usuário no loop pra ajustar manualmente.
    static QString autoSquareDataUrl(const QImage& source);

    // Recorte LIVRE (sem trava de proporção) devolvendo a imagem recortada na
    // resolução original, sem reescalar nem reencodar — para imagem no corpo
    // do texto, onde quadrado 400x400 destruiria o enquadramento. Mesmo
    // canvas e mesmos controles do crop de foto; só muda a trava de proporção
    // e o retângulo inicial (aqui começa na imagem inteira).
    // Retorna QImage() se o usuário cancelar.
    static QImage cropRegion(const QImage& source, QWidget* parent,
                              const QString& dialogTitle = tr("Recortar imagem"));

private:
    // square = true trava o retângulo em quadrado (foto de personagem);
    // false libera as duas dimensões (imagem no editor).
    explicit ImageCropDialog(const QImage& original, QWidget* parent, bool square = true,
                             const PhotoRecipe& recipe = PhotoRecipe(), const QString& elementType = QString(),
                             const QString& opened = QString());

    // Abre a janela da foto e, no OK, guarda a receita e devolve a foto pronta.
    static QString runPhoto(const QImage& original, const PhotoRecipe& recipe, QWidget* parent,
                            const QString& title, const QString& elementType,
                            const QString& opened = QString(), bool* changed = nullptr);

    // "Aplicar em todos" (31/12/2026, ideia do Pe): o visual desta janela em todas
    // as fotos do mesmo tipo, cada uma com o próprio recorte.
    void applyToAll();
    void undoAll();
    int  photosOfType() const;             // quantos elementos do tipo têm foto
    static QRect recipeRect(const QSize& original, const QRectF& crop);   // nulo = quadrado central

    QWidget* buildLookPanel();
    void setLook(const PhotoLook& look);   // aplica e acerta os controles
    void lookChanged();                    // redesenha a prévia (com folga entre um passo e outro)
    void refreshTiles();                   // miniaturas dos filtros com o recorte de agora

    // Retângulo escolhido, já convertido de volta pra coordenadas da imagem
    // original e recortado aos limites dela. No modo quadrado, reforça o
    // quadrado; no modo livre, devolve como está.
    QRect resultRect() const;

    // Aplica o retângulo de crop escolhido (convertido de volta pra
    // coordenadas da imagem original) + o pipeline de encode final.
    QString resultDataUrl() const;

    // Recorte quadrado (coords da imagem original) + encode final (400x400
    // JPEG 92% em data URL) — núcleo compartilhado por resultDataUrl() e
    // autoSquareDataUrl().
    static QString cropAndEncode(const QImage& original, const QRect& cropRect,
                                 const PhotoLook& look = PhotoLook());

    QImage       m_original;  // resolução plena — só ela é usada no copy() final
    bool         m_square = true;
    CropCanvas*  m_canvas = nullptr;
    QPushButton* m_okBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;

    // o visual (só na foto)
    PhotoRecipe   m_recipe;                // como a janela abriu
    PhotoLook     m_look;
    PhotoLook     m_last;                  // o último visual usado no projeto
    QImage        m_display;               // a original no tamanho da tela, sem filtro
    QButtonGroup* m_tiles = nullptr;
    QPushButton*  m_repeatBtn = nullptr;
    QPushButton*  m_clearBtn = nullptr;
    QTimer*       m_previewTimer = nullptr;
    QList<std::function<void()>> m_syncSliders;
    bool          m_syncing = false;
    QString       m_type;                  // tipo do elemento; vazio = sem "Aplicar em todos"
    QString       m_opened;                // a foto que estava no elemento ao abrir (se veio do Ajustar)
    QString       m_restored;              // Desfazer devolveu esta foto: é ela que volta pra quem abriu
    QPushButton*  m_allBtn = nullptr;
    QPushButton*  m_undoAllBtn = nullptr;
};
