#pragma once

// Temas de roteiro (15/12/2026, pedido do Pe: temas especiais "nível Penina"
// que viajam num .qtheme e rodam no app, pra recompensa de quem doa).
//
// O tema traz uma pasta com um roteiro em JavaScript (main.js) e a arte dele.
// O app roda o roteiro numa caixa fechada (QJSEngine sem nenhuma extensão: sem
// arquivo, sem internet, sem relógio de fundo), com um vigia que corta o
// roteiro se ele travar, e desenha o que ele pede com o pincel do ScriptCanvas
// (a língua do Canvas 2D do navegador).
//
// O roteiro registra o tema assim:
//
//     Qenna.theme({
//       create(app) {                 // uma por mesa (a da janela, cada prévia)
//         return {
//           step(dt) {},              // dt em segundos
//           back(ctx) {},             // a mesa, atrás da folha
//         };
//       }
//     });
//
// `app` traz o tamanho (width × height; a altura é sempre 758, a da cena dos
// Temas Animados), a folha (app.sheet = {x, y, w, h}), o relógio (app.time),
// se é a mesa de verdade ou uma prévia (app.live), app.dark, app.hour e a
// paleta do tema (app.palette = {app, page, ink, accent}).
// Qenna.image("arte/x.png") abre uma imagem do pacote, Qenna.canvas(w, h) cria
// uma tela fora da tela, Qenna.include("outro.js") junta outro arquivo do
// pacote e Qenna.log(...) escreve no registro.
//
// Etapas: 1 = motor + mesa; 2 = a frente da folha e os ganchos do editor
// (tecla, cursor, reservar a linha); 3 = som, mouse, mover a folha, sombra,
// letras tortinhas, Personalizar e miniaturas; 4 = a Penina portada como prova.
// O guia completo de quem escreve tema: concepts/script-themes/LEIA.md.

#include <QColor>
#include <QList>
#include <QObject>
#include <QRectF>
#include <QHash>
#include <QString>
#include <QVariant>

#include <functional>
#include <memory>

class QPainter;

class ZipReader;
class ZipWriter;
namespace AnimBg { class Layer; }

