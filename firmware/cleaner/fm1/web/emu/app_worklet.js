// SPDX-License-Identifier: GPL-3.0-only
// The app's part of the emulator's worklet (fm1-base web/emu/worklet.js loads it first): SysEx frames from the page to
// the app (web.c). The page posts { type: "app", cmd: "sx", id, frames: [Uint8Array: the bytes between F0 and F7] };
// answered { type: "app", cmd: "sx", id, taken } (the frames the app took). And a wavetable (the S3 variant, synth.h
// SY_TI_WT): { type: "app", cmd: "wt", id, table, n, len, data: Float32Array of n frames of len samples }; answered
// { type: "app", cmd: "wt", id, ok, cleared } (cleared: the tables before it had to go to make room).
globalThis.fm1App = {
  process(fm1) {
    const q = this.seq;
    if (!q || !fm1.ex.web_midi_in) return;
    while (q.i < q.ev.length && q.ev[q.i][0] <= q.t) {
      const p = q.ev[q.i++][1], st = p >> 12 & 15, n = (p >> 16 & 127) | (p >> 8 & 15) << 8;   // (a note with its channel)
      if (st === 9) q.on.add(n); else if (st === 8) q.on.delete(n);
      fm1.ex.web_midi_in(0, p);
    }
    q.t += 128;
    if (q.t >= q.len) { q.t -= q.len; q.i = 0; }
  },
  message(fm1, m) {
    const ex = fm1.ex;
    if (m.cmd === "wt") {
      let ok = false, cleared = false;
      if (ex.web_wt_put && m.data.length === m.n * m.len && m.data.length <= 160 * 2048) {
        const put = () => { new Float32Array(fm1.mem.buffer, ex.web_wt_buf(), m.data.length).set(m.data); return ex.web_wt_put(m.table, m.n, m.len) === 0; };
        ok = put();
        if (!ok) { ex.web_wt_clear(); cleared = true; ok = put(); }
      }
      fm1.port.postMessage({ type: "app", cmd: "wt", id: m.id, ok, cleared });
      return;
    }
    if (m.cmd === "multi") {            // (the two parts: web.c web_multi, web_part)
      if (m.mode !== undefined && ex.web_multi) ex.web_multi(m.mode);
      if (m.part !== undefined && ex.web_part) ex.web_part(m.part);
      return;
    }
    if (m.cmd === "seq") {              // (the Live page's phrases) ev: [frame, USB-MIDI packet] in order, len frames, round and round; ev null: stop
      const on = (this.seq && this.seq.on) || new Set();
      for (const n of on) ex.web_midi_in(0, 0x08 | (0x80 | n >> 8) << 8 | (n & 127) << 16);
      if (this.seq && this.seq.pump) ex.web_midi_in(0, 0x0B | 0xB0 << 8 | 7 << 16 | 127 << 24);   // (the part's volume back up)
      this.seq = m.ev && m.ev.length ? { ev: m.ev, len: m.len, t: -Math.round(m.wait || 0), i: 0, on: new Set(), pump: m.ev.some((e) => (e[1] & 0x7FFFFF) === (0x0B | 0xB0 << 8 | 7 << 16)) } : null;
      return;
    }
    if (m.cmd !== "sx") return;
    let taken = 0;
    if (ex.web_app_sx)
      for (const f of m.frames) {
        if (!f.length || f.length > 1024) continue;
        new Uint8Array(fm1.mem.buffer, ex.web_app_sx_buf(), f.length).set(f);
        taken += ex.web_app_sx(f.length);
      }
    fm1.port.postMessage({ type: "app", cmd: "sx", id: m.id, taken });
  },
};
