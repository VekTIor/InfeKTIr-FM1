// SPDX-License-Identifier: GPL-3.0-only
// wasm_render.mjs APP.wasm SCRIPT.txt OUT.f32: the browser emulator's app.wasm run without a browser, as its worklet
// runs it: the host script's "wait MS", "midi S D1 D2" (hex), "wav" (start keeping the output) and "wavstop" lines;
// the kept output as interleaved stereo float32 (44.1 kHz). For comparing a web build with the host simulator's WAV.
import { readFileSync, writeFileSync } from "node:fs";
const [wasmPath, scriptPath, outPath] = process.argv.slice(2);
let mem, t = 0n;
const wasi = {
  clock_time_get: (id, prec, out) => { new DataView(mem.buffer).setBigUint64(out, t, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; },
  proc_exit: () => {},
};
const stub = new Proxy(wasi, { get: (o, k) => (k in o ? o[k] : () => 0) });
const env = new Proxy({}, { get: () => () => 0 });
const { instance } = await WebAssembly.instantiate(readFileSync(wasmPath), { wasi_snapshot_preview1: stub, env });
const ex = instance.exports;
mem = ex.memory;
if (ex._initialize) ex._initialize();
ex.web_master(2048);   // (the host simulator's MASTER)
ex.web_boot();
const kept = [];
let keep = false, frac = 0;
const run = (ms) => {
  let n = ms * 44.1 + frac;
  frac = n - Math.floor(n); n = Math.floor(n);
  while (n > 0) {
    const k = Math.min(n, 128);
    ex.web_render(k);
    t += BigInt(Math.round(k / 44100 * 1e9));
    if (keep) {
      const l = new Float32Array(mem.buffer, ex.web_out_l(), k), r = new Float32Array(mem.buffer, ex.web_out_r(), k);
      for (let i = 0; i < k; i++) kept.push(l[i], r[i]);
    }
    n -= k;
  }
};
for (const line of readFileSync(scriptPath, "utf8").split("\n")) {
  const [cmd, a, b, c] = line.trim().split(/\s+/);
  if (cmd === "wait") run(+a);
  else if (cmd === "midi") { const st = parseInt(a, 16); ex.web_midi_in(0, ((st >> 4) | (st << 8) | (parseInt(b, 16) << 16) | (parseInt(c, 16) << 24)) >>> 0); }   // a USB-MIDI packet on PORT_USB
  else if (cmd === "wav") keep = true;
  else if (cmd === "wavstop") keep = false;
}
writeFileSync(outPath, Buffer.from(Float32Array.from(kept).buffer));
console.log(`${kept.length / 2} frames kept, memory ${mem.buffer.byteLength} B`);
