// A tiny player for trying the firmware on a computer with Node. Copyright (c) 2026 FMM. MIT, see LICENSE.
import fs from 'node:fs';
export class Box {
  constructor(file, app = true) {
    this.x = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(file)), {}).exports; this.m = this.x.memory;
    const x = this.x, core = x.rfm1_get(6); x.rfm1_init(0); this.panel = this.u32(core + x.rfm1_layout(30)); this.at = i => this.panel + x.rfm1_layout(i);
    this.out = x.rfm1_alloc(512); this.told = app ? x.rfm1_readout() : 0; this.frames = 0; this.ms = 0;
  }
  u32(at) { return new DataView(this.m.buffer).getUint32(at, true); } i32(at, v) { new DataView(this.m.buffer).setInt32(at, v, true); }
  text(at) { const b = new Uint8Array(this.m.buffer); let s = ''; while (at && b[at]) s += String.fromCharCode(b[at++]); return s; }
  run(ms, take) { for (const end = this.frames + ms * 44.1; this.frames < end;) { const due = (this.frames + 128) * 1000 / 44100; for (; this.ms < due; ++this.ms) { this.x.rfm1_tick(this.ms); this.ms % 15 ? this.x.rfm1_idle() : this.x.rfm1_frame(); } this.x.rfm1_audio(this.out, 128); if (take) take(new Int16Array(this.m.buffer, this.out, 256)); this.frames += 128; } }
  midi(s, a, b) { this.x.rfm1_midi_in((s >> 4 | s << 8 | a << 16 | b << 24) >>> 0); } // buttons and knobs by their name (FX 0 ... OCT+ 13, SELECT 0 ... K4 6); the file says where each one is, or, as some players do, the usual places are taken for granted
  usual = null; place(i, knob) { return this.usual ? this.usual[knob ? 1 : 0][i] : new Int8Array(this.m.buffer, this.at(knob ? 14 : 13), 14)[i]; }
  turn(k, n) { this.i32(this.at(5) + 4 * this.place(k, true), n); } button(i, down) { this.i32(this.at(2), down ? 1 << this.place(i) : 0); }
  said() { const d = new DataView(this.m.buffer, this.told); return [d.getUint32(4, true), d.getInt8(8), d.getInt16(12, true), this.text(this.told + 14), this.text(this.told + 31)]; }
  screen() { return new Uint8Array(this.m.buffer, this.at(11), 115200).slice(); }
}
