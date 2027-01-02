// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 De-Pattern
// The tendrils, sketched: a handful of round stems wound about one another, each worked up in pencil. The outline is searched
// for twice, the shade is hatched round the form, loose construction lines follow the flow, and fine shoots curl off the
// ends. Nearer stems hide the ones behind (the depth buffer does it). Each follows the hand with its own lateness.
const N = 48, TB = 7, ST = 44, SH = 8, COLS = 220;
const H = `precision highp float; float h(float n){ return fract(sin(n*127.1)*43758.5453); } float ns(float x){ float i=floor(x),f=fract(x); f=f*f*(3.-2.*f); return mix(h(i),h(i+1.),f); }
float h2(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); } float n2(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+1.),f.x),f.y); }
`;
// where a stem's or a line's middle is: height, nearness, half width
const PATH = H + `attribute vec3 a; uniform vec4 d[${N}]; uniform vec2 res; uniform float time, thick, flow; uniform vec4 pin[2];
vec4 tape(float u){ float q=clamp(u,0.,1.)*${N - 1}., k=min(floor(q),${N - 2}.), f=q-k, g=1.-f; int i=int(k); int p=i>0?i-1:0, n=i+1, m=i<${N - 2}?i+2:${N - 1}; return d[p]*(g*g*g/6.)+d[i]*((3.*f*f*f-6.*f*f+4.)/6.)+d[n]*((3.*g*g*g-6.*g*g+4.)/6.)+d[m]*(f*f*f/6.); }
vec3 stem(float j,float u){ vec4 s=tape(u); float late=h(j+3.)*2., c=late<1.?mix(s.x,s.y,late):mix(s.y,s.z,late-1.), sq=1.; for(int b=0;b<2;b++){ float k=max(0.,1.-abs(u-pin[b].x)/.12)*pin[b].z; sq*=1.-.72*k*k*(3.-2.*k); }
  float R=thick*(.40+.72*s.w)*sq, o=.45+.60*h(j+11.), t=6.28318*(j/${TB}.+u*(.75+.9*h(j+7.))+c*1.1+flow*(.5+h(j+9.)));
  return vec3(.5+c+R*o*sin(t)+(ns(u*3.+j*17.+time*.07)-.5)*thick*.45*sq, o*cos(t), thick*(.075+.125*h(j+21.))*(.70+.6*ns(u*4.5+j*9.))*(.45+.55*sq)); }
vec3 loose(float j,float u){ float b=floor(h(j+41.)*${TB}.); vec3 s=stem(b,u); float t=6.28318*(h(j+43.)+u*(1.2+2.2*h(j+47.))+flow*.8), o=h(j+53.)>.72?2.1+1.5*h(j+57.):1.12+.35*h(j+57.); return vec3(s.x+s.z*o*sin(t)+(ns(u*7.+j*3.)-.5)*.012, s.y+.35*cos(t), 0.); }
vec4 put(float x,float y,float z){ return vec4(x*2.-1., y*2.-1., -.45*z, 1.); }
`;
const VT = PATH + `varying vec4 v; varying float R, U; void main(){ float j=a.x,u=a.y,W=res.x/res.y; vec3 p=stem(j,u), q=stem(j,u+.004); vec2 g=normalize(vec2(.004*W,q.x-p.x)); float w=p.z*1.30; vec2 P=vec2(u*W,p.x)+vec2(-g.y,g.x)*a.z*w; gl_Position=put(P.x/W,P.y,p.y); v=vec4(a.z*1.30,u*W,j,p.y); R=p.z; U=u; }`;
// n runs across the stem, -1 its dark underside; s along it. Lines are measured in the same unit as the picture's height
const TONE = `uniform vec3 ink, tint; uniform vec2 res; uniform float boil, pitch, lit; float tooth(){ vec2 p=gl_FragCoord.xy*(1000./max(res.y,500.)); return .55*n2(p*.62)+.45*n2(p*1.7+7.); }
float lead(float press){ return smoothstep(-.10,.34,press-tooth()*.80); }
`;
const FT = H + TONE + `varying vec4 v; varying float R, U; uniform float solid;
float line(float y,float w){ return clamp((w-abs(y))*res.y+.5,0.,1.); }
void main(){ float n=v.x*lit, j=v.z, s=v.y; if(solid>.5){ if(abs(v.x)>1.) discard; gl_FragColor=vec4(0.); return; }
  float near=.5+.5*clamp(v.w,-1.,1.), c=sqrt(max(0.,1.-n*n)), T=0.;
  for(int k=0;k<2;k++){ float f=float(k), q=j*7.+f*31.; for(int e=0;e<2;e++){ float g=e==0?-1.:1.; float wob=(ns(s*9.+q+g*3.+boil*.37)-.5)*.20+(ns(s*38.+q+boil)-.5)*.07+f*.06; float pr=(e==0?1.:.66)*(.45+.75*ns(s*7.+q*3.+g))*(f>.5?smoothstep(.42,.62,ns(s*5.+q+9.)):1.); T=max(T,line((n-g*(1.-wob*.8))*R, pitch*(.07+.13*pr*(.5+.5*near)))*lead(pr*(.55+.45*near))); } }
  if(abs(n)<1.){ float sh=clamp(.62-.72*n-.30*c,0.,1.); sh=max(sh,(1.-near)*.62);
    for(int k=0;k<2;k++){ float f=float(k), sl=f>.5?-1.15:1.; float ph=(s+sl*(c*.62+n*.30)*R+(ns(s*14.+j*5.)-.5)*pitch*1.1)/(pitch*(f>.5?1.35:1.))+j*13.; float id=floor(ph), r=h(id+j*91.+f*17.), r2=h(id*1.7+j*33.);
      float end=-1.05+(f>.5?.95:1.75)*(.45+.75*r)*(.45+.75*near*.5+.55*ns(s*5.+j*2.)*1.1), on=smoothstep(end,end-.5,n)*step(f>.5?.35:.07,r2); float y=(fract(ph)-.5-(r-.5)*.5-(r2-.5)*.45*n)*pitch; T=max(T, line(y,pitch*(.05+.13*on))*lead((.35+.75*sh)*on*(.62+.5*r))*step(.02,on)); } }
  T*=.50+.50*near; vec3 col=ink; gl_FragColor=vec4(col*T,T); }`;
