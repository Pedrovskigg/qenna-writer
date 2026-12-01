#pragma once

// Criador de Mundos 3.0 — o mapa mora dentro do Criador (Lab B3Me1fiSgwasnCoAhFWNEG,
// aprovado pelo Pe em 30/11: "vai ficar adulto"). Este é o mapa da FAIXA da ficha:
// o Mapa de verdade (o mesmo carto::Canvas da ferramenta), visto de cima, sem as
// ferramentas de pintar. Ele carrega sozinho o mapa de fantasia do projeto, só pra
// ler, e voa até o território da ficha aberta. Clique num território abre a ficha
// dele; arrastar move, a roda aproxima.
// O widget é um só e muda de faixa a cada ficha (a faixa é refeita, o mapa não).

#include <QDateTime>
#include <QWidget>

#include <memory>

class TerritorioStore;
class QLabel;
class QToolButton;
class QHBoxLayout;

namespace carto { class Canvas; struct Doc; }

class CriadorMap : public QWidget {
    Q_OBJECT
public:
    explicit CriadorMap(QWidget* parent = nullptr);
    ~CriadorMap() override;

    void setProject(const QString& root, TerritorioStore* places);
    // há um mapa de fantasia com territórios no projeto (carrega na primeira vez)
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

signals:
    void placeClicked(const QString& placeId);
    void expandRequested();

protected:
    void resizeEvent(QResizeEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    bool ensureLoaded();
    void load();
    int realmOf(const QString& placeId) const;
    QString placeOfRealm(int r) const;
    void layoutOverlays();
    void syncCrumb();
    void flyNow(bool animate);

    carto::Canvas* m_canvas = nullptr;
    std::unique_ptr<carto::Doc> m_doc;
    TerritorioStore* m_places = nullptr;
    QString m_root, m_mapId, m_file;
    QDateTime m_stamp;
    bool m_tried = false, m_ok = false;
    QString m_focus, m_label;
    int m_sel = -1;
    double m_inset = 0.32;
    bool m_side = false;
    bool m_pendingFly = false;
    bool m_flown = false;
    QWidget* m_shade = nullptr;
    QWidget* m_crumb = nullptr;
    QHBoxLayout* m_crumbLayout = nullptr;
    QWidget* m_btns = nullptr;
};
