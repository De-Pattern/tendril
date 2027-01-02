// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 De-Pattern
// The tendril, sketched: a loose bundle of strands, every one a row of separate pencil strokes. They overshoot, miss one
// another a little, and are gone over again now and then. Each strand follows the hand with its own lateness, so a pull
// runs through the bundle and settles.
const N = 48, ST = 120, COLS = 320;
const H = `precision highp float; float h2(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); } float n2(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+1.),f.x),f.y); }
`;
// how much pencil the paper's tooth takes
const TONE = `uniform vec3 ink, tint; uniform vec2 res; float tooth(){ vec2 p=gl_FragCoord.xy*(1000./max(res.y,500.)); return .55*n2(p*.62)+.45*n2(p*1.7+7.); }
float lead(float press){ return smoothstep(-.10,.34,press-tooth()*.80); }
`;
const VS = `precision highp float; attribute vec3 a; uniform vec4 d[${N}]; uniform vec2 res; uniform float time, thick, flow, boil; uniform vec4 pin[2]; varying vec4 v; varying float w0;
float h(float n){ return fract(sin(n*127.1)*43758.5453); }
float ns(float x){ float i=floor(x),f=fract(x); f=f*f*(3.-2.*f); return mix(h(i),h(i+1.),f); }
vec2 pos(float j,float u){ float q=u*${N - 1}., k=min(floor(q),${N - 2}.), f=q-k, g=1.-f; int i=int(k); int p=i>0?i-1:0, n=i+1, m=i<${N - 2}?i+2:${N - 1};
  vec4 s=d[p]*(g*g*g/6.)+d[i]*((3.*f*f*f-6.*f*f+4.)/6.)+d[n]*((3.*g*g*g-6.*g*g+4.)/6.)+d[m]*(f*f*f/6.);
  float late=h(j+3.)*2., c=late<1.?mix(s.x,s.y,late):mix(s.y,s.z,late-1.); float out1=h(j+11.); out1=out1>.86?1.15+.5*h(j+5.):.25+.8*out1;
  float r=thick*(.34+.72*s.w); for(int b=0;b<2;b++){ float k2=max(0.,1.-abs(u-pin[b].x)/.11)*pin[b].z; r*=1.-.84*k2*k2*(3.-2.*k2); }
  float t=j/${ST}.+u*(.7+1.5*h(j+7.))+c*1.3+flow*(.5+h(j+9.)); t*=6.28318; float wand=(ns(u*3.+j*17.+time*.09)-.5)*thick*.42+.010*sin(u*7.+time*.35+j*.05);
  return vec2(.5+c+r*out1*sin(t)+wand*(.35+.65*s.w), .5+.5*cos(t)); }
void main(){ float j=a.x,u=a.y; vec2 p=pos(j,u), q=pos(j,u+.004);
  float m=1.5+2.6*h(j+71.), f=u*m+8.*h(j+73.), i=floor(f), e=f-i, ag=floor(boil*.7+4.*h(i*3.+j)), r=h(i*3.1+j*7.+ag*1.9), on=step(.15,r);
  float off=((r-.57)*.020+(h(i*4.3+j*3.+ag)-.5)*.034*(e-.5))*thick*6.; p.x+=off; q.x+=off;
  float pr=on*min(1.,min(e*9.,(1.-e)*3.2))*(.60+.40*h(i*1.1+j)); float W=res.x/res.y; vec2 dir=normalize(vec2(.004*W,q.x-p.x)); float fr=p.y, n=ns(u*9.+j*31.);
  float w=(.00075+.0019*fr*fr)*(.55+.8*n)*(1.-.45*e)*(h(j+2.)>.94?1.7:1.); w=max(w,.55/res.y); float aa=1./res.y; vec2 P=vec2(u*W,p.x)+vec2(-dir.y,dir.x)*a.z*(w+aa);
  gl_Position=vec4(P.x/W*2.-1.,P.y*2.-1.,0.,1.); v=vec4(a.z*(w+aa)/w,pr*(.20+.80*fr*fr)*(.7+.3*n),j,u); w0=w/aa; }`;
