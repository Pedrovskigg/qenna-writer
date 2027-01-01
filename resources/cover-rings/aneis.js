// Os anéis. Cada um devolve uma lista de traços em volta de (0,0) com raio R.
// S = traço, F = cheio, C = recorta traço, K = recorta cheio. Tudo vira QPainterPath no Qenna.
const D=Math.PI/180, pt=(r,a)=>[r*Math.sin(a*D),-r*Math.cos(a*D)]; // 0° em cima, sentido horário
const rnd=(s)=>{let t=s*9301+49297;return()=>{t=(t*1103515245+12345)&0x7fffffff;return t/0x7fffffff}};
const circ=(r,x=0,y=0)=>{const p=new Path2D();p.arc(x,y,Math.max(.1,r),0,7);return p};
const arc=(r,a0,a1)=>{const p=new Path2D();p.arc(0,0,r,(a0-90)*D,(a1-90)*D);return p};
const poly=(pts,close)=>{const p=new Path2D();pts.forEach((q,i)=>i?p.lineTo(q[0],q[1]):p.moveTo(q[0],q[1]));if(close)p.closePath();return p};
const ray=(a,r0,r1)=>poly([pt(r0,a),pt(r1,a)]);
const curve=(f,a0,a1,st=1)=>{const q=[];for(let a=a0;a<a1;a+=st)q.push(pt(f(a),a));q.push(pt(f(a1),a1));return poly(q)};
// põe um desenho (x pra direita, y pra baixo) em pé no raio r, ângulo a
const at=(pts,r,a)=>{const c=Math.cos(a*D),s=Math.sin(a*D),[ox,oy]=pt(r,a);return pts.map(([x,y])=>[ox+x*c-y*s,oy+x*s+y*c])};
const RUNE=[[[0,0,0,1],[0,.45,.6,.1],[0,.72,.6,.37]],[[0,1,0,0,.6,.35,.6,1]],[[0,0,0,1],[0,.25,.5,.5,0,.75]],[[0,0,0,1],[0,0,.55,.3],[0,.32,.55,.62]],[[0,1,0,0,.5,.25,0,.5,.55,1]],[[.5,.1,0,.5,.5,.9]],[[0,0,.7,1],[.7,0,0,1]],[[0,1,0,0,.5,.25,0,.5]],[[0,0,0,1],[.6,0,.6,1],[0,.35,.6,.65]],[[.3,0,.3,1],[0,.35,.6,.65]],[[0,0,0,1],[0,0,.5,.25,0,.5,.5,.75,0,1]],[[0,1,0,0,.35,.35,.7,0,.7,1]],[[0,1,0,0,.7,.5],[.7,1,.7,0,0,.5]],[[.35,.15,.7,.5,.35,.85,0,.5,.35,.15]],[[0,0,0,1,.7,0,.7,1,0,0]]];
const pairs=(a)=>{const o=[];for(let i=0;i<a.length;i+=2)o.push([a[i],a[i+1]]);return o};
const ROM=['XII','I','II','III','IIII','V','VI','VII','VIII','IX','X','XI'];

