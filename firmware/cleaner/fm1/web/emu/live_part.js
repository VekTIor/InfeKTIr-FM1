// SPDX-License-Identifier: GPL-3.0-only
// The Live page's own part (tools/web/make_live_page.py): the demo sounds, a visitor's own file, the wavetables they
// need (the example set beside the site's page), and the talk with the page around it (the site's Live tab).
// LIVE_DEMO: make_demo.mjs's list; LIVE_WV, LIVE_REC: the web page's wave core and wtlRec127.
window.s3AppPart = (() => {
  "use strict";
  const $ = (id) => document.getElementById(id);
  let node = null, ac = null, nextId = 1, file = [], tables = null, room = 0, wrote = new Map();
  const waiting = new Map(), DIR = 375;
  const sx = (frames) => new Promise((res) => {
    const id = nextId++;
    waiting.set(id, res);
    node.port.postMessage({ type: "app", cmd: "sx", id, frames: frames.map((f) => Uint8Array.from(f).subarray(1, f.length - 1)) });
  });
  const say = (t) => { $("live-note").textContent = t; };
  BK.setTiCaps({ fb: 1, tape: 1, rv: 1, wtl: 1 });
  async function pack() {                   // the example set: beside this page, else the site's
    if (tables) return tables;
    for (const u of [...(/^https?:$/.test(location.protocol) ? ["wavetables/example.json"] : []), "https://vektior.github.io/InfeKTIr-FM1/wavetables/example.json"]) {
      try { const r = await fetch(u); if (r.ok) { const p = await r.json(); if (p && p.t) return (tables = p.t); } } catch (_) { /* the next */ }
    }
    return null;
  }
  // table t's frames into the emulator's frame store, once -> { base, n }, or null
  async function table(t) {
    if (wrote.has(t)) return wrote.get(t);
    const T = await pack(), e = T && T[t];
    if (!e) return null;
    const z = Uint8Array.from(atob(e.b64), (c) => c.charCodeAt(0));
    const s = new Int16Array(await new Response(new Blob([z]).stream().pipeThrough(new DecompressionStream("deflate"))).arrayBuffer());
    const n = Math.max(2, Math.min(16, e.n)), out = [];
    if (room + n > DIR) { room = 0; wrote = new Map(); }        // (full: from the start again)
    for (let j = 0; j < n; j++) {
      const k = Math.round(j * (e.n - 1) / (n - 1)), fi = room + j;
      let rec;
      try { rec = LIVE_REC(LIVE_WV.harmonics(Array.from(s.subarray(k * e.len, (k + 1) * e.len), (v) => v / 32768), 127), e.peak); }
      catch (_) { rec = new Uint8Array(140); rec[11] = 0xC8; }
      const b = [3, fi >> 7, fi & 127, ...LIVE_WV.pack7(Array.from(rec))];
      out.push([0xF0, 0x7D, 0x49, 0x58, ...b, b.reduce((x, y) => x + y, 0) & 127, 0xF7]);
    }
    out.push(BK.tixFrame(null, 0x7E, 0));                       // (the store writes them)
    await sx(out);
    const v = { base: room, n };
    wrote.set(t, v); room += n;
    return v;
  }
  function pointed(s, v) {                  // the single's bytes on its table's frames (the web page's wtlData)
    const o = Uint8Array.from(s.data), id = 64 + v.base;
    if (s.wtlo) { o[191] |= 64; o[24] = id & 127; o[152] = v.n | (id >> 7) << 5; }
    else { o[190] |= 32; o[19] = id & 127; o[151] = v.n | (id >> 7) << 5; }
    o[128 + (s.wtlo ? 23 : 24)] = s.wtlm >= 3 && s.wtlm <= 7 ? s.wtlm : 0;
    if (s.wtlm >= 4 && s.wtlm <= 7) o[s.wtlo ? 23 : 18] = s.wtls;
    return o;
  }
  // part B's sound for a demo that has one (b: a single), else the one part alone
  const nap = (ms) => new Promise((r) => setTimeout(r, ms)), two = (o) => node.port.postMessage({ type: "app", cmd: "multi", ...o });
  let multi = false;
  async function second(b) {
    if (!b) { if (multi) { two({ mode: 0 }); multi = false; await nap(60); } return; }
    two({ mode: 3 }); two({ part: 1 }); multi = true;
    await nap(80);
    await sx([BK.buildSingle(b.data, 0x40, 0), ...(b.x && !BK.isDefaultExt(b.x) ? [BK.buildExt(b.x, 0x40, 0)] : []), BK.tixFrame(b.tix, 0x7F, 0)]);
    await nap(120);
    two({ part: 0 });
    await nap(80);
  }
  async function play(s, about, b, name = s && s.name) {
    if (!node || !s) return;
    await second(b);
    let data = s.data, note = about || "";
    if (s.wtl != null) {
      say(`${name}: loading its wavetable …`);
      const v = await table(s.wtl);
      if (v) data = pointed(s, v); else note += " Its wavetable could not be loaded (offline?): it plays the classic oscillator.";
    }
    const f = [BK.buildSingle(data, 0x40, 0)];
    if (s.x && !BK.isDefaultExt(s.x)) f.push(BK.buildExt(s.x, 0x40, 0));
    f.push(BK.tixFrame(s.tix, 0x7F, 0));
    say((await sx(f)) ? `${name}. ${note}` : `${name} was not taken.`);
  }
  // a phrase into the worklet (frames at 44.1 kHz: the FM-1's clock there), a note's end before another's start at the same frame
  let cur = -1, on = false, quiet = false;
  function phrase(k) {
    const p = k >= 0 && demo[k].d.phrase, st = p ? 44100 * 15 / p.bpm : 0, ev = [];
    if (p) {
      const at = (s) => Math.min(Math.round(s * st), Math.round(p.len * st) - 1);
      for (const [s, n, l, v, ch = 0] of p.notes) { ev.push([at(s), 0x09 | (0x90 | ch) << 8 | n << 16 | v << 24, 2]); ev.push([at(s + l), 0x08 | (0x80 | ch) << 8 | n << 16, 1]); }
      for (const [s, c, v, ch = 0] of p.cc || []) ev.push([at(s), 0x0B | (0xB0 | ch) << 8 | c << 16 | v << 24, 0]);
      ev.sort((a, b) => a[0] - b[0] || a[2] - b[2]);
    }
    on = !!p;
    node.port.postMessage({ type: "app", cmd: "seq", ev: p ? ev.map((e) => e.slice(0, 2)) : null, len: p ? Math.round(p.len * st) : 0, wait: 4410 });
    const b = $("live-play");
    b.textContent = on ? "\u25A0 Stop" : "\u25B6 Play example"; b.setAttribute("aria-pressed", on ? "true" : "false");
  }
  const bytes = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
  const demo = LIVE_DEMO.map((d) => ({ d, s: BK.parseFile(bytes(d.b64), "demo.syx").singles[0], b: d.part2 ? BK.parseFile(bytes(d.part2), "demo.syx").singles[0] : null }));
  function build() {
    const box = $("live-demos");
    demo.forEach(({ d, s, b: s2 }, k) => {
      const b = document.createElement("button");
      b.type = "button"; b.disabled = true; b.setAttribute("aria-pressed", "false");
      const n = document.createElement("b"), t = document.createElement("span");
      n.textContent = d.name; t.textContent = d.about; b.append(n, t);
      b.addEventListener("click", () => {
        for (const x of box.children) x.setAttribute("aria-pressed", x === b ? "true" : "false");
        $("live-list").selectedIndex = -1;
        const go = !quiet;
        cur = k; $("live-play").disabled = false;
        phrase(-1);
        play(s, `${d.about}. Play it yourself: ${d.keys}.`, s2, d.name).then(() => { if (cur === k && go) phrase(k); });
      });
      box.append(b);
    });
    $("live-play").addEventListener("click", () => phrase(on ? -1 : cur));
    $("live-pick").addEventListener("click", () => $("live-file").click());
    $("live-file").addEventListener("change", async (e) => {
      const f = e.target.files[0];
      if (!f) return;
      try { file = BK.parseFile(new Uint8Array(await f.arrayBuffer()), f.name).singles.filter((s) => s.ok); } catch (_) { file = []; }
      const l = $("live-list");
      l.replaceChildren(...file.map((s, k) => Object.assign(document.createElement("option"), { value: String(k), textContent: `${String(k + 1).padStart(3, "0")}  ${s.name}` })));
      l.hidden = !file.length;
      say(file.length ? `${f.name}: ${file.length} patches, choose one. They stay on this computer.` : `${f.name}: no patches found.`);
    });
    $("live-list").addEventListener("change", (e) => {
      for (const x of box.children) x.setAttribute("aria-pressed", "false");
      phrase(-1); cur = -1; $("live-play").disabled = true;
      play(file[+e.target.value], "");
    });
  }
  build();
  // the page around: its height told, the sound paused while the tab is not shown
  if (window.parent !== window) {
    document.documentElement.classList.add("framed");
    const tell = () => { if (typeof placeHits === "function") placeHits(); window.parent.postMessage({ infektirLive: "size", h: Math.ceil(document.querySelector("main").getBoundingClientRect().bottom) }, "*"); };
    new ResizeObserver(tell).observe(document.querySelector("main"));
    addEventListener("load", tell);
    addEventListener("message", (e) => {
      if (e.source !== window.parent || !e.data) return;
      if (e.data.infektirLive === "hide" && ac) ac.suspend();
      if (e.data.infektirLive === "show" && ac) ac.resume();
      if (e.data.infektirLive === "show") tell();
    });
  }
  return {
    async attach(o) {
      node = o.node; ac = o.ac;
      for (let k = 0; k < 40; k++) {        // (the worklet answers once the module is up)
        const up = await Promise.race([sx([BK.buMsg(BK.BU.HELLO)]), new Promise((r) => setTimeout(() => r(-1), 500))]);
        if (up === 1) break;
      }
      for (const b of $("live-demos").children) b.disabled = false;
      $("live-list").disabled = false;
      setTimeout(() => { quiet = true; $("live-demos").children[0].click(); quiet = false; }, 1800);   // (after the boot picture; no phrase yet)
      // a key played by hand ends the phrase
      const post = o.node.port.postMessage.bind(o.node.port);
      o.node.port.postMessage = (m, t) => { if (m && m.type === "keys" && m.mask && on) phrase(-1); post(m, t); };
    },
    message(m) { if (m.cmd === "sx" && waiting.has(m.id)) { waiting.get(m.id)(m.taken); waiting.delete(m.id); } },
  };
})();
