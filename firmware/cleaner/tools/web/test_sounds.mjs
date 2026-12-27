// SPDX-License-Identifier: GPL-3.0-only
// InfeKTIr-FM1 1.0.17: the sounds put on after an install (make_page.py sounds()), in Chromium (Playwright) with the simulated FM-1 of
// test_factory.mjs through the whole install: test_sounds.mjs PAGE.html (made with --fwsc and --demo)
import { createRequire } from "node:module"; import { pathToFileURL, fileURLToPath } from "node:url"; import { readFileSync } from "node:fs";
const { chromium } = createRequire(process.cwd() + "/")("playwright"), page0 = process.argv[2];
const src = readFileSync(fileURLToPath(new URL("./test_factory.mjs", import.meta.url)), "utf8");
let cls = src.slice(src.indexOf("class FakeFM1"), src.indexOf("function open(file, dev)"));
cls = cls.replace('for (const k of [0, 3, 7]) this.banks[0].set(k, "OWN " + String(k).padStart(3, "0"));', "").replace('this.banks[2].set(5, "KEEP C006");', "")
  .replace('} else if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x49 && m[3] === 0x58) {', `} else if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x49 && m[3] === 0x58 && m[4] >= 2 && m[4] <= 4) {
      const bu = (...a) => this.tx([0xF0, 0x7D, 0x42, 0x55, ...a, 0xF7]);
      if (m[4] === 2) { this.ops.push(["tix", m[5], m[6]]); bu(0x56, m[5], m[6], 0); }
      else if (m[4] === 3) { this.ops.push(["frame"]); bu(0x57, m[5], m[6], 0); }
      else { const b = [3, m[5], m[6], ...new Array(160).fill(0)]; this.tx([0xF0, 0x7D, 0x49, 0x58, ...b, b.reduce((x, y) => x + y, 0) & 127, 0xF7]); bu(0x57, m[5], m[6], 0); }
    } else if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x49 && m[3] === 0x58) {`);
// (1.0.19) the melodies: remote.c 07, 08, 0A, 0B, as the firmware answers them (a pattern in use refused)
cls = cls.replace('} else if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x49 && m[3] === 0x58 && m[4] >= 2', `} else if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x52 && m[3] === 0x45) {
      if (this.old19) return;
      const T = (this.tn = this.tn || { a: new Map(), d: new Map(), s: new Map() }), re = (...x) => this.tx([0xF0, 0x7D, 0x52, 0x45, ...x, 0xF7]), c = m[4], k = m[5];
      if (c === 0x0A) { const f = new Array(11).fill(0); for (const x of T.a.keys()) f[(x / 7) | 0] |= 1 << x % 7; for (const x of T.d.keys()) f[5 + ((x / 7) | 0)] |= 1 << x % 7; for (const x of T.s.keys()) f[8 + ((x / 7) | 0)] |= 1 << x % 7; re(0x4E, ...f); }
      else if (c === 0x0B) { const M = k ? T.d : T.a, x = m[6]; if (M.has(x)) { re(0x4F, k, x, 6); return; } if (this.failAt === this.ops.filter((o) => o[0] === "pat").length) { re(0x4F, k, x, 3); return; } M.set(x, m.slice(7, -1)); this.ops.push(["pat", k, x]); re(0x4F, k, x, 0); }
      else if (c === 7) { const r = T.s.get(k); if (r) re(0x47, k, 0, 1, 64, ...r, ...new Array(8).fill(65)); else re(0x47, k, 1); }
      else if (c === 8) { T.s.set(k, m.slice(6, -1)); this.ops.push(["set", k]); re(0x4C, k, 0); }
    } else if (m[0] === 0xF0 && m[1] === 0x7D && m[2] === 0x49 && m[3] === 0x58 && m[4] >= 2`);