const RINGS={
 fios:{nome:'Fios',lbl:'Fios',n:9,min:1,max:22,g(R,e,n,o){const w=[4.5,1.1,1.1,2.4,.9,.9,1.6,.8,3.2,.9,1.2],d=[0,.032,.05,.115,.14,.155,.23,.27,.36,.385,.45];
  for(let i=0;i<n;i++){const k=i%11,r=R*(1-(d[k]+Math.floor(i/11)*.5)*1);if(r>4)o.S(circ(r),w[k]*e)}}},
 runas:{nome:'Runas',lbl:'Runas',n:30,min:12,max:48,g(R,e,n,o){o.S(circ(R),3.2*e);o.S(circ(R*.968),1*e);o.S(circ(R*.792),1*e);o.S(circ(R*.765),2.2*e);
  const h=Math.min(R*.108,R*5.6/n*.62),r=rnd(7);let last=-1;
  for(let i=0;i<n;i++){const a=i*360/n;if(i%6===0){o.F(poly(at([[0,-h*.34],[h*.24,0],[0,h*.34],[-h*.24,0]],R*.88,a),1));continue}
   let k;do k=Math.floor(r()*RUNE.length)%RUNE.length;while(k===last);last=k;const mx=Math.max(...RUNE[k].flatMap((s)=>s.filter((_,j)=>j%2===0)));
   for(const s of RUNE[k])o.S(poly(at(pairs(s).map(([x,y])=>[(x-mx/2)*h,(y-.5)*h]),R*.88,a)),2.7*e)}
  for(let i=0;i<4;i++){const a=i*90;o.S(arc(R*1.05,a+12,a+78),1*e);o.F(poly(at([[0,-R*.05],[R*.018,0],[0,R*.03],[-R*.018,0]],R*1.055,a),1))}}},
 astro:{nome:'Astrolábio',lbl:'Marcas',n:36,min:12,max:60,g(R,e,n,o){o.S(circ(R),3.4*e);o.S(circ(R*.9),1.3*e);o.S(circ(R*.875),1*e);
  for(let i=0;i<n*5;i++){const a=i*360/(n*5),M=i%5===0;o.S(ray(a,M?R*.905:R*.952,R*.99),(M?1.7:.8)*e)}
  for(let i=0;i<12;i++){const a=i*30;o.S(ray(a,R*.80,R*.872),1*e);o.F(circ(R*.009*Math.sqrt(e),...pt(R*.785,a+15)))}
  o.S(circ(R*.735),1.8*e);const y=R*.19,q=R*.535;o.S(circ(q,0,y),4*e);o.S(circ(q*.9,0,y),1*e);
  for(let i=0;i<48;i++){const a=i*7.5,p=pt(q*.905,a),z=pt(q*(i%4?.95:.985),a);o.S(poly([[p[0],p[1]+y],[z[0],z[1]+y]]),.9*e)}
  o.S(circ(R*.36,0,-R*.365),1.2*e);
  for(const a of [38,-38,112,-112,158,-158]){const l=R*.17,b=at([[0,-l],[l*.13,-l*.3],[l*.34,0],[l*.05,-l*.1],[-l*.12,-l*.1],[-l*.1,-l*.45]],R*.60,a);o.F(poly(b,1))}
  for(const a of [0,90,180,270])o.F(poly(at([[0,-R*.075],[R*.022,0],[-R*.022,0]],R*1.012,a),1));
  o.S(ray(62,-R*.99,R*.99),1.5*e);o.F(circ(R*.022));}},
 partido:{nome:'Partido',lbl:'Quebras',n:5,min:1,max:12,g(R,e,n,o){const r=rnd(23);
  [[1,2],[.955,11],[.905,1.2],[.87,4.5],[.80,1],[.765,1],[.71,7],[.665,1.4]].forEach(([k,w],i)=>{const c=1+(n+i*2)%Math.max(1,n),off=r()*360;let a=off;const cuts=Math.max(1,Math.round(c*.6+.6));
   for(let j=0;j<cuts;j++){const len=360/cuts*(.45+r()*.42);o.S(arc(R*k,a,a+len),w*e,1,'butt');if(w>6){o.S(arc(R*k,a+len+3,a+len+6),w*e,1,'butt');o.S(arc(R*k,a+len+8,a+len+9.4),w*e,1,'butt')}a+=360/cuts}});
  for(let i=0;i<72;i++)if((i%24)<9)o.S(ray(i*5+8,R*1.03,R*1.055),1.3*e);}},
 foice:{nome:'Lâmina',lbl:'Fios em volta',n:3,min:0,max:10,g(R,e,n,o){const t=.17*Math.min(1.9,.35+e*.65),p=circ(R*(1-t/2)*.985,...pt(R*(t/2+.018),45)),q=circ(R);o.F(q);o.K(p);
  const m=(k)=>circ(R*(1-t*k/2),...pt(R*(t*k/2),45));o.C(m(.42),1.7*e);o.C(m(.56),.9*e);
  for(let i=0;i<n;i++)o.S(arc(R*(1.045+i*.035),30+i*17,340-i*21),(i%3===0?1.5:.8)*e);}},
 raios:{nome:'Sol',lbl:'Raios',n:24,min:8,max:48,g(R,e,n,o){o.S(circ(R*.62),5*e);o.S(circ(R*.585),1.2*e);o.S(circ(R*.655),1*e);
  for(let i=0;i<n;i++){const a=i*360/n,h=180/n,b=R*.675,w=b*Math.sin(h*D)*.78;
   if(i%2===0)o.F(poly([pt(b,a-h*.72),pt(R*(i%4===0?1.04:.93),a),pt(b,a+h*.72)],1));
   else{const q=[],u=[];for(let k=0;k<=14;k++){const z=k/14,x=Math.sin(z*7.5)*w*.55*(1-z*.35);q.push([x-w*.62*(1-z),-z*R*.235]);u.unshift([x+w*.62*(1-z),-z*R*.235])}o.F(poly(at(q.concat(u),b,a),1))}
   o.S(ray(a+h,R*.68,R*.79),1.1*e);o.F(circ(R*.007*Math.sqrt(e),...pt(R*.815,a+h)))}}},
 louros:{nome:'Louros',lbl:'Folhas',n:15,min:6,max:26,g(R,e,n,o){for(const s of [1,-1]){o.S(arc(R,s>0?14:176,s>0?184:346),2.6*e);
   for(let i=0;i<n;i++){const z=i/(n-1),a=s*(170-z*156),L=R*.235*(1-.45*z)*Math.min(1.25,Math.sqrt(15/n)),w=L*.27*Math.sqrt(e);
    for(const d of i===n-1?[0]:[1,-1]){const th=-s*90+d*s*(d>0?34:30),lf=(k)=>{const c=Math.cos(th*D),q=Math.sin(th*D);return k.map(([x,y])=>[x*c-y*q,x*q+y*c])};
     const K=[];for(let j=0;j<=16;j++){const v=j/16;K.push([Math.sin(Math.PI*Math.pow(v,.8))*w*.5,-v*L])}for(let j=16;j>=0;j--){const v=j/16;K.push([-Math.sin(Math.PI*Math.pow(v,.8))*w*.5,-v*L])}
     o.F(poly(at(lf(K),R,a),1));o.C(poly(at(lf([[0,-L*.14],[0,-L*.82]]),R,a)),1.5)}
    if(i%3===1)o.F(circ(L*.055+1,...pt(R*(1-.085*(1-z*.4)),a-s*3)))}}
   o.S(poly([pt(R,-176),pt(R*1.07,172)]),3*e);o.S(poly([pt(R,176),pt(R*1.07,-172)]),3*e);}},
 espinhos:{nome:'Espinhos',lbl:'Espinhos',n:34,min:10,max:70,g(R,e,n,o){const f1=(a)=>R*(1+.04*Math.sin(a*D*7)+.012*Math.sin(a*D*17+1)),f2=(a)=>R*(1-.04*Math.sin(a*D*7+.3)+.012*Math.sin(a*D*13)),f3=(a)=>R*(1+.055*Math.cos(a*D*5+.8));
  o.S(curve(f3,0,360),2*e);o.S(curve(f2,0,360),4.5*e);
  for(let i=0;i<7;i++){const a=i*360/7+(i%2?0:25.7/2);const z=curve(f1,i*360/7-9,i*360/7+9);if(i%2===0)o.C(z,14*e)}
  o.S(curve(f1,0,360),7*e);const r=rnd(5);
  for(let i=0;i<n;i++){const a=(i+r()*.6)*360/n,F=i%3===2?f2:f1,s=i%2?1:-1,L=R*(.06+r()*.05)*Math.sqrt(e),b=L*.24,m=r()>.5?1:-1;const p=new Path2D(),q=at([[-b,0],[m*L*.05,-s*L*.5],[m*L*.42,-s*L],[m*L*.3,-s*L*.4],[b,0]],F(a),a);p.moveTo(...q[0]);p.quadraticCurveTo(...q[1],...q[2]);p.quadraticCurveTo(...q[3],...q[4]);p.closePath();o.F(p)}}},
 tranca:{nome:'Trançado',lbl:'Voltas',n:16,min:6,max:30,g(R,e,n,o){const N=n*2,c=360/N,A=R*.068,w=R*.05*Math.min(1.5,.5+e*.5),f=(s)=>(a)=>R*.9+s*A*Math.sin((a/c)*Math.PI);
  for(let i=0;i<N;i++){const a0=(i-.5)*c-.35,a1=(i+.5)*c+.35,ov=i%2?1:-1,rib=(s)=>{const p=curve(f(s),a0,a1,c/16);o.S(p,w,1,'butt');o.C(p,w*.46)};rib(-ov);o.C(curve(f(ov),i*c-c*.36,i*c+c*.36,c/16),w*1.55,'butt');rib(ov)}
  o.S(circ(R*1.02),3*e);o.S(circ(R*1.045),1*e);o.S(circ(R*.78),3*e);o.S(circ(R*.755),1*e);}},
 luas:{nome:'Luas',lbl:'Luas',n:12,min:4,max:20,g(R,e,n,o){o.S(circ(R),1.8*e);o.S(circ(R*.86),.9*e);o.S(circ(R*1.14),.9*e);
  const m=Math.min(R*.092,R*2.2/n);for(let i=0;i<n;i++){const a=i*360/n,[x,y]=pt(R,a),t=i/n;o.K(circ(m*1.42,x,y));o.S(circ(m,x,y),1.3*e);
   const k=Math.cos(t*2*Math.PI),s=t<=.5?-1:1;if(t!==.5){const q=[];for(let j=0;j<=24;j++){const v=-90+j*7.5;q.push([s*Math.cos(v*D)*m,Math.sin(v*D)*m])}for(let j=24;j>=0;j--){const v=-90+j*7.5;q.push([-s*k*Math.cos(v*D)*m,Math.sin(v*D)*m])}o.F(poly(q.map(([u,v])=>[u+x,v+y]),1))}
   for(const d of [-1,0,1])o.F(circ((d?1.6:2.7)*Math.sqrt(e),...pt(R*.93,a+180/n+d*3)));const h=a+180/n;o.F(poly(at([[0,-9],[2,-2],[9,0],[2,2],[0,9],[-2,2],[-9,0],[-2,-2]].map(([u,v])=>[u*R/300,v*R/300]),R*1.075,h),1))}}},
 rosacea:{nome:'Rosácea',lbl:'Pétalas',n:12,min:6,max:20,g(R,e,n,o){o.S(circ(R),6*e);o.S(circ(R*.955),1.3*e);const s=Math.sin(Math.PI/n),rc=.955*s/(1+s),c0=.955-rc;
  for(let i=0;i<n;i++){const a=i*360/n,h=180/n;o.S(circ(R*rc*.97,...pt(R*c0,a)),2.8*e);for(let k=0;k<4;k++){const z=pt(R*c0,a),v=[Math.sin((k*90+a)*D)*R*rc*.4,-Math.cos((k*90+a)*D)*R*rc*.4];o.S(circ(R*rc*.36,z[0]+v[0],z[1]+v[1]),1.2*e)}
   const p=new Path2D(),t=R*(c0-rc*.55),b=R*.27;p.moveTo(...pt(b,a));p.bezierCurveTo(...pt(R*.45,a+h*.1),...pt(t*.92,a+h*.25),...pt(t,a+h));p.bezierCurveTo(...pt(t*.92,a+h*1.75),...pt(R*.45,a+h*1.9),...pt(b,a+h*2));o.S(p,3.2*e);
   const q=new Path2D(),u=t*.9;q.moveTo(...pt(b*1.25,a+h));q.quadraticCurveTo(...pt(u*.86,a+h*.35),...pt(u,a+h));q.quadraticCurveTo(...pt(u*.86,a+h*1.65),...pt(b*1.25,a+h));o.S(q,1.3*e)}
  o.S(circ(R*.27),3.6*e);o.S(circ(R*.235),1.2*e);for(let i=0;i<6;i++)o.S(circ(R*.09,...pt(R*.115,i*60)),1.3*e);}},
 pincel:{nome:'Pincel',lbl:'Cerdas',n:70,min:20,max:120,g(R,e,n,o){const r=rnd(11),T=R*.17*Math.min(2,e);
  for(let i=0;i<n;i++){const z=i/(n-1)-.5,ed=1-Math.pow(Math.abs(z)*2,2.4),a0=18+r()*7+Math.abs(z)*10,dry=r(),a1=a0+(dry<.36?200+r()*90:318*(.93+r()*.07)-Math.abs(z)*22),off=z*T;
   const f=(a)=>{const t=(a-18)/330;return R*(.985-.05*t)+off*(1.12-.5*t)+Math.sin(a*D*3+1)*R*.008};
   o.S(curve(f,a0,a1,3),(T/n)*(1.1+r()*1.5)*(.6+.5*ed),.72+.28*r());
   if(r()<.45)o.C(curve(f,a0+140+r()*90,a1+4,3),(T/n)*(.6+r()*1.1),'round')}
  for(let i=0;i<16;i++){const a=8+r()*26,k=R*(.86+r()*.3);o.F(circ((.8+r()*r()*5.5)*Math.sqrt(e),...pt(k,a)))}}},
 relogio:{nome:'Relógio',lbl:'Minutos',n:60,min:12,max:120,g(R,e,n,o){o.S(circ(R),4.5*e);o.S(circ(R*.945),1.1*e);o.S(circ(R*.72),1.1*e);o.S(circ(R*.69),2.4*e);
  for(let i=0;i<n;i++){const M=i%(n/12)===0;o.S(ray(i*360/n,R*.955,R*.988),(M?4.5:1.1)*e,1,'butt')}
  const h=R*.15;ROM.forEach((s,i)=>{const adv={I:.3,V:.72,X:.74},tw=[...s].reduce((a,c)=>a+adv[c],0);let x=-tw/2;const L=(u0,v0,u1,v1,w)=>o.S(poly(at([[(x+u0)*h,(v0-.5)*h],[(x+u1)*h,(v1-.5)*h]],R*.832,i*30)),w*e*R/300,1,'butt');
   for(const c of s){const m=adv[c];if(c==='I'){L(.15,0,.15,1,5);L(.03,0,.27,0,1.6);L(.03,1,.27,1,1.6)}if(c==='V'){L(.12,0,.38,1,5);L(.62,0,.38,1,1.5);L(.0,0,.25,0,1.6);L(.5,0,.74,0,1.6)}if(c==='X'){L(.12,0,.62,1,5);L(.62,0,.12,1,1.5);L(0,0,.25,0,1.6);L(.5,0,.74,0,1.6);L(0,1,.25,1,1.6);L(.5,1,.74,1,1.6)}x+=m}});
  const hand=(a,l,w)=>{o.F(poly(at([[-w*.35,l*.2],[-w*.5,-l*.55],[-w*1.5,-l*.7],[0,-l],[w*1.5,-l*.7],[w*.5,-l*.55],[w*.35,l*.2]],0,a),1))};hand(-31,R*.45,R*.017*Math.sqrt(e));hand(-12,R*.66,R*.012*Math.sqrt(e));o.F(circ(R*.035));}},
 serpente:{nome:'Serpente',lbl:'Escamas',n:52,min:20,max:90,g(R,e,n,o){const T=R*.1*Math.min(1.6,.45+e*.55),a0=14,a1=352,wd=(a)=>{const t=(a-a0)/(a1-a0);return T*Math.min(1,Math.pow(t,.62)*1.9)*(t>.93?1-(t-.93)*4.2:1)},mid=(a)=>R*(1+.014*Math.sin(a*D*6));
  const q=[],u=[];for(let a=a0;a<=a1;a+=1.5){q.push(pt(mid(a)+wd(a)/2,a));u.unshift(pt(mid(a)-wd(a)/2,a))}o.F(poly(q.concat(u),1));
  for(let i=1;i<n;i++){const a=a0+8+(a1-a0-22)*i/n,st=(a1-a0-22)/n,w=wd(a);for(let k=-1;k<=1;k++){const p=new Path2D(),b=mid(a)+k*w*.27,s=w*.135,d=st*(k?0:.5);p.moveTo(...pt(b-s,a+d));p.quadraticCurveTo(...pt(b,a+d+st*1.15),...pt(b+s,a+d));o.C(p,1.5)}}
  const hd=(p)=>at(p.map(([x,y])=>[x*T,y*T]),mid(354),354);const h=new Path2D(),z=hd([[-.35,.32],[.1,.62],[.75,.78],[1.15,.42],[1.75,.3],[2.25,.12],[2.3,-.02],[1.5,-.06],[2.2,-.2],[2.05,-.42],[1.3,-.62],[.6,-.82],[.05,-.6],[-.35,-.34]]);
  h.moveTo(...z[0]);h.quadraticCurveTo(...z[1],...z[2]);h.quadraticCurveTo(...z[3],...z[4]);h.quadraticCurveTo(...z[5],...z[6]);h.lineTo(...z[7]);h.lineTo(...z[8]);h.quadraticCurveTo(...z[9],...z[10]);h.quadraticCurveTo(...z[11],...z[12]);h.lineTo(...z[13]);h.closePath();o.F(h);
  const y=hd([[1.02,-.34]])[0];o.K(circ(T*.115,...y));o.C(poly(hd([[.75,-.56],[1.35,-.42]])),1.6);o.C(poly(hd([[.0,.36],[.45,.12],[.45,-.12],[.0,-.36]])),1.5);}},
 orbitas:{nome:'Órbitas',lbl:'Órbitas',n:6,min:2,max:10,g(R,e,n,o){const r=rnd(31),A=[318,62,205,128,20,262,96,340,170,230];o.S(circ(R*1.04),1*e);
  for(let i=0;i<120;i++)o.S(ray(i*3,R*1.055,R*(i%10?1.07:1.095)),(i%10?.7:1.4)*e);
  for(let i=0;i<n;i++){const k=R*(1-.76*(i/n)),a=A[i%10],m=R*[.06,.028,.042,.02,.032,.016,.024][i%7]*(1-.03*i),[x,y]=pt(k,a);
   if(i%3===2){const c=Math.round(k/7);for(let j=0;j<c;j++)o.S(arc(k,j*360/c,j*360/c+190/c),1.5*e,1,'butt')}else{o.S(arc(k,a+4,a+300),(i%2?1:2)*e);o.S(arc(k,a+306,a+356),.8*e)}
   o.K(circ(m*1.75,x,y));o.F(circ(m,x,y));
   if(i%3===0){const p=new Path2D();p.ellipse(x,y,m*1.95,m*.5,-.42,0,7);o.C(p,m*.34);o.S(p,m*.13+.5)}else if(i%3===1){o.S(circ(m*1.75,x,y),.9*e);o.F(circ(m*.24,...pt(k,a+Math.asin(Math.min(.9,m*1.75/k))/D)))}}
  o.F(circ(R*.05));for(let i=0;i<16;i++)o.S(ray(i*22.5,R*.075,R*(i%2?.1:.13)),1.4*e);}},
 mostra:{nome:'Mostrador',lbl:'Marcas',n:12,min:6,max:24,g(R,e,n,o){const a0=-130,a1=130,v=66;o.S(arc(R,a0,a1),2*e);o.S(arc(R*.955,a0,v),13*e,1,'butt');o.S(arc(R*.955,v+1.6,a1),1.4*e,1,'butt');
  for(let i=0;i<=n*5;i++){const a=a0+(a1-a0)*i/(n*5),M=i%5===0;o.S(ray(a,R*(M?.80:.865),R*.905),(M?4:1.1)*e,1,'butt')}
  o.S(arc(R*.62,a0+14,a1-14),1*e);for(let i=0;i<=40;i++)if(i%2)o.S(arc(R*.585,a0+14+i*5.8,a0+17+i*5.8),4*e,1,'butt');
  o.F(poly(at([[-R*.012,-R*.2],[-R*.003,-R*.78],[R*.003,-R*.78],[R*.012,-R*.2]],0,v),1));}},
};
