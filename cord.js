// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 De-Pattern
// The tendril in ink, as the FM-1 draws it but with every strand: a loose bundle you can take hold of. Each strand follows
// the pull with its own lateness, so it runs through the bundle like ink in water; where it has just moved, it bleeds.
const N = 48, ST = 110, COLS = 220, BL = 40;
const VS = `precision highp float; attribute vec3 a; uniform vec4 d[${N}]; uniform vec2 res; uniform float time, thick, flow, wet; uniform vec4 pin[2]; varying vec4 v; varying float w0;
float h(float n){ return fract(sin(n*127.1)*43758.5453); }
float ns(float x){ float i=floor(x),f=fract(x); f=f*f*(3.-2.*f); return mix(h(i),h(i+1.),f); }
float depth(float j,float u){ return 0.; }
vec2 pos(float j,float u){ float q=u*${N - 1}., k=min(floor(q),${N - 2}.), f=q-k, g=1.-f; int i=int(k); int p=i>0?i-1:0, n=i+1, m=i<${N - 2}?i+2:${N - 1};
  vec4 s=d[p]*(g*g*g/6.)+d[i]*((3.*f*f*f-6.*f*f+4.)/6.)+d[n]*((3.*g*g*g-6.*g*g+4.)/6.)+d[m]*(f*f*f/6.);
  float late=h(j+3.)*2., c=late<1.?mix(s.x,s.y,late):mix(s.y,s.z,late-1.); float out1=h(j+11.); out1=out1>.86?1.15+.5*h(j+5.):.25+.8*out1;
  float r=thick*(.34+.72*s.w); for(int b=0;b<2;b++){ float k2=max(0.,1.-abs(u-pin[b].x)/.11)*pin[b].z; r*=1.-.84*k2*k2*(3.-2.*k2); }
  float t=j/${ST}.+u*(.7+1.5*h(j+7.))+c*1.3+flow*(.5+h(j+9.)); t*=6.28318; float wand=(ns(u*3.+j*17.+time*.09)-.5)*thick*.42+.010*sin(u*7.+time*.35+j*.05);
  return vec2(.5+c+r*out1*sin(t)+wand*(.35+.65*s.w), .5+.5*cos(t)); }
void main(){ float j=a.x,u=a.y; vec2 p=pos(j,u), q=pos(j,u+.004); float W=res.x/res.y; vec2 dir=normalize(vec2(.004*W,q.x-p.x)); float fr=p.y, n=ns(u*9.+j*31.);
  float w=(.00085+.0030*fr*fr)*(.45+1.1*n)*(1.+wet*.5)*(h(j+2.)>.93?2.1:1.); w=max(w,.55/res.y); float aa=1./res.y; vec2 P=vec2(u*W,p.x)+vec2(-dir.y,dir.x)*a.z*(w+aa);
  gl_Position=vec4(P.x/W*2.-1.,P.y*2.-1.,0.,1.); v=vec4(a.z*(w+aa)/w,(.12+.88*fr*fr)*(.62+.38*n),j,u); w0=w/aa; }`;
