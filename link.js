// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 De-Pattern
// One way to talk to TENDRIL, over whichever road there is: a cable or paired Bluetooth (Web MIDI), Bluetooth straight
// from the page (Web Bluetooth), or the emulator open in another tab of this browser.
const SVC = "03b80e5a-ede8-4b33-a751-6ce34ec4c700", CHR = "7772e5db-3868-4112-a1a9-f2669d106bf3";
export class Link {
  constructor() { this.ear = new Set(); this.out = null; this.name = ""; this.onstate = () => {}; }
  hear(b) { for (const f of this.ear) f(b); }
  send(b) { if (this.out) this.out(b); }
  cc(n, v, ch = 0) { this.send([0xB0 | ch, n, Math.max(0, Math.min(127, Math.round(v)))]); }
  close(why = "") { this.out = null; this.name = ""; this.onstate(why); }
  async midi() {
    if (!navigator.requestMIDIAccess) throw new Error("This browser can't use MIDI. Chrome or Edge can, on a computer or an Android phone.");
    const a = await navigator.requestMIDIAccess({ sysex: true }), fm = (p) => /tendril|fm-?1/i.test(`${p.name} ${p.manufacturer}`) && p.state !== "disconnected";
    const i = [...a.inputs.values()].find(fm), o = [...a.outputs.values()].find(fm);
    if (!i || !o) throw new Error("No FM-1 found. Connect it with a USB data cable, switch it on, and try again.");
    i.onmidimessage = (e) => this.hear(e.data); this.out = (b) => o.send(b); this.name = o.name;
    a.onstatechange = () => { if (this.out && o.state === "disconnected") this.close("The FM-1 was unplugged."); }; this.onstate();
  }
  async ble() {
    if (!navigator.bluetooth) throw new Error("This browser can't use Bluetooth. Chrome on Android can. On an iPhone, Safari can't; a browser with Web Bluetooth is needed.");
    const d = await navigator.bluetooth.requestDevice({ filters: [{ services: [SVC] }] }), g = await d.gatt.connect(), c = await (await g.getPrimaryService(SVC)).getCharacteristic(CHR);
    let busy = false; const q = new Map(); let n = 0;
    const pump = async () => { if (busy) return; busy = true; while (q.size) { const [k, b] = q.entries().next().value; q.delete(k); const t = performance.now() & 8191; try { await c.writeValueWithoutResponse(Uint8Array.from([0x80 | t >> 7, 0x80 | (t & 127), ...b])); } catch { break; } } busy = false; };
    // a slow radio keeps only the newest value of each control: the hand is never behind
    this.out = (b) => { if (b[0] === 0xF0) return; q.set((b[0] & 0xF0) === 0xB0 ? `${b[0]}-${b[1]}` : `n${n++}`, b); pump(); };
    d.addEventListener("gattserverdisconnected", () => this.close("Bluetooth dropped.")); this.noSysex = true; this.name = d.name || "FM-1"; this.onstate();
  }
  async tab() {
    const b = new BroadcastChannel("tendril"); 
    await new Promise((ok, no) => { const t = setTimeout(() => { b.close(); no(new Error("The emulator isn't running. Open Play in another tab of this browser and switch it on.")); }, 700); b.onmessage = (e) => { if (e.data.hi) { clearTimeout(t); ok(); } }; b.postMessage({ who: 1 }); });
    b.onmessage = (e) => { if (e.data.dev) this.hear(Uint8Array.from(e.data.dev)); }; this.out = (x) => b.postMessage({ to: Array.from(x) }); this.name = "the emulator"; this.onstate();
  }
  // ---- patches (app.c app_sysex)
  ask(b, want, ms = 1500) { return new Promise((ok, no) => { const f = (m) => { if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x54 && m[3] === 0x44 && want(m)) { clearTimeout(t); this.ear.delete(f); ok(m); } }, t = setTimeout(() => { this.ear.delete(f); no(new Error("TENDRIL didn't answer.")); }, ms); this.ear.add(f); this.send([0xF0, 0x7D, 0x54, 0x44, ...b, 0xF7]); }); }
  async who() { const m = await this.ask([6], (m) => m[4] === 7); return { slots: m[6], size: m[7] << 7 | m[8], params: m[9], slot: m[10] }; }
  async read(slot, size) { const d = new Uint8Array(size); for (let k = 0; k * 128 < size; k++) { const m = await this.ask([1, slot, k], (m) => m[4] === 2 && m[5] === slot && m[6] === k); for (let i = 7, at = k * 128; i + 1 < m.length - 1 && at < size; i += 2) d[at++] = m[i] << 4 | m[i + 1]; } return d; }
  async write(slot, d) { for (let k = 0; k * 128 < d.length; k++) { const x = []; for (const b of d.subarray(k * 128, k * 128 + 128)) x.push(b >> 4, b & 15); this.send([0xF0, 0x7D, 0x54, 0x44, 3, slot, k, ...x, 0xF7]); await new Promise((r) => setTimeout(r, 8)); } const m = await this.ask([4, slot, 0], (m) => m[4] === 8 && m[5] === slot, 4000); if (!m[6]) throw new Error("TENDRIL didn't accept that patch."); }
  set(i, v) { v += 8192; this.send([0xF0, 0x7D, 0x54, 0x44, 5, i, v & 127, v >> 7, 0xF7]); }
}
const MAGIC = 0x54445231;
export const patch = {
  ok: (d) => d.length > 24 && new DataView(d.buffer, d.byteOffset).getUint32(0, true) === MAGIC,
  name: (d) => String.fromCharCode(...d.subarray(8, 20)).replace(/\0.*$/s, ""),
  rename: (d, n) => { const s = n.toUpperCase().replace(/[^ -~]/g, "").slice(0, 12); for (let i = 0; i < 12; i++) d[8 + i] = s.charCodeAt(i) || 0; },
  get: (d, i) => new DataView(d.buffer, d.byteOffset).getInt16(24 + 2 * i, true),
  put: (d, i, v) => new DataView(d.buffer, d.byteOffset).setInt16(24 + 2 * i, v, true),
};