const VS = PATH + `varying vec4 v; varying float w0; uniform float pitch;
vec3 shoot(float j,float q){ float u0=(floor(j*.5)+.5+(h(j+3.)-.5)*.5)/${SH / 2}., g=mod(j,2.)<.5?1.:-1., W=res.x/res.y; if(u0>.97) u0=.5; float b=floor(h(j+61.)*${TB}.); vec3 s=stem(b,u0); float s1=s.x; s.x+=g*s.z*.9; vec4 m=tape(u0); float s2=stem(b,u0+.004).x, an=atan((s2-s1)/(.004*W))+g*.12, L=thick*(1.5+1.3*h(j+13.)), turn=g*(9.+6.*h(j+17.))*(1.-.45*clamp(abs(m.x-m.z)*9.+abs(m.y)*1.2,0.,1.))+.5*sin(time*.5+j); vec2 p=vec2(u0*W,s.x); float ds=L*q/22.; for(int i=0;i<22;i++){ float e=q*(float(i)+.5)/22.; an+=0.; float A=an+turn*e*e*e+.35*g*e; p+=ds*(1.-.55*e)*vec2(cos(A),sin(A)); } return vec3(p.x/W,p.y,s.y*.3+.55); }
void main(){ float j=a.x,u=a.y,W=res.x/res.y; vec3 p,q; float pr, w; bool sp=j>=${ST}.-.5;
  if(sp){ float k=j-${ST}.; float tw=step(.5,fract(k*.5+.01)); k=floor(k*.5); p=shoot(k,u); q=shoot(k,u+.01); p.xy+=tw*vec2(.0016,-.0022)*(ns(u*6.+k)*2.-.6); pr=(tw>.5?.45:.95)*(1.-.45*u); w=pitch*(.17-.09*u); }
  else { vec3 A=loose(j,u), B=loose(j,u+.004); p=vec3(u,A.x,A.y); q=vec3(u+.004,B.x,B.y); float m=1.6+3.4*h(j+71.), f=u*m+h(j+73.), i=floor(f), e=fract(f), on=step(.34,h(i*3.1+j*7.)); pr=on*smoothstep(0.,.16,e)*smoothstep(1.,.55,e)*(.30+.55*h(i+j*5.)); w=pitch*(.06+.09*pr); }
  vec2 g=normalize(vec2((q.x-p.x)*W,q.y-p.y)+1e-6); float aa=1./res.y; vec2 P=vec2(p.x*W,p.y)+vec2(-g.y,g.x)*a.z*(w+aa); gl_Position=put(P.x/W,P.y,p.z); v=vec4(a.z*(w+aa)/w,pr,j,u); w0=w/aa; }`;
