// Luz de cabeceira: as cabeças da luz e as hastes (porta do Lab, 16/12/2026).
// Cada cabeça é desenhada com a face olhando pra -y, centrada em (0, 0); quem
// chama gira pra posição da haste. fs = o tamanho da letra (a escala de tudo).

var CORPO = (function () {
  function drawHead(c, id, fs, lit, glow) {
    const white = (a) => "rgba(255,253,246," + Math.max(0, a) + ")";
    const strip = (x0, y0, w, h) => {   // a faixa acesa por onde a luz sai
      const g = c.createLinearGradient(x0, 0, x0 + w, 0);
      g.addColorStop(0, lit(0.25 * glow)); g.addColorStop(0.5, white(0.9 * glow + 0.1)); g.addColorStop(1, lit(0.25 * glow));
      c.fillStyle = g; c.beginPath(); c.roundRect(x0, y0, w, h, h / 2); c.fill();
    };
    const brass = (x0, w) => {
      const g = c.createLinearGradient(x0, 0, x0 + w, 0);
      g.addColorStop(0, "#4a3510"); g.addColorStop(0.3, "#c9a24f"); g.addColorStop(0.45, "#f6dc96"); g.addColorStop(0.7, "#a57b2f"); g.addColorStop(1, "#3d2c0c");
      return g;
    };
    if (id === "capsula") {
      // a cápsula: por dentro, uma janela com a lâmpada tubular acesa e as aletas do radiador atrás
      const w = fs * 3.4, h = fs * 0.95;
      c.fillStyle = "#121110"; c.fillRect(-fs * 0.5, h * 0.5, fs, fs * 0.6);
      const shell = c.createLinearGradient(0, 0, 0, h);
      shell.addColorStop(0, "#d8d6d2"); shell.addColorStop(0.45, "#8f8c88"); shell.addColorStop(1, "#3e3c3a");
      c.fillStyle = shell; c.beginPath(); c.roundRect(-w / 2, 0, w, h, h / 2); c.fill();
      const wx = w / 2 - fs * 0.42;
      c.fillStyle = "#16120e"; c.beginPath(); c.roundRect(-wx, fs * 0.1, wx * 2, fs * 0.42, fs * 0.16); c.fill();
      c.fillStyle = "rgba(255,255,255,.35)"; c.fillRect(-wx + fs * 0.12, fs * 0.52, wx * 2 - fs * 0.24, fs * 0.04);
      const tube = c.createLinearGradient(0, fs * 0.16, 0, fs * 0.46);
      tube.addColorStop(0, lit(0.3 * glow + 0.05)); tube.addColorStop(0.5, lit(0.8 * glow + 0.1)); tube.addColorStop(1, lit(0.25 * glow + 0.05));
      c.fillStyle = tube; c.beginPath(); c.roundRect(-wx + fs * 0.2, fs * 0.17, wx * 2 - fs * 0.4, fs * 0.28, fs * 0.14); c.fill();
      c.fillStyle = white(0.95 * glow + 0.05); c.fillRect(-wx + fs * 0.35, fs * 0.295, wx * 2 - fs * 0.7, fs * 0.05);   // a linha de luz
      c.fillStyle = "#8d8a85";
      [-1, 1].forEach((sg) => { c.beginPath(); c.roundRect(sg * (wx - fs * 0.2) - fs * 0.09, fs * 0.15, fs * 0.18, fs * 0.32, fs * 0.05); c.fill(); });
      for (let x = -wx + fs * 0.08; x <= wx - fs * 0.05; x += fs * 0.17) {   // as aletas do radiador
        c.fillStyle = "rgba(30,28,26,.55)"; c.fillRect(x, fs * 0.64, fs * 0.06, fs * 0.26);
        c.fillStyle = "rgba(255,255,255,.35)"; c.fillRect(x + fs * 0.06, fs * 0.64, fs * 0.03, fs * 0.26);
      }
      strip(-w / 2 + fs * 0.45, -fs * 0.04, w - fs * 0.9, fs * 0.13);
    } else if (id === "lua") {
      // meia-lua de porcelana: as pontas olham pra página e a luz sai da curva de dentro
      const c1 = fs * 0.7, r1 = fs * 1.6, c2 = -fs * 0.1, r2 = fs * 1.45;
      const yi = ((r1 * r1 - r2 * r2) / (c2 - c1) + c1 + c2) / 2, xi = Math.sqrt(r1 * r1 - (yi - c1) * (yi - c1));
      const a1 = Math.atan2(yi - c1, xi), a2 = Math.atan2(yi - c2, xi);
      c.beginPath(); c.arc(0, c1, r1, a1, Math.PI - a1, false); c.arc(0, c2, r2, Math.PI - a2, a2, true); c.closePath();
      const g = c.createLinearGradient(0, 0, 0, c1 + r1);
      g.addColorStop(0, "#fbf8f1"); g.addColorStop(0.55, "#d3cdc1"); g.addColorStop(1, "#7c776e");
      c.fillStyle = g; c.fill(); c.strokeStyle = "rgba(0,0,0,.22)"; c.lineWidth = fs * 0.05; c.stroke();
      c.lineCap = "round";
      c.strokeStyle = lit(0.75 * glow + 0.1); c.lineWidth = fs * 0.3;
      c.beginPath(); c.arc(0, c2, r2, Math.PI - a2 - 0.12, a2 + 0.12, true); c.stroke();
      c.strokeStyle = white(0.95 * glow + 0.05); c.lineWidth = fs * 0.1;
      c.beginPath(); c.arc(0, c2, r2 - fs * 0.02, Math.PI - a2 - 0.2, a2 + 0.2, true); c.stroke();
      c.lineCap = "butt";
      c.fillStyle = "rgba(90,80,70,.35)";
      [[0.5, 1.75, 0.13], [-0.55, 1.95, 0.09], [0.05, 2.05, 0.07]].forEach((q) => { c.beginPath(); c.arc(q[0] * fs, q[1] * fs, q[2] * fs, 0, Math.PI * 2); c.fill(); });
    } else if (id === "banqueiro") {
      // cúpula de vidro verde, aro e pontas douradas, a corrente pendurada
      const w = fs * 4.6, h = fs * 1.5;
      const g = c.createLinearGradient(0, 0, 0, h);
      g.addColorStop(0, "#2f8a61"); g.addColorStop(0.3, "#145a3e"); g.addColorStop(0.7, "#0b3a28"); g.addColorStop(1, "#05221a");
      c.fillStyle = g; c.beginPath(); c.roundRect(-w / 2, 0, w, h, fs * 0.35); c.fill();
      const sh = c.createLinearGradient(-w / 2, 0, w / 2, 0);
      sh.addColorStop(0, "rgba(255,255,255,0)"); sh.addColorStop(0.3, "rgba(255,255,255,.28)"); sh.addColorStop(0.7, "rgba(255,255,255,.18)"); sh.addColorStop(1, "rgba(255,255,255,0)");
      c.fillStyle = sh; c.fillRect(-w / 2 + fs * 0.3, h * 0.36, w - fs * 0.6, fs * 0.12);
      c.fillStyle = brass(-w / 2, w); c.fillRect(-w / 2, -fs * 0.04, w, fs * 0.16);
      [-1, 1].forEach((sg) => { c.fillStyle = brass(sg * w / 2 - fs * 0.2, fs * 0.4); c.beginPath(); c.ellipse(sg * w / 2, h / 2, fs * 0.2, h / 2 + fs * 0.04, 0, 0, Math.PI * 2); c.fill(); });
      c.fillStyle = "#d8b864";
      for (let i = 0; i < 6; i++) { c.beginPath(); c.arc(fs * (1.25 + i * 0.09), fs * (1.05 + i * 0.17), fs * 0.06, 0, Math.PI * 2); c.fill(); }
      c.beginPath(); c.arc(fs * 1.8, fs * 2.1, fs * 0.13, 0, Math.PI * 2); c.fill();
      strip(-w / 2 + fs * 0.25, -fs * 0.2, w - fs * 0.5, fs * 0.17);
    } else if (id === "arquiteto") {
      // cúpula cônica preta de luminária de arquiteto, com a junta e a mola
      const wf = fs * 3, wb = fs * 1.2, d = fs * 1.9;
      const g = c.createLinearGradient(0, 0, 0, d);
      g.addColorStop(0, "#3a3a3e"); g.addColorStop(0.4, "#202023"); g.addColorStop(1, "#0d0d0f");
      c.fillStyle = g; c.beginPath(); c.moveTo(-wf / 2, 0); c.lineTo(wf / 2, 0); c.lineTo(wb / 2, d); c.lineTo(-wb / 2, d); c.closePath(); c.fill();
      c.strokeStyle = "rgba(255,255,255,.16)"; c.lineWidth = fs * 0.05; c.beginPath(); c.moveTo(-wf / 2 + fs * 0.05, fs * 0.05); c.lineTo(-wb / 2 + fs * 0.05, d); c.stroke();
      c.fillStyle = "#4a4a4f"; c.fillRect(-wf / 2, -fs * 0.02, wf, fs * 0.12);
      c.strokeStyle = "#b9bcc2"; c.lineWidth = fs * 0.06; c.beginPath();
      for (let i = 0; i <= 8; i++) { const x = (i % 2 ? 0.16 : -0.16) * fs, y = d + fs * (0.15 + i * 0.12); if (i) c.lineTo(x, y); else c.moveTo(x, y); }
      c.stroke();
      const k = c.createRadialGradient(-fs * 0.12, d - fs * 0.1, 0, 0, d, fs * 0.42);
      k.addColorStop(0, "#6a6a70"); k.addColorStop(1, "#151517");
      c.fillStyle = k; c.beginPath(); c.arc(0, d, fs * 0.42, 0, Math.PI * 2); c.fill();
      c.strokeStyle = "#0a0a0b"; c.lineWidth = fs * 0.07; c.beginPath(); c.moveTo(-fs * 0.22, d); c.lineTo(fs * 0.22, d); c.stroke();
      strip(-wf / 2 + fs * 0.2, -fs * 0.18, wf - fs * 0.4, fs * 0.17);
    } else if (id === "latao") {
      // lanterninha de latão: aro largo, corpo serrilhado e a tampa
      c.fillStyle = brass(-fs * 0.72, fs * 1.44); c.beginPath(); c.roundRect(-fs * 0.72, fs * 0.45, fs * 1.44, fs * 2.25, fs * 0.2); c.fill();
      c.strokeStyle = "rgba(55,35,8,.5)"; c.lineWidth = fs * 0.05;
      for (let y = 1.75; y < 2.6; y += 0.12) { c.beginPath(); c.moveTo(-fs * 0.7, y * fs); c.lineTo(fs * 0.7, y * fs); c.stroke(); }
      c.fillStyle = "#2b2008"; c.beginPath(); c.roundRect(-fs * 0.6, fs * 2.64, fs * 1.2, fs * 0.28, fs * 0.08); c.fill();
      c.fillStyle = brass(-fs * 1.05, fs * 2.1); c.beginPath(); c.roundRect(-fs * 1.05, 0, fs * 2.1, fs * 0.6, fs * 0.12); c.fill();
      c.fillStyle = "rgba(0,0,0,.25)"; c.fillRect(-fs * 1.05, fs * 0.5, fs * 2.1, fs * 0.08);
      strip(-fs * 0.9, -fs * 0.1, fs * 1.8, fs * 0.2);
    } else if (id === "lampvela") {
      // lâmpada de vela (18/12): o bulbo em forma de chama com o filamento em pé, a rosquinha
      // de latão, a vela de cera marfim (com um pingo escorrido) e o pratinho de latão no pé
      const sl = c.createLinearGradient(-fs * 0.4, 0, fs * 0.4, 0);
      sl.addColorStop(0, "#9c9282"); sl.addColorStop(0.35, "#f4eee1"); sl.addColorStop(0.6, "#e6dccb"); sl.addColorStop(1, "#8a8070");
      c.fillStyle = sl; c.beginPath(); c.roundRect(-fs * 0.4, fs * 0.95, fs * 0.8, fs * 2.05, fs * 0.06); c.fill();
      c.fillStyle = "#efe7d6";   // o pingo de cera
      c.beginPath(); c.moveTo(-fs * 0.42, fs * 0.98); c.lineTo(-fs * 0.18, fs * 0.98); c.lineTo(-fs * 0.2, fs * 1.55);
      c.quadraticCurveTo(-fs * 0.26, fs * 1.78, -fs * 0.33, fs * 1.55); c.lineTo(-fs * 0.36, fs * 1.22); c.quadraticCurveTo(-fs * 0.42, fs * 1.12, -fs * 0.42, fs * 0.98); c.fill();
      c.fillStyle = "rgba(255,255,255,.45)"; c.fillRect(-fs * 0.12, fs * 1.05, fs * 0.06, fs * 1.85);
      c.fillStyle = brass(-fs * 0.78, fs * 1.56);   // o pratinho
      c.beginPath(); c.ellipse(0, fs * 3.0, fs * 0.78, fs * 0.17, 0, 0, Math.PI * 2); c.fill();
      c.fillStyle = "rgba(40,28,8,.45)"; c.fillRect(-fs * 0.4, fs * 2.92, fs * 0.8, fs * 0.05);
      c.fillStyle = brass(-fs * 0.29, fs * 0.58); c.beginPath(); c.roundRect(-fs * 0.29, fs * 0.45, fs * 0.58, fs * 0.58, fs * 0.06); c.fill();
      c.strokeStyle = "rgba(60,40,10,.55)"; c.lineWidth = fs * 0.045;
      for (let y = 0.55; y < 1.0; y += 0.11) { c.beginPath(); c.moveTo(-fs * 0.29, y * fs); c.lineTo(fs * 0.29, (y - 0.05) * fs); c.stroke(); }
      const bulb = () => {   // a chama de vidro: estreita no pescoço, barriga, a ponta torcida pra página
        c.beginPath(); c.moveTo(-fs * 0.25, fs * 0.48);
        c.bezierCurveTo(-fs * 0.3, fs * 0.25, -fs * 0.62, fs * 0.1, -fs * 0.6, -fs * 0.25);
        c.bezierCurveTo(-fs * 0.58, -fs * 0.7, -fs * 0.18, -fs * 0.95, fs * 0.04, -fs * 1.38);
        c.bezierCurveTo(fs * 0.08, -fs * 1.05, fs * 0.6, -fs * 0.72, fs * 0.6, -fs * 0.25);
        c.bezierCurveTo(fs * 0.62, fs * 0.1, fs * 0.3, fs * 0.25, fs * 0.25, fs * 0.48);
        c.closePath();
      };
      const gl = c.createRadialGradient(0, -fs * 0.25, 0, 0, -fs * 0.25, fs * 0.9);
      gl.addColorStop(0, lit(0.65 * glow + 0.1)); gl.addColorStop(0.6, lit(0.28 * glow + 0.05)); gl.addColorStop(1, "rgba(255,250,235,.14)");
      c.fillStyle = gl; bulb(); c.fill();
      c.strokeStyle = "rgba(255,255,255,.42)"; c.lineWidth = fs * 0.05; c.stroke();
      c.strokeStyle = "rgba(255,255,255,.55)"; c.lineWidth = fs * 0.07; c.lineCap = "round";
      c.beginPath(); c.moveTo(-fs * 0.42, -fs * 0.1); c.quadraticCurveTo(-fs * 0.42, -fs * 0.55, -fs * 0.18, -fs * 0.82); c.stroke();
      c.strokeStyle = "rgba(120,110,95,.7)"; c.lineWidth = fs * 0.035;   // os fiozinhos que seguram o filamento
      c.beginPath(); c.moveTo(-fs * 0.1, fs * 0.46); c.lineTo(-fs * 0.05, fs * 0.2); c.moveTo(fs * 0.1, fs * 0.46); c.lineTo(fs * 0.05, -fs * 0.72); c.stroke();
      const fil = () => { c.beginPath(); c.moveTo(-fs * 0.05, fs * 0.2); c.lineTo(fs * 0.05, -fs * 0.72); c.stroke(); };
      c.strokeStyle = lit(0.6 * glow); c.lineWidth = fs * 0.22; fil();
      c.strokeStyle = white(0.95 * glow + 0.05); c.lineWidth = fs * 0.07; fil();
      c.lineCap = "butt";
    } else {
      // lâmpada exposta: o bulbo de vidro com o filamento aceso, a gaiolinha e o bocal
      c.fillStyle = brass(-fs * 0.5, fs); c.beginPath(); c.roundRect(-fs * 0.5, fs * 0.7, fs, fs * 0.85, fs * 0.1); c.fill();
      c.strokeStyle = "rgba(60,40,10,.55)"; c.lineWidth = fs * 0.05;
      for (let y = 0.85; y < 1.5; y += 0.14) { c.beginPath(); c.moveTo(-fs * 0.5, y * fs); c.lineTo(fs * 0.5, y * fs); c.stroke(); }
      c.fillStyle = "#1b1712"; c.fillRect(-fs * 0.42, fs * 0.62, fs * 0.84, fs * 0.14);
      const b = c.createRadialGradient(0, 0, 0, 0, 0, fs * 0.88);
      b.addColorStop(0, lit(0.6 * glow + 0.1)); b.addColorStop(0.6, lit(0.25 * glow + 0.05)); b.addColorStop(1, "rgba(255,250,235,.12)");
      c.fillStyle = b; c.beginPath(); c.arc(0, 0, fs * 0.88, 0, Math.PI * 2); c.fill();
      c.strokeStyle = "rgba(255,255,255,.4)"; c.lineWidth = fs * 0.05; c.stroke();
      const fil = () => { c.beginPath(); c.moveTo(-fs * 0.42, fs * 0.15); for (let i = 1; i <= 6; i++) c.lineTo(-fs * 0.42 + i * fs * 0.14, i % 2 ? -fs * 0.18 : fs * 0.1); c.stroke(); };
      c.lineJoin = "round"; c.strokeStyle = lit(0.55 * glow); c.lineWidth = fs * 0.22; fil();
      c.strokeStyle = white(0.95 * glow + 0.05); c.lineWidth = fs * 0.06; fil();
      c.lineJoin = "miter";
      c.strokeStyle = "rgba(25,22,18,.85)"; c.lineWidth = fs * 0.06;
      c.beginPath(); c.arc(0, 0, fs * 0.98, Math.PI * 0.95, Math.PI * 2.05); c.stroke();
      [0.45, -0.45].forEach((rx) => { c.beginPath(); c.ellipse(0, 0, Math.abs(rx) * fs, fs * 0.98, 0, Math.PI, Math.PI * 2); c.stroke(); });
      c.beginPath(); c.moveTo(0, -fs * 0.98); c.lineTo(0, fs * 0.62); c.stroke();
    }
  }

  // a cabeça pronta, com a sombra dela, numa tela própria (refeita só quando muda)
  const cache = new Map();   // as cabeças prontas (no máximo 30; depois esvazia e recomeça)
  function head(id, fs, rot, col, glow, altura, pr) {
    glow = Math.round(glow * 20) / 20;   // a vela e o adormecer mudam o brilho aos pouquinhos: poucas cabeças guardadas
    const hk = Math.max(0, Math.min(1, (altura - 0.5) / 14.5)), big = 1 + 0.55 * hk, off = fs * (0.2 + 2.4 * hk);
    const L = fs * 12 * big, S = Math.max(8, Math.ceil(L * pr));
    const key = [id, fs.toFixed(2), rot.toFixed(3), col.map((v) => v.toFixed(2)).join(","), glow.toFixed(2), hk.toFixed(3), pr.toFixed(2)].join("|");
    const hit = cache.get(key);
    if (hit) return hit;
    if (cache.size >= 30) cache.clear();
    const lit = (a) => "rgba(" + col.map((v) => Math.round(v * 255)).join(",") + "," + Math.max(0, a) + ")";
    const body = Qenna.canvas(S, S), b = body.getContext("2d");
    b.translate(S / 2, S / 2); b.scale(pr * big, pr * big); b.rotate(rot);
    drawHead(b, id, fs, lit, glow);
    // a sombra: a mesma silhueta em preto, desfocada (quanto mais alta, mais longe e mais borrada)
    const shadow = Qenna.canvas(S, S), s = shadow.getContext("2d");
    s.filter = "blur(" + ((1 + 6 * hk) * pr).toFixed(1) + "px)";
    s.drawImage(body, 0, 0);
    s.filter = "none";
    s.globalCompositeOperation = "source-in";
    s.fillStyle = "rgba(0,0,0," + (0.55 - 0.15 * hk).toFixed(2) + ")";
    s.fillRect(0, 0, S, S);
    // devolve o que acabou de fazer, e não o que releu do cache
    const made = { body: body, shadow: shadow, L: L, off: off, big: big, col: col, glow: glow };
    cache.set(key, made);
    return made;
  }
  function drawSource(ctx, id, x, y, rot, fs, col, glow, altura, pr) {
    const h = head(id, fs, rot, col, glow, altura, pr);
    if (!h || !h.body || !h.shadow) return;   // um quadro sem a cabeça é melhor que o tema apagado
    ctx.drawImage(h.shadow, x - h.L / 2 + h.off * 0.55, y - h.L / 2 + h.off, h.L, h.L);
    ctx.drawImage(h.body, x - h.L / 2, y - h.L / 2, h.L, h.L);
    // o brilho em volta da boca
    ctx.save();
    ctx.globalCompositeOperation = "lighter";
    const r = fs * 3.4 * h.big * (id === "filamento" ? 1.35 : id === "lampvela" ? 1.25 : id === "banqueiro" ? 0.85 : 1);
    const rgb = col.map((v) => Math.round(v * 255)).join(",");
    const bl = ctx.createRadialGradient(x, y, 0, x, y, r);
    bl.addColorStop(0, "rgba(" + rgb + "," + (0.5 * glow) + ")"); bl.addColorStop(0.35, "rgba(" + rgb + "," + (0.12 * glow) + ")"); bl.addColorStop(1, "rgba(" + rgb + ",0)");
    ctx.fillStyle = bl; ctx.fillRect(x - r, y - r, r * 2, r * 2);
    ctx.restore();
  }

  // a haste em pé: o pé pesado embaixo e a vara de cima a baixo
  function drawRod(ctx, x, top, bottom, fs) {
    const by = bottom;
    ctx.fillStyle = "rgba(0,0,0,.5)"; ctx.beginPath(); ctx.arc(x + fs * 0.25, by + fs * 0.35, fs * 1.75, 0, Math.PI * 2); ctx.fill();
    const base = ctx.createRadialGradient(x - fs * 0.6, by - fs * 0.6, 0, x, by, fs * 1.7);
    base.addColorStop(0, "#5c5d62"); base.addColorStop(0.6, "#26262a"); base.addColorStop(1, "#0e0e10");
    ctx.fillStyle = base; ctx.beginPath(); ctx.arc(x, by, fs * 1.7, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "rgba(0,0,0,.45)"; ctx.fillRect(x - fs * 0.12 + fs * 0.2, top, fs * 0.24, by - top);
    const rod = ctx.createLinearGradient(x - fs * 0.14, 0, x + fs * 0.14, 0);
    rod.addColorStop(0, "#2a2b2f"); rod.addColorStop(0.35, "#c9ccd2"); rod.addColorStop(0.6, "#6a6c72"); rod.addColorStop(1, "#1a1b1e");
    ctx.fillStyle = rod; ctx.fillRect(x - fs * 0.14, top, fs * 0.28, by - top);
    ctx.fillStyle = "#18181a"; ctx.beginPath(); ctx.arc(x, by, fs * 0.32, 0, Math.PI * 2); ctx.fill();
  }
  // a haste deitada: atravessa de ponta a ponta, presa nas duas beiradas
  function drawHRod(ctx, y, x0, x1, fs) {
    const t = fs * 0.28;
    ctx.fillStyle = "rgba(0,0,0,.4)"; ctx.fillRect(x0, y - t / 2 + fs * 0.3, x1 - x0, t);
    const g = ctx.createLinearGradient(0, y - t / 2, 0, y + t / 2);
    g.addColorStop(0, "#2a2b2f"); g.addColorStop(0.35, "#c9ccd2"); g.addColorStop(0.6, "#6a6c72"); g.addColorStop(1, "#1a1b1e");
    ctx.fillStyle = g; ctx.fillRect(x0, y - t / 2, x1 - x0, t);
    [x0 + fs * 0.6, x1 - fs * 0.6].forEach((x) => {   // as duas braçadeiras
      ctx.fillStyle = "rgba(0,0,0,.45)"; ctx.beginPath(); ctx.roundRect(x - fs * 0.55 + fs * 0.15, y - fs * 0.5 + fs * 0.2, fs * 1.1, fs, fs * 0.2); ctx.fill();
      const c = ctx.createLinearGradient(0, y - fs * 0.5, 0, y + fs * 0.5);
      c.addColorStop(0, "#4a4b50"); c.addColorStop(0.5, "#1e1e21"); c.addColorStop(1, "#0e0e10");
      ctx.fillStyle = c; ctx.beginPath(); ctx.roundRect(x - fs * 0.55, y - fs * 0.5, fs * 1.1, fs, fs * 0.2); ctx.fill();
    });
  }

  return { drawSource: drawSource, drawRod: drawRod, drawHRod: drawHRod };
})();
