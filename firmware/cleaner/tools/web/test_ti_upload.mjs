// SPDX-License-Identifier: GPL-3.0-only
// InfeKTIr-FM1: the page's patch core on a made-up single of the bigger model (its conversion with the FM-1's
// capabilities, tiMap) and the frames of a bank upload with it, as the page sends them (the singles, the page C
// frames, the end): test_ti_upload.mjs OUT.syx writes them for the firmware's host simulator (wsxf: tests/ti_upload.txt)
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import vm from "node:vm";
const here = fileURLToPath(new URL(".", import.meta.url));
const html = readFileSync(here + "infekt-fm1.html", "utf8");
const ctx = { module: { exports: {} } };
vm.runInNewContext(html.match(/<script id="bankcore">([\s\S]*?)<\/script>/)[1], ctx);
const C = ctx.module.exports;
let bad = 0;
const check = (what, ok) => { console.log((ok ? "ok   " : "FAIL ") + what); if (!ok) bad++; };
const d1 = new Uint8Array(256);
[..."TI TEST   "].forEach((c, i) => (d1[240 + i] = c.charCodeAt(0)));
Object.assign(d1, { 0: 8, 40: 77, 103: 3, 104: 100, 105: 5, 107: 60, 108: 60, 50: 90, [128 + 100]: 12, [128 + 103]: 38, [128 + 104]: 24, [128 + 105]: 100 });
const b2 = new Uint8Array(256);
Object.assign(b2, { 30: 1, 35: 2, 26: 5, 72: 80, 80: 11, 81: 12, 82: 13, 83: 14, 84: 15, 96: 24, 97: 100, 19: 3, 20: 100, 1: 1, 2: 90, 10: 2 });
const f = new Uint8Array(524);
f.set([0xF0, 0, 0x20, 0x33, 0x01, 0, 0x10, 1, 0]); f.set(d1, 9); f.set(b2, 266); f[523] = 0xF7;
let s = 0; for (let i = 5; i < 265; i++) s += f[i];
f[265] = s & 0x7F;
const p = C.parseFile(f, "t.syx").singles[0], c = p.data;
check("converted, with its page C bytes", p.conv && p.tix && p.tix.length === 28 && p.tix[0] === 11 && p.tix[4] === 15 && p.tix[16] === 24 && p.tix[17] === 100);
check("HyperSaw on osc 1 alone and the reverb (from 1.0.9: B 62 bit 1, its send 90); no table bits (the FM-1's tables are WTL's), no tape (the single has a classic delay); the filter bank's bytes (the vowel, mix 100)", c[128 + 62] === 3 && c[128 + 63] === 0 && c[128 + 29] === 3 && c[128 + 37] === 100 && c[128 + 28] === 90 && c[128 + 20] === 0);
{ // an export and back: the single as it is on the FM-1 (its bytes, its page C), a second one without page C bytes
  const q = Uint8Array.from(c); q[240] = 0x51;
  const fr = C.exportFrames([{ data: c, x: null, tix: p.tix, prog: 5, bank: 1 }, { data: q, x: null, tix: null, prog: 6, bank: 1 }]);
  check("an export: every single followed by its page C frame", fr.length === 4 && fr[1].length === 37 && C.tixOf(fr[1]).prog === 5 && C.tixOf(fr[3]).tix.every((v) => !v));
  for (const file of [C.syxOf(fr), C.midOf(fr)]) {
    const r = C.parseFile(file, "x");
    check("read back: both singles, nothing left over, the bytes and the page C bytes as exported",
          r.singles.length === 2 && r.other === 0 && r.singles[0].ours && r.singles[0].data.every((v, i) => v === c[i]) && r.singles[0].tix.every((v, i) => v === p.tix[i])
          && r.singles[1].data.every((v, i) => v === q[i]) && r.singles[0].prog === 5);
  }
  const cf = C.exportFrames([{ data: c, x: null, tix: p.tix, prog: 5, bank: 1 }], { compat: true });
  check("the compatible format: the single alone", cf.length === 1);
}
check("the notes name what is not played", p.notes.some((n) => /osc 2 wavetable: played as the classic/.test(n)));
check("chorus type hyper: its mix from Mix 2", c[103] === 3 && c[105] === 100);
check("character type 5, the ring modulator's volume, the distortion's mix", c[128 + 98] === 112 && c[128 + 97] === 5 && c[38] === 90 && c[128 + 59] === 127 - 80);
const cl = new Uint8Array(256);
[..."CLASSIC   "].forEach((ch, i) => (cl[240 + i] = ch.charCodeAt(0)));
Object.assign(cl, { 40: 33, 1: 9, 103: 4, [128 + 62]: 1, [128 + 98]: 120 });
const q = C.parseFile(C.buildSingle(cl, 1), "c.syx").singles[0];
check("a classic single: the borrowed bytes cleared, the boost's tune held, no page C bytes", !q.conv && q.data[1] === 0 && q.data[103] === 0 && q.data[128 + 62] === 0 && q.data[128 + 98] === 111 && !q.tix);
const fr = [C.buMsg(C.BU.ARM, 0, 0, 2), C.buildSingle(p.data, 0), C.buildSingle(q.data, 1), C.tixFrame(p.tix, 0, 0), C.tixFrame(q.tix, 0, 1), C.buMsg(C.BU.END), C.tixFrame(null, 0x7E, 0)];
if (process.argv[2]) writeFileSync(process.argv[2], Buffer.concat(fr.map((x) => Buffer.from(x))));
console.log(bad ? bad + " FAILED" : "all ok");
process.exit(bad ? 1 : 0);