let bad = 0; const check = (w, ok, more = "") => { console.log((ok ? "ok   " : "FAIL ") + w + (ok ? "" : "  " + more)); if (!ok) bad++; };
const one = (k, nm) => { const f = new Uint8Array(267), d = new Uint8Array(256).fill(1); [...nm.padEnd(10)].forEach((c, i) => (d[240 + i] = c.charCodeAt(0))); f.set([0xF0, 0, 0x20, 0x33, 1, 0, 0x10, 1, k % 128]); f.set(d, 9); let s = 0; for (let i = 5; i < 265; i++) s += f[i]; f[265] = s & 127; f[266] = 0xF7; return Buffer.from(f); };
const browser = await chromium.launch();
async function install(what, { have = [], pick = null, file = null, off = false, used = null, untick = false, setup = "" }) {
  const page = await (await browser.newContext({ viewport: { width: 1100, height: 950 } })).newPage(), errs = [];
  page.on("pageerror", (e) => errs.push(e.message));
  await page.route("https://vektior.github.io/**", (r) => r.abort());
  await page.addInitScript(`${cls}\nwindow.__dev = new FakeFM1("InfeKTIr-FM1", "FM-1_016"); for (const [b, s, n] of ${JSON.stringify(have)}) __dev.banks[b].set(s, n);
    __dev.plan = ["ota-FM-1_1", "@ID@"]; navigator.requestMIDIAccess = async () => __dev.access; window.confirm = () => true; ${setup}
    if (${JSON.stringify(used)}) { const u = ${JSON.stringify(used)}; __dev.tn = { a: new Map(u.a.map((x) => [x, "MINE"])), d: new Map(u.d.map((x) => [x, "MINE"])), s: new Map(u.s.map((x) => [x, new Array(220).fill(0)])) }; }`);
  await page.goto(pathToFileURL(page0).href);
  await page.waitForFunction(() => !document.querySelector("#i-go").disabled);
  await page.evaluate(() => { __dev.plan[1] = window.infekt.I.product; });
  if (file) { await page.setInputFiles("#i-sndfile", file); await page.waitForTimeout(400); }
  if (pick) await page.check(pick);
  if (untick) await page.uncheck("#i-tunes");
  if (what === "shot") await page.screenshot({ path: "/tmp/snd.png" });
  await page.click("#d-connect"); await page.waitForTimeout(700);
  await page.click("#i-go"); await page.waitForTimeout(300);
  await page.check("#i-confirm input[type=checkbox]"); await page.click("#i-confirmgo");
  const done = await page.waitForFunction(() => { const c = document.querySelector("#i-waitgo"); return c && !c.hidden; }, null, { timeout: 60000 }).then(() => true, () => false);
  const r = await page.evaluate(() => ({ st: document.querySelector("#i-status").textContent, banks: __dev.banks.slice(0, 4).map((b) => [...b.entries()]), ops: __dev.ops.map((o) => o[0]), tn: __dev.tn ? { a: [...__dev.tn.a.entries()], d: [...__dev.tn.d.entries()], s: [...__dev.tn.s.entries()] } : null, sent: __dev.sent.filter((m) => m[0] === 0xF0 && (m[1] === 0x7D || m[1] === 0) && m.length < 1200) }));
  await page.close();
  return { ...r, done, errs };
}
const nm = (r, b) => r.banks[b].sort((x, y) => x[0] - y[0]).map(([s, n]) => s + ":" + n).join(" ");
let r = await install("shot", {});
check("an empty FM-1: the eight demo sounds in bank A", r.done && r.banks[0].length === 9 && / 8:TRANCEBASS$/.test(nm(r, 0)) && /^0:HYPERPAD 1:HYPERLEAD 2:TRANCELEAD/.test(nm(r, 0)) && !r.banks[1].length, r.st + " | " + nm(r, 0)); console.log("     " + r.st);
check("their melodies: 21 patterns, 3 drum patterns, 8 sets", r.tn && r.tn.a.length === 21 && r.tn.d.length === 3 && r.tn.s.length === 8 && /8 melodies are/.test(r.st), JSON.stringify(r.tn && [r.tn.a.length, r.tn.d.length, r.tn.s.length]));
if (process.argv[3]) { const { writeFileSync } = await import("node:fs"); writeFileSync(process.argv[3], Buffer.concat(r.sent.map((m) => Buffer.from(m)))); }
check("no script errors", !r.errs.length, r.errs.join("; "));
r = await install("", { have: [[0, 4, "MINE"], [2, 0, "MINE TOO"]] });
check("an FM-1 with patches: nothing written", r.done && nm(r, 0) === "4:MINE" && nm(r, 2) === "0:MINE TOO" && !r.banks[1].length && !r.ops.includes("arm"), r.st + nm(r, 1)); console.log("     " + r.st);
r = await install("", { have: [[0, 4, "MINE"]], file: { name: "my.syx", mimeType: "application/octet-stream", buffer: Buffer.concat(Array.from({ length: 130 }, (_, k) => one(k, "P" + k))) } });
check("the player's own 130: banks B and C, bank A as it was", r.done && nm(r, 0) === "4:MINE" && r.banks[1].length === 128 && r.banks[2].length === 2 && nm(r, 2) === "0:P128 1:P129", r.st + " | " + r.banks.map((b) => b.length)); console.log("     " + r.st);
r = await install("", { used: { a: [0, 5, 31], d: [0], s: [0, 3] } });
check("patterns and sets in use: as they were, the melodies in the others", r.tn.a.length === 24 && r.tn.a.filter((x) => x[1] === "MINE").map((x) => x[0]).join() === "0,5,31" && r.tn.d.length === 4 && r.tn.s.length === 10, r.st); console.log("     " + r.st);
r = await install("", { used: { a: [...Array(24).keys()], d: [], s: [] } });
check("eight patterns left: the seven small melodies, the track said to have no room", r.tn.a.length === 31 && r.tn.s.length === 7 && /No room for one melody/.test(r.st), r.st); console.log("     " + r.st);
r = await install("", { untick: true });
check("melodies not wanted: sounds only", r.banks[0].length === 9 && !r.tn, r.st);
const D8 = ["HYPERPAD", "HYPERLEAD", "TRANCELEAD", "GLASS WALK", "CHOIR ROOM", "ACID LINE", "SOLID BASS", "VOWEL MOVE"];
r = await install("", { have: [...D8.map((n, k) => [1, k, n]), [1, 8, "MINE"], [0, 0, "MINE A"]] });
check("the eight of 1.0.17 there: the bass into a free slot, the melodies", r.done && nm(r, 0) === "0:MINE A" && r.banks[1].length === 10 && /8:MINE 9:TRANCEBASS$/.test(nm(r, 1)) && r.tn.s.length === 8 && r.tn.a.length === 21, r.st + nm(r, 1)); console.log("     " + r.st);
r = await install("", { setup: "__dev.failAt = 3;" });
check("a pattern refused: said, no set for it", r.tn.s.length === 2 - 0 && /did not take/.test(r.st), r.st + r.tn.s.length); console.log("     " + r.st);
r = await install("", { pick: "#i-sndno" });
check("nothing chosen: nothing written", r.done && r.banks.every((b) => !b.length), r.st); console.log("     " + r.st);
r = await install("", { have: [0, 1, 2, 3].map((b) => [b, 0, "FULL"]), file: { name: "my.syx", mimeType: "application/octet-stream", buffer: one(0, "NEW") } });
check("own patches and no empty bank: said, nothing lost", r.banks.every((b) => b.length === 1 && b[0][1] === "FULL"), r.st); console.log("     " + r.st);
await browser.close(); console.log(bad ? bad + " FAILED" : "all ok"); process.exit(bad ? 1 : 0);
