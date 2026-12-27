#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""make_set.py OUT_DIR BASE.bin [TESTS.py [NAME]]: the comparison set for the bigger model: one MIDI file (every state a 512-byte single
into the edit buffer, then its notes), set.json (each test's time, bytes and notes) and job.lua (the same as a job for the
Mac's REAPER agent). The same states go through the page's converter to our engine (render.py), so all recordings lie on
one timeline. TESTS.py: other tests in place
of these (its t() calls; a test's base=(block 1, block 2): a whole single instead of the neutral one), NAME the WAV's. BASE: a neutral single of the reference plug-in, both blocks (512 bytes; a patch dump, not published)."""
import json, pathlib, struct, sys
from collections import Counter
ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/measure/analog_out')); OUT = pathlib.Path(sys.argv[1]); OUT.mkdir(parents=True, exist_ok=True)
B = 128
BASE = pathlib.Path(sys.argv[2]).read_bytes(); assert len(BASE) == 512; INIT, C0 = list(BASE[:256]), list(BASE[256:])
N = {17: 0, 18: 64, 19: 0, 20: 64, 22: 0, 25: 64, 26: 0, 27: 0, 28: 0, 29: 64, 30: 64, 33: 0, 34: 0, 35: 0, 36: 64, 37: 0, 38: 0, 39: 64, 50: 0,
     40: 127, 41: 127, 42: 0, 43: 0, 44: 0, 45: 0, 46: 64, 47: 64, 48: 64, 49: 0, 51: 0, 52: 0, 53: 0, B + 32: 0,
     54: 0, 55: 0, 56: 127, 57: 64, 58: 0, 59: 0, 60: 127, 61: 127, 62: 64, 63: 4, 10: 64, 5: 0, 91: 100, 93: 64, 94: 0,
     97: 0, 98: 0, 99: 0, 100: 64, 101: 0, 103: 0, 105: 0, 112: 0, 113: 0, B + 1: 0, B + 12: 0, B + 11: 7, B + 13: 0, B + 35: 64, B + 36: 0, B + 41: 0,
     B + 34: 0, B + 92: 64, B + 95: 64, B + 96: 64, B + 97: 0, B + 98: 0, B + 99: 0, B + 100: 0, B + 101: 0, B + 58: 0, B + 85: 0, B + 60: 64}
for b in (74, 75, 76, 77, 78, 86, 87, 88, 89, 90): N[b] = 64
for b in (66, 69, 71, 74, 76, 78, 80, 82, 47, 48, 49, 50, 54, 55, 56, 57, 61): N[B + b] = 64
for b in (64, 67, 72, 103, 106, 109): N[B + b] = 0
for i in (1, 2, 9, 10, 19, 20, 26, 30, 35): C0[i] = 0
for i in (90, 92, 94, 96, 98, 100, 102, 104, 106): C0[i] = 0
C0[143] = 0; C0[72] = 127; C0[248:252] = [0, 0, 0, 64]
T = []
def t(group, name, a=None, c=None, ev=((0, 60, 100, 1.5),), tail=.4, **k):
    """a: block 1's bytes, c: block 2's; ev: (start, key, velocity, held s)"""
    T.append(dict(group=group, name=name, a=a or {}, c=c or {}, ev=[list(e) for e in ev], len=max(e[0] + e[3] for e in ev) + tail, **k))
SAW = {17: 64}; NOI = {36: 0, 37: 100}
t('ref', 'sine first'); t('ref', 'saw first', SAW)
for v in (0, 16, 32, 48, 64, 80, 96, 112, 127): t('noise', f'colour {v}', {**NOI, 39: v}, ev=((0, 60, 100, 2.),))
for v in (0, 32, 64, 96, 127): t('noise fm', f'colour {v}', {33: 127, 27: 64, B + 34: 3, 39: v}, ev=((0, 60, 100, 2.),))
for m in (4, 5, 6, 7):
    for cu in (40, 64, 90):
        for r in (0, 64, 96, 110, 127): t('analog filter', f'mode {m} cut {cu} reso {r}', {**SAW, 51: m, 40: cu, 42: r}, ev=((0, 48, 100, .9),), tail=.25)
L1 = {67: 70, 68: 3, 69: 0, 70: 0, 71: 64, 72: 0, 73: 1}
for v in (66, 72, 76, 80, 88, 96, 112, 127): t('lfo pitch depth', f'LFO 1 amount {v}', {**L1, 74: v}, ev=((0, 60, 100, 1.7),))
for v in (4, 16, 32, 64, 96, 127): t('lfo pitch depth', f'LFO 3 amount {v}', {B + 7: 70, B + 8: 3, B + 9: 0, B + 11: 0, B + 12: v}, ev=((0, 60, 100, 2.),))
for d in (3, 5):
    for v in (0, 64, 127): t('lfo 3 pulse width', f'dest {d} amount {v}', {17: 127, 18: 32, 22: 127, 23: 32, 33: 0 if d == 3 else 127, B + 7: 70, B + 8: 3, B + 11: d, B + 12: v}, ev=((0, 48, 100, 2.),))
for sh in range(0, 68): t('lfo waves', f'shape {sh}', {**L1, 67: 75, 68: sh, 74: 96}, ev=((0, 72, 100, 1.6),), tail=.25)
for sh in (0, 2, 3, 12):
    for v in (0, 32, 96, 127): t('lfo symmetry', f'shape {sh} symmetry {v}', {**L1, 68: sh, 71: v, 74: 96}, ev=((0, 72, 100, 1.7),))
for sh in (0, 1, 2, 3, 12):
    for r in (40, 75): t('lfo envelope mode', f'shape {sh} rate {r}', {**L1, 67: r, 68: sh, 69: 1, 74: 96}, ev=((0, 72, 100, 2.),))
for v in (0, 32, 96, 127): t('lfo start phase', f'trigger {v}', {**L1, 68: 2, 73: v, 74: 96, 67: 60}, ev=((0, 72, 100, 1.7),))
for v in (40, 52, 60, 68, 76, 88): t('lfo cutoff', f'LFO 2 amount {v}', {**NOI, 40: 64, 42: 100, 79: 70, 80: 3, 81: 0, 82: 0, 83: 64, 84: 0, 85: 1, 88: v}, ev=((0, 60, 100, 1.7),))
for d, s in ((5, 0), (20, 0), (50, 0), (50, 64)): t('envelope', f'decay {d} sustain {s}', {**SAW, 60: d, 61: s}, ev=((0, 48, 100, 2.5),))
for r in (20, 60, 90): t('envelope', f'release {r}', {**SAW, 63: r}, ev=((0, 48, 100, .5),), tail=2.5)
for v in (0, 32, 64, 96, 127):
    for ve in (10, 64, 127): t('velocity filter 2', f'amount {v} velocity {ve}', {**SAW, 41: 30, 45: 50, B + 55: v}, ev=((0, 48, ve, .7),), tail=.25)
for v in (64, 80, 100, 127):
    for ve in (10, 64, 127): t('velocity amp', f'amount {v} velocity {ve}', {B + 60: v}, ev=((0, 60, ve, .6),), tail=.25)
for v in (0, 32, 64, 96, 127): t('delay', f'colour {v}', {**SAW, 112: 1, 113: 100, 114: 90, 115: 100, 116: 0, 117: 0, 119: v}, ev=((0, 48, 100, .12),), tail=4.)
for v in (0, 32, 64, 96, 127): t('reverb', f'colour {v}', SAW, {1: 1, 2: 90, 3: 2, 4: 70, 5: 30, 6: v, 7: 0, 8: 0, 9: 0}, ev=((0, 48, 100, .15),), tail=3.5, ours_only=1)
t('ref', 'sine last')
NAME = sys.argv[4] if len(sys.argv) > 4 else 'titest'
if len(sys.argv) > 3: T.clear(); exec(open(sys.argv[3]).read())
def dump(x, prog):
    a, c = [list(q) for q in x['base']] if x.get('base') else (list(INIT), list(C0))
    for d in ((x['a'],) if x.get('base') else (N, x['a'])): a = [d.get(i, v) for i, v in enumerate(a)]
    for i, v in x['c'].items(): c[i] = v
    nm = (x['group'][:4] + ' ' + x['name'].replace(' ', ''))[-10:].ljust(10); a[240:250] = [ord(q) for q in nm]
    assert all(0 <= v < 128 for v in a + c)
    b = [0x10, 0x10, 0, prog] + a; b.append(sum(b) & 127); b += c; b.append(sum(b) & 127)   # (each checksum over dd .. the last byte)
    return bytes([0xF0, 0, 0x20, 0x33, 1] + b + [0xF7])
def vl(n):
    r = [n & 127]
    while n := n >> 7: r.insert(0, 128 | n & 127)
    return bytes(r)
now, ev = 1., []
for x in T:
    for k, p in enumerate((0x40, 0x00)):    # the single's edit buffer; and part 1's, for an instrument left in multi mode
        f = dump(x, p); ev.append((now + .02 * k, 0, b'\xf0' + vl(len(f) - 1) + f[1:]))
    x['t'] = round(now + .9, 4)
    for s, key, vel, h in x['ev']: ev += [(x['t'] + s, 2, bytes([0x90, key, vel])), (x['t'] + s + h, 1, bytes([0x80, key, 0]))]
    now = x['t'] + x['len'] + .15
    (OUT / 'syx').mkdir(exist_ok=True); x['id'] = T.index(x); (OUT / 'syx' / f"{x['id']:03d}.syx").write_bytes(dump(x, 0x40))
trk, last = b'\xff\x51\x03\x07\xa1\x20', 0
trk = b'\x00' + trk
for s, _, d in sorted(ev, key=lambda e: (e[0], e[1])): q = round(s * 960); trk += vl(q - last) + d; last = q
trk += vl(960) + b'\xff\x2f\x00'
(OUT / (NAME + '.mid')).write_bytes(b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480) + b'MTrk' + struct.pack('>I', len(trk)) + trk)
L = ['-- titest: the comparison set through the reference, %.1f s' % now, 'local tr = reaper.GetTrack(0, 0)', 'assert(tr, "no track")',
     'local _, fx = reaper.TrackFX_GetFXName(tr, 0, "")', 'assert(fx:lower():find("tirus"), "track 1 has " .. fx)', 'if reaper.Audio_IsRunning() == 0 then reaper.Audio_Init() end',
     'for i = reaper.CountTrackMediaItems(tr) - 1, 0, -1 do reaper.DeleteTrackMediaItem(tr, reaper.GetTrackMediaItem(tr, i)) end',
     'local item = reaper.CreateNewMIDIItemInProj(tr, 0, %g, false)' % (now + 1), 'local take = reaper.GetActiveTake(item)',
     'local function q(t) return reaper.MIDI_GetPPQPosFromProjTime(take, t) end',
     'local function unhex(h) return (h:gsub("..", function(c) return string.char(tonumber(c, 16)) end)) end', 'local function S(t, h) reaper.MIDI_InsertTextSysexEvt(take, false, false, q(t), -1, unhex(h)) end',
     'local function N(a, b, k, v) reaper.MIDI_InsertNote(take, false, false, q(a), q(b), 0, k, v, true) end']
for x in T:
    L.append('S(%.4f, "%s")' % (x['t'] - .9, dump(x, 0x40)[1:-1].hex())); L += ['N(%.4f, %.4f, %d, %d)' % (x['t'] + s, x['t'] + s + h, k, v) for s, k, v, h in x['ev']]
L += ['reaper.MIDI_Sort(take)', 'reaper.UpdateArrange()'] + ['reaper.GetSetProjectInfo(0, "%s", %g, true)' % q for q in (('RENDER_SETTINGS', 0),
     ('RENDER_BOUNDSFLAG', 0), ('RENDER_STARTPOS', 0), ('RENDER_ENDPOS', round(now + 1)), ('RENDER_SRATE', 44100), ('RENDER_CHANNELS', 2), ('RENDER_TAILFLAG', 0), ('RENDER_ADDTOPROJ', 0))]
L += ['reaper.GetSetProjectInfo_String(0, "RENDER_FILE", JOB.dir .. "wav", true)', 'reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", "%s", true)' % NAME,
      'reaper.GetSetProjectInfo_String(0, "RENDER_FORMAT", "ZXZhdxgAAA==", true)', 'os.remove(JOB.dir .. "wav/%s.wav")' % NAME, 'reaper.Main_OnCommand(42230, 0)', 'print("rendered", fx)']
(OUT / 'job.lua').write_text('\n'.join(L) + '\n')
for x in T: x.pop('base', None)
json.dump(dict(length=now, tests=T), open(OUT / 'set.json', 'w'), indent=0)
print(len(T), 'tests', round(now / 60, 1), 'min', dict(Counter(x['group'] for x in T)))
