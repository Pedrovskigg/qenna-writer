#pragma once

#include "LousaTypes.h"

#include <QJsonObject>
#include <QSize>
#include <QString>

class QImage;

// Ler e gravar um card (canvas.json da Lousa, mesa.json da Mesa). As duas usam o
// mesmo formato: é o que deixa uma nota passar da Mesa pra Lousa sem conversão.
namespace LousaCardIO {

CanvasCard  fromJson(const QJsonObject& o);
QJsonObject toJson(const CanvasCard& c);

// Foto de card: no máximo 900 px, JPEG em base64. `used` recebe o tamanho final.
QString encodePhoto(const QImage& src, QSize* used = nullptr);

} // namespace LousaCardIO
