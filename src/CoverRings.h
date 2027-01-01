#pragma once
// Os anéis da capa (31/12/2026): 60 ornamentos em volta do título, aprovados
// pelo Pe no Lab "Anéis na capa". O desenho de cada um é o do Lab, sem
// tradução: um roteirinho em resources/cover-rings que diz os traços, e aqui
// eles viram QPainterPath. Por isso tudo se regula (tamanho, espessura,
// quantidade) e nada é imagem pronta. Quem pinta (cor, metal, brilho, relevo)
// é o QuickCover.
//
// Só na thread da interface (o motor de roteiro mora nela).

#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QVector>

namespace CoverRings {

// O visual aprovado no Lab: é como o anel chega na capa.
struct Look {
    double size, y;               // diâmetro (fração da largura) e altura do centro
    const char* finish;           // o acabamento do QuickCover
    const char* color;
    double glow;                  // desfoque do brilho, em px da capa
    const char* glowColor;
    double weight, fade;          // espessura e "sumir embaixo"
    bool gap;                     // abre espaço pro título
    double opacity;
    bool shadow;
};

struct Ring {
    const char* key;
    const char* name;             // traduzíveis: ver name() e countLabel()
    const char* label;            // o que a quantidade conta: "Pétalas", "Folhas"...
    int count, min, max;
    Look look;
};

struct Group { const char* title; QVector<const char*> keys; };

const QVector<Ring>& all();
const Ring* find(const QString& key);
const QVector<Group>& groups();
QString name(const QString& key);
QString countLabel(const QString& key);
QString groupTitle(const Group& g);

struct Op {
    QPainterPath path;
    bool cut = false;             // recorta em vez de pintar
    bool stroke = false;
    double width = 0, alpha = 1;
    bool round = true;            // ponta redonda (senão, reta)
};
struct Art {
    QVector<Op> ops;
    QRectF bounds;                // em volta de (0,0), já com a espessura
};
// Os traços do anel com raio R, espessura (1 = a do Lab) e quantidade n.
Art art(const QString& key, double R, double weight, int n);

} // namespace CoverRings
