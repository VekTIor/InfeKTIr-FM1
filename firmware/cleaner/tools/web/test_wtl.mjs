// SPDX-License-Identifier: GPL-3.0-only
// InfeKTIr-FM1: a table of the player's file as the page sends it (the wave core's harmonics and record, the frames'
// messages, the list): test_wtl.mjs PACK.json TABLE OUT.syx -> the frames for the firmware's host simulator (wsxf)
import { readFileSync, writeFileSync } from "node:fs";
import { inflateSync } from "node:zlib";
import { fileURLToPath } from "node:url";
import vm from "node:vm";
const here = fileURLToPath(new URL(".", import.meta.url));
const html = readFileSync(here + "infekt-fm1.html", "utf8");
const ctx = { module: { exports: {} } };
vm.runInNewContext(html.match(/<script id="wavecore">([\s\S]*?)<\/script>/)[1], ctx);
const WV = ctx.module.exports;
const pack = JSON.parse(readFileSync(process.argv[2], "utf8")), t = process.argv[3], e = pack.t[t];
const s = new Int16Array(new Uint8Array(inflateSync(Buffer.from(e.b64, "base64"))).buffer);
const fr = Array.from({ length: e.n }, (_, k) => s.subarray(k * e.len, (k + 1) * e.len)), n = Math.min(4, fr.length);
const msg = (cmd, fi, body = []) => { const b = [cmd, fi >> 7, fi & 0x7F, ...body]; return Buffer.from([0xF0, 0x7D, 0x49, 0x58, ...b, b.reduce((x, y) => x + y, 0) & 0x7F, 0xF7]); };
const pk = fr.map((x) => x.reduce((a, v) => Math.max(a, Math.abs(v)), 0)), top = Math.max(1, ...pk), out = [];
for (let j = 0; j < n; j++) {
  const k = Math.round(j * (fr.length - 1) / (n - 1)), hm = WV.harmonics(Array.from(fr[k], (v) => v / 32768));
  const w = WV.record(hm.amp, hm.phs, "T" + t + " " + (j + 1) + "/" + n, 20 * Math.log10(Math.max(pk[k], 1) / top)), rec = new Uint8Array(140);
  rec.set(w.subarray(0, 11)); rec[11] = 0xC8;   // (the short record, as the page's wtlRec)
  for (let q = 0; q < 64; q++) { const a = hm.amp[q] > 0 ? Math.round(255 + 20 * Math.log10(hm.amp[q] / 2) / 0.3) : 0; rec[12 + 2 * q] = Math.max(0, Math.min(255, a)); rec[13 + 2 * q] = Math.round(hm.phs[q] * 256) & 0xFF; }
  if (process.argv[5]) writeFileSync(process.argv[5] + j + ".bin", Buffer.from(w));
  console.log("frame", j, "from", k, "of", fr.length, "record", rec.length, "bytes, strongest harmonics", [...hm.amp].map((a, i) => [a, i + 1]).sort((x, y) => y[0] - x[0]).slice(0, 3).map((x) => x[1]).join(","));
  out.push(msg(3, j, WV.pack7(Array.from(rec))));
}
out.push(Buffer.from([0xF0, 0x7D, 0x49, 0x58, 0x02, 0x7E, 0x00, ...new Array(28).fill(0), 0x00, 0xF7]));
writeFileSync(process.argv[4], Buffer.concat(out));