const FS = `precision highp float; varying vec4 v; varying float w0; uniform vec3 ink, tint; uniform vec2 res; float h(vec2 p){ return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453); }
void main(){ float e=clamp((1.-abs(v.x))*w0+.5,0.,1.); float dry=.80+.20*h(floor(gl_FragCoord.xy*.5)); float a=e*v.y*dry; vec3 c=fract(v.z*.0909+.05)<.09?tint:ink; gl_FragColor=vec4(c*a,a); }`;
// blots, beads and the points of the hands: one square each, its edge eaten by the paper
const VB = `precision highp float; attribute vec2 a; uniform vec2 res; uniform vec4 o; varying vec2 p; void main(){ p=a*1.5; vec2 q=o.xy+a*1.5*o.z; gl_Position=vec4(q.x*res.y/res.x*2.-1.,q.y*2.-1.,0.,1.); }`;
const FB = `precision highp float; varying vec2 p; uniform vec4 o, col; uniform float eat, soft; float h(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
float n(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y); }
void main(){ vec2 s=p*3.+o.w*19.; float e=1.-length(p)+eat*((n(s)-.5)*.62+(n(s*3.1)-.5)*.34+(n(s*8.)-.5)*.16); float a=smoothstep(0.,soft,e); a*=mix(1.,.55+.45*smoothstep(.55,.0,e),eat); a*=col.a; gl_FragColor=vec4(col.rgb*a,a); }`;
export class Cord {
  constructor(canvas, opt = {}) {
    this.c = canvas; this.o = { thick: 0.17, tension: 240, give: 5, damp: 3.4, dark: () => false, ...opt };
    this.d = new Float32Array(N); this.v = new Float32Array(N); this.e = new Float32Array(N).fill(0.5); this.to = new Float32Array(N).fill(0.5); this.l = [0, 1, 2].map(() => new Float32Array(N));
    this.grabs = new Map(); this.beads = []; this.blots = []; this.pins = [[0.27, 0], [0.73, 0]]; this.cold = 0; this.coldTo = 0; this.flow = 0; this.t = 0; this.wet = 0;
    const gl = this.gl = canvas.getContext("webgl", { premultipliedAlpha: true, antialias: false, preserveDrawingBuffer: !!opt.keep });
    if (!gl) { canvas.hidden = true; return; }
    const sh = (k, s) => { const x = gl.createShader(k); gl.shaderSource(x, s); gl.compileShader(x); if (!gl.getShaderParameter(x, gl.COMPILE_STATUS)) console.error(gl.getShaderInfoLog(x)); return x; };
    const prog = (v, f) => { const p = gl.createProgram(); gl.attachShader(p, sh(gl.VERTEX_SHADER, v)); gl.attachShader(p, sh(gl.FRAGMENT_SHADER, f)); gl.linkProgram(p); const L = {}; return { p, a: gl.getAttribLocation(p, "a"), u: (n) => L[n] ??= gl.getUniformLocation(p, n) }; };
    this.ps = prog(VS, FS); this.pb = prog(VB, FB); const buf = (a) => { const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(a), gl.STATIC_DRAW); return b; };
    const m = []; for (let j = 0; j < ST; j++) for (let i = 0; i <= COLS; i++) { const u = i / COLS; if (!i) m.push(j, u, -1); m.push(j, u, -1, j, u, 1); if (i === COLS) m.push(j, u, 1); } this.nv = m.length / 3; this.bs = buf(m); this.bb = buf([-1, -1, 1, -1, -1, 1, 1, 1]);
    gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    if (!opt.manual) { this.listen(); let was = 0; const f = (t) => { requestAnimationFrame(f); if (!canvas.clientHeight) return; this.step(Math.min(0.033, (t - was) / 1000 || 0.016)); was = t; this.draw(); }; requestAnimationFrame(f); }
  }
  pos(ev) { const r = this.c.getBoundingClientRect(); return [(ev.clientX - r.left) / r.width, (r.top + r.height / 2 - ev.clientY) / r.height]; }
  listen() {
    const c = this.c, up = (e) => { if (this.grabs.delete(e.pointerId)) this.o.onrelease?.(e.pointerId); };
    c.addEventListener("pointerdown", (e) => { const [x, y] = this.pos(e); c.setPointerCapture(e.pointerId); this.grabs.set(e.pointerId, { x, y, oy: y - this.at(x) }); this.o.ongrab?.(e.pointerId, x, y); });
    c.addEventListener("pointermove", (e) => { const g = this.grabs.get(e.pointerId); if (!g) return; const [x, y] = this.pos(e), m = Math.hypot(x - g.x, y - g.y); g.x = x; g.y = y; this.spill(x, m); this.o.onmove?.(e.pointerId, x, y); });
    c.addEventListener("pointerup", up); c.addEventListener("pointercancel", up);
  }
  spill(x, m) { this.wet = Math.min(1, this.wet + m * 2.2); if (Math.random() < m * 14 && this.blots.length < BL) { const W = this.c.width / this.c.height, r = 0.006 + Math.random() * 0.022 * Math.min(1, m * 30 + 0.3); this.blots.push({ x: Math.max(0, Math.min(1, x + (Math.random() - 0.5) * 0.07)) * W, y: 0.5 + this.at(x) + (Math.random() - 0.6) * this.o.thick * 1.1, r, s: Math.random(), a: 0, v: Math.random() < 0.34 ? 0.10 + Math.random() * 0.2 : 0, len: 0 }); } }
  at(x) { const q = Math.max(0, Math.min(0.9999, x)) * (N - 1), i = q | 0; return this.d[i] + (q - i) * (this.d[i + 1] - this.d[i]); }
  step(dt) {
    const o = this.o, d = this.d, v = this.v; this.t += dt * (1 - this.cold * 0.97); this.flow += dt * 0.021 * (1 - this.cold); this.cold += (this.coldTo - this.cold) * Math.min(1, dt * 5); this.wet *= Math.exp(-dt * 1.3);
    for (let k = 0; k < 4; k++) { const h = dt / 4; let last = d[0];
      for (let i = 0; i < N; i++) { const now = d[i], l = i ? last : now, r = i < N - 1 ? d[i + 1] : now; last = now; v[i] += (o.tension * (l + r - 2 * now) - o.give * now - o.damp * v[i]) * h; d[i] = Math.max(-0.42, Math.min(0.42, now + v[i] * h)); }
      for (const g of this.grabs.values()) for (let i = 0; i < N; i++) { const w = Math.max(0, 1 - Math.abs(i / (N - 1) - g.x) / 0.07); if (w > 0) { const y = Math.max(-0.4, Math.min(0.4, g.y - g.oy)), m = (y - d[i]) * Math.min(1, w * w * 0.45); d[i] += m; v[i] *= 1 - w * 0.5; } } }
    [26, 7, 2.6].forEach((r, k) => { const l = this.l[k], q = 1 - Math.exp(-dt * r); for (let i = 0; i < N; i++) l[i] += (d[i] - l[i]) * q; });
    for (let i = 0; i < N; i++) this.e[i] += (this.to[i] - this.e[i]) * Math.min(1, dt * 5);
    for (const b of this.blots) { b.a += dt * (1 - this.cold) / 4.2; if (b.v) { b.len += b.v * dt; b.v *= Math.exp(-dt * 1.5); } } this.blots = this.blots.filter((b) => b.a < 1);
  }
  draw() {
    const gl = this.gl, c = this.c; if (!gl) return; const s = this.o.scale || Math.min(2, devicePixelRatio || 1), w = Math.round(c.clientWidth * s) || c.width, h = Math.round(c.clientHeight * s) || c.height;
    if (!this.o.manual && (c.width !== w || c.height !== h)) { c.width = w; c.height = h; } gl.viewport(0, 0, c.width, c.height); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
    const W = c.width / c.height, dark = this.o.dark(), k = this.cold, mix = (a, b) => a.map((q, i) => q + (b[i] - q) * k), ink = dark ? mix([0.93, 0.90, 0.85], [0.70, 0.76, 0.80]) : mix([0.085, 0.078, 0.075], [0.30, 0.35, 0.39]), tint = dark ? [0.89, 0.60, 0.38] : [0.72, 0.37, 0.16];
    const B = this.pb; gl.useProgram(B.p); gl.bindBuffer(gl.ARRAY_BUFFER, this.bb); gl.enableVertexAttribArray(B.a); gl.vertexAttribPointer(B.a, 2, gl.FLOAT, false, 0, 0); gl.uniform2f(B.u("res"), c.width, c.height);
    const spot = (x, y, r, seed, col, a, eat, soft) => { gl.uniform4f(B.u("o"), x, y, r, seed); gl.uniform4f(B.u("col"), ...col, a); gl.uniform1f(B.u("eat"), eat); gl.uniform1f(B.u("soft"), soft); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); };
    for (const b of this.blots) { const g = 1 - Math.exp(-b.a * 6), f = (1 - b.a) ** 1.4; spot(b.x, b.y, b.r * (1 + 2.6 * g), b.s, ink, 0.30 * f, 1, 0.5); spot(b.x, b.y, b.r * (0.75 + 0.35 * g), b.s + 2, ink, 0.85 * f, 0.8, 0.12);
      if (b.len > 0.002) { const n = Math.ceil(b.len / (b.r * 0.16)); for (let i = 1; i <= n; i++) { const q = i / n; spot(b.x + 0.0016 * Math.sin(q * 9 + b.s * 20), b.y - q * b.len, b.r * (i === n ? 0.34 : 0.10 + 0.22 * (1 - q) ** 3), b.s, ink, 0.85 * f, 0.15, 0.3); } } }
    const S = this.ps; gl.useProgram(S.p); gl.bindBuffer(gl.ARRAY_BUFFER, this.bs); gl.enableVertexAttribArray(S.a); gl.vertexAttribPointer(S.a, 3, gl.FLOAT, false, 0, 0); const D = new Float32Array(4 * N); for (let i = 0; i < N; i++) D.set([this.l[0][i], this.l[1][i], this.l[2][i], this.e[i]], 4 * i);
    gl.uniform4fv(S.u("d"), D); gl.uniform2f(S.u("res"), c.width, c.height); gl.uniform1f(S.u("time"), this.t); gl.uniform1f(S.u("flow"), this.flow); gl.uniform1f(S.u("thick"), this.o.thick); gl.uniform1f(S.u("wet"), this.wet); gl.uniform4fv(S.u("pin"), new Float32Array(this.pins.flatMap((q) => [q[0], 0, q[1], 0]))); gl.uniform3f(S.u("ink"), ...ink); gl.uniform3f(S.u("tint"), ...tint); gl.drawArrays(gl.TRIANGLE_STRIP, 0, this.nv);
    gl.useProgram(B.p); gl.bindBuffer(gl.ARRAY_BUFFER, this.bb); gl.enableVertexAttribArray(B.a); gl.vertexAttribPointer(B.a, 2, gl.FLOAT, false, 0, 0);
    const CO = dark ? [[0.89, 0.60, 0.38], [0.58, 0.67, 0.56], [0.74, 0.33, 0.26], [0.57, 0.64, 0.72]] : [[0.75, 0.38, 0.14], [0.33, 0.44, 0.33], [0.62, 0.2, 0.16], [0.3, 0.37, 0.49]];
    this.beads.slice(0, 24).forEach((q) => spot(q.x * W, 0.5 + this.at(q.x) + q.y * this.o.thick, q.r, q.x, CO[q.c & 3], 0.95, 0.12, 0.12));
    for (const [x, a] of this.pins) if (a > 0.01) { const y = 0.5 + this.at(x), g = this.o.thick * 0.34 + 0.02; spot(x * W, y + g, 0.011, 0.3, ink, a, 0.2, 0.15); spot(x * W, y - g, 0.011, 0.7, ink, a, 0.2, 0.15); }
  }
}
