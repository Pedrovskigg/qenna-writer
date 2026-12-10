#pragma once
// Visão de cores (Configurações → Aparência, 09/12/2026, ideia do Pe: "um user
// daltônico, eu quero que ele desfrute dos themes").
//
// Não é filtro na tela inteira (isso lavaria a arte e as fotos dos temas): só
// as cores que SIGNIFICAM alguma coisa mudam, para cores que aquele olho
// distingue. Duas frentes:
//   - cores de sentido do tema (sucesso, perigo, aviso, informação): a matiz
//     troca, a claridade e a saturação do tema ficam — o tema continua com a
//     cara dele. Entra nos Theme::accent*() e cobre Timeline, Outline, Lousa…
//   - as 8 cores da paleta de marcadores: trocam SÓ NA TELA. O marcador sem
//     comentário mora no próprio texto (cor de fundo no HTML), então a cor
//     trocada é desfeita antes de salvar (markerHtmlForStorage) e o arquivo
//     guarda sempre a cor original: desligar o modo devolve tudo como era.
//     As cores trocadas são claras o bastante pro texto por cima continuar
//     preto (MarkerStore::pickContrastingFg), senão o branco ficaria salvo.
// Paletas calculadas simulando cada tipo (matrizes de Machado 2009) e
// maximizando a menor diferença entre pares (CIELAB).

#include <QColor>
#include <QObject>
#include <QString>

class QTextDocument;

namespace ColorVision {

enum Mode { Normal = 0, Protan = 1, Deutan = 2, Tritan = 3 };
enum Role { Success, Danger, Warning, Info };

Mode mode();
// Troca o modo: avisa aboutToChange (o editor ainda com as cores velhas) e changed.
void setMode(Mode m);

class Notifier : public QObject {
    Q_OBJECT
signals:
    void changed();
};
Notifier* notifier();

// Cor de sentido do tema ("#rrggbb" ou "rgba(...)") como o modo pede; Normal = igual.
QString semantic(const QString& themeColor, Role role);

// Marcador: a cor guardada → a da tela; e a volta (qualquer cor trocada de
// qualquer modo → a original da paleta; outra cor qualquer fica como está).
QColor markerDisplay(const QColor& stored);
QColor markerOriginal(const QColor& shown);
// HTML do editor: troca as cores de fundo da paleta pelas da tela (ao abrir)…
QString markerHtmlForDisplay(const QString& html);
// …e devolve as originais (antes de salvar).
QString markerHtmlForStorage(const QString& html);
// Repinta, no documento aberto, os grifos da paleta pro modo atual.
void recolorMarkers(QTextDocument* doc);

} // namespace ColorVision
