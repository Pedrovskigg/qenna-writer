// Luz de cabeceira (16/12/2026): o Theme Especial nº 2, presente de ano novo (vem dentro do app). Escrever no
// escuro, com uma luzinha presa numa haste do lado da folha. Nasceu de um vídeo
// que o Pe mandou e virou Lab (concepts/luz-de-cabeceira); este é o Lab portado.
//
// Quem pinta o quê:
//  back(ctx)  = a mesa, os objetos e o papel por baixo da folha (a folha do
//               editor fica transparente) — assado numa tela só, de vez em quando.
//  front(ctx) = por cima do texto: a mola do caderno, a luz (multiplicada, então
//               escurece o papel e a tinta juntos) e a haste com a cabeça acesa.
Qenna.include("luz.js");
Qenna.include("janela.js");
Qenna.include("cabecas.js");
Qenna.include("mesa.js");

function L5(pt, en, es, it, fr) { return { pt: pt, en: en, es: es, it: it, fr: fr }; }
// as abas do Personalizar (20/12, Lab "Personalizar", o Pe escolheu a B: um grupo de cada vez)
var TAB_LAMPADA = L5("Lâmpada", "Lamp", "Lámpara", "Lampada", "Lampe");
var TAB_LUZ = L5("Luz", "Light", "Luz", "Luce", "Lumière");
var TAB_JANELA = L5("Janela", "Window", "Ventana", "Finestra", "Fenêtre");
var TAB_FOLHA = L5("Folha", "Page", "Hoja", "Foglio", "Feuille");
// as que têm ajustes (todas menos "Nada")
var JANELAS = ["lua", "persiana", "galho", "chuva", "neve", "cortina", "cobogo", "vitral", "escotilha", "farois", "neon"];
function opt(id, pt, en, es, it, fr) { return { id: id, label: L5(pt, en, es, it, fr) }; }

var CORES = {
  chama: L5("Chama · 1600 K", "Flame · 1600 K", "Llama · 1600 K", "Fiamma · 1600 K", "Flamme · 1600 K"),
  ambar: L5("Âmbar · 1900 K", "Amber · 1900 K", "Ámbar · 1900 K", "Ambra · 1900 K", "Ambre · 1900 K"),
  antiga: L5("Antiga · 2700 K", "Vintage · 2700 K", "Antigua · 2700 K", "Antica · 2700 K", "Ancienne · 2700 K"),
  branca: L5("Branca · 4000 K", "White · 4000 K", "Blanca · 4000 K", "Bianca · 4000 K", "Blanche · 4000 K"),
  dia: L5("Luz do dia · 5600 K", "Daylight · 5600 K", "Luz de día · 5600 K", "Luce diurna · 5600 K", "Lumière du jour · 5600 K"),
  verde: L5("Verde", "Green", "Verde", "Verde", "Vert"),
  rubi: L5("Rubi", "Ruby", "Rubí", "Rubino", "Rubis"),
  lua: L5("Lua", "Moon", "Luna", "Luna", "Lune"),
  lilas: L5("Lilás", "Lilac", "Lila", "Lilla", "Lilas"),
};

// As folhas (20/12, Lab "Folha escura": o Pe quis as três escuras, além do creme). Cada uma tem o
// papel (a cor média, e a textura do creme recolorida em volta dela), a tinta do texto e o quanto a
// fibra do papel aparece. A luz é a mesma conta: multiplica, então na folha escura a lâmpada não
// clareia o papel, ela acende a tinta clara, e fora dela a letra apaga com a página.
var FOLHAS = {
  creme: { paper: "#eee7d8", ink: "#2b2219", base: null, tex: 1 },
  preto: { paper: "#2c2825", ink: "#ede4d0", base: [44, 40, 37], tex: 0.32 },
  kraft: { paper: "#4c3c2c", ink: "#f5e9cf", base: [76, 60, 44], tex: 0.7 },
  noite: { paper: "#222a38", ink: "#ece7dc", base: [34, 42, 56], tex: 0.32 },
};
function folhaOf(s) { return FOLHAS[(s && s.folha) || "creme"] || FOLHAS.creme; }

// Cada posição da haste guarda os ajustes da luz dela (18/12, o Pe: "a configuração que serve pra uma
// posição não necessariamente funciona pra outra"). Esquerda e direita dividem os mesmos (é só espelhar)
// e ficam na chave de sempre; embaixo e em cima têm os seus, com um padrão próprio (o facho bem aberto,
// saindo da lâmpada pra cobrir as linhas de cima; em cima, a lâmpada fica parada no topo e o facho
// desce até o pé da página).
const SIDES = { esquerda: "", direita: "" };

