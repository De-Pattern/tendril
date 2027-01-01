// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 De-Pattern
// The fibre, as the FM-1 draws it but with every thread: a WebGL cord you can take hold of. Springs as in the engine.
const N = 48;
const COLS = 320;
const VS = `attribute vec2 a; uniform float d[${N}], e[${N}]; varying vec4 s;
void main(){ float u=a.x*.5+.5, q=u*${N - 1}., k=min(floor(q),${N - 2}.), f=q-k; int i=int(k);
  int h=i>0?i-1:0, j=i+1, l=i<${N - 2}?i+2:${N - 1}; float g=1.-f;
  float w0=g*g*g/6., w1=(3.*f*f*f-6.*f*f+4.)/6., w2=(3.*g*g*g-6.*g*g+4.)/6., w3=f*f*f/6.;
  float v0=-g*g*.5, v1=(3.*f*f-4.*f)*.5, v2=-(3.*g*g-4.*g)*.5, v3=f*f*.5;
  s=vec4(d[h]*w0+d[i]*w1+d[j]*w2+d[l]*w3, e[h]*w0+e[i]*w1+e[j]*w2+e[l]*w3, (d[h]*v0+d[i]*v1+d[j]*v2+d[l]*v3)*${N - 1}., u); gl_Position=vec4(a,0.,1.); }`;
const FS = `precision highp float;
uniform vec2 res; varying vec4 s; uniform float time, flow, dark, cold, thick; uniform vec4 bead[16]; uniform vec4 pin[2];
float hash(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
float noise(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y); }
vec4 ball(vec4 o,vec2 p,vec3 c,float r,vec3 col,float glow){ vec2 q=(p-c.xy)/r; float l=dot(q,q); float a=smoothstep(1.+2.5/(r*res.y),1.-2.5/(r*res.y),l); if(a<=0.) return o; float z=sqrt(max(0.,1.-l)); vec3 n=vec3(q,z);
  float k=.3+.78*max(0.,dot(n,normalize(vec3(-.5,.65,.6))))+glow; float s=pow(max(0.,dot(n,normalize(vec3(-.32,.5,.85)))),60.); vec3 h=col*k+s*.75+col*.18*max(0.,-n.y)*(1.-dark); return vec4(mix(o.rgb,min(h,1.),a),mix(o.a,1.,a)); }
void main(){ vec2 p=gl_FragCoord.xy/res.y; float W=res.x/res.y,u=s.w; float cy=.5+s.x+.008*sin(u*8.+time*.4);
  float slope=s.z/W; float r=thick*(.62+.5*s.y)*(1.-.10*clamp(abs(s.z),0.,2.));
  for(int i=0;i<2;i++){ float w=max(0.,1.-abs(p.x-pin[i].x)/.085)*pin[i].z; r*=1.-.34*w*w*(3.-2.*w); }
  float y=(p.y-cy)/sqrt(1.+slope*slope), t=y/r; vec4 o=vec4(0.);
  float sh=clamp(1.-abs(y+r*.55)/(r*1.25),0.,1.); o.a=sh*sh*mix(.30,.7,dark);
  if(abs(t)<1.+2./(r*res.y)){ float a=smoothstep(1.+1.5/(r*res.y),1.-1.5/(r*res.y),abs(t)); t=clamp(t,-1.,1.); float z=sqrt(1.-t*t);
    float ang=asin(t)/3.14159; float tw=p.x*3.1+s.x*5.+flow; float g=(tw-ang*1.15)*1.9; float f=fract(g),st=4.*f*(1.-f);
    vec3 n=normalize(vec3((f-.5)*-.9,t+(f-.5)*.75,z*(.55+.6*sqrt(st))));
    float fib=noise(vec2((g+ang*.2)*26.,(p.x*7.+ang*5.+floor(g)*3.7)*2.)); float fib2=noise(vec2(g*70.,p.x*18.+floor(g)*9.1));
    vec3 col=mix(vec3(.80,.60,.45),vec3(.70,.80,.86),cold); col=mix(col,col*vec3(1.04,.98,.93),fib); 
    float dif=max(0.,dot(n,normalize(vec3(-.35,.7,.62)))); float ao=mix(.32,1.,sqrt(st))*(.55+.45*z);
    float sp=pow(max(0.,dot(n,normalize(vec3(-.15,.55,.86)))),mix(26.,70.,cold));
    vec3 h=col*(.20+.98*dif)*ao*(.80+.26*fib+.14*fib2)+sp*mix(.16,.5,cold)*st+col*.16*max(0.,-t)*(1.-dark); 
    h+=mix(vec3(.9,.45,.2),vec3(.5,.7,.9),cold)*pow(1.-z,3.)*.12*st; o=vec4(min(h,1.)*a,mix(o.a,1.,a)); }
  for(int i=0;i<16;i++) if(bead[i].z>.001){ float k=mod(bead[i].w,4.); vec3 c=k<1.?vec3(.90,.56,.28):k<2.?vec3(.44,.64,.48):k<3.?vec3(.76,.34,.28):vec3(.44,.58,.78); o=ball(o,p,vec3(bead[i].xy,0.),bead[i].z,c,.12); }
  for(int i=0;i<2;i++) if(pin[i].z>.01){ float c2=pin[i].y, rr=pin[i].w; vec3 m=mix(vec3(.5,.47,.44),vec3(.76,.74,.7),dark); float far=abs(p.y-c2);
    float ln=smoothstep(.0035,.0015,abs(p.x-pin[i].x))*step(rr+.03,far)*smoothstep(rr+.19,rr+.03,far)*pin[i].z; o=vec4(mix(o.rgb,m,ln),mix(o.a,1.,ln));
    o=ball(o,p,vec3(pin[i].x,c2+rr+.026,0.),.027*pin[i].z,m,0.); o=ball(o,p,vec3(pin[i].x,c2-rr-.026,0.),.027*pin[i].z,m,0.); }
  gl_FragColor=o; }`;
