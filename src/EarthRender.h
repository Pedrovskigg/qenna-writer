#pragma once

// A Terra pintada (14/12/2026, port do Lab "Mundo real no Criador", slug 029cb6b7).
// A mesma conta do shader do Lab, feita no processador, em todos os núcleos:
// a textura da Terra (pintada pelo pintor dos planetas do Criador com a geografia
// de verdade), o relevo por cima (some ao aproximar), as nuvens, e a luz do sol de
// agora: dia e noite, luz das cidades no escuro, reflexo do sol no mar, pôr do sol
// e a névoa azul na borda. Serve o globo e o mapa plano do Mapa-múndi.
//
// A textura tem dois andares: a de 4096 (sempre na memória, com as reduções de
// longe) e a de 8192 em 32 pedaços de 1024, lidos em segundo plano só quando o
// mapa chega perto. Enquanto o pedaço não chega, aquele trecho sai da 4096 e o
// mapa se repinta sozinho quando ele chega (onDetailLoaded).

#include <QImage>

#include <functional>

namespace earth {

struct View {
    bool globe = true;
    int W = 0, H = 0;                       // pixels de verdade (com o dpr)
    // globo: raio em pixels e o ponto do centro (graus)
    double R = 0, lon0 = 0, lat0 = 0;
    // plano: pixels por grau e a origem (x = lon·scale + offX, y = −lat·scale + offY)
    double scale = 1, offX = 0, offY = 0;
    double strength = 1;                    // relevo (0 = nada, 1 = cheio)
    double atmo = 0;                        // sol, noite, luzes, névoa (some ao aproximar)
    double cloud = 0;                       // nuvens
    bool sun = false;                       // há sol (só no globo)
    double sx = 0, sy = 0, sz = 1;          // direção do sol na câmera (x direita, y cima, z pra quem olha)
};

// as texturas abriram (a primeira chamada lê do disco, ~0,3 s)
bool available();
// o disco (globo) ou o retângulo (plano), ARGB32_Premultiplied W×H; fora do disco, transparente
QImage render(const View& v);
// avisa (na linha da tela) quando chegam pedaços nítidos pedidos por um render
void onDetailLoaded(std::function<void()> fn);
// devolve a memória dos pedaços nítidos (o mapa fechou)
void releaseDetail();

} // namespace earth