Qenna.theme({
  settingsTitle: "Night Session",   // o nome do tema (20/12, o Pe: Night Session e Light Session; a letra pisca no painel de Temas)
  keySounds: false,
  still: true,        // a mesa é parada: o app não repinta ela a cada quadro
  quietFront: true,   // a frente só repinta quando a luz muda (tecla não repinta o editor inteiro)
  settings: [
    { id: "posicao", tab: TAB_LAMPADA, type: "chips", label: L5("Posição da haste", "Stand position", "Posición del soporte", "Posizione dell'asta", "Position de la tige"), default: "esquerda", options: [
      opt("esquerda", "Esquerda", "Left", "Izquierda", "Sinistra", "Gauche"),
      opt("direita", "Direita", "Right", "Derecha", "Destra", "Droite"),
      opt("embaixo", "Embaixo", "Below", "Abajo", "Sotto", "En bas"),
      opt("emcima", "Em cima", "Above", "Arriba", "Sopra", "En haut"),
    ] },
    // a luz anda de lado com o cursor de texto (19/12, ideia do Pe). Só existe com a haste deitada;
    // o número do lado diz o quanto: pouco = a lâmpada só se inclina pro cursor, tudo = vai até ele.
    { id: "segue", tab: TAB_LAMPADA, type: "toggle", label: L5("A luz segue o cursor de texto", "The light follows the text cursor", "La luz sigue el cursor de texto", "La luce segue il cursore di testo", "La lumière suit le curseur de texte"), default: false, showWhen: { posicao: ["emcima", "embaixo"] } },
    { id: "segueForca", tab: TAB_LAMPADA, type: "slider", label: L5("Quanto a luz anda atrás do cursor", "How far the light goes after the cursor", "Cuánto se mueve la luz tras el cursor", "Quanto si sposta la luce dietro il cursore", "Jusqu'où la lumière suit le curseur"), min: 10, max: 100, default: 60, suffix: "%", enabledBy: "segue" },
    { id: "cabeca", tab: TAB_LAMPADA, type: "chips", label: L5("Cabeça", "Head", "Cabeza", "Testa", "Tête"), default: "capsula", options: [
      opt("capsula", "Cápsula", "Capsule", "Cápsula", "Capsula", "Capsule"),
      opt("lua", "Meia-lua", "Half moon", "Media luna", "Mezzaluna", "Demi-lune"),
      opt("banqueiro", "Banqueiro", "Banker's", "Banquero", "Banchiere", "Banquier"),
      opt("arquiteto", "Arquiteto", "Architect", "Arquitecto", "Architetto", "Architecte"),
      opt("latao", "Latão", "Brass", "Latón", "Ottone", "Laiton"),
      opt("filamento", "Lâmpada exposta", "Bare bulb", "Bombilla al aire", "Lampadina nuda", "Ampoule nue"),
      opt("lampvela", "Lâmpada de vela", "Candle bulb", "Bombilla de vela", "Lampadina a candela", "Ampoule flamme"),
    ] },
    // os quatro temperos (25/12, Lab aprovado pelo Pe): acender, janela, relógio e ritmo
    { id: "ritual", tab: TAB_LAMPADA, type: "toggle", label: L5("Acende quando você abre o texto", "Lights up when you open your text", "Se enciende cuando abres el texto", "Si accende quando apri il testo", "S'allume quand vous ouvrez le texte"), default: true },
    { id: "estilo", tab: TAB_LAMPADA, type: "chips", label: L5("Jeito", "Style", "Tipo", "Tipo", "Style"), default: "presilha", options: [
      opt("presilha", "Leque macio", "Soft fan", "Abanico suave", "Ventaglio morbido", "Éventail doux"),
      opt("clipe", "Cone firme", "Firm cone", "Cono firme", "Cono deciso", "Cône net"),
      opt("lanterna", "Facho com anéis", "Ringed beam", "Haz con anillos", "Fascio ad anelli", "Faisceau à anneaux"),
      opt("abajur", "Abajur", "Lampshade", "Lámpara", "Abat-jour", "Abat-jour"),
      opt("vela", "Vela", "Candle", "Vela", "Candela", "Bougie"),
    ] },
    { id: "cor", tab: TAB_LAMPADA, type: "swatches", label: L5("Cor", "Color", "Color", "Colore", "Couleur"), custom: true, default: "dia",
      options: LUZ.LAMPS.map((l) => ({ id: l.id, color: LUZ.swatch(l), label: CORES[l.id] })) },
    // só a cor "Luz do dia" segue o relógio: quem escolhe outra cor fica com a que escolheu.
    // Vem desligada (26/12, o Pe: a luz branca "tá amarela demais"): de noite ela descia pra ~2900 K com a bolinha branca
    { id: "noite", tab: TAB_LAMPADA, type: "toggle", label: L5("A cor Luz do dia acompanha o relógio", "The Daylight color follows the clock", "El color Luz del día sigue el reloj", "Il colore Luce del giorno segue l'orologio", "La couleur Lumière du jour suit l'horloge"), default: false },
    { id: "intensidade", tab: TAB_LUZ, type: "slider", label: L5("Intensidade", "Intensity", "Intensidad", "Intensità", "Intensité"), min: 10, max: 300, default: 40, suffix: "%", per: "posicao", perKey: SIDES, perDefault: { embaixo: 45, emcima: 45 } },
    { id: "abertura", tab: TAB_LUZ, type: "slider", label: L5("Abertura", "Spread", "Apertura", "Apertura", "Ouverture"), min: 40, max: 170, default: 40, suffix: "°", per: "posicao", perKey: SIDES, perDefault: { embaixo: 170, emcima: 170 } },
    { id: "alcance", tab: TAB_LUZ, type: "slider", label: L5("Alcance", "Reach", "Alcance", "Portata", "Portée"), min: 40, max: 300, default: 209, suffix: "%", per: "posicao", perKey: SIDES, perDefault: { embaixo: 180, emcima: 180 } },
    { id: "altura", tab: TAB_LUZ, type: "slider", label: L5("Altura da luz", "Light height", "Altura de la luz", "Altezza della luce", "Hauteur de la lumière"), min: 5, max: 150, default: 79, div: 10, decimals: 1, suffix: " cm", per: "posicao", perKey: SIDES, perDefault: { embaixo: 45, emcima: 45 } },
    { id: "sombra", tab: TAB_LUZ, type: "slider", label: L5("Sombra", "Shadow", "Sombra", "Ombra", "Ombre"), min: 0, max: 100, default: 59, suffix: "%" },
    { id: "luzMouse", tab: TAB_LUZ, type: "slider", label: L5("Luz do mouse na barra de cima", "Mouse light on the top bar", "Luz del ratón en la barra superior", "Luce del mouse sulla barra superiore", "Lumière de la souris sur la barre du haut"), min: 50, max: 300, default: 100, suffix: "%" },
    { id: "adormece", tab: TAB_LUZ, type: "toggle", label: L5("A luz adormece quando você para de escrever", "The light dims when you stop writing", "La luz se apaga cuando dejas de escribir", "La luce si abbassa quando smetti di scrivere", "La lumière baisse quand vous arrêtez d'écrire"), default: false },
    { id: "ritmo", tab: TAB_LUZ, type: "toggle", label: L5("A luz sente o ritmo da escrita", "The light feels your writing rhythm", "La luz siente el ritmo de la escritura", "La luce sente il ritmo della scrittura", "La lumière sent le rythme de l'écriture"), default: true },
    { id: "ritmoForca", tab: TAB_LUZ, type: "slider", label: L5("Quanto ela reage", "How much it reacts", "Cuánto reacciona", "Quanto reagisce", "À quel point elle réagit"), min: 10, max: 200, default: 50, suffix: "%", enabledBy: "ritmo" },
    { id: "janela", tab: TAB_JANELA, type: "chips", label: L5("O que entra pela janela", "What comes through the window", "Lo que entra por la ventana", "Cosa entra dalla finestra", "Ce qui entre par la fenêtre"), default: "galho", options: [
      opt("nada", "Nada", "Nothing", "Nada", "Niente", "Rien"),
      opt("lua", "Só a luz", "Just the light", "Solo la luz", "Solo la luce", "Juste la lumière"),
      opt("persiana", "Persiana", "Blinds", "Persiana", "Veneziana", "Store"),
      opt("galho", "Galho", "Branch", "Rama", "Ramo", "Branche"),
      opt("chuva", "Chuva", "Rain", "Lluvia", "Pioggia", "Pluie"),
      opt("neve", "Neve", "Snow", "Nieve", "Neve", "Neige"),
      opt("cortina", "Cortina", "Curtain", "Cortina", "Tenda", "Rideau"),
      opt("cobogo", "Cobogó", "Breeze block", "Celosía", "Gelosia", "Claustra"),
      opt("vitral", "Vitral", "Stained glass", "Vitral", "Vetrata", "Vitrail"),
      opt("escotilha", "Escotilha", "Porthole", "Ojo de buey", "Oblò", "Hublot"),
      opt("farois", "Faróis", "Headlights", "Faros", "Fari", "Phares"),
      opt("neon", "Neon", "Neon", "Neón", "Neon", "Néon"),
    ] },
    { id: "janelaForca", tab: TAB_JANELA, type: "slider", label: L5("Força da janela", "Window strength", "Fuerza de la ventana", "Forza della finestra", "Force de la fenêtre"), min: 10, max: 200, default: 100, suffix: "%", showWhen: { janela: JANELAS } },
    { id: "janelaSuave", tab: TAB_JANELA, type: "slider", label: L5("Suavidade da sombra", "Shadow softness", "Suavidad de la sombra", "Morbidezza dell'ombra", "Douceur de l'ombre"), min: 0, max: 100, default: 35, suffix: "%", showWhen: { janela: JANELAS } },
    { id: "folha", tab: TAB_FOLHA, type: "chips", label: L5("Cor da folha", "Page color", "Color de la hoja", "Colore del foglio", "Couleur de la feuille"), default: "creme", options: [
      opt("creme", "Creme", "Cream", "Crema", "Crema", "Crème"),
      opt("preto", "Caderno preto", "Black notebook", "Cuaderno negro", "Quaderno nero", "Carnet noir"),
      opt("kraft", "Kraft escuro", "Dark kraft", "Kraft oscuro", "Kraft scuro", "Kraft foncé"),
      opt("noite", "Azul-noite", "Midnight blue", "Azul noche", "Blu notte", "Bleu nuit"),
    ] },
    { id: "linha", tab: TAB_FOLHA, type: "chips", label: L5("Onde se escreve", "Where you write", "Dónde se escribe", "Dove si scrive", "Où l'on écrit"), default: "cima", options: [
      opt("cima", "Começa em cima", "Starts at the top", "Empieza arriba", "Inizia in alto", "Commence en haut"),
      opt("baixo", "Fica embaixo", "Stays at the bottom", "Se queda abajo", "Resta in basso", "Reste en bas"),
      opt("maquina", "Máquina de escrever", "Typewriter", "Máquina de escribir", "Macchina da scrivere", "Machine à écrire"),
    ] },
  ],

  // A casca do app (17/12): na página inteira as barras viram tinta e os painéis ganham a
  // luz do lado; nos modos com mesa, vidro escuro com a cor da lâmpada no destaque.
  chrome(s) {
    s = s || {};
    return {
      // só a página inteira (20/12, o Pe tirou as outras folhas do Personalizar): a casca é sempre tinta
      look: "tinta",
      lamp: LUZ.swatch(s.noite === true && (s.cor || "dia") === "dia" ? { k: JANELA.kelvin(JANELA.clock()) } : LUZ.lamp(s.cor || "dia")),
      paper: folhaOf(s).paper,
      ink: folhaOf(s).ink,
      side: s.posicao || "esquerda",
      // a folha onde a luz não chega: o papel na penumbra do quarto (a mesma conta do fundo, pela Sombra).
      // As gavetas pintam ela de fundo, e a luz da página não passa por baixo delas.
      sheet: (() => {
        const sb = (s.sombra == null ? 59 : s.sombra) / 100, k = Math.pow(1 - sb, 1.4) * 0.9;
        const pp = folhaOf(s).paper, ch = [1, 3, 5].map((i) => parseInt(pp.substr(i, 2), 16));
        return "#" + [[ch[0], 0.7], [ch[1], 0.72], [ch[2], 0.82]].map(([c, r]) => Math.round(c * Math.min(1, r * k)).toString(16).padStart(2, "0")).join("");
      })(),
      cursorLight: (s.luzMouse == null ? 100 : s.luzMouse) / 100,
    };
  },

  create(app) {
    const paperImg = Qenna.image("tex/papel.jpg");
    // a textura de cada folha: a do creme, com o desvio de cada ponto em volta da cor média do
    // papel novo (a fibra continua a mesma; só a cor e o quanto ela aparece mudam). Uma vez por folha.
    const paperFor = {};
    let texMean = null;
    function folhaImg(id) {
      const f = FOLHAS[id] || FOLHAS.creme;
      if (!f.base || !paperImg) return paperImg;
      if (paperFor[id]) return paperFor[id];
      const w = paperImg.width, h = paperImg.height;
      if (!(w > 0 && h > 0)) return paperImg;
      const cv = Qenna.canvas(w, h), c = cv.getContext("2d");
      c.drawImage(paperImg, 0, 0, w, h);
      const d = c.getImageData(0, 0, w, h);
      if (!d) return paperImg;
      const a = d.data, n = w * h;
      if (!texMean) {
        let m0 = 0, m1 = 0, m2 = 0;
        for (let i = 0; i < n * 4; i += 4) { m0 += a[i]; m1 += a[i + 1]; m2 += a[i + 2]; }
        texMean = (m0 + m1 + m2) / (3 * n);
      }
      const b0 = f.base[0], b1 = f.base[1], b2 = f.base[2], t = f.tex / 3, m3 = texMean * 3;
      // uma linha por chamada, como no luz.js: o motor só compila de verdade o que é chamado várias vezes
      function row(j) {
        for (let o = j * w * 4, e = o + w * 4; o < e; o += 4) {
          const dev = (a[o] + a[o + 1] + a[o + 2] - m3) * t;
          a[o] = b0 + dev; a[o + 1] = b1 + dev; a[o + 2] = b2 + dev; a[o + 3] = 255;
        }
      }
      for (let j = 0; j < h; j++) row(j);
      c.putImageData(d, 0, 0);
      return (paperFor[id] = cv);
    }
    let deskCv = null, deskKey = "";
    const maps = {};        // os mapas prontos, pela chave inteira (a prévia e a miniatura do painel têm os delas)
    const mapOrder = [];
    let built = false, lastSettingAt = -1e9, needFine = false, deskSig = "";
    let blendCv = null;
    let wake = 1, lastKey = -1e9, lampY = null, lampDX = null, flick = 0, edgeCv = null;
    let lit = true, since = -1e9, litFrom = 0;       // a lâmpada: acesa ou apagada, e desde quando
    let heat = 0, heatStep = 0, heatAt = 0;                      // o ritmo da escrita (0 a 1), em degraus que não se veem
    let kelvinNow = 0, kelvinAt = -1e9;              // a cor pelo relógio
    let lightCv = null, lightKey = "", win = null, winAt = -1e9, winKey = "", winN = 0, winCost = 0;
    const windowOf = JANELA.maker();
    const HEAT = 24;
    let heatCv = null;

    const num = (v, d) => { const n = Number(v); return v === undefined || v === null || v === "" || !isFinite(n) ? d : n; };
    function look() {
      const s = app.settings || {};
      // ficha de personagem aberta (Página inteira): a lâmpada vira pra ela e a página acende inteira
      const ficha = !!app.characterSheet;
      return {
        posicao: s.posicao || "esquerda", cabeca: s.cabeca || "capsula", estilo: s.estilo || "presilha",
        cor: s.cor || "dia", pagina: "inteira", linha: s.linha || "cima", folha: FOLHAS[s.folha] ? s.folha : "creme",
        sombra: num(s.sombra, 59) / 100, forca: ficha ? 3 : num(s.intensidade, 40) / 100, abertura: ficha ? 170 : num(s.abertura, 40),
        altura: num(s.altura, 79) / 10, alcance: ficha ? 3 : num(s.alcance, 209) / 100, dorme: !ficha && s.adormece === true,
        segue: !ficha && s.segue === true && (s.posicao === "emcima" || s.posicao === "embaixo"),
        segueK: num(s.segueForca, 60) / 100,
        ritual: s.ritual !== false, noite: s.noite === true,
        ritmo: !ficha && s.ritmo !== false ? num(s.ritmoForca, 50) / 100 : 0,
        janela: ficha ? "nada" : s.janela || "galho", janelaForca: num(s.janelaForca, 100) / 100, janelaSuave: num(s.janelaSuave, 35) / 100,
        ficha: ficha,
      };
    }
    const live = () => !!(app.live && app.view && app.scale);

    const secs = () => Qenna.now() / 1000;
    // a lâmpada de agora: a cor escolhida, ou (na Luz do dia) a do relógio; hot = 0 a 1, o ritmo
    function bulb(st, hot) {
      const l = LUZ.lamp(st.cor);
      if (l.tint) return l;
      let k = l.k;
      if (st.noite && st.cor === "dia") k = live() && kelvinNow ? kelvinNow : JANELA.kelvin(JANELA.clock());
      if (hot) k = Math.round(k * (1 - 0.17 * Math.min(1.6, st.ritmo)) / 50) * 50;
      return k === l.k ? l : { id: "k" + k, k: k, fil: k < 3600 };
    }
    // o quanto a lâmpada está acesa (acender e apagar)
    function lampOn(st) {
      if (!live() || st.ficha) return 1;
      const t = secs() - since;
      if (!st.ritual) return lit ? 1 : 0;
      return lit ? Math.max(ACENDER.on(st.cabeca, t), litFrom * Math.exp(-Math.max(0, t) * 20)) : litFrom * ACENDER.off(st.cabeca, t);
    }
    function flip(on, wait) {
      litFrom = lampOn(look()); lit = on; since = secs() + (wait || 0);
      if (wait) litFrom = 0;
      Qenna.editor.repaint();
    }
    const windowMoves = (st) => live() && JANELA.move(st.janela);
    // o próximo quadro da janela: uns 15 por segundo; num PC lento, espaça sozinho
    const windowEvery = () => Math.max(JANELA.passo(look().janela, Qenna.now() / 1000), Math.min(400, winCost * 6));

    // A geometria: a folha de verdade (ou a da prévia) e o tamanho da letra, que é a régua de tudo.
    function geo(st) {
      const W = app.width, H = app.height, sh = app.sheet;
      if (!sh || !(sh.w > 0)) return null;
      const lv = live(), view = lv ? app.view : { x: 0, y: 0, w: W, h: H };
      const px = sh.x, pw = sh.w;
      const lh = lv && app.lineHeight > 0 ? app.lineHeight : pw / 26;
      const fs = Math.max(pw / 44, Math.min(pw / 22, lh / 1.15));
      const vb = view.y + view.h;
      // página inteira (ou começando em cima): o papel vai até o pé da tela e a haste corta de ponta a ponta
      const pb = (st.linha === "cima" && lv) || st.pagina === "inteira" ? vb + 4 : view.y + view.h * 0.86;
      // bloco: a mola fica bem no alto (meio escondida pela barra de cima), pra não tapar o título do capítulo
      const top = st.pagina === "bloco" ? view.y - fs * 0.8 : Math.min(sh.y, view.y) - 12;
      const margin = lv && app.margin > 0 ? app.margin : pw * 0.11;
      return { W: W, H: H, px: px, pw: pw, pb: pb, top: top, fs: fs, view: view, margin: margin, lv: lv };
    }
    // a linha que se escreve (a base das letras)
    function lineY(g, st) {
      if (st.linha === "maquina") return g.view.y + g.view.h * 0.5;
      if (st.linha === "baixo" || !g.lv) return Math.min(g.pb, g.view.y + g.view.h * 0.86) - g.fs * 3.3;
      return null;   // começa em cima: o editor anda sozinho
    }
    function caretBase(g, st) {
      if (g.lv && app.caret && app.caret.h > 0) return app.caret.y + app.caret.h * 0.78;
      const y = lineY(g, st);
      return y === null ? g.view.y + g.view.h * 0.3 : y;
    }
    // A haste é a barra de rolagem: a lâmpada anda entre o alto da tela (começo do texto)
    // e a linha de escrever (o fim). Na haste deitada não tem barra: rola na rodinha e fé.
    const vertical = (st) => st.posicao === "esquerda" || st.posicao === "direita";
    function trackTop(g) { return g.view.y + g.fs * 2; }
    function trackEnd(g, st) {
      const y = lineY(g, st);
      return y === null ? g.view.y + g.view.h - g.fs * 2 : y;
    }
    function caretVisible() {
      if (!live() || !app.caret || !app.text) return true;
      const c = app.caret, t = app.text;
      return c.y + c.h > t.y + 1 && c.y < t.y + t.h - 1;
    }
    let drag = null, press = null;
    function lampTarget(g, st) {
      let y = caretBase(g, st);
      if (vertical(st) && drag) y = drag.y;
      else if (vertical(st) && g.lv && !caretVisible() && app.scroll && app.scroll.max > 0) {
        const f = Math.max(0, Math.min(1, app.scroll.pos / app.scroll.max));
        y = trackTop(g) + f * (trackEnd(g, st) - trackTop(g));
      }
      // a lâmpada nunca sai da tela (fora dela, a luz não cobria a página e "dividia")
      return Math.max(g.view.y + g.fs * 1.5, Math.min(g.view.y + g.view.h - g.fs * 1.5, y));
    }
    // Luz que segue o cursor (haste deitada): o quanto a lâmpada sai do meio da folha. Ela anda
    // dentro da área de texto (não passa das margens); sem o cursor à vista, volta pro meio.
    function followSpan(g) { return Math.max(0, g.pw / 2 - g.margin * 0.6); }
    function followTarget(g, st) {
      if (!st.segue || !g.lv || !app.caret || !(app.caret.h > 0) || !caretVisible()) return 0;
      const span = followSpan(g), dx = app.caret.x - (g.px + g.pw / 2);
      return Math.max(-span, Math.min(span, dx)) * st.segueK;
    }
    function lamp(g, st, baseY) {
      const vert = st.posicao === "esquerda" || st.posicao === "direita";
      const dirH = st.posicao === "direita" ? -1 : 1;
      if (vert) {
        const rodX = st.posicao === "direita" ? MESA.rightEdge(g, st.pagina) + g.fs * 0.9 : MESA.leftEdge(g, st.pagina) - g.fs * 0.9;
        return { vert: true, dirH: dirH, down: false, rodX: rodX, x: rodX + dirH * g.fs * 0.9, y: baseY - g.fs * 0.35, rot: dirH * Math.PI / 2 };
      }
      if (st.posicao === "emcima") {
        // em cima (18/12, Pe: "a luz de cima é literalmente a luz de baixo espelhada"): a haste fica
        // parada logo abaixo do título do capítulo, a lâmpada pendurada nela, e a luz desce pela
        // página inteira. Não acompanha o cursor (antes a haste passava pelo meio do texto).
        const rodY = topRod(g);
        return { vert: false, dirH: 1, down: true, x: g.px + g.pw / 2 + (lampDX || 0), y: rodY + g.fs * 0.75, rot: Math.PI, rodY: rodY, top: rodY - g.fs * 0.55 };
      }
      // embaixo (19/12, o Pe: "faz ela ficar embaixo mesmo, no fim da página, iluminando de baixo"):
      // a haste fica parada no pé da área de texto (dali pra baixo o editor não escreve) e a
      // lâmpada sentada nela acende a página de baixo pra cima. Não anda mais com o cursor.
      const rodY = bottomRod(g);
      return { vert: false, dirH: 1, down: false, x: g.px + g.pw / 2 + (lampDX || 0), y: rodY - g.fs * 0.75, rot: 0, rodY: rodY };
    }
    // onde a haste de baixo se prende: logo abaixo do fim da área de texto
    function bottomRod(g) {
      const t = g.lv && app.text && app.text.h > 0 ? app.text.y + app.text.h : g.view.y + g.view.h * 0.9;
      return Math.min(g.view.y + g.view.h - g.fs * 0.6, t + g.fs * 0.55);
    }
    // onde a haste de cima se prende: logo abaixo do título do capítulo (o topo do editor)
    function topRod(g) {
      const e = g.lv && app.editor && app.editor.h > 0 ? app.editor.y : g.view.y + g.fs * 2.5;
      return Math.max(g.view.y + g.fs * 0.6, e + g.fs * 0.55);
    }

    // ---- o editor ----
    // A linha presa (máquina de escrever / fica embaixo), como o Modo máquina de escrever do app:
    // a rolagem ganha folga em cima e embaixo, a folha nunca encurta (o texto de baixo fica à
    // vista) e a roda do mouse rola livre; a próxima tecla traz a linha de volta (18/12).
    // App antigo, sem holdLine: o jeito de antes (a folha cortada na linha, solta ao rolar).
    const canHold = !!(Qenna.editor && Qenna.editor.holdLine);
    let held = false, lastPlace = -1e9;
    function placeLine(scroll) {
      if (!live() || app.pageMode) return;
      const st = look(), g = geo(st);
      if (!g) return;
      const y = lineY(g, st);
      lastPlace = Qenna.now();
      if (y === null) { Qenna.editor.release(); held = false; }
      else if (canHold) { Qenna.editor.holdLine(y, scroll); held = true; }
      else { Qenna.editor.lineAt(y, -1, scroll, false); held = true; }
    }
    function readMode() {
      if (canHold || !held || !live()) return;
      const now = Qenna.now();
      if (now - lastPlace < 350 || now - lastKey < 350) return;   // a rolagem foi nossa (ou da tecla)
      if (caretVisible()) return;                                   // escrevendo: a linha ainda está à vista
      Qenna.editor.release();
      held = false;
    }

    // ---- a luz ----
    function anchors(st) {
      const base = st.dorme ? [0.22, 1] : [1];
      if (st.estilo !== "vela") return base;
      const out = [];
      base.forEach((v) => { out.push(v * 0.89); out.push(v * 1.11); });
      return out;
    }
    function params(g, st, L) {
      let refX = 0, refY = g.fs * 3.15;
      if (L.vert) {
        refY = 0;
        refX = L.dirH > 0 ? g.px + g.margin + g.fs * 3 - L.x : L.x - (g.px + g.pw - g.margin - g.fs * 3);
      }
      // Seguindo o cursor, o mapa não pode depender de onde a lâmpada está (seria um mapa novo a
      // cada tecla): ele cobre a tela vista de qualquer ponto por onde ela anda, e o esmaecer das
      // bordas do editor sai do mapa e vai pra hora de desenhar (edged).
      const wide = st.segue && g.lv && !L.vert;
      const cx = g.px + g.pw / 2, span = wide ? followSpan(g) : 0;
      const ax = wide ? cx : L.x;
      const fade = st.pagina === "inteira" ? Math.min(220, g.view.w * 0.14) : 0;
      return {
        F: mapStep(g), W: g.W, H: g.H, lamp: bulb(st, 0), estilo: st.estilo, fs: g.fs, pw: g.pw,
        altura: st.altura, vert: L.vert, dirH: L.dirH, down: L.down, abertura: st.abertura, alcance: st.alcance,
        refX: refX, refY: refY, forca: st.forca, amb: 1 - st.sombra,
        // só a parte que a tela mostra (com um passo de folga)
        // (haste deitada: a lâmpada pode ficar um pouco abaixo do pé da tela, e sobrava uma tarja clara no topo)
        x0: g.view.x - ax - span - 8, x1: g.view.x + g.view.w - ax + span + 8, yr: g.view.h + (L.vert ? 0 : g.fs * 4) + 8,
        // na página inteira a luz some macia antes das bordas do lado do editor: fora delas o
        // fundo é só o quarto, e o restinho de luz que chegava até lá virava uma tarja
        fade: wide ? 0 : fade, edgeFade: wide ? fade : 0,
      };
    }
    // O passo do mapa: um ponto de luz a cada ~6 pixels da tela (a luz é macia, não precisa de mais).
    // Na prévia e na miniatura do painel, a tela é pequena e o mapa sai bem mais barato.
    function mapStep(g) {
      const pr = app.pixelRatio || 1;
      return Math.max(3.5, Math.min(40, 7 / pr, 2 * g.W / 160));
    }
    function remember(key, m) {
      maps[key] = m; mapOrder.push(key);
      while (mapOrder.length > 12) delete maps[mapOrder.shift()];
    }
    // um mapa por força; no máximo um feito por quadro (o vigia corta chamada longa).
    // Arrastando um slider: primeiro um rascunho (4x mais rápido), o mapa fino vem quando a mão para.
    function mapFor(p, k) {
      const base = [p.estilo, p.lamp.id, p.fs.toFixed(1), p.pw.toFixed(0), p.altura, p.vert, p.dirH, p.down, p.abertura, p.alcance, Math.round(p.refX), Math.round(p.refY), p.forca, p.amb.toFixed(2), Math.round(p.x0), Math.round(p.x1), Math.round(p.yr), Math.round(p.fade || 0)].join("|") + "|" + k.toFixed(3);
      const fine = base + "|" + p.F.toFixed(2), rough = base + "|r";
      if (maps[fine]) return maps[fine];
      const dragging = live() && Qenna.now() - lastSettingAt < 400;
      if (dragging && maps[rough]) { needFine = true; return maps[rough]; }
      if (built) return maps[rough] || null;
      built = true;
      if (dragging) {
        const q = {}; for (const key in p) q[key] = p[key];
        q.F = p.F * 2;
        const m = LUZ.build(q, k);
        remember(rough, m); needFine = true;
        Qenna.editor.wake(0.45);
        return m;
      }
      const m = LUZ.build(p, k);
      remember(fine, m);
      return m;
    }
    // a luz com o ritmo da escrita: a de sempre misturada com a quente (as duas ficam prontas)
    function lightHeat(p, st) {
      const cold = lightNow(p, st);
      if (!cold || !(st.ritmo > 0) || !(heatStep > 0) || !live()) return cold;
      const q = {}, r = Math.min(1.6, st.ritmo);
      for (const key in p) q[key] = p[key];
      q.lamp = bulb(st, 1); q.forca = p.forca * (1 + 0.6 * r); q.alcance = p.alcance * (1 + 0.14 * r);
      // a mistura da vela usa a mesma tela: guarda a fria antes de pedir a quente
      const w = cold.canvas.width, h = cold.canvas.height;
      if (!heatCv || heatCv.width !== w || heatCv.height !== h) heatCv = Qenna.canvas(w, h);
      const c = heatCv.getContext("2d");
      c.globalCompositeOperation = "source-over"; c.globalAlpha = 1; c.drawImage(cold.canvas, 0, 0);
      const hot = lightNow(q, st);
      if (!hot || hot.partial) return { canvas: heatCv, box: cold.box, col: cold.col, power: cold.power, room: cold.room, partial: true };
      const t = heatStep / HEAT, mix = (u, v) => u.map((x, i) => x + (v[i] - x) * t);
      c.globalAlpha = t; c.drawImage(hot.canvas, 0, 0, w, h); c.globalAlpha = 1;
      return { canvas: heatCv, box: cold.box, col: mix(cold.col, hot.col), power: cold.power, room: cold.room, partial: cold.partial };
    }
    // a luz de agora: entre os dois mapas mais perto, misturados (multiplicar uma mistura = misturar os multiplicados)
    function lightNow(p, st) {
      const an = anchors(st), kk = wake * (1 + flick);
      let a = an[0], b = an[an.length - 1];
      for (let i = 0; i + 1 < an.length; i++) if (kk >= an[i] && kk <= an[i + 1]) { a = an[i]; b = an[i + 1]; }
      if (kk <= an[0]) { a = b = an[0]; }
      if (kk >= an[an.length - 1]) { a = b = an[an.length - 1]; }
      const ma = mapFor(p, a), mb = a === b ? ma : mapFor(p, b);
      if (!ma && !mb) {
        const m = mapOrder.length ? maps[mapOrder[mapOrder.length - 1]] : null;
        if (m) { return { canvas: m.canvas, box: m, col: m.col, power: m.power, room: m.room, partial: true }; }
        return null;
      }
      if (!ma || !mb || a === b) { const m = ma || mb; return { canvas: m.canvas, box: m, col: m.col, power: m.power, room: m.room, partial: !ma || !mb }; }
      const t = Math.max(0, Math.min(1, (kk - a) / (b - a)));
      const w = ma.canvas.width, h = ma.canvas.height;
      if (!blendCv || blendCv.width !== w || blendCv.height !== h) blendCv = Qenna.canvas(w, h);
      const c = blendCv.getContext("2d");
      c.globalCompositeOperation = "source-over"; c.globalAlpha = 1;
      c.drawImage(ma.canvas, 0, 0);
      c.globalAlpha = t; c.drawImage(mb.canvas, 0, 0, w, h); c.globalAlpha = 1;
      const mix = (u, v) => u.map((x, i) => x + (v[i] - x) * t);
      return { canvas: blendCv, box: ma, col: mix(ma.col, mb.col), power: ma.power + (mb.power - ma.power) * t, room: ma.room };
    }
    // O esmaecer das bordas do editor, feito em cima do mapa já pronto (o mapa largo, da luz que
    // segue o cursor): fora da área do editor, só o quarto; nas bordas, a luz some macia até ele.
    function edged(lt, g, ox, fw) {
      if (!(fw > 0)) return lt.canvas;
      const src = lt.canvas, w = src.width, h = src.height, b = lt.box, sx = w / b.w;
      if (!edgeCv || edgeCv.width !== w || edgeCv.height !== h) edgeCv = Qenna.canvas(w, h);
      const c = edgeCv.getContext("2d");
      c.globalCompositeOperation = "source-over"; c.globalAlpha = 1;
      c.clearRect(0, 0, w, h);
      c.drawImage(src, 0, 0);
      const rm = lt.room.map((v) => Math.round(Math.min(1, v) * 255)).join(",");
      const at = (X) => (X - ox - b.x) * sx;   // x da tela → coluna do mapa
      const band = (a, z) => {                  // de a (só o quarto) até z (a luz inteira)
        const gr = c.createLinearGradient(at(a), 0, at(z), 0);
        for (let i = 0; i <= 6; i++) {
          const t = i / 6, k = 1 - t * t * (3 - 2 * t);
          gr.addColorStop(t, "rgba(" + rm + "," + k.toFixed(3) + ")");
        }
        c.fillStyle = gr;
        c.fillRect(Math.min(at(a), at(z)), 0, Math.abs(at(z) - at(a)), h);
      };
      const v0 = g.view.x, v1 = g.view.x + g.view.w;
      c.fillStyle = "rgb(" + rm + ")";
      if (at(v0) > 0) c.fillRect(0, 0, at(v0), h);
      if (at(v1) < w) c.fillRect(at(v1), 0, w - at(v1), h);
      band(v0, v0 + fw);
      band(v1, v1 - fw);
      return edgeCv;
    }
    function headColor(st) {
      const l = bulb(st, 0), k = Math.min(1, wake) * Math.min(1, lampOn(st));
      return l.tint ? l.tint : LUZ.kelvin(l.fil ? l.k * (0.62 + 0.38 * k) : l.k);
    }

    // ---- a mesa (assada) ----
    function bakeDesk(g, st, pr) {
      const key = [g.W.toFixed(1), g.H, pr.toFixed(2), g.px.toFixed(1), g.pw.toFixed(1), g.pb.toFixed(1), g.top.toFixed(1), g.fs.toFixed(2), st.pagina, st.posicao, st.linha, st.folha, g.lv, paperImg ? 1 : 0].join("|");
      if (key === deskKey && deskCv) return deskCv;
      deskKey = key;
      const cw = Math.max(1, Math.ceil(g.W * pr)), ch = Math.max(1, Math.ceil(g.H * pr));
      deskCv = Qenna.canvas(cw, ch);
      const c = deskCv.getContext("2d");
      c.scale(pr, pr);
      if (st.pagina === "inteira") {
        // o papel ocupa tudo; embaixo, a borda escura onde a luz se prende
        MESA.paper(c, folhaImg(st.folha), 0, 0, g.W, g.H, FOLHAS[st.folha].base ? FOLHAS[st.folha].paper : null);   // o papel ocupa tudo
      } else {
        MESA.desk(c, g.W, g.H);
        MESA.props(c, g, st.pagina, st.posicao === "direita");
        MESA.back(c, g, st.pagina, folhaImg(st.folha));
      }
      return deskCv;
    }
    // Em cima, a lâmpada fica no meio da haste, logo abaixo do título do capítulo: um pouco da luz
    // vaza pra cima e acende o cabeçalho, mais forte junto da lâmpada e sumindo na penumbra do
    // quarto (19/12, o Pe: "o doc header ficou mt escuro"). Antes, acima da haste só havia sombra.
    function leakUp(ctx, g, st, L, lt, r0, r1, pr) {
      // vai até a própria haste: ela cobre a emenda com o mapa de baixo (senão sobrava um degrau)
      const v = g.view, top = L.rodY;
      if (!(top > v.y + 1)) return;
      const room = lt.room, col = lt.col;
      const k = Math.min(1, 0.26 + 0.65 * st.forca) * lt.power;
      const at = (s) => "rgb(" + [0, 1, 2].map((i) => {
        const lit = Math.min(1, col[i] * 0.98);
        return Math.round(Math.max(0, Math.min(1, room[i] + (lit - room[i]) * k * s)) * 255);
      }).join(",") + ")";
      const ry = Math.max(g.fs * 3, (L.rodY - v.y) * 1.35), rx = Math.max(ry * 1.6, g.pw * 0.62);
      // só em cima da haste (da largura da página), e cada metade some até a ponta dela: na ponta,
      // o vazamento chega no quarto e emenda sem degrau com o mapa de fora
      const half = (a, b, rxh) => {
        if (!(b > a)) return;
        rxh = Math.max(g.fs, rxh);
        ctx.save();
        ctx.beginPath(); ctx.rect(a, v.y, b - a, top - v.y); ctx.clip();
        ctx.translate(L.x, L.rodY);
        ctx.scale(rxh / ry, 1);
        const gr = ctx.createRadialGradient(0, 0, 0, 0, 0, ry);
        gr.addColorStop(0, at(1));
        gr.addColorStop(0.3, at(0.8));
        gr.addColorStop(0.62, at(0.42));
        gr.addColorStop(0.85, at(0.13));
        gr.addColorStop(1, at(0));
        ctx.fillStyle = gr;
        ctx.fillRect((a - L.x) * ry / rxh - 2, v.y - L.rodY - 2, (b - a) * ry / rxh + 4, top - v.y + 4);
        ctx.restore();
      };
      // a costura das duas metades cai num pixel inteiro da tela (senão sobrava um risco claro)
      const a0 = Math.max(v.x, r0), a1 = Math.min(v.x + v.w, r1), cx = Math.round(Math.max(a0, Math.min(a1, L.x)) * pr) / pr;
      half(a0, cx, Math.min(rx, cx - a0));
      half(cx, a1, Math.min(rx, a1 - cx));
    }
    // a luz da lâmpada na área do editor (ctx: a página, multiplicando; ou a tela da soma)
    function lampLight(ctx, g, st, L, lt, p, fx, pr) {
      const v = g.view;
      if (!lt) { ctx.fillStyle = "rgb(60,60,68)"; ctx.fillRect(v.x, v.y, v.w, v.h); return; }
      const map = edged(lt, g, L.x + fx, p.edgeFade), b = lt.box;
      if (L.top == null) { ctx.drawImage(map, L.x + fx + b.x, L.y + b.y, b.w, b.h); return; }
      // em cima: o mapa só da haste pra baixo; acima dela, o que vaza da lâmpada (19/12)
      // A haste tem a largura da página (19/12): do lado de fora dela, acima da linha da haste,
      // continua o mapa (senão a emenda com o vazamento aparecia na ponta da haste).
      const r0 = MESA.leftEdge(g, st.pagina), r1 = MESA.rightEdge(g, st.pagina);
      ctx.save(); ctx.beginPath();
      ctx.rect(v.x, L.rodY, v.w, v.y + v.h - L.rodY);
      if (r0 > v.x) ctx.rect(v.x, v.y, r0 - v.x, L.rodY - v.y);
      if (r1 < v.x + v.w) ctx.rect(r1, v.y, v.x + v.w - r1, L.rodY - v.y);
      ctx.clip();
      ctx.drawImage(map, L.x + fx + b.x, L.y + b.y, b.w, b.h);
      ctx.restore();
      leakUp(ctx, g, st, L, lt, r0, r1, pr);
    }
    function scrollY() {
      return live() && app.caret ? app.caret.docY - (app.caret.y - (app.text ? app.text.y : 0)) : 0;
    }

    return {
      back(ctx) {
        const st = look(), g = geo(st);
        if (!g) return;
        const pr = app.pixelRatio || 1;
        ctx.drawImage(bakeDesk(g, st, pr), 0, 0, g.W, g.H);
        if (st.pagina === "bloco") {   // a mola também aparece fora da coluna (do lado da barra de cima)
          ctx.save();
          ctx.beginPath(); ctx.rect(0, 0, g.W, g.H); ctx.rect(g.view.x, g.view.y, g.view.w, g.view.h); ctx.clip("evenodd");
          MESA.blocoRings(ctx, g);
          ctx.restore();
        }
        if (!g.lv) return;
        // fora da coluna do editor a luz não chega: só a penumbra do quarto (a mesma conta do mapa,
        // direto da Sombra: o último mapa pronto podia ser de antes de ela mudar)
        const room = [0.7, 0.72, 0.82].map((v) => v * Math.pow(1 - st.sombra, 1.4) * 0.9);
        ctx.save();
        ctx.beginPath(); ctx.rect(0, 0, g.W, g.H); ctx.rect(g.view.x, g.view.y, g.view.w, g.view.h);
        ctx.clip("evenodd");
        ctx.globalCompositeOperation = "multiply";
        ctx.fillStyle = "rgb(" + room.map((v) => Math.round(Math.min(1, v) * 255)).join(",") + ")";
        ctx.fillRect(0, 0, g.W, g.H);
        ctx.restore();
      },

      front(ctx) {
        built = false;
        const st = look(), g = geo(st);
        if (!g) return;
        const v = g.view;
        ctx.save();
        ctx.beginPath(); ctx.rect(v.x, v.y, v.w, v.h); ctx.clip();
        MESA.front(ctx, g, st.pagina, scrollY());
        const target = lampTarget(g, st);
        if (lampY === null || !g.lv || drag) lampY = target;
        if (lampDX === null || !g.lv || !st.segue) lampDX = followTarget(g, st);
        const L = lamp(g, st, lampY);
        const p = params(g, st, L), lt = lightHeat(p, st), on = lampOn(st), t0 = Qenna.now();
        const fx = st.estilo === "vela" ? flick * g.fs * 3 : 0;
        // a janela: refeita no ritmo dela, não a cada repintura
        const wn = st.janela === "nada" ? null : { W: v.w, H: v.h, kind: st.janela, hour: Math.round(JANELA.clock() * 20) / 20,
          t: g.lv ? t0 / 1000 : JANELA.PARADA, forca: st.janelaForca, soft: st.janelaSuave, flip: st.posicao === "direita", dark: !!FOLHAS[st.folha].base };
        if (wn) {
          const wk = [v.w, v.h, wn.kind, wn.hour, wn.forca, wn.soft, wn.flip, wn.dark].join("|");
          if (wk !== winKey || !win || (windowMoves(st) && t0 - winAt >= windowEvery() - 8)) {
            win = windowOf(wn); winKey = wk; winAt = t0; winN++;
            winCost += (Qenna.now() - t0 - winCost) * 0.2;
          }
        }
        if (!wn && on >= 1) {
          ctx.globalCompositeOperation = "multiply";
          lampLight(ctx, g, st, L, lt, p, fx, app.pixelRatio || 1);
          ctx.globalCompositeOperation = "source-over";
        } else {
          // lâmpada e janela se somam numa tela à parte (metade dos pontos: a luz é macia), e só
          // a soma se multiplica na página
          const q = Math.max(0.25, (app.pixelRatio || 1) * 0.5), ox = Math.floor(v.x * q) / q, oy = Math.floor(v.y * q) / q;
          const cw = Math.ceil((v.x + v.w - ox) * q) + 1, ch = Math.ceil((v.y + v.h - oy) * q) + 1;
          const key = [cw, ch, ox, oy, L.x + fx, L.y, on.toFixed(3), heatStep, wake.toFixed(3), flick.toFixed(4), wn ? winN : 0, mapOrder.length ? mapOrder[mapOrder.length - 1] : "", p.lamp.id, st.sombra, lt && lt.partial].join("|");
          if (!lightCv || lightCv.width !== cw || lightCv.height !== ch) { lightCv = Qenna.canvas(cw, ch); lightKey = ""; }
          if (key !== lightKey || !g.lv) {
            lightKey = key;
            const c = lightCv.getContext("2d"), rm = lt ? lt.room.map((x) => Math.round(Math.min(1, x) * 255)).join(",") : "60,60,68";
            c.setTransform(q, 0, 0, q, -ox * q, -oy * q);
            c.globalCompositeOperation = "source-over"; c.globalAlpha = 1;
            c.fillStyle = "rgb(" + rm + ")"; c.fillRect(ox, oy, cw / q, ch / q);
            if (on > 0.004) lampLight(c, g, st, L, lt, p, fx, q);
            if (on < 1) { c.globalAlpha = 1 - on; c.fillStyle = "rgb(" + rm + ")"; c.fillRect(ox, oy, cw / q, ch / q); c.globalAlpha = 1; }
            if (wn) { c.globalCompositeOperation = "lighter"; c.drawImage(win, v.x, v.y, v.w, v.h); c.globalCompositeOperation = "source-over"; }
          }
          ctx.globalCompositeOperation = "multiply";
          ctx.drawImage(lightCv, ox, oy, cw / q, ch / q);
          ctx.globalCompositeOperation = "source-over";
        }
        if (L.vert) CORPO.drawRod(ctx, L.rodX, v.y - 10, g.pb + g.fs * 2.4, g.fs);
        // a haste deitada tem a largura da página, não da tela (19/12, o Pe: "tô achando ela mt longa")
        else CORPO.drawHRod(ctx, L.rodY, MESA.leftEdge(g, st.pagina), MESA.rightEdge(g, st.pagina), g.fs);
        const power = (0.08 + 0.92 * Math.pow(Math.min(1, wake), 1.6)) * Math.min(1, on);
        const glow = Math.min(1, power * (1 + flick * 3));
        // em cima: o que passa pra trás da haste some atrás do título (não cobre o nome do capítulo)
        if (L.top != null) { ctx.save(); ctx.beginPath(); ctx.rect(v.x, L.top, v.w, v.y + v.h - L.top); ctx.clip(); }
        CORPO.drawSource(ctx, st.cabeca, L.x + fx, L.y, L.rot, g.fs, headColor(st), glow, st.altura, app.pixelRatio || 1);
        if (L.top != null) ctx.restore();
        ctx.restore();
        if ((!lt || lt.partial) && g.lv) Qenna.editor.repaint();   // ainda falta mapa: o próximo quadro faz
        // a janela que se mexe pede o próximo quadro daqui: com a janela do app escondida nada é
        // pintado, ninguém pede, e ela para sozinha
        if (windowMoves(st)) Qenna.editor.wake(windowEvery() / 1000);
      },

      tick(dt) {
        const st = look();
        let more = false;
        // adormecer: parado há quase 3 s, a luz baixa devagar; uma tecla acorda rápido
        const idle = (Qenna.now() - lastKey) / 1000;
        const goal = st.dorme && idle > 2.8 ? 0.22 : 1;
        if (Math.abs(goal - wake) > 0.002) {
          wake += (goal - wake) * (1 - Math.exp(-dt * (goal < wake ? 0.9 : 9)));
          more = true;
        } else wake = goal;
        // a vela tremula: a força balança e a luz mexe um tiquinho de lado
        if (st.estilo === "vela") {
          const t = Qenna.now() / 1000;
          flick = 0.05 * Math.sin(t * 9.1) + 0.035 * Math.sin(t * 23.3 + 1) + 0.025 * Math.sin(t * 4.7 + 2);
          more = true;
        } else flick = 0;
        // acendendo ou apagando
        const fl = secs() - since;
        if (fl < ACENDER.LONGO) more = true;
        // o ritmo: a luz sobe com as teclas e, quando a mão para, desce devagar. Em degraus de 1/24:
        // cada um pede uma repintura só, em vez de repintar a folha sem parar
        // (o tempo é medido aqui: entre uma acordada e outra o relógio dos quadros fica parado)
        const nowS = secs(), cool = Math.min(1, nowS - heatAt); heatAt = nowS;
        if (heat > 0 && idle > 1.1) { heat *= Math.exp(-cool * 0.55); if (heat < 0.02) heat = 0; }
        const hs = st.ritmo > 0 ? Math.round(heat * HEAT) : 0;
        if (hs !== heatStep) { heatStep += hs > heatStep ? 1 : -1; Qenna.editor.repaint(); }
        if (live() && !windowMoves(st)) {   // quem acorda o próximo tick (a janela que se mexe já acorda)
          if (heat > 0 || heatStep > 0) Qenna.editor.wake(idle > 1.1 ? 0.12 : 1.15 - idle);
          else if (st.dorme && idle < 2.9) Qenna.editor.wake(2.95 - idle);
        }
        // o relógio: um degrau de cor por vez (cada um é um mapa novo), pra nunca dar salto
        if (st.noite && st.cor === "dia" && live()) {
          const want = JANELA.kelvin(JANELA.clock());
          if (!kelvinNow) kelvinNow = want;
          else if (want !== kelvinNow && Qenna.now() - kelvinAt > 1500) {
            kelvinNow += Math.max(-50, Math.min(50, want - kelvinNow)); kelvinAt = Qenna.now(); Qenna.editor.repaint();
          }
        }
        // a janela que se mexe
        if (windowMoves(st) && Qenna.now() - winAt >= windowEvery()) Qenna.editor.repaint();
        // a mão parou no slider: agora o mapa fino
        if (needFine && Qenna.now() - lastSettingAt >= 400) { needFine = false; Qenna.editor.repaint(); }
        // a luz sobe e desce com a linha, presa na haste
        const g = geo(st);
        if (g && lampY !== null) {
          const target = lampTarget(g, st);
          if (Math.abs(target - lampY) > 0.2) { lampY += (target - lampY) * (1 - Math.exp(-dt * 12)); more = true; }
          else lampY = target;
        }
        // e anda de lado atrás do cursor, deslizando (na quebra de linha volta varrendo, como o carro
        // da máquina de escrever); mais devagar que o sobe-e-desce, pra não sair aos trancos
        if (g && lampDX !== null && st.segue) {
          const tx = followTarget(g, st);
          if (Math.abs(tx - lampDX) > 0.4) { lampDX += (tx - lampDX) * (1 - Math.exp(-dt * 7)); more = true; }
          else lampDX = tx;
        }
        return more;
      },

      pointer(e) {
        const st = look();
        if (!live()) return false;
        const g = geo(st);
        if (!g) return false;
        // clicar na lâmpada apaga e acende (arrastar, na haste em pé, continua rolando o texto)
        if (e.type === "up" && press) { const p0 = press; press = null; if (!p0.moved) flip(!lit); if (!drag) return true; }
        if (e.type === "move" && press && Math.abs(e.x - press.x) + Math.abs(e.y - press.y) > g.fs * 0.35) press.moved = true;
        if (e.type === "down" || e.type === "dbl") {
          press = null;
          if (e.button === 0 && !st.ficha) {
            const L = lamp(g, st, lampY === null ? caretBase(g, st) : lampY);
            if (Math.abs(e.x - L.x) < g.fs * (L.vert ? 1.3 : 2) && Math.abs(e.y - L.y) < g.fs * (L.vert ? 2 : 1.3)) press = { x: e.x, y: e.y, moved: false };
          }
        }
        if (!vertical(st)) return !!press;
        if ((e.type === "down" || (e.type === "dbl" && press)) && e.button === 0) {
          const L = lamp(g, st, lampY === null ? caretBase(g, st) : lampY);
          const onHead = Math.abs(e.x - L.x) < g.fs * 2.4 && Math.abs(e.y - L.y) < g.fs * 2.4;
          const onRod = Math.abs(e.x - L.rodX) < g.fs * 0.7 && e.y > g.view.y && e.y < g.view.y + g.view.h;
          if (!onHead && !onRod) return false;
          // Pegar a lâmpada não rola nada: só o arrasto rola, a partir de onde o texto já está (19/12).
          // Antes o clique levava a rolagem pra altura do mouse na haste; com o cursor à vista a lâmpada
          // fica na linha de escrever (no fim da haste), então o clique mandava pro fim da rolagem, e no
          // capítulo pequeno esse fim é quase todo a folga da linha presa: o texto sumia lá pra cima.
          const base = lampY === null ? caretBase(g, st) : lampY;
          drag = { y: base, y0: e.y, base0: base, pos0: app.scroll ? app.scroll.pos : 0 };
          return true;
        } else if (!drag) return false;
        if (e.type === "up") { drag = null; Qenna.editor.repaint(); return true; }
        if (press && !press.moved) return true;   // a mão ainda não arrastou: pode ser só um clique
        const top = trackTop(g), end = trackEnd(g, st), dy = e.y - drag.y0;
        drag.y = Math.max(top, Math.min(end, drag.base0 + dy));   // a lâmpada anda com o mouse
        if (app.scroll && app.scroll.max > 0) {
          const pos = drag.pos0 + dy / Math.max(1, end - top) * app.scroll.max;
          Qenna.editor.scrollTo(Math.max(0, Math.min(app.scroll.max, pos)));
        }
        Qenna.editor.repaint();
        return true;
      },

      key(e) {
        lastKey = Qenna.now();
        if (look().ritmo > 0 && e.kind !== "other" && !e.repeat) heat = Math.min(1, heat + 0.03);
        if (look().linha !== "cima" && e.kind !== "other") placeLine(!canHold);   // com holdLine, o editor já puxa a linha
        if (look().dorme && live() && !windowMoves(look())) Qenna.editor.wake(2.9);   // o tick acorda a luz (e repinta só se ela mudar)
      },

      event(name) {
        if (name === "settings") {
          lastSettingAt = Qenna.now();
          // a mesa (papel, objetos, mola) só muda com página, posição e onde se escreve; a penumbra
          // em volta (que aparece atrás das barras) muda com a Sombra: sem repintar, as barras
          // ficavam com o tom antigo e só se acertavam aos pedaços, onde o mouse passava (18/12)
          const st = look(), sig = [st.pagina, st.posicao, st.linha, st.sombra].join("|");
          if (sig !== deskSig && live()) Qenna.editor.repaintDesk();
          deskSig = sig;
        }
        // abriu um texto: o quarto escuro um instante, e a lâmpada acende do jeito dela
        if ((name === "start" || name === "document") && live()) {
          if (name === "start") kelvinNow = 0;
          if (look().ritual) flip(true, name === "start" ? 0.7 : 0.35);
          else if (!lit) flip(true);
        }
        if (name === "characterSheet") { lastKey = Qenna.now(); if (live()) Qenna.editor.repaint(); }
        if (name === "start" || name === "settings" || name === "layout") {
          if (live()) Qenna.editor.scrollbar(false);   // a haste é a barra de rolagem
          placeLine(true);
          if (name !== "layout") { lampY = null; lampDX = null; }
          lastKey = Qenna.now();
          if (look().dorme && live() && !windowMoves(look())) Qenna.editor.wake(2.9);
          if (live()) Qenna.editor.repaint();
        } else if (name === "scroll") {
          readMode();
          if (look().pagina === "caderno") Qenna.editor.repaint();   // a mola anda junto com o papel
        }
      },
    };
  },
});