namespace ScriptTheme {

inline const QString kScene = QStringLiteral("script");
// Os temas de roteiro que vêm dentro do app (moram no executável, resources/script-themes).
inline const QString kBedsideId = QStringLiteral("luz-de-cabeceira");
inline const QString kBedsideDir = QStringLiteral(":/script-themes/luz-de-cabeceira");
// Pasta de dentro do .qtheme onde mora o roteiro.
inline const QString kZipFolder = QStringLiteral("script/");

// Onde os roteiros importados moram (dados do app, uma pasta por uuid).
QString themesRoot();

// A camada da mesa que roda o roteiro da pasta `dir`.
std::unique_ptr<AnimBg::Layer> makeLayer(const QString& dir);

// Pacote: tira a pasta script/ do zip pra themesRoot()/<uuid> (só nomes
// seguros e tipos conhecidos). Devolve a pasta, ou vazio se o zip não tem roteiro.
QString extractFromZip(const ZipReader& zip, const QString& uuid, QString* error);
// E o caminho de volta: a pasta inteira vira script/ dentro do zip.
bool addToZip(ZipWriter& zip, const QString& dir, QString* error);

// O último erro do roteiro dessa pasta (vazio = rodando bem). Pra mostrar no painel de Temas.
QString lastError(const QString& dir);

// ---- Etapa 2: a frente da folha e o editor (ScriptOverlay) ----
// Tudo nas unidades da cena (altura 758), como a mesa.
struct Live {
    bool valid = false;
    QRectF sheet;          // a folha
    QRectF view;           // a área visível da coluna (a viewport da rolagem)
    QRectF text;           // onde o texto mora (a viewport do editor)
    QRectF editor;         // o editor inteiro, com o respiro de cima e de baixo (o topo dele = logo abaixo do DocHeader)
    QRectF caret;          // o cursor (a linha que se escreve)
    double caretDocY = 0;  // o topo do cursor no documento (não muda com a rolagem)
    double scale = 1;      // pixels da janela por unidade
    double lineHeight = 20;
    double charWidth = 9;
    double margin = 40;    // margem do texto dentro da folha
    double sheetShift = 0; // quanto a folha está deslocada (Qenna.editor.moveSheet)
    bool pageMode = false; // modo de página (a folha não anda nem reserva)
    bool characterSheet = false; // a ficha de um personagem está aberta por cima da folha (app.characterSheet)
    double scrollPos = 0, scrollMax = 0, scrollPage = 0;   // a rolagem do texto (unidades da cena)
};
void setLive(const QString& dir, const Live& live);
// O roteiro tem front(ctx)? (a mesa de verdade já montou a instância dele)
bool hasFront(const QString& dir);
// Qenna.theme({ still: true }): a mesa é parada; o app só repinta ela quando algo muda (Personalizar, tamanho).
bool stillBack(const QString& dir);
// Qenna.theme({ quietFront: true }): tecla, cursor e rolagem não repintam a frente sozinhos;
// ela repinta quando o roteiro pede (Qenna.editor.repaint() ou tick devolvendo true).
bool quietFront(const QString& dir);
// Pinta front(ctx) da instância da mesa de verdade. O pincel já está nas unidades da cena.
void paintFront(const QString& dir, QPainter& p);
// Um passo da frente (tick(dt) do roteiro). true = ainda tem algo se mexendo.
bool tickFront(const QString& dir, double dt);
// Uma tecla no editor: code no estilo do navegador ("KeyA", "Space", "Enter"),
// o texto que ela escreve e o tipo ("char", "space", "back", "enter", "other").
struct Key {
    QString code, text, kind;
    bool ctrl = false, shift = false, alt = false, repeat = false;
};
void sendKey(const QString& dir, const Key& k);
void sendKeyUp(const QString& dir, const Key& k);
// O mouse na folha (unidades da cena). type: down, up, move, dbl, wheel.
// Devolve true se o roteiro ficou com o clique (não vai pro texto).
struct Pointer {
    QString type;
    double x = 0, y = 0, dx = 0, dy = 0;
    int button = 0;        // 0 esquerdo, 1 meio, 2 direito
};
bool sendPointer(const QString& dir, const Pointer& e);
// Avisa o roteiro de algo do app ("start", "stop", "caret", "scroll", "blur", "settings").
void sendEvent(const QString& dir, const QString& name);
// O que o roteiro pode pedir ao editor (Qenna.editor.*), em unidades da cena.
struct EditorHost {
    bool active = false;
    std::function<void(double y, double below, bool scroll, bool keepTop)> lineAt;   // linha que se escreve nessa altura
    std::function<void()> release;                                      // devolve a folha como era
    std::function<void(double y, bool scroll)> holdLine;                // linha nessa altura sem encurtar a folha
    std::function<void()> repaint;                                      // pede quadros da frente
    std::function<void(double dx)> moveSheet;                           // a folha anda pro lado (0 = no lugar)
    std::function<void(double y)> shadowBottom;                         // a sombra da folha acaba aqui (< 0 = inteira)
    std::function<void(const QString& code)> press;                    // aperta uma tecla ("Enter", "Backspace", "Tab", "KeyA"...)
    std::function<void(const QString& text)> type;                      // escreve um texto
    std::function<void(double seconds)> wake;                           // tick(dt) de novo daqui a tanto
    std::function<void(double y)> scrollTo;                             // rola o texto até essa posição (unidades)
    std::function<void(bool on)> scrollbar;                             // mostra/esconde a barra de rolagem do lado da folha
};
void setEditorHost(const QString& dir, const EditorHost& host);

// ---- Etapa 3: som, Personalizar, letras tortinhas e prévias ----

// Letras tortinhas (Qenna.editor.jitter): o tema de roteiro em uso pediu.
bool jitterActive();
// O tema em uso faz o som das teclas ele mesmo (Qenna.theme({ keySounds: true })):
// o som de máquina do Som Imersivo fica quieto.
bool ownsKeySound();

// Personalizar: o roteiro declara o que dá pra mudar em Qenna.theme({ settings: [...] }).
struct Option {
    QString id, label, color;
};
struct Setting {
    QString id, type, label;      // type: swatches | chips | toggle | slider
    QVariant def;
    QList<Option> options;
    bool custom = false;          // swatches: bolinha de cor livre no fim
    int min = 0, max = 100;       // slider
    QString enabledBy;            // id de um toggle que liga este
    // Só aparece com outro item (um chips) numa destas opções (19/12/2026, a Luz de cabeceira:
    // "a luz segue o cursor" só existe com a haste em cima ou embaixo). Vazio = sempre.
    QString showWhen;
    QStringList showWhenIn;
    bool page = false;            // swatches: a cor da folha
    double div = 1;               // slider: o número mostrado é o valor / div
    int decimals = 0;             // slider: casas do número mostrado
    QString suffix;               // slider: o que vem depois do número ("%", " cm", "°")
    // Guardado à parte por opção de outro item (18/12/2026, a Luz de cabeceira: cada posição da
    // haste com os seus ajustes). per = id de um chips; perKey: opção → grupo que divide o mesmo
    // valor ("" = a chave de sempre); perDefault: grupo (ou opção) → o padrão dele.
    // A aba do Personalizar onde o item mora (20/12/2026, a Luz de cabeceira: Lâmpada · Luz · Folha).
    // Vazio = acima das abas. Sem nenhum item com aba, a lista é corrida como antes.
    QString tab;
    QString per;
    QHash<QString, QString> perKey;
    QHash<QString, QVariant> perDefault;
};
QList<Setting> settings(const QString& dir);
QVariant settingValue(const QString& dir, const QString& id);
void setSettingValue(const QString& dir, const QString& id, const QVariant& value);
void resetSettings(const QString& dir);
bool settingsAtDefault(const QString& dir);
// Configurações salvas (19/12/2026, o Pe: "um botão de salvar configuração atual que a coloca
// dentro de uma lista"). Cada uma guarda o Personalizar inteiro, inclusive os grupos por opção.
struct Preset {
    QString name;
    QVariantMap values;
};
QList<Preset> presets(const QString& dir);
QString savePreset(const QString& dir, const QString& name);   // devolve o nome usado (repetido ganha número)
void applyPreset(const QString& dir, const Preset& p);
void removePreset(const QString& dir, int index);
void insertPreset(const QString& dir, int index, const Preset& p);   // o Desfazer do excluir
int currentPreset(const QString& dir);   // a salva que bate com o estado de agora (-1 = nenhuma)
// O título da seção do Personalizar (Qenna.theme({ settingsTitle: ... })); vazio = "Personalizar".
QString settingsTitle(const QString& dir);
// Muda quando o desenho do tema pode ter mudado (Personalizar, roteiro recarregado): chave de cache das prévias.
QString stateKey(const QString& dir);
// A cor da folha escolhida no Personalizar (vazio = o tema não muda a folha).
QString pageColor(const QString& dir);
// A casca do app (17/12/2026, a Luz de cabeceira): o roteiro diz em Qenna.theme({ chrome(s) {...} })
// como as barras, gavetas, menus e fichas se vestem com as escolhas do Personalizar.
//   look "tinta": a casca vira tinta na própria folha escura; o que tem fundo ganha uma luz do lado.
//   look "vidro": vidro escuro e quente, com a cor da lâmpada no lugar do destaque do app.
// Vazio = o tema não mexe na casca.
struct Chrome {
    QString look;
    QColor lamp, paper, ink;
    QColor sheet;   // a folha onde a luz não chega (a penumbra do quarto, da Sombra): o fundo das gavetas
    double cursorLight = 1.0;   // tamanho da luz do mouse fora do editor (1 = o do Lab)
    QString side;   // de que lado a lâmpada se prende na folha: "esquerda" (padrão), "direita" ou "emcima"
    bool isEmpty() const { return look.isEmpty(); }
    bool operator==(const Chrome& o) const { return look == o.look && lamp == o.lamp && paper == o.paper && ink == o.ink && sheet == o.sheet && side == o.side && qFuzzyCompare(cursorLight, o.cursorLight); }
    bool operator!=(const Chrome& o) const { return !(*this == o); }
};
Chrome chrome(const QString& dir);
// O nome de uma opção (ou "personalizada" pra cor livre).
QString optionLabel(const Setting& s, const QString& value);

// Prévia do painel de Temas: front(ctx) de uma instância de prévia, por cima da folha desenhada.
// O pincel está nas unidades da cena (W × 758) e sheet é a folha nelas.
struct Preview {
    double W = 1440;
    QRectF sheet;
    QColor app, page, ink, accent;
    bool dark = true;
};
void paintPreviewFront(const QString& dir, QPainter& p, const Preview& pv);

// Lê o roteiro de novo (botão "Tentar de novo" do painel, depois de um erro).
void reload(const QString& dir);

class Notifier : public QObject {
    Q_OBJECT
public:
    static Notifier* instance();
signals:
    void settingsChanged(const QString& dir);
    void presetsChanged(const QString& dir);
    void jitterChanged();
    void reloaded(const QString& dir);
    // Qenna.editor.repaintDesk(): a mesa parada (still) mudou e precisa ser repintada.
    void deskDirty(const QString& dir);
private:
    Notifier() = default;
};

} // namespace ScriptTheme
