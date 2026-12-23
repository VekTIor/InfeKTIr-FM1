// SPDX-License-Identifier: GPL-3.0-only
// The app's part of the emulator's worklet (fm1-base web/emu/worklet.js loads it first): SysEx frames from the page to
// the app (web.c). The page posts { type: "app", cmd: "sx", id, frames: [Uint8Array: the bytes between F0 and F7] };
// answered { type: "app", cmd: "sx", id, taken } (the frames the app took). And a wavetable (the S3 variant, synth.h
// SY_TI_WT): { type: "app", cmd: "wt", id, table, n, len, data: Float32Array of n frames of len samples }; answered
// { type: "app", cmd: "wt", id, ok, cleared } (cleared: the tables before it had to go to make room).
globalThis.fm1App = {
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
