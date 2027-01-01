// O pincel dos anéis da capa. Os desenhos (aneis*.js) vieram do Lab como
// estão: eles falam com o Path2D do navegador e com quatro gestos, S (traço),
// F (cheio), C (recorta traço) e K (recorta cheio). Aqui o Path2D só anota, e
// __anel() devolve tudo numa lista de números que o CoverRings.cpp desenha.
// 1 mover, 2 linha, 3 quadrática, 4 bézier, 5 arco, 6 fechar;
// 10 S (espessura, alfa, ponta), 11 F (alfa), 12 C (espessura, ponta), 13 K.
// o motor do Qt não traz o flatMap
if (!Array.prototype.flatMap)
    Array.prototype.flatMap = function (f) { const o = []; this.forEach((v, i) => { const x = f(v, i, this); Array.isArray(x) ? o.push(...x) : o.push(x); }); return o; };
class Path2D {
    constructor() { this.c = []; }
    moveTo(x, y) { this.c.push(1, x, y); }
    lineTo(x, y) { this.c.push(2, x, y); }
    quadraticCurveTo(a, b, x, y) { this.c.push(3, a, b, x, y); }
    bezierCurveTo(a, b, c, d, x, y) { this.c.push(4, a, b, c, d, x, y); }
    arc(x, y, r, a0, a1, ccw) { this.c.push(5, x, y, r, r, 0, a0, a1, ccw ? 1 : 0); }
    ellipse(x, y, rx, ry, rot, a0, a1, ccw) { this.c.push(5, x, y, rx, ry, rot, a0, a1, ccw ? 1 : 0); }
    closePath() { this.c.push(6); }
    addPath(p) { for (const v of p.c) this.c.push(v); }
}
function __anel(nome, R, e, n) {
    const out = [], pos = (p) => { for (const v of p.c) out.push(v); }, ponta = (c) => c === 'butt' ? 0 : 1;
    RINGS[nome].g(R, e, n, {
        S(p, w, al = 1, cap = 'round') { pos(p); out.push(10, w, al, ponta(cap)); },
        F(p, al = 1) { pos(p); out.push(11, al); },
        C(p, w, cap = 'round') { pos(p); out.push(12, w, ponta(cap)); },
        K(p) { pos(p); out.push(13); }
    });
    return new Float64Array(out).buffer;
}
