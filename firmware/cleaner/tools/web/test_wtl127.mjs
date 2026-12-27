// SPDX-License-Identifier: GPL-3.0-only
// InfeKTIr-FM1 1.0.16: every table's frames as the page packs them (wtlRec127, and wtlRec of before) for the engine's own
// builder: test_wtl127.mjs PACK.json OUTDIR -> frames.bin (per frame: table, frame, the record of 140 bytes twice: C9, C8)
// and truth.bin (127 amplitudes, 32-bit floats: the frame's own x its table's peak); test_wtl127.c reads both
import { readFileSync, writeFileSync } from "node:fs";
import { inflateSync } from "node:zlib";
import { fileURLToPath } from "node:url";
import vm from "node:vm";
const here = fileURLToPath(new URL(".", import.meta.url)), html = readFileSync(here + "infekt-fm1.html", "utf8");
const ctx = { module: { exports: {} } };
vm.runInNewContext(html.match(/<script id="wavecore">([\s\S]*?)<\/script>/)[1], ctx);
const WV = ctx.module.exports, cut = (a, b) => { const i = html.indexOf(a); return html.slice(i, html.indexOf(b, i)); };
const src = "const WTL = { REC: 140 };\n" + cut("  const wtlTrim =", "  // (1.0.16) the record of 127") + cut("  function wtlRec127", "  // whether the FM-1 connected") + "\nout.a = wtlRec; out.b = wtlRec127; out.t = wtlTrim;";
const out = {}; vm.runInNewContext(src, { WV, out, Math, Uint8Array, Float64Array, Array });
const pack = JSON.parse(readFileSync(process.argv[2], "utf8")), F = [], T = [];
for (const [t, e] of Object.entries(pack.t)) {
  const s = new Int16Array(new Uint8Array(inflateSync(Buffer.from(e.b64, "base64"))).buffer), m = Math.min(16, e.n);
  for (let j = 0; j < m; j++) {
    const k = m > 1 ? Math.round(j * (e.n - 1) / (m - 1)) : 0, x = Array.from(s.subarray(k * e.len, (k + 1) * e.len), (v) => v / 32768);
    let h, o; try { h = WV.harmonics(x, 127); o = WV.harmonics(x); } catch (_) { continue; }
    F.push(Buffer.from([+t, k]), Buffer.from(out.b(h, e.peak)), Buffer.from(out.a(o.amp, o.phs, "T", out.t(o, e.peak))));
    T.push(Buffer.from(Float32Array.from(h.amp, (a) => a * h.pk * (e.peak > 0 ? e.peak : 1)).buffer));
  }
}
writeFileSync(process.argv[3] + "/frames.bin", Buffer.concat(F)); writeFileSync(process.argv[3] + "/truth.bin", Buffer.concat(T));
console.log(T.length + " frames");
