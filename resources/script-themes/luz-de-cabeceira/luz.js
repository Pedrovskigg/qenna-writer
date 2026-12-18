// Luz de cabeceira: a luz calculada ponto a ponto (porta do Lab, 16/12/2026).
// Cada ponto do papel recebe luz pela distância e pelo ângulo até a lâmpada; o
// resultado vira um mapa que se multiplica por cima da página (e do texto).
// O mapa é relativo à lâmpada: cobre [-W, W] x [-H, H] em volta dela e anda junto.

var LUZ = (function () {
  // cor da lâmpada pela temperatura (Tanner Helland), normalizada pelo canal mais forte
  function kelvin(T) {
    const t = T / 100;
    let r, g, b;
    r = t <= 66 ? 255 : 329.698727446 * Math.pow(t - 60, -0.1332047592);
    g = t <= 66 ? 99.4708025861 * Math.log(t) - 161.1195681661 : 288.1221695283 * Math.pow(t - 60, -0.0755148492);
    b = t >= 66 ? 255 : t <= 19 ? 0 : 138.5177312231 * Math.log(t - 10) - 305.0447927307;
    const c = [r, g, b].map((v) => Math.max(0, Math.min(255, v)) / 255);
    const m = Math.max(c[0], c[1], c[2]);
    return c.map((v) => v / m);
  }

  // 1 - e^(-x) numa tabela (x de 0 a 12): três exponenciais por ponto eram a parte mais cara do mapa
  const EXP_N = 4096, EXP_MAX = 12, EXP_K = EXP_N / EXP_MAX;
  const EXP = new Float32Array(EXP_N + 2);
  for (let i = 0; i <= EXP_N + 1; i++) EXP[i] = (1 - Math.exp(-i / EXP_K)) * 255;
  // um chuvisco fixo (some com as faixas do degradê); antes era um sorteio por ponto
  const NOISE = new Float32Array(4096);
  for (let i = 0, sd = 0x2545f491; i < 4096; i++) { sd = (Math.imul(sd, 1664525) + 1013904223) | 0; NOISE[i] = ((sd >>> 16) / 65536 - 0.5) * 1.6; }

  const LAMPS = [
    { id: "chama", k: 1600, fil: true },
    { id: "ambar", k: 1900, fil: true },
    { id: "antiga", k: 2700, fil: true },
    { id: "branca", k: 4000 },
    { id: "dia", k: 5600 },
    { id: "verde", tint: [0.6, 1, 0.55] },
    { id: "rubi", tint: [1, 0.24, 0.17] },
    { id: "lua", tint: [0.55, 0.7, 1] },
    { id: "lilas", tint: [0.86, 0.56, 1] },
  ];
  function lamp(v) {
    for (const l of LAMPS) if (l.id === v) return l;
    // cor livre: vira um vidro colorido dessa cor
    const s = String(v || "");
    if (/^#[0-9a-fA-F]{6}$/.test(s)) {
      const c = [1, 3, 5].map((i) => parseInt(s.substr(i, 2), 16) / 255);
      const m = Math.max(c[0], c[1], c[2], 0.01);
      return { id: s, tint: c.map((x) => x / m) };
    }
    return LAMPS[4];
  }
  function hex(c) { return "#" + c.map((v) => ("0" + Math.round(v * 255).toString(16)).slice(-2)).join(""); }
  function swatch(l) { return hex(l.tint ? l.tint : kelvin(l.k)); }

  // o mapa: p = parâmetros já resolvidos (ver main.js), k = quão acordada (0,22 a 1)
  function build(p, k) {
    const F = p.F, W = p.W, H = p.H;
    // O mapa cobre só o que a tela mostra: x de p.x0 a p.x1 e y de -p.yr a +p.yr, em volta da
    // lâmpada (ela sobe e desce, então y cobre a tela inteira pros dois lados). A luz é espelhada:
    // na haste em pé, cima = baixo (calcula metade das linhas); deitada, esquerda = direita.
    const vertMirror = p.vert;
    let x0 = p.x0, x1 = p.x1;
    if (!vertMirror) { const xr = Math.max(Math.abs(x0), Math.abs(x1)); x0 = -xr; x1 = xr; }
    const cj = Math.ceil(p.yr / F), mh = 2 * cj + 1;            // linha do meio = y 0
    const ci = Math.ceil(-x0 / F), mw = ci + Math.ceil(x1 / F) + 1;   // coluna ci = x 0
    const yr = cj * F, mapX0 = -ci * F;
    const lampC = p.lamp;
    const T = lampC.fil ? lampC.k * (0.62 + 0.38 * Math.min(1, k)) : lampC.k;   // filamento esfria a cor quando a força cai
    const col = lampC.tint ? lampC.tint : kelvin(T);
    const power = 0.08 + 0.92 * Math.pow(k, 1.6);
    const st = p.estilo, fs = p.fs;
    let z = p.pw * p.altura / 21;
    if (st === "lanterna") z *= 0.55; else if (st === "abajur") z *= 1.25;
    const omni = st === "abajur" || st === "vela";
    const vert = p.vert, dirH = p.dirH, down = p.down;
    const tilt = Math.atan2(z, vert ? p.pw * 0.35 : fs * 14), ay = -Math.cos(tilt), az = -Math.sin(tilt);
    let half = p.abertura / 2 * Math.PI / 180, inner = 0.48;
    if (st === "lanterna") { half *= 0.62; inner = 0.8; } else if (st === "presilha") inner = 0.15;
    const cosOut = Math.cos(half), cosIn = Math.cos(half * inner), span = cosIn - cosOut;
    const sc = p.alcance;
    const nearA = tilt + half * 0.75, pull = vert && nearA < Math.PI / 2 ? z / Math.tan(nearA) : 0;
    const lant = st === "lanterna", z2 = z * z, fz = fs;
    // a força medida num ponto de referência: o começo da linha (laterais) ou logo acima da lâmpada
    const nx = p.refX, ny = p.refY;
    const ref = z / Math.pow(nx * nx + ny * ny + z2, 1.5), I = 6 / ref * power * p.forca;
    const room = [0.7, 0.72, 0.82].map((v) => v * Math.pow(p.amb, 1.4) * 0.9);
    const c0 = col[0] * I, c1 = col[1] * I, c2 = col[2] * I;
    const r0 = room[0] * 255, r1 = room[1] * 255, r2 = room[2] * 255;
    const k0 = c0 * EXP_K, k1 = c1 * EXP_K, k2 = c2 * EXP_K;

    const cv = Qenna.canvas(mw, mh), c = cv.getContext("2d");
    const d = c.createImageData(mw, mh), px = d.data;
    // uma linha por chamada: o motor de JS só compila pra valer funções chamadas várias vezes
    // (um laço gigante numa chamada só roda interpretado, uns 5x mais lento)
    const iStart = vertMirror ? 0 : ci;
    // o quanto da luz passa em cada coluna (1 = tudo; perto das bordas do editor, na página inteira, some)
    const FADE = new Float32Array(mw);
    const vx0 = p.x0 + 8, vx1 = p.x1 - 8, fw = p.fade || 0;
    for (let i = 0; i < mw; i++) {
      if (fw <= 0) { FADE[i] = 1; continue; }
      const x = (i - ci) * F;
      let a = Math.min((vx1 - x) / fw, (x - vx0) / fw);
      a = a <= 0 ? 0 : a >= 1 ? 1 : a * a * (3 - 2 * a);
      FADE[i] = a;
    }
    function row(j) {
      const y0 = ((j - cj) * F) / sc;
      let o = (j * mw + iStart) * 4;
      for (let i = iStart; i < mw; i++) {
        let x = ((i - ci) * F) / sc, y = y0;
        // o corpo da presilha tapa o que vai pra trás: atrás da face não chega luz (só um respiro)
        const f = vert ? x * dirH : down ? y : -y;
        let bk = (f + fz * 0.3) / (fz * 1.5);
        bk = bk <= 0 ? 0.02 : bk >= 1 ? 1 : 0.02 + 0.98 * bk * bk * (3 - 2 * bk);
        if (vert) x += dirH * pull;   // a fonte recua pra fora da página: a mancha encosta na lâmpada
        const len2 = x * x + y * y + z2, len = Math.sqrt(len2), lamb = z / len;
        let e;
        if (omni) e = lamb / len2 * bk;
        else {
          if (vert) { const t = x * dirH; x = y; y = -t; }   // o mesmo cone, deitado: a frente é pro lado da página
          else if (down) { y = -y; }                        // de cabeça pra baixo: a frente é pra baixo
          const ca = (y * ay - z * az) / len;
          let sp = (ca - cosOut) / span;
          sp = sp <= 0 ? 0 : sp >= 1 ? 1 : sp * sp * (3 - 2 * sp);
          if (lant && sp > 0) {        // o centro quente e os anéis do refletor
            const ang = Math.acos(ca > 1 ? 1 : ca) / half;
            sp *= (0.7 + 1.1 * Math.exp(-ang * ang * 9)) * (1 + 0.16 * Math.cos(ang * 19) * (1 - ang));
          }
          e = lamb / len2 * (sp + 0.012) * bk;
        }
        const dz = NOISE[(i * 73 + j * 151) & 4095];
        e *= FADE[i];
        let q0 = e * k0, q1 = e * k1, q2 = e * k2;
        q0 = q0 >= EXP_N ? 255 : EXP[q0 | 0]; q1 = q1 >= EXP_N ? 255 : EXP[q1 | 0]; q2 = q2 >= EXP_N ? 255 : EXP[q2 | 0];
        const v0 = q0 + r0 + dz, v1 = q1 + r1 + dz, v2 = q2 + r2 + dz;
        px[o] = v0 > 255 ? 255 : v0; px[o + 1] = v1 > 255 ? 255 : v1; px[o + 2] = v2 > 255 ? 255 : v2; px[o + 3] = 255;
        o += 4;
      }
    }
    // espelha: deitada, as colunas da esquerda copiam as da direita
    function mirrorRow(j) {
      const b = j * mw * 4;
      for (let i = 0; i < ci; i++) {
        const a = b + i * 4, m = b + (2 * ci - i) * 4;
        px[a] = px[m]; px[a + 1] = px[m + 1]; px[a + 2] = px[m + 2]; px[a + 3] = 255;
      }
    }
    if (vertMirror) {
      for (let j = cj; j < mh; j++) row(j);
      for (let j = 0; j < cj; j++) px.copyWithin(j * mw * 4, (2 * cj - j) * mw * 4, (2 * cj - j + 1) * mw * 4);
    } else {
      for (let j = 0; j < mh; j++) { row(j); mirrorRow(j); }
    }
    c.putImageData(d, 0, 0);
    return { canvas: cv, col: col, power: power, room: room, x: mapX0, y: -yr, w: mw * F, h: mh * F };
  }

  return { kelvin: kelvin, lamp: lamp, swatch: swatch, build: build, LAMPS: LAMPS };
})();
