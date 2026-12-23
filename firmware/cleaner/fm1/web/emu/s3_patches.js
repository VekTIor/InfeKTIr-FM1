// SPDX-License-Identifier: GPL-3.0-only
// The S3 emulator page's patch loader (tools/web/make_s3_page.py puts it into the page after the web page's
// "bankcore" script, BK): a .syx or .mid file's single dumps listed; one chosen goes into the edit buffer (as a single
// sent to the FM-1 does), or all of them into a user bank (the bank upload's handshake, as the Patches tab's).
// 512-byte singles of the bigger model are converted by BK.bigConvert, as on the web page. Nothing is kept by the
// page: a reload starts with empty banks.
window.s3AppPart = (() => {
  "use strict";
  let node = null, say = () => {}, singles = [], nextId = 1;
  const waiting = new Map();
  const inner = (f) => f.subarray(1, f.length - 1);            // a frame's bytes between F0 and F7
  const send = (frames) => new Promise((res) => {
    const id = nextId++;
    waiting.set(id, res);
    node.port.postMessage({ type: "app", cmd: "sx", id, frames: frames.map(inner) });
  });
  const el = (tag, props = {}, ...kids) => {
    const e = Object.assign(document.createElement(tag), props);
    e.append(...kids);
    return e;
  };
  let list, note, bankSel, storeBtn;

  // Wavetables for the bigger model's wavetable oscillator (synth.h SY_TI_WT). The page has none of its own: the
  // player opens .wav files of single-cycle frames (2048 samples a frame, mono), numbered as the patches number them
  // (table 0 is a sine, made here). A page made for one's own use may carry them (window.S3_WT = { t: { number:
  // { n, len, peak, b64: zlib-packed 16-bit frames } } }; never in this repository). A table goes to the emulator
  // when a patch that asks for it does; the emulator has room for about ten at a time.
  const wtOwn = new Map(), wtIn = new Set();
  let wtNote, wtNum;
  async function wtData(t) {
    if (t === 0) { const d = new Float32Array(2048); for (let i = 0; i < 2048; i++) d[i] = Math.sin(2 * Math.PI * i / 2048); return { n: 1, len: 2048, data: d }; }
    if (wtOwn.has(t)) return wtOwn.get(t);
    const p = window.S3_WT && window.S3_WT.t[t];
    if (!p) return null;
    const z = Uint8Array.from(atob(p.b64), (c) => c.charCodeAt(0));
    const raw = new Uint8Array(await new Response(new Blob([z]).stream().pipeThrough(new DecompressionStream("deflate"))).arrayBuffer());
    const q = new Int16Array(raw.buffer, 0, p.n * p.len), d = new Float32Array(q.length);
    for (let i = 0; i < q.length; i++) d[i] = q[i] * (p.peak / 32767);
    return { n: p.n, len: p.len, data: d };
  }
  // the tables in ts into the emulator (those it does not have yet) -> the ones the page has no data for
  async function wtEnsure(ts) {
    const miss = [];
    for (const t of [...new Set(ts)]) {
      if (wtIn.has(t)) continue;
      const w = await wtData(t);
      if (!w) { miss.push(t); continue; }
      const r = await new Promise((res) => {
        const id = nextId++;
        waiting.set(id, res);
        node.port.postMessage({ type: "app", cmd: "wt", id, table: t, n: w.n, len: w.len, data: w.data });
      });
      if (r.cleared) wtIn.clear();
      if (r.ok) wtIn.add(t);
    }
    return miss;
  }
  // a .wav file's samples as frames of 2048: 16 / 24 / 32-bit PCM or 32-bit float, the first channel
  function wavFrames(buf) {
    const v = new DataView(buf);
    if (v.byteLength < 44 || v.getUint32(0) !== 0x52494646 || v.getUint32(8) !== 0x57415645) throw new Error("not a .wav file");
    let p = 12, fmt = 0, ch = 1, bits = 16, data = null;
    while (p + 8 <= v.byteLength) {
      const id = v.getUint32(p), sz = v.getUint32(p + 4, true);
      if (id === 0x666D7420) { fmt = v.getUint16(p + 8, true); ch = v.getUint16(p + 10, true); bits = v.getUint16(p + 22, true);
                               if (fmt === 0xFFFE && sz >= 26) fmt = v.getUint16(p + 32, true); }
      if (id === 0x64617461) data = [p + 8, Math.min(sz, v.byteLength - p - 8)];
      p += 8 + sz + (sz & 1);
    }
    const by = bits >> 3;
    if (!data || !ch || !(fmt === 3 && bits === 32 || fmt === 1 && (bits === 16 || bits === 24 || bits === 32))) throw new Error("a kind of .wav file not read here");
    const n = Math.floor(data[1] / (by * ch) / 2048);
    if (n < 1 || n > 160) throw new Error("1 to 160 frames of 2048 samples wanted");
    const d = new Float32Array(n * 2048);
    for (let i = 0; i < d.length; i++) {
      const o = data[0] + i * by * ch;
      d[i] = fmt === 3 ? v.getFloat32(o, true) : bits === 16 ? v.getInt16(o, true) / 32768
           : bits === 24 ? ((v.getInt8(o + 2) << 16) | v.getUint16(o, true)) / 8388608 : v.getInt32(o, true) / 2147483648;
    }
    return { n, len: 2048, data: d };
  }
  async function onWav(files) {
    let t = Math.max(1, Math.min(99, +wtNum.value | 0));
    const got = [];
    for (const f of files) {
      if (t > 99) break;
      try { wtOwn.set(t, wavFrames(await f.arrayBuffer())); wtIn.delete(t); got.push(`${t}: ${f.name} (${wtOwn.get(t).n} frames)`); t++; }
      catch (e) { got.push(`${f.name}: ${e.message}`); }
    }
    wtNum.value = String(Math.min(t, 99));
    wtNote.textContent = got.join("; ") + ". Choose the patch again to hear it.";
  }

  // The bigger model keeps its unison in its second block (D120-D123: voices - 1, detune, pan spread, LFO phase) and
  // leaves the classic bytes A97-A100 at 0, so a converted single lost it. Measured against the reference
  // (docs/s3-port.md): the same values, the same voices and detune. r: BK.parseFile's result, bytes: the file.
  // -> the singles that got a unison of two voices or more
  // (the conversion itself is the page's: tools/web/infekt-fm1.html tiMap, run by BK.parseFile; this variant plays
  // all of it)
  BK.setTiCaps({ wt: 1, tape: 1, rv: 1, fb: 1 });
  const tixFrame = BK.tixFrame;
  function tiUnison(r) { return r.tiN | 0; }

  async function toEdit(k) {
    const s = singles[k];
    if (!s) return;
    const miss = s.wt && s.wt.length ? await wtEnsure(s.wt) : [];
    const frames = [BK.buildSingle(s.data, 0x40, 0)];          // (bank byte 0: the edit buffer's)
    frames.push(tixFrame(s.tix, 0x7F, 0));
    if (s.x && !BK.isDefaultExt(s.x)) frames.push(BK.buildExt(s.x, 0x40, 0));
    const taken = await send(frames);
    note.textContent = taken ? `"${s.name}" is in the edit buffer.` + (s.notes && s.notes.length ? " Converted: " + s.notes.join("; ") : "")
                             : "The emulator did not take the patch.";
    if (taken && miss.length) note.textContent += ` Wavetable ${miss.join(" and ")} is not loaded: that oscillator plays as the classic one.`;
  }
  async function toBank() {
    const bank = +bankSel.value, some = singles.filter((s) => s.ok).slice(0, 128);
    if (!some.length) return;
    const frames = [BK.buMsg(BK.BU.ARM, bank, some.length >> 7, some.length & 0x7F)];
    some.forEach((s, k) => frames.push(BK.buildSingle(s.data, k, 1)));
    some.forEach((s, k) => { if (s.x && !BK.isDefaultExt(s.x)) frames.push(BK.buildExt(s.x, k, 1)); });
    frames.push(BK.buMsg(BK.BU.END));
    some.forEach((s, k) => frames.push(tixFrame(s.tix, bank, k)));   // (after the upload: each slot's page C, or none)
    frames.push(tixFrame(null, 0x7E, 0));                             // (and the store writes them)
    storeBtn.disabled = true;
    await wtEnsure(some.flatMap((s) => s.wt || []).slice(0, 10));   // (what the emulator has room for)
    const taken = await send(frames);
    storeBtn.disabled = false;
    note.textContent = taken === frames.length
      ? `${some.length} patches stored in bank ${"ABCDEF"[bank]} (slots 1 to ${some.length}), until the page is reloaded.`
      : "The emulator did not take all of the bank.";
  }
  async function onFile(file) {
    if (!file) return;
    try { return show(new Uint8Array(await file.arrayBuffer()), file.name); }
    catch (e) { note.textContent = `${file.name}: ${e.message}`; }
  }
  // A page made for one's own use may carry files of singles (window.S3_PRELOAD = { name, b64 } or a list; never in this
  // repository): listed as an opened file, and stored in bank A once the emulator runs
  async function preload() {
    // (one file for bank A, or a list of { name, b64, bank }: each stored in its bank, the first one last, so that
    // it is the one listed)
    const pre = window.S3_PRELOAD;
    if (!pre) return;
    const list = Array.isArray(pre) ? pre : [pre];
    const get = (p) => show(Uint8Array.from(atob(p.b64), (c) => c.charCodeAt(0)), p.name);
    get(list[0]);
    for (let k = 0; k < 40; k++) {                             // (the worklet answers once the module is up)
      const up = await Promise.race([send([BK.buMsg(BK.BU.HELLO)]), new Promise((res) => setTimeout(() => res(-1), 500))]);
      if (up !== 1) continue;
      for (let i = list.length - 1; i >= 0; i--) {
        if (i || list.length > 1) get(list[i]);
        bankSel.value = String(list[i].bank || 0); await toBank();
      }
      if (list.length > 1) note.textContent = `Banks ${list.map((p) => "ABCDEF"[p.bank || 0]).join(", ")} filled from the files in this page; bank A's file is listed.`;
      bankSel.value = "0";
      return;
    }
  }
  function show(bytes, name) {
    const file = { name };
    let r;
    let uni = 0;
    {
      r = BK.parseFile(bytes, file.name);
      uni = tiUnison(r, bytes);
    }
    singles = r.singles;
    list.replaceChildren(...singles.map((s, k) =>
      el("option", { value: String(k), textContent: `${String(k + 1).padStart(3, "0")}  ${s.name || "(no name)"}${s.conv ? "  *" : ""}${s.ok ? "" : "  (damaged)"}` })));
    list.disabled = storeBtn.disabled = !singles.length;
    note.textContent = singles.length
      ? `${file.name}: ${singles.length} patches` + (r.big ? ` (${r.big} of the bigger model, converted: marked *` + (uni ? `; ${uni} with their unison` : "") + ")" : "") + ". Choose one to hear it."
      : `${file.name}: no single dumps found.`;
  }
  function attach(o) {
    node = o.node; say = o.status;
    const file = el("input", { type: "file", accept: ".syx,.mid,.midi,.bin" });
    file.style.cssText = "width:auto;height:auto";
    file.addEventListener("change", () => onFile(file.files[0]));
    list = el("select", { size: 10, disabled: true });
    list.setAttribute("aria-label", "The file's patches");
    list.style.cssText = "width:100%;height:auto;max-width:26rem;font:inherit;background:var(--ground);color:var(--ink);border:1px solid var(--muted);border-radius:8px;padding:.2rem";
    list.addEventListener("change", () => toEdit(+list.value));
    bankSel = el("select", {}, ...[..."ABCDEF"].map((c, k) => el("option", { value: String(k), textContent: c })));
    bankSel.setAttribute("aria-label", "User bank");
    bankSel.style.cssText = "width:auto;height:auto;font:inherit";
    storeBtn = el("button", { type: "button", textContent: "Store all in bank", disabled: true });
    storeBtn.addEventListener("click", toBank);
    note = el("p", { className: "note", textContent: "Open a .syx or .mid file with single dumps." });
    note.setAttribute("role", "status");
    const wav = el("input", { type: "file", accept: ".wav", multiple: true });
    wav.style.cssText = "width:auto;height:auto";
    wav.setAttribute("aria-label", "Wavetable files");
    wav.addEventListener("change", () => onWav([...wav.files]));
    wtNum = el("input", { type: "number", min: "1", max: "99", value: "1" });
    wtNum.style.cssText = "width:4rem;height:auto;font:inherit";
    wtNum.setAttribute("aria-label", "Table number of the first file");
    const wtRow = el("div", { className: "row" }, el("span", { textContent: "Wavetables (.wav), from table " }), wtNum, wav);
    wtNote = el("p", { className: "note", textContent: window.S3_WT ? `${Object.keys(window.S3_WT.t).length} wavetables are in this page.`
      : "Patches with a wavetable oscillator need their table: .wav files of 2048-sample frames, numbered as the patch numbers them." });
    wtNote.setAttribute("role", "status");
    const box = el("details", { className: "speak", open: true },
      el("summary", {}, el("h2", { textContent: "Patches" })),
      el("div", { className: "row" }, file),
      el("div", { className: "row" }, list),
      el("div", { className: "row" }, storeBtn, bankSel),
      note, wtRow, wtNote);
    document.getElementById("speak").before(box);
    preload();
  }
  function message(m) {
    if (m.cmd === "sx" && waiting.has(m.id)) { waiting.get(m.id)(m.taken); waiting.delete(m.id); }
    if (m.cmd === "wt" && waiting.has(m.id)) { waiting.get(m.id)(m); waiting.delete(m.id); }
  }
  // (test: for the working folder's headless check of the wavetable path, tests/test_wtpage.mjs)
  return { attach, message, tiUnison, tixFrame, test: { wtEnsure, node: (n) => { node = n; } } };
})();
