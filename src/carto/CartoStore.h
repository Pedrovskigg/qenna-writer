#pragma once

// Mapas do projeto: manifesto `mapas.json` (como o `lousas.json`) e um arquivo
// por mapa. O arquivo guarda a receita (semente, tipo, tamanho, clima) e só a
// DIFERENÇA do que o usuário mudou: ao abrir, o gerador refaz o mundo e a
// diferença é somada. Mapa gerado e nunca pintado ocupa poucos KB.

#include "CartoCore.h"

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace carto {

struct MapMeta {
    QString id;
    QString name;
    QString file;   // relativo à raiz do projeto, ex. "mapas/<id>.qmap"
    QString kind;   // vazio = Terra; "galaxy" = Galaxy Maps (arquivo .qgal)
};

// o que a janela lembra de cada mapa além do mundo
struct MapViewState {
    double ang = 0.0;
    double pitch = 40.0;
    QString mode = QStringLiteral("full");   // full · atlas · ink · terrain
    QString style = QStringLiteral("rich");  // rich · mira (visual do terreno)
    double hour = 14.4;
    QJsonObject extra;                       // camadas das próximas etapas (territórios, construções, nomes)
};

struct SaveJob;

class Store {
public:
    void setProjectRoot(const QString& root);
    QString projectRoot() const { return m_root; }

    // manifesto
    void loadManifest();
    void saveManifest() const;
    const QVector<MapMeta>& maps() const { return m_maps; }
    QString activeId() const { return m_activeId; }
    void setActiveId(const QString& id) { refresh(); m_activeId = id; saveManifest(); }
    // O Mapa e o Criador de Mundos escrevem na mesma lista: quem vai mexer nela lê de novo antes.
    void refresh();
    int indexOf(const QString& id) const;
    MapMeta createMap(const QString& name, const QString& kind = QString());      // registra (o arquivo nasce no primeiro save)
    QString absolutePath(const QString& id) const { return pathOf(id); }
    void renameMap(const QString& id, const QString& name);
    void removeMap(const QString& id);

    // um mapa
    bool loadMap(const QString& id, World& world, MapViewState& view) const;
    bool saveMap(const QString& id, const World& world, const MapViewState& view) const;
    SaveJob prepareSave(const QString& id, const World& world, const MapViewState& view) const;

private:
    QString manifestPath() const;
    QString pathOf(const QString& id) const;
    QString m_root;
    QVector<MapMeta> m_maps;
    QString m_activeId;
};

// Salvar em segundo plano: a mão do app só copia os campos (rápido); refazer o
// mundo da semente, calcular a diferença, comprimir e gravar vão pra outra linha.
struct SaveJob {
    QString path;
    int seed = 0, water = 60, size = 1;
    QString type, climate;
    double ref = 1, scale = 1;
    int W = 0, H = 0;
    std::vector<float> h, m, k;
    MapViewState view;
    std::shared_ptr<const Backdrop> backdrop;   // mapa de imagem: a imagem vai num .png ao lado (só a primeira vez)
};
bool writeSave(const SaveJob& job);

// mundo novo pela receita (gerado ou mar vazio)
World rebuildBase(int seed, int water, const QString& type, int size, const QString& climate);

} // namespace carto
