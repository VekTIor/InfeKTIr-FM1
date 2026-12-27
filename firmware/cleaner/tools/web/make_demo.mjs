// SPDX-License-Identifier: GPL-3.0-only
// InfeKTIr-FM1: the Live tab's demo sounds, made here from their numbers (this project's own; no one's patches):
// make_demo.mjs OUT.json -> [{ name, about, keys, b64: a single of the bigger model, 524 bytes }]
import { readFileSync, writeFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
// page A and B (a: 0-127, 128 on: page B), the second block (c)
// (on the firmware's own INIT patch, fm1/init_patch.h: a plain saw, the filters open)
const HERE = fileURLToPath(new URL(".", import.meta.url)), INI = readFileSync(HERE + "../../fm1/init_patch.h", "utf8");
const BASE = [...INI.slice(INI.indexOf("= {")).matchAll(/\d+/g)].slice(0, 256).map((m) => +m[0]);
Object.assign(BASE, { 0: 8, 33: 0, 58: 30, 60: 64, 63: 25, 99: 64, 227: 0 });   // (227: B 99, the input ring modulator)
const S = [
  ["HYPERPAD", "HyperSaw pad, chorus and reverb", "a chord",
    { 17: 110, 18: 66, 22: 90, 23: 60, 26: 72, 33: 64, 40: 74, 42: 12, 44: 84, 54: 52, 55: 84, 56: 50, 58: 78, 59: 46, 61: 120, 63: 76, 105: 40, 106: 24, 107: 60, 108: 60 }, { 30: 1, 35: 1, 1: 1, 2: 58, 3: 2, 4: 88, 5: 40, 6: 64 }],
  ["HYPERLEAD", "Nine saws, a voice and a sub an octave below", "single notes",
    { 17: 127, 18: 76, 22: 64, 24: 0, 25: 52, 33: 48, 34: 64, 40: 104, 42: 8, 44: 78, 55: 60, 56: 60, 59: 0, 61: 127, 63: 28, 91: 112, 112: 1, 113: 46, 114: 70, 115: 58, 117: 64, 119: 64 }, { 30: 1, 10: 2, 17: 90 }],
  // (two HyperSaws, one an octave up, the lead character, a ping-pong delay in dotted eighths of 138 BPM, the hall)
  ["TRANCE LEAD", "Stacked HyperSaws, delay, hall, a whole track", "a melody",
    { 17: 122, 18: 72, 22: 118, 23: 80, 25: 76, 26: 70, 33: 46, 36: 90, 37: 8, 40: 124, 42: 8, 44: 40, 54: 0, 55: 74, 56: 70, 58: 60, 59: 0, 60: 90, 61: 104, 63: 42, 91: 100,
      105: 72, 106: 26, 107: 58, 108: 50, 112: 2, 113: 46, 114: 60, 115: 58, 117: 64, 119: 72, 144: 75, 173: 50, 174: 66, 223: 44, 224: 104, 225: 80, 226: 70 }, { 30: 1, 35: 1, 26: 7, 1: 1, 2: 46, 3: 2, 4: 84, 5: 36, 6: 64 }],
  ["GLASS WALK", "A bell wavetable played as a pluck", "an arpeggio",
    { 19: 33, 17: 40, 40: 88, 42: 16, 44: 96, 54: 0, 55: 78, 56: 0, 58: 70, 59: 0, 60: 100, 61: 0, 63: 80, 112: 1, 113: 52, 114: 62, 115: 60, 117: 64, 119: 64, 36: 110, 91: 127 }, { 30: 2, 1: 1, 2: 44, 3: 1, 4: 78, 5: 30, 6: 64 }],
  ["CHOIR ROOM", "Voices through a vowel filter and a phaser", "a chord",
    { 17: 72, 18: 50, 22: 72, 23: 58, 26: 68, 33: 64, 40: 84, 59: 62, 60: 64, 61: 127, 63: 72, 67: 78, 68: 0, 74: 66, 75: 67, 105: 58, 106: 22, 107: 50, 108: 70, 91: 98, 212: 4, 213: 64, 214: 27, 215: 90, 216: 62, 217: 90, 218: 110 },   // (212 on: the phaser)
    { 30: 1, 35: 1, 19: 3, 20: 100, 21: 34, 25: 44, 22: 80, 1: 1, 2: 72, 3: 3, 4: 92, 5: 48, 6: 58 }],  // (the drive: the bigger model's soft clip, its mix C72 at full; mode 4: a held note under the next one slides, its envelopes go on)
  ["ACID LINE", "A 303-style line: slides, accents, squelch", "low notes, one over the other to slide",
    { 17: 64, 94: 4, 5: 36, 40: 62, 41: 64, 42: 106, 44: 62, 46: 64, 51: 0, 36: 127, 54: 0, 55: 45, 56: 0, 57: 64, 58: 45, 59: 0, 60: 64, 61: 127, 63: 6, 91: 127,
      182: 98, 188: 84, 228: 12, 229: 70, 112: 1, 113: 12, 114: 70, 115: 40, 117: 64, 119: 64 }, { 72: 127 }],
  ["SOLID BASS", "Two oscillators and a sub", "C1 to C3",
    { 17: 64, 22: 127, 25: 64, 26: 74, 33: 58, 34: 90, 40: 66, 42: 16, 44: 92, 54: 0, 55: 58, 56: 20, 58: 24, 59: 0, 61: 127, 63: 14, 36: 90, 91: 120 }, {}],
  ["VOWEL MOVE", "The filter bank's vowels on a wide pulse", "a chord",
    { 17: 127, 18: 60, 22: 127, 23: 30, 26: 76, 33: 64, 40: 110, 59: 24, 61: 127, 63: 50, 76: 88, 67: 34 }, { 19: 3, 20: 100, 21: 50, 25: 70, 1: 1, 2: 40, 3: 2, 4: 74, 5: 40, 6: 64 }],
];
// a phrase for each (written for this page): notes [step, note, length, velocity] in 16ths; cc [step, controller, value]
const chords = (len, l, v, ...c) => c.flatMap((k, i) => k.map((n) => [i * len, n, l, v]));
const run = (step, l, v, ...n) => n.flatMap((k, i) => (k ? [[i * step, k, l, v]] : []));
const bars = (n, len, f) => Array.from({ length: n }, (_, b) => f(b).map(([s, ...r]) => [b * len + s, ...r])).flat();
const ACID = [[0, 33, .6, 127], [1, 33, .6, 78], [2, 45, .6, 84], [3, 33, 1.3, 80], [4, 36, .6, 80], [6, 33, .6, 127], [7, 31, .6, 78], [8, 33, .6, 84],
              [9, 45, 1.3, 127], [10, 43, .6, 84], [11, 33, .6, 78], [12, 40, 1.3, 84], [13, 38, 1.3, 84], [14, 36, .6, 127], [15, 33, .6, 80]];
// The track (written for this page): 138 BPM in A minor, 16 bars. Four of a breakdown, the lead closed and opening, a clap roll into
// eight with everything and four more with the tune an octave higher over it. Channel 1 part A (the tune and its chords),
// 2 part B (the bass between the kicks), 10 the drums; CC 7 on A pumps with the kick
function trance() {
  const R = [0, 3, 6, 8, 11, 14], N = [], C = [];
  const TUNE = [[76, 81, 79, 76, 72, 74], [72, 77, 76, 72, 69, 71], [72, 76, 79, 84, 83, 79], [74, 79, 76, 74, 71, 74],
                [76, 81, 79, 76, 84, 83], [81, 79, 77, 81, 79, 77], [77, 76, 74, 77, 81, 79], [80, 76, 80, 83, 88, 0]];
  const CH = [[57, 60, 64], [57, 60, 65], [55, 60, 64], [55, 59, 62], [57, 60, 64], [57, 60, 65], [57, 62, 65], [56, 59, 64]], ROOT = [33, 29, 36, 31, 33, 29, 38, 28];
  for (let b = 0; b < 16; b++) {
    const o = b * 16, k = b < 4 ? b : (b - 4) % 8, drop = b >= 4;
    R.forEach((s, i) => {
      const n = TUNE[k][i], l = (i < 5 ? R[i + 1] - s : 2) - .35;
      if (n) N.push([o + s, n, k === 7 && i === 4 ? 4.5 : l, i % 2 ? 100 : 116]);
      if (n && b >= 12) N.push([o + s, n - 12, l, 96]);
      if (drop || b >= 2) for (const c of CH[k]) N.push([o + s, c, l, drop ? 84 : 64]);
    });
    if (drop) for (let s = 0; s < 16; s++) if (s % 4) N.push([o + s, ROOT[k] + (s % 4 === 3 && s > 8 ? 12 : 0), .7, s % 4 === 2 ? 118 : 92, 1]);
    if (!drop && b >= 2) for (const s of [0, 8]) N.push([o + s, ROOT[k], 7, 80, 1]);
    for (let s = 0; s < 16; s++) {
      if (drop && s % 4 === 0) N.push([o + s, 36, .5, 127, 9]);
      if (drop && s % 8 === 4) N.push([o + s, 39, .5, 112, 9]);
      if (drop && s % 4 === 2) N.push([o + s, 46, .5, 100, 9]);
      if (drop || b >= 2) if (s % 2 || !drop) N.push([o + s, 42, .3, s % 4 ? 50 : 72, 9]);
      if (b === 3 && (s < 8 ? s % 2 === 0 : true)) N.push([o + s, 38, .3, 60 + s * 4, 9]);
      if (b === 11 && s >= 8) N.push([o + s, 38, .3, 60 + s * 4, 9]);
      if (!drop) C.push([o + s, 40, Math.round(76 + 44 * ((b * 16 + s) / 63) ** 1.3)]);
      C.push([o + s + .02, 7, drop ? [50, 88, 114, 124][s % 4] : 124]);
    }
    if (b === 4 || b === 12) N.push([o, 49, 2, 120, 9]);
  }
  C.push([64, 40, 124]);
  return { bpm: 138, len: 256, notes: N, cc: C };
}
// part B's sound of a track
const B2 = { "TRANCE LEAD": ["TRANCEBASS", { 17: 64, 22: 127, 25: 64, 26: 70, 33: 54, 34: 70, 36: 90, 40: 58, 42: 24, 44: 78, 54: 0, 55: 50, 56: 0, 58: 30, 59: 0, 60: 90, 61: 90, 63: 12, 91: 100, 182: 76 }, {}] };
const P = {
  HYPERPAD: { bpm: 84, len: 64, notes: chords(16, 15, 90, [45, 52, 60, 64], [41, 48, 57, 60], [48, 55, 60, 64], [43, 50, 59, 62]) },
  HYPERLEAD: { bpm: 126, len: 64, notes: [[0, 69, 5, 110], [6, 72, 2, 100], [8, 76, 6, 115], [14, 74, 2, 95], [16, 72, 6, 110], [22, 71, 2, 95], [24, 67, 7, 105], [32, 65, 5, 110], [38, 69, 2, 100],
                                             [40, 72, 6, 115], [46, 74, 2, 95], [48, 71, 10, 115], [58, 67, 5, 95]] },
  "TRANCE LEAD": trance(),
  "GLASS WALK": { bpm: 112, len: 64, notes: bars(4, 16, (b) => run(2, 1.6, 96, ...[[57, 64, 69, 72, 76, 72, 69, 64], [53, 60, 69, 72, 77, 72, 69, 60], [48, 60, 67, 72, 76, 72, 67, 60], [55, 62, 67, 71, 74, 71, 67, 62]][b])) },
  "CHOIR ROOM": { bpm: 66, len: 64, notes: chords(16, 15.5, 92, [45, 57, 60, 64], [43, 55, 59, 62], [41, 53, 57, 60], [40, 52, 56, 59]) },
  "ACID LINE": { bpm: 130, len: 128, notes: bars(8, 16, () => ACID), cc: [
    // the cutoff opens over five bars and closes in three; the release (A 63) and the filter's decay (A 55) follow it half a
    // bar at a time, longest just after the top: from dry and tight to notes that ring into each other
    ...Array.from({ length: 128 }, (_, s) => [s, 40, Math.round(32 + 54 * (s < 80 ? s / 80 : (128 - s) / 48) ** 1.15)]),
    ...Array.from({ length: 16 }, (_, h) => { const w = h < 11 ? h / 11 : (16 - h) / 5; return [[h * 8 + .5, 63, Math.round(5 + 39 * w)], [h * 8 + .5, 55, Math.round(43 + 11 * w)]]; }).flat()] },
  "SOLID BASS": { bpm: 112, len: 32, notes: bars(2, 16, (b) => [[0, 33, 2.6, 118], [3, 33, .8, 90], [6, 45, 1.4, 112], [8, 33, 1.6, 100], [10, b ? 31 : 36, 1.6, 104], [12, b ? 29 : 38, 1.6, 104], [14, b ? 31 : 40, 1.6, 108]]) },
  "VOWEL MOVE": { bpm: 96, len: 64, notes: bars(4, 16, (b) => [0, 6, 10].flatMap((s) => [[50, 57, 62, 65], [46, 58, 62, 65], [48, 55, 60, 64], [45, 57, 60, 64]][b].map((n) => [s, n, s === 10 ? 5 : 3, s ? 84 : 104]))) },
};
if (S.length !== 8 || S.some((x) => !P[x[0]])) throw new Error('eight sounds, a phrase each');
// (the Virus' categories: 1 Lead, 2 Bass, 3 Pad, 5 Pluck, 6 Acid)
const TYPE = { HYPERPAD: 3, HYPERLEAD: 1, TRANCELEAD: 1, TRANCEBASS: 2, GLASSWALK: 5, CHOIRROOM: 3, ACIDLINE: 6, SOLIDBASS: 2, VOWELMOVE: 3 };
const single = (name, a, c, k = 0) => {
  const f = new Uint8Array(524), d = new Uint8Array(256), b = new Uint8Array(256);
  for (const [i, v] of Object.entries({ ...BASE, ...a })) d[i] = v;
  if (name.length > 10) name = name.replace(' ', '');      // (the FM-1 shows ten letters)
  [...name.padEnd(10)].slice(0, 10).forEach((x, i) => (d[240 + i] = x.charCodeAt(0)));
  d[251] = TYPE[name.replace(' ', '')] || 0;                // (1.0.28: B 123, the type shown on HOME)
  b[42] = b[62] = 64; b[22] = 64;
  for (const [i, v] of Object.entries(c)) b[i] = v;
  f.set([0xF0, 0, 0x20, 0x33, 1, 0, 0x10, 1, k]); f.set(d, 9); f.set(b, 266); f[523] = 0xF7;
  let s = 0; for (let i = 5; i < 265; i++) s += f[i];
  f[265] = s & 127;
  return Buffer.from(f).toString("base64");
};
// (1.0.19) the phrases for the FM-1's own sequencer: patterns (app.c sq_pat_t, 308 bytes; the drums' first 16 steps as remote.c takes
// them, 221) and one launcher set each (rows, tempo, the parts' sounds). A step holds one event: a note, or a chord with one length
// and one loudness; a pattern 8 chords; no controllers. The track: its eight bars of the drop, a pattern a bar
const BASE_N = 60, LEN = (i) => (i < 2 ? 2 << i : i <= 17 ? (i - 1) * 8 : (i - 13) * 32);
function arp(notes, lc) {
  const b = new Uint8Array(308), at = new Map(), chs = [];
  for (let k = 0; k < 64; k++) b.set([1, 0, 2, 100], k * 4);     // (off: a note, 1/16)
  for (const [t, n, l, v] of notes) at.set(t, [...(at.get(t) || []), [n, l, v]]);
  for (const [t, e] of at) {
    if (t % 1 || t >= 16 << lc) throw new Error("a step off the grid");
    const ns = [...new Set(e.map((x) => x[0]))].sort((x, y) => x - y), l = Math.max(...e.map((x) => x[1])), v = Math.max(...e.map((x) => x[2]));
    const want = l > 1 ? Math.min(Math.ceil(l) * 8, 8 * (16 << lc)) : l * 8;      // (more than a step: whole ones, so that slides overlap)
    let i = 0; for (let k = 0; k <= 29; k++) if (Math.abs(LEN(k) - want) < Math.abs(LEN(i) - want)) i = k;
    if (ns.length === 1) { b.set([0x81, (ns[0] - BASE_N) & 255, i, v], t * 4); continue; }
    const key = ns.join(); let c = chs.indexOf(key);
    if (c < 0) { c = chs.push(key) - 1; if (c > 7 || ns.length > 6) throw new Error("too many chords"); ns.forEach((n, k) => (b[260 + c * 6 + k] = n - BASE_N + 64)); }
    b.set([0x8A, c, i, v], t * 4);
  }
  b.set([0x53, 2, lc, 8], 256);                                  // (saved, 1x, the length, PLAY OVER: the keys play over it)
  return b;
}
const DRUM = { 36: 0, 38: 1, 39: 6, 42: 7, 46: 8, 49: 9 };         // (BD SD CP CH OH CY)
function drums(notes) {
  const b = new Uint8Array(221); b.fill(4 << 2, 22, 198); b[220] = 2;
  for (const [t, n, , v] of notes) { const i = DRUM[n]; b[2 * i + (t >> 3)] |= 1 << (t & 7); b[22 + i * 16 + t] = (v >= 115 ? 2 : v >= 80 ? 1 : 0) | 4 << 2; }
  return b;
}
const b64 = (u) => Buffer.from(u).toString("base64");
function tune(p) {
  const T = { bpm: p.bpm, a: [], b: [], d: [], rows: [] }, add = (l, u) => { const x = b64(u), i = l.indexOf(x); return i < 0 ? l.push(x) : i + 1; };
  if (p.notes.every((n) => !n[4])) {                             // (one part: one pattern, its first round; repeated)
    const all = arp.bind(null), first = p.len > 64 ? p.notes.filter((n) => n[0] < 16) : p.notes, len = p.len > 64 ? 16 : p.len;
    if (p.len > 64) for (const n of p.notes) if (!first.some((m) => m[0] === n[0] % 16 && m.slice(1, 4).join() === n.slice(1, 4).join())) throw new Error("not one round");
    T.rows.push([add(T.a, all(first, Math.log2(len / 16))), 0, 0, 1]);
    return T;
  }
  for (let r = 4; r < 12; r++) {
    const bar = (c) => p.notes.filter((n) => (n[4] || 0) === c && n[0] >= r * 16 && n[0] < r * 16 + 16).map(([t, ...x]) => [t - r * 16, ...x]);
    T.rows.push([add(T.a, arp(bar(0), 0)), add(T.b, arp(bar(1), 0)), add(T.d, drums(bar(9))), 2]);
  }
  return T;
}
writeFileSync(process.argv[2], JSON.stringify(S.map(([name, about, keys, a, c], k) => ({ name, about, keys, phrase: P[name], seq: tune(P[name]), b64: single(name, a, c, k), ...(B2[name] ? { part2: single(...B2[name]) } : {}) }))));
