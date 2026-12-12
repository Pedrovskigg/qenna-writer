#pragma once

#include <QPoint>
#include <QString>

class CardItem;
class QWidget;

// Folha de estilo do post-it: formato, como está preso, borda e cor, com as
// miniaturas desenhadas com o próprio card. Mora em LousaPanel.cpp (usa as peças
// dos popups da Lousa); a Mesa abre a mesma, sem o pin e com a memória dela em
// `settingsGroup`.
namespace LousaNoteStyle {
void popup(QWidget* parent, CardItem* card, const QPoint& globalPos,
           const QString& settingsGroup, bool withPin);
}