export class Cord {
  constructor(canvas, opt = {}) {
    this.c = canvas; this.o = { thick: 0.17, tension: 620, give: 9, damp: 7, hands: false, dark: () => false, ...opt };
    this.d = new Float32Array(N); this.v = new Float32Array(N); this.e = new Float32Array(N).fill(0.5); this.to = new Float32Array(N).fill(0.5);
    this.grabs = new Map(); this.beads = []; this.pins = [[0.27, 0], [0.73, 0]]; this.cold = 0; this.coldTo = 0; this.flow = 0; this.t = 0;
    const gl = this.gl = canvas.getContext("webgl", { premultipliedAlpha: true, antialias: false, preserveDrawingBuffer: !!opt.keep });
    if (!gl) { canvas.hidden = true; return; }
    const sh = (k, s) => { const x = gl.createShader(k); gl.shaderSource(x, s); gl.compileShader(x); if (!gl.getShaderParameter(x, gl.COMPILE_STATUS)) console.error(gl.getShaderInfoLog(x)); return x; };
    const p = gl.createProgram(); gl.attachShader(p, sh(gl.VERTEX_SHADER, VS)); gl.attachShader(p, sh(gl.FRAGMENT_SHADER, FS)); gl.linkProgram(p); gl.useProgram(p);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(Array.from({ length: 2 * (COLS + 1) }, (_, i) => [(i >> 1) / COLS * 2 - 1, i & 1 ? 1 : -1]).flat()), gl.STATIC_DRAW); { const at = gl.getAttribLocation(p, "a"); gl.enableVertexAttribArray(at); gl.vertexAttribPointer(at, 2, gl.FLOAT, false, 0, 0); }
    this.u = (n) => this.loc[n] ??= gl.getUniformLocation(p, n); this.loc = {};
    if (!opt.manual) { this.listen(); let was = 0; const f = (t) => { this.step(Math.min(0.033, (t - was) / 1000 || 0.016)); was = t; this.draw(); requestAnimationFrame(f); }; requestAnimationFrame(f); }
  }
  pos(ev) { const r = this.c.getBoundingClientRect(); return [(ev.clientX - r.left) / r.width, (r.top + r.height / 2 - ev.clientY) / r.height]; }
  listen() {
    const c = this.c, up = (e) => { if (this.grabs.delete(e.pointerId)) this.o.onrelease?.(e.pointerId); };
    c.addEventListener("pointerdown", (e) => { const [x, y] = this.pos(e); c.setPointerCapture(e.pointerId); this.grabs.set(e.pointerId, { x, y, oy: y - this.at(x) }); this.o.ongrab?.(e.pointerId, x, y); });
    c.addEventListener("pointermove", (e) => { const g = this.grabs.get(e.pointerId); if (!g) return; const [x, y] = this.pos(e); g.x = x; g.y = y; this.o.onmove?.(e.pointerId, x, y); });
    c.addEventListener("pointerup", up); c.addEventListener("pointercancel", up);
  }
  at(x) { const q = Math.max(0, Math.min(0.9999, x)) * (N - 1), i = q | 0; return this.d[i] + (q - i) * (this.d[i + 1] - this.d[i]); }
  step(dt) {
    const o = this.o, d = this.d, v = this.v; this.t += dt; this.flow += dt * 0.12 * (1 - this.cold); this.cold += (this.coldTo - this.cold) * Math.min(1, dt * 5);
    for (let k = 0; k < 4; k++) { const h = dt / 4; let last = d[0];
      for (let i = 0; i < N; i++) { const now = d[i], l = i ? last : now, r = i < N - 1 ? d[i + 1] : now; last = now; v[i] += (o.tension * (l + r - 2 * now) - o.give * now - o.damp * v[i]) * h; d[i] = Math.max(-0.42, Math.min(0.42, now + v[i] * h)); }
      for (const g of this.grabs.values()) for (let i = 0; i < N; i++) { const w = Math.max(0, 1 - Math.abs(i / (N - 1) - g.x) / 0.045); if (w > 0) { const y = Math.max(-0.4, Math.min(0.4, g.y - g.oy)), m = (y - d[i]) * Math.min(1, w * 0.5); d[i] += m; v[i] *= 1 - w * 0.6; } } }
    for (let i = 0; i < N; i++) this.e[i] += (this.to[i] - this.e[i]) * Math.min(1, dt * 7);
  }
  draw() {
    const gl = this.gl, c = this.c; if (!gl) return; const s = this.o.scale || Math.min(2, devicePixelRatio || 1), w = Math.round(c.clientWidth * s) || c.width, h = Math.round(c.clientHeight * s) || c.height;
    if (!this.o.manual && (c.width !== w || c.height !== h)) { c.width = w; c.height = h; } gl.viewport(0, 0, c.width, c.height); const W = c.width / c.height, u = this.u;
    gl.uniform2f(u("res"), c.width, c.height); gl.uniform1fv(u("d"), this.d); gl.uniform1fv(u("e"), this.e); gl.uniform1f(u("time"), this.t); gl.uniform1f(u("flow"), this.flow); gl.uniform1f(u("dark"), this.o.dark() ? 1 : 0); gl.uniform1f(u("cold"), this.cold); gl.uniform1f(u("thick"), this.o.thick);
    const b = new Float32Array(64); this.beads.slice(0, 16).forEach((q, i) => b.set([q.x * W, 0.5 + this.at(q.x) + q.y * this.o.thick, q.r, q.c], i * 4)); gl.uniform4fv(u("bead"), b);
    gl.uniform4fv(u("pin"), new Float32Array(this.pins.flatMap((q) => [q[0] * W, 0.5 + this.at(q[0]), q[1], this.o.thick * (0.62 + 0.5 * this.e[Math.round(q[0] * (N - 1))]) * 0.66]))); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 2 * (COLS + 1));
  }
}
