// SPDX-License-Identifier: GPL-3.0-only
// The whole firmware in an AudioWorklet (after fm1-base's web/emu/worklet.js, MPL-2.0), with live sound in and MIDI.
const CIN = [0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1];
class T extends AudioWorkletProcessor {
  constructor() { super(); this.q = []; this.port.onmessage = (e) => this.on(e.data); this.last = 0; this.blits = -1; this.writes = -1; this.busy = 0; this.n = 0; }
  async on(m) {
    if (m.type === "load") {
      const stub = new Proxy({ clock_time_get: (i, p, o) => { new DataView(this.mem.buffer).setBigUint64(o, BigInt(Math.round(currentTime * 1e9)), true); return 0; } }, { get: (t, k) => t[k] || (() => 0) });
      const { instance } = await WebAssembly.instantiate(m.wasm, { wasi_snapshot_preview1: stub, env: new Proxy({}, { get: () => () => 0 }) });
      const x = instance.exports; this.mem = x.memory; x._initialize?.();
      for (const [o, b] of Object.entries(m.store || {})) { const d = new Uint8Array(b).subarray(0, x.web_store_max()); new Uint8Array(this.mem.buffer, x.web_store(+o), d.length).set(d); x.web_store_set_len(+o, d.length); }
      this.writes = x.web_store_writes(); x.web_master(m.master); x.web_boot(); this.ex = x; this.port.postMessage({ type: "ready" }); return;
    }
    const x = this.ex; if (!x) return;
    if (m.type === "buttons") x.web_buttons(m.mask >>> 0); else if (m.type === "keys") x.web_keys(m.mask >>> 0); else if (m.type === "enc") x.web_enc(m.role, m.n); else if (m.type === "master") x.web_master(m.value);
    else if (m.type === "midi") { const b = m.data; if (b[0] === 0xF0) { new Uint8Array(this.mem.buffer, x.web_sx_in_buf(), b.length).set(b); x.web_sx_in(b.length); } else x.web_midi_in(0, ((b[0] >> 4) | b[0] << 8 | (b[1] || 0) << 16 | (b[2] || 0) << 24) >>> 0); }
  }
  process(ins, outs) {
    const x = this.ex, o = outs[0], n = o[0].length; if (!x) return true;
    const t0 = globalThis.performance?.now?.() ?? Date.now(), i = ins[0];
    if (i && i[0]) { const at = x.tendril_in_at(), r = new Float32Array(this.mem.buffer, x.tendril_in(), 16384), R = i[1] || i[0]; for (let k = 0; k < n; k++) { const j = 2 * ((at + k) & 8191); r[j] = i[0][k]; r[j + 1] = R[k]; } x.tendril_in_add(n); }
    x.web_render(n); o[0].set(new Float32Array(this.mem.buffer, x.web_out_l(), n)); o[1]?.set(new Float32Array(this.mem.buffer, x.web_out_r(), n));
    this.busy += (globalThis.performance?.now?.() ?? Date.now()) - t0; this.n += n;
    const msgs = [], c = x.web_out_n();
    if (c) { for (const p of new Uint32Array(this.mem.buffer, x.web_out_pkts(), c)) { const k = CIN[p & 15]; if (k && ((p & 15) < 4 || (p & 15) > 7)) msgs.push([p >> 8 & 255, p >> 16 & 255, p >>> 24].slice(0, k)); } x.web_out_clear(); }
    if (x.web_sx_out_len()) { const a = new Uint8Array(this.mem.buffer, x.web_sx_out_buf(), x.web_sx_out_len()); let s = 0; for (let k = 0; k < a.length; k++) { if (a[k] === 0xF0) s = k; if (a[k] === 0xF7) msgs.push(Array.from(a.subarray(s, k + 1))); } x.web_sx_out_clear(); }
    if (msgs.length) this.port.postMessage({ type: "midi", msgs });
    if (currentTime - this.last > 1 / 40) { this.last = currentTime; const m = { type: "frame", b: x.web_lit_buttons() >>> 0, k: x.web_lit_keys() >>> 0, db: x.web_dim_buttons() >>> 0, dk: x.web_dim_keys() >>> 0, ns: x.web_dim_ns?.() }, t = [], z = x.web_blits();
      if (this.n > 44100) { m.load = this.busy / (this.n / sampleRate * 1000); this.busy = this.n = 0; }
      if (z !== this.blits) { this.blits = z; m.fb = new Uint16Array(this.mem.buffer, x.web_fb(), 57600).slice(); t.push(m.fb.buffer); }
      const w = x.web_store_writes(); if (w !== this.writes) { this.writes = w; m.store = {}; for (let o = 0; o < x.web_nobj(); o++) { const l = x.web_store_len(o); if (l >= 0) m.store[o] = new Uint8Array(this.mem.buffer, x.web_store(o), l).slice(); } }
      this.port.postMessage(m, t); }
    return true;
  }
}
registerProcessor("tendril", T);
