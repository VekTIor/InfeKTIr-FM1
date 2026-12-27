// SPDX-License-Identifier: GPL-3.0-only
// InfeKTIr-FM1: the patch organizer sends the tables its patches play, in Chromium (Playwright) with a simulated FM-1
// that keeps patches and frames: singles of the bigger model (made up) from a local bank to the FM-1; the example set
// answered by the test. A second argument gives the simulated firmware (default 2005010016). test_org_tables.mjs PAGE.html (the page as made: make_page.py --brand infektir)
import { createRequire } from "node:module";
import { pathToFileURL } from "node:url";
import { deflateSync } from "node:zlib";
const { chromium } = createRequire(process.cwd() + "/")("playwright");
const html = process.argv[2], fw = process.argv[3] || "2005010016", hi = +fw >= 2005010016; let bad = 0;   // (fw: the simulated firmware)
const check = (what, ok, more = "") => { console.log((ok ? "ok   " : "FAIL ") + what + (ok ? "" : " " + more)); if (!ok) bad++; };
const FAKE = () => {
  class F {
    constructor() {
      this.log = []; this.frames = new Map(); this.armed = -1; this.n = 0; this.banks = Array.from({ length: 4 }, () => new Map());
      const p = (io) => ({ name: "InfeKTIr-FM1", state: "connected", connection: "closed", open: async () => {}, close: async () => {}, ...io });
      this.input = p({ onmidimessage: null }); this.output = p({ send: (m) => this.rx(Array.from(m)) });
      this.access = { inputs: new Map([["i", this.input]]), outputs: new Map([["o", this.output]]), onstatechange: null, sysexEnabled: true };
    }
    tx(b) { setTimeout(() => { const e = { data: Uint8Array.from(b) }; if (this.input.onmidimessage) this.input.onmidimessage(e); }, 1); }
    rx(m) {
      const bu = (...a) => this.tx([0xF0, 0x7D, 0x42, 0x55, ...a, 0xF7]);
      if (m.join() === FW.HS_QUERY.join()) { const t = [..."FM-1_" + window.__fw].map((c) => c.charCodeAt(0)); this.tx([0xF0, ...FW.pack7([0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)]), 0xF7]); return; }
      if (m[1] === 0x7D && m[2] === 0x42) {
        const c = m[4];
        if (c === 1) bu(0x41, 4);
        else if (c === 2) { this.armed = m[5]; this.n = 0; this.log.push("arm " + m[5]); bu(0x42, m[5], 0); }
        else if (c === 3 || c === 4) { this.log.push("end"); bu(0x43, Math.max(this.armed, 0), 0, this.n, 0); this.armed = -1; }
        else if (c === 7) { const b = m[5]; if (!this.banks[b]) { bu(0x54, b, 0, 2); return; }
          for (let part = 0; part < 4; part++) { const e = []; for (let k = 0; k < 32; k++) { const p = this.banks[b].get(part * 32 + k); e.push(p ? 1 : 0, ...(p ? p.data.slice(240, 250) : new Array(10).fill(0))); } bu(0x54, b, part, 0, ...e); } }
      } else if (m.length === 267 && m[1] === 0) {
        if (this.armed >= 0) { this.banks[this.armed].set(m[8], { data: m.slice(9, 265) }); this.n++; this.log.push("single " + m[8]); }
        bu(0x50, m[8], 0, this.armed >= 0 ? this.armed + 1 : 0);
      } else if (m[1] === 0x7D && m[2] === 0x49 && m[3] === 0x58) {
        if (m[4] === 2) { this.log.push("tix"); bu(0x56, m[5], m[6], 0); }
        else if (m[4] === 3) { this.frames.set(m[5] << 7 | m[6], m.slice(7, m.length - 2)); this.log.push("frame"); bu(0x57, m[5], m[6], 0); }
        else if (m[4] === 4) { const f = this.frames.get(m[5] << 7 | m[6]) || new Array(160).fill(0), b = [3, m[5], m[6], ...f]; this.tx([0xF0, 0x7D, 0x49, 0x58, ...b, b.reduce((x, y) => x + y, 0) & 127, 0xF7]); bu(0x57, m[5], m[6], 0); }
      }
    }
  }
  window.__fake = new F(); navigator.requestMIDIAccess = async () => window.__fake.access; window.confirm = () => true;
};
// a made-up single of the bigger model: osc 1 / osc 2 models and tables
function big(nm, prog, m1, t1, m2, t2, shift) {
  const f = new Uint8Array(524), d = new Uint8Array(256), b = new Uint8Array(256);
  [...nm.padEnd(10)].forEach((c, i) => (d[240 + i] = c.charCodeAt(0))); d[0] = 8; d[19] = t1; d[24] = t2; d[36] = 64; b[30] = m1; b[35] = m2; b[42] = shift; b[62] = shift;
  f.set([0xF0, 0, 0x20, 0x33, 1, 0, 0x10, 1, prog]); f.set(d, 9); f.set(b, 266); f[523] = 0xF7;
  let s = 0; for (let i = 5; i < 265; i++) s += f[i]; f[265] = s & 127; return f;
}
const file = Buffer.concat([big("TABLE A", 0, 2, 5, 0, 0, 64), big("FORMANT B", 1, 0, 0, 7, 7, 70), big("PLAIN C", 2, 0, 0, 0, 0, 64)].map((x) => Buffer.from(x)));
const tab = (h, peak) => { const n = 4, len = 256, s = new Int16Array(n * len); for (let k = 0; k < n; k++) for (let i = 0; i < len; i++) s[k * len + i] = 32000 * Math.sin(2 * Math.PI * (h + k) * i / len); return { n, len, peak, b64: deflateSync(Buffer.from(s.buffer)).toString("base64") }; };
const pack = JSON.stringify({ t: { 5: tab(1, 1), 7: tab(3, 2) } });

