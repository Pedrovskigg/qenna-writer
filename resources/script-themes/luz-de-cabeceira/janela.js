// Luz de cabeceira: a janela do quarto (25/12/2026, Lab "Temperos da Light Session").
// Ela nunca aparece: só a luz que entra por ela, deitada na folha. O resultado é uma tela
// pequena, preta onde não chega luz, que se SOMA à luz da lâmpada antes de multiplicar a página.

var JANELA = (function () {
  const cl = (v, a, b) => Math.max(a, Math.min(b, v));
  function tab(T, h) {
    let i = 0;
    while (i < T.length - 2 && h > T[i + 1][0]) i++;
    const a = T[i], b = T[i + 1], t = cl((h - a[0]) / (b[0] - a[0]), 0, 1);
    return Array.isArray(a[1]) ? a[1].map((v, k) => v + (b[1][k] - v) * t) : a[1] + (b[1] - a[1]) * t;
  }
  // as horas vão de 6 a 30 (30 = 6 da manhã): a madrugada é continuação da noite
  const KELVIN = [[6, 2600], [7.5, 4800], [9, 5600], [17, 5600], [19.5, 4700], [22, 3400], [24, 2850], [27, 2450], [29, 2350], [30, 2600]];
  const COR = [[6, [1, 0.76, 0.6]], [8, [1, 0.95, 0.86]], [15.5, [1, 0.95, 0.84]], [17, [1, 0.66, 0.34]], [18.4, [1, 0.4, 0.24]], [19.4, [0.5, 0.46, 0.86]],
    [20.6, [0.42, 0.57, 1]], [28, [0.42, 0.57, 1]], [29, [0.55, 0.6, 0.9]], [30, [1, 0.76, 0.6]]];
  const FORCA = [[6, 1.2], [8, 1.45], [15.5, 1.45], [17, 1.35], [18.4, 1], [19.4, 0.55], [21, 0.8], [28, 0.8], [29, 0.6], [30, 1.2]];
  function clock() {
    const d = new Date(), h = d.getHours() + d.getMinutes() / 60;
    return h < 6 ? h + 24 : h;
  }

  let seed = 11;
  const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  // dois galhos, cada um balançando por conta própria (coordenadas da janela: 0 a 1 nos dois lados)
  const GALHOS = [[1.1, -0.02, 2.6, 0.5], [1.1, 0.74, 3.4, 0.34]].map((b, i) => {
    const seg = [], leaf = [];
    const grow = (x, y, a, l, w, d) => {
      let X = x, Y = y;
      for (let k = 0; k < 5; k++) {
        a += (rnd() - 0.5) * 0.36;
        const nx = X + Math.cos(a) * l / 5, ny = Y + Math.sin(a) * l / 5;
        seg.push([X, Y, nx, ny, w * (1 - k * 0.13)]); X = nx; Y = ny;
        if (d < 2 && rnd() < 0.62) leaf.push([X, Y, a + (k % 2 ? 1 : -1) * (0.4 + rnd() * 0.7), 0.05 + rnd() * 0.04]);
        if (d && k > 0 && (d > 1 || k % 2)) grow(X, Y, a + (k % 2 ? 1 : -1) * (0.5 + rnd() * 0.35), l * (0.42 + rnd() * 0.18), w * 0.55, d - 1);
      }
    };
    grow(0, 0, b[2], b[3] * 1.5, 0.022, 2);
    return { x: b[0], y: b[1], seg: seg, leaf: leaf, p: i * 2.1, s: 0.7 + i * 0.17 };
  });
  // chuva: gotinhas paradas no vidro e fios finos de água correndo, cada um no seu passo
  const GOTAS = [], FIOS = [];
  for (let i = 0; i < 230; i++) GOTAS.push([rnd(), rnd(), 0.0022 + rnd() * rnd() * 0.0055]);
  for (let i = 0; i < 26; i++) FIOS.push({ x: (i + rnd()) / 26, v: 0.16 + rnd() * 0.34, o: rnd() * 20, w: 0.0022 + rnd() * 0.0026, a: rnd() * 6, l: 0.18 + rnd() * 0.4 });

  function vidros(c, kind, dark) {
    // na folha escura quem desenha a chuva é a sombra: vidro claro, água escura e mais grossa
    c.fillStyle = kind === "chuva" ? (dark ? "#f0f0f0" : "#d2d2d2") : "#ffffff";
    if (kind === "persiana") {
      for (let i = 0; i < 13; i++) c.fillRect(0, (i + 0.2) / 13, 1, 0.5 / 13);
      c.fillStyle = "#000000"; c.fillRect(0.2, 0, 0.012, 1); c.fillRect(0.79, 0, 0.012, 1);
    } else for (let i = 0; i < 2; i++) for (let j = 0; j < 3; j++) c.fillRect(i * 0.52, j * 0.345, 0.48, 0.31);
    if (kind === "chuva") {
      // a água entorta a luz: cada gota faz sombra, com um fiapo de claro na beirada de baixo
      for (const q of GOTAS) {
        const z = q[2] * (dark ? 1.7 : 1.15);
        c.fillStyle = dark ? "rgba(0,0,0,.95)" : "rgba(0,0,0,.45)"; c.beginPath(); c.ellipse(q[0], q[1], z * 1.25, z, 0, 0, 7); c.fill();
        c.fillStyle = "rgba(255,255,255,.9)"; c.beginPath(); c.ellipse(q[0], q[1] + z * 0.7, z * 0.75, z * 0.34, 0, 0, 7); c.fill();
      }
    }
  }
  function galhos(c, t) {
    c.lineCap = "round"; c.strokeStyle = "#0a0a0a"; c.fillStyle = "#0a0a0a";
    for (const b of GALHOS) {
      const gust = 0.6 + 0.4 * Math.sin(t * 0.23 + b.p);
      const a = (0.035 * Math.sin(t * b.s + b.p) + 0.014 * Math.sin(t * b.s * 2.7)) * gust * 1.6;
      c.save(); c.translate(b.x, b.y); c.rotate(a);
      for (const s of b.seg) { c.lineWidth = s[4]; c.beginPath(); c.moveTo(s[0], s[1]); c.lineTo(s[2], s[3]); c.stroke(); }
      c.beginPath();   // as folhas todas num caminho só
      for (const l of b.leaf) {
        const f = l[2] + 0.16 * Math.sin(t * 2.3 + l[0] * 30 + l[1] * 17) * gust, x = l[0] + Math.cos(f) * l[3] * 0.6, y = l[1] + Math.sin(f) * l[3] * 0.6;
        c.moveTo(x + Math.cos(f) * l[3] * 0.65, y + Math.sin(f) * l[3] * 0.65);
        c.ellipse(x, y, l[3] * 0.65, l[3] * 0.24, f, 0, Math.PI * 2);
      }
      c.fill("nonzero");
      c.restore();
    }
  }
  function fios(c, t, dark) {
    c.lineCap = "butt";
    const N = 5;
    for (const r of FIOS) {
      const f = t * r.v + r.o, y = (f + 0.09 * Math.sin(f * 9 + r.a)) % (1.15 + r.l);   // corre, segura e corre de novo
      const X = (q) => r.x + 0.006 * Math.sin(q * 11 + r.a) + 0.003 * Math.sin(q * 27 + r.a * 2);
      for (let n = 0; n < N; n++) {
        const a = y - r.l + n * r.l / N, b = a + r.l / N;
        if (b < 0 || a > 1) continue;
        const al = (dark ? 0.25 + 0.75 * (n + 1) / N : 0.1 + 0.6 * (n + 1) / N).toFixed(2), xa = X(a), xb = X(b);
        c.lineWidth = r.w * (dark ? 3.2 : 2); c.strokeStyle = "rgba(0,0,0," + al + ")";
        c.beginPath(); c.moveTo(xa, a); c.lineTo(xb, b); c.stroke();
        c.lineWidth = r.w * 1.1; c.strokeStyle = "rgba(255,255,255," + al + ")";
        c.beginPath(); c.moveTo(xa + r.w * 1.9, a); c.lineTo(xb + r.w * 1.9, b); c.stroke();
      }
    }
    c.fillStyle = "#000000";   // a água corre no vidro, não por cima da madeira
    c.fillRect(0.48, 0, 0.04, 1); c.fillRect(0, 0.31, 1, 0.035); c.fillRect(0, 0.655, 1, 0.035);
  }

  // Uma por instância do tema (a prévia do painel tem a dela). o = { W, H: tamanho da área do
  // editor, kind, hour, t: segundos, forca, soft: 0 a 1, flip: a haste está na direita, dark: folha escura }
  function maker() {
    let raw = null, base = null, out = null, tom = null, troca = null, baseKey = "", tomKey = "";
    // O desfoque: passadas que juntam quatro cópias da imagem, cada vez mais afastadas. Dá a mesma
    // maciez do filter "blur", que aqui custava uns 45 ms por quadro do galho.
    function macio(src, sigma, x, y, w, h) {
      if (sigma < 0.35) return src;
      let n = 1, sum = 1;
      while (sum < sigma * sigma && n < 8) { n++; sum += n * n; }
      const k = sigma / Math.sqrt(sum);
      if (!troca || troca[0].width !== src.width || troca[0].height !== src.height) troca = [Qenna.canvas(src.width, src.height), Qenna.canvas(src.width, src.height)];
      for (let i = 1; i <= n; i++) {
        const to = troca[i % 2], c = to.getContext("2d"), q = i * k;
        c.globalAlpha = 1; c.fillStyle = "#000000"; c.fillRect(x, y, w, h);
        [[-q, -q], [q, -q], [-q, q], [q, q]].forEach((v, j) => { c.globalAlpha = 1 / (j + 1); c.drawImage(src, x, y, w, h, x + v[0], y + v[1], w, h); });
        src = to;
      }
      return src;
    }
    return function (o) {
      const G = 2;   // com 5 e 7 dava pra ver os quadradinhos (26/12, o Pe)
      const w = Math.max(8, Math.ceil(o.W / G)), h = Math.max(8, Math.ceil(o.H / G));
      if (!raw || raw.width !== w || raw.height !== h) { raw = Qenna.canvas(w, h); base = Qenna.canvas(w, h); out = Qenna.canvas(w, h); tom = Qenna.canvas(w, h); baseKey = tomKey = ""; }
      const S = Math.sqrt(w * h), p = cl(o.hour >= 17 ? (o.hour - 17) / 13 : (17 - o.hour) / 11, 0, 1), m = o.flip ? -1 : 1;
      // a mancha deitada na folha: anda e entorta com a lua, que atravessa a noite
      const ux = 0.5 * S, uy = 0.1 * S, vx = (-0.42 + 0.38 * p) * S, vy = 0.66 * S, cx = (0.72 - 0.12 * p) * w, cy = 0.46 * h;
      const place = (c, cut) => {
        c.setTransform(m * ux, uy, m * vx, vy, (o.flip ? w - cx : cx) - m * (ux + vx) / 2, cy - (uy + vy) / 2);
        if (cut) { c.beginPath(); c.rect(0, 0, 1, 1); c.clip(); }   // o corte não é suavizado: só nos fios, que passam da borda
      };
      const key = [w, h, o.kind, p.toFixed(3), m, !!o.dark].join("|");
      if (key !== baseKey) {   // o que não se mexe (os vidros, as gotas paradas) fica pronto
        baseKey = key;
        const b = base.getContext("2d");
        b.setTransform(1, 0, 0, 1, 0, 0); b.fillStyle = "#000000"; b.fillRect(0, 0, w, h);
        b.save(); place(b); vidros(b, o.kind, o.dark); b.restore();
      }
      // daqui pra baixo só o retângulo em volta da mancha: o resto da folha é preto mesmo
      const blur = 0.016 * o.soft * S * (o.kind === "chuva" ? 0.2 : o.kind === "galho" ? 0.6 : 1), pad = Math.ceil(blur * 3) + 2;
      const hw = (ux + Math.abs(vx)) / 2 + pad, hh = (uy + vy) / 2 + pad, mx = o.flip ? w - cx : cx;
      const bx = Math.max(0, Math.floor(mx - hw)), by = Math.max(0, Math.floor(cy - hh));
      const bw = Math.min(w, Math.ceil(mx + hw)) - bx, bh = Math.min(h, Math.ceil(cy + hh)) - by;
      const cor = tab(COR, o.hour), f = (o.dark ? 1.15 : 0.42) * tab(FORCA, o.hour) * o.forca * (o.dark && o.kind === "chuva" ? 1.4 : 1);
      const tk = [key, bx, by, bw, bh, cor, f].join("|");
      if (tk !== tomKey) {   // a cor e as beiradas não mudam de um quadro pro outro: ficam prontas numa tela só
        tomKey = tk;
        const q = tom.getContext("2d");
        q.setTransform(1, 0, 0, 1, 0, 0); q.globalCompositeOperation = "source-over";
        q.fillStyle = "rgb(" + cor.map((v) => Math.round(cl(v * f, 0, 1) * 255)).join(",") + ")"; q.fillRect(bx, by, bw, bh);
        q.globalCompositeOperation = "multiply";
        const grad = (x0, y0, x1, y1, stops) => {
          const g = q.createLinearGradient(x0, y0, x1, y1);
          for (const s of stops) g.addColorStop(s[0], s[1]);
          q.fillStyle = g; q.fillRect(bx, by, bw, bh);
        };
        // perde força quanto mais longe da janela, e some macia antes das bordas do editor
        grad(o.flip ? 0 : w, 0, o.flip ? w : 0, h * 0.5, [[0, "#ffffff"], [1, "#777777"]]);
        grad(0, 0, w, 0, [[0, "#000000"], [0.05, "#808080"], [0.11, "#ffffff"], [0.89, "#ffffff"], [0.95, "#808080"], [1, "#000000"]]);
        grad(0, 0, 0, h, [[0, "#000000"], [0.05, "#ffffff"], [0.94, "#ffffff"], [1, "#000000"]]);
        const z = out.getContext("2d");
        z.setTransform(1, 0, 0, 1, 0, 0); z.globalCompositeOperation = "source-over"; z.fillStyle = "#000000"; z.fillRect(0, 0, w, h);
      }
      const c = raw.getContext("2d");
      c.setTransform(1, 0, 0, 1, 0, 0); c.globalCompositeOperation = "source-over"; c.drawImage(base, bx, by, bw, bh, bx, by, bw, bh);
      if (o.kind === "galho" || o.kind === "chuva") { c.save(); place(c, o.kind === "chuva"); if (o.kind === "galho") galhos(c, o.t); else fios(c, o.t, o.dark); c.restore(); }

      const d = out.getContext("2d");
      d.setTransform(1, 0, 0, 1, 0, 0); d.globalCompositeOperation = "source-over";
      d.fillStyle = "#000000"; d.fillRect(bx, by, bw, bh);
      d.drawImage(macio(raw, blur, bx, by, bw, bh), bx, by, bw, bh, bx, by, bw, bh);
      d.globalCompositeOperation = "multiply";
      d.drawImage(tom, bx, by, bw, bh, bx, by, bw, bh);
      d.globalCompositeOperation = "source-over";
      return out;
    };
  }
  return { maker: maker, clock: clock, kelvin: (h) => Math.round(tab(KELVIN, h) / 50) * 50 };
})();