const FS = H + TONE + `varying vec4 v; varying float w0; void main(){ float T=clamp((1.-abs(v.x))*w0+.5,0.,1.)*lead(v.y)*smoothstep(0.,.12,v.y); vec3 c=v.z<${ST}.-.5&&fract(v.z*.0909+.05)<.09?tint:ink; gl_FragColor=vec4(c*T,T); }`;
// grains and the points of the hands: a small mark scribbled round and round
const VB = `precision highp float; attribute vec2 a; uniform vec2 res; uniform vec4 o; varying vec2 p; void main(){ p=a*1.5; vec2 q=o.xy+a*1.5*o.z; gl_Position=vec4(q.x*res.y/res.x*2.-1.,q.y*2.-1.,-.9,1.); }`;
const FB = H + TONE + `varying vec2 p; uniform vec4 o, col; void main(){ vec2 q=p*vec2(1.,1.+.25*sin(o.w*40.)); float r=length(q)+(.10*sin(atan(q.y,q.x)*2.+o.w*50.)), a=atan(q.y,q.x)/6.28318, k=abs(fract(r*2.3-a+o.w*7.)-.5); float px=1./(o.z*res.y); float T=smoothstep(.27+px,.27-px,k)*smoothstep(1.,1.-px*2.,r)*lead(.95); T=max(T,.34*smoothstep(1.,.8,r)*lead(.6))*col.a; gl_FragColor=vec4(col.rgb*T,T); }`;
export class Cord {
  constructor(canvas, opt = {}) {
    this.c = canvas; this.o = { thick: 0.17, tension: 240, give: 5, damp: 3.4, dark: () => false, ...opt };
    this.d = new Float32Array(N); this.v = new Float32Array(N); this.e = new Float32Array(N).fill(0.5); this.to = new Float32Array(N).fill(0.5); this.l = [0, 1, 2].map(() => new Float32Array(N));
    this.grabs = new Map(); this.beads = []; this.pins = [[0.27, 0], [0.73, 0]]; this.cold = 0; this.coldTo = 0; this.flow = 0; this.t = 0;
    const gl = this.gl = canvas.getContext("webgl", { premultipliedAlpha: true, depth: true, antialias: false, preserveDrawingBuffer: !!opt.keep });
    if (!gl) { canvas.hidden = true; return; }
    const sh = (k, s) => { const x = gl.createShader(k); gl.shaderSource(x, s); gl.compileShader(x); if (!gl.getShaderParameter(x, gl.COMPILE_STATUS)) console.error(gl.getShaderInfoLog(x)); return x; };
    const prog = (v, f) => { const p = gl.createProgram(); gl.attachShader(p, sh(gl.VERTEX_SHADER, v)); gl.attachShader(p, sh(gl.FRAGMENT_SHADER, f)); gl.linkProgram(p); const L = {}; return { p, a: gl.getAttribLocation(p, "a"), u: (n) => L[n] ??= gl.getUniformLocation(p, n) }; };
    this.ps = prog(VS, FS); this.pt = prog(VT, FT); this.pb = prog(VB, FB); const buf = (a) => { const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(a), gl.STATIC_DRAW); return b; };
    const strip = (n) => { const m = []; for (let j = 0; j < n; j++) for (let i = 0; i <= COLS; i++) { const u = i / COLS; if (!i) m.push(j, u, -1); m.push(j, u, -1, j, u, 1); if (i === COLS) m.push(j, u, 1); } return [buf(m), m.length / 3]; };
    [this.bs, this.nv] = strip(ST + 2 * SH); [this.bt, this.nt] = strip(TB); this.bb = buf([-1, -1, 1, -1, -1, 1, 1, 1]); gl.depthFunc(gl.LEQUAL);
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
    if (!this.o.manual && (c.width !== w || c.height !== h)) { c.width = w; c.height = h; } gl.viewport(0, 0, c.width, c.height); gl.clearColor(0, 0, 0, 0); gl.depthMask(true); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    const W = c.width / c.height, dark = this.o.dark(), k = this.cold, mix = (a, b) => a.map((q, i) => q + (b[i] - q) * k), ink = dark ? mix([0.93, 0.90, 0.85], [0.70, 0.76, 0.80]) : mix([0.085, 0.078, 0.075], [0.30, 0.35, 0.39]), tint = dark ? [0.89, 0.60, 0.38] : [0.72, 0.37, 0.16];
    const D = new Float32Array(4 * N); for (let i = 0; i < N; i++) D.set([this.l[0][i], this.l[1][i], this.l[2][i], this.e[i]], 4 * i);
    const pin = new Float32Array(this.pins.flatMap((q) => [q[0], 0, q[1], 0])), boil = Math.floor(this.t * 5) * 1.7, pitch = this.o.thick * 0.050;
    const use = (P, b, n) => { gl.useProgram(P.p); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.enableVertexAttribArray(P.a); gl.vertexAttribPointer(P.a, n, gl.FLOAT, false, 0, 0); gl.uniform2f(P.u("res"), c.width, c.height); gl.uniform3f(P.u("ink"), ...ink); gl.uniform3f(P.u("tint"), ...tint); gl.uniform1f(P.u("boil"), boil); gl.uniform1f(P.u("lit"), dark ? -1 : 1); gl.uniform1f(P.u("pitch"), pitch);
      gl.uniform4fv(P.u("d"), D); gl.uniform4fv(P.u("pin"), pin); gl.uniform1f(P.u("time"), this.t); gl.uniform1f(P.u("flow"), this.flow); gl.uniform1f(P.u("thick"), this.o.thick); return P; };
    // first only how near each stem is, then the pencil, which the nearer stems keep off
    gl.enable(gl.DEPTH_TEST); const T = use(this.pt, this.bt, 3); gl.uniform1f(T.u("solid"), 1); gl.colorMask(false, false, false, false); gl.drawArrays(gl.TRIANGLE_STRIP, 0, this.nt);
    gl.colorMask(true, true, true, true); gl.depthMask(false); gl.uniform1f(T.u("solid"), 0); gl.drawArrays(gl.TRIANGLE_STRIP, 0, this.nt);
    use(this.ps, this.bs, 3); gl.drawArrays(gl.TRIANGLE_STRIP, 0, this.nv); gl.disable(gl.DEPTH_TEST);
    const B = use(this.pb, this.bb, 2), spot = (x, y, r, seed, col, a) => { gl.uniform4f(B.u("o"), x, y, r, seed); gl.uniform4f(B.u("col"), ...col, a); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); };
    const CO = dark ? [[0.89, 0.60, 0.38], [0.58, 0.67, 0.56], [0.74, 0.33, 0.26], [0.57, 0.64, 0.72]] : [[0.75, 0.38, 0.14], [0.33, 0.44, 0.33], [0.62, 0.2, 0.16], [0.3, 0.37, 0.49]];
    this.beads.slice(0, 24).forEach((q) => spot(q.x * W, 0.5 + this.at(q.x) + q.y * this.o.thick, q.r * 1.3, q.x, CO[q.c & 3], 0.95));
    for (const [x, a] of this.pins) if (a > 0.01) { const y = 0.5 + this.at(x), g = this.o.thick * 0.40 + 0.02; spot(x * W, y + g, 0.014, 0.3, ink, a); spot(x * W, y - g, 0.014, 0.7, ink, a); }
  }
}
