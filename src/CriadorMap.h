#pragma once
#include <functional>

// Criador de Mundos 3.0 — o mapa mora dentro do Criador (Lab B3Me1fiSgwasnCoAhFWNEG,
// aprovado pelo Pe em 30/11: "vai ficar adulto"). Este é o mapa da FAIXA da ficha:
// o Mapa de verdade (o mesmo carto::Canvas da ferramenta), visto de cima, sem as
// ferramentas de pintar. Ele carrega sozinho o mapa de fantasia do projeto, só pra
// ler, e voa até o território da ficha aberta. Clique num território abre a ficha
// dele; arrastar move, a roda aproxima.
// O widget é um só e muda de faixa a cada ficha (a faixa é refeita, o mapa não).

#include <QColor>
#include <QDateTime>
#include <QHash>
#include <QIcon>
#include <QPair>
#include <QWidget>

#include <memory>

class TerritorioStore;
class QLabel;
class QToolButton;
class QHBoxLayout;

namespace carto { class Canvas; struct Doc; }
namespace real { class Panel; }

class CriadorMap : public QWidget {
    Q_OBJECT
public:
    std::function<bool(const QString& placeId)> placeInUse;   // o desfazer do mundo real: a ficha já é usada?
    explicit CriadorMap(QWidget* parent = nullptr);
    ~CriadorMap() override;

    void setProject(const QString& root, TerritorioStore* places);
    // há um mapa de fantasia com territórios no projeto. Da primeira vez ele abre em segundo plano (loaded avisa)
    bool available();
    bool hasPlace(const QString& placeId);
    // leva o mapa até o lugar (vazio = o mapa inteiro); label = o nome no caminho do topo
    void focusPlace(const QString& placeId, const QString& label, bool animate);
    // quanto da esquerda o título da ficha cobre (0–1): o alvo para à direita disso
    void setTitleInset(double frac) { m_inset = frac; }
    // a cor da página embaixo da faixa (o mapa se desfaz nela)
    void setPageColor(const QColor& c);
    // modo Imagem: o mapa fica à direita da arte e se desfaz nela. behind = o pedaço da arte que
    // está atrás do mapa (do tamanho do mapa, com o dpr); nulo = o mapa toma a faixa inteira
    void setBackdrop(const QImage& behind);
    // o arquivo do mapa mudou desde que foi lido (o Mapa grande gravou): lê de novo
    void reloadIfChanged();
    // Casa nova (Lab E9jSjuCogW3dJ4YWGbX5CT, 01/12): o mapa sai da faixa e vira o minimapa
    // embaixo da lista (ou a Mesa do cartógrafo). Encaixado: sem véu, sem caminho e sem os
    // botões do canto (quem tem os botões é o cabeçalho do minimapa).
    void setDocked(bool on);
    // quanto da esquerda está coberto por cima do mapa (a lista flutuando na Mesa do cartógrafo)
    void setCover(int leftPx);
    // a vista do mapa no Criador (Completo, Atlas, Tinta e as de arte), escolhida no olho do minimapa
    // (Pe, 01/12). Gravada só no Criador: a vista do Mapa grande fica como está. Vazio = igual ao Mapa
    void showViewMenu(QWidget* anchor);
    void setViewMode(const QString& mode);
    // a Vinheta do minimapa (01/12): o nome do lugar e o subtítulo embaixo; as cores do painel onde ela se desfaz
    void setCaption(const QString& name, const QString& sub);
    void setFrameColors(const QColor& page, const QColor& text, const QColor& muted);
    // os desenhos dos botões do minimapa: "expand", "full", "up", "down", "back", "eye"
    static QIcon glyph(const QString& name, const QColor& color, qreal dpr);
    // Mundo real (14/12): com o mapa ativo sendo a Terra de verdade, o minimapa é ele (real::Panel no modo Mini);
    // na Mesa do cartógrafo (setDesk) ganha as ferramentas de trazer, desenhar, marcar e renomear
    bool isReal() const { return m_realMode; }
    ::real::Panel* realPanel() const { return m_realMode ? m_real : nullptr; }
    void setDesk(bool on);
    // Pintar (27/12, Lab "Dados dos territórios"): cada lugar do mapa na cor de um dado da ficha dele. Quem decide as
    // cores é o Criador. wide = mostra o mapa inteiro em vez de voar pro lugar da ficha; legend = a do minimapa
    struct Paint {
        bool on = false, dimRest = false, wide = false;
        QHash<QString, QPair<QList<QColor>, double>> places;   // lugar -> cores e força
        QList<QPair<QColor, QString>> legend;
    };
    void setPaint(const Paint& paint);
    QStringList placesOnMap() const;                            // um por território do mapa ("" = sem ficha ligada)
    std::function<QString(const QString& placeId)> tipFor;     // o que a dica do mouse diz do território

signals:
    void placeClicked(const QString& placeId);
    void expandRequested();
    void loaded();        // o mapa abriu (ou descobriu que não tem território)
    void realChanged();   // o mundo real ganhou, perdeu ou mudou um lugar

protected:
    void resizeEvent(QResizeEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    bool ensureLoaded();
    void load();
    void adopt(std::shared_ptr<carto::Doc> doc, const QString& id, const QString& style, const QString& mode, double hour);
    bool m_loading = false;
    int m_loadToken = 0;
    QLabel* m_wait = nullptr;
    int realmOf(const QString& placeId) const;
    QString placeOfRealm(int r) const;
    void layoutOverlays();
    void syncCrumb();
    void flyNow(bool animate, bool close = false);   // close = até o lugar, mesmo com o mapa pintado
    void applyTint();
    Paint m_paint;
    bool m_refly = false;
    QString pickMode(const QString& fileMode) const;
    QString m_fileMode;   // a vista gravada no arquivo do mapa
    void syncVignette();
    QWidget* m_vig = nullptr;
    QWidget* m_compassHit = nullptr;          // a mão na rosa: gira o mapa / volta o norte
    class QVariantAnimation* m_northAnim = nullptr;
    QString m_capName, m_capSub;

    carto::Canvas* m_canvas = nullptr;
    std::shared_ptr<carto::Doc> m_doc;
    TerritorioStore* m_places = nullptr;
    QString m_root, m_mapId, m_file;
    QDateTime m_stamp;
    bool m_tried = false, m_ok = false;
    QString m_focus, m_label;
    int m_sel = -1;
    double m_inset = 0.32;
    bool m_side = false;
    bool m_docked = false;
    int m_cover = 0;
    bool m_pendingFly = false;
    bool m_flown = false;
    QWidget* m_shade = nullptr;
    QWidget* m_crumb = nullptr;
    QHBoxLayout* m_crumbLayout = nullptr;
    QWidget* m_btns = nullptr;
    ::real::Panel* m_real = nullptr;
    bool m_realMode = false;
    bool m_desk = false;
    QString m_realName;
    bool openReal(const QString& id, const QString& file, const QString& name);
    void leaveRealMode();
};