// Como cada cabeça acende e apaga (0 = apagada, 1 = acesa; passa um pouquinho de 1 no estalo).
var ACENDER = (function () {
  const sm = (a, b, x) => { x = Math.max(0, Math.min(1, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
  const pulse = (t, a, b) => (t >= a && t < b ? 1 : 0);
  const ON = {
    capsula: (t) => t < 0.95 ? 0.5 * pulse(t, 0, 0.07) + 0.75 * pulse(t, 0.34, 0.42) + 0.35 * pulse(t, 0.55, 0.6) : 0.62 + 0.38 * sm(0.95, 2.4, t),
    lua: (t) => sm(0, 1.5, t),
    banqueiro: (t) => Math.min(1, t / 0.05),
    arquiteto: (t) => t < 0.12 ? 0 : t < 0.2 ? 0.8 : t < 0.26 ? 0.45 : 1,
    latao: (t) => t < 0.16 ? 0.9 * t / 0.16 : 0.9 + 0.1 * sm(0.16, 0.6, t),
    filamento: (t) => 0.18 * sm(0, 0.35, t) + 0.82 * sm(0.3, 1.7, t),
    lampvela: (t) => (0.3 * sm(0, 0.25, t) - 0.16 * sm(0.3, 0.6, t) + 0.86 * sm(0.7, 2.6, t)) * (1 + 0.12 * Math.sin(t * 17) * Math.exp(-t * 0.9)),
  };
  const OFF = { capsula: 0.05, lua: 0.35, banqueiro: 0.04, arquiteto: 0.06, latao: 0.12, filamento: 0.3, lampvela: 0.13 };
  return {
    LONGO: 3.2,   // depois disso, nada mais muda
    on: (id, t) => t < 0 ? 0 : t > 3 ? 1 : (ON[id] || ON.capsula)(t),
    off: (id, t) => Math.exp(-Math.max(0, t) / (OFF[id] || 0.05)),
  };
})();
