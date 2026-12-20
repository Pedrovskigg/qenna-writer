// Luz de cabeceira: o papel, a mesa e o que mora nela (porta do Lab, 16/12/2026).
// g = a geometria do momento: { px, pw, top, pb, fs, W, H } em unidades da cena.

var MESA = (function () {
  const N = 12, STEP = 1.25, EXT = N * STEP;   // a pilha de folhas que aparece nas bordas

  // o papel em ladrilho (a textura do Lab assada em tex/papel.jpg, 768 px = 384 unidades)
  function paper(ctx, img, x, y, w, h, fill) {
    if (!img) { ctx.fillStyle = fill || "#eee7d8"; ctx.fillRect(x, y, w, h); return; }
    const T = 384;
    ctx.save();
    ctx.beginPath(); ctx.rect(x, y, w, h); ctx.clip();
    // fundo na cor média do papel + ladrilhos sobrepostos em 2 px: com a tela em escala
    // fracionária, a borda de cada ladrilho saía meio transparente e virava uma linha escura
    ctx.fillStyle = fill || "#e9e2d2"; ctx.fillRect(x, y, w, h);
    for (let ty = Math.floor(y / T) * T; ty < y + h; ty += T)
      for (let tx = Math.floor(x / T) * T; tx < x + w; tx += T) ctx.drawImage(img, tx, ty, T + 2, T + 2);
    ctx.restore();
  }

  // mesa: nogueira escura com veios
  function desk(c, W, H) {
    const g = c.createLinearGradient(0, 0, W, H); g.addColorStop(0, "#5a3d29"); g.addColorStop(1, "#3e2819");
    c.fillStyle = g; c.fillRect(0, 0, W, H);
    let seed = 3;
    const rnd = () => { seed = (seed * 16807) % 2147483647; return seed / 2147483647; };
    for (let i = 0; i < 140; i++) {
      const y = rnd() * H, amp = 2 + rnd() * 8;
      c.strokeStyle = "rgba(" + (rnd() < 0.5 ? "20,10,4" : "120,80,50") + "," + (0.08 + rnd() * 0.14) + ")";
      c.lineWidth = 0.5 + rnd() * 2;
      c.beginPath(); c.moveTo(0, y); c.bezierCurveTo(W * 0.3, y + amp, W * 0.65, y - amp, W, y + amp * 0.5); c.stroke();
    }
  }

  function leftEdge(g, pagina) {
    return pagina === "aberto" ? g.px - g.pw * 0.42 - g.fs * 1.2 : pagina === "caderno" ? g.px - g.fs * 1.1 : g.px;
  }
  function rightEdge(g, pagina) {
    return pagina === "aberto" ? g.px + g.pw + EXT + 2 + g.fs * 0.42 : (pagina === "solta" || pagina === "inteira") ? g.px + g.pw : g.px + g.pw + EXT + 3;
  }

  // os objetos da mesa: livros, caneca no porta-copo, clipes, caneta, óculos e a bolinha de papel
  function props(c, g, pagina, direita) {
    const px = g.px, pw = g.pw, pb = g.pb, fs = g.fs, H = g.H, le = leftEdge(g, pagina);
    const rs = direita ? fs * 2.8 : 0, re = px + pw + fs * 1.4 + rs;   // com a haste na direita, os objetos de lá chegam pro lado
    let seed = 7;
    const rnd = () => { seed = (seed * 16807) % 2147483647; return seed / 2147483647; };

    // livros empilhados lá em cima, à esquerda
    const bx = Math.max(fs * 6, le - fs * 9);
    [[bx, g.top + fs * 1.5, 0.14, "#5b1f1f", fs * 9.5, fs * 13], [bx + fs * 0.6, g.top + fs * 2.2, -0.05, "#1f2f4a", fs * 8.6, fs * 12]].forEach((b) => {
      const x = b[0], y = b[1], r = b[2], col = b[3], w = b[4], h = b[5];
      c.save(); c.translate(x, y); c.rotate(r);
      c.fillStyle = "rgba(0,0,0,.45)"; c.fillRect(-w / 2 + fs * 0.3, -h / 2 + fs * 0.45, w, h);
      c.fillStyle = "#e4dccb"; c.fillRect(-w / 2 + fs * 0.4, -h / 2 + fs * 0.3, w - fs * 0.4, h - fs * 0.6);
      c.strokeStyle = "rgba(120,100,80,.35)"; c.lineWidth = fs * 0.05;
      for (let i = 1; i < 6; i++) { c.beginPath(); c.moveTo(w / 2 - fs * 0.05 * i, -h / 2 + fs * 0.4); c.lineTo(w / 2 - fs * 0.05 * i, h / 2 - fs * 0.4); c.stroke(); }
      c.fillStyle = col; c.beginPath(); c.roundRect(-w / 2, -h / 2, w - fs * 0.35, h, fs * 0.2); c.fill();
      c.fillStyle = "rgba(255,255,255,.08)"; c.fillRect(-w / 2 + fs * 0.6, -h / 2, fs * 0.25, h);
      c.fillStyle = "rgba(214,180,110,.55)"; c.fillRect(-w / 2 + fs * 2, -h / 2 + fs * 2, w * 0.45, fs * 0.18);
      c.restore();
    });

    // a caneca no porta-copo de cortiça
    const mr = fs * 2.6, mx = Math.min(px - fs * 6.5, le - mr - fs * 2), my = pb - fs * 25;
    c.fillStyle = "rgba(0,0,0,.45)"; c.beginPath(); c.arc(mx + fs * 0.2, my + fs * 0.35, mr + fs * 0.8, 0, Math.PI * 2); c.fill();
    c.fillStyle = "#8a6a45"; c.beginPath(); c.arc(mx, my, mr + fs * 0.8, 0, Math.PI * 2); c.fill();
    c.fillStyle = "rgba(60,40,20,.35)";
    for (let i = 0; i < 70; i++) { const a = rnd() * 6.28, d = rnd() * (mr + fs * 0.7); c.fillRect(mx + Math.cos(a) * d, my + Math.sin(a) * d, fs * 0.08, fs * 0.08); }
    c.fillStyle = "rgba(0,0,0,.5)"; c.beginPath(); c.arc(mx + fs * 0.3, my + fs * 0.4, mr + fs * 0.12, 0, Math.PI * 2); c.fill();
    c.strokeStyle = "#d9d2c4"; c.lineWidth = fs * 0.55; c.beginPath(); c.arc(mx - mr - fs * 0.6, my + fs * 0.2, fs * 0.9, Math.PI * 0.5, Math.PI * 1.5); c.stroke();
    const rim = c.createRadialGradient(mx - mr * 0.3, my + mr * 0.4, 0, mx, my, mr);
    rim.addColorStop(0, "#f2ede2"); rim.addColorStop(1, "#bdb4a3");
    c.fillStyle = rim; c.beginPath(); c.arc(mx, my, mr, 0, Math.PI * 2); c.fill();
    const cafe = c.createRadialGradient(mx + mr * 0.2, my + mr * 0.25, 0, mx, my, mr * 0.8);
    cafe.addColorStop(0, "#4a2a16"); cafe.addColorStop(1, "#1e0f07");
    c.fillStyle = cafe; c.beginPath(); c.arc(mx, my, mr * 0.8, 0, Math.PI * 2); c.fill();
    c.strokeStyle = "rgba(255,240,220,.35)"; c.lineWidth = fs * 0.07; c.beginPath(); c.arc(mx, my, mr * 0.8, Math.PI * 0.15, Math.PI * 0.75); c.stroke();

    // clipes soltos, perto da borda de baixo
    [[le - fs * 3.2, pb - fs * 5, 0.5], [le - fs * 4.6, pb - fs * 3.6, -0.3]].forEach((q) => {
      c.save(); c.translate(q[0], q[1]); c.rotate(q[2]);
      const clip = () => {
        c.beginPath(); c.moveTo(fs * 0.9, -fs * 0.3); c.lineTo(-fs * 0.7, -fs * 0.3); c.arc(-fs * 0.7, 0, fs * 0.3, -Math.PI / 2, Math.PI / 2, true);
        c.lineTo(fs * 0.7, fs * 0.3); c.arc(fs * 0.7, fs * 0.05, fs * 0.25, Math.PI / 2, -Math.PI / 2, true);
        c.lineTo(-fs * 0.45, -fs * 0.2); c.arc(-fs * 0.45, 0, fs * 0.17, -Math.PI / 2, Math.PI / 2, true); c.lineTo(fs * 0.4, fs * 0.17); c.stroke();
      };
      c.lineWidth = fs * 0.08; c.strokeStyle = "rgba(0,0,0,.5)"; c.save(); c.translate(fs * 0.1, fs * 0.15); clip(); c.restore();
      c.strokeStyle = "#b8bcc2"; clip();
      c.restore();
    });

    // a caneta: laca escura, anel e pena dourados, deitada à direita
    c.save(); c.translate(px + pw + fs * 4.2 + rs, pb - fs * 17); c.rotate(0.38);
    const L = fs * 11, R = fs * 0.36;
    c.fillStyle = "rgba(0,0,0,.45)"; c.beginPath(); c.roundRect(-R + fs * 0.2, -L / 2 + fs * 0.35, R * 2, L, R); c.fill();
    const body = c.createLinearGradient(-R, 0, R, 0);
    body.addColorStop(0, "#0d1512"); body.addColorStop(0.35, "#2c4a3f"); body.addColorStop(0.5, "#8fb3a4"); body.addColorStop(0.62, "#1d332b"); body.addColorStop(1, "#070b09");
    c.fillStyle = body; c.beginPath(); c.roundRect(-R, -L / 2, R * 2, L * 0.82, R); c.fill();
    const gold = c.createLinearGradient(-R, 0, R, 0);
    gold.addColorStop(0, "#5a4214"); gold.addColorStop(0.45, "#f2d48a"); gold.addColorStop(1, "#4a3510");
    c.fillStyle = gold; c.fillRect(-R, -L / 2 + L * 0.22, R * 2, fs * 0.28); c.fillRect(-R * 0.18, -L / 2 + fs * 0.4, R * 0.36, L * 0.3);
    c.beginPath(); c.moveTo(-R * 0.7, L * 0.32); c.lineTo(R * 0.7, L * 0.32); c.lineTo(0, L / 2); c.closePath(); c.fill();
    c.restore();

    // óculos de leitura dobrados, à direita embaixo
    c.save(); c.translate(re + fs * 4.5, pb - fs * 5.5); c.rotate(-0.18);
    const lr = fs * 1.35, gap = fs * 1.6;
    const frame = (ox, oy) => {
      c.beginPath(); c.arc(-gap + ox, oy, lr, 0, Math.PI * 2); c.moveTo(gap + lr + ox, oy); c.arc(gap + ox, oy, lr, 0, Math.PI * 2);
      c.moveTo(-gap + lr * 0.85 + ox, oy - lr * 0.45); c.quadraticCurveTo(ox, oy - lr * 0.95, gap - lr * 0.85 + ox, oy - lr * 0.45);
      c.moveTo(-gap - lr + ox, oy - fs * 0.2); c.lineTo(gap + lr * 0.4 + ox, oy - fs * 0.45);
      c.moveTo(gap + lr + ox, oy - fs * 0.2); c.lineTo(-gap - lr * 0.4 + ox, oy - fs * 0.5);
      c.stroke();
    };
    c.lineWidth = fs * 0.12; c.strokeStyle = "rgba(0,0,0,.45)"; frame(fs * 0.2, fs * 0.35);
    c.fillStyle = "rgba(200,220,255,.07)"; c.beginPath(); c.arc(-gap, 0, lr, 0, Math.PI * 2); c.moveTo(gap + lr, 0); c.arc(gap, 0, lr, 0, Math.PI * 2); c.fill();
    c.strokeStyle = "#c6a061"; frame(0, 0);
    c.strokeStyle = "rgba(255,255,255,.45)"; c.lineWidth = fs * 0.07;
    c.beginPath(); c.arc(-gap, 0, lr * 0.7, Math.PI * 1.1, Math.PI * 1.45); c.stroke();
    c.beginPath(); c.arc(gap, 0, lr * 0.7, Math.PI * 1.1, Math.PI * 1.45); c.stroke();
    c.restore();

    // uma bolinha de papel amassado lá em cima, à direita
    const cx = re + fs * 7, cy = g.top + H * 0.2, cr = fs * 2;
    const pts = [];
    for (let i = 0; i < 11; i++) { const a = i / 11 * Math.PI * 2, d = cr * (0.78 + rnd() * 0.3); pts.push([cx + Math.cos(a) * d, cy + Math.sin(a) * d]); }
    c.fillStyle = "rgba(0,0,0,.45)"; c.beginPath(); pts.forEach((q, i) => i ? c.lineTo(q[0] + fs * 0.3, q[1] + fs * 0.45) : c.moveTo(q[0] + fs * 0.3, q[1] + fs * 0.45)); c.fill();
    c.fillStyle = "#e6dfd0"; c.beginPath(); pts.forEach((q, i) => i ? c.lineTo(q[0], q[1]) : c.moveTo(q[0], q[1])); c.closePath(); c.fill();
    for (let i = 0; i < 9; i++) {
      const q = pts[Math.floor(rnd() * 11)], a = rnd() * 6.28, d = rnd() * cr * 0.4;
      c.fillStyle = rnd() < 0.5 ? "rgba(90,75,55,.28)" : "rgba(255,255,255,.35)";
      c.beginPath(); c.moveTo(q[0], q[1]); c.lineTo(cx + Math.cos(a) * d, cy + Math.sin(a) * d); c.lineTo(cx + Math.cos(a + 0.7) * d * 1.3, cy + Math.sin(a + 0.7) * d * 1.3); c.closePath(); c.fill();
    }
  }

  // pilha de folhas embaixo da página, com a capa por baixo (só aparecem nas bordas)
  function stack(c, x, w, top, bottom, cover) {
    c.fillStyle = "rgba(0,0,0,.5)"; c.fillRect(x + 6, top + 4, w + EXT + 4, bottom - top + EXT + 6);
    c.fillStyle = cover; c.fillRect(x - 1, top - 1, w + EXT + 4, bottom - top + EXT + 4);
    for (let i = N; i >= 1; i--) {
      const o = i * STEP;
      c.fillStyle = i % 3 === 0 ? "#bfb5a1" : i % 2 ? "#e2dac9" : "#d2c9b6";
      c.fillRect(x, top, w + o, bottom - top + o);
      c.fillStyle = "rgba(0,0,0,.12)";
      c.fillRect(x + w + o - 0.6, top, 0.6, bottom - top + o);
      c.fillRect(x, bottom + o - 0.6, w + o, 0.6);
    }
  }
  function shade(c, x0, x1, y0, y1, stops) {
    const gr = c.createLinearGradient(x0, 0, x1, 0);
    stops.forEach((s) => gr.addColorStop(s[0], s[1]));
    c.fillStyle = gr; c.fillRect(Math.min(x0, x1), y0, Math.abs(x1 - x0), y1 - y0);
  }

  // atrás da folha: tudo o que fica fora dela (a página de verdade é o editor, transparente)
  function back(c, g, pagina, img) {
    const px = g.px, pw = g.pw, pb = g.pb, top = g.top, fs = g.fs;
    if (pagina === "solta") {
      c.fillStyle = "rgba(0,0,0,.35)"; c.fillRect(px + fs * 0.15, top, pw, pb - top + fs * 0.2);
      paper(c, img, px, top, pw, pb - top);
      return;
    }
    if (pagina === "caderno" || pagina === "bloco") {
      stack(c, px, pw, top, pb, "#2b2520");
      paper(c, img, px, top, pw, pb - top);
      return;
    }
    // capa dura aberta: duas páginas, a dobra no meio, a fitinha e o elástico
    const gw = pw * 0.42, lx = px - gw, n = EXT;
    c.fillStyle = "rgba(0,0,0,.5)"; c.fillRect(lx - n - 4, top, gw + pw + 2 * n + 16, pb - top + n + 14);
    c.fillStyle = "#1c1916"; c.beginPath(); c.roundRect(lx - n - 7, top - 10, gw + pw + 2 * n + 14, pb - top + n + 16, 7); c.fill();
    for (let i = N; i >= 1; i--) {
      const o = i * STEP;
      c.fillStyle = i % 3 === 0 ? "#bfb5a1" : i % 2 ? "#e2dac9" : "#d2c9b6";
      c.fillRect(px, top, pw + o, pb - top + o); c.fillRect(lx - o, top, gw + o, pb - top + o);
      c.fillStyle = "rgba(0,0,0,.12)";
      c.fillRect(px + pw + o - 0.6, top, 0.6, pb - top + o); c.fillRect(lx - o, top, 0.6, pb - top + o);
    }
    paper(c, img, lx, top, gw, pb - top);
    paper(c, img, px, top, pw, pb - top);
    shade(c, px - gw * 0.5, px, top, pb, [[0, "rgba(40,30,20,0)"], [0.75, "rgba(40,30,20,.16)"], [1, "rgba(30,20,12,.5)"]]);
    shade(c, lx, lx + fs * 1.4, top, pb, [[0, "rgba(40,30,20,.18)"], [1, "rgba(40,30,20,0)"]]);
    // a fitinha marcadora, saindo do miolo e caindo pra fora
    const ry = top + (pb - top) * 0.55;
    c.strokeStyle = "rgba(0,0,0,.4)"; c.lineWidth = fs * 0.5;
    c.beginPath(); c.moveTo(px - 1, ry + 3); c.bezierCurveTo(px - fs * 0.5, ry + (pb - ry) * 0.55, px - fs * 3, ry + (pb - ry) * 0.8, px - fs * 2.2 + 2, pb + fs * 3); c.stroke();
    c.strokeStyle = "#7a1f22"; c.lineWidth = fs * 0.45;
    c.beginPath(); c.moveTo(px - 2, ry); c.bezierCurveTo(px - fs * 0.6, ry + (pb - ry) * 0.55, px - fs * 3.1, ry + (pb - ry) * 0.8, px - fs * 2.3, pb + fs * 3); c.stroke();
    // o elástico, na beira da capa
    const ex = px + pw + n + 2;
    c.fillStyle = "#0d0c0b"; c.fillRect(ex, top - 10, fs * 0.42, pb - top + n + 16);
    c.fillStyle = "rgba(255,255,255,.08)"; c.fillRect(ex + fs * 0.08, top - 10, fs * 0.06, pb - top + n + 16);
  }

  // na frente da folha (por cima do texto): as curvas do papel e a mola
  function ring(c, cx, cy, rx, ry, rot, fs) {
    c.strokeStyle = "rgba(0,0,0,.35)"; c.lineWidth = fs * 0.14;
    c.beginPath(); c.ellipse(cx + fs * 0.15, cy + fs * 0.2, rx, ry, rot, 0, Math.PI * 2); c.stroke();
    c.save(); c.translate(cx, cy); c.rotate(rot);
    const m = c.createLinearGradient(0, -ry - fs * 0.07, 0, ry + fs * 0.07);
    m.addColorStop(0, "#e9ecf0"); m.addColorStop(0.3, "#9aa0a8"); m.addColorStop(0.55, "#4a4f56"); m.addColorStop(0.8, "#b9bec5"); m.addColorStop(1, "#3a3e44");
    c.strokeStyle = m; c.lineWidth = fs * 0.16; c.lineCap = "round";
    c.beginPath(); c.ellipse(0, 0, rx, ry, 0, Math.PI * 0.98, Math.PI * 2.02); c.stroke();
    c.strokeStyle = "#2e3237"; c.lineWidth = fs * 0.1;
    c.beginPath(); c.ellipse(0, 0, rx, ry, 0, Math.PI * 0.05, Math.PI * 0.95); c.stroke();
    c.lineCap = "butt";
    c.restore();
  }
  function hole(c, x, y, w, h, fs) {
    c.fillStyle = "#16120f"; c.beginPath(); c.roundRect(x - w / 2, y - h / 2, w, h, Math.min(w, h) / 2); c.fill();
    c.fillStyle = "rgba(255,255,255,.18)"; c.fillRect(x - w * 0.38, y + h / 2, w * 0.76, fs * 0.06);
  }
  function blocoRings(c, g) {
    const fs = g.fs, pitch = fs * 1.25, hy = g.top + fs * 1.0, oy = g.top - fs * 0.85;
    for (let x = g.px + fs * 1.3; x < g.px + g.pw - fs * 0.8; x += pitch) { hole(c, x, hy, fs * 0.3, fs * 0.52, fs); ring(c, x, (hy + oy) / 2, fs * 0.2, (hy - oy) / 2, 0.2, fs); }
  }
  function front(c, g, pagina, scrollY) {
    const px = g.px, pw = g.pw, pb = g.pb, top = g.top, fs = g.fs, pitch = fs * 1.25;
    if (pagina === "caderno") {
      shade(c, px, px + fs * 3, top, pb, [[0, "rgba(40,30,20,.28)"], [0.35, "rgba(40,30,20,.08)"], [0.55, "rgba(255,250,240,.06)"], [1, "rgba(255,250,240,0)"]]);
      shade(c, px + pw - fs * 1.4, px + pw, top, pb, [[0, "rgba(40,30,20,0)"], [1, "rgba(40,30,20,.2)"]]);
      // a mola anda junto com o papel quando o texto rola
      const ph = ((-scrollY % pitch) + pitch) % pitch, hx = px + fs * 1.0, ox = px - fs * 0.85;
      for (let y = pb - fs * 0.9 - ph; y > top - pitch; y -= pitch) { hole(c, hx, y, fs * 0.52, fs * 0.3, fs); ring(c, (hx + ox) / 2, y, (hx - ox) / 2, fs * 0.2, -0.2, fs); }
    } else if (pagina === "bloco") {
      const gr = c.createLinearGradient(0, top, 0, top + fs * 3);
      gr.addColorStop(0, "rgba(40,30,20,.3)"); gr.addColorStop(0.4, "rgba(40,30,20,.07)"); gr.addColorStop(0.6, "rgba(255,250,240,.06)"); gr.addColorStop(1, "rgba(255,250,240,0)");
      c.fillStyle = gr; c.fillRect(px, top, pw, fs * 3);
      shade(c, px + pw - fs * 1.4, px + pw, top, pb, [[0, "rgba(40,30,20,0)"], [1, "rgba(40,30,20,.18)"]]);
      blocoRings(c, g);
    } else if (pagina === "aberto") {
      shade(c, px, px + fs * 3.2, top, pb, [[0, "rgba(30,20,12,.45)"], [0.3, "rgba(40,30,20,.12)"], [0.6, "rgba(255,250,240,.05)"], [1, "rgba(255,250,240,0)"]]);
      shade(c, px + pw - fs * 1.4, px + pw, top, pb, [[0, "rgba(40,30,20,0)"], [1, "rgba(40,30,20,.18)"]]);
    }
  }

  return { paper: paper, desk: desk, props: props, back: back, front: front, blocoRings: blocoRings, leftEdge: leftEdge, rightEdge: rightEdge, EXT: EXT };
})();