const FS = H + TONE + `varying vec4 v; varying float w0; void main(){ float e=clamp((1.-abs(v.x))*w0+.5,0.,1.), T=e*lead(v.y)*(.30+.70*v.y); vec3 c=fract(v.z*.0909+.05)<.09?tint:ink; gl_FragColor=vec4(c*T,T); }`;
// grains and the points of the hands: a small mark scribbled round and round
const VB = `precision highp float; attribute vec2 a; uniform vec2 res; uniform vec4 o; varying vec2 p; void main(){ p=a*1.5; vec2 q=o.xy+a*1.5*o.z; gl_Position=vec4(q.x*res.y/res.x*2.-1.,q.y*2.-1.,-.9,1.); }`;
const FB = H + TONE + `varying vec2 p; uniform vec4 o, col; void main(){ vec2 q=p*vec2(1.,1.+.25*sin(o.w*40.)); float r=length(q)+(.10*sin(atan(q.y,q.x)*2.+o.w*50.)), a=atan(q.y,q.x)/6.28318, k=abs(fract(r*2.3-a+o.w*7.)-.5); float px=1./(o.z*res.y); float T=smoothstep(.27+px,.27-px,k)*smoothstep(1.,1.-px*2.,r)*lead(.95); T=max(T,.34*smoothstep(1.,.8,r)*lead(.6))*col.a; gl_FragColor=vec4(col.rgb*T,T); }`;
export class Cord {
  constructor(canvas, opt = {}) {
    this.c = canvas; this.o = { thick: 0.17, tension: 240, give: 5, damp: 3.4, dark: () => false, ...opt };
    this.d = new Float32Array(N); this.v = new Float32Array(N); this.e = new Float32Array(N).fill(0.5); this.to = new Float32Array(N).fill(0.5); this.l = [0, 1, 2].map(() => new Float32Array(N));
    this.grabs = new Map(); this.beads = []; this.pins = [[0.27, 0], [0.73, 0]]; this.cold = 0; this.coldTo = 0; this.flow = 0; this.t = 0;
    const gl = this.gl = canvas.getContext("webgl", { premultipliedAlpha: true, antialias: false, preserveDrawingBuffer: !!opt.keep });
    if (!gl) { canvas.hidden = true; return; }
    const sh = (k, s) => { const x = gl.createShader(k); gl.shaderSource(x, s); gl.compileShader(x); if (!gl.getShaderParameter(x, gl.COMPILE_STATUS)) console.error(gl.getShaderInfoLog(x)); return x; };
    const prog = (v, f) => { const p = gl.createProgram(); gl.attachShader(p, sh(gl.VERTEX_SHADER, v)); gl.attachShader(p, sh(gl.FRAGMENT_SHADER, f)); gl.linkProgram(p); const L = {}; return { p, a: gl.getAttribLocation(p, "a"), u: (n) => L[n] ??= gl.getUniformLocation(p, n) }; };
    this.ps = prog(VS, FS); this.pb = prog(VB, FB); const buf = (a) => { const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(a), gl.STATIC_DRAW); return b; };
    const strip = (n) => { const m = []; for (let j = 0; j < n; j++) for (let i = 0; i <= COLS; i++) { const u = i / COLS; if (!i) m.push(j, u, -1); m.push(j, u, -1, j, u, 1); if (i === COLS) m.push(j, u, 1); } return [buf(m), m.length / 3]; };
    [this.bs, this.nv] = strip(ST); this.bb = buf([-1, -1, 1, -1, -1, 1, 1, 1]);
    gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    if (!opt.manual) { this.listen(); let was = 0; const f = (t) => { requestAnimationFrame(f); if (!canvas.clientHeight) return; this.step(Math.min(0.033, (t - was) / 1000 || 0.016)); was = t; this.draw(); }; requestAnimationFrame(f); }
  }
  pos(ev) { const r = this.c.getBoundingClientRect(); return [(ev.clientX - r.left) / r.width, (r.top + r.height / 2 - ev.clientY) / r.height]; }
  listen() {
    const c = this.c, up = (e) => { if (this.grabs.delete(e.pointerId)) this.o.onrelease?.(e.pointerId); };
    c.addEventListener("pointerdown", (e) => { const [x, y] = this.pos(e); c.setPointerCapture(e.pointerId); this.grabs.set(e.pointerId, { x, y, oy: y - this.at(x) }); this.o.ongrab?.(e.pointerId, x, y); });
    c.addEventListener("pointermove", (e) => { const g = this.grabs.get(e.pointerId); if (!g) return; const [x, y] = this.pos(e) ; g.x = x; g.y = y; this.o.onmove?.(e.pointerId, x, y); });
    c.addEventListener("pointerup", up); c.addEventListener("pointercancel", up);
  }
  at(x) { const q = Math.max(0, Math.min(0.9999, x)) * (N - 1), i = q | 0; return this.d[i] + (q - i) * (this.d[i + 1] - this.d[i]); }
  step(dt) {
    const o = this.o, d = this.d, v = this.v; this.t += dt * (1 - this.cold * 0.97); this.flow += dt * 0.021 * (1 - this.cold); this.cold += (this.coldTo - this.cold) * Math.min(1, dt * 5);
    for (let k = 0; k < 4; k++) { const h = dt / 4; let last = d[0];
      for (let i = 0; i < N; i++) { const now = d[i], l = i ? last : now, r = i < N - 1 ? d[i + 1] : now; last = now; v[i] += (o.tension * (l + r - 2 * now) - o.give * now - o.damp * v[i]) * h; d[i] = Math.max(-0.42, Math.min(0.42, now + v[i] * h)); }
      for (const g of this.grabs.values()) for (let i = 0; i < N; i++) { const w = Math.max(0, 1 - Math.abs(i / (N - 1) - g.x) / 0.07); if (w > 0) { const y = Math.max(-0.4, Math.min(0.4, g.y - g.oy)), m = (y - d[i]) * Math.min(1, w * w * 0.45); d[i] += m; v[i] *= 1 - w * 0.5; } } }
    [26, 7, 2.6].forEach((r, k) => { const l = this.l[k], q = 1 - Math.exp(-dt * r); for (let i = 0; i < N; i++) l[i] += (d[i] - l[i]) * q; });
    for (let i = 0; i < N; i++) this.e[i] += (this.to[i] - this.e[i]) * Math.min(1, dt * 5);
  }
  draw() {
    const gl = this.gl, c = this.c; if (!gl) return; const s = this.o.scale || Math.min(2, devicePixelRatio || 1), w = Math.round(c.clientWidth * s) || c.width, h = Math.round(c.clientHeight * s) || c.height;
    if (!this.o.manual && (c.width !== w || c.height !== h)) { c.width = w; c.height = h; } gl.viewport(0, 0, c.width, c.height); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
    const W = c.width / c.height, dark = this.o.dark(), k = this.cold, mix = (a, b) => a.map((q, i) => q + (b[i] - q) * k), ink = dark ? mix([0.93, 0.90, 0.85], [0.70, 0.76, 0.80]) : mix([0.085, 0.078, 0.075], [0.30, 0.35, 0.39]), tint = dark ? [0.62, 0.565, 0.714] : [0.40, 0.345, 0.494];
    const D = new Float32Array(4 * N); for (let i = 0; i < N; i++) D.set([this.l[0][i], this.l[1][i], this.l[2][i], this.e[i]], 4 * i);
    const pin = new Float32Array(this.pins.flatMap((q) => [q[0], 0, q[1], 0])), boil = this.t;
    const use = (P, b, n) => { gl.useProgram(P.p); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.enableVertexAttribArray(P.a); gl.vertexAttribPointer(P.a, n, gl.FLOAT, false, 0, 0); gl.uniform2f(P.u("res"), c.width, c.height); gl.uniform3f(P.u("ink"), ...ink); gl.uniform3f(P.u("tint"), ...tint); gl.uniform1f(P.u("boil"), boil);
      gl.uniform4fv(P.u("d"), D); gl.uniform4fv(P.u("pin"), pin); gl.uniform1f(P.u("time"), this.t); gl.uniform1f(P.u("flow"), this.flow); gl.uniform1f(P.u("thick"), this.o.thick); return P; };
    use(this.ps, this.bs, 3); gl.drawArrays(gl.TRIANGLE_STRIP, 0, this.nv);
    const B = use(this.pb, this.bb, 2), spot = (x, y, r, seed, col, a) => { gl.uniform4f(B.u("o"), x, y, r, seed); gl.uniform4f(B.u("col"), ...col, a); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); };
    const CO = dark ? [[0.62, 0.565, 0.714], [0.58, 0.67, 0.56], [0.74, 0.33, 0.26], [0.57, 0.64, 0.72]] : [[0.40, 0.345, 0.494], [0.33, 0.44, 0.33], [0.62, 0.2, 0.16], [0.3, 0.37, 0.49]];
    this.beads.slice(0, 24).forEach((q) => spot(q.x * W, 0.5 + this.at(q.x) + q.y * this.o.thick, q.r * 1.3, q.x, CO[q.c & 3], 0.95));
    for (const [x, a] of this.pins) if (a > 0.01) { const y = 0.5 + this.at(x), g = this.o.thick * 0.40 + 0.02; spot(x * W, y + g, 0.014, 0.3, ink, a); spot(x * W, y - g, 0.014, 0.7, ink, a); }
  }
}
