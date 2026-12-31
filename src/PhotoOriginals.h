#pragma once

#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>

// Memória das fotos de personagem, cenário e objeto: a imagem original, o
// recorte e o visual (filtro e cores) de cada foto que foi montada na janela de
// recorte. É o que deixa voltar do P&B pro colorido, ou abrir o recorte de novo,
// sem procurar o arquivo outra vez.
//
// Fica fora do elements.json de propósito: aquele arquivo é regravado inteiro a
// cada mudança de ficha. Aqui cada foto é um arquivo em [projeto]/imagens/originais.
//
// A chave é a própria foto pronta (hash do data URL). Assim nenhum lugar que
// troca, copia, apaga ou desfaz a foto de um elemento precisa saber disto: se a
// foto volta, a receita dela volta junto.
struct PhotoLook {
    QString filter = QStringLiteral("none");   // chaves de QuickCover::filters()
    int brightness = 100, contrast = 100, saturation = 100, temperature = 0;

    bool isPlain() const { return *this == PhotoLook(); }
    bool operator==(const PhotoLook& o) const
    {
        return filter == o.filter && brightness == o.brightness && contrast == o.contrast
            && saturation == o.saturation && temperature == o.temperature;
    }
    bool operator!=(const PhotoLook& o) const { return !(*this == o); }
    QImage apply(const QImage& img) const;
};

struct PhotoRecipe {
    QString   source;   // nome do arquivo da original (vazio = ainda não guardada)
    QRectF    crop;     // em fração da original (0..1); nulo = o quadrado central
    PhotoLook look;
};

namespace PhotoOriginals {

void setProjectRoot(const QString& root);

// A original e a receita de uma foto pronta. false = foto de antes desta
// memória existir (ou original perdida): quem chama parte da foto como está.
bool find(const QString& photoDataUrl, QImage* original, PhotoRecipe* recipe);

// Guarda a receita da foto pronta. Se recipe.source estiver vazio, guarda também a original.
// false = não deu pra gravar.
bool remember(const QString& photoDataUrl, const QImage& original, PhotoRecipe recipe);

// O último visual usado neste projeto ("Repetir o último visual"). Neutro = nenhum.
PhotoLook lastLook();
void setLastLook(const PhotoLook& look);

// "Aplicar em todos": as fotos de antes ficam num arquivo, pra dar pra desfazer
// mesmo depois de fechar o app. Só o último de cada tipo de elemento.
struct Swap { QString elementId, before, after; };
bool saveUndo(const QString& elementType, const QList<Swap>& swaps);
QList<Swap> undoFor(const QString& elementType);   // vazio = nada a desfazer; after vem só como hash
void clearUndo(const QString& elementType);
QString keyOf(const QString& photoDataUrl);        // o hash comparado com Swap::after

} // namespace PhotoOriginals
