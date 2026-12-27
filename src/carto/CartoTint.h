#pragma once

// Pintar o mapa por dado da ficha (27/12/2026, Lab "Dados dos territórios", aprovado pelo Pe): cada território
// ganha a cor do valor dele (quem controla, a religião, um sistema...). Duas cores no mesmo território viram listras.
// A tinta nasce da própria pintura do chão (de que linha do mundo veio cada pixel), então acompanha o relevo, a
// costa e o detalhe de perto, e fica embaixo dos nomes. São dois passos: a máscara (de quem é cada pixel e a que
// distância está da beira), cara e guardada, e a cor por cima dela, barata: trocar o ano só refaz a cor.

#include "CartoInfo.h"
#include "CartoPaint.h"

#include <QColor>
#include <QImage>

#include <cstdint>
#include <vector>

namespace carto {

struct Tint {
    struct Realm {
        std::vector<QColor> colors;   // nenhuma = sem esse dado
        double k = 1;                 // força (menos = apagado: o valor não é o que está em destaque)
        bool operator==(const Realm& o) const { return colors == o.colors && k == o.k; }
    };
    std::vector<Realm> realms;        // um por território do mapa; vazio = não está pintando
    bool dimRest = false;             // quem não tem o dado escurece
    bool on() const { return !realms.empty(); }
    bool operator==(const Tint& o) const { return realms == o.realms && dimRest == o.dimRest; }
    bool operator!=(const Tint& o) const { return !(*this == o); }
};

struct TintMask {
    int W = 0, H = 0, sub = 1;        // 1 pixel da máscara = sub × sub pixels da pintura
    std::vector<uint16_t> id;         // território + 1; 0 = mar ou terra sem dono
    std::vector<uint8_t> edge;        // distância até a beira, em terços de pixel da máscara
};

// g e aux são os da pintura; w × h é o tamanho do pedaço guardado no aux, com a origem dele em (x0, y0) da vista
TintMask tintMask(const World& w, const Info& info, const Geom& g, const Aux& aux, int aw, int ah, int x0, int y0, int sub);

// line e soft: a beira forte e a mais leve logo depois dela; stripe: largura da listra (tudo em pixels da máscara)
QImage tintImage(const TintMask& m, const Tint& t, double line, double soft, double stripe);

} // namespace carto