const browser = await chromium.launch(), page = await (await browser.newContext({ viewport: { width: 1360, height: 1000 } })).newPage(), errs = []; let asked = 0;
page.on("pageerror", (e) => errs.push(e.message));
await page.route("https://vektior.github.io/**", (r) => { asked++; return r.fulfill({ status: 200, body: pack, headers: { "content-type": "application/json", "access-control-allow-origin": "*" } }); });
await page.addInitScript(`window.__fw = "${fw}"`); await page.addInitScript(FAKE); await page.goto(pathToFileURL(html).href + "#patches");
const until = async (f, ms = 15000) => { try { await page.waitForFunction(f, null, { timeout: ms }); return true; } catch (_) { return false; } };
const row = (sd, i) => `#org-${sd === "L" ? "llist" : "dlist"} .orow[data-i="${i}"]`;
await page.click("#d-connect"); check("connected", await until(() => window.infekt.DEV.state === "ok" && window.infekt.bk.link && window.infekt.bk.link.ver === 4));
await page.click("#org-open"); await until(() => window.infekt.org.DB.banks.slice(0, 4).every((b) => b.read));
await page.setInputFiles("#org-lfile", [{ name: "ti.syx", mimeType: "application/octet-stream", buffer: file }]);
await until(() => window.infekt.org.LB.banks.length === 1);
await page.click(row("L", 0)); await page.click(row("L", 2), { modifiers: ["Shift"] }); await page.click(row("D", 10)); await page.click("#org-toR");
const send = async () => { await page.evaluate(() => { window.__fake.log = []; }); await page.click("#org-dwrite"); await page.waitForTimeout(200); if (await page.isVisible("#org-confirmyes")) await page.click("#org-confirmyes");
  const ok = await until(() => window.__fake.log.includes("end")); await page.waitForTimeout(600); return ok; };
check("written", await send());
let r = await page.evaluate(() => ({ log: window.__fake.log, p: [10, 11, 12].map((s) => { const x = window.__fake.banks[0].get(s); return x && x.data; }), f: [...window.__fake.frames.keys()].sort((a, b) => a - b) }));
const nf = r.log.filter((x) => x === "frame").length;
check("the example set fetched by itself, once", asked === 1, "asked " + asked);
check("two tables of 4 frames and the list, before the bank is armed", nf === 11 && r.f.slice(0, 8).join() === "0,1,2,3,4,5,6,7" && r.log.lastIndexOf("frame") < r.log.findIndex((x) => /^arm/.test(x)), nf + " " + r.f);
const [a, b, c] = r.p;
check("osc 1's table: the patch points at its frames (64), 4 of them", a && (a[190] & 32) !== 0 && a[19] === 64 && (a[151] & 31) === 4 && a[152] === 0, a && [a[190], a[19], a[151], a[152]].join());
check("osc 2's formant: its frames (68), the model and the shift", b && (b[191] & 64) !== 0 && b[24] === 68 && (b[152] & 31) === 4 && b[151] === 7 && b[23] === 70, b && [b[191], b[24], b[152], b[151], b[23]].join());
check("a patch without a table: as it is", c && (c[190] & 32) === 0 && (c[191] & 64) === 0);
// a copy within the FM-1 (read from it or known): the same bytes; the tables not sent again
await page.click(row("L", 0)); await page.click(row("D", 40)); await page.click("#org-toR"); await send();
r = await page.evaluate(() => ({ n: window.__fake.log.filter((x) => x === "frame").length, p: window.__fake.banks[0].get(40).data, q: window.__fake.banks[0].get(10).data }));
check("the same patch to another slot: no table sent again, the same bytes", r.n === 0 && r.p.join() === r.q.join() && asked === 1, r.n + " frames");

// the frames' form, and the list's; then a list of before 1.0.16 on a newer firmware: the example button writes the
// tables again where they are, so that the patches pointing at them stay right
const form = () => page.evaluate(() => { const g = (k) => window.WVX.unpack7(window.__fake.frames.get(k), 140); return { m: [...Array(8).keys()].map((k) => g(k)[11]), d: Array.from(g(375).slice(0, 11)) }; });
await page.evaluate(() => { window.WVX = WV; });
let q = await form(); const list = q.d.slice(2).join();
check("the frames in the form this firmware plays, and the list's mark", q.m.every((x) => x === (hi ? 0xC9 : 0xC8)) && q.d[1] === (hi ? 0x33 : 0x32), JSON.stringify(q));
if (hi) {
  await page.evaluate(() => { const f = window.__fake.frames, r = Array.from(WV.unpack7(f.get(375), 140)); r[1] = 0x32; f.set(375, Array.from(WV.pack7(r))); for (let k = 0; k < 8; k++) f.set(k, Array.from(WV.pack7(new Array(140).fill(0)))); window.infekt.bk.wtl.WTL.dir = null; window.__fake.log = []; });
  await page.evaluate(() => { document.querySelector("#w-wtexample").click(); }); await until(() => window.__fake.log.filter((x) => x === "frame").length >= 11); await page.waitForTimeout(300);
  q = await form();
  check("tables from before 1.0.16: written again in place by the example button, the list as it was", q.m.every((x) => x === 0xC9) && q.d[1] === 0x33 && q.d.slice(2).join() === list, JSON.stringify(q) + " " + list);
}
check("no script errors", !errs.length, errs.join("; "));
await browser.close(); console.log(bad ? bad + " FAILED" : "all ok"); process.exit(bad ? 1 : 0);
